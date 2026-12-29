#ifndef KH_ZZDIAG
#define KH_ZZDIAG 1
#endif

#include "dosbox.h"
#include "logging.h"
#include "setup.h"
#include "video.h"
#include "pic.h"
#include "vga.h"
#include "inout.h"
#include "programs.h"
#include "support.h"
#include "setup.h"
#include "timer.h"
#include "mem.h"
#include "util_units.h"
#include "control.h"
#include "pc98_cg.h"
#include "pc98_dac.h"
#include "pc98_gdc.h"
#include "pc98_gdc_const.h"
#include "joystick.h"
#include "regs.h"
#include "mixer.h"
#include "callback.h"
#include "kh_probe.h" /* M18 PROBE */

#include <assert.h>
#include <string.h>
#include <stdlib.h>
#include <string>
#include <stdio.h>

using namespace std;

#if defined(_MSC_VER)
# pragma warning(disable:4244) /* const fmath::local::uint64_t to double possible loss of data */
#endif

#include <map>

#include "np2glue.h"
#include <ctype.h>
#include "cpu.h"
#include "paging.h"
#include "../src/cpu/lazyflags.h"

MixerChannel *pc98_mixer = NULL;

NP2CFG pccore;

extern "C" void pcm86io_setid(unsigned int baseio);

extern unsigned char pc98_mem_msw_m[8];
bool pc98_soundbios_rom_load = true;
bool pc98_soundbios_enabled = false;

extern "C" unsigned char *CGetMemBase() {
    return MemBase;
}

extern "C" void sound_sync(void) {
    if (pc98_mixer) pc98_mixer->FillUp();
}

extern "C" void _TRACEOUT(const char *fmt,...) {
    va_list va;
    char tmp[512];

    va_start(va,fmt);

    vsnprintf(tmp,sizeof(tmp),fmt,va);
    LOG_MSG("PC98FM TRACEOUT: %s",tmp);

    va_end(va);
}

void getbiospath(OEMCHAR *path, const OEMCHAR *fname, int maxlen) {
    LOG_MSG("PC98FM getbiospath fname='%s'",fname);
    snprintf(path,(size_t)maxlen,"%s",fname);
}

enum {
	JOY_UP_BIT		    = (1u << 0u),
	JOY_DOWN_BIT		= (1u << 1u),
	JOY_LEFT_BIT		= (1u << 2u),
	JOY_RIGHT_BIT		= (1u << 3u),
	JOY_RAPIDBTN1_BIT	= (1u << 4u),
	JOY_RAPIDBTN2_BIT	= (1u << 5u),
	JOY_BTN1_BIT		= (1u << 6u),
	JOY_BTN2_BIT		= (1u << 7u)
};


REG8 joymng_getstat(void) {
    unsigned char r = 0xFF;

    if (JOYSTICK_IsEnabled(0)) {
        if (JOYSTICK_GetButton(0,0))
            r &= ~JOY_BTN1_BIT;
        if (JOYSTICK_GetButton(0,1))
            r &= ~JOY_BTN2_BIT;

        float x = JOYSTICK_GetMove_X(0);
        float y = JOYSTICK_GetMove_Y(0);

        if (x >= 0.5)
            r &= ~JOY_RIGHT_BIT;
        else if (x <= -0.5)
            r &= ~JOY_LEFT_BIT;

        if (y >= 0.5)
            r &= ~JOY_DOWN_BIT;
        else if (y <= -0.5)
            r &= ~JOY_UP_BIT;
    }

    return r;
}

REG8 keystat_getjoy(void) {
    return 0xFF;
}

struct CBUS4PORT {
    IOINP       inp;
    IOOUT       out;

    CBUS4PORT() : inp(NULL), out(NULL) { }
};

static std::map<UINT,CBUS4PORT> cbuscore_map;

void pc98_fm86_write(Bitu port,Bitu val,Bitu iolen) {
    (void)iolen;//UNUSED
    KH_PROBE('W', port, val); /* M18 PROBE 쓰기 (값=파라미터, 동작 불변) */
    const auto &cbusm = cbuscore_map[port];
    const auto &func = cbusm.out;
    if (func) func(port,val);
}

Bitu pc98_fm86_read(Bitu port,Bitu iolen) {
    (void)iolen;//UNUSED
    KH_PROBE_NOVAL('R', port); /* M18 PROBE 읽기: 디스패치 wrapper라 값 미확정 — 값은 slow path 확정 ret로 (설계서) */
    const auto &cbusm = cbuscore_map[port];
    const auto &func = cbusm.inp;
    if (func) return func(port);
    return ~0ul;
}

// four I/O ports, 2 ports apart
void cbuscore_attachsndex(UINT port, const IOOUT *out, const IOINP *inp) {
    LOG_MSG("cbuscore_attachsndex(port=0x%x)",port);

    for (unsigned int i=0;i < 4;i++) {
        auto &cbusm = cbuscore_map[port+(i*2)];

        IO_RegisterReadHandler(port+(i*2),pc98_fm86_read,IO_MB);
        cbusm.inp = inp[i];

        IO_RegisterWriteHandler(port+(i*2),pc98_fm86_write,IO_MB);
        cbusm.out = out[i];
    }
}

void pic_setirq(REG8 irq) {
    PIC_ActivateIRQ(irq);
}

void pic_resetirq(REG8 irq) {
    PIC_DeActivateIRQ(irq);
}

#include "sound.h"
#include "fmboard.h"

#if !defined(OSFREE)
static void avsdrv_check_size(SINT32 size);
static int g_avs_armed = 0;   /* K-138: AVSDRV 대행 작동 중 (INT D9h) */
static uint8_t avsdrv_freq;
static bool avsdrv_play;
extern "C" void pcm86io_setfreq(unsigned char val);
#endif

// wrapper for fmtimer events
void fmport_a(NEVENTITEM item);
void fmport_b(NEVENTITEM item);

static void fmport_a_pic_event(Bitu val) {
    (void)val;//UNUSED
    fmport_a(NULL);
}

static void fmport_b_pic_event(Bitu val) {
    (void)val;//UNUSED
    fmport_b(NULL);
}

// save state support
void *fmport_a_pic_event_PIC_Event = (void*)((uintptr_t)fmport_a_pic_event);
void *fmport_b_pic_event_PIC_Event = (void*)((uintptr_t)fmport_b_pic_event);

extern "C" void pc98_fm_dosbox_fmtimer_setevent(unsigned int n,double dt) {
    PIC_EventHandler func = n ? fmport_b_pic_event : fmport_a_pic_event;

    PIC_RemoveEvents(func);
    PIC_AddEvent(func,dt);
}

extern "C" void pc98_fm_dosbox_fmtimer_clearevent(unsigned int n) {
    PIC_RemoveEvents(n ? fmport_b_pic_event : fmport_a_pic_event);
}

