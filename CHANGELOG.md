# Changelog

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
- No full-library regression test was run.


