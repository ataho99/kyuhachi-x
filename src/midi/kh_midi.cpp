/* kh_midi.cpp -- K-066 dispatcher bodies: one open backend at a time.
 *
 * Compiled only when KH_USE_FLUIDSYNTH is defined (dispatcher rides on the
 * existing MIDI build gate; without KH_USE_MT32 every MT-32 request falls
 * back to GM with the same note). GM calls reach the fluid backend through
 * the exact same function sequence as before, so GM output is unchanged.
 */
#ifdef KH_USE_FLUIDSYNTH

#include "midi/kh_midi.h"

#include <cstdio>
#include <mutex> /* K-075: g_cur/g_want 선택 상태 + 백엔드 전환을 오디오 콜백과 직렬화 */
#include <vector>
#if defined(_WIN32)   /* K-173: exttest 환경변수 읽기/쓰기 */
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

#if defined(__ANDROID__)
#include <android/log.h> /* K-093b: 안드 stderr는 null FILE*라 FORTIFY abort — 안드 로그로 */
#endif

namespace {

/* K-075: 디스패처 뮤텍스. render/data/byte와 begin/end/apply가 g_cur를 두고
 * 경쟁하지 않게 모든 public 진입에서 잠근다. 잠금 순서는 항상
 * 디스패처 -> 백엔드(fluid/mt32 내부 뮤텍스)이며 역방향 호출은 없다. */
static std::recursive_mutex d_mu;

int g_cur = KH_SYNTH_GM;      /* open backend: GM(0) or MT-32 engine(1). K-083: CM-32L값도 같은 엔진 */
int g_want = KH_SYNTH_GM;     /* last requested value: 0 GM, 1 MT-32, 2 CM-32L (K-083), 3 EXT (K-173) */
int g_fell_back = 0;          /* MT-32/CM-32L asked, GM sounding (no ROM) */
bool g_paused = false;        /* K-077: menu/background open -> MIDI render mute */
char g_note[256] = { 0 };
#if defined(_WIN32)           /* K-173: 외부 장치 선택·폴백 안내 (윈도만) */
std::string g_extdev;         /* settings midi_extdev 원문 */
std::string g_ext_opened;     /* 마지막으로 열린 장치 원문 (바뀌면 다시 연다) */
char g_ext_note[256] = { 0 };
#endif

/* K-085: 게스트 SysEx + 채널 상태 기억 (음원 전환 뒤 재전송용). 상한 초과 시 가장
 * 오래된 SysEx부터 버리고 로그. 잠금은 d_mu (호출자는 이미 잡고 있음). */
static const size_t K85_SYSEX_MAX_MSGS = 128;
static const size_t K85_SYSEX_MAX_BYTES = 65536;
static std::vector<std::vector<unsigned char> > g_sxmem;
static size_t g_sxmem_bytes = 0;
struct K85Ch { bool pc, cc7, cc10, cc11, bend; unsigned char pcv, cc7v, cc10v, cc11v; unsigned char bend_lsb, bend_msb; K85Ch() : pc(false), cc7(false), cc10(false), cc11(false), bend(false), pcv(0), cc7v(100), cc10v(64), cc11v(127), bend_lsb(0), bend_msb(64) {} };
static K85Ch g_ch[16];
/* 파서 상태 (running status 포함). data/byte 모두 여기로 흘려 기억만 한다. */
static bool g_in_sx = false;
static std::vector<unsigned char> g_in_sxbuf;
static int g_rs = -1; /* running channel status 0x80..0xEF, -1 = 없음 */
static unsigned char g_pb[2];
static int g_pn = 0, g_pneed = 0;

static int k85_msg_len(int st) {
    int hi = st & 0xF0;
    if (hi == 0xC0 || hi == 0xD0) return 1;
    if (hi == 0x80 || hi == 0x90 || hi == 0xA0 || hi == 0xB0 || hi == 0xE0) return 2;
    return 0;
}

static bool k85_is_mt32_sysex(const std::vector<unsigned char> &m) {
    /* Roland MT-32 SysEx: F0 41 dev 16 ... F7 (모델ID 16h). GM에는 보내지 않는다. */
    if (m.size() < 5) return false;
    return m[0] == 0xF0 && m[1] == 0x41 && m[3] == 0x16 && m.back() == 0xF7;
}

static void k85_store_sysex(const std::vector<unsigned char> &m) {
    if (m.size() < 2 || m.front() != 0xF0 || m.back() != 0xF7) return;
    for (size_t i = 0; i < g_sxmem.size(); i++) if (g_sxmem[i] == m) return;   /* K-094: 동일 SysEx 중복 기억 방지(전환 재시작 재전송이 불어나지 않게) */
    while (g_sxmem.size() >= K85_SYSEX_MAX_MSGS || g_sxmem_bytes + m.size() > K85_SYSEX_MAX_BYTES) {
        if (g_sxmem.empty()) break;
        g_sxmem_bytes -= g_sxmem.front().size();
        g_sxmem.erase(g_sxmem.begin());
#ifdef __ANDROID__
        __android_log_print(ANDROID_LOG_INFO, "kh_midi", "K085 sysex mem full, drop oldest"); /* K-093b */
#else
        fprintf(stderr, "K085 sysex mem full, drop oldest\n");
#endif
    }
    g_sxmem.push_back(m);
    g_sxmem_bytes += m.size();
}

/* d_mu 보유 중 호출. 한 바이트를 파서에 먹여 SysEx/채널 상태를 기억한다. */
static void k85_feed(unsigned char b) {
    if (b >= 0xF8) return; /* realtime: 기억 안 함 */
    if (b == 0xF0) { g_in_sx = true; g_in_sxbuf.clear(); g_in_sxbuf.push_back(b); g_rs = -1; g_pn = 0; g_pneed = 0; return; }
    if (g_in_sx) {
        if (b >= 0x80 && b <= 0xF7 && b != 0xF7) {
            /* SysEx 안 비-realtime 상태 바이트: 비정상 종료로 버린다 */
            g_in_sx = false; g_in_sxbuf.clear();
            /* 아래 채널/시스템 처리로 계속 */
        } else {
            g_in_sxbuf.push_back(b);
            if (g_in_sxbuf.size() > 4096) { g_in_sx = false; g_in_sxbuf.clear();
#ifdef __ANDROID__
                __android_log_print(ANDROID_LOG_INFO, "kh_midi", "K085 sysex over 4KB, drop"); /* K-093b */
#else
                fprintf(stderr, "K085 sysex over 4KB, drop\n");
#endif
                return; }
            if (b == 0xF7) { k85_store_sysex(g_in_sxbuf); g_in_sx = false; g_in_sxbuf.clear(); }
            return;
        }
    }
    if (b >= 0xF0) { g_rs = -1; g_pn = 0; g_pneed = 0; return; } /* F1..F7 시스템 공용 */
    if (b >= 0x80) { g_rs = b; g_pneed = k85_msg_len(b); g_pn = 0; return; }
    if (g_rs < 0 || g_pneed <= 0) return;
    g_pb[g_pn++] = b;
    if (g_pn < g_pneed) return;
    int st = g_rs, hi = st & 0xF0, ch = st & 0x0F;
    if (hi == 0xC0) { g_ch[ch].pc = true; g_ch[ch].pcv = g_pb[0] & 0x7F; }
    else if (hi == 0xB0) { unsigned char cc = g_pb[0], v = g_pb[1] & 0x7F; if (cc == 7) { g_ch[ch].cc7 = true; g_ch[ch].cc7v = v; } else if (cc == 10) { g_ch[ch].cc10 = true; g_ch[ch].cc10v = v; } else if (cc == 11) { g_ch[ch].cc11 = true; g_ch[ch].cc11v = v; } }
    else if (hi == 0xE0) { g_ch[ch].bend = true; g_ch[ch].bend_lsb = g_pb[0] & 0x7F; g_ch[ch].bend_msb = g_pb[1] & 0x7F; }
    g_pn = 0; /* running status 유지 */
}

static void k85_replay_locked(void) {
    /* d_mu 보유 + 새 신스 열림 직후. MT-32/CM-32L에는 SysEx 전부, GM에는
     * MT-32 SysEx 제외. 이어서 채널 상태(PC·CC7/10/11·bend). */
    bool mt = (g_cur == KH_SYNTH_MT32);
#if defined(_WIN32)
    bool ext = (g_cur == KH_SYNTH_EXT);
#else
    bool ext = false;
#endif
    for (size_t i = 0; i < g_sxmem.size(); i++) {
        const std::vector<unsigned char> &m = g_sxmem[i];
        if (!mt && !ext && k85_is_mt32_sysex(m)) continue;
        const char *p = (const char *)&m[0];
        int len = (int)m.size();
        if (mt) {
#ifdef KH_USE_MT32
            kh_mt32_sysex(p, len);
#endif
#if defined(_WIN32)
        } else if (ext) {
            kh_ext_data(&m[0], (unsigned long)m.size());
#endif
        } else {
            kh_fluid_sysex(p, len);
        }
    }
    for (int ch = 0; ch < 16; ch++) {
        const K85Ch &s = g_ch[ch];
#if defined(_WIN32)   /* K-173: 외부 장치에도 채널 상태 재전송 (winmm 바이트) */
        if (ext) {
            unsigned char m3[3];
            if (s.pc) { m3[0] = (unsigned char)(0xC0 | ch); m3[1] = s.pcv; kh_ext_data(m3, 2); }
            if (s.cc7) { m3[0] = (unsigned char)(0xB0 | ch); m3[1] = 7; m3[2] = s.cc7v; kh_ext_data(m3, 3); }
            if (s.cc10) { m3[0] = (unsigned char)(0xB0 | ch); m3[1] = 10; m3[2] = s.cc10v; kh_ext_data(m3, 3); }
            if (s.cc11) { m3[0] = (unsigned char)(0xB0 | ch); m3[1] = 11; m3[2] = s.cc11v; kh_ext_data(m3, 3); }
            if (s.bend) { m3[0] = (unsigned char)(0xE0 | ch); m3[1] = s.bend_lsb; m3[2] = s.bend_msb; kh_ext_data(m3, 3); }
            continue;
        }
#endif
        if (s.pc) { if (mt) {
#ifdef KH_USE_MT32
            kh_mt32_program_change(ch, s.pcv);
#endif
        } else kh_fluid_program_change(ch, s.pcv); }
        if (s.cc7) { if (mt) {
#ifdef KH_USE_MT32
            kh_mt32_cc(ch, 7, s.cc7v);
#endif
        } else kh_fluid_cc(ch, 7, s.cc7v); }
        if (s.cc10) { if (mt) {
#ifdef KH_USE_MT32
            kh_mt32_cc(ch, 10, s.cc10v);
#endif
        } else kh_fluid_cc(ch, 10, s.cc10v); }
        if (s.cc11) { if (mt) {
#ifdef KH_USE_MT32
            kh_mt32_cc(ch, 11, s.cc11v);
#endif
        } else kh_fluid_cc(ch, 11, s.cc11v); }
        if (s.bend) { unsigned char msg[3]; msg[0] = (unsigned char)(0xE0 | ch); msg[1] = s.bend_lsb; msg[2] = s.bend_msb; if (mt) {
#ifdef KH_USE_MT32
            kh_mt32_data(msg, 3);
#endif
        } else kh_mpu401_data(msg, 3); }
    }
#ifdef __ANDROID__
    if (!g_sxmem.empty()) __android_log_print(ANDROID_LOG_INFO, "kh_midi", "K085 replay sysex=%u chstate done be=%s", (unsigned)g_sxmem.size(), mt ? "MT32" : "GM"); /* K-093b */
#else
    if (!g_sxmem.empty()) fprintf(stderr, "K085 replay sysex=%u chstate done be=%s\n", (unsigned)g_sxmem.size(), mt ? "MT32" : (ext ? "EXT" : "GM"));   /* K-173: ext는 비윈도에서 항상 false */
#endif
}

void clear_note(void) { g_note[0] = '\0'; g_fell_back = 0; }
#if defined(_WIN32)   /* K-173 */
void clear_ext_note(void) { g_ext_note[0] = '\0'; }
#endif

void set_note_no_rom(int synth) {
    g_fell_back = 1;
    /* K-083: 값별 폴백 문구. CM-32L값은 자기 ROM 문구, 그 밖(MT-32값·구버전)은 MT-32 문구. */
    const char *msg = (synth == KH_SYNTH_CM32L)
        ? "CM-32L ROM이 없어 기본 GM으로 냅니다"
        : "MT-32 ROM이 없어 기본 GM으로 냅니다";
    snprintf(g_note, sizeof g_note, "%s", msg);
}

static int norm_want(int synth) {
    /* K-083: 1 = MT-32, 2 = CM-32L, 그 밖(음수·3 이상 포함) = GM. 기존 0/1 파일 호환. */
    if (synth == KH_SYNTH_MT32) return KH_SYNTH_MT32;
    if (synth == KH_SYNTH_CM32L) return KH_SYNTH_CM32L;
#if defined(_WIN32)
    /* K-173: 3 = 외부 MIDI 장치 (윈도만). 안드에서는 아래 GM으로. */
    if (synth == KH_SYNTH_EXT) return KH_SYNTH_EXT;
#endif
    return KH_SYNTH_GM;
}

static int is_mt32_family(int synth) {
    return synth == KH_SYNTH_MT32 || synth == KH_SYNTH_CM32L;
}

} /* namespace */