#ifdef KH_ZZDIAG
/* M7 CHRMS: 통로별 섞이기 직전 RMS — 읽기만(출력 불변). MixTemp 델타(=각 getpcm이 더한 값) 제곱합·개수 누적. 오디오 경로에서만 기록, 호스트 CHRMS 줄이 읽음. ch: 0=FM 1=SSG 2=리듬 3=ADPCM 4=PCM86 5=CD-DA(예약·PC-98 믹서 밖이라 0) */
double kh_chrms_sq[6] = {0.0, 0.0, 0.0, 0.0, 0.0, 0.0};
unsigned long long kh_chrms_n[6] = {0ULL, 0ULL, 0ULL, 0ULL, 0ULL, 0ULL};
/* M20 (지시 #5041 묶음1): SSG 음성 스트림(kh_ssgv 믹스 출력) 1초 RMS 누적.
   psggen_voicerender 가산 델타만 잰다. C++ 링키지 (M7 kh_chrms_sq 선례 — 앱이 extern double kh_chrms_ssgv_sq로 읽어
   CHRMS 맨 뒤에 ssgv=%.2f ssgvpk=%d(peak는 kh_ch_peak_get(2)) 를 붙인다). */
double kh_chrms_ssgv_sq = 0.0;
unsigned long long kh_chrms_ssgv_n = 0ULL;
static void kh_chrms_begin(SINT32 *snap, const SINT32 *mix, unsigned n2) {
    for (unsigned i = 0; i < n2; i++) snap[i] = mix[i];
}
extern const int kh_ch_map[6]; extern volatile unsigned kh_ch_hitmask; extern int kh_ch_peak[KH_CH_N]; /* zz6 fix: 정의 앞 사용 */
static void kh_chrms_end(int ch, const SINT32 *snap, const SINT32 *mix, unsigned n2) {
    double s = 0.0;
    for (unsigned i = 0; i < n2; i++) { double d = (double)mix[i] - (double)snap[i]; s += d * d; }
    kh_chrms_sq[ch] += s; kh_chrms_n[ch] += n2;
    {   /* M15c peak 보조: 원시 델타 peak 기록 + 가청이면 걸림 (게인 적용 전 판정). gain 채널로 환산. */
        int pk_ = 0; int gc_ = (ch >= 0 && ch < 6) ? kh_ch_map[ch] : -1;
        for (unsigned i = 0; i < n2; i++) { int a_ = mix[i] - snap[i]; if (a_ < 0) a_ = -a_; if (a_ > pk_) pk_ = a_; }
        if (gc_ >= 0) { if (pk_ > kh_ch_peak[gc_]) kh_ch_peak[gc_] = pk_; if (pk_ >= KH_HIT_AMP) kh_ch_hitmask |= (1u << (unsigned)gc_); }
    }
}
#endif
/* M15c (지시 #4998): 쓰기 분류 바늘 + 걸린 묶음 입구 게인 + hit API. 판정은 게인 적용 전 원시 델타로 한다. */
const int kh_ch_map[6] = { 0, 1, 3, 4, 5, -1 }; /* CHRMS ch(0 FM 1 SSG 2 리듬 3 ADPCM 4 PCM86 5 CD예약) -> gain ch */
int kh_ch_gain[KH_CH_N] = { 100, 100, 100, 100, 100, 100, 100 }; /* 입구 게인 0..100, 기본 100 */
volatile unsigned kh_ch_hitmask = 0;   /* sticky hit 비트 (bit ch). 오디오 스레드 기록·앱 스레드 읽기 */
int kh_ch_peak[KH_CH_N] = { 0, 0, 0, 0, 0, 0, 0 }; /* 창 peak (보조, 원시 델타) */
static unsigned kh_rendered = 0;              /* 렌더된 프레임 수 (SSG 음성 창 시계, 44100Hz 고정) */
static unsigned kh_rh_cnt[KH_RH_N] = { 0, 0, 0, 0, 0 };  /* REGHIT 카운터 (KH_ZZDIAG 틱이 읽고 리셋) */
void kh_ch_wr(int ch) { if (ch >= 0 && ch < KH_CH_N) kh_ch_hitmask |= (1u << (unsigned)ch); }
int kh_ch_hit(int ch) { return (ch >= 0 && ch < KH_CH_N) ? (int)((kh_ch_hitmask >> (unsigned)ch) & 1u) : 0; }
int kh_ch_gain_get(int ch) { return (ch >= 0 && ch < KH_CH_N) ? kh_ch_gain[ch] : 100; }
void kh_ch_gain_set(int ch, int v) { if (ch >= 0 && ch < KH_CH_N) kh_ch_gain[ch] = (v < 0 ? 0 : v > 100 ? 100 : v); }
#ifdef KH_ZZDIAG
static void kh_adp_clear(void);
#endif
void kh_ch_reset(void) { kh_ch_hitmask = 0; for (int i = 0; i < KH_CH_N; i++) kh_ch_peak[i] = 0; for (int i = 0; i < KH_RH_N; i++) kh_rh_cnt[i] = 0; psggen_voice_reset();
#ifdef KH_ZZDIAG   /* M20: 음성 RMS·프로브 리셋 (V/G 카운터는 psggen_voice_reset이 지움) */
    kh_chrms_ssgv_sq = 0.0; kh_chrms_ssgv_n = 0ULL;
    kh_adp_clear();
#endif
}
unsigned kh_frm_now(void) { return kh_rendered; }
void kh_ch_peak_note(int ch, int peak) { if (ch >= 0 && ch < KH_CH_N && peak > kh_ch_peak[ch]) kh_ch_peak[ch] = peak; }
int kh_ch_peak_get(int ch) { int p = (ch >= 0 && ch < KH_CH_N) ? kh_ch_peak[ch] : 0; if (ch >= 0 && ch < KH_CH_N) kh_ch_peak[ch] = 0; return p; }
void kh_reghit(int id) { if (id >= 0 && id < KH_RH_N) kh_rh_cnt[(unsigned)id]++; }
void kh_reghit_get(unsigned o[5]) { for (int i = 0; i < KH_RH_N; i++) { o[i] = kh_rh_cnt[i]; kh_rh_cnt[i] = 0; } }
#ifdef KH_ZZDIAG
/* M20 (지시 #5041 묶음3): ADPCM 레지스터 프로브. adpcm_setreg 호출부 5곳
   (board86.c opnac_o18e, boardspb.c spb_o18e, boardpx.c spb_o18e/spb_o08e/p86_o28e)이
   src 코드와 함께 기록. key=(src,reg,val), 256슬롯 오픈어드레싱. 호출 스레드(=I/O 스레드)에서만 기록,
   읽기+리셋은 앱 1초 틱(같은 스레드). 오디오 출력 불변. */
