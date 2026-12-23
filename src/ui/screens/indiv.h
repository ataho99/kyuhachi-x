#pragma once
/* screens/indiv.h -- build 9: which own-value bit (Ui::ovm) a settings line carries; used for the per-line "back to global" key. */
inline unsigned long long Ui::indiv_bit(Scr s, int id) {
    static const unsigned long long sc[24] = { 0u, 1u << 0, 1u << 1, 1u << 5, 1u << 6, 1u << 3, 1u << 4, 1u << 2, 0u, 0u, 1u << 16, 0u,
    0u, 1u << 22, 0u, 0u, 1ull << 39, 1u << 30, 1u << 13, 1u << 16, 0u, 0u, 0u, 0u };   /* K-342: 23 = 화면 구성(전역) */ /* v076c: 17 = 세로 이동 · K-092: 21 = 모양(전역 전용) · K-103: 22 = 메뉴 화면비(전역 전용) */
    static const unsigned cf[27] = { /*E1R*/ 0u, 1u << 7, 1u << 8, 0u, (1u << 9) | (31u << 17), 1u << 10, 1u << 11, 1u << 14,
                                     1u << 12, 1u << 13, 1u << 15, 0u, 0u, 0u, 0u, 0u, 1u << 23, 1u << 24, 1u << 25,
                                     1u << 26, 1u << 27, 1u << 28, 0u, 0u, 0u, 0u }; /*E1R*/
    if (s == S_SCREEN) return (id >= 0 && id < 24) ? sc[id] : 0u;
    if (s == S_CONF && id >= 22 && id <= 25) return 1ull << (32 + (id - 22));   /* v076z: 오버레이 위치 4줄 */
    if (s == S_CONF && id >= 48 && id <= 50) return 1ull << (36 + (id - 48));   /* v076z: 오버레이 크기·진하기·패드 연결 시 숨김 */
    if (s == S_CONF && id == 78) return 1ull << 48;   /* zz15: FM 보드 응답 */
    if (s == S_CONF && id == 79) return 1ull << 50;   /* K-007: SF 파일 선택 */
    if (s == S_CONF && id == 28) return 1u << 31;   /* v076y: CPU 코어 */
    if (s == S_CONF && id == 36) return 1u << 29;
    if (s == S_CONF && id >= 70 && id <= 76) return 1ull << (40 + (id - 70));   /* M15c: 통로 슬라이더 */   /* t831: 음성·PCM */
    if (s == S_CONF && id == 80) return 1ull << 51;   /* K-009: MIDI 슬라이더 = vol_midi (fbit 51) */
    if (s == S_CONF && id == 82) return 1ull << 52;   /* K-071: MIDI 음원 = midi_synth (fbit 52, 82행) */
    if (s == S_CONF && id == 83) return 1ull << 53;   /* K-109: MIDI 리버브 = midi_reverb (fbit 53, 83행) */
    if (s == S_CONF && id == 84) return 1ull << 54;   /* K-109: MIDI 코러스 = midi_chorus (fbit 54, 84행) */
    if (s == S_CONF && id == 85) return 1ull << 55;   /* K-173: 외부 장치 = midi_extdev (fbit 55, 85행) */
    if (s == S_CONF && id >= 62 && id <= 66) return id == 62 ? (1u << 17) : id == 63 ? (1u << 18) : id == 64 ? (1u << 21) : id == 65 ? (1u << 19) : (1u << 20);   /* t869: 마우스 페이지 스틱 줄 */
    if (s == S_CONF) return (id >= 0 && id < 27) ? cf[id] : 0u; /*E1R*/
    return 0u;
}
