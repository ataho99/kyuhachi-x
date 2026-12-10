#pragma once
/* kh_midi_mt32.h -- K-066: MT-32/CM-32L backend (munt libmt32emu, static link).
 *
 * Option KH_USE_MT32, default OFF (macro undefined = OFF).
 * OFF: this header contributes zero symbols and zero includes, exactly like
 * kh_midi_fluid.h does when KH_USE_FLUIDSYNTH is off.
 * ON: declarations only. Bodies live in midi/kh_midi_mt32.cpp and call the
 * real munt C API (mt32emu_create_context/add_rom_file/open_synth/play_msg/
 * play_sysex/render_float) from the read-only checkout at
 * ../third_party/munt (never copied into the repo, never linked as a DLL).
 * ROM images are the user's own (midi_roms folder, read only); without them
 * begin() reports KH_MT32_NO_ROM and the dispatcher falls back to GM.
 *
 * Byte path mirrors kh_midi_fluid.h: the MPU-401 caller feeds raw UART bytes
 * with kh_mt32_byte() or a block with kh_mt32_data(). Channel voice bytes
 * (note on/off, velocity-zero on treated as off by the engine, control
 * change, program change, channel/key pressure, pitch bend) become playMsg
 * calls; sysex (0xF0 through 0xF7) becomes playSysex. Realtime bytes (0xF8
 * and above) are ignored without disturbing parse state. Running status
 * across messages is honored. No invented fallback synthesis exists here.
 */
#ifndef KH_USE_MT32
/* KH_USE_MT32 undefined: OFF. Nothing declared, nothing included. */
#else

#include <stdint.h>   /* render_add/vol int16_t (OFF is still zero-include) */

/* Return codes. OK/FAILED match FLUID_OK/FLUID_FAILED values (0/-1) so the
 * mixer add path treats both backends uniformly; NO_ROM is ours. */
#define KH_MT32_OK 0
#define KH_MT32_FAILED -1
#define KH_MT32_NO_ROM 1

struct kh_mt32_begin_arg {
    const char *rom_dir; /* midi_roms folder; NULL or "" = default search
                          * (exe-side midi_roms, then ./midi_roms;
                          *  Android: external storage midi_roms) */
    unsigned rate;       /* 0 = mixer freq via kh_mt32_set_rate (K-013 style),
                          * else explicit output rate. No fixed literal. */
    int want;            /* K-083: 1 = MT-32 value (mt32 first, cm32l fallback, K-081 kept),
                          * 2 = CM-32L value (cm32l only, missing -> NO_ROM->GM, no silent swap).
                          * 0/other = same as 1. */
};

/* Open the synth on the user's ROMs. KH_MT32_OK = MT-32 ready,
 * KH_MT32_NO_ROM = no usable ROM found (caller falls back to GM),
 * KH_MT32_FAILED = engine failure. */
int kh_mt32_begin(const struct kh_mt32_begin_arg *arg);

/* Close the synth and context. Safe to call when closed. */
void kh_mt32_end(void);

/* Feed a block of UART bytes. Returns the count of MIDI events really sent
 * to the synth, or KH_MT32_FAILED on engine failure. */
int kh_mt32_data(const unsigned char *d, unsigned long n);

/* Feed one UART byte. Returns 1 when a message completed and was sent,
 * 0 while gathering or ignoring, negative on synth failure. */
int kh_mt32_byte(unsigned char b);

/* K-018c style: print one count line to stderr (Android: log). */
void kh_mt32_log_count(void);

/* K-078: 입구 계수 읽기(메인 스레드 10초 틱용). 로그를 찍지 않고 값만 돌려준다. */
void kh_mt32_counters(unsigned long *bytes, unsigned long *noteon);

/* K-078: 마지막 MT-32 열기 성공 요약(romdir + control/pcm ROM id + rate).
 * 성공한 적이 없으면 빈 문자열. 호스트가 gh_log로 게임 로그에 옮겨 적는다. */
const char *kh_mt32_last_open_info(void);

/* Nonzero synth present check: KH_MT32_OK = ready, KH_MT32_FAILED = closed. */
int kh_mt32_ready(void);

/* One MIDI event each, straight into the matching mt32emu play call. */
int kh_mt32_noteon(int chan, int key, int vel);
int kh_mt32_noteoff(int chan, int key);
int kh_mt32_cc(int chan, int ctrl, int val);
int kh_mt32_program_change(int chan, int program);

/* Full sysex blob including 0xF0..0xF7, straight into playSysex. */
int kh_mt32_sysex(const char *data, int len);

/* K-011b style: game MIDI gain 0..100 (default 100). Multiplied in render. */
int kh_mt32_vol_set(int v);
int kh_mt32_vol_get(void);

/* K-109: munt 리버브 단계 0 끔 1 약 2 기본 3 강. 열린 신스에 바로 걸고
 * 저장해 두어 다음 open 때 다시 건다. 기본(2) = 기존과 같은 소리
 * (reverb enabled + output gain 1.0). 코러스는 munt에 없음. */
int kh_mt32_fx_set(int rev);

/* K-013 style: core mixer actual freq push. The synth renders at this rate
 * (setStereoOutputSampleRate before open). When the rate changes while open,
 * the synth reopens on the same ROMs. Out-of-range values are ignored. */
void kh_mt32_set_rate(unsigned freq);

/* Stereo variant: synth L/R float rendered, vol_midi applied, added onto
 * out_lr (2*n int16, caller zeroed) with clamping. Same contract as
 * kh_fluid_render_add_stereo so the mixer add path is identical. */
int kh_mt32_render_add_stereo(int16_t *out_lr, int n);

/* All notes off on one channel, or every channel when out of 0..15. */
int kh_mt32_all_notes_off(int chan);

/* K-088: 열린 MT-32 파트(0..8)의 현재 음색 이름, 없으면 NULL. 표시 전용. */
const char *kh_mt32_part_patch_name(int part);

/* K-089: 열린 MT-32 액정(munt display state, 20자) — 뒤 공백 제거, 비었으면 "".
 * 닫혀 있으면 "". 표시 전용 읽기(신스 상태 불변). out은 21바이트 이상. */
int kh_mt32_lcd_text(char *out, unsigned n);

/* Channel reset (all notes off + sustain off on every channel). */
int kh_mt32_system_reset(void);

#endif /* KH_USE_MT32 */
