/* kh_mpu401_hook.cpp -- K-018m: UART + intelligent-mode MPU-401 on PC-98 ports.
 *
 * Compiled and linked only when KH_USE_FLUIDSYNTH is defined (see the
 * K-008b/K-011 block in CMakeLists.txt). OFF builds never compile this
 * file, so the default link is byte identical to before.
 *
 * Original path (read only -- nothing copied into the repo):
 *   Y:\dbx_ws\r004b\src\src\hardware\mpu401.cpp -- MPU401_Init(),
 *     port install, MPU401_WriteData/Command, 0xFF reset, 0x3F UART mode,
 *     intelligent-mode queue/timers/IRQ (MPU401_Event/EOIHandler).
 *   Y:\dbx_ws\r004b\src\src\gui\midi.cpp -- MIDI_RawOutByte() sink
 * The original objects (mpu401.obj, midi.obj under
 * Y:\dbx_ws\ana\src\obj\dosbox-x\x64\Release SDL2\) are NOT in
 * cmake/prebuilt_objs.cmake, so the original port path does not exist
 * in this link. This file recreates it on the PC-98 MPU-401 ports
 * (data 0xE0D0, command 0xE0D2 -- the original IS_PC98_ARCH base):
 *
 * - UART mode (K-011..K-018e path, 0013 included): raw UART bytes are fed
 *   into kh_mpu401_byte(), where the original called MIDI_RawOutByte()
 *   in M_UART mode. Every command byte queues one FE ACK (0013 extension;
 *   the game driver waits for ACK after FF/0x94/...), and the K-018e clock
 *   tick replays one F8 timing byte + IRQ while clock_to_host+playing.
 * - Intelligent mode (K-018m, new): port of the original M_UART-gated
 *   MPU401_WriteCommand/WriteData/ReadData/ReadStatus state machine and
 *   the MPU401_Event/EOIHandler timers. MIDI bytes that the original sent
 *   with MIDI_RawOutByte() are fed into kh_mpu401_byte() instead, so the
 *   FluidSynth counting (kh_midi_count) and mixing stay the single sink.
 *
 * Mode branch (automatic, no new setting key): 0xFF reset enters
 * intelligent mode (cf. original MPU401_Reset with intelligent=true);
 * 0x3F enters UART mode (cf. original case 0x3f). A UART-mode game that
 * sends FF then 3F ends in UART; an intelligent-mode driver that sends
 * FF then 0xD0... stays intelligent. Deviations from the original,
 * kept deliberately:
 * - 0xFF queues one FE ACK right away (original skips the ACK when the
 *   pre-reset mode is UART; the K-018l driver waits for ACK after FF and
 *   would stall on 0xBF, so the ACK is queued unconditionally).
 * - Reset is immediate; the 14 ms reset-busy/cmd_pending replay window
 *   (MPU401_RESETBUSY) is not emulated -- a command arriving right after
 *   FF runs on the already-reset state, which has the same defaults.
 * - Savestate slots stay empty shells (K-014): intelligent queue/timers
 *   are live-only state, like the UART hook before it.
 *
 * Seen signal: a byte that completes a MIDI event (kh_mpu401_byte()
 * returns positive) sets kh_mpu401_seen. The 1-second channel scan in
 * app/gfx_events.h drains the flag into ch_seen bit7 through the K-009
 * ch_seen_midi_mark() slot, so the MIDI row appears only when the game
 * really used the path.
 *
 * Sound output: K-011c mixes synth PCM into the game core mixer output
 * (hardware/mixer.cpp MIXER_CallBack via core_patches/0010-fluidmix.patch).
 */
#ifdef KH_USE_FLUIDSYNTH

#include "dosbox.h"
#include "inout.h"
#include "control.h" /* K-013: Config::GetSection (mixer 설정 rate 읽기) */
#include "pic.h" /* K-018e: MPU 클럭 IRQ (MMD 판정용 최소 재현) + K-018m intelligent 타이머 */
#include "setup.h"   /* K-013: Section_prop::Get_int */
#include "midi/kh_midi.h"   /* K-066: MPU 바이트는 열린 백엔드 하나로 (GM이면 fluid와 동일) */

#include <atomic>
#include <cstdint>
#include <cstdio>  /* K-018m: 포트 추적 로그 (K-018l tracer 이식) */
#include <cstdlib> /* K-018m: atexit */
#include <chrono>  /* K-018m: ms 타임스탬프 */
#include <iosfwd> /* K-014: POD_Save/Load_MPU401 자리 선언용 */

/* K-018m: E0D0/E0D2 포트 추적 — K-018l tracer를 이식 (throwaway 로그 빌드 전용).
 * 원본 동작은 손대지 않고 4개 포트 핸들러에서 포트·값만 기록한다.
 * 로그: 환경변수 MPU_PORT_LOG 경로. 없으면 파일 없이 카운터+stderr만.
 * - raw: 처음 200만 이벤트 "<ms> <op> <val16>" (op: WD0/WC2/RD0/RS2)
 * - 카운터 + 히스토그램, ring 마지막 1024, 65536마다 + atexit 요약 flush.
 */
