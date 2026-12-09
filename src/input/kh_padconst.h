#pragma once
/* input/kh_padconst.h -- K-060b #14: 상·하단 L/R 크기와 트랙패드 상수를 한 곳에 공유.
 * 상단(화면 전체 터치패드, ctlzone) 판정값과 하단(조작판, dualpanel→gh_tpad_finger) 판정값이
 * 따로 놀던 것을 여기로 모음. 쓰는 쪽: input/kh_ctlzone.h · app/kbd_event.h(gh_tpad_finger) ·
 * app/kh_dualpanel.h(L/R 최소폭). 좌표계가 달라(가상 640x400 px vs 밀도 환산 device px)
 * 하단 배치식 자체는 그대로 두고, 같은 상수를 최소폭 기준으로만 참조한다. */
namespace padconst {
static const unsigned TAP_MS = 250;        /* 탭 판정 시간(ms). RetroArch식 0.2초 계열 */
static const float SLOP_PX = 16.0f;        /* 탭 이동 허용(가상 640x400 px). 넘으면 드래그/무시 */
static const unsigned HOLD_MS = 200;       /* 누른 채 이 시간 뒤 끌기 = 왼쪽 드래그 유지 */
static const unsigned LONGPRESS_MS = 300;  /* 길게 누름 방식 이동 모드 진입(ms) */
static const float PAD_GAIN = 1.5f;        /* 상대 이동 게인 */
static const float DRAG_MV = 12.0f;        /* 드래그 시작 이동량(px) */
static const int LR_W = 60;                /* L/R 칸 기준폭(가상 px). 상단 OVBTN 고정값과 같음 */
static const unsigned STRIP_LONG_MS = 500; /* strip 길게 누르기 판정(ms: 배치 스왑·불러오기 길게) */
}
