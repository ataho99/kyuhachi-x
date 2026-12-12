<div align="center">

# 九八 · Kyuhachi X

**Windows · Android용 PC-98 게임 런처.**
게임을 고르고 바로 플레이. 설정 파일도, 키 매핑 메뉴도 필요 없습니다.

[![Downloads](https://img.shields.io/github/downloads/ataho99/kyuhachi-x/total?label=downloads)](https://github.com/ataho99/kyuhachi-x/releases)
[![Latest](https://img.shields.io/github/downloads/ataho99/kyuhachi-x/latest/total?label=latest)](https://github.com/ataho99/kyuhachi-x/releases/latest)
![version](https://img.shields.io/badge/version-v0.8.0-ff4d6d)
![platform](https://img.shields.io/badge/platform-Windows%20%7C%20Android-0078d4)
![engine](https://img.shields.io/badge/engine-DOSBox--X%20core-6c5ce7)
![license](https://img.shields.io/badge/license-GPL--2.0-2ea44f)

[English](README.md) · 한국어 · [日本語](README.ja.md)

![큐하치 X 작품 목록](docs/img/screenshot-list-ko.png)

**[⬇ 최신 릴리스 받기 (`KyuhachiX-v0.8.0-windows.zip` · `KyuhachiX-v0.8.0-android.apk`)](https://github.com/ataho99/kyuhachi-x/releases/latest)**

**[💖 후원](https://litt.ly/smash99)** · **[☕ Ko-fi](https://ko-fi.com/smash99)** — 도구 개발을 돕습니다. 게임 파일은 배포하지 않습니다.

</div>

---

## 주요 기능

- **고르면 바로 실행** — 작품별 프로필이 부팅 방법·키·자동 입력을 기억합니다. 디스크 이미지를 직접 읽어 실제 실행 파일을 골라 줍니다.
- **소리 개선** — 통로별 음량(FM · SSG · SSG 음성 · 리듬 · ADPCM · PCM86 · CD 음원)을 작품별로 저장합니다. 소리가 아예 안 나던 작품이 나오고, 일부 작품은 소리가 더 풍성해졌습니다. 그래도 이상한 작품은 작품별 **FM 보드 응답** 옵션(자동(권장) / 강제 켜기 / 예전 방식)으로 바꿔 보세요.
- **한글 친화** — 기본 한글 글꼴은 Neodgm(OFL) 기반이며, 메뉴는 한국어·영어·일본어를 지원합니다.
- **글꼴 직접 만들기** — 가지고 있는 TTF/OTF 를 앱 안에서 PC-98 글꼴로 구워 쓸 수 있습니다.
- **이어하기** — 빠른 저장·불러오기와 슬롯. 이어하기 뒤에 현재 소리·설정이 다시 적용됩니다.
- **패드 우선** — 일본식 확인/취소, 전부 재설정 가능 ([조작](docs/controls.md)).
- **픽셀 퍼펙트 화면** — 정수 배율, 화면비 모드, 선택형 CRT 셰이더.

## 설치

**Windows** — 아무 곳에나 압축을 풀고, 게임 디스크 이미지를 `games\` 에 (작품당 폴더 하나) 넣은 뒤 `KyuhachiX.exe` 를 실행합니다.
**Android** — APK 를 설치하고, 공유 저장소의 `Kyuhachi/games` 에 게임을 넣은 뒤 *Kyuhachi X* 를 실행합니다.
**Android 업데이트** — 앱이 스스로 새 버전을 확인하지는 않습니다. 새 버전 알림을 받으려면 [Obtainium](https://github.com/ImranR98/Obtainium)(GitHub 릴리스 추적 앱)에 이 저장소를 추가하세요. 새 APK 는 같은 키로 서명되어 있어 기존 앱 위에 덮어 설치되며 데이터는 유지됩니다.

프런트엔드(ES-DE / Daijisho): [docs/frontends.ko.md](docs/frontends.ko.md) · 자세한 내용과 변경 이력: [CHANGELOG](CHANGELOG.md) · 소스 빌드: [docs/BUILD.md](docs/BUILD.md)

## 라이선스 · 고지

MIDI 재생에는 FluidSynth 를 씁니다(LGPL-2.1, [`licenses/`](licenses/)). YM2608 리듬 음원은 들어 있지 않습니다. 가지고 있는 `2608_bd/sd/top/hh/tom/rim.wav` 를 `res/rhythm/` 에 넣거나, 작품을 추가하기 전에 게임 폴더에 함께 두세요.

GNU GPL v2 ([`LICENSE`](LICENSE)) — [DOSBox-X](https://github.com/joncampbell123/dosbox-x) 일부를 포함합니다. 외부 구성요소와 라이선스(SDL, zlib, libpng, Neodgm(OFL), Shinonome, SDL_GameControllerDB, 셰이더)는 [`NOTICE.md`](NOTICE.md) 에 있습니다.

**큐하치 X 는 게임 이미지·NEC BIOS·글꼴 ROM 을 포함하지 않습니다.** 본인이 가진 소프트웨어만 쓰세요. 이 저장소의 코드는 전부 AI 에이전트(Anthropic Claude — Claude Code)가 썼고, 방향과 모든 결정은 프로젝트 주인이 했습니다.