static unsigned kh_adp_used[256] = {0};
static unsigned kh_adp_key[256] = {0};
static unsigned kh_adp_cnt[256] = {0};
static void kh_adp_clear(void) { for (int i = 0; i < 256; i++) { kh_adp_used[i] = 0u; kh_adp_cnt[i] = 0u; } }
void kh_adpreg_note(unsigned src, unsigned reg, unsigned val) {
    unsigned key = ((src & 0xfu) << 16) | ((reg & 0xffu) << 8) | (val & 0xffu);
    unsigned h = (key * 2654435761u) & 255u;
    for (unsigned i = 0; i < 256u; i++) {
        unsigned q = (h + i) & 255u;
        if (!kh_adp_used[q]) { kh_adp_used[q] = 1u; kh_adp_key[q] = key; kh_adp_cnt[q] = 0u; }
        if (kh_adp_key[q] == key) { kh_adp_cnt[q]++; return; }
    }
    /* 슬롯 고갈: 버림 (호출 빈도가 낮아 고갈 자체가 막힘 보고 대상) */
}
void kh_adpreg_dump(void) {
    /* 상위 8개를 ADPREG src=<코드> reg=<hex> val=<hex> n=<수> 로 로그 (M20_report §(a) src 매핑표) */
    unsigned idx[8]; unsigned n = 0;
    for (unsigned s = 0; s < 256u; s++) {
        unsigned c; unsigned j; unsigned m;
        if (!kh_adp_used[s]) continue;
        c = kh_adp_cnt[s]; j = n;
        if (n < 8u) { idx[n++] = s; j = n - 1u; }
        else { m = 0; for (unsigned k = 1; k < 8u; k++) if (kh_adp_cnt[idx[k]] < kh_adp_cnt[idx[m]]) m = k; if (c <= kh_adp_cnt[idx[m]]) continue; idx[m] = s; j = m; }
        while (j > 0u && kh_adp_cnt[idx[j]] > kh_adp_cnt[idx[j - 1u]]) { unsigned t = idx[j]; idx[j] = idx[j - 1u]; idx[j - 1u] = t; j--; }
    }
    for (unsigned k = 0; k < n; k++) { unsigned key = kh_adp_key[idx[k]]; LOG(LOG_MISC,LOG_DEBUG)("ADPREG src=%u reg=%02x val=%02x n=%u", (key >> 16) & 0xfu, (key >> 8) & 0xffu, key & 0xffu, kh_adp_cnt[idx[k]]); }
    if (!n) LOG(LOG_MISC,LOG_DEBUG)("ADPREG (none)");
    for (unsigned s = 0; s < 256u; s++) { kh_adp_used[s] = 0u; kh_adp_cnt[s] = 0u; }
}
void kh_ssgcls_dump(void) {
    /* M20 (묶음2): SSGCLS ch0=V/G ch1=V/G ch2=V/G 한 줄 로그 + 리셋. V/G 수치는 psggenc.c가 kh_ssgv_write 반환값으로 셈. */
    unsigned vv[3] = {0, 0, 0}, gg[3] = {0, 0, 0};
    kh_ssgv_ch_get(vv, gg);
    LOG(LOG_MISC,LOG_DEBUG)("SSGCLS ch0=%u/%u ch1=%u/%u ch2=%u/%u", vv[0], gg[0], vv[1], gg[1], vv[2], gg[2]);
}
#endif
/* M15c: 통로 델타에 입구 게인 (delta * gain) / 100. 호출 전 end(원시 판정)가 먼저 끝난다. long long으로 오버플로 방지. */
static void kh_ch_gain_apply(int g, const SINT32 *snap, SINT32 *mix, unsigned n2) {
    int gv = (g >= 0 && g < KH_CH_N) ? kh_ch_gain[g] : 100;
    if (gv == 100) return;
    for (unsigned i = 0; i < n2; i++) { long long d = (long long)mix[i] - (long long)snap[i]; mix[i] = snap[i] + (SINT32)((d * gv) / 100); }
}

// mixer callback

static void pc98_mix_CallBack(Bitu len) {
    unsigned int s = len;

    if (s > (sizeof(MixTemp)/sizeof(int32_t)/2))
        s = (sizeof(MixTemp)/sizeof(int32_t)/2);

    memset(MixTemp,0,s * sizeof(int32_t) * 2);
#ifdef KH_ZZDIAG   /* M7 CHRMS */
    SINT32 kh_snap[MIXER_BUFSIZE / 4]; unsigned kh_n2 = s * 2;
    if (kh_n2 > (unsigned)(MIXER_BUFSIZE / 4)) kh_n2 = (unsigned)(MIXER_BUFSIZE / 4);
#endif

#ifdef KH_ZZDIAG   /* M7 CHRMS */
    kh_chrms_begin(kh_snap, (const SINT32*)MixTemp, kh_n2);
#endif
    opngen_getpcm(NULL, (SINT32*)MixTemp, s);
#ifdef KH_ZZDIAG   /* M7 CHRMS */
    kh_chrms_end(0, kh_snap, (const SINT32*)MixTemp, kh_n2);
#endif
    kh_ch_gain_apply(0, kh_snap, (SINT32*)MixTemp, kh_n2);   /* M15c: FM 입구 게인 */
    tms3631_getpcm(&tms3631, (SINT32*)MixTemp, s);

#ifdef KH_ZZDIAG   /* M7 CHRMS */
    kh_chrms_begin(kh_snap, (const SINT32*)MixTemp, kh_n2);
#endif
    for (unsigned int i=0;i < 3;i++)
        psggen_getpcm(&__psg[i], (SINT32*)MixTemp, s);
#ifdef KH_ZZDIAG   /* M7 CHRMS */
    kh_chrms_end(1, kh_snap, (const SINT32*)MixTemp, kh_n2);
#endif
    kh_ch_gain_apply(1, kh_snap, (SINT32*)MixTemp, kh_n2);   /* M15c: SSG 음악 입구 게인 */
#ifdef KH_ZZDIAG   /* M20 묶음1: SSG 음성 스트림 RMS (voicerender 가산 델타만 누적) */
    kh_chrms_begin(kh_snap, (const SINT32*)MixTemp, kh_n2);
#endif
    psggen_voicerender((SINT32*)MixTemp, s);   /* M15c: SSG 음성 스트림 가산 (자체 게인) */
#ifdef KH_ZZDIAG   /* M20 묶음1 */
    { double ds_ = 0.0; for (unsigned i_ = 0; i_ < kh_n2; i_++) { double d_ = (double)((const SINT32*)MixTemp)[i_] - (double)kh_snap[i_]; ds_ += d_ * d_; } kh_chrms_ssgv_sq += ds_; kh_chrms_ssgv_n += kh_n2; }
#endif
 
    // NTS: _RHYTHM is a struct with the same initial layout as PCMMIX
#ifdef KH_ZZDIAG   /* M7 CHRMS */
    kh_chrms_begin(kh_snap, (const SINT32*)MixTemp, kh_n2);
#endif
    pcmmix_getpcm((PCMMIX)(&rhythm), (SINT32*)MixTemp, s);
#if defined(SUPPORT_PX)
    pcmmix_getpcm((PCMMIX)(&rhythm2), (SINT32*)MixTemp, s);
    pcmmix_getpcm((PCMMIX)(&rhythm3), (SINT32*)MixTemp, s);
#endif	// defined(SUPPORT_PX)
#ifdef KH_ZZDIAG   /* M7 CHRMS */
    kh_chrms_end(2, kh_snap, (const SINT32*)MixTemp, kh_n2);
#endif
    kh_ch_gain_apply(3, kh_snap, (SINT32*)MixTemp, kh_n2);   /* M15c: 리듬 입구 게인 */

#ifdef KH_ZZDIAG   /* M7 CHRMS */
    kh_chrms_begin(kh_snap, (const SINT32*)MixTemp, kh_n2);
#endif
    adpcm_getpcm(&adpcm, (SINT32*)MixTemp, s);
#if defined(SUPPORT_PX)
    adpcm_getpcm(&adpcm2, (SINT32*)MixTemp, s);
    adpcm_getpcm(&adpcm3, (SINT32*)MixTemp, s);
#endif	// defined(SUPPORT_PX)
#ifdef KH_ZZDIAG   /* M7 CHRMS */
    kh_chrms_end(3, kh_snap, (const SINT32*)MixTemp, kh_n2);
#endif
    kh_ch_gain_apply(4, kh_snap, (SINT32*)MixTemp, kh_n2);   /* M15c: ADPCM 입구 게인 */

#if !defined(OSFREE)
    SINT32 start = pcm86.realbuf;
#endif
#ifdef KH_ZZDIAG   /* M7 CHRMS */
    kh_chrms_begin(kh_snap, (const SINT32*)MixTemp, kh_n2);
#endif
    /* K-138: 대행 중에는 버퍼를 우리가 채우므로 FIFO 인터럽트를 걸지 않는다. 게스트 드라이버의 처리기는 이 깃발을 못 지워
       (a0 만 씀) 일시정지 뒤 INT 14h 가 초당 1만 회 넘게 폭주하고 게임이 멈췄다. */
    const UINT8 k138_irqen = g_avs_armed ? (UINT8)(pcm86.fifo & 0x20) : 0;
    pcm86.fifo &= (UINT8)~k138_irqen;
    /* K-143: 메뉴 복귀의 음량 재적용(pcm86gen_setvol -> pcm86gen_update)이 속도를 A468 하위 비트(44.1kHz)로 되돌린다.
       대행이 재생 중이면 드라이버가 정한 속도를 다시 건다. (일시정지 뒤 높고 끊기는 소리) */
    if (g_avs_armed && avsdrv_play && avsdrv_freq != 0xff) pcm86io_setfreq(avsdrv_freq);   /* 0xff = 이어한 뒤 게임이 아직 안 적어 줌 (K-402) */
    pcm86gen_getpcm(NULL, (SINT32*)MixTemp, s);
    pcm86.fifo |= k138_irqen;
#ifdef KH_ZZDIAG   /* M7 CHRMS */
    kh_chrms_end(4, kh_snap, (const SINT32*)MixTemp, kh_n2);
#endif
    kh_ch_gain_apply(5, kh_snap, (SINT32*)MixTemp, kh_n2);   /* M15c: PCM86 입구 게인 */
#if !defined(OSFREE)
	avsdrv_check_size(start - pcm86.realbuf);
	if (g_avs_armed) { pcm86.irqflag = 0; pcm86.reqirq = 0; }   /* K-138 */
#endif

    kh_rendered += s;   /* M15c: SSG 음성 창 시계 */
    pc98_mixer->AddSamples_s32(s, (int32_t*)MixTemp);
}

