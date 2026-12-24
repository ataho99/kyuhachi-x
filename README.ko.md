<div align="center">

# 九八 · Kyuhachi X

**Windows · Android용 PC-98 게임 런처.**
게임을 고르고 바로 플레이. 설정 파일도, 키 매핑 메뉴도 필요 없습니다.

[![Downloads](https://img.shields.io/github/downloads/ataho99/kyuhachi-x/total?label=downloads)](https://github.com/ataho99/kyuhachi-x/releases)
[![Latest](https://img.shields.io/github/downloads/ataho99/kyuhachi-x/latest/total?label=latest)](https://github.com/ataho99/kyuhachi-x/releases/latest)
![version](https://img.shields.io/github/v/release/ataho99/kyuhachi-x?label=version&color=ff4d6d)
![platform](https://img.shields.io/badge/platform-Windows%20%7C%20Android-0078d4)
![engine](https://img.shields.io/badge/engine-DOSBox--X%20core-6c5ce7)
![license](https://img.shields.io/badge/license-GPL--2.0-2ea44f)

[English](README.md) · 한국어 · [日本語](README.ja.md)

![큐하치 X 작품 목록](docs/img/screenshot-list-ko.png)

**[⬇ 최신 릴리스 받기 (Windows · Android)](https://github.com/ataho99/kyuhachi-x/releases/latest)**

**[💖 후원](https://litt.ly/smash99)** · **[☕ Ko-fi](https://ko-fi.com/smash99)** — 도구 개발을 돕습니다. 게임 파일은 배포하지 않습니다.

</div>

---

**처음이신가요?** [시작하기](#시작하기) · [자주 묻는 것](#자주-묻는-것) · [무엇이 바뀌었나](CHANGELOG.md)

## 시작하기

1. **받기** — [최신 릴리스](https://github.com/ataho99/kyuhachi-x/releases/latest)에서 Windows 는 `.zip`, Android 는 `.apk` 를 받습니다. BIOS 파일은 필요 없습니다.
2. **게임 넣기** — 가지고 있는 디스크 이미지를 게임 폴더에 넣습니다. 게임마다 폴더를 하나씩 만드세요(예: `games\내 게임\game.hdi`). 이미지를 한 폴더에 모아 두었다면 **작품 추가 > 게임 폴더 지정**에서 그 폴더를 고르면 됩니다.
3. **고르고 시작** — 앱을 켜고 **작품 선택**에서 고르면 됩니다. 목록에 안 보이면 **작품 추가 > 목록 갱신**.

| | Windows | Android |
|---|---|---|
| 설치 | 아무 곳에나 압축을 풀고 `KyuhachiX.exe` 실행 | APK 설치 |
| 게임 폴더 | `games\` | 공유 저장소의 `Kyuhachi/games` |
| 이미지 형식 | `.hdi` `.nhd` `.fdi` `.hdm` `.d88` `.nfd` `.dim` `.xdf` · CD 는 `.cue` `.ccd` `.iso` | 같음 |

## 할 수 있는 것

**실행**
- 디스크 이미지를 읽어 부팅 방법과 실행 파일을 알아서 고르고, 게임마다 기억합니다.
- 한글판 275개는 제목·소개·패치 만든 이가 저절로 나옵니다. [내 게임 정보도 넣을 수 있습니다](docs/EXTRA_DB.md).
- 빠른 저장·불러오기, 이어하기, 빨리 돌리기.

**소리**
- FM · SSG · 리듬 · ADPCM · PCM86 · CD 음량을 게임마다 따로 조절합니다.
- MIDI 는 사운드폰트(GM)와 MT-32 / CM-32L 을 앱 안에서 냅니다. 음원 파일은 직접 준비해야 합니다.

**화면**
- 정수 배율, 화면비, CRT 효과. 정사각 화면에서는 그림 위치도 옮길 수 있습니다.
- 두 화면 기기는 아래 화면을 조작판으로 쓰거나, 비워서 공략집 같은 다른 앱을 띄웁니다.

**조작과 글꼴**
- 패드·터치·키보드 모두 되고, 키는 전부 바꿀 수 있습니다([조작](docs/controls.md)).
- 메뉴는 한국어·영어·일본어. 가지고 있는 TTF/OTF 를 PC-98 글꼴로 구워 쓸 수 있습니다.

## 자주 묻는 것

<details><summary>게임이 목록에 안 나와요</summary>

작품 추가 > 목록 갱신을 누르세요. 다른 폴더에 두었다면 작품 추가 > 게임 폴더 지정에서 그 폴더를 고릅니다.
</details>

<details><summary>소리가 안 나거나 이상해요</summary>

이 작품 > 이 작품 설정 > 소리 > **FM 보드 응답**을 바꿔 보세요(자동 / 강제 켜기 / 예전 방식). 리듬 소리만 없다면 `2608_bd/sd/top/hh/tom/rim.wav` 를 `res/rhythm/` 에 넣어야 합니다. 이 파일은 들어 있지 않습니다.
</details>

<details><summary>게임이 너무 빠르거나, 음성이 나오는 데서 멈춰요</summary>

이 작품 설정 > 시스템에서 CPU 속도를 바꿉니다. CD 음성에서 멈추면 올려 보세요. 게임마다 알려진 문제는 [게임별 수정 기록](docs/GAME_FIXES.md)에 있습니다.
</details>

<details><summary>AYN 토르에서 아래 화면을 만지면 패드가 안 먹어요</summary>

위 화면을 한 번 누르거나, 「듀얼 스크린 제어」 앱의 초점 모드를 위쪽 화면에 잠그세요.
</details>

<details><summary>새 버전은 어떻게 받나요 (Android)</summary>

앱이 스스로 확인하지는 않습니다. [Obtainium](https://github.com/ImranR98/Obtainium)에 이 저장소를 추가하면 알림을 받습니다. 새 APK 는 덮어 설치되고 데이터는 그대로입니다.
</details>

## 문서

| 쓰는 분 | 고치는 분 |
|---|---|
| [조작](docs/controls.md) | [소스 빌드](docs/BUILD.md) |
| [게임 데이터베이스 설명서](docs/EXTRA_DB.md) | [게임별 수정 기록](docs/GAME_FIXES.md) |
| [프런트엔드 연결 (ES-DE / Daijisho)](docs/frontends.ko.md) | [코어에서 다르게 고친 곳](docs/CORE_CHANGES.md) |
| [변경 이력](CHANGELOG.md) | [외부 구성요소와 라이선스](NOTICE.md) |

버그는 [이슈](https://github.com/ataho99/kyuhachi-x/issues)에 앱 버전, 기기, 게임, 재현 순서를 적어 주세요.

## 라이선스

GNU GPL v2 ([`LICENSE`](LICENSE)). [DOSBox-X](https://github.com/joncampbell123/dosbox-x) 일부를 포함합니다.

**게임 이미지·NEC BIOS·글꼴 ROM 은 들어 있지 않습니다.** 본인이 가진 소프트웨어만 쓰세요.

이 저장소의 코드는 AI 에이전트(Anthropic Claude — Claude Code)가 썼고, 방향과 모든 결정은 프로젝트 주인이 했습니다.