#if defined(_WIN32)   /* K-173: 아래 begin_sel·apply_game에서 쓴다 (정의는 뒤쪽) */
void kh_midi_all_notes_off(void);
#endif

int kh_midi_begin_sel(int synth, const struct kh_mpu401_begin_arg *arg, const char *rom_dir) {
    std::lock_guard<std::recursive_mutex> lk(d_mu); /* K-075 */
    int want = norm_want(synth);
#if defined(_WIN32)   /* K-173: 외부 MIDI 장치 (winmm). 실패하면 내장 GM 폴백 + 안내. */
    if (want == KH_SYNTH_EXT) {
        kh_midi_all_notes_off(); /* 전환 전 열린 쪽 음 걸림 방지 */
        kh_mpu401_end();
#ifdef KH_USE_MT32
        kh_mt32_end();
#endif
        int rc = kh_ext_begin(g_extdev.c_str());
        if (rc == 0) {
            clear_note();
            clear_ext_note();
            g_cur = KH_SYNTH_EXT;
            g_want = KH_SYNTH_EXT;
            g_ext_opened = g_extdev;
            k85_replay_locked(); /* K-085: 전환 뒤 음색 유지 (외부에도 재전송) */
            return 0;
        }
        if (kh_ext_count() <= 0)
            snprintf(g_ext_note, sizeof g_ext_note, "%s", "외부 MIDI 장치 없음, 기본 GM으로 냅니다");
        else
            snprintf(g_ext_note, sizeof g_ext_note, "%s", "외부 MIDI 열기 실패, 기본 GM으로 냅니다");
        kh_ext_end();
        g_cur = KH_SYNTH_GM;
        g_want = KH_SYNTH_EXT;
        int r2 = kh_mpu401_begin(arg);
        if (r2 == 0) k85_replay_locked();
        return r2;
    }
    clear_ext_note();
#endif
    if (!is_mt32_family(want)) {
        clear_note();
        kh_mpu401_end();
#ifdef KH_USE_MT32
        kh_mt32_end();
#endif
#if defined(_WIN32)   /* K-173 */
        g_ext_opened.clear();
#endif
        g_cur = KH_SYNTH_GM;
        g_want = KH_SYNTH_GM;
        int rc = kh_mpu401_begin(arg);
        if (rc == 0) k85_replay_locked(); /* K-085: 전환 뒤 음색 유지 (MT-32 SysEx는 GM에 제외) */
        return rc;
    }
#ifdef KH_USE_MT32
    {
        struct kh_mt32_begin_arg ma;
        ma.rom_dir = rom_dir;
        ma.rate = (arg && arg->rate) ? arg->rate : 0;
        ma.want = want; /* K-083: 1 = mt32우선·없으면cm32l, 2 = cm32l만 */
        kh_mpu401_end();
        kh_mt32_end();
#if defined(_WIN32)   /* K-173 */
        g_ext_opened.clear();
#endif
        int rc = kh_mt32_begin(&ma);
        if (rc == KH_MT32_OK) {
            clear_note();
            g_cur = KH_SYNTH_MT32;
            g_want = want;
            k85_replay_locked(); /* K-085: 전환 뒤 음색 유지 */
            return 0;
        }
        /* NO_ROM or engine failure: same GM path as before (note per value). */
        set_note_no_rom(want);
        kh_mt32_end();
        g_cur = KH_SYNTH_GM;
        g_want = want;
        {
            int r2 = kh_mpu401_begin(arg);
            if (r2 == 0) k85_replay_locked(); /* K-085: 폴백 GM에도 비-MT32 SysEx + 채널 상태 */
            return r2;
        }
    }
#else
    (void)rom_dir;
    /* MT32 build off: GM with the note (same audible result as GM). */
    set_note_no_rom(want);
    kh_mpu401_end();
#if defined(_WIN32)   /* K-173 */
    g_ext_opened.clear();
#endif
    g_cur = KH_SYNTH_GM;
    g_want = want;
    {
        int r2 = kh_mpu401_begin(arg);
        if (r2 == 0) k85_replay_locked();
        return r2;
    }
#endif
}

