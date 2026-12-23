#pragma once
/* kh_midi_fluid.h -- K-008b: MPU-401 byte path into FluidSynth, S4 soundfont load.
 *
 * Option KH_USE_FLUIDSYNTH, default OFF (macro undefined = OFF).
 * OFF: this header contributes zero symbols and zero includes, so the default
 * build keeps prior behavior with no new deps and no new symbols.
 * ON: declarations only. Bodies live in midi/kh_midi_fluid.cpp and call the
 * real FluidSynth 2.6 API through the single umbrella header
 * <fluidsynth.h> (generated into the binary include dir by its own CMake
 * step; defines FLUIDSYNTH_API). Callers never include FluidSynth headers here;
 * only the .cpp does. third_party files are read only and are never copied
 * into the repo. No invented fallback synthesis exists anywhere in this pair.
 *
 * Byte path: the MPU-401 caller feeds raw UART bytes with kh_mpu401_byte()
 * or a block with kh_mpu401_data(). Channel voice bytes (note on/off with
 * velocity zero treated as off, control change, program change, plus channel
 * pressure, key pressure and pitch bend) and sysex (0xF0 through 0xF7) are
 * dispatched to the matching fluid_synth_* call. Realtime bytes (0xF8 and
 * above) pass through without disturbing the parse state. Running status
 * across messages is honored. Bytes that form no complete message yet return
 * zero and keep their state for the next feed call.
 *
 * Soundfont: kh_mpu401_begin() takes the K-006 verdict plus the K-007 pick
 * (S4, midi_sf base name) and the soundfonts folder, then loads that file
 * with fluid_synth_sfload(). An empty pick loads the known GM style file
 * first (Roland.SC-55.sf2, then SC-55.sf2, same order the K-006 existence
 * check uses). K-011c: verdict GM (1) also tries fluid_synth_sfload() from
 * sf_dir, or the exe-relative KH_MIDI_GM_DIR folder when sf_dir is NULL/empty. A missed load keeps
 * the synth up with no soundfont (the K-006 verdict slot one, plain GM)
 * instead of failing the open, silent with one stderr line on the GM path.
 * SF3 needs libsndfile, which this build does not link, so SF3 load failure also falls
 * back to that slot; see the K-008b note.
 *
 * K-009 hookup: kh_mpu401_data() returns the count of MIDI events it really
 * dispatched. A positive count means the game used the MIDI path, so the
 * future MPU401_Init body calls ui::ch_seen_midi_mark(s) from
 * src/settings/kh_settings.h when the count is positive. Quiet on the wire
 * leaves ch_seen bit7 clear; no sensing is invented here.
 */
#ifndef KH_USE_FLUIDSYNTH
/* KH_USE_FLUIDSYNTH undefined: OFF. Nothing declared, nothing included. */
#else

#include <stdint.h>   /* K-011b: render_add·vol 입출력 int16_t (OFF는 여전히 무포함) */

/* ---- K-006 verdict carrier (1/2/3) ----
 * Caller passes ui::midi_resolve() / midi_resolve_dirs() output unchanged:
 * 1 = base GM slot, 2 = user soundfont, 3 = real tone module (ROM). */
enum kh_midi_backend {
    KH_MIDI_BE_GM = 1,
    KH_MIDI_BE_SF = 2,
    KH_MIDI_BE_ROM = 3
};

struct kh_mpu401_begin_arg {
    int resolved;        /* K-006 verdict: 1/2/3 (0 = caller did not resolve, handled as 1) */
    const char *sf_name; /* K-007 midi_sf base name, "" = auto; used only when resolved is 2 */
    const char *sf_dir;  /* soundfonts folder path; NULL or "" = GM default dir (KH_MIDI_GM_DIR) */
    unsigned rate;       /* K-013: core mixer actual freq (mixer.freq). 0 = unknown -> synth default. hook fills from mixer config (MPU401_Init runs before MIXER_Init); MIXER_Init tail pushes the actual freq via kh_fluid_set_rate. */
};

/* K-011c: GM 기본 슬롯 폴더 — exe 옆 상대 폴더명. begin()은 resolved=GM(1)에서도
 * sf_dir이 NULL/빈칸이면 <exe dir>\soundfonts에서 Roland.SC-55.sf2 -> SC-55.sf2 순으로
 * fluid_synth_sfload()를 시도한다. miss면 신스는 열어 둔 채 무음 + stderr 1줄.
 * 저장소 안 복사 금지, 엔진 연동(S3·S5·S6)은 손대지 않는다. */