static bool pc98fm_init = false;

extern "C" {
UINT8 fmtimer_irq2index(const UINT8 irq);
UINT8 fmtimer_index2irq(const UINT8 index);
void fmboard_on_reset();
void rhythm_deinitialize(void);
}

UINT8 board86_encodeirqidx(const unsigned char idx) {
    /* see board86.c to understand what this is about */
    return  ((idx & 1) ? 0x08 : 0x00) +
            ((idx & 2) ? 0x04 : 0x00);
}

UINT8 board26k_encodeirqidx(const unsigned char idx) {
    /* see board26k.c to understand what this is about */
    return  (idx << 6);
}

void PC98_FM_Destroy(Section *sec) {
    (void)sec;//UNUSED
    if (pc98fm_init) {
        rhythm_deinitialize();
    }

    if (pc98_mixer) {
        MIXER_DelChannel(pc98_mixer);
        pc98_mixer = NULL;
    }
}

void pc98_set_msw4_soundbios(void)
{
    /* Set MSW4 bit 3 for sound BIOS. */
    if(pc98_soundbios_enabled)
        pc98_mem_msw_m[3/*MSW4*/] |= 0x8;
    else
        pc98_mem_msw_m[3/*MSW4*/] &= ~((unsigned char)0x8);
}

static CALLBACK_HandlerObject soundbios_callback;
#if !defined(OSFREE)
static void k128_cb_preinstall(void);   /* K314: AVSDRV HLE callback is allocated at init (same id in every process) so a resumed state does not point at a missing callback */
#endif

// for more information see chapter 13 of [https://ia801305.us.archive.org/8/items/PC9800TechnicalDataBookBIOS1992/PC-9800TechnicalDataBook_BIOS_1992_text.pdf]
static Bitu SOUNDROM_INTD2_PC98_Handler(void) {
    const char *call_name = "?";

    switch (reg_ah) {
        case 0x00:  // INITIALIZE
            call_name = "INITIALIZE";
            goto unknown;
        case 0x01:  // PLAY
            call_name = "PLAY";
            goto unknown;
        case 0x02:  // CLEAR
            call_name = "CLEAR";
            goto unknown;
        case 0x10:  // READ REG
            call_name = "READ REG";
            goto unknown;
        case 0x11:  // WRITE REG
            call_name = "WRITE REG";
            goto unknown;
        case 0x12:  // SET TOUCH
            call_name = "SET TOUCH";
            goto unknown;
        case 0x13:  // NOTE
            call_name = "NOTE";
            goto unknown;
        case 0x14:  // SET LENGTH
            call_name = "SET LENGTH";
            goto unknown;
        case 0x15:  // SET TEMPO
            call_name = "SET TEMPO";
            goto unknown;
        case 0x16:  // SET PARA BLOCK
            call_name = "SET PARA BLOCK";
            goto unknown;
        case 0x17:  // READ PARA
            call_name = "READ PARA";
            goto unknown;
        case 0x18:  // WRITE PARA
            call_name = "WRITE PARA";
            goto unknown;
        case 0x19:  // ALL STOP
            call_name = "ALL STOP";
            goto unknown;
        case 0x1A:  // CONT PLAY
            call_name = "CONT PLAY";
            goto unknown;
        case 0x1B:  // MODU ON
            call_name = "MODU ON";
            goto unknown;
        case 0x1C:  // MODU OFF
            call_name = "MODU OFF";
            goto unknown;
        case 0x1D:  // SET INT COND
            call_name = "SET INT COND";
            goto unknown;
        case 0x1E:  // HOLD STATE
            call_name = "HOLD STATE";
            goto unknown;
        case 0x1F:  // SET VOLUME
            call_name = "SET VOLUME";
            goto unknown;
        default:
        unknown:
            LOG_MSG("PC-98 SOUND BIOS (INT D2h) call '%s' with AX=%04X BX=%04X CX=%04X DX=%04X SI=%04X DI=%04X DS=%04X ES=%04X",
                    call_name,
                    reg_ax,
                    reg_bx,
                    reg_cx,
                    reg_dx,
                    reg_si,
                    reg_di,
                    SegValue(ds),
                    SegValue(es));
            break;
    }

    // guessing, from Yksoft1's patch
    reg_ah = 0;

    return CBRET_NONE;
}

bool LoadSoundBIOS(void) {
    FILE *fp;

    if (!pc98_soundbios_rom_load) return false;

    fp = fopen("SOUND.ROM","rb");
    if (!fp) fp = fopen("sound.rom","rb");
    if (!fp) return false;

    if (fread(MemBase+0xCC000,0x4000,1,fp) != 1) {
        LOG_MSG("PC-98 SOUND.ROM failed to read 16k");
        fclose(fp);
        return false;
    }

    LOG_MSG("PC-98 SOUND.ROM loaded into memory");
    fclose(fp);
    return true;
}

bool PC98_FM_SoundBios_Enabled(void) {
    return pc98_soundbios_enabled;
}

