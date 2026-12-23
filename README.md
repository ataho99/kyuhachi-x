<div align="center">

# 九八 · Kyuhachi X

**A PC-98 game launcher for Windows and Android.**
Pick a game. Play. No config files, no mapper menus.

[![Downloads](https://img.shields.io/github/downloads/ataho99/kyuhachi-x/total?label=downloads)](https://github.com/ataho99/kyuhachi-x/releases)
[![Latest](https://img.shields.io/github/downloads/ataho99/kyuhachi-x/latest/total?label=latest)](https://github.com/ataho99/kyuhachi-x/releases/latest)
![version](https://img.shields.io/badge/version-v0.8.2-ff4d6d)
![platform](https://img.shields.io/badge/platform-Windows%20%7C%20Android-0078d4)
![engine](https://img.shields.io/badge/engine-DOSBox--X%20core-6c5ce7)
![license](https://img.shields.io/badge/license-GPL--2.0-2ea44f)

English · [한국어](README.ko.md) · [日本語](README.ja.md)

![Kyuhachi X game list](docs/img/screenshot-list-en.png)

**[⬇ Download the latest release (`KyuhachiX-v0.8.2-windows.zip` · `KyuhachiX-v0.8.2-android.apk`)](https://github.com/ataho99/kyuhachi-x/releases/latest)**

**[☕ Support on Ko-fi](https://ko-fi.com/smash99)** — Supports tool development. Game files are not distributed.

</div>

---

## Features

- **Pick a game, play** — per-game profiles remember boot method, keys and auto input. Disk images are read directly and the real game executable is picked for you.
- **Better sound** — per-channel volume (FM, SSG, SSG voice, rhythm, ADPCM, PCM86, CD audio), saved per game. Games that had no sound now play, and some sound fuller. A per-game **FM board response** option (Auto (recommended) / Force on / Legacy) is there if a game still sounds wrong.
- **Multilingual UI** — English, Japanese, Korean.
- **Custom fonts** — bake your own TTF/OTF into a PC-98 font, right in the app.
- **Save states** — quick save / load and slots; resume re-applies your current sound and settings.
- **Gamepad first** — Japanese-style confirm / cancel, fully remappable ([controls](docs/controls.md)).
- **Pixel-perfect display** — integer scaling, aspect modes, optional CRT shader.

## New in v0.8.2 — where to find it

| What | Where |
|---|---|
| **Titles and descriptions for 275 Korean-patched games**, built in | Select game. Nothing to set up; games are recognised by their disk image |
| **Patch author and version** | Under the title in the information box, after you highlight a game. Handy when you keep two patches of the same game |
| **Dual / Single screen** (dual-screen devices) | Settings > Screen > Screens. Single leaves the bottom screen free for another app |
| **Special settings** for games that need them | Asked once when you first start such a game. Change it in This game > This-game settings > System > Special settings |
| **Picture position on square screens** | Settings > Screen > Position / V-shift. The rows appear at 4:3 when your screen is close to 1:1 |
| **Your own game database** | Put an `.ini` file in a `db` folder, then Add game > Refresh list ([guide](docs/EXTRA_DB.en.md)) |

Why each game failed and how it was fixed: [game-specific fixes](docs/GAME_FIXES.en.md).

On the AYN Thor, if the pad stops controlling the game after you touch the bottom screen, tap the top screen, or lock Focus Mode to the top screen in the *Dual Screen Control* app.

## Install

**Windows** — unzip anywhere, put game disk images in `games\` (one folder per game), run `KyuhachiX.exe`.
**Android** — install the APK, put games under `Kyuhachi/games` in shared storage, start *Kyuhachi X*.
**Android updates** — the app does not check for updates by itself. To get a notice when a new version is out, add this repository to [Obtainium](https://github.com/ImranR98/Obtainium) (tracks GitHub releases). New APKs are signed with the same key, so they install over the old one and keep your data.

Frontends (ES-DE / Daijisho): [docs/frontends.md](docs/frontends.md) · Details and history: [CHANGELOG](CHANGELOG.md) · Build from source: [docs/BUILD.md](docs/BUILD.md)

## License / Notices

MIDI playback uses FluidSynth (LGPL-2.1, [`licenses/`](licenses/)). YM2608 rhythm samples are not included: put your own `2608_bd/sd/top/hh/tom/rim.wav` in `res/rhythm/`, or next to a game before adding it.

GNU GPL v2 (see [`LICENSE`](LICENSE)); it contains parts of [DOSBox-X](https://github.com/joncampbell123/dosbox-x). Third-party components and licenses (SDL, zlib, libpng, Neodgm (OFL), Shinonome, SDL_GameControllerDB, shader) are in [`NOTICE.md`](NOTICE.md).

**Kyuhachi X ships no game images, no NEC BIOS and no font ROMs** — bring your own, and use only software you own. Every line of code here was written by AI agents (Anthropic Claude — Claude Code); the project owner set the direction and made every call.