#define KH_MIDI_GM_DIR "soundfonts"

/* Open the synth and load the S4 pick. Returns FLUID_OK when the synth is
 * ready (even with GM fallback), FLUID_FAILED only when no synth exists. */
int kh_mpu401_begin(const struct kh_mpu401_begin_arg *arg);

/* System reset, then release synth and settings. Safe to call when closed. */
void kh_mpu401_end(void);

/* Feed a block of UART bytes. Returns the count of MIDI events really sent
 * to the synth, or a negative FluidSynth error on failure. */
int kh_mpu401_data(const unsigned char *d, unsigned long n);

/* Feed one UART byte. Returns 1 when a message completed and was sent,
 * 0 while gathering or ignoring, negative on synth error. */
int kh_mpu401_byte(unsigned char b);

/* K-018c: 종료 시 「kh_midi_count bytes=N noteon=M」 1줄을 stderr에 남긴다. */
void kh_midi_log_count(void);

/* K-078: 입구 계수 읽기(메인 스레드 10초 틱용). 로그를 찍지 않고 값만 돌려준다. */
void kh_fluid_counters(unsigned long *bytes, unsigned long *noteon);

/* Nonzero synth present check: FLUID_OK = ready, FLUID_FAILED = closed. */
int kh_fluid_ready(void);

/* One MIDI event each, straight into the matching fluid_synth_* call. */
int kh_fluid_noteon(int chan, int key, int vel);
int kh_fluid_noteoff(int chan, int key);
int kh_fluid_cc(int chan, int ctrl, int val);
int kh_fluid_program_change(int chan, int program);

/* Full sysex blob including 0xF0..0xF7, straight into fluid_synth_sysex(). */
int kh_fluid_sysex(const char *data, int len);

/* Load one more soundfont file by path, stacked with reset_presets set. */
int kh_fluid_sfload(const char *filename);

/* K-013: core mixer actual freq push (mixer.freq, set by MIXER_Init tail
 * after SDL audio open, audio still paused). Stores the rate for the next
 * begin(); if the synth is already open with a different rate it is
 * recreated at the new rate and the loaded soundfonts are reloaded.
 * Out-of-range values are ignored. */
void kh_fluid_set_rate(unsigned freq);

/* K-011b: K-009 게임별 MIDI 게인 0..100 (기본 100). render_add 안에서 곱한다. */
int kh_fluid_vol_midi_set(int v);
int kh_fluid_vol_midi_get(void);

/* K-109: MIDI 리버브/코러스 단계 0 끔 1 약 2 기본 3 강. 열린 신스에 바로 걸고
 * 저장해 두어 다음 Begin 때 다시 건다. 기본(2) = 기존과 같은 소리. */
int kh_fluid_fx_set(int rev, int cho);

/* K-013: 신스 PCM n프레임을 뽑아(합성기 생성 시점의 rate, 코어 믹서 실제
 * freq와 동일 — synth.sample-rate는 begin 인자 rate 또는 kh_fluid_set_rate
 * 값으로 설정, 고정값 없음) 스테레오->모노 평균
 * 후 vol_midi를 곱해 out(모노 버퍼)에 가산·클램프. out은 호출자가 준 모노 버퍼
 * (게임 코어 믹서는 0으로 채운 temp를 주고받아 L/R에 더함). 신스 없음·
 * 인자 불량은 가산 없이 FLUID_FAILED (호출자는 무음 유지). */
int kh_fluid_render_add(int16_t *out, int n);

/* 스테레오 변형: L/R 평균 없이 인터리브 그대로 out_lr(2*n int16)에 가산·클램프. */
int kh_fluid_render_add_stereo(int16_t *out_lr, int n);

/* All notes off on one channel, or every channel when out of 0..15. */
int kh_fluid_all_notes_off(int chan);

/* fluid_synth_system_reset() on the open synth. */
int kh_fluid_system_reset(void);
void kh_fluid_log_programs(const char *tag); /* K-240 */
/* K-244: 신스 렌더 계측 — 마지막 take 이후 호출 수·프레임 수·합계 us·최대 us, 읽으면 0 으로 */
void kh_fluid_perf_take(unsigned long long *calls, unsigned long long *frames, unsigned long long *us, unsigned long long *maxus);

#endif /* KH_USE_FLUIDSYNTH */