void kh_midi_apply_game(int synth) {
    std::lock_guard<std::recursive_mutex> lk(d_mu); /* K-075 */
    int want = norm_want(synth);
#if defined(_WIN32)   /* K-173: 외부 — 장치 문자열이 바뀌면 같은 요청값이어도 다시 연다 */
    if (want == KH_SYNTH_EXT) {
        if (want == g_want && g_cur == KH_SYNTH_EXT && kh_ext_ready() == 0 && g_extdev == g_ext_opened) return;
        struct kh_mpu401_begin_arg earg;
        earg.resolved = (int)KH_MIDI_BE_GM;
        earg.sf_name = NULL;
        earg.sf_dir = NULL;
        earg.rate = 0;
        kh_midi_begin_sel(want, &earg, NULL);
        return;
    }
#endif
    if (want == g_want) {
        /* Same request as last time: reopen only when nothing is open
         * (boot already opened GM in MPU401_Init). */
        if (want == KH_SYNTH_GM && kh_fluid_ready() == 0) return;
#ifdef KH_USE_MT32
        /* K-075: MT-32/CM-32L 요청이 ROM 없음으로 GM 폴백된 상태(g_cur==GM)에서는
         * fluid를 매번 해제·재생성하지 않는다. 재생성이 오디오 콜백의
         * render와 경쟁해 c0000005를 냈다. ROM을 나중에 넣으면 게임 재시작
         * (또는 음원 토글)으로 연다. */
        if (is_mt32_family(want)) {
            if (kh_mt32_ready() == 0) return;
            if (g_cur == KH_SYNTH_GM && kh_fluid_ready() == 0) return;
        }
#else
        if (is_mt32_family(want) && g_cur == KH_SYNTH_GM && kh_fluid_ready() == 0) return;
#endif
    }
    struct kh_mpu401_begin_arg arg;
    arg.resolved = (int)KH_MIDI_BE_GM;
    arg.sf_name = NULL;
    arg.sf_dir = NULL;
    arg.rate = 0;
    kh_midi_begin_sel(want, &arg, NULL);
}

