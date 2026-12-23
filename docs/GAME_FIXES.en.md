# Game-specific fixes

[한국어](GAME_FIXES.md)

For each game: **why it failed, how it was fixed, and what the fix can do to other games.** Read this before fixing another game, and add an entry afterwards. Anything we did not confirm is marked as such.

| Game | Symptom | Reach | Version |
|---|---|---|---|
| Policenauts | stops at the Konami logo; later a 31-second wait | this game's CD only | 0.8.2 |
| Policenauts | starts without its CD | every game (automatic setup) | 0.8.2 |
| Kuro no Danshou | freezes at the first sound effect | games that play sound the same way | 0.8.2 |
| Guynarock R | app closes after about 44 seconds | this game only (by name) | 0.8.2 |
| Gensei Kitan | start disk not found, closes at once | games with built-in settings | 0.8.2 |
| Games on `.ccd` images | silence or the wrong song from the second track | every `.ccd` game | 0.8.2 |
| Games using the PC-98 sound driver (AVSDRV) | app closes after resuming | every game (at start) | 0.8.2 |
| Branmarker, Eimmy to Yobanaide | stop at the first voiced line | every game (default speed) | 0.8.0, 0.8.2 |

## Policenauts

**Stops at the logo, 31-second wait**
- **Why**: its CD driver asks the drive for the current position to learn that music has ended. The answer after the end differed from a real drive, so the game never noticed. DOSBox-X has a workaround, but only when the game program is started directly, not when booting a hard disk image.
- **Fix**: first the workaround (answering with an error) was enabled for hard disk boots. The logo passed, but the error's length did not match the request and the driver waited 10 seconds twice. The drive now answers like a real one, with **the position just past the end**. Logo to title takes about 9 seconds.
- **Other games**: active only when the CD's track layout is exactly that of Policenauts (the original and patched discs share it). A rebuilt CD with a different layout is not recognised. If another game stops when music ends, try `cd_end_err=1` in its `game.ini` (answers with an error); `0` turns it off.
- **Code**: `GetAudioSub`, `kh_toc_is_pn` in `core_mirror/dos/cdrom_image_K316.cpp` (K-316, K-334)

**Starts without its CD**
- **Why**: automatic setup left the CD slot empty when a folder held both a hard disk and a CD image.
- **Fix**: the CD image in the folder is used; a `.ccd` or `.cue` sheet is preferred because it lists the music tracks.
- **Other games**: applies to **every game with a hard disk and a CD image**. An unrelated CD image in the same folder may get attached. Change it in This-game settings.
- **Code**: `auto_profile` in `src/settings/kh_prof.h` (K-312)

## Kuro no Danshou

- **Why**: it plays effects by writing values one by one to the YM2608 (ADPCM direct D/A). The chip raises a "ready" flag for each value; that mode was not emulated, so the flag never came and the game waited forever. Original and patched versions behaved alike.
- **Fix**: the mode is now emulated. The flag is raised at the rate given in the chip manual and the values are played.
- **Other games**: runs only when a game turns that mode on. Normal ADPCM playback takes the old path and recorded identically. Games using the mode may now make sounds where they were silent or froze.
- **Remaining**: the position inside such an effect is not kept in a save state.
- **Code**: `adpcmg_K333.c`, `adpcmc_K333.c` in `core_mirror/hardware/snd_pc98/sound/` (K-333)

## Guynarock R

- **Why**: DOSBox-X blocks access outside a program's memory segment. With that check on, this game closes after about 44 seconds. We did not trace which instruction triggers it.
- **Fix**: the check is relaxed for this game (`segment limits=false`). It used to be recognised by folder name only; disk and CD image names now count too. The app asks once at the first start.
- **Other games**: only names containing `guynarock` or 「가이나록」 match. **Do not enable it globally**: it also lets genuine errors through. For another game that closes midway, set `special_segment_limits=0` for that game ([guide](EXTRA_DB.en.md), section 6).
- **Code**: `resolve`, `special_apply` in `src/settings/kh_prof.h` (K-181, K-328, K-342)

## Gensei Kitan

- **Why**: built-in settings name the start disk by sha1. A newer patch changed that disk, so no image matched and the app tried to open the sha1 text itself as a file, then closed.
- **Fix**: when exactly **one listed disk is missing and one image is left over**, the leftover goes into that slot.
- **Other games**: applies to every multi-disk game with built-in settings. A single unrelated image in the folder could be picked. With two or more left over, nothing is changed.
- **Code**: `src/settings/kh_prof.h` (K-332)

## Games on `.ccd` images

- **Why**: while reading the track list, the start offset of the previous track was not cleared and was added again. The first music track was right, later ones pointed past the image or at another song.
- **Fix**: the values are cleared for each track.
- **Other games**: affects every `.ccd` game; `.cue` uses a different path. Checked with five `.ccd` games.
- **Code**: `CloneCDEntryToTrack` in `core_mirror/dos/cdrom_image_K316.cpp` (K-319)

## Games using the PC-98 sound driver (AVSDRV)

- **Why**: the app stands in for this driver through a callback that was created when the game first opened the driver. Resuming a saved state in a fresh app called it before it existed.
- **Fix**: it is created when the app starts, always with the same number.
- **Other games**: created for every game but unused unless the driver is called. When adding callbacks later, **changing their order can break older saved states.**
- **Code**: `k128_cb_preinstall` in `core_mirror/hardware/pc98_fm_K127.cpp` (K-314)

## Branmarker, Eimmy to Yobanaide

- **Why**: voices are read from CD while playing, and a slow CPU setting falls behind, so the game waits forever at the first voiced line. Measured on Branmarker: `cycles` 4049 stops, 4050 passes. The old default was 3000.
- **Fix**: 0.8.0 raised the default to 4500 and fixed both games at 20000. 0.8.2 removed the fixed value: 4500 is enough, 20000 was too heavy for slow devices, and Branmarker 2 was caught by its similar name.
- **Other games**: **the 4500 default applies to every game.** Lower it for a game that runs too fast. If a CD game stops at voiced lines, raise `cycles` first. Setting it below 4050 brings the stop back in these two.
- **Code**: `resolve` in `src/settings/kh_prof.h` (K-212, K-343)

## Adding an entry

Four lines under the game's name: **why, fix, other games, code.** Under "other games", always say how the game is recognised (name, sha1, CD layout, chip state) and how to turn the fix off.
