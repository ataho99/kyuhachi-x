# Third-party notices

Kyuhachi X is distributed under GPL-2.0 (see `LICENSE`). It bundles or links the following.

| Component | License | Where |
|---|---|---|
| DOSBox-X (parts, modified) | GPL-2.0 | `core_patches/`, `core_added/`, `core_mirror/` (includes the CD image code and the Neko Project II sound code that DOSBox-X carries), pinned in `third_party/DOSBOX_X.lock` |
| SDL2 | zlib | linked |
| zlib | zlib | linked |
| libpng | libpng | linked |
| FluidSynth (SoundFont synthesizer, © FluidSynth project contributors, https://www.fluidsynth.org) | LGPL-2.1 | statically linked; full text: `licenses/FluidSynth_LICENSE_LGPL-2.1.txt`, authors: `licenses/FluidSynth_AUTHORS.txt` |
| munt libmt32emu 2.8.6 (Roland MT-32/CM-32L emulation library, © munt project contributors) | LGPL-2.1 | `../third_party/munt` (read only, statically linked; full text below in `LICENSE`. Control/PCM ROMs are the user's own and are never bundled) |
| MidiConverters rcp2mid.c / mmd2mid.c / midi_funcs.h (© Valley Bell, https://github.com/ValleyBell/MidiConverters) — K-090 ported to memory-input/SMF-memory-output in `src/midi/kh_rcpm.h` (no file I/O, no exit, no globals, bounds-checked; original headers kept) | GPL-2.0 (same as this program; full text in `LICENSE`) | ported code: `src/midi/kh_rcpm.h` |
| Neodgm (NeoDunggeunmo), © 2017-2021 Eunbin Jeong (Dalgona.) | SIL OFL 1.1 | source: `legacy/work_t52i/OFL_neodgm.txt` |
| built-in bitmap font (derived from Neodgm by the Kyuhachi team, embedded in the program as `src/gensei_embed.h`) | SIL OFL 1.1 | built in |
| Galmuri (menu font sheets `res/fonts/menu/galmuri14.bmp`, `galmuri14b.bmp`, and on Android `galmuri11.bmp`, `galmuri11bold.bmp`, `galmurimono11.bmp`, rasterized by the Kyuhachi team; https://github.com/quiple/galmuri) | SIL OFL 1.1 | `res/fonts/menu/LICENSE_Galmuri_OFL.md` |
| M-Galmuri (menu font sheets `res/fonts/menu/mg*.bmp` and game font `res/fonts/kr_mg15.bmp`, rasterized by the Kyuhachi team; https://github.com/MonadABXY/mgalmuri-font) | SIL OFL 1.1 | `res/fonts/menu/OFL_MGalmuri.txt`, `README_MGalmuri.md` |
| MaruMinya (Android game fonts `fonts/jp_maruminya.bmp` from x12y12pxMaruMinya by hicc, `fonts/kr_maruminya.bmp` from x12y12pxMaruMinyaHangul by quiple, rasterized by the Kyuhachi team; https://github.com/hicchicc/x12y12pxMaruMinya, https://quiple.dev) | SIL OFL 1.1 | in the APK only; `licenses/MaruMinya_OFL-1.1.txt` |
| `fonts/jp_default.bmp` (Android) | not identified | in the APK only; Japanese bitmap sheet in Anex86 layout, original author not identified |
| Shinonome 16 dot Gothic (`shnmk16.bdf`, JIS X 0208), converted to `res/fonts/shinonome16_jp.fnt` | Public Domain | notice: `legacy/work_t52i/shinonome16_LICENSE.txt` |
| SDL_GameControllerDB (`gamecontrollerdb.txt`) | zlib | notice: `legacy/work_t48e4/LICENSE_gamecontrollerdb.txt` |
| Sharp-Shimmerless shader | CC0 | converted, built in |
| CRT power-on / power-off sound effects (`res/disk-noises/crt_on.wav`, `crt_off.wav`) — "TV_CRT_PAL_TurnOn.wav" (https://freesound.org/people/firefreak/sounds/65400/) and "TV_CRT_PAL_TurnOff.wav" (freesound 65399, https://freesound.org/people/firefreak/sounds/65399/) by firefreak, licensed CC BY 3.0 (https://creativecommons.org/licenses/by/3.0/). Modified by the Kyuhachi team: decoded from the freesound preview mp3 (not the original wav) and converted to 44.1 kHz mono 16-bit; cut to 1.5 s (65400, 0.060–1.560 s) and 0.6 s (65399, 0.968–1.568 s) with short fades; gain applied (power-on level matched to the existing disk noises, power-off kept at its original ratio) | CC BY 3.0 | `res/disk-noises/` |

The full license texts of the bundled fonts and the GPL are in the `LICENSE` file shipped with each package.

Not distributed: game images, NEC BIOS / font ROMs, FREECG98, original game fonts, YM2608 rhythm samples.
- stb_image v2.32 (https://github.com/nothings/stb, Sean Barrett) — public domain / MIT. PNG decoding for user touch-marker images (src/ui/stb_image.h, unmodified).
- stb_truetype v1.28 (https://github.com/nothings/stb, Sean Barrett) - public domain / MIT. Bakes the user's own TTF/OTF into bitmap fonts at runtime; fonts are read from the user's device and not bundled (src/text/stb_truetype.h, unmodified).

- gamedb_ko.ini: descriptions written for Kyuhachi X. Patch author names are credited in each entry (patch_by).

한글 제목·제작사·발매일·장르 일부의 출처: 한줌팩 정리자
