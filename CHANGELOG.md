# Changelog

## v0.8.3

**Install over your current version; do not uninstall it first.** Saves and settings from 0.8.2 carry on as they are.

If you have many games, **the first start after installing** takes longer because the list is rebuilt (about 36 seconds for 285 games). The screen shows how far it is. Later starts are quick.

### New
- **New touch controls (Android).** Only the buttons you need are on the screen, and you can drag them. Their size is in the settings. In games that use a mouse, the screen works as a trackpad. The button style is Framed, Letters or Off, and the colour follows the menu colour. If you had moved the buttons of the older layout yourself, that layout is kept.
- **Take saves out of a game's disk and put them back.** Save data > Files on disk. You can carry your progress over to a newer patch.
- **Your place is lost less often.** It is saved automatically even when you leave with the home button or the window's X. In a game you have just started, this begins after three minutes, to protect the place you were at before. The place just before a load is also kept, as "Before loading".
- **Snow falls behind the menus.** If you had stars there, they change to snow. If you had chosen another effect or turned it off, nothing changes. Change it or turn it off in Settings > Menu & Fonts > Background effect.
- **Burn-in guard.** When nothing is touched for a while, the bottom screen of a dual-screen device turns off and the menu dims. The default is 3 minutes, and it can be turned off.
- **Game database editor (Windows and Android).** Change game titles and descriptions from Tools.
- **Finding a pad button is easier.** On the Pad buttons screen, choose the first row and press a button on the pad to jump to its row. The whole D-pad can be switched to the number pad at once.
- **Cover pictures.** Make a covers folder inside your games folder and put a png with the same name as the game file in it. It is shown in the information box.
- More Korean-patched games are recognised (Lunatic Dawn, Mobile Suit Gundam 0083, Gatchaman and others).

### Changed
- The default font for Korean-patched games is now Tangba. If you keep a font file next to the game, nothing changes.
- The settings menu is sorted by kind.
- (Two-screen devices) Menus that popped up as small windows on the lower screen are now large buttons for the finger.
- Rusty (Korean version) now walks with the D-pad right away. If you changed the D-pad yourself, yours is kept.
- Unused parts were removed, so the app is smaller. The top line now shows only the name and version.

### Fixed
Screen and controls
- (Android) Some menu rows did not react to touch, including Save and Load during a game.
- (Android) On-screen keyboard: when the same key was pressed several times in a row, only the first press worked.
- (Android) The CPU core, sound buffer and font folder settings went back to their defaults when the app was restarted.
- (Android) Korean versions with a renamed file showed wrong kanji. Saves made that way also show Korean again when resumed.
- (Android) The app closed while playing floppy games on x86 devices such as Android emulators for PC.
- The number pad keys + - * / . did not work.
- (Windows) When you started another game while in full screen, it went back to a window.
- (Windows) Maximizing the window saved that size, so the window did not go back to its normal size.
- Gamepad buttons you had assigned yourself did not work, and L2 / R2 did not work on some pads.
- On dual-screen devices, the pad stopped working after the text keyboard had been used.
- In Korean versions, the ellipsis and 、 。 sat too high.
- The 0.8.2 notes said new installs start games at 16:10, but they started at 4:3. Your own setting is kept.
- The FPS number was twice the real one.

Saves
- (Android) If the app was closed while a state was being saved, the previous save could be lost too.
- A save made inside a game disappeared if the app was closed right after it.
- Starting from a frontend or a file could start another game that has the same file name in a different folder. Saving there also overwrote that game's quick save.
- Menu saves were not kept for a game started directly from a file and not in the list.
- (Android) Saves disappeared from view after the game folder was unset. The files were still there and are shown again.
- Moving further down in the save screen saved into a slot that was not shown. Saves made there now appear at the bottom of the list.
- An auto save that could not be opened was overwritten by the next one.
- Settings were lost if the app closed or the storage was full while saving them.
- Nothing was said when in-game saves could not be kept or when the original image had changed. A note is shown now.
- Saving while CD music was playing and then resuming stopped at a black screen without music.
- Loading a state just as the CD started to spin made the game stop at the next CD read.
- In Policenauts, resuming after the app had been restarted stopped at the next voice line, or the line came about 10 seconds late.