int kh_midi_current(void) {
    std::lock_guard<std::recursive_mutex> lk(d_mu); /* K-075 */
    return g_cur;
}

/* K-078: 마지막 요청 백엔드. 로그용 읽기 전용. */
int kh_midi_want(void) {
    std::lock_guard<std::recursive_mutex> lk(d_mu); /* K-075 */
    return g_want;
}

/* K-078: 현재 백엔드 입구 계수 읽기. 오디오 스레드에서 파일 로그를 쓰지 않고
 * 메인 스레드가 읽어 찍는다. 로그를 찍지 않고 값만 돌려준다. */
void kh_midi_count_sel(unsigned long *bytes, unsigned long *noteon) {
    std::lock_guard<std::recursive_mutex> lk(d_mu); /* K-075 */
    unsigned long b = 0, n = 0;
#if defined(_WIN32)   /* K-173 */
    if (g_cur == KH_SYNTH_EXT) {
        kh_ext_counters(&b, &n);
    } else
#endif
    if (g_cur == KH_SYNTH_MT32) {
#ifdef KH_USE_MT32
        kh_mt32_counters(&b, &n);
#endif
    } else {
        kh_fluid_counters(&b, &n);
    }
    if (bytes) *bytes = b;
    if (noteon) *noteon = n;
}

