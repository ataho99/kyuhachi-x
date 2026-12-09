#pragma once
/* kh_midi.h -- K-066: MIDI backend dispatcher (MPU hook output -> one backend).
 *
 * Backends: FluidSynth (GM/GS, the existing path) + munt MT-32/CM-32L.
 * Compiled only when KH_USE_FLUIDSYNTH is defined; the dispatcher adds one
 * branch around the unchanged fluid calls, so the GM path renders
 * bit-identically (tempo/stereo/volume untouched).
 *
 * Selection is per game (Settings::midi_synth, 0 = GM default, 1 = MT-32).
 * The original DOSBox-X midi/mpu401 objects stay unlinked (K-065 decision).
 */
#ifdef KH_USE_FLUIDSYNTH

#include <stdint.h>

#include "midi/kh_midi_fluid.h"
#ifdef KH_USE_MT32
#include "midi/kh_midi_mt32.h"
#endif

/* Backend ids. KH_SYNTH_GM keeps the exact fluid call sequence. */
enum kh_midi_synth {
    KH_SYNTH_GM = 0,
    KH_SYNTH_MT32 = 1
};

/* Open the chosen backend (closes the other). GM reuses the fluid begin args
 * unchanged; MT-32 uses rom_dir (NULL/"" = default search). MT-32 without
 * ROM falls back to GM and kh_midi_no_rom_note() returns the one-line note. */
int kh_midi_begin_sel(int synth, const struct kh_mpu401_begin_arg *arg, const char *rom_dir);

/* Per-game apply from gh_apply_volume: switch backend only when the game's
 * choice differs from the open one (fluid reloads the soundfont on reopen,
 * so no-op when unchanged). Game launch and menu return both pass here. */
void kh_midi_apply_game(int synth);

/* Currently open backend (KH_SYNTH_GM when nothing is open). */
int kh_midi_current(void);

/* ROM-missing note after an MT-32 request fell back to GM, else NULL. */
const char *kh_midi_no_rom_note(void);

/* Byte/block feed into the open backend. Same return contract as the
 * fluid feed (positive = events sent, negative = backend failure). */
int kh_midi_data_sel(const unsigned char *d, unsigned long n);
int kh_midi_byte_sel(unsigned char b);

/* Mixer add path (core_patches call these instead of kh_fluid_* directly).
 * GM: the same kh_fluid_render_add_stereo call as before, unchanged. */
int kh_midi_render_add_stereo(int16_t *out_lr, int n);

/* Rate push (MIXER_Init tail): forwarded to the open backend. */
void kh_midi_set_rate(unsigned freq);

/* Volume (game MIDI gain 0..100): forwarded to both backends so switching
 * keeps vol_midi. */
int kh_midi_vol_set(int v);

/* Ready check + close + count line for the open backend. */
int kh_midi_ready_sel(void);
void kh_midi_end_sel(void);
void kh_midi_log_count_sel(void);

#endif /* KH_USE_FLUIDSYNTH */
