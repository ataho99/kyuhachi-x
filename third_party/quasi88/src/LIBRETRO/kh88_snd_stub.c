/* kh88_snd_stub.c -- K-358: empty xmame_* bodies.
 * The MAME sound driver (snddrv) and fmgen are deliberately not compiled
 * or linked into kh88.dll: guest sound-chip register writes are forwarded
 * to the host (kh88_opn_cb in soundbd.c) and rendered by the host's own
 * YM2608. Sound-chip timers/IRQs live in the engine (intr.c/soundbd.c),
 * so they keep working with these stubs. This is the one file where
 * empty function bodies are allowed. */
#include "quasi88.h"
#include "snddrv.h"

int xmame_config_init(void) { return TRUE; }
void xmame_config_exit(void) { }
const T_CONFIG_TABLE *xmame_config_get_opt_tbl(void) { return NULL; }
void xmame_config_show_option(void) { }
int xmame_config_check_option(char *opt1, char *opt2, int priority) { (void)opt1; (void)opt2; (void)priority; return 0; }
int xmame_config_save_option(void (*real_write)(const char *opt_name, const char *opt_arg)) { (void)real_write; return 0; }
T_SNDDRV_CONFIG *xmame_config_get_sndopt_tbl(void) { return NULL; }

int xmame_has_sound(void) { return FALSE; }
int xmame_has_audiodevice(void) { return FALSE; }
int xmame_has_mastervolume(void) { return FALSE; }

int xmame_sound_start(void) { return TRUE; }
void xmame_sound_update(void) { }
void xmame_update_video_and_audio(void) { }
void xmame_sound_stop(void) { }
void xmame_sound_suspend(void) { }
void xmame_sound_resume(void) { }
void xmame_sound_reset(void) { }

byte xmame_dev_sound_in_data(void) { return 0xff; }
byte xmame_dev_sound_in_status(void) { return 0x00; }
void xmame_dev_sound_out_reg(byte data) { (void)data; }
void xmame_dev_sound_out_data(byte data) { (void)data; }
byte xmame_dev_sound2_in_data(void) { return 0xff; }
byte xmame_dev_sound2_in_status(void) { return 0x00; }
void xmame_dev_sound2_out_reg(byte data) { (void)data; }
void xmame_dev_sound2_out_data(byte data) { (void)data; }
void xmame_dev_beep_out_data(byte data) { (void)data; }
void xmame_dev_beep_cmd_sing(byte flag) { (void)flag; }
void xmame_dev_sample_motoron(void) { }
void xmame_dev_sample_motoroff(void) { }
void xmame_dev_sample_headdown(void) { }
void xmame_dev_sample_headup(void) { }
void xmame_dev_sample_seek(void) { }
void xmame_dev_sound_timer_over(int timer) { (void)timer; }

int xmame_cfg_get_mastervolume(void) { return 0; }
void xmame_cfg_set_mastervolume(int vol) { (void)vol; }
int xmame_cfg_get_mixer_volume(int ch) { (void)ch; return 0; }
void xmame_cfg_set_mixer_volume(int ch, int level) { (void)ch; (void)level; }
int xmame_cfg_get_use_fmgen(void) { return FALSE; }
int xmame_cfg_set_use_fmgen(int enable) { (void)enable; return FALSE; }
int xmame_cfg_get_use_samples(void) { return FALSE; }
int xmame_cfg_set_use_samples(int enable) { (void)enable; return FALSE; }
int xmame_cfg_get_sample_freq(void) { return 44100; }
int xmame_cfg_set_sample_freq(int freq) { (void)freq; return 44100; }

int xmame_wavout_open(const char *filename) { (void)filename; return FALSE; }
int xmame_wavout_opened(void) { return FALSE; }
void xmame_wavout_close(void) { }
int xmame_wavout_damaged(void) { return FALSE; }

const char *xmame_version_mame(void) { return ""; }
const char *xmame_version_fmgen(void) { return ""; }

/* pcg8100.c (wavetable board) asks the sound driver for a buffer position;
 * no driver is linked, so the answer is always 0. */
int sound_scalebufferpos(int value) { (void)value; return 0; }