List
- With many games the screen stayed black while the list was being built. It now shows how far it is.
- (Android) After a fresh install the list showed no games even though access had been allowed.
- (Android) SD cards and USB storage did not appear when choosing the game folder.
- (Android) Choosing another game in a launcher app such as Nori brought back the game that was already running.
- (Android) Games could not be started from another app with Share.
- (Windows) Images placed directly in the `games` folder did not appear.
- Several games with Korean or Japanese names in one folder were merged into one entry.
- Series merged into one entry by an older version stayed merged after an update. The missing games now appear as new entries and your saves stay.
- After installing a game to a hard disk, the blank disk made by the app showed up in the list under another game's name.
- "Reset this game's settings" left its language, pad and font, or sent an installed game back to its install disk.
- Settings of a game opened from another app were sometimes lost.
- Some Japanese originals were taken for the Korean version, and some games got the wrong start disk.
- (Windows) Copying the whole app folder made every game appear twice.

Other
- CDs (`.cue`) with mp3, wav, flac or ogg music did not open.
- (Windows) Japanese games showed Korean letters in place of kanji.
- The mouse was off in games that had only been put in the folder.

## v0.8.2

### New
- **Extra game database**: put `.ini` files in a `db` folder (inside your game folder, next to the app, or in `Kyuhachi/db` on Android) to add titles, makers and descriptions without updating the app. Games are matched by image content, not file name. Your own titles and settings always win. Add game > Refresh list re-reads it. Format and a generator script: `docs/EXTRA_DB.md` (Korean), `docs/EXTRA_DB.en.md` (English).
- **Built-in database of 275 Korean-patched games**: title, maker, year, genre, patch version, patch author and a short description appear without any extra file. Files in your `db` folder and your own edits still win.
- **Patch author and version under the title** in the information box (main menu and Select game), so different patches of the same game can be told apart.
- **Dual or single screen** (Android, dual-screen devices): Settings > Screen > Screens. Single leaves the bottom screen free for another app, such as a guide. Default is Dual, as before. It is also in the in-game menu. If the pad stops responding after you use the bottom app, tap the top screen; on the AYN Thor you can also lock Focus Mode to the top screen.
- **Special settings prompt**: a game that needs a special setting (Guynarock R, or any game marked in an extra database) asks once, at its first start, whether to use it. Change it later in This game > This-game settings > System > Special settings; the row is there only for such games.
- A `_sha1.tsv` file in the game folder is used, when present, to skip hashing images on first registration.

### Changed
- Fresh installs now start games at 16:10. Existing installs keep their saved aspect ratio (and 4:3 if none was saved); Settings > Screen > Factory reset also returns to 16:10. (Windows and Android, PC-98 and PC-88.)
- (Android) The built-in game database is now replaced when the app is updated. Until now the copy from the first install was kept forever. If you had edited it, your file is kept as `.old`.
- Long game descriptions scroll up line by line instead of being cut off after three lines.
- The animated background effect on the lower screen is back and on by default (Settings > Screen). During play it now runs at the upper screen's frame rate and costs about as much CPU as with the effect off. Installs where 0.8.1 had switched it off get the new default.
- Branmarker and Eimmy to Yobanaide are no longer forced to 20000 cycles. That was needed when the default was 3000; at the current default of 4500 their voices play through, and slower devices keep full speed.
- The app icon setting now applies to all games instead of per game.

