/* K-358 minimal stand-in for snddrv/src/sound.h.
 * The MAME sound driver is not compiled or linked into kh88.dll; the
 * libretro frontend only needs INT16 here (finalmix/samples_this_frame
 * are defined in libretro.c itself). */
#ifndef __SOUND_H__
#define __SOUND_H__
#include <stdint.h>
#ifndef INT16
#define INT16 int16_t
#endif
#endif
