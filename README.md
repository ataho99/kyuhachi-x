<div align="center">

# 九八 · Kyuhachi X

**A PC-98 game launcher for Windows and Android.**
Pick a game. Play. No config files, no mapper menus.

[![Downloads](https://img.shields.io/github/downloads/ataho99/kyuhachi-x/total?label=downloads)](https://github.com/ataho99/kyuhachi-x/releases)
[![Latest](https://img.shields.io/github/downloads/ataho99/kyuhachi-x/latest/total?label=latest)](https://github.com/ataho99/kyuhachi-x/releases/latest)
![version](https://img.shields.io/github/v/release/ataho99/kyuhachi-x?label=version&color=ff4d6d)
![platform](https://img.shields.io/badge/platform-Windows%20%7C%20Android-0078d4)
![engine](https://img.shields.io/badge/engine-DOSBox--X%20core-6c5ce7)
![license](https://img.shields.io/badge/license-GPL--2.0-2ea44f)

English · [한국어](README.ko.md) · [日本語](README.ja.md)

![Kyuhachi X game list](docs/img/screenshot-list-en.png)

**[⬇ Download the latest release (Windows · Android)](https://github.com/ataho99/kyuhachi-x/releases/latest)**

**[☕ Support on Ko-fi](https://ko-fi.com/smash99)** — Supports tool development. Game files are not distributed.

</div>

---

**New here?** [Getting started](#getting-started) · [FAQ](#faq) · [What changed](CHANGELOG.md)

## Getting started

1. **Download** the `.zip` (Windows) or `.apk` (Android) from the [latest release](https://github.com/ataho99/kyuhachi-x/releases/latest). No BIOS files are needed.
2. **Add games** — put disk images you own in the game folder, one folder per game (for example `games\My game\game.hdi`). If all your images are in one folder, choose it with **Add game > Set game folder** instead.
3. **Pick and play** — start the app and choose one in **Select game**. Not listed? **Add game > Refresh list**.

| | Windows | Android |
|---|---|---|
| Install | unzip anywhere, run `KyuhachiX.exe` | install the APK |
| Game folder | `games\` | `Kyuhachi/games` in shared storage |
| Image formats | `.hdi` `.nhd` `.fdi` `.hdm` `.d88` `.nfd` `.dim` `.xdf`; CDs as `.cue` `.ccd` `.iso` | same |

## What it does

**Launching**
- Reads the disk image, works out how to boot it and remembers it per game.
- 275 Korean-patched games show title, description and patch author by themselves. [You can add your own game information](docs/EXTRA_DB.en.md).
- Quick save and load, resume, fast forward.

**Sound**
- Separate volume per game for FM, SSG, rhythm, ADPCM, PCM86 and CD audio.
- Built-in MIDI: General MIDI through a SoundFont, and MT-32 / CM-32L. You supply the SoundFont or ROMs.

**Display**
- Integer scaling, aspect modes and CRT effects; on square screens you can move the picture.
- On dual-screen devices the bottom screen is a control panel, or stays free for another app such as a guide.

**Controls and fonts**
- Gamepad, touch and keyboard, all remappable ([controls](docs/controls.md)).
- Menus in English, Japanese and Korean. Turn your own TTF/OTF into a PC-98 font inside the app.

## FAQ

<details><summary>A game is not in the list</summary>

Use Add game > Refresh list. If your games are elsewhere, choose that folder in Add game > Set game folder.
</details>

<details><summary>No sound, or it sounds wrong</summary>

Try another **FM board response** in This game > This-game settings > Sound (Auto / Force on / Legacy). If only the rhythm is missing, put your own `2608_bd/sd/top/hh/tom/rim.wav` in `res/rhythm/`; those files are not included.
</details>

<details><summary>A game runs too fast, or stops when a voice should play</summary>

Change the CPU speed in This-game settings > System. If it stops at CD voices, raise it. Known cases are listed in [game-specific fixes](docs/GAME_FIXES.en.md).
</details>

<details><summary>AYN Thor: the pad stops working after I touch the bottom screen</summary>

Tap the top screen, or lock Focus Mode to the top screen in the *Dual Screen Control* app.
</details>

<details><summary>How do I get updates on Android?</summary>

The app does not check by itself. Add this repository to [Obtainium](https://github.com/ImranR98/Obtainium) to be notified. New APKs install over the old one and keep your data.
</details>

## Documentation

| For players | For developers |
|---|---|
| [Controls](docs/controls.md) | [Build from source](docs/BUILD.md) |
| [Game database guide](docs/EXTRA_DB.en.md) | [Game-specific fixes](docs/GAME_FIXES.en.md) |
| [Frontends (ES-DE / Daijisho)](docs/frontends.md) | [Core changes (Korean)](docs/CORE_CHANGES.md) |
| [Changelog](CHANGELOG.md) | [Third-party components](NOTICE.md) |

Report bugs in [Issues](https://github.com/ataho99/kyuhachi-x/issues) with the app version, device, game and steps.

## License

GNU GPL v2 (see [`LICENSE`](LICENSE)). Contains parts of [DOSBox-X](https://github.com/joncampbell123/dosbox-x).

**No game images, NEC BIOS or font ROMs are included.** Use only software you own.

The code here was written by AI agents (Anthropic Claude — Claude Code); the project owner set the direction and made every decision.