const char *kh_midi_no_rom_note(void) {
    std::lock_guard<std::recursive_mutex> lk(d_mu); /* K-075 */
    return g_fell_back ? g_note : NULL;
}

#if defined(_WIN32)   /* K-173 */
const char *kh_midi_ext_note(void) {
    std::lock_guard<std::recursive_mutex> lk(d_mu); /* K-075 */
    return g_ext_note[0] ? g_ext_note : NULL;
}

void kh_midi_ext_set_device(const char *devconf) {
    std::lock_guard<std::recursive_mutex> lk(d_mu); /* K-075 */
    std::string s = (devconf != NULL) ? devconf : std::string();
    if (s.size() > 96) s.resize(96);
    g_extdev = s;
}

/* K-173: 외부 장치 목록 (UI 표시용). confs[i] 저장값 · raws[i] 원시 이름. */
void kh_midi_ext_lists(std::vector<std::string> &confs, std::vector<std::string> &raws) {
    std::lock_guard<std::recursive_mutex> lk(d_mu); /* K-075 */
    confs.clear(); raws.clear();
    confs.push_back(std::string()); raws.push_back(std::string());
    int n = kh_ext_count();
    for (int i = 0; i < n; i++) {
        char nm[64];
        if (kh_ext_name(i, nm, sizeof nm) != 0) continue;
        char cb[16];
        snprintf(cb, sizeof cb, "%d", i);
        confs.push_back(cb); raws.push_back(nm);
    }
}

