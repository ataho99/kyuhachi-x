#pragma once
/* kh_midi_win32.h -- K-173: 실기 MIDI 출력 백엔드 (Windows winmm, 읽기전용 원본 대응).
 *
 * 원본 (읽기만, 복사 없음):
 *   Y:\dbx_ws\ana\src\src\gui\midi_win32.h -- ShortMsg(189행) · SysEx LongMsg(250행),
 *     장치 선택 Open(91행: 번호·이름 부분일치, 실패 시 기본 매퍼) · ListAll(264행) ·
 *     Reset(275행: GM1 + GS 리셋 SysEx).
 *   Y:\dbx_ws\ana\src\src\dosbox.cpp:3583 mididevice · 3588 midiconfig(delaysysex).
 *
 * 원본과의 차이 (의도적, 결과.md에 기록):
 * - VSC 보호 midi_helper.dll 을 쓰지 않는다 (추가 DLL 없이 winmm 직접).
 * - Microsoft 신스용 마스터볼륨 가로채기(원본 225-237행)를 하지 않는다.
 *   GS 마스터볼륨 SysEx도 그대로 LongMsg로 넘겨 덤프 바이트 일치를 지킨다.
 * - open 때 GM1 + GS 리셋 SysEx를 보낸다 (원본 Reset 그대로).
 * - delaysysex 토큰은 SysEx 뒤 짧은 휴식으로 근사한다.
 *
 * Compiled only when defined(_WIN32) && defined(KH_USE_FLUIDSYNTH).
 * 그 밖에서는 빈 헤더 (안드 빌드 불변).
 * 로그는 fprintf(stderr) 직접 호출 없이 kh 콜백 없이 stderr 한 줄로 남기되,
 * check_android_stderr.py 가드 규칙에 맞게 #ifndef __ANDROID__ 안에 둔다
 * (이 파일은 윈도에서만 컴파일되지만 텍스트 스캔 대상이라 규칙을 지킨다).
 */
#if defined(_WIN32) && defined(KH_USE_FLUIDSYNTH)

#include <stddef.h>

/* 장치 목록. names[i] (64바이트 이상)에 표시 이름. 0번은 항상 "기본 장치"
 * (MIDI_MAPPER). 돌려값 = 항목 수 (1 + 실기 장치 수). */
int kh_ext_list(char names[][64], int max);

/* 실기 장치 수 (목록 0번 기본 장치 제외). 열기 실패해도 0 이상. */
int kh_ext_count(void);

/* i번 실기 장치 이름 (0 <= i < kh_ext_count). out은 64바이트 이상. 성공 0. */
int kh_ext_name(int i, char *out, unsigned n);

/* 열기. devconf: "" = 기본 매퍼. "N" = N번 장치, 이름 부분일치도 됨
 * (원본 Open과 같은 규칙). "delaysysex" 토큰 포함 가능.
 * 0 = 열림, -1 = 실패 (장치 없음·열기 실패). */
int kh_ext_begin(const char *devconf);

/* 닫기 (all-notes-off + midiOutReset + Close). 닫혀 있으면 무해. */
void kh_ext_end(void);

/* UART 바이트·블록 공급 (MPU 후크 자리). 완성된 메시지만 winmm으로.
 * 1 = 메시지 전송, 0 = 모으는 중·무시, 음수 = 장치 고장. */
int kh_ext_data(const unsigned char *d, unsigned long n);
int kh_ext_byte(unsigned char b);

/* 열려 있음 0, 닫힘 -1 (FLUID_OK/FAILED와 같은 값). */
int kh_ext_ready(void);

/* 종료 시 입구 계수 1줄 (K-018c 형식). */
void kh_ext_log_count(void);

/* 입구 계수 읽기 (메인 스레드 틱용, 로그 없음). */
void kh_ext_counters(unsigned long *bytes, unsigned long *noteon);

/* 한 채널·전체(-1) all-notes-off + sustain off (음 걸림 방지). */
int kh_ext_all_notes_off(int chan);

/* 덤프: winmm 호출 직전 바이트를 그대로 파일에 쓴다.
 * 경로 = 환경변수 KH_EXT_DUMP. 없으면 덤프하지 않는다(시험 전용).
 * 파일 오프셋 읽기 (시험 대조용): 안 열려 있으면 0. */
long kh_ext_dump_pos(void);

#endif /* defined(_WIN32) && defined(KH_USE_FLUIDSYNTH) */
