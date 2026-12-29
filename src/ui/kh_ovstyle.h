#pragma once
/* kh_ovstyle.h -- K-420: how everything drawn over a game looks: one-dot rim with rounded corners, clear black face, filled when lit, dot icons, all in the letter colour of the menu.
 * The button row, the on-screen keyboard and the touch buttons all call these; change it here and all of them follow.
 * fill_(x, y, w, h, 0xAARRGGBB) paints a rectangle of virtual dots. */
#include <stdint.h>
#include "input/kh_kbov.h"
namespace ovs {
struct Look { uint32_t edge, face, ink; };
/* K-422: one colour, the letter colour of the menu (menu look > colour), on clear black. Pressed or on = filled with it, letters black.
 * style 0 = framed, 1 = letters and four corners only */
static uint32_t g_col = 0x7CF2B0u; static int g_style = 0;
static Look BTN = { 0xFF7CF2B0u, 0xBE000000u, 0xFF7CF2B0u }, KEY = { 0x967CF2B0u, 0xBE000000u, 0xFF7CF2B0u }, LIT = { 0xFF7CF2B0u, 0xFF7CF2B0u, 0xFF000000u }, KEYLIT = { 0xFF7CF2B0u, 0xFF7CF2B0u, 0xFF000000u };
static const uint32_t SHEET = 0x96000000u;   /* behind the keys */
static inline uint32_t dim() { return (g_col >> 1 & 0x7F7F7Fu) - (g_col >> 3 & 0x1F1F1Fu); }
static void theme(uint32_t rgb, int style, int level) {   /* level: 0 faint .. 3, the idle strength of the overlay settings */
    static const uint32_t F[4] = { 0x96000000u, 0xBE000000u, 0xE6000000u, 0xE6000000u }; rgb &= 0xFFFFFFu; g_col = rgb; g_style = style; const uint32_t c = 0xFF000000u | rgb, f = style ? 0x46000000u : F[level < 0 ? 0 : level > 3 ? 3 : level];
    BTN = { c, f, c }; KEY = { 0x96000000u | rgb, 0xF0000000u, c }; LIT = { c, c, 0xFF000000u }; KEYLIT = LIT; }
enum { OV_STICK = 20, OV_MOVE = 21 };
/* corner radius in dots for a plate of this size: 9 for a touch button, 5 for the button row, 4 for the keys */
static inline int radius(int w, int h) { const int m = w < h ? w : h; return (m + 2) / 6; }
template <class F> static void slab(F fill_, int x, int y, int w, int h, int r, uint32_t c) {   /* filled rectangle with round corners, row by row */
    if (r * 2 > w) r = w / 2; if (r * 2 > h) r = h / 2; if (r < 0) r = 0;
    for (int j = 0; j < r; j++) { const double q = r - j - 0.5; int in = 0; while (in < r) { const double p = r - in - 0.5; if (p * p + q * q <= (double)r * r) break; in++; } fill_(x + in, y + j, w - 2 * in, 1, c); fill_(x + in, y + h - 1 - j, w - 2 * in, 1, c); }
    if (h > 2 * r) fill_(x, y + r, w, h - 2 * r, c);
}
/* s = how many units one dot is: 1 on the dot canvas; the touch buttons draw their plate at window resolution so the curve is smooth */
template <class F> static void plate(F fill_, int x, int y, int w, int h, const Look & k, int s = 1) {
    const int r = radius(w / s, h / s) * s; const bool clear = (k.face >> 24) < 255u, rim = clear && (k.edge >> 24) == 255u && !g_style;
    if (rim) { slab(fill_, x, y, w, h, r, 0x96000000u); x += s; y += s; w -= 2 * s; h -= 2 * s; }   /* a dark dot outside, so the frame is seen on a bright picture */
    slab(fill_, x, y, w, h, r, k.edge); slab(fill_, x + s, y + s, w - 2 * s, h - 2 * s, r - s, k.face);
    if (clear && g_style) { int l = (w < h ? w : h) / 4; if (l < r + s) l = r + s; if (w > 2 * l) { fill_(x + l, y, w - 2 * l, s, k.face); fill_(x + l, y + h - s, w - 2 * l, s, k.face); } if (h > 2 * l) { fill_(x, y + l, s, h - 2 * l, k.face); fill_(x + w - s, y + l, s, h - 2 * l, k.face); } } }
/* PC-98 느낌의 단색 비트맵 아이콘(16x16 칸 안에 칸 단위 사각형으로). ix,iy = 아이콘 원점 */
template <class F> static void icon(F fill_, int s, int x, int y, uint32_t ink, bool tap) {   /* E2R */
    auto fill = [&](int a, int b, int w, int h, uint32_t c) { fill_(a, b, w, h, c); }; using namespace kbov;
    int ix = x + 12, iy = y + 6;   /* E2R */
    if (s == OV_KBD) {   /* 윗줄 6칸 · 가운데 6칸 · 아랫줄 스페이스 모양 */
        for (int c = 0; c < 6; c++) { fill(x + 5 + c * 5, y + 6, 3, 4, ink); fill(x + 5 + c * 5, y + 12, 3, 4, ink);   /* E2R */ }
        fill(x + 11, y + 18, 18, 4, ink);   /* E2R */
    } else if (s == OV_MENU) {   /* 세 줄 */
        fill(ix + 1, iy + 2, 14, 3, ink); fill(ix + 1, iy + 7, 14, 3, ink); fill(ix + 1, iy + 12, 14, 3, ink);
    } else if (s == OV_SAVE) {   /* 아래 화살표 + 받침 */
        fill(ix + 6, iy, 4, 7, ink); for (int r = 0; r < 5; r++) fill(ix + 2 + r, iy + 7 + r, 12 - 2 * r, 1, ink);
        fill(ix + 1, iy + 13, 14, 2, ink); fill(ix + 1, iy + 10, 2, 5, ink); fill(ix + 13, iy + 10, 2, 5, ink);
    } else if (s == OV_LOAD) {   /* 위 화살표 + 받침 */
        for (int r = 0; r < 5; r++) fill(ix + 6 - r, iy + r, 4 + 2 * r, 1, ink); fill(ix + 6, iy + 5, 4, 7, ink);
        fill(ix + 1, iy + 13, 14, 2, ink); fill(ix + 1, iy + 10, 2, 5, ink); fill(ix + 13, iy + 10, 2, 5, ink);
    } else if (s == OV_BOOST) {   /* ▶▶ */
        for (int t = 0; t < 2; t++) for (int j = 0; j < 12; j++) { int d = j < 6 ? j : 11 - j; fill(ix + 1 + 7 * t, iy + 2 + j, d * 6 / 5 + 1, 1, ink); }
    } else if (s == OV_TMODE) {   /* K-241: 터치 방식 - 손가락(직접 탭)이면 점, 트랙패드면 바깥 틀 */
        if (tap) { fill(x + 16, y + 8, 8, 8, ink); fill(x + 19, y + 16, 2, 6, ink); }
        else { fill(x + 7, y + 7, 26, 2, ink); fill(x + 7, y + 19, 26, 2, ink); fill(x + 7, y + 7, 2, 14, ink); fill(x + 31, y + 7, 2, 14, ink); fill(x + 17, y + 12, 6, 4, ink); }
    } else if (s == OV_TBAR) {   /* t860: 터치 바 모양 - 윗줄 + 아래 네 칸 */
        fill(x + 5, y + 7, 30, 3, ink); for (int c = 0; c < 4; c++) fill(x + 5 + c * 8, y + 13, 6, 7, ink);
    } else if (s == OV_STICK) {   /* K-420: a ring and its knob */
        for (int j = -9; j <= 9; j++) for (int i = -9; i <= 9; i++) { const int d = i * i + j * j; if ((d <= 85 && d >= 58) || d <= 13) fill(x + 20 + i, y + 14 + j, 1, 1, ink); }
    } else if (s == OV_MOVE) {   /* K-420: four arrows */
        fill(x + 19, y + 6, 2, 17, ink); fill(x + 12, y + 13, 17, 2, ink);
        for (int r = 0; r < 4; r++) { fill(x + 19 - r, y + 4 + r, 2 + 2 * r, 1, ink); fill(x + 19 - r, y + 23 - r, 2 + 2 * r, 1, ink); fill(x + 10 + r, y + 13 - r, 1, 2 + 2 * r, ink); fill(x + 29 - r, y + 13 - r, 1, 2 + 2 * r, ink); }
    }
}
}   /* namespace ovs */