void PC98_FM_OnEnterPC98(Section *sec) {
    (void)sec;//UNUSED
    Section_prop * pc98_section=static_cast<Section_prop *>(control->GetSection("pc98"));
	assert(pc98_section != NULL);
    bool was_pc98fm_init = pc98fm_init;

    if (!pc98fm_init) {
        unsigned char fmirqidx;
        unsigned int baseio;
        std::string board;
        int irq;

        soundbios_callback.Uninstall();
#if !defined(OSFREE)
        k128_cb_preinstall();   /* K314 */
#endif

        board = pc98_section->Get_string("pc-98 fm board");
        if (board == "off" || board == "false") {
            /* Don't enable Sound BIOS if sound board itself is disabled. */
            pc98_soundbios_enabled = false;
            pc98_set_msw4_soundbios();
            return;		
        }

        irq = pc98_section->Get_int("pc-98 fm board irq");
        baseio = (unsigned int)pc98_section->Get_hex("pc-98 fm board io port");

        pc98_soundbios_enabled = pc98_section->Get_bool("pc-98 sound bios");
        pc98_soundbios_rom_load = pc98_section->Get_bool("pc-98 load sound bios rom file");
        pc98_set_msw4_soundbios();

        if (pc98_soundbios_enabled) {
            /* TODO: Load SOUND.ROM to CC000h - CFFFFh when Sound BIOS is enabled? 
             * Or simulate Sound BIOS calls ourselves? */
            if (LoadSoundBIOS()) {
                /* good! */
            }
            else {
                soundbios_callback.Install(&SOUNDROM_INTD2_PC98_Handler,CB_IRET,"Sound ROM INT D2h");

                /* fake INT D2h sound BIOS entry point at CEE0:0000.
                 * Unlike the LIO interface there's only one interrupt (if Neko Project II code is correct) */
                uint32_t ofs = 0xCEE0u << 4u;
                uint32_t callback_addr = soundbios_callback.Get_RealPointer();

                phys_writed(ofs+0,0x0001);      // number of entries
                phys_writew(ofs+4,0xD2);        // INT D2h entry point
                phys_writew(ofs+6,0x08);
                phys_writeb(ofs+8,0xEA);        // JMP FAR <callback>
                phys_writed(ofs+9,callback_addr);
            }
        }

        /* Manual testing shows PC-98 games like it when the board is on IRQ 12 */
        if (irq == 0) irq = 12;

        fmirqidx = fmtimer_irq2index(irq);

        pc98fm_init = true;

        unsigned int rate = 44100;

        memset(&pccore,0,sizeof(pccore));
        pccore.samplingrate = 44100;
		pccore.baseclock = PIT_TICK_RATE;
		pccore.multiple = 1;
        for (unsigned int i=0;i < 6;i++) pccore.vol14[i] = 0xFF;
        pccore.vol_fm = 128;
        pccore.vol_ssg = 128;
        pccore.vol_adpcm = 128;
        pccore.vol_pcm = 128;
        pccore.vol_rhythm = 128;

        //	fddmtrsnd_initialize(rate);
        //	beep_initialize(rate);
        //	beep_setvol(3);
        tms3631_initialize(rate);
        tms3631_setvol(pccore.vol14);
        opngen_initialize(rate);
        opngen_setvol(pccore.vol_fm);
        psggen_initialize(rate);
        psggen_setvol(pccore.vol_ssg);
        rhythm_initialize(rate);
        rhythm_setvol(pccore.vol_rhythm);
        adpcm_initialize(rate);
        adpcm_setvol(pccore.vol_adpcm);
        pcm86gen_initialize(rate);
        pcm86gen_setvol(pccore.vol_pcm);

        if (board == "board86c" || board == "auto") {
            if (baseio == 0 || baseio == 0x188) { /* default */
                pccore.snd86opt |= 0x01;
                baseio = 0x188;
            }
            else {
                baseio = 0x288;
            }

            pccore.snd86opt += board86_encodeirqidx(fmirqidx);

            LOG_MSG("PC-98 FM board is PC-9801-86c at baseio=0x%x irq=%d",baseio,fmtimer_index2irq(fmirqidx));
            fmboard_reset(&np2cfg, 0x14);
        }
        else if (board == "board86") {
            if (baseio == 0 || baseio == 0x188) { /* default */
                pccore.snd86opt |= 0x01;
                baseio = 0x188;
            }
            else {
                baseio = 0x288;
            }

            pccore.snd86opt += board86_encodeirqidx(fmirqidx);

            LOG_MSG("PC-98 FM board is PC-9801-86 at baseio=0x%x irq=%d",baseio,fmtimer_index2irq(fmirqidx));
            fmboard_reset(&np2cfg, 0x04);
        }
        else if (board == "board26k") {
            if (baseio == 0x188) {
                pccore.snd26opt |= 0x10;
                baseio = 0x188;
            }
            else { /* default */
                baseio = 0x088;
            }

            pccore.snd26opt += board26k_encodeirqidx(fmirqidx);

            LOG_MSG("PC-98 FM board is PC-9801-26k at baseio=0x%x irq=%d",baseio,fmtimer_index2irq(fmirqidx));
            fmboard_reset(&np2cfg, 0x02);
        }
        else if (board == "board14") {
            /* Apparently board14 is always IRQ 12, port 88h */
            LOG_MSG("PC-98 FM board is PC-9801-14 at baseio=0x%x irq=%d",0x88,12);
            LOG_MSG("WARNING: This is not yet implemented!"); // board14 emulation requires emulation of a PIT timer (8253) on the board itself
            fmboard_reset(&np2cfg, 0x01);
        }
        else {
            if (baseio == 0 || baseio == 0x188) { /* default */
                pccore.snd86opt |= 0x01;
                baseio = 0x188;
            }
            else {
                baseio = 0x288;
            }

            pccore.snd86opt += board86_encodeirqidx(fmirqidx);

            LOG_MSG("PC-98 FM board is PC-9801-86c at baseio=0x%x irq=%d",baseio,fmtimer_index2irq(fmirqidx));
            fmboard_reset(&np2cfg, 0x14);   // board86c, a good default
        }

        fmboard_bind();
        // Set sound ID
        pcm86io_setid(baseio);

        // WARNING: Some parts of the borrowed code assume 44100, 22050, or 11025 and
        //          will misrender if given any other sample rate (especially the OPNA synth).

        pc98_mixer = MIXER_AddChannel(pc98_mix_CallBack, rate, "PC-98");
        pc98_mixer->Enable(true);
    }

    if (was_pc98fm_init) {
        fmboard_on_reset();
        fmboard_bind(); // FIXME: Re-binds I/O ports as well
    }
}

extern "C" void pcm86io_setfreq(unsigned char val);
extern "C" void pcm86io_setvol(unsigned char val);
extern "C" void pcm86io_outpcm(unsigned char val);
extern "C" void pcm86io_setpcm(unsigned char val);

#if !defined(OSFREE)
#define AVSDRV_PCB_SIZE		0x10
#define AVSDRV_PCB_MASK		0x0f
#define	AVSDRV_VOLUME_SIZE	4
#define	AVSDRV_PCM_VOLUME	2
#define	AVSDRV_OUTPUT_SIZE	1024
struct AVSDRV_PCB {
	uint16_t seg, off;
	uint16_t data_seg, data_off;
	uint16_t size, use_size;
	uint16_t pos;
	uint8_t *buffer;
	uint8_t status;
};
static AVSDRV_PCB pcb_data[AVSDRV_PCB_SIZE];
static uint16_t avsdrv_ems_pageframe = 0xE000;
static uint16_t pcb_write, pcb_read;
static uint8_t avsdrv_pcm;
static uint8_t avsdrv_mute;
static uint8_t avsdrv_volume[AVSDRV_VOLUME_SIZE];

