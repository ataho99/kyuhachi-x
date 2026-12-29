#pragma once
/* kh_tsimple_draw.h -- K-420: sprites of the touch buttons. Drawn with the overlay's own functions (kh_ovstyle.h):
 * the plate at window resolution, icons and letters in virtual dots enlarged by a whole number, the same one for the whole screen, so rims, icons and
 * letters all have the same dot size. Each sprite is kept as a texture; moving the stick uploads nothing. */
#include <vector>
#include "input/kh_tsimple.h"
#include "ui/kh_ovstyle.h"
namespace ts3 {
struct Spr { std::vector<uint32_t> px; int w, h; };
struct Dots {   /* straight-alpha dots */
    std::vector<uint32_t> p; int w, h; Dots(int a, int b) : p((size_t)(a > 0 ? a : 1) * (b > 0 ? b : 1), 0), w(a > 0 ? a : 1), h(b > 0 ? b : 1) { }
    void fill(int x, int y, int ww, int hh, uint32_t c) { for (int j = y < 0 ? 0 : y; j < y + hh && j < h; j++) for (int i = x < 0 ? 0 : x; i < x + ww && i < w; i++) p[(size_t)j * w + i] = c; }
    void plate(int x, int y, int ww, int hh, const ovs::Look & k) { ovs::plate([&](int a, int b, int c, int d, uint32_t v) { fill(a, b, c, d, v); }, x, y, ww, hh, k); }
    void icon(int s, int cx, int cy, uint32_t ink) { ovs::icon([&](int a, int b, int c, int d, uint32_t v) { fill(a, b, c, d, v); }, s, cx - 20, cy - 14, ink, false); }
    void text(const char * t, int cx, int cy, uint32_t ink) { ov::Canvas cv = { p.data(), w, h }; ov::text(cv, cx - ov::tw(t) / 2, cy - 8, t, ink); }
    void round(int cx, int cy, int r, const ovs::Look & k) { for (int j = -r; j <= r; j++) for (int i = -r; i <= r; i++) { const int d = i * i + j * j; if (d <= r * r + r / 2) fill(cx + i, cy + j, 1, 1, d > (r - 1) * (r - 1) + (r - 1) / 2 ? k.edge : k.face); } }
};
static void plate_px(Spr & s, int w, int h, int k, const ovs::Look & l) { ovs::plate([&](int x, int y, int ww, int hh, uint32_t c) { for (int j = y < 0 ? 0 : y; j < y + hh && j < s.h; j++) for (int i = x < 0 ? 0 : x; i < x + ww && i < s.w; i++) s.px[(size_t)j * s.w + i] = c; }, 0, 0, w, h, l, k); }
static uint32_t premul(uint32_t v, int al) { const uint32_t a = (v >> 24) * (uint32_t)al / 255u; return (a << 24) | ((((v >> 16) & 255) * a / 255u) << 16) | ((((v >> 8) & 255) * a / 255u) << 8) | ((v & 255) * a / 255u); }
static void enlarge(const Dots & d, int k, int al, Spr & s) {
    for (int y = 0; y < s.h; y++) for (int x = 0; x < s.w; x++) { const int a = x / k, b = y / k; uint32_t & o = s.px[(size_t)y * s.w + x]; const uint32_t v = a < d.w && b < d.h ? d.p[(size_t)b * d.w + a] : 0; o = premul(v >> 24 ? v : o, al); }   /* dots over the plate */
}
static const int OVI[TI_N + 1] = { kbov::OV_MENU, kbov::OV_SAVE, kbov::OV_LOAD, kbov::OV_BOOST, kbov::OV_KBD, kbov::OV_TMODE, ovs::OV_MOVE, ovs::OV_STICK };
/* letters over the bare picture: a dark dot around every lit one */
static void outline(Dots & d) { const std::vector<uint32_t> q = d.p; for (int y = 0; y < d.h; y++) for (int x = 0; x < d.w; x++) { if (q[(size_t)y * d.w + x] >> 24) continue; bool n = false; for (int j = -1; j <= 1 && !n; j++) for (int i = -1; i <= 1 && !n; i++) { const int X = x + i, Y = y + j; if (X >= 0 && Y >= 0 && X < d.w && Y < d.h && (q[(size_t)Y * d.w + X] >> 24) == 255u) n = true; } if (n) d.p[(size_t)y * d.w + x] = 0xC0000000u; } }
static void paint(const Item & it, Spr & s) {
    const int k = it.k < 1 ? 1 : it.k; s.w = it.w; s.h = it.h; s.px.assign((size_t)it.w * it.h, 0); Dots d(it.w / k, it.h / k); const bool lit = (it.on & 1) != 0; const ovs::Look & lk = lit ? ovs::LIT : ovs::BTN; const int cx = d.w / 2, cy = d.h / 2; const uint32_t c = ovs::BTN.edge;
    if (it.kind == SP_PANEL) { if (!it.sty) { ovs::Look w = { c, 0xEE000000u, c }; d.plate(0, 0, d.w, d.h, w); } else d.fill(0, 0, d.w, d.h, 0xCC000000u); }
    else if (it.kind == SP_BASE) {
        ovs::Look b = ovs::BTN; b.face = 0x78000000u; d.round(cx, cy, cx - 1, b); const int at = cx - 7;
        for (int i = 0; i < 4; i++) { const int n = 2 * i + 1; d.fill(cx - i, cy - at + i, n, 1, b.edge); d.fill(cx - i, cy + at - i, n, 1, b.edge); d.fill(cx - at + i, cy - i, 1, n, b.edge); d.fill(cx + at - i, cy - i, 1, n, b.edge); }
    } else if (it.kind == SP_KNOB) { ovs::Look b = { 0xFF000000u, c, c }; d.round(cx, cy, cx - 1, b); }
    else if (it.kind == SP_TILE) {   /* a cell of the open row. on: 1 = lit, 2 = a line at its left, 4 = a line above */
        if (lit) d.fill(it.on & 2 ? 0 : 1, 1, d.w - (it.on & 2 ? 0 : 1), d.h - 2, c); else if (!it.sty) { const uint32_t l = (c & 0xFFFFFFu) | 0x96000000u; if (it.on & 2) d.fill(0, 1, 1, d.h - 2, l); if (it.on & 4) d.fill(0, 0, d.w, 1, l); }
        int off = 0; const int iw = icon_w(it.icon, off), tw = ov::tw(it.txt), x = (d.w - iw - 5 - tw) / 2; d.icon(OVI[it.icon], x - off + 20, cy, lk.ink); d.text(it.txt, x + iw + 5 + tw / 2, cy, lk.ink); if (it.sty && !lit) outline(d);
    } else {
        plate_px(s, d.w * k, d.h * k, k, lk);
        if (it.icon >= 0) d.icon(OVI[it.icon], cx, cy, lk.ink); else d.text(it.txt, cx, cy, lk.ink);
        if (it.sty && !lit) outline(d);
    }
    enlarge(d, k, it.alpha, s);
}
/* the same buttons for the older layouts, put into their window-sized buffer. arrow: 0 left 1 right 2 up 3 down, -1 = text */
static void key_into(uint32_t * buf, int bw, int bh, int x, int y, int w, int h, bool on, int arrow, const char * t) {
    const int sm = w < h ? w : h; int k = (sm + 26) / 52; if (k < 1) k = 1; Dots d((w + k - 1) / k, (h + k - 1) / k); const ovs::Look & lk = on ? ovs::LIT : ovs::BTN; Spr s; s.w = w; s.h = h; s.px.assign((size_t)w * h, 0); plate_px(s, w, h, k, lk); const int cx = w / k / 2, cy = h / k / 2;
    if (arrow >= 0) for (int i = 0; i < 7; i++) { const int n = 2 * i + 1, a = 3 - i; if (arrow == 2) d.fill(cx - i, cy - a, n, 1, lk.ink); else if (arrow == 3) d.fill(cx - i, cy + a, n, 1, lk.ink); else if (arrow == 0) d.fill(cx - a, cy - i, 1, n, lk.ink); else d.fill(cx + a, cy - i, 1, n, lk.ink); }
    else if (t && t[0]) d.text(t, cx, cy, lk.ink);
    enlarge(d, k, 255, s); for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) { const int X = x + i, Y = y + j; const uint32_t v = s.px[(size_t)j * w + i]; if ((v >> 24) && X >= 0 && Y >= 0 && X < bw && Y < bh) buf[(size_t)Y * bw + X] = v; }
}
}   /* namespace ts3 */