/* 열린 백엔드 전부 all-notes-off. mute·리셋 없음 (호출자가 상태 결정). */
void kh_midi_all_notes_off(void) {
    std::lock_guard<std::recursive_mutex> lk(d_mu); /* K-075 */
    kh_fluid_all_notes_off(-1);
#ifdef KH_USE_MT32
    kh_mt32_all_notes_off(-1);
#endif
    kh_ext_all_notes_off(-1); /* 닫혀 있으면 무해 */
}
#endif

/* K-089: 열린 MT-32 액정(munt display state) — 뒤 공백 제거. GM·닫힘은 "".
 * out은 21바이트 이상. 표시 전용 읽기. */
int kh_midi_lcd_text(char *out, unsigned n) {
    std::lock_guard<std::recursive_mutex> lk(d_mu); /* K-075 */
    if (!out || n == 0) return -1;
    out[0] = '\0';
    if (g_cur != KH_SYNTH_MT32) return 0;
#ifdef KH_USE_MT32
    return kh_mt32_lcd_text(out, n);
#else
    return 0;
#endif
}

/* K-088: 열린 MT-32 파트(0..8)의 현재 음색 이름, 없으면 NULL. 표시 전용. */
const char *kh_midi_part_patch_name(int part) {
    std::lock_guard<std::recursive_mutex> lk(d_mu); /* K-075 */
    if (g_cur != KH_SYNTH_MT32 || part < 0 || part > 8) return NULL;
#ifdef KH_USE_MT32
    return kh_mt32_part_patch_name(part);
#else
    return NULL;
#endif
}

int kh_midi_data_sel(const unsigned char *d, unsigned long n) {
    std::lock_guard<std::recursive_mutex> lk(d_mu); /* K-075 */
    if (d && n) for (unsigned long i = 0; i < n; i++) k85_feed(d[i]); /* K-085: SysEx·채널 상태 기억 */
#if defined(_WIN32)   /* K-173 */
    if (g_cur == KH_SYNTH_EXT) {
        return kh_ext_data(d, n);
    }
#endif
    if (g_cur == KH_SYNTH_MT32) {
#ifdef KH_USE_MT32
        return kh_mt32_data(d, n);
#else
        return -1;
#endif
    }
    return kh_mpu401_data(d, n);
}

int kh_midi_byte_sel(unsigned char b) {
    std::lock_guard<std::recursive_mutex> lk(d_mu); /* K-075 */
    k85_feed(b); /* K-085 */
#if defined(_WIN32)   /* K-173 */
    if (g_cur == KH_SYNTH_EXT) {
        return kh_ext_byte(b);
    }
#endif
    if (g_cur == KH_SYNTH_MT32) {
#ifdef KH_USE_MT32
        return kh_mt32_byte(b);
#else
        return -1;
#endif
    }
    return kh_mpu401_byte(b);
}

int kh_midi_render_add_stereo(int16_t *out_lr, int n) {
    std::lock_guard<std::recursive_mutex> lk(d_mu); /* K-075: 오디오 콜백 경로 */
    if (g_paused) return 0; /* K-077: menu open -> MIDI silence (out untouched, still zeroed by caller). FM/PCM/CD path untouched. */
#if defined(_WIN32)   /* K-173: 외부 장치는 믹서에 더할 PCM이 없다 (실기에서 직접 난다) */
    if (g_cur == KH_SYNTH_EXT) return 0;
#endif
    if (g_cur == KH_SYNTH_MT32) {
#ifdef KH_USE_MT32
        return kh_mt32_render_add_stereo(out_lr, n);
#else
        return -1;
#endif
    }
    return kh_fluid_render_add_stereo(out_lr, n);
}

/* K-093c: player-device path (khmp::cb only). No g_paused gate; game mixer
 * behavior above is untouched. */
int kh_midi_render_add_stereo_np(int16_t *out_lr, int n) {
    std::lock_guard<std::recursive_mutex> lk(d_mu); /* K-075: 오디오 콜백 경로 */
#if defined(_WIN32)   /* K-173: 외부 장치는 믹서에 더할 PCM이 없다 */
    if (g_cur == KH_SYNTH_EXT) return 0;
#endif
    if (g_cur == KH_SYNTH_MT32) {
#ifdef KH_USE_MT32
        return kh_mt32_render_add_stereo(out_lr, n);
#else
        return -1;
#endif
    }
    return kh_fluid_render_add_stereo(out_lr, n);
}