namespace kh_mpu018m {

#ifdef __ANDROID__
/* K-038e: 안드 stderr는 null FILE* (K-038d3 잡음영역 SIGABRT "FORTIFY: fwrite: null FILE*",
 * ev→ensure→fprintf(stderr) 경로, sym_결과.txt #03). 안드에서는 추적 전체를 no-op으로 빼고,
 * 호출부(:728·741·779·787·799·830)는 그대로 둬도 되게 ev만 빈 인라인으로 둔다.
 * 윈도 동작(MPU_PORT_LOG 추적·stderr 요약)은 아래 #else 원본 그대로. */
inline void ev(const char * /*op*/, unsigned /*v*/) {}
#else

static FILE *f = NULL;
static unsigned long long t0 = 0;
static unsigned long long n = 0;
static unsigned long long raw_left = 2000000;
static unsigned long long cnt_wd = 0, cnt_wc = 0, cnt_rd = 0, cnt_rs = 0;
static unsigned long long hist_rs[256] = {0};
static unsigned long long hist_wc[256] = {0};
static unsigned long long hist_wd[256] = {0};
static unsigned long long hist_rd[256] = {0};
struct Ev { unsigned long long ms; char op[4]; unsigned v; };
static Ev ring[1024];
static unsigned ring_i = 0;

static unsigned long long now_ms() {
    using namespace std::chrono;
    return (unsigned long long)duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

static void flush_summary(const char *why) {
    if (f) {
        fprintf(f, "## K-018m summary(%s) total=%llu WD0=%llu WC2=%llu RD0=%llu RS2=%llu\n",
            why, n, cnt_wd, cnt_wc, cnt_rd, cnt_rs);
        fprintf(f, "## RS-hist");
        for (int i = 0; i < 256; i++) if (hist_rs[i]) fprintf(f, " %02X:%llu", i, hist_rs[i]);
        fprintf(f, "\n## WC-hist");
        for (int i = 0; i < 256; i++) if (hist_wc[i]) fprintf(f, " %02X:%llu", i, hist_wc[i]);
        fprintf(f, "\n## WD-hist");
        for (int i = 0; i < 256; i++) if (hist_wd[i]) fprintf(f, " %02X:%llu", i, hist_wd[i]);
        fprintf(f, "\n## RD-hist");
        for (int i = 0; i < 256; i++) if (hist_rd[i]) fprintf(f, " %02X:%llu", i, hist_rd[i]);
        fprintf(f, "\n## ring-last1024:\n");
        unsigned total = (n < 1024) ? (unsigned)n : 1024;
        unsigned start = (n < 1024) ? 0 : (ring_i % 1024);
        for (unsigned k = 0; k < total; k++) {
            const Ev &e = ring[(start + k) % 1024];
            fprintf(f, "R %llu %s %02X\n", e.ms - t0, e.op, e.v);
        }
        fflush(f);
    }
    fprintf(stderr, "kh_mpu018m summary(%s) total=%llu WD0=%llu WC2=%llu RD0=%llu RS2=%llu\n",
        why, n, cnt_wd, cnt_wc, cnt_rd, cnt_rs);
    fflush(stderr);
}

static void at_exit() { flush_summary("exit"); if (f) { fclose(f); f = NULL; } }

static void ensure() {
    if (f || t0) return;
    t0 = now_ms();
    const char *p = getenv("MPU_PORT_LOG");
    if (p && *p) f = fopen(p, "w");
    if (f) {
        fprintf(f, "## K-018m mpu trace begin t0=%llu\n", t0);
        fflush(f);
    } else {
        fprintf(stderr, "kh_mpu018m NO-LOG-FILE\n");
    }
    atexit(at_exit);
}

static void ev(const char *op, unsigned v) {
    ensure();
    unsigned long long ms = now_ms() - t0;
    n++;
    if (op[0] == 'W' && op[1] == 'D') { cnt_wd++; hist_wd[v & 0xFFu]++; }
    else if (op[0] == 'W') { cnt_wc++; hist_wc[v & 0xFFu]++; }
    else if (op[0] == 'R' && op[1] == 'D') { cnt_rd++; hist_rd[v & 0xFFu]++; }
    else { cnt_rs++; hist_rs[v & 0xFFu]++; }
    Ev e; e.ms = now_ms(); e.op[0] = op[0]; e.op[1] = op[1]; e.op[2] = op[2]; e.op[3] = 0; e.v = v & 0xFFu;
    ring[ring_i % 1024] = e; ring_i++;
    if (f && raw_left) { fprintf(f, "%llu %s %02X\n", ms, op, v & 0xFFu); raw_left--; if ((n % 8192u) == 0) fflush(f); }
    if ((n % 65536u) == 0) flush_summary("periodic");
}

#endif /* __ANDROID__ (K-038e: 안드면 위 no-op ev만, 아니면 추적 원본) */
} /* namespace kh_mpu018m */

std::atomic<unsigned> kh_mpu401_seen{0};

/* K-014: 원본 mpu401.o 대체에 따른 PIC 저장 테이블 자리. 원본(Y:\dbx_ws\r004b\src\src\hardware\mpu401.cpp:860)은
 * MPU401_Event 함수 주소를 넣었으나, 후크는 K-018m 이전까지 PIC 이벤트를 만들지 않았으므로(지연·IRQ 미재현, K-011 not done)
 * NULL. pic_state_event_table 비교·저장 경로에서만 쓰인다(호출 없음).
 * K-014b: Windows는 stubs_1.obj(asm 2322-2323행, 4096B zero)가 같은 심볼을 이미
 * 제공하므로 재정의하지 않는다(LNK2005). Android에는 asm이 없어 후크가 정의한다. */
#ifdef _WIN32
extern void *MPU401_Event_PIC_Event;
#else
void *MPU401_Event_PIC_Event = NULL;
#endif

/* K-014: 원본 mpu401.o 대체에 따른 savestate 자리. K-018m intelligent 상태는
 * live-only라 저장·복원하지 않는다. mixer_P.cpp SerializeMixer가 두 심볼을 참조하므로
 * 빈 껍데기로 둔다(스트림을 건드리지 않아 다른 슬롯 해석에 영향 없음). */
void POD_Save_MPU401(std::ostream &stream) { (void)stream; }
void POD_Load_MPU401(std::istream &stream) { (void)stream; }

namespace {

/* ---- 공유: IRQ 번호 ---- */
unsigned g_mpu_irq = 6; /* PC-98 factory default (cf. original) */

/* ---- 공유: MIDI 출력 싱크 (원본 MIDI_RawOutByte 자리) ---- */
inline void KH_IMidiOut(uint8_t b) {
    int rc = kh_midi_byte_sel((unsigned char)(b & 0xFFu));
    if (rc > 0) kh_mpu401_seen.store(1u, std::memory_order_relaxed);
}

/* ---- 모드 ---- */
enum KH_MpuMode { KH_UART = 0, KH_INTELLIGENT = 1 };
int g_mode = KH_INTELLIGENT; /* init-reset 기본 = intelligent (cf. original MPU401_Reset) */

/* ---- UART 모드 상태 (K-011..K-018e, 0013 포함 — 그대로) ---- */
int g_ack_pending = 0; /* K-018e(0013): 명령 ACK(0xFE) 1바이트. 원본 MPU401_ReadStatus bit7(읽을 것 없음)·ReadData 큐 동작의 최소 재현. */
/* K-018e(0013 확장): MPU 클럭 최소 재현 — MMD.COM 판정이 PLAY 후 IRQ 핸들러에서 읽을 것 있음(bit7=0)을 본다.
 * 원본은 clock_to_host+playing 중 0xF8 타이밍 클럭을 큐잉하고 IRQ를 올린다. 후크는 10ms 틱으로 F8 1바이트 제시+IRQ만 재현한다. */
int g_clk_pending = 0; /* 0xF8 1바이트 */
int g_clock_to_host = 0; /* 0x95 on / 0x94 off */
int g_playing = 0; /* 0x0A on / 0x05·0xFF off */

static void KH_MPU401_ClockTick(Bitu /*val*/) {
    if (!(g_clock_to_host && g_playing)) return;
    g_clk_pending = 1;
    PIC_ActivateIRQ(g_mpu_irq);
    PIC_AddEvent(&KH_MPU401_ClockTick, (pic_tickindex_t)10.0);
}

static void KH_MPU401_ClockStop() {
    g_playing = 0;
    PIC_RemoveEvents(&KH_MPU401_ClockTick);
}

/* ---- Intelligent 모드 상태 (원본 mpu 구조의 포트) ---- */
/* 원본: mpu401.cpp:64-96 struct (intelligent/mode/irq/queue/playbuf+condbuf/state/clock) */
#define KH_MPU401_QUEUE 32
#define KH_MPU401_TIMECONSTANT (60000000/1000.0f)
#define KH_MPU401_VERSION 0x15
#define KH_MPU401_REVISION 0x01
#define KH_MSG_EOX 0xf7
#define KH_MSG_MPU_OVERFLOW 0xf8
#define KH_MSG_MPU_COMMAND_REQ 0xf9
#define KH_MSG_MPU_END 0xfc
#define KH_MSG_MPU_CLOCK 0xfd
#define KH_MSG_MPU_ACK 0xfe

enum KH_MpuDataType { KH_T_OVERFLOW, KH_T_MARK, KH_T_MIDI_SYS, KH_T_MIDI_NORM, KH_T_COMMAND };

struct KH_Track {
    Bits counter;
    uint8_t value[8];
    uint8_t sys_val;
    uint8_t vlength;
    uint8_t length;
    KH_MpuDataType type;
};

static uint8_t g_iq[KH_MPU401_QUEUE];
static Bitu g_iq_pos = 0, g_iq_used = 0;
static KH_Track g_iplay[8], g_icond;
static struct {
    bool conductor, cond_req, cond_set, block_ack;
    bool playing, reset;
    bool wsd, wsm, wsd_start;
    bool irq_pending;
    bool send_now;
    bool eoi_scheduled;
    Bits data_onoff;
    Bitu command_byte, cmd_pending;
    uint8_t tmask, cmask, amask;
    uint16_t midi_mask;
    uint16_t req_mask;
    uint8_t channel, old_chan;
} g_ist;
static struct {
    uint8_t timebase;
    uint8_t tempo, tempo_rel, tempo_grad;
    uint8_t cth_rate, cth_counter, cth_savecount;
    bool clock_to_host;
} g_ick;

static void KH_IMpuEvent(Bitu val);
static void KH_IMpuEOI(Bitu val = 0);

static void KH_IQueueByte(uint8_t data) {
    /* 원본 MPU401.cpp:103 QueueByte — intelligent에서 첫 바이트에 IRQ */
    if (g_ist.block_ack) { g_ist.block_ack = false; return; }
    if (g_iq_used == 0 && g_mode == KH_INTELLIGENT) {
        g_ist.irq_pending = true;
        PIC_ActivateIRQ(g_mpu_irq);
    }
    if (g_iq_used < KH_MPU401_QUEUE) {
        Bitu pos = g_iq_used + g_iq_pos;
        if (g_iq_pos >= KH_MPU401_QUEUE) g_iq_pos -= KH_MPU401_QUEUE;
        if (pos >= KH_MPU401_QUEUE) pos -= KH_MPU401_QUEUE;
        g_iq_used++;
        g_iq[pos] = data;
    }
}

static void KH_IClrQueue() {
    g_iq_used = 0;
    g_iq_pos = 0;
}

static void KH_IReset() {
    /* 원본 MPU401.cpp:642 MPU401_Reset (intelligent=true 가정) */
    PIC_DeActivateIRQ(g_mpu_irq);
    g_mode = KH_INTELLIGENT;
    (void)*(volatile const char*)"kh_hook_intelligent"; /* K-015a: hook 표식 (exe/libmain 잔존 확인용, 동작 없음) */
    PIC_RemoveEvents(&KH_IMpuEvent);
    PIC_RemoveEvents(&KH_IMpuEOI);
    g_ist.eoi_scheduled = false;
    g_ist.wsd = false;
    g_ist.wsm = false;
    g_ist.conductor = false;
    g_ist.cond_req = false;
    g_ist.cond_set = false;
    g_ist.playing = false;
    g_ist.irq_pending = false;
    g_ist.cmask = 0xff;
    g_ist.amask = g_ist.tmask = 0;
    g_ist.midi_mask = 0xffff;
    g_ist.data_onoff = -1;
    g_ist.command_byte = 0;
    g_ist.block_ack = false;
    g_ick.tempo = 100;
    g_ick.timebase = 120;
    g_ick.tempo_rel = 0x40;
    g_ick.tempo_grad = 0;
    g_ick.clock_to_host = false;
    g_ick.cth_rate = 60;
    g_ick.cth_counter = 0;
    g_ist.req_mask = 0;
    g_icond.counter = 0;
    g_ick.cth_savecount = 0;
    g_icond.type = KH_T_OVERFLOW;
    for (Bitu i = 0; i < 8; i++) { g_iplay[i].type = KH_T_OVERFLOW; g_iplay[i].counter = 0; }
}

static void KH_IMpuIntelligentOut(uint8_t chan) {
    /* 원본 MPU401.cpp:502 MPU401_IntelligentOut — MIDI_RawOutByte -> KH_IMidiOut */
    Bitu val;
    switch (g_iplay[chan].type) {
        case KH_T_OVERFLOW:
            break;
        case KH_T_MARK:
            val = g_iplay[chan].sys_val;
            if (val == 0xfc) {
                KH_IMidiOut((uint8_t)val);
                g_ist.amask &= (uint8_t)~(1 << chan);
                g_ist.req_mask &= (uint16_t)~(1 << chan);
            }
            break;
        case KH_T_MIDI_NORM:
            for (Bitu i = 0; i < g_iplay[chan].vlength; i++)
                KH_IMidiOut(g_iplay[chan].value[i]);
            break;
        default:
            break;
    }
}

static void KH_IUpdateTrack(uint8_t chan) {
    /* 원본 MPU401.cpp:524 UpdateTrack */
    KH_IMpuIntelligentOut(chan);
    if (g_ist.amask & (1 << chan)) {
        g_iplay[chan].vlength = 0;
        g_iplay[chan].type = KH_T_OVERFLOW;
        g_iplay[chan].counter = 0xf0;
        g_ist.req_mask |= (uint16_t)(1 << chan);
    } else {
        if (g_ist.amask == 0 && !g_ist.conductor) g_ist.req_mask |= (uint16_t)(1 << 12);
    }
}

static void KH_IUpdateConductor() {
    /* 원본 MPU401.cpp:535 UpdateConductor */
    for (unsigned int i = 0; i < g_icond.vlength; i++) {
        if (g_icond.value[i] == 0xfc) {
            g_icond.value[i] = 0;
            g_ist.conductor = false;
            g_ist.req_mask &= (uint16_t)~(1 << 9);
            if (g_ist.amask == 0) g_ist.req_mask |= (uint16_t)(1 << 12);
            return;
        }
    }
    g_icond.vlength = 0;
    g_icond.counter = 0xf0;
    g_ist.req_mask |= (uint16_t)(1 << 9);
}

static void KH_IMpuEOIDispatch() {
    /* 원본 MPU401.cpp:586 MPU401_EOIHandlerDispatch */
    if (g_ist.send_now) {
        g_ist.eoi_scheduled = true;
        PIC_AddEvent(&KH_IMpuEOI, 0.06f);
    } else if (!g_ist.eoi_scheduled) KH_IMpuEOI(0);
}

static void KH_IMpuEOI(Bitu /*val*/) {
    /* 원본 MPU401.cpp:594 MPU401_EOIHandler — "F0+i 트랙 데이터 요청"을 큐잉하는 곳 */
    g_ist.eoi_scheduled = false;
    if (g_ist.send_now) {
        g_ist.send_now = false;
        if (g_ist.cond_req) KH_IUpdateConductor();
        else KH_IUpdateTrack(g_ist.channel);
    }
    g_ist.irq_pending = false;
    if (!g_ist.req_mask) return;
    uint8_t i = 0;
    do {
        if (g_ist.req_mask & (1 << i)) {
            KH_IQueueByte((uint8_t)(0xf0 + i));
            g_ist.req_mask &= (uint16_t)~(1 << i);
            break;
        }
    } while ((i++) < 16);
}

static void KH_IMpuEvent(Bitu /*val*/) {
    /* 원본 MPU401.cpp:554 MPU401_Event */
    if (g_mode == KH_UART) return;
    if (g_ist.irq_pending) goto next_event;
    if (g_ist.playing) {
        for (uint8_t i = 0; i < 8; i++) {
            if (g_ist.amask & (1 << i)) {
                g_iplay[i].counter--;
                if (g_iplay[i].counter <= 0) KH_IUpdateTrack(i);
            }
        }
        if (g_ist.conductor) {
            g_icond.counter--;
            if (g_icond.counter <= 0) KH_IUpdateConductor();
        }
    }
    if (g_ick.clock_to_host) {
        g_ick.cth_counter++;
        if (g_ick.cth_counter >= g_ick.cth_rate) {
            g_ick.cth_counter = 0;
            g_ist.req_mask |= (uint16_t)(1 << 13);
        }
    }
    if (!g_ist.irq_pending && g_ist.req_mask) KH_IMpuEOI(0);
next_event:
    PIC_AddEvent(&KH_IMpuEvent, KH_MPU401_TIMECONSTANT / ((g_ick.tempo * g_ick.timebase * g_ick.tempo_rel) / 0x40));
}

static void KH_IWriteCommand(Bitu port, Bitu val) {
    /* 원본 MPU401.cpp:138 MPU401_WriteCommand (intelligent 분기, MIDI_RawOutByte 그대로 KH_IMidiOut) */
    (void)port;
    if (g_ist.reset) {
        if (g_ist.cmd_pending || val != 0xff) {
            g_ist.cmd_pending = val + 1;
            return;
        }
        g_ist.reset = false;
    }
    if (val <= 0x2f) {
        switch (val & 3) {
            case 1: { KH_IMidiOut(0xfc); g_ick.cth_savecount = g_ick.cth_counter; break; }
            case 2: { KH_IMidiOut(0xfa); g_ick.cth_counter = g_ick.cth_savecount = 0; break; }
            case 3: { KH_IMidiOut(0xfb); g_ick.cth_counter = g_ick.cth_savecount; break; }
        }
        switch (val & 0xc) {
            case 0x4: /* Stop */
                if (g_ist.playing && !g_ick.clock_to_host)
                    PIC_RemoveEvents(&KH_IMpuEvent);
                g_ist.playing = false;
                for (uint8_t i = 0xb0; i < 0xbf; i++) {
                    KH_IMidiOut(i);
                    KH_IMidiOut(0x7b);
                    KH_IMidiOut(0);
                }
                break;
            case 0x8: /* Play */
                if (!g_ist.playing && !g_ick.clock_to_host)
                    PIC_AddEvent(&KH_IMpuEvent, KH_MPU401_TIMECONSTANT / ((g_ick.tempo * g_ick.timebase * g_ick.tempo_rel) / 0x40));
                g_ist.playing = true;
                KH_IClrQueue();
                break;
        }
    } else if (val >= 0xa0 && val <= 0xa7) { /* Request play counter */
        if (g_ist.cmask & (1 << (val & 7))) KH_IQueueByte((uint8_t)g_iplay[val & 7].counter);
    } else if (val >= 0xd0 && val <= 0xd7) { /* Send data — K-018l 몽환야상곡이 쓴 "Want To Send Data" 계열 */
        g_ist.old_chan = g_ist.channel;
        g_ist.channel = (uint8_t)(val & 7);
        g_ist.wsd = true;
        g_ist.wsm = false;
        g_ist.wsd_start = true;
    } else {
        switch (val) {
            case 0xdf: /* Send system message */
                g_ist.wsd = false;
                g_ist.wsm = true;
                g_ist.wsd_start = true;
                break;
            case 0x8e: /* Conductor */
                g_ist.cond_set = false;
                break;
            case 0x8f:
                g_ist.cond_set = true;
                break;
            case 0x94: /* Clock to host */
                if (g_ick.clock_to_host && !g_ist.playing)
                    PIC_RemoveEvents(&KH_IMpuEvent);
                g_ick.clock_to_host = false;
                break;
            case 0x95:
                if (!g_ick.clock_to_host && !g_ist.playing)
                    PIC_AddEvent(&KH_IMpuEvent, KH_MPU401_TIMECONSTANT / ((g_ick.tempo * g_ick.timebase * g_ick.tempo_rel) / 0x40));
                g_ick.clock_to_host = true;
                break;
            case 0xc2: g_ick.timebase = 48; break;
            case 0xc3: g_ick.timebase = 72; break;
            case 0xc4: g_ick.timebase = 96; break;
            case 0xc5: g_ick.timebase = 120; break;
            case 0xc6: g_ick.timebase = 144; break;
            case 0xc7: g_ick.timebase = 168; break;
            case 0xc8: g_ick.timebase = 192; break;
            case 0xe0: case 0xe1: case 0xe2: case 0xe4: case 0xe6:
            case 0xe7: case 0xec: case 0xed: case 0xee: case 0xef:
                g_ist.command_byte = val;
                break;
            case 0xab: /* Request and clear recording counter */
                KH_IQueueByte(KH_MSG_MPU_ACK);
                KH_IQueueByte(0);
                return;
            case 0xac: /* Request version */
                KH_IQueueByte(KH_MSG_MPU_ACK);
                KH_IQueueByte(KH_MPU401_VERSION);
                return;
            case 0xad: /* Request revision */
                KH_IQueueByte(KH_MSG_MPU_ACK);
                KH_IQueueByte(KH_MPU401_REVISION);
                return;
            case 0xaf: /* Request tempo */
                KH_IQueueByte(KH_MSG_MPU_ACK);
                KH_IQueueByte(g_ick.tempo);
                return;
            case 0xb1: /* Reset relative tempo */
                g_ick.tempo_rel = 0x40;
                break;
            case 0xb9: /* Clear play map */
            case 0xb8: /* Clear play counters */
                for (uint8_t i = 0xb0; i < 0xbf; i++) {
                    KH_IMidiOut(i);
                    KH_IMidiOut(0x7b);
                    KH_IMidiOut(0);
                }
                for (Bitu i = 0; i < 8; i++) {
                    g_iplay[i].counter = 0;
                    g_iplay[i].type = KH_T_OVERFLOW;
                }
                g_icond.counter = 0;
                g_icond.type = KH_T_OVERFLOW;
                if (!(g_ist.conductor = g_ist.cond_set)) g_ist.cond_req = 0;
                g_ist.amask = g_ist.tmask;
                g_ist.req_mask = 0;
                g_ist.irq_pending = true;
                break;
            case 0xff: /* Reset MPU-401 */
                g_ist.reset = true;
                KH_IReset();
                break;
            case 0x3f: /* UART mode (intelligent 안에서 3F가 오면 UART로 — 자동 분기) */
                g_mode = KH_UART;
                KH_MPU401_ClockStop();
                break;
            default:
                break;
        }
    }
    KH_IQueueByte(KH_MSG_MPU_ACK);
}

static void KH_IWriteData(Bitu port, Bitu val) {
    /* 원본 MPU401.cpp:326 MPU401_WriteData (intelligent 분기, MIDI_RawOutByte -> KH_IMidiOut) */
    (void)port;
    switch (g_ist.command_byte) { /* 0xe# command data */
        case 0x00:
            break;
        case 0xe0: /* Set tempo */
            g_ist.command_byte = 0;
            if (val > 250) val = 250;
            else if (val < 4) val = 4;
            g_ick.tempo = (uint8_t)val;
            return;
        case 0xe1: /* Set relative tempo */
            g_ist.command_byte = 0;
            g_ick.tempo_rel = (uint8_t)val;
            return;
        case 0xe7: /* Set internal clock to host interval */
            g_ist.command_byte = 0;
            g_ick.cth_rate = (uint8_t)(val >> 2);
            return;
        case 0xec: /* Set active track mask */
            g_ist.command_byte = 0;
            g_ist.tmask = (uint8_t)val;
            return;
        case 0xed: /* Set play counter mask */
            g_ist.command_byte = 0;
            g_ist.cmask = (uint8_t)val;
            return;
        case 0xee: /* Set 1-8 MIDI channel mask */
            g_ist.command_byte = 0;
            g_ist.midi_mask &= 0xff00;
            g_ist.midi_mask |= (uint16_t)val;
            return;
        case 0xef: /* Set 9-16 MIDI channel mask */
            g_ist.command_byte = 0;
            g_ist.midi_mask &= 0x00ff;
            g_ist.midi_mask |= (uint16_t)((uint16_t)val << 8);
            return;
        default:
            g_ist.command_byte = 0;
            return;
    }
    static Bitu length = 0, cnt = 0, posd = 0;
    if (g_ist.wsd) { /* Directly send MIDI message */
        if (g_ist.wsd_start) {
            g_ist.wsd_start = 0;
            cnt = 0;
            switch (val & 0xf0) {
                case 0xc0: case 0xd0:
                    g_iplay[g_ist.channel].value[0] = (uint8_t)val;
                    length = 2;
                    break;
                case 0x80: case 0x90: case 0xa0: case 0xb0: case 0xe0:
                    g_iplay[g_ist.channel].value[0] = (uint8_t)val;
                    length = 3;
                    break;
                case 0xf0:
                    g_ist.wsd = 0;
                    g_ist.channel = g_ist.old_chan;
                    return;
                default: /* MIDI with running status */
                    cnt++;
                    KH_IMidiOut(g_iplay[g_ist.channel].value[0]);
            }
        }
        if (cnt < length) { KH_IMidiOut((uint8_t)val); cnt++; }
        if (cnt == length) {
            g_ist.wsd = 0;
            g_ist.channel = g_ist.old_chan;
        }
        return;
    }
    if (g_ist.wsm) { /* Directly send system message */
        if (val == KH_MSG_EOX) { KH_IMidiOut(KH_MSG_EOX); g_ist.wsm = 0; return; }
        if (g_ist.wsd_start) {
            g_ist.wsd_start = 0;
            cnt = 0;
            switch (val) {
                case 0xf2: { length = 3; break; }
                case 0xf3: { length = 2; break; }
                case 0xf6: { length = 1; break; }
                case 0xf0: { length = 0; break; }
                default:
                    length = 0;
            }
        }
        if (!length || cnt < length) { KH_IMidiOut((uint8_t)val); cnt++; }
        if (cnt == length) g_ist.wsm = 0;
        return;
    }
    if (g_ist.cond_req) { /* Command */
        switch (g_ist.data_onoff) {
            case -1:
                return;
            case 0: /* Timing byte */
                g_icond.vlength = 0;
                if (val < 0xf0) g_ist.data_onoff++;
                else {
                    g_ist.data_onoff = -1;
                    KH_IMpuEOIDispatch();
                    return;
                }
                if (val == 0) g_ist.send_now = true;
                else g_ist.send_now = false;
                g_icond.counter = (Bits)val;
                break;
            case 1: /* Command byte #1 */
                g_icond.type = KH_T_COMMAND;
                if (val == 0xf8 || val == 0xf9) g_icond.type = KH_T_OVERFLOW;
                g_icond.value[g_icond.vlength] = (uint8_t)val;
                g_icond.vlength++;
                if ((val & 0xf0) != 0xe0) KH_IMpuEOIDispatch();
                else g_ist.data_onoff++;
                break;
            case 2: /* Command byte #2 */
                g_icond.value[g_icond.vlength] = (uint8_t)val;
                g_icond.vlength++;
                KH_IMpuEOIDispatch();
                break;
        }
        return;
    }
    switch (g_ist.data_onoff) { /* Data */
        case -1:
            return;
        case 0: /* Timing byte */
            if (val < 0xf0) g_ist.data_onoff = 1;
            else {
                g_ist.data_onoff = -1;
                KH_IMpuEOIDispatch();
                return;
            }
            if (val == 0) g_ist.send_now = true;
            else g_ist.send_now = false;
            g_iplay[g_ist.channel].counter = (Bits)val;
            break;
        case 1: /* MIDI */
            g_iplay[g_ist.channel].vlength++;
            posd = g_iplay[g_ist.channel].vlength;
            if (posd == 1) {
                switch (val & 0xf0) {
                    case 0xf0: /* System message or mark */
                        if (val > 0xf7) {
                            g_iplay[g_ist.channel].type = KH_T_MARK;
                            g_iplay[g_ist.channel].sys_val = (uint8_t)val;
                            length = 1;
                        } else {
                            g_iplay[g_ist.channel].type = KH_T_MIDI_SYS;
                            g_iplay[g_ist.channel].sys_val = (uint8_t)val;
                            length = 1;
                        }
                        break;
                    case 0xc0: case 0xd0: /* MIDI Message */
                        g_iplay[g_ist.channel].type = KH_T_MIDI_NORM;
                        length = g_iplay[g_ist.channel].length = 2;
                        break;
                    case 0x80: case 0x90: case 0xa0: case 0xb0: case 0xe0:
                        g_iplay[g_ist.channel].type = KH_T_MIDI_NORM;
                        length = g_iplay[g_ist.channel].length = 3;
                        break;
                    default: /* MIDI data with running status */
                        posd++;
                        g_iplay[g_ist.channel].vlength++;
                        g_iplay[g_ist.channel].type = KH_T_MIDI_NORM;
                        length = g_iplay[g_ist.channel].length;
                        break;
                }
            }
            if (!(posd == 1 && val >= 0xf0)) g_iplay[g_ist.channel].value[posd - 1] = (uint8_t)val;
            if (posd == length) KH_IMpuEOIDispatch();
    }
}

/* ---- 포트 핸들러 (모드 분기) ---- */

void KH_MPU401_WriteData(Bitu port, Bitu val, Bitu iolen) {
    (void)port;
    (void)iolen;
    kh_mpu018m::ev("WD0", (unsigned)(val & 0xFFu)); /* K-018m: E0D0 쓰기 추적 */
    if (g_mode == KH_UART) {
        int rc = kh_midi_byte_sel((unsigned char)(val & 0xFFu));
        if (rc > 0) kh_mpu401_seen.store(1u, std::memory_order_relaxed);
        return;
    }
    KH_IWriteData(port, val);
}

void KH_MPU401_WriteCommand(Bitu port, Bitu val, Bitu iolen) {
    (void)port;
    (void)iolen;
    unsigned char c = (unsigned char)(val & 0xFFu);
    kh_mpu018m::ev("WC2", (unsigned)c); /* K-018m: E0D2 쓰기 추적 */
    if (c == 0xFFu) {
        /* 리셋은 양쪽 모드에서 intelligent 진입 (cf. original MPU401_Reset, intelligent=true).
         * K-018l 드라이버가 FF 뒤 ACK를 기다리므로 FE를 바로 큐잉한다(원본은 진입 전
         * 모드가 UART면 ACK을 생략하나, 0xBF에서 멈추는 쪽이 더 해롭다). */
        KH_MPU401_ClockStop();
        g_clock_to_host = 0;
        KH_IReset();
        KH_IQueueByte(KH_MSG_MPU_ACK);
        return;
    }
    if (c == 0x3Fu) {
        /* UART 모드 진입 (cf. original case 0x3f). UART 게임·COM 시험 경로 그대로. */
        g_mode = KH_UART;
        KH_MPU401_ClockStop();
        g_clock_to_host = 0;
        g_ack_pending = 1; /* FE 1바이트 (0013과 같은 ACK 동작) */
        return;
    }
    if (g_mode == KH_UART) {
        /* K-018e UART 명령 처리 그대로 (0x95/0x94/0x0A/0x05 + 매 바이트 FE). */
        if (c == 0x95u) g_clock_to_host = 1;
        else if (c == 0x94u) g_clock_to_host = 0;
        else if (c == 0x0Au) { g_playing = 1; if (g_clock_to_host) PIC_AddEvent(&KH_MPU401_ClockTick, (pic_tickindex_t)10.0); }
        else if (c == 0x05u) KH_MPU401_ClockStop();
        g_ack_pending = 1; /* K-018e(0013 확장): 매 명령 바이트에 FE 큐잉 */
        return;
    }
    KH_IWriteCommand(port, val);
}

Bitu KH_MPU401_ReadStatus(Bitu port, Bitu iolen) {
    (void)port;
    (void)iolen;
    Bitu rv;
    if (g_mode == KH_UART) {
        if (g_ack_pending || g_clk_pending) rv = (Bitu)0x3Fu;
        else rv = (Bitu)0xBFu;
        kh_mpu018m::ev("RS2", (unsigned)rv); /* K-018m: E0D2 읽기 추적 */
        return rv;
    }
    /* 원본 MPU401.cpp:126 MPU401_ReadStatus */
    uint8_t st = 0x3f;
    if (g_ist.cmd_pending) st |= 0x40;
    if (!g_iq_used) st |= 0x80;
    rv = (Bitu)st;
    kh_mpu018m::ev("RS2", (unsigned)rv); /* K-018m: E0D2 읽기 추적 */
    return rv;
}

Bitu KH_MPU401_ReadData(Bitu port, Bitu iolen) {
    (void)port;
    (void)iolen;
    Bitu rv;
    if (g_mode == KH_UART) {
        if (g_ack_pending) { g_ack_pending = 0; rv = (Bitu)0xFEu; }
        else if (g_clk_pending) { g_clk_pending = 0; rv = (Bitu)0xF8u; }
        else rv = (Bitu)0xFEu;
        kh_mpu018m::ev("RD0", (unsigned)rv); /* K-018m: E0D0 읽기 추적 */
        return rv;
    }
    /* 원본 MPU401.cpp:293 MPU401_ReadData */
    uint8_t ret = KH_MSG_MPU_ACK;
    if (g_iq_used) {
        if (g_iq_pos >= KH_MPU401_QUEUE) g_iq_pos -= KH_MPU401_QUEUE;
        ret = g_iq[g_iq_pos];
        g_iq_pos++;
        g_iq_used--;
    }
    if (g_iq_used == 0) PIC_DeActivateIRQ(g_mpu_irq);
    if (ret >= 0xf0 && ret <= 0xf7) { /* MIDI data request (F0~F7 트랙 요청) */
        g_ist.channel = (uint8_t)(ret & 7);
        g_ist.data_onoff = 0;
        g_ist.cond_req = false;
    }
    if (ret == KH_MSG_MPU_COMMAND_REQ) {
        g_ist.data_onoff = 0;
        g_ist.cond_req = true;
        if (g_icond.type != KH_T_OVERFLOW) {
            g_ist.block_ack = true;
            KH_IWriteCommand(0, g_icond.value[0]);
            if (g_ist.command_byte) KH_IWriteData(0, g_icond.value[1]);
        }
        g_icond.type = KH_T_OVERFLOW;
    }
    if (ret == KH_MSG_MPU_END || ret == KH_MSG_MPU_CLOCK || ret == KH_MSG_MPU_ACK) {
        g_ist.data_onoff = -1;
        KH_IMpuEOIDispatch();
    }
    kh_mpu018m::ev("RD0", (unsigned)ret); /* K-018m: E0D0 읽기 추적 (F0~F7 트랙 요청 포함) */
    return (Bitu)ret;
}

} /* namespace */

/* K-018m: 원본은 설정된 mpu.irq를 돌려준다. UART 훅 시절 -1을 돌려주던 자리. */
int MPU401_GetIRQ() { return (int)g_mpu_irq; }

void MPU401_Init() {
    IO_RegisterWriteHandler((Bitu)0xE0D0u, &KH_MPU401_WriteData, IO_MB);
    IO_RegisterWriteHandler((Bitu)0xE0D2u, &KH_MPU401_WriteCommand, IO_MB);
    IO_RegisterReadHandler((Bitu)0xE0D0u, &KH_MPU401_ReadData, IO_MB);
    IO_RegisterReadHandler((Bitu)0xE0D2u, &KH_MPU401_ReadStatus, IO_MB);
    struct kh_mpu401_begin_arg arg;
    arg.resolved = (int)KH_MIDI_BE_GM;
    arg.sf_name = NULL;
    arg.sf_dir = NULL; /* K-011c: exe 옆 soundfonts — begin()이 exe 기준으로 해결, miss면 무음+로그 1줄 (K-008b 폴백 유지) */
    /* K-014: 초기화 순서 확정 — 1) arg.rate=0 2) mixer 설정 "rate"(예비값,
     * MPU401_Init이 MIXER_Init보다 먼저라 이 값으로 먼저 연다) 3) begin()은
     * g_rate(MIXER_Init이 넘긴 실제 freq)를 arg->rate보다 먼저 쓴다 4) MIXER_Init
     * 꼬리의 kh_fluid_set_rate가 실제 freq로 확정한다. 둘 다 없으면 0 = 기본값. */
    arg.rate = 0;
    if (control != NULL) {
        Section_prop *sec = static_cast<Section_prop *>(control->GetSection("mixer"));
        if (sec != NULL) {
            int r = sec->Get_int("rate");
            if (r >= 8000 && r <= 192000) arg.rate = (unsigned)r;
        }
        Section_prop *msec = static_cast<Section_prop *>(control->GetSection("midi"));
        if (msec != NULL) {
            int x = msec->Get_int("mpuirq");
            if (x >= 2 && x <= 15) g_mpu_irq = (unsigned)x; /* K-018e: 원본과 같은 mpuirq (PC-98 기본 6) */
        }
    }
    PIC_SetIRQMask(g_mpu_irq, true); /* K-018e: 원본과 같이 마스크 (MMD가 직접 연다. Init_PIC이 먼저라 순서 안전) */
    KH_IReset(); /* intelligent 기본 상태 (cf. original MPU401_Reset) */
    kh_mpu401_begin(&arg); /* GM slot; a missed load keeps the synth open (K-008b) */
}

void MIDI_Init() {
    MPU401_Init(); /* single MIDI path: the MPU-401 hook above */
}

#endif /* KH_USE_FLUIDSYNTH */
