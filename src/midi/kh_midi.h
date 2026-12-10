#pragma once
/* kh_midi.h -- K-066: MIDI backend dispatcher (MPU hook output -> one backend).
 *
 * Backends: FluidSynth (GM/GS, the existing path) + munt MT-32/CM-32L.
 * Compiled only when KH_USE_FLUIDSYNTH is defined; the dispatcher adds one
 * branch around the unchanged fluid calls, so the GM path renders
 * bit-identically (tempo/stereo/volume untouched).
 *
 * Selection is per game (Settings::midi_synth, 0 = GM default, 1 = MT-32, 2 = CM-32L).
 * K-083: 1의 뜻은 그대로 MT-32 ROM, 2는 CM-32L ROM. 저장된 0/1 파일은 그대로 읽힌다.
 * The original DOSBox-X midi/mpu401 objects stay unlinked (K-065 decision).
 */
#ifdef KH_USE_FLUIDSYNTH

#include <stdint.h>

#include "midi/kh_midi_fluid.h"
#ifdef KH_USE_MT32
#include "midi/kh_midi_mt32.h"
#endif

/* Backend ids. KH_SYNTH_GM keeps the exact fluid call sequence.
 * K-083: CM-32L 추가. g_cur(열린 엔진)는 GM/MT32계, g_want(요청값)는 0/1/2. */
enum kh_midi_synth {
    KH_SYNTH_GM = 0,
    KH_SYNTH_MT32 = 1,
    KH_SYNTH_CM32L = 2
};

/* Open the chosen backend (closes the other). GM reuses the fluid begin args
 * unchanged; MT-32/CM-32L use rom_dir (NULL/"" = default search).
 * K-083: 1 = mt32 first cm32l fallback (K-081), 2 = cm32l only (missing -> NO_ROM).
 * Missing ROM falls back to GM and kh_midi_no_rom_note() returns the one-line note. */
int kh_midi_begin_sel(int synth, const struct kh_mpu401_begin_arg *arg, const char *rom_dir);

/* Per-game apply from gh_apply_volume: switch backend only when the game's
 * choice differs from the open one (fluid reloads the soundfont on reopen,
 * so no-op when unchanged). Game launch and menu return both pass here. */
void kh_midi_apply_game(int synth);

/* Currently open backend (KH_SYNTH_GM when nothing is open, else KH_SYNTH_MT32 engine).
 * K-083: CM-32L값도 열린 엔진은 MT32. 요청값 구분은 kh_midi_want(). */
int kh_midi_current(void);

/* K-078: last requested value 0/1/2 (g_want). Read-only for logging. */
int kh_midi_want(void);

/* K-078: read the open backend's entry counters (main-thread tick).
 * Writes nothing to any log. */
void kh_midi_count_sel(unsigned long *bytes, unsigned long *noteon);

/* ROM-missing note after an MT-32 request fell back to GM, else NULL. */
const char *kh_midi_no_rom_note(void);

/* K-088: 열린 MT-32 파트(0..8)의 현재 음색 이름, 없으면 NULL. 표시 전용. */
const char *kh_midi_part_patch_name(int part);

/* K-089: 열린 MT-32 액정(munt display state) — 뒤 공백 제거. GM·닫힘은 "".
 * out은 21바이트 이상. 표시 전용 읽기. */
int kh_midi_lcd_text(char *out, unsigned n);

/* Byte/block feed into the open backend. Same return contract as the
 * fluid feed (positive = events sent, negative = backend failure). */
int kh_midi_data_sel(const unsigned char *d, unsigned long n);
int kh_midi_byte_sel(unsigned char b);

/* Mixer add path (core_patches call these instead of kh_fluid_* directly).
 * GM: the same kh_fluid_render_add_stereo call as before, unchanged. */
int kh_midi_render_add_stereo(int16_t *out_lr, int n);

/* K-093c: player-device add path. Same as above but ignores g_paused
 * (in-game menu / background render mute is a game-mixer rule; the MIDI
 * player has its own SDL device and its own backpressure in khmp::poll).
 * Game mixer callers keep using the gated version above — unchanged. */
int kh_midi_render_add_stereo_np(int16_t *out_lr, int n);

/* Rate push (MIXER_Init tail): forwarded to the open backend. */
void kh_midi_set_rate(unsigned freq);

/* Volume (game MIDI gain 0..100): forwarded to both backends so switching
 * keeps vol_midi. */
int kh_midi_vol_set(int v);

/* K-109: 리버브/코러스 단계 0 끔 1 약 2 기본 3 강. 저장 후 열린 백엔드에 바로
 * 적용한다 (fluid = 리버브+코러스, munt = 리버브만. 코러스는 munt에 없음).
 * 다음 Begin 때 저장값이 다시 걸려 음원 전환·곡 전환·게임 시작 때 유지된다.
 * 기본(2,2) = 기존과 같은 소리. */
void kh_midi_fx_set(int rev, int cho);

/* Ready check + close + count line for the open backend. */
int kh_midi_ready_sel(void);
void kh_midi_end_sel(void);
void kh_midi_log_count_sel(void);

/* K-085: SysEx + 채널 상태 기억 비우기 (새 게임 시작 시). */
void kh_midi_clear_mem(void);

/* K-077: in-game menu / background pause. on=true: all notes off on both
 * backends + dispatcher mutes MIDI render (mixer keeps FM/PCM/CD/menu SFX).
 * on=false: unmute + all notes off again so no hanging note resumes.
 * Lock order is always dispatcher -> backend (same as K-075). */
void kh_midi_pause(bool on);
bool kh_midi_paused(void);

#endif /* KH_USE_FLUIDSYNTH */