void kh_midi_set_rate(unsigned freq) {
    std::lock_guard<std::recursive_mutex> lk(d_mu); /* K-075 */
    kh_fluid_set_rate(freq);
#ifdef KH_USE_MT32
    kh_mt32_set_rate(freq);
#endif
}

int kh_midi_vol_set(int v) {
    std::lock_guard<std::recursive_mutex> lk(d_mu); /* K-075 */
    int r = kh_fluid_vol_midi_set(v);
#ifdef KH_USE_MT32
    kh_mt32_vol_set(v);
#endif
    return r;
}

/* K-109: 저장값 + 열린 백엔드에 즉시 적용. 다음 Begin 때 저장값이 다시 걸린다. */
static int g_fx_rev = 2, g_fx_cho = 2;
void kh_midi_fx_set(int rev, int cho) {
    std::lock_guard<std::recursive_mutex> lk(d_mu); /* K-075 */
    if (rev < 0) rev = 0; if (rev > 3) rev = 3;
    if (cho < 0) cho = 0; if (cho > 3) cho = 3;
    if (rev == g_fx_rev && cho == g_fx_cho) return;   /* K-109: 메뉴 루프 매 프레임 호출 — 바뀔 때만 건드린다 */
    g_fx_rev = rev; g_fx_cho = cho;
    kh_fluid_fx_set(rev, cho);
#ifdef KH_USE_MT32
    kh_mt32_fx_set(rev);
#else
    (void)rev;
#endif
}

int kh_midi_ready_sel(void) {
    std::lock_guard<std::recursive_mutex> lk(d_mu); /* K-075 */
#if defined(_WIN32)   /* K-173 */
    if (g_cur == KH_SYNTH_EXT) {
        return kh_ext_ready();
    }
#endif
    if (g_cur == KH_SYNTH_MT32) {
#ifdef KH_USE_MT32
        return kh_mt32_ready();
#else
        return -1;
#endif
    }
    return kh_fluid_ready();
}

void kh_midi_end_sel(void) {
    std::lock_guard<std::recursive_mutex> lk(d_mu); /* K-075 */
    kh_mpu401_end();
#ifdef KH_USE_MT32
    kh_mt32_end();
#endif
#if defined(_WIN32)   /* K-173 */
    kh_ext_end();
    g_ext_opened.clear();
#endif
    g_cur = KH_SYNTH_GM;
}

void kh_midi_log_count_sel(void) {
    std::lock_guard<std::recursive_mutex> lk(d_mu); /* K-075 */
#if defined(_WIN32)   /* K-173 */
    if (g_cur == KH_SYNTH_EXT) {
        kh_ext_log_count();
        return;
    }
#endif
    if (g_cur == KH_SYNTH_MT32) {
#ifdef KH_USE_MT32
        kh_mt32_log_count();
        return;
#endif
    }
    kh_midi_log_count();
}

void kh_midi_pause(bool on) {
    std::lock_guard<std::recursive_mutex> lk(d_mu); /* K-077: dispatcher -> backend order */
    if ((bool)g_paused == (bool)on) {
        /* Already in state: still clear hanging notes so a double open/close
         * cannot leave a stuck voice. */
    }
    g_paused = on ? true : false;
    /* K-077: original DOSBox-X MPU intelligent Stop / MIDI handler reset sends
     * All notes off on every channel (mpu401.cpp:157-161, midi.cpp:392-401).
     * Same here on both backends so no hanging note resumes. Failures ignored
     * (synth may be closed). */
    kh_fluid_all_notes_off(-1);
#ifdef KH_USE_MT32
    kh_mt32_all_notes_off(-1);
    /* 일시정지·재개에서 시스템 리셋을 하지 않는다: 곡 도중 리셋하면 음색이 0(피아노)으로 돌아가고 게임이 다시 안 보낸다 */
#else
    (void)0;
#endif
#if defined(_WIN32)   /* K-173: 외부 장치도 (열려 있을 때만 winmm으로) */
    kh_ext_all_notes_off(-1);
#endif
}

bool kh_midi_paused(void) {
    std::lock_guard<std::recursive_mutex> lk(d_mu);
    return g_paused;
}

