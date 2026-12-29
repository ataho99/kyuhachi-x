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

**처음이신가요?** [시작하기](#시작하기) · [자주 묻는 질문](#자주-묻는-질문) · [변경 이력](CHANGELOG.md)

## 시작하기

1. **다운로드** — [최신 릴리스](https://github.com/ataho99/kyuhachi-x/releases/latest)에서 Windows는 `.zip`, Android는 `.apk`를 내려받습니다. BIOS 파일은 필요 없습니다.
2. **게임 추가** — 보유한 디스크 이미지를 게임 폴더에 넣습니다. 폴더에 바로 넣어도 되고 게임별 폴더로 나눠도 됩니다. 이미지를 다른 폴더에 모아 두었다면 **작품 추가 > 게임 폴더 지정**에서 그 폴더를 선택하세요.
3. **선택하고 시작** — 앱을 실행하고 **작품 선택**에서 게임을 선택합니다. 목록에 없으면 **작품 추가 > 목록 갱신**을 누르세요.

| | Windows | Android |
|---|---|---|
| 설치 | 원하는 폴더에 압축을 풀고 `KyuhachiX.exe` 실행 | APK 설치 |
| 게임 폴더 | `games\` | 공유 저장소의 `Kyuhachi/games` |
| 이미지 형식 | `.hdi` `.nhd` `.fdi` `.hdm` `.d88` `.nfd` `.dim` `.xdf` · CD 는 `.cue` `.ccd` `.iso`(`.cue` 의 음악은 mp3 · wav · flac · ogg도 지원) | 같음 |

## 주요 기능

**실행**
- 디스크 이미지를 분석해 부팅 방법과 실행 파일을 자동으로 선택하고 게임별로 기억합니다.
- 한글판 300개의 제목 · 소개 · 패치 제작자가 자동으로 표시됩니다. [게임 정보를 직접 추가할 수도 있습니다](docs/EXTRA_DB.md).
- 빨리 감기, 게임 제목과 소개를 수정하는 편집 툴.

**저장**
- 빠른 저장·불러오기, 이어하기. 홈 버튼이나 창의 X로 나가도 진행 상황이 자동 저장됩니다. 방금 시작한 게임은 3분이 지난 뒤부터 저장됩니다.
- 불러오기 직전의 상태도 보관합니다. 잘못 불러왔다면 **세이브 관리 > 불러오기 전**에서 되돌릴 수 있습니다.
- 게임 안에서 저장한 파일을 디스크에서 꺼내고 다시 넣을 수 있습니다(**세이브 관리 > 디스크 안 파일**).

**소리**
- FM · SSG · 리듬 · ADPCM · PCM86 · CD 음량을 게임별로 조절할 수 있습니다.
- MIDI는 사운드폰트(GM)와 MT-32 / CM-32L을 앱에서 직접 재생합니다. 음원 파일은 포함되어 있지 않으므로 직접 준비해야 합니다. **작품 선택 > + 작품 추가 > 음원 파일 가져오기**에서 사운드폰트(`.sf2`)나 MT-32 / CM-32L ROM을 선택하면 알맞은 폴더에 들어갑니다.

**화면**
- 정수 배율, 화면비, CRT 효과. 정사각형 화면에서는 화면 위치도 조정할 수 있습니다.
- 두 화면 기기에서는 아래 화면을 조작 패널로 쓰거나, 비워 두고 공략집 같은 다른 앱을 표시할 수 있습니다. 조작이 없으면 아래 화면을 끄는 번인 방지 기능이 있습니다.
- 메뉴 배경에 눈이 내립니다. **설정 > 메뉴와 글꼴 > 배경 효과**에서 변경하거나 끌 수 있습니다.

**조작과 글꼴**
- 패드 · 터치 · 키보드를 모두 지원하며 모든 키를 변경할 수 있습니다([조작](docs/controls.md)).
- 터치 버튼은 끌어서 옮길 수 있고, 크기는 설정에서 바꿉니다. 마우스를 쓰는 게임에서는 화면이 트랙패드로 동작합니다.
- 메뉴는 한국어 · 영어 · 일본어를 지원합니다. 보유한 TTF/OTF를 PC-98 글꼴로 변환해 사용할 수 있습니다.
- 게임 이미지와 같은 폴더에 같은 이름의 `.bmp`(PC-98 글꼴 BMP, anex86 형식 524,350바이트)를 두면 자동으로 적용됩니다(`game.hdi` 옆 `game.bmp`).
- 게임 폴더 안에 `covers` 폴더를 만들고 게임 파일과 같은 이름의 `.png` 를 넣으면 정보 창에 표지로 표시됩니다(`game.hdi` 라면 `covers/game.png`).
- `db` 폴더에서는 이름이 `my_games.ini`인 파일이 가장 나중에 적용되어 우선합니다.

## 자주 묻는 질문

<details><summary>게임이 목록에 표시되지 않습니다</summary>

작품 추가 > 목록 갱신을 누르세요. 다른 폴더에 있다면 작품 추가 > 게임 폴더 지정에서 그 폴더를 선택하세요.
</details>

<details><summary>패치를 새 버전으로 바꾸면 기존 저장은 어떻게 옮기나요</summary>

**파일을 교체하기 전에 저장부터 꺼내세요.** 저장을 옮기지 않고 처음부터 시작하려면 이 순서 대신 새 버전을 새 폴더에 넣으세요. 이전 버전의 저장도 그대로 남습니다.

1. 게임을 선택하고 **세이브 관리 > 디스크 안 파일 > 바뀐 파일 모두 꺼내기**로 저장을 꺼냅니다. 꺼낸 파일의 개수가 표시됩니다. **꺼낸 파일이 없으면 여기서 멈추세요. 계속 진행하면 저장이 사라집니다.**
2. 앱을 종료하고 게임 폴더의 디스크 이미지를 새 버전의 파일로 교체합니다. 파일 이름은 이전과 같아야 합니다.
3. 앱을 실행하고 **이 작품 > 디스크 처음으로 (세이브 지움)** 를 선택합니다. 게임 안 저장이 삭제되고 새 버전의 디스크로 바뀝니다.
4. 다시 **디스크 안 파일**에서 1번에서 꺼낸 파일을 넣습니다.
5. 게임을 **처음부터**로 시작하고 게임 안에서 저장을 불러오세요. 옮기기 전에 만든 「이어하기」는 사용하지 마세요. 디스크도 당시 상태로 돌아가 옮긴 저장이 보이지 않습니다.

파일을 이미 교체했더라도 3번을 진행하기 전이라면 저장을 꺼낼 수 있습니다. 이때는 이전 버전의 파일로 판단되는 것이 제외되므로, 다이노소어처럼 게임 파일 안에 저장하는 게임은 목록에서 그 파일(다이노소어는 `PROGRAM.HDM`)을 선택해 따로 꺼내세요. 이런 게임은 꺼낸 파일을 다시 넣으면 저장과 함께 그 파일도 이전 버전으로 돌아갑니다.
</details>

<details><summary>소리가 나지 않거나 이상합니다</summary>

이 작품 > 이 작품 설정 > 소리 > 칩별 음량 > **FM 보드 응답**을 바꿔 보세요(자동 / 강제 켜기 / 예전 방식). 리듬 소리만 없다면 `2608_bd/sd/top/hh/tom/rim.wav` 를 Windows는 `res/rhythm/`, Android는 `Kyuhachi/rhythm/`에 넣어야 합니다. 이 파일은 포함되어 있지 않습니다.
</details>

<details><summary>게임이 너무 빠르거나 음성이 나오는 장면에서 멈춥니다</summary>

이 작품 설정 > 속도에서 CPU 속도를 변경하세요. CD 음성에서 멈추면 속도를 높여 보세요. 게임마다 알려진 문제는 [게임별 수정 기록](docs/GAME_FIXES.md)에 있습니다.
</details>

<details><summary>AYN 토르에서 아래 화면을 터치하면 패드가 동작하지 않습니다</summary>

위 화면을 한 번 터치하거나, 「듀얼 스크린 제어」 앱에서 초점 모드를 위쪽 화면으로 고정하세요.
</details>

<details><summary>새 버전은 어떻게 받나요 (Android)</summary>

앱이 업데이트를 자동으로 확인하지는 않습니다. [Obtainium](https://github.com/ImranR98/Obtainium)에 이 저장소를 추가하면 알림을 받습니다. 새 APK는 기존 앱 위에 업데이트 설치되며 데이터는 유지됩니다.
</details>

## 문서

| 사용자용 | 개발자용 |
|---|---|
| [조작](docs/controls.md) | [소스 빌드](docs/BUILD.md) |
| [게임 데이터베이스 설명서](docs/EXTRA_DB.md) | [게임별 수정 기록](docs/GAME_FIXES.md) |
| [프런트엔드 연결 (ES-DE / Daijisho)](docs/frontends.ko.md) | [코어에서 다르게 고친 곳](docs/CORE_CHANGES.md) |
| [변경 이력](CHANGELOG.md) | [외부 구성요소와 라이선스](NOTICE.md) |

버그는 [이슈](https://github.com/ataho99/kyuhachi-x/issues)에 앱 버전, 기기, 게임, 재현 순서를 적어 주세요.

## 라이선스

GNU GPL v2 ([`LICENSE`](LICENSE)). [DOSBox-X](https://github.com/joncampbell123/dosbox-x) 일부를 포함합니다.

**게임 이미지·NEC BIOS·글꼴 ROM은 포함되어 있지 않습니다.** 본인이 소유한 소프트웨어만 사용하세요.

이 저장소의 코드는 AI 에이전트(Anthropic Claude — Claude Code)가 썼고, 방향과 모든 결정은 프로젝트 주인이 했습니다.