### Fixed
- Dual-screen devices slowing down with the background effect on: the whole on-screen keyboard was redrawn and uploaded every time the effect moved (#5, #18). Measurements: discussion #20.
- The lower-screen background was drawn upside down (rain was falling upwards).
- CD music in games that use a .ccd image: from the second music track on, nothing or the wrong part was played.
- Policenauts stopping at the logo when booted from its hard disk image.
- Games with a hard disk image and a CD image added automatically started without the CD.
- The app closing right after resuming a saved state in some games that use the PC-98 sound driver.
- (Android) Built-in files were unpacked 20 times on every start; now once, so the app opens a little sooner.
- With an extra game database, different games whose names differ only by a trailing number are no longer merged into one entry. Entries merged earlier are separated on Refresh list; the first game keeps its saves.
- A stray `.cmd` file in a folder shared by many games made every game in that folder take the title, description and disks of the first image, and made the list very slow to build.
- Setting the game folder from inside the app now reads that folder's extra database right away.
- Building a long list now shows its progress, and is much faster when many games share one folder.
- The extra database is also read from a folder added with "Pick folder", not only from the game folder.
- Games that the extra database marks as Korean patches are set to Korean automatically (language badge and font), so they no longer have to be set one by one.
- Guynarock R closing after about 44 seconds when its folder had been renamed.
- (Android) Folders added with "Pick folder" in an earlier version now have their extra database read at start, without picking them again.
- A language given by the extra database now wins over the guess made from the image file name, which could mistake parts of a title for a language code.
- Titles from the built-in table that showed a company name in front of the real title.
- Brackets and quotes such as 《》『』 were blank in menus and descriptions, and the last row of the Add game menu was drawn outside its box.
- Games that play sound effects through the direct D/A mode of the YM2608 ADPCM unit froze at the first such effect (Kuro no Danshou stopped at its first sound effect, original and patched alike). That mode is now emulated: the "ready" flag is raised at the rate set by the prescaler registers and the written values are played. The position inside such an effect is not kept in a save state.
- Policenauts: the Konami logo took about 31 seconds to move on to the title (about 8 on other emulators). When CD music finished, the drive answered position queries with an error whose length did not match the request, so the CD driver waited out a 10-second timeout twice. It now answers the way a drive does: the position just past the end, in the next track. Logo to title is now about 9 seconds, and the end of the opening moves on at once.
- A damaged or cut-short disk image, a first disk with no boot information, or no boot disk at all used to show a notice and close the app. These now end the same way as an image that cannot be opened: (Android) back to the menu with a notice that says which case it was.
- Opening an image file directly (from a file manager or a frontend) read the full settings of every registered game, one by one, to find which game the file belongs to. With a few hundred games this was a black screen of 8 to 19 seconds on Android. Only games that list that file are read now.
- The menu notice box cut long text with an ellipsis, so a long file name (or the file name after a long message) could not be read. It now wraps onto more lines.
- (Android) Settings: tapping some value rows (Scope, voice and per-channel volume, Bottom layout, App icon, On-screen controls, menu style and aspect) left the page instead of changing the value. They now change like the other rows.
- (Android) Settings on the bottom screen: tapping ◀ moved the value forward on some rows. Only the area around the arrows changes the value now; tapping the name just selects the row.
- Settings > Screen with touch: leaving the page with the back arrow (or the system back gesture) put every value back, although "Saved" had been shown. The values you picked now stay. On a gamepad or keyboard, Cancel still reverts them as its help line says.
- Changed settings were written to disk only when a game started or the app was closed normally, so they were lost if Android cleared the app first. They are now written within a second.
- Square screens (about 1:1): the Position and V-shift rows in Settings > Screen were shown only at 16:10. They now appear for 4:3 too, as the 0.8.1 notes said.
- (Android) In-game system settings: CPU core and App icon showed no value in the "This game" scope.
- (Android) When a game's disk image could not be opened, the app simply closed. It now returns to the menu and shows which file could not be opened. An empty (0-byte) image counts as one that cannot be opened instead of booting to a black screen.
- A game whose built-in settings name a start disk that your copy does not have (for example a newer patch release) could start with the wrong disk and close at once. When exactly one image of the game is left unassigned, it is now used for that slot.

## v0.8.1

### Changed
- The animated background effect (stars on the lower screen) is now off by default, hidden from the settings menu, and stays off during play. It cost a lot of speed on dual-screen devices (#5, #18).
- Settings > Screen: "Bleed" now shows "(heavy)", since it is the most expensive screen effect.
- A 7th overlay button switches touch mode between trackpad and direct tap. It is saved per game.
- Square screens (about 1:1): 4:3 games can sit at the top of the screen, and the vertical offset applies to 4:3 too. The overlay row stays below the picture. Other screen shapes are unchanged.

### Fixed
- MIDI sounding like only a piano after going into the menu and back during a song (#18). Pausing no longer resets the MIDI synth; it only silences held notes, so instruments are kept.

## v0.8.0

### Changed
- The default CPU speed is raised from 3000 to 4500 cycles, closer to the 386-class PC-98 machines that CD-era games were made for. The speed option in the menu now shows the number (4.5k / 12k / 24k / max) instead of "standard / fast / very fast".
- The info panel shows a larger screenshot and drops the genre, save-count and sound-source rows (the verdict stays). A small badge in the top-right corner of the screenshot shows `FM`, or `♪ ROM` / `♪ SF` / `♪ GM` once a game has been seen using MIDI.
- Android updates: the app does not check for updates by itself; the README now explains how to get release notices with Obtainium. New APKs use the same signing key, so they install over the old one and keep your data.

### Fixed
- Brandmarker (and Eimmy to Yobanaide) stopping at the first voiced line when a CD is attached. These games now run at 20000 cycles automatically when the folder, source or image name contains "Branmarker", "Eimmy" or "브란마커", or the image is the original Brandmarker disk (#17).

## v0.7.9

### New
- (Android) **Choose your data folder**: saves and games can live outside the app folder. Existing saves are copied over and the originals stay.
- **Refresh list**: the library is rescanned when you ask for it (whole list, or one game), not on every start (#2, #7). If you add a game to a subfolder inside the game folder, use "Refresh list".
- **Import sound files**: under "Add work", pick one folder and the app copies the SoundFonts, MT-32 / CM-32L ROMs and rhythm wavs it finds into its own folders. ROMs are recognised by size and name. (#3)
- (Windows) **Hardware MIDI output** to an external MIDI module, not yet tested with a real module (#6)
- Launching a single game from a front-end, including while another game is running (#9)
- (Android) Touch the screen to click in mouse games. Turn on "absolute position" in settings. (#13)
- Games kept together in one folder are recognised, without one folder per game (#15)

### Changed
- Much faster start with a large library (#7)
- Lower-screen keyboard layout and key shapes

### Fixed
- Game search looking frozen on slow storage such as SD cards. A progress counter is shown, and an interrupted search resumes where it stopped. (#2)
- Disks or settings of another game getting mixed in when many games share one folder
- (Android) Disk sound and boot sound options missing from settings (#4)
- (Android) Background missing on the lower screen during a game (#5)
- Only the MIDI player starting when there is no game to start (#10)
- Black screen when a game's `.cmd` points to a missing file. This does not cover every black-screen report. (#11)
- Games that need upper memory dropping to DOS (e.g. Brandmarker): EMM386 `/UMB` now works (#12)
- Deleted games staying in the list (#14)
- (Android) Several app icons appearing after updating (#1)

## v0.7.8

### New
- **MIDI music**: GM (SoundFont), MT-32 and CM-32L, with per-game volume, reverb and chorus
- **Built-in MIDI player** under Tools in the main menu, with 9 sample songs
- **Restart game** from the pause menu
- **Automatic font fitting** for some Korean-patched games
- **Menu style and aspect ratio** options

### Fixed
- Stuttering voice in MS-DOS-booting games that use `AVSDRV.SYS` (e.g. Policenauts)
- Some hard-disk and CD games not booting
- Games disappearing from the list
- High CPU use (and fan noise) while idling in the menu
- (Android) A/B occasionally swapped on some pads
- (Windows) Broken Korean file names

### Changed
- New key layouts on the bottom screen
- The left analog stick is the d-pad by default (saved settings are kept)
- Rhythm samples are no longer shipped

### Known limitations
- YM2608 rhythm samples (wav) are not included; without them the rhythm part is silent. Put your own `2608_bd/sd/top/hh/tom/rim.wav` in `res/rhythm/`, or next to a game before adding it.
- SoundFonts and MT-32 / CM-32L ROMs are not included.
- MIDI music has been checked with only some games.

### Older Android builds removed

Every earlier Android APK (v0.6.0 to v0.7.7) contained six Yamaha YM2608 rhythm sample files that should never have been distributed. Our notices said they were not included, which was wrong. We have taken those APKs down and removed the files from the source history. v0.7.8 and later do not include them. The Windows packages never did.

Updating does not delete the copies an earlier install unpacked into `res/rhythm/` in the app folder. To use rhythm sounds, put files you own in that folder.

## v0.7.7

Sound is reworked (per-channel volumes, silent games fixed), Korean-patched games get a font layout choice, and the bottom-screen and control layouts were polished throughout. This release includes both the Android APK and the Windows zip.

> Users of Korean-patched games may need to re-select the language once after updating.

## New

- **Per-channel volume sliders** — FM, SSG, SSG voice, rhythm, ADPCM, PCM86 and CD audio. Only channels a game actually uses are shown. Saved per game and re-applied on resume.
- **Separate "SSG voice" slider** for SSG sounds that act as speech.
- **Per-game "FM board response"** — Auto (recommended) / Force on / Legacy, for games that still misbehave with sound-board detection.
- **Font layout A / B for Korean-patched games**, per game, with a live preview (default A; try B if characters come out wrong).
- **Diagnostic log switch** under Settings → System → Diagnostics (off by default). While it is on, the log file location is shown. Leave it off for normal play.
- **Games whose source file is missing are hidden** from the list, with a "Hidden N" line; choosing it lets you re-find or remove them in List cleanup.

## Also on Android

- **Font maker** (it already existed on Windows) now works on Android too: pick a TTF/OTF and bake it into a PC-98 font — A type (modern layout), B type (classic fan-patch layout) or both. Baked fonts appear in the font list under "My font".
- **Big-key layout** for the bottom screen: a fixed 20-key grid that follows the keyboard's six rows. The layout button cycles four states — Keys + Pad / Big keys / Pad / Keyboard — and shows the current state name.

## Fixed

- **Games with no BGM/SE at all now play.** The sound-board check no longer fails when a game's driver gets an empty answer; games that probe the board strictly can sound fuller.
- A game that stalled before the title (sound-board extension signal) now reaches the title.
- Resume re-applies the current sound and settings, and the sound chip works again after resuming.
- Missing text in some translated games with the default font, and a broken Japanese default font.
- **Recognition verdicts** of newly added games were stored in the language the app was set to at that moment, so they stayed in that language after switching. They are now stored language-neutral and shown in the current display language. Entries saved by older versions keep their stored wording.
- English and Japanese screens no longer show leftover Korean text (diagnostics, game info, font list, settings source column, window-size message, bottom-screen labels, boot drive line).
- List tabs: touch switching, and tabs drifting out of place after scrolling.
- Settings text and descriptions that were clipped or overflowed in English and Japanese; broken line breaks in long descriptions.
- Boot/source lines in game info were translated too early and could show raw keys.

## Polished

**Bottom screen & pause menu (dual-screen devices)**
- One shared large-cell frame for the pause menu, confirm dialogs, Save / Load, disk swap, cheats, keyboard and the settings sub-screens, drawn at real size with an outline.
- Pause menu in two columns using the full height; Quit shown in red; the top row has equal-width items (reduced from 9 to 6), clearer Save / Load titles and brighter slot times.
- Hint line shows the connected pad's own button names; Back works as Menu.
- Bottom-screen labels follow the display language.

**Control layouts & touch keys**
- Key labels up to three characters, with triangle markers; keyboard columns aligned; keyboard-only layout height; fixes for big keys in pad mode.
- Layout names shown in the layout button; "Hidden N" wording.

**Menus & lists**
- Faster menu opening and first frame; lower CPU use in the game list.
- The list shows game titles instead of folder names.
- New confirm-dialog frame; menu decoration sub-menu reorganised; settings titles unified; individual-value display reworked.
- Default fonts restored to the previous defaults (an older default is migrated once); the default Korean font is the Neodgm-based Kyuhachi font (OFL), and fonts you already chose are kept.
- Menu translations cleaned up (Korean, English, Japanese).

## Known issues

- Resume saves made with older versions keep their old sound state — if a game is silent after resuming, start it once from the beginning.
- Some games lose voice after resuming; still being investigated.
- Sound changes were checked on a limited set of games; other 86-board games may sound different. If something is off, change "FM board response" for that game.