/* K-127: HLE A/B switches and call trace. All unset = original behaviour.
   KH_AVS_FMT=1 stereo when (format & 3)==3 (PC98PLAYER rule) instead of (format & 0x70)==0x20.
   KH_AVS_ST=1  natural completion status byte 0x01 instead of 0x00.
   KH_AVS_VOL=n force PCM volume n (0..15). KH_P86LOG=1 traces every INT D9h call. */
static int k127_env(const char *name, int def) {
	const char *e = getenv(name);
	return (e && e[0]) ? atoi(e) : def;
}
static bool k127_dup(void) {
	static int fmt = -1;
	if (fmt < 0) fmt = k127_env("KH_AVS_FMT", 0);
	return fmt ? ((avsdrv_pcm & 3) != 3) : ((avsdrv_pcm & 0x70) != 0x20);
}
/* K-129: per-game settings from the app (game.ini avshle=, avsvol=). -1 = not set, fall back to the environment. */
static int g_avs_hle = -1, g_avs_vol = -1;
extern "C" void kh_avs_config(int hle, int vol) { g_avs_hle = hle; g_avs_vol = vol; g_avs_armed = 0; }
/* PCM volume cap, default 8 of 15: Policenauts asks for 15, which clips (K-127). 15 = no cap. */
/* K-402: the format byte goes along in the save inside a spare byte of the board structure (always 0 before; older builds ignore it). */
static void avs_note_pcm(uint8_t v) { avsdrv_pcm = v; pcm86.padding[0] = v; }
/* the speed the driver set last: pcm86io_setfreq leaves it in rescue, which nothing else recomputes (the volume re-apply resets only the
   mixing step). 0xff = cannot tell. */
static uint8_t avs_freq_from_board(void) {
	static const int k[8] = { 32, 24, 16, 12, 8, 6, 4, 3 };
	for (int i = 0; i < 8; i++) if (pcm86.rescue == ((SINT32)(PCM86_RESCUE * k[i]) << pcm86.stepbit)) return (uint8_t)i;
	return 0xff;
}
static int k127_volcap(void) { return (g_avs_vol >= 0) ? g_avs_vol : k127_env("KH_AVS_VOL", 8); }
static void k127_setvol(unsigned char v) {
	int cap = k127_volcap();
	int x = v & 15;
	if (cap >= 0 && x > cap) x = cap;
	pcm86io_setvol((unsigned char)x);
}
static void k127_trace(void) {
	static int on = -1, n = 0, sns = 0;
	if (on < 0) on = k127_env("KH_P86LOG", 0);
	if (!on || n >= 4000) return;
	if (reg_ah == 0x12 && (++sns % 200) != 1) return;
	n++;
	LOG_MSG("HOST AVS t=%.3f ax=%04X es:bx=%04X:%04X sns=%d realbuf=%d", (double)PIC_FullIndex(), (unsigned)reg_ax,
		(unsigned)SegValue(es), (unsigned)reg_bx, sns, (int)pcm86.realbuf);
	if (reg_ah == 0x10) {
		char hex[3 * 0x16 + 1];
		for (int i = 0; i < 0x16; i++) snprintf(hex + 3 * i, 4, "%02X ", (unsigned)real_readb(SegValue(es), (uint16_t)(reg_bx + i)));
		LOG_MSG("HOST AVS desc %s", hex);
	}
}

Bitu GetEMSPageFrameSegment(void);