void kh_midi_clear_mem(void) {
    /* K-085: 새 게임 시작 시 기억 비우기. */
    std::lock_guard<std::recursive_mutex> lk(d_mu); /* K-075 */
    g_sxmem.clear(); g_sxmem_bytes = 0;
    for (int i = 0; i < 16; i++) g_ch[i] = K85Ch();
    g_in_sx = false; g_in_sxbuf.clear(); g_rs = -1; g_pn = 0; g_pneed = 0;
}

#if defined(_WIN32)   /* K-173: 시험 전용 (uitest exttest 토큰) */
int kh_midi_ext_test(const char *devconf, const char *dumppath, long *off0, long *off1) {
    std::lock_guard<std::recursive_mutex> lk(d_mu); /* K-075 */
    /* 고정 바이트 (결과.md EXPECTED와 같은 순서·같은 값). */
    static const unsigned char gs_reset[] =
        { 0xF0, 0x41, 0x10, 0x42, 0x12, 0x40, 0x00, 0x7F, 0x00, 0x41, 0xF7 };
    static const unsigned char pc0[] = { 0xC0, 0x05 };
    static const unsigned char notes[] =
        { 0x90, 0x3C, 0x40, 0x3E, 0x42, 0x40, 0x44, /* running status 2개 더 */
          0x80, 0x3C, 0x40, 0x91, 0x3C, 0x40, 0x81, 0x3C, 0x40 };
    unsigned char lcd[27];
    { /* Roland LCD 비슷 SysEx: F0 41 10 42 12 10 00 00 + 17자 + 체크섬 + F7 */
        static const char txt[17] = { 'K', 'Y', 'U', 'H', 'A', 'C', 'H', 'I',
                                      '-', 'E', 'X', 'T', '-', 'T', 'E', 'S', 'T' };
        unsigned char head[8] = { 0xF0, 0x41, 0x10, 0x42, 0x12, 0x10, 0x00, 0x00 };
        int sum = 0x10 + 0x00 + 0x00;
        for (int i = 0; i < 8; i++) lcd[i] = head[i];
        for (int i = 0; i < 17; i++) { lcd[8 + i] = (unsigned char)txt[i]; sum += txt[i]; }
        lcd[25] = (unsigned char)((128 - (sum % 128)) & 0x7F);
        lcd[26] = 0xF7;
    }
    char oldenv[260] = { 0 };
    { DWORD n = GetEnvironmentVariableA("KH_EXT_DUMP", oldenv, sizeof oldenv - 1);
      if (n >= sizeof oldenv - 1) oldenv[0] = '\0'; }
    if (dumppath && *dumppath) SetEnvironmentVariableA("KH_EXT_DUMP", dumppath);
    g_extdev = (devconf != NULL) ? devconf : std::string();
    struct kh_mpu401_begin_arg arg;
    arg.resolved = (int)KH_MIDI_BE_GM;
    arg.sf_name = NULL; arg.sf_dir = NULL; arg.rate = 0;
    kh_midi_begin_sel(KH_SYNTH_EXT, &arg, NULL);
    /* 폴백 GM 열림이 아니라 외부 열림 자체를 본다 (실패해도 GM은 열려 있음). */
    int opened = (g_cur == KH_SYNTH_EXT && kh_midi_ready_sel() == 0) ? 1 : 0;
    long o0 = 0, o1 = 0;
    if (opened) {
        o0 = kh_ext_dump_pos();
        kh_midi_data_sel(gs_reset, sizeof gs_reset);
        kh_midi_data_sel(pc0, sizeof pc0);
        kh_midi_data_sel(notes, sizeof notes);
        kh_midi_data_sel(lcd, sizeof lcd);
        o1 = kh_ext_dump_pos();
    }
    if (off0) *off0 = o0;
    if (off1) *off1 = o1;
    unsigned long b = 0, n = 0;
    kh_midi_count_sel(&b, &n);
    const char *nn = kh_midi_ext_note();
#ifndef __ANDROID__
    fprintf(stderr, "K173 EXTTEST open=%d dev=[%s] dump=[%s] off0=%ld off1=%ld bytes=%lu noteon=%lu note=[%s]\n",
            opened, devconf ? devconf : "", dumppath ? dumppath : "",
            o0, o1, b, n, nn ? nn : "-");
    fflush(stderr);
#endif
    kh_midi_end_sel();
    if (oldenv[0]) SetEnvironmentVariableA("KH_EXT_DUMP", oldenv);
    else SetEnvironmentVariableA("KH_EXT_DUMP", NULL);
    return opened ? 0 : -1;
}
#endif

#endif /* KH_USE_FLUIDSYNTH */