Bitu PC98_AVSDRV_PCM_Handler(void)
{
	const char *call_name = "?";

	k127_trace();
	switch(reg_ah) {
	case 0x00:
		// $INITDRV
		memset(pcb_data, 0, sizeof(pcb_data));
		pcb_write = pcb_read = 0;
		avsdrv_volume[AVSDRV_PCM_VOLUME] = 0x0a;
		k127_setvol(avsdrv_volume[AVSDRV_PCM_VOLUME]);
		avs_note_pcm(0xa0);
		avsdrv_freq = 0;
		avsdrv_mute = 0;
		avsdrv_ems_pageframe = GetEMSPageFrameSegment();
		break;
	case 0x01:
		call_name = "$INITFUNC";
        goto unknown;
	case 0x02:
		call_name = "$ASKFUNC";
        goto unknown;
	case 0x03:
		call_name = "$SETPARAM";
        goto unknown;
	case 0x04:
		call_name = "$GETPARAM";
        goto unknown;
	case 0x05:
		// $SETVOL
		{
			uint8_t select = reg_al >> 4;
			if(select == AVSDRV_PCM_VOLUME) {
				k127_setvol(reg_al);
			}
			if(select < AVSDRV_VOLUME_SIZE) {
				avsdrv_volume[select] = reg_al & 0x0f;
			}
		}
		break;
	case 0x06:
		// $GETVOL
		{
			uint8_t select = reg_al >> 4;
			if(select < AVSDRV_VOLUME_SIZE) {
				reg_al = (reg_al & 0xf0) | avsdrv_volume[select];
			}
		}
        goto unknown;
	case 0x07:
		call_name = "$SETMIX";
        goto unknown;
	case 0x08:
		call_name = "$GETMIX";
        goto unknown;
	case 0x09:
		// $SETMUTE
		avsdrv_mute = reg_al;
		if(reg_al == 1) {
			k127_setvol(0);
		} else if(reg_al == 0) {
			k127_setvol(avsdrv_volume[AVSDRV_PCM_VOLUME]);
		}
		break;
	case 0x0a:
		// $GETMUTE
		reg_al = avsdrv_mute;
		break;
	case 0x0b:
		// $SETFREQ
		if(avsdrv_freq != reg_al) {
			avsdrv_freq = reg_al;
			pcm86io_setfreq(avsdrv_freq);
		}
		break;
	case 0x0c:
		// $GETFREQ
		reg_al = (avsdrv_freq == 0xff) ? 0 : avsdrv_freq;
		break;
	case 0x0d:
		// $SETPCM
		if(avsdrv_pcm != reg_al) {
			avs_note_pcm(reg_al);
			pcm86io_setpcm(avsdrv_pcm);
		}
		break;
	case 0x0e:
		// $GETPCM
		reg_al = avsdrv_pcm;
		break;
	case 0x10:
		// $PCMTRN
		{
			pcm86.fifo |= 0xa0;
			avsdrv_play = true;

		    pcb_data[pcb_write].seg = SegValue(es);
		    pcb_data[pcb_write].off = reg_bx;
			pcb_data[pcb_write].size = real_readw(pcb_data[pcb_write].seg, pcb_data[pcb_write].off + 0x0a);
			pcb_data[pcb_write].data_off = real_readw(pcb_data[pcb_write].seg, pcb_data[pcb_write].off + 0x06);
			if(real_readb(pcb_data[pcb_write].seg, pcb_data[pcb_write].off + 2) == 0x01) {
				pcb_data[pcb_write].data_seg = avsdrv_ems_pageframe;
				pcb_data[pcb_write].buffer = new uint8_t[pcb_data[pcb_write].size];
				MEM_BlockRead(PhysMake(pcb_data[pcb_write].data_seg, pcb_data[pcb_write].data_off), pcb_data[pcb_write].buffer, pcb_data[pcb_write].size);
			} else {
				pcb_data[pcb_write].data_seg = real_readw(pcb_data[pcb_write].seg, pcb_data[pcb_write].off + 0x08);
				pcb_data[pcb_write].buffer = NULL;
			}
			pcb_data[pcb_write].use_size = 0;

			uint8_t value = real_readb(pcb_data[pcb_write].seg, pcb_data[pcb_write].off);
			if(avsdrv_pcm != value && value != 0xff) {
				avs_note_pcm(value);
				pcm86io_setpcm(avsdrv_pcm);
			}
			value = real_readb(pcb_data[pcb_write].seg, pcb_data[pcb_write].off + 0x01);
			if(avsdrv_freq != value && value != 0xff) {
				avsdrv_freq = value;
				pcm86io_setfreq(avsdrv_freq);
			}
			real_writew(pcb_data[pcb_write].seg, pcb_data[pcb_write].off + 0x10, pcb_data[pcb_write].data_seg);
			real_writew(pcb_data[pcb_write].seg, pcb_data[pcb_write].off + 0x0e, pcb_data[pcb_write].data_off);
		    uint8_t data[2];
		    uint16_t step = (avsdrv_pcm & 0x80) ? 2 : 1;
		    pcb_data[pcb_write].pos = pcb_data[pcb_write].data_off;
			for(uint16_t len = 0 ; len < pcb_data[pcb_write].size ; len += step) {
				if(pcm86.realbuf >= PCM86_REALBUFSIZE - 4 || (len >= AVSDRV_OUTPUT_SIZE && pcb_data[pcb_write].buffer == NULL)) {
					break;
				}
				if(pcb_data[pcb_write].buffer) {
					data[0] = pcb_data[pcb_write].buffer[pcb_data[pcb_write].pos++];
				} else {
					data[0] = real_readb(pcb_data[pcb_write].data_seg, pcb_data[pcb_write].pos++);
				}
				pcm86io_outpcm(data[0]);
				if(step == 2) {
					// 16bit
					if(pcb_data[pcb_write].buffer) {
						data[1] = pcb_data[pcb_write].buffer[pcb_data[pcb_write].pos++];
					} else {
						data[1] = real_readb(pcb_data[pcb_write].data_seg, pcb_data[pcb_write].pos++);
					}
					pcm86io_outpcm(data[1]);
				}
				if(k127_dup()) {
					// mono -> stereo
					pcm86io_outpcm(data[0]);
					if(step == 2) {
						// 16bit
						pcm86io_outpcm(data[1]);
					}
				}
			}
			real_writew(pcb_data[pcb_write].seg, pcb_data[pcb_write].off + 0x12, 0);
			real_writew(pcb_data[pcb_write].seg, pcb_data[pcb_write].off + 0x14, 0);
			real_writew(pcb_data[pcb_write].seg, pcb_data[pcb_write].off + 0x03, 0xff);
			pcb_data[pcb_write].status = 0xff;
			pcb_write++;
			pcb_write &= AVSDRV_PCB_MASK;
		}
		break;
	case 0x11:
		// $STPTRN
		while(pcb_write != pcb_read) {
			real_writeb(pcb_data[pcb_read].seg, pcb_data[pcb_read].off + 0x03, 0x01);
			pcb_data[pcb_read].status = 0x01;
			pcb_read++;
			pcb_read &= AVSDRV_PCB_MASK;
		}
		if(pcb_data[pcb_read].seg != 0) {
			real_writeb(pcb_data[pcb_read].seg, pcb_data[pcb_read].off + 0x03, 0x01);
			pcb_data[pcb_read].status = 0x01;
		}
		pcm86.readpos = pcm86.wrtpos;
		pcm86.realbuf = 0;
		pcm86.fifo &= ~0xa0;
		break;
	case 0x12:
		// $SNSTRN
		reg_al = ((avsdrv_pcm & 0x0f) << 4) | 0x01;
		if(pcb_write == pcb_read) {
			// POLICENAUTS
			// If you don't do this, the audio will be cut off for a very short time.
			if(pcb_data[pcb_read].use_size < 2048 || pcm86.realbuf == 0) {
				reg_al &= ~0x01;
			}
		}
		SegSet16(es, pcb_data[pcb_read].seg);
		reg_bx = pcb_data[pcb_read].off;
		reg_cx = 0;
		reg_dx = pcm86.realbuf;
		if(k127_dup()) {
			reg_dx /= 2;
		}
		break;
	default:
	unknown:
		LOG_MSG("PC-98 AVSDRV.SYS PCM (INT D9h) call '%s' with AX=%04X ES=%04X BX=%04X", call_name, reg_ax, SegValue(es), reg_bx);
		break;
	}
	CALLBACK_SCF(false);
	return CBRET_NONE;
}

static void avsdrv_check_size(SINT32 size)
{
	if(pcb_data[pcb_read].status == 0xff) {
		if(k127_dup()) {
			size /= 2;
		}
		pcb_data[pcb_read].use_size += size;

		// POLICENAUTS
		// Dealing with the interruption of explosion sounds, etc.
		if(pcb_data[pcb_read].use_size > (pcb_data[pcb_read].pos - pcb_data[pcb_read].data_off) / 2) {
		    uint8_t data[2];
		    uint16_t step = (avsdrv_pcm & 0x80) ? 2 : 1;
		    uint16_t data_end = pcb_data[pcb_read].data_off + pcb_data[pcb_read].size;
			for(uint16_t len = 0 ; len < AVSDRV_OUTPUT_SIZE && pcb_data[pcb_read].pos < data_end ; len += step) {
				if(pcm86.realbuf >= PCM86_REALBUFSIZE - 4) {
					break;
				}
				if(pcb_data[pcb_read].buffer) {
					data[0] = pcb_data[pcb_read].buffer[pcb_data[pcb_read].pos++];
				} else {
					data[0] = real_readb(pcb_data[pcb_read].data_seg, pcb_data[pcb_read].pos++);
				}
				pcm86io_outpcm(data[0]);
				if(step == 2) {
					if(pcb_data[pcb_read].buffer) {
						data[1] = pcb_data[pcb_read].buffer[pcb_data[pcb_read].pos++];
					} else {
						data[1] = real_readb(pcb_data[pcb_read].data_seg, pcb_data[pcb_read].pos++);
					}
					pcm86io_outpcm(data[1]);
				}
				if(k127_dup()) {
					pcm86io_outpcm(data[0]);
					if(step == 2) {
						pcm86io_outpcm(data[1]);
					}
				}
			}
		}
		// POLICENAUTS
		// It has to be in units of 2048 bytes to lip-syncs.
		uint16_t use_size = pcb_data[pcb_read].use_size & 0xf800;
		if(pcb_data[pcb_read].use_size >= pcb_data[pcb_read].size) {
			size = pcb_data[pcb_read].use_size - pcb_data[pcb_read].size;
			real_writeb(pcb_data[pcb_read].seg, pcb_data[pcb_read].off + 0x03, (uint8_t)(k127_env("KH_AVS_ST", 0) ? 1 : 0));
			pcb_data[pcb_read].status = 0x00;
			real_writew(pcb_data[pcb_read].seg, pcb_data[pcb_read].off + 0x12, use_size);
			real_writew(pcb_data[pcb_read].seg, pcb_data[pcb_read].off + 0x0e, pcb_data[pcb_read].data_off + use_size);
			if(pcb_data[pcb_read].buffer) {
				delete [] pcb_data[pcb_read].buffer;
				pcb_data[pcb_read].buffer = NULL;
			}
			pcb_read++;
			pcb_read &= AVSDRV_PCB_MASK;

			pcb_data[pcb_read].use_size += size;

		} else {
			real_writew(pcb_data[pcb_read].seg, pcb_data[pcb_read].off + 0x12, use_size);
			real_writew(pcb_data[pcb_read].seg, pcb_data[pcb_read].off + 0x0e, pcb_data[pcb_read].data_off + use_size);
		}
	}
	if(avsdrv_play && pcm86.realbuf == 0) {
		avsdrv_play = false;
		pcm86.fifo &= ~0xa0;
	} else {
		if(pcb_read != pcb_write && pcm86.realbuf != 0 && (pcm86.fifo & 0x80) == 0) {
			avsdrv_play = true;
			pcm86.fifo |= 0x80;
		}
	}
}

/* K-128: INT D9h HLE on a guest MS-DOS (HDI boot), caught at CPU interrupt dispatch (no guest stub).
   Default (game.ini avshle= / KH_AVSHLE, 0 = off): after a program opens AVSDRV$$, INT D9h goes to PC98_AVSDRV_PCM_Handler, and INT 21h on the device name AVSDRV$$ is answered here.
   KH_P86LOG=1 : count and log both hook points even when KH_AVSHLE is off (positive control). Neither set = no effect. */
#define K128_HANDLE 0x1a53
static CALLBACK_HandlerObject k128_cb;
static int k128_inst = 0;
static void k128_cb_preinstall(void) { if (!k128_inst) { k128_cb.Install(&PC98_AVSDRV_PCM_Handler, CB_IRET, "KH AVSDRV HLE"); k128_inst = 1; } }   /* K314 */
/* K-402: after a state load. g_avs_armed is set only when the game opens AVSDRV$$ and is not in the save; a resumed game does not open
   it again, so INT D9h fell through to the guest driver and the game stopped at its next voice. The guest vector in the loaded memory
   tells whether we stand in for the driver. The tables below belong to the machine before the load: drop them, or they write into the
   loaded game's memory. A voice cut by the save is not continued. */
extern "C" void kh_avs_after_load(void) {
	const int was = g_avs_armed, hle = (g_avs_hle >= 0) ? g_avs_hle : k127_env("KH_AVSHLE", 1);
	k128_cb_preinstall();
	const uint32_t v = (uint32_t)k128_cb.Get_RealPointer(), g = (uint32_t)real_readd(0, 0xd9 * 4);
	g_avs_armed = (hle && g == v) ? 1 : 0;
	for (unsigned i = 0; i < AVSDRV_PCB_SIZE; i++) if (pcb_data[i].buffer) delete [] pcb_data[i].buffer;
	memset(pcb_data, 0, sizeof(pcb_data));
	pcb_write = pcb_read = 0;
	avsdrv_play = false;
	const int left = (int)pcm86.realbuf;
	if (g_avs_armed) {
		/* the board registers were loaded: read the driver's own values back from them */
		avsdrv_pcm = pcm86.padding[0] ? pcm86.padding[0] : (pcm86.dactrl & 0x40) ? 0x20 : 0xa0;   /* 0 = saved by an older build: 8/16 bit is known, mono/stereo is not */
		avsdrv_freq = avs_freq_from_board();
		if (avsdrv_freq != 0xff) pcm86io_setfreq(avsdrv_freq);
		const int vol = pcm86.vol5 & 15;
		avsdrv_mute = vol ? 0 : 1;
		avsdrv_volume[AVSDRV_PCM_VOLUME] = (uint8_t)((vol && vol < k127_volcap()) ? vol : 0x0a);
		avsdrv_ems_pageframe = GetEMSPageFrameSegment();
		/* What is left in the board's buffer is the end of a voice nobody feeds any more: let it run out silently. The board and
		   its interrupt are left as they were saved; the mixing step clears the interrupt from now on. */
		memset(pcm86.buffer, 0, sizeof(pcm86.buffer));
	}
	LOG_MSG("HOST AVS after load: armed %d -> %d (int d9=%08X ours=%08X) left=%d vol5=%d dactrl=%02X pcm=%02X freq=%02X", was, g_avs_armed, (unsigned)g, (unsigned)v, left, (int)pcm86.vol5, (unsigned)pcm86.dactrl, (unsigned)avsdrv_pcm, (unsigned)avsdrv_freq);
}
bool kh_avs_int_hook(uint8_t num) {
	static int hle = -1, log = -1;
	static unsigned n_d9 = 0, n_open = 0, n_other = 0;
	hle = (g_avs_hle >= 0) ? g_avs_hle : k127_env("KH_AVSHLE", 1);   /* default on; acts only after an AVSDRV$$ open */
	if (log < 0) log = k127_env("KH_P86LOG", 0);
	if (!hle && !log) return false;
	if (cpu.pmode && !(reg_flags & FLAG_VM)) return false;
	if (num == 0x21) {
		const uint8_t ah = reg_ah;
		bool is_open = false;
		if (ah == 0x3d) {
			const PhysPt p = SegPhys(ds) + reg_dx;
			const char *want = "AVSDRV$$";
			int i = 0;
			while (i < 8 && toupper((int)mem_readb(p + i)) == want[i]) i++;
			is_open = (i == 8);
			if (!is_open) return false;
			n_open++;
			g_avs_armed = 1;
			if (log) LOG_MSG("HOST AVSHOOK open t=%.3f n=%u ax=%04X cs=%04X hle=%d", (double)PIC_FullIndex(), n_open, (unsigned)reg_ax, (unsigned)SegValue(cs), hle);
		} else if (!((ah == 0x3e || ah == 0x3f || ah == 0x40 || ah == 0x44) && reg_bx == K128_HANDLE)) {
			return false;
		}
		if (!hle) return false;
		if (!is_open) { if (++n_other <= 40) LOG_MSG("HOST AVSHOOK handle ax=%04X cx=%04X dx=%04X", (unsigned)reg_ax, (unsigned)reg_cx, (unsigned)reg_dx); }
	} else if (num == 0xd9) {
		n_d9++;
		if (log && (n_d9 <= 20 || n_d9 % 500 == 0)) LOG_MSG("HOST AVSHOOK d9 t=%.3f n=%u ax=%04X ivt=%04X:%04X hle=%d", (double)PIC_FullIndex(), n_d9,
			(unsigned)reg_ax, (unsigned)real_readw(0, 0xd9 * 4 + 2), (unsigned)real_readw(0, 0xd9 * 4), hle);
		if (!hle || !g_avs_armed) return false;
	} else {
		return false;
	}
	/* point the guest vector at the core callback; the interrupt then proceeds (or is answered) normally */
	k128_cb_preinstall();
	{
		const uint32_t v = (uint32_t)k128_cb.Get_RealPointer();
		if ((uint32_t)real_readd(0, 0xd9 * 4) != v) { real_writed(0, 0xd9 * 4, v); LOG_MSG("HOST AVSHOOK vector set %08X", (unsigned)v); }
	}
	if (num == 0xd9) return false;
	/* INT 21h on the fake device: answer without entering DOS */
	FillFlags();
	if (reg_ah == 0x3d) reg_ax = K128_HANDLE;
	else if (reg_ah == 0x44 && reg_al == 0) reg_dx = 0x80c0;
	else if (reg_ah == 0x3f || reg_ah == 0x40) reg_ax = 0;
	SETFLAGBIT(CF, false);
	return true;
}
#endif


