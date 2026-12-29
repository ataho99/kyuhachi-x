/* kh_draw.h -- r012 UI/OSD 그리기 도구: 640x400 가상 화면(Canvas) · FONTX2 비트맵 글꼴 · 둥근 흰 1선 창 · 막대 · OSD
 * 호스트 gensei_host.cpp 가 include(단일 번역 단위). PC-98 디지털 8색 + 회색, 안티앨리어싱 없음. */
#pragma once
#include "input/kh_dosname.h"
#include <chrono>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <string>
#include <vector>
#include <map>
#if !defined(_WIN32)
#include <iconv.h>
#endif
#include "platform/plat.h" /* S3: platform layer */
#include "text/kh_phrase.h"   /* t52a (#49): windows.h 와 그 앞의 LEAN_AND_MEAN 정의 뒤에 둔다 */
#include "text/kh_font.h"   /* S7: font and glyph composition split out to text */

namespace ov {

/* ---- 색 (0x00RRGGBB) */
enum : uint32_t { K = 0x000000, WH = 0xFFFFFF, CY = 0x00FFFF, YL = 0xFFFF00, OR = 0xFFA000, GY = 0x666666, GR = 0x00FF00, RD = 0xFF0000, NOBG = 0xFF000000u };

/* K-092: 플랫 모양. true 면 위 메뉴(변환 없는 기본 캔버스)에서 외곽선·칸 테두리·버튼 상자·칸 배경을 그리지 않고 글자+화살표만 남긴다.
 * 아래 화면(변환 캔버스 c.xf())·공통 틀 캡처(g_pbcap)에서는 항상 false 로 본다(flat_on). 화면 키보드·작은 창은 그리는 쪽에서 끈다.
 * K-092b: 가운데 모드. menuflat==2 면 flat 과 같이 상자 없음 + 항목들을 화면 가운데 한 덩어리로 모은다. */
static bool g_flat = false;
static bool g_center = false;

struct ShimCfg { int mode = 0, amp = 4, spd = 3, glow = 6, col = 0, ms = 0; };
static ShimCfg g_shim;
static const uint32_t SHIM_TINT[4] = { 0x7CF2B0u, 0xFFB547u, 0xE8EEF0u, 0x5FD7FFu };   /* green, amber, white, sky */
static std::vector<uint8_t> g_shim_mask;   /* 1 = dot drawn by shimmered text this frame (glow source) */
/* build 7: shimmer. Brightness of one lit dot; mode 1 = same phase for the whole glyph (origin ox,oy), mode 2 = every dot on its own. */
static uint32_t shim_fg(uint32_t fg, int ox, int oy, int px, int py) {
    if (fg == K) return fg;
    const int ax = g_shim.mode == 2 ? px : ox, ay = g_shim.mode == 2 ? py : oy;
    uint32_t hh = ((uint32_t)ax * 73856093u) ^ ((uint32_t)ay * 19349663u);
    hh ^= hh >> 13; hh *= 0x5BD1E995u; hh ^= hh >> 15;
    const double lp = (hh & 0xFFFFu) / 65536.0 * 6.2831853, lf = 0.6 + ((hh >> 16) & 0xFFu) / 255.0 * 0.9;
    const double t = g_shim.ms / 1000.0 * (g_shim.spd * 0.3);
    const double q = 0.5 + 0.5 * sin(t * lf + lp), pw = q * q * q;
    const double amp = g_shim.amp * 0.055, kk = (1.0 - amp) + amp * 2.2 * pw;
    const uint32_t col = (fg == WH) ? SHIM_TINT[g_shim.col & 3] : fg;
    const double base = kk < 1.0 ? kk : 1.0, over = kk > 1.0 ? kk - 1.0 : 0.0;
    uint32_t out = 0;
    for (int sh = 0; sh <= 16; sh += 8) {
        const double v = ((col >> sh) & 0xFFu) * base + 255.0 * over;
        out |= (uint32_t)(v > 255.0 ? 255.0 : v) << sh;
    }
    return out;
}

struct Canvas {
    uint32_t * p; int w, h; bool shim = false; bool bgfill = false;   /* bgfill: kx-bg, boxes are opaque while a background effect runs */
    int clx0 = 0, cly0 = 0, clx1 = 1 << 30, cly1 = 1 << 30;   /* r018: 그리기 제한 영역 (긴 제목을 상자 안에서 자르기) */
    /* v076v: 변환. w,h = 논리 크기(화면 코드가 보는 좌표계, 640x400). pw,ph = 실제 픽셀 크기(0 = 변환 없음, 지금과 동일). k = 배치 배율(면·선 위치), n = 도트 정수 배율(글자·점·선 두께), ox,oy = 실제 픽셀 원점 */
    int pw = 0, ph = 0, n = 1, ox = 0, oy = 0; float k = 1.0f; int gorg = -(1 << 30); bool nobg = false;   /* v076w: true 면 Ui::draw_body 가 바탕 칠·배경 효과를 건너뜀(바깥에서 이미 그림). 기본 false = 지금과 동일 */   /* gorg = 지금 그리는 글줄의 논리 시작 x (글자 사이를 n 배 간격으로 이어 붙이려고) */
    void clip(int x, int y, int cw, int ch) { clx0 = x; cly0 = y; clx1 = x + cw; cly1 = y + ch; }
    void unclip() { clx0 = 0; cly0 = 0; clx1 = 1 << 30; cly1 = 1 << 30; }
    bool xf() const { return pw != 0; }
    int PW() const { return pw ? pw : w; }
    int PH() const { return ph ? ph : h; }
    int PX(int x) const { return pw ? ox + (int)floorf((float)x * k + 0.5f) : x; }
    int PY(int y) const { return pw ? oy + (int)floorf((float)y * k + 0.5f) : y; }
    void pfill(int X0, int Y0, int X1, int Y1, uint32_t c) {
        if (X0 < 0) X0 = 0; if (Y0 < 0) Y0 = 0; const int W = PW(), H = PH(); if (X1 > W) X1 = W; if (Y1 > H) Y1 = H;
        for (int j = Y0; j < Y1; j++) for (int i = X0; i < X1; i++) p[(size_t)j * W + i] = c;
    }
    bool lin(int x, int y) const { return (unsigned)x < (unsigned)w && (unsigned)y < (unsigned)h && x >= clx0 && x < clx1 && y >= cly0 && y < cly1; }
    void set(int x, int y, uint32_t c) { if (!lin(x, y)) return; if (!pw) p[(size_t)y * w + x] = c; else pfill(PX(x), PY(y), PX(x) + n, PY(y) + n, c); }
    void gdot(int lx, int ly, int X, int Y, uint32_t c) { if (!lin(lx, ly)) return; if (!pw) p[(size_t)ly * w + lx] = c; else pfill(X, Y, X + n, Y + n, c); }   /* 글자 도트: 논리 칸(lx,ly) 의 클립 검사 + 실제 (X,Y) 에 n x n */
    int gbx(int lx) const { return pw ? (gorg > -(1 << 29) ? PX(gorg) + (lx - gorg) * n : PX(lx)) : lx; }
    int gby(int ly) const { return pw ? PY(ly) : ly; }
    void grect(int cx, int y, int dx, int dy, int rw, int rh, uint32_t c) {   /* 글자 칸(cx,y) 기준 (dx,dy) 에서 rw x rh 칸 — 변환 중엔 n 배 간격 */
        if (!pw) { rect(cx + dx, y + dy, rw, rh, c); return; }
        if (!lin(cx + dx, y + dy)) return; const int X = gbx(cx) + dx * n, Y = gby(y) + dy * n; pfill(X, Y, X + rw * n, Y + rh * n, c);
    }
    void darken(int lx0, int ly0, int lx1, int ly1) {   /* 논리 사각형 안쪽 점을 70% 밝기로 (rbox bgfill) */
        int X0 = PX(lx0), Y0 = PY(ly0), X1 = PX(lx1), Y1 = PY(ly1); const int W = PW(), H = PH();
        if (!pw) { X0 = lx0; Y0 = ly0; X1 = lx1; Y1 = ly1; }
        for (int j = Y0; j < Y1; j++) for (int i = X0; i < X1; i++) {
            if ((unsigned)i >= (unsigned)W || (unsigned)j >= (unsigned)H) continue;
            uint32_t & q = p[(size_t)j * W + i]; q = ((((q >> 16) & 255u) * 7 / 10) << 16) | ((((q >> 8) & 255u) * 7 / 10) << 8) | ((q & 255u) * 7 / 10);
        }
    }
    void rect(int x, int y, int rw, int rh, uint32_t c) {
        int x0 = x < clx0 ? clx0 : x, y0 = y < cly0 ? cly0 : y, x1 = x + rw > clx1 ? clx1 : x + rw, y1 = y + rh > cly1 ? cly1 : y + rh;
        if (x0 < 0) x0 = 0; if (y0 < 0) y0 = 0; if (x1 > w) x1 = w; if (y1 > h) y1 = h;
        if (pw) {
            if (x1 <= x0 || y1 <= y0) return;
            int X0 = PX(x0), Y0 = PY(y0), X1 = PX(x1), Y1 = PY(y1);
            if (rw == 1) X1 = X0 + n; if (rh == 1) Y1 = Y0 + n;   /* 선 두께 = n */
            if (X1 <= X0) X1 = X0 + 1; if (Y1 <= Y0) Y1 = Y0 + 1;
            pfill(X0, Y0, X1, Y1, c); return;
        }
        for (int j = y0; j < y1; j++) for (int i = x0; i < x1; i++) p[(size_t)j * w + i] = c;
    }
};
struct XfScope { XfScope(const Canvas & c) { g_xf_k = c.pw ? c.k : 1.0f; g_xf_n = c.pw ? c.n : 1; } ~XfScope() { g_xf_k = 1.0f; g_xf_n = 1; } };   /* v076v: 변환 캔버스에 U.draw 를 하는 동안 tw() 가 같은 배율로 폭을 돌려주게 */


/* v076w: 아래 화면 메뉴 배치. 메뉴(논리 640x400)를 패널 가운데에 비율 그대로 놓고(k = 면·선 배율, 실수), 글자·점·선 두께는 정수 n = 올림(k). 뒤로 화살표는 메뉴 그림 밖 구석 */
struct PanelXf { float k = 1.0f; int n = 1, ox = 0, oy = 0, ax = 0, ay = 0, aw = 0, ah = 0, an = 2; bool arrow = false; };
static PanelXf panel_xf(int pw, int ph, bool arrow) {
    PanelXf X; X.arrow = arrow;
    int na = (int)(fminf((float)pw, (float)ph) / 540.0f); if (na < 2) na = 2; if (na > 4) na = 4;
    X.an = na; X.ax = 6 * na; X.ay = 6 * na; X.aw = 41 * na; X.ah = 34 * na;
    float k = fminf((float)pw / 640.0f, (float)ph / 400.0f);
    int cw = (int)floorf(640.0f * k), ch = (int)floorf(400.0f * k);
    X.ox = (pw - cw) / 2; X.oy = (ph - ch) / 2;
    if (arrow && X.ox < X.ax + X.aw && X.oy < X.ay + X.ah) {   /* 화살표 자리와 메뉴 그림이 겹치면 위쪽 띠를 비우고 그 아래로 */
        const int band = X.ay + X.ah;
        k = fminf((float)pw / 640.0f, (float)(ph - band) / 400.0f);
        cw = (int)floorf(640.0f * k); ch = (int)floorf(400.0f * k);
        X.ox = (pw - cw) / 2; X.oy = band + (ph - band - ch) / 2;
    }
    X.k = k; X.n = (int)ceilf(k - 0.001f); { const int nf_ = (int)floorf(k); if (nf_ >= 2 && (float)X.n / k > 1.05f) X.n = nf_; } if (X.n < 1) X.n = 1;
    return X;
}
/* K-422: the back button of the menus looks like the buttons over the game: a frame (or four corners) and an arrow in the letter colour of the menu. dot(x, y, colour), w x h dots */
static int g_bstyle = 0; static bool g_help_noback = false;   /* g_bstyle: 0 framed 1 letters only (settings). g_help_noback: the screen has no back button, so the help line must not name it */
static uint32_t menu_col() { return g_shim.mode ? SHIM_TINT[g_shim.col & 3] : 0xFFFFFFu; }
template <class F> static void back_btn(F dot, int w, int h, int a) {   /* a = half height of the arrow head */
    static const int CUT_[4] = { 4, 2, 1, 1 }; auto in = [&](int x, int y) { if (x < 0 || y < 0 || x >= w || y >= h) return false; const int e = y < h - 1 - y ? y : h - 1 - y, q = e < 4 ? CUT_[e] : 0; return x >= q && x < w - q; }; const uint32_t c = menu_col();
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) if (in(x, y)) { const bool rim = !(in(x - 1, y) && in(x + 1, y) && in(x, y - 1) && in(x, y + 1)), side = (x >= 8 && x < w - 8) || (y >= 7 && y < h - 7); dot(x, y, rim && !(g_bstyle && side) ? c : 0x000000u); }
    const int len = 2 * a + 2, x0 = (w - len) / 2, m = h / 2, t = a / 4 + 1; for (int x = 0; x < len; x++) { const int r = x <= a ? x : t - 1; for (int y = -r; y <= r; y++) dot(x0 + x, m + y, c); }
}
static void draw_back_arrow(uint32_t * p, int pw, int ph, int X0, int Y0, int n) {   /* lower screen: n window pixels per dot */
    back_btn([&](int x, int y, uint32_t col) { for (int j = 0; j < n; j++) for (int i = 0; i < n; i++) { const int xx = X0 + x * n + i, yy = Y0 + y * n + j; if ((unsigned)xx < (unsigned)pw && (unsigned)yy < (unsigned)ph) p[(size_t)yy * pw + xx] = col; } }, 40, 32, 7);
}

/* one lit dot of shimmered text; remembered in the mask so that only text glows, not solid areas */
static void shim_put(Canvas & c, int px, int py, uint32_t fg, int ox, int oy) {
    if (fg == K) { c.set(px, py, fg); return; }
    c.set(px, py, shim_fg(fg, ox, oy, px, py));
    if ((unsigned)px >= (unsigned)c.w || (unsigned)py >= (unsigned)c.h) return;
    if (g_shim_mask.size() == (size_t)c.PW() * c.PH()) g_shim_mask[(size_t)py * c.PW() + px] = 1;
}
/* build 7: soft glow around bright dots (box blur of the bright part, added back) */
static void shim_glow(Canvas & c) {
    const int w = c.PW(), h = c.PH(), R = 2; const double ga = g_shim.glow * 0.1;
    if (ga <= 0.0 || w < 8 || h < 8) return;
    static std::vector<float> ch[3], tmp; static std::vector<char> rowhas;
    const size_t n = (size_t)w * h; bool any = false;
    for (int k = 0; k < 3; k++) ch[k].assign(n, 0.0f);
    tmp.assign(n, 0.0f); rowhas.assign((size_t)h, 0);
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        const size_t i = (size_t)y * w + x; const uint32_t px = c.p[i];
        const int r = (px >> 16) & 255, g = (px >> 8) & 255, b = px & 255;
        const int lum = r > g ? (r > b ? r : b) : (g > b ? g : b);
        if (lum < 140 || g_shim_mask.size() != n || !g_shim_mask[i]) continue;
        const float a = (float)(ga * (lum - 140) / 115.0);
        ch[0][i] = r * a; ch[1][i] = g * a; ch[2][i] = b * a; rowhas[(size_t)y] = 1; any = true;
    }
    if (!any) return;
    for (int k = 0; k < 3; k++) {
        float * s = ch[k].data(); float * t = tmp.data();
        for (int y = 0; y < h; y++) {
            if (!rowhas[(size_t)y]) { for (int x = 0; x < w; x++) t[(size_t)y * w + x] = 0.0f; continue; }
            for (int x = 0; x < w; x++) {
                float acc = 0.0f;
                for (int d = -R; d <= R; d++) { const int xx = x + d; if (xx >= 0 && xx < w) acc += s[(size_t)y * w + xx]; }
                t[(size_t)y * w + x] = acc * (1.0f / (2 * R + 1));
            }
        }
        for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
            float acc = 0.0f;
            for (int d = -R; d <= R; d++) { const int yy = y + d; if (yy >= 0 && yy < h) acc += t[(size_t)yy * w + x]; }
            s[(size_t)y * w + x] = acc * (1.0f / (2 * R + 1));
        }
    }
    for (size_t i = 0; i < n; i++) {
        const float a0 = ch[0][i], a1 = ch[1][i], a2 = ch[2][i];
        if (a0 + a1 + a2 < 1.0f) continue;
        const uint32_t px = c.p[i]; const float gain = 1.6f;
        const float r = (float)((px >> 16) & 255) + a0 * gain, g = (float)((px >> 8) & 255) + a1 * gain, b = (float)(px & 255) + a2 * gain;
        c.p[i] = ((uint32_t)(r > 255.0f ? 255.0f : r) << 16) | ((uint32_t)(g > 255.0f ? 255.0f : g) << 8) | (uint32_t)(b > 255.0f ? 255.0f : b);
    }
}

static void blit_glyph(Canvas & c, const uint8_t * g, int gw, int bpr, int x, int y, uint32_t fg, uint32_t bg) {
    for (int j = 0; j < 16; j++) for (int i = 0; i < gw; i++) {
        int on = (g[j * bpr + (i >> 3)] >> (7 - (i & 7))) & 1;
        if (on) { if (c.shim) shim_put(c, x + i, y + j, fg, x, y); else c.gdot(x + i, y + j, c.gbx(x) + i * (c.pw ? c.n : 1), c.gby(y) + j * (c.pw ? c.n : 1), fg); } else if (bg != NOBG) c.gdot(x + i, y + j, c.gbx(x) + i * (c.pw ? c.n : 1), c.gby(y) + j * (c.pw ? c.n : 1), bg);
    }
}
/* 오른쪽 삼각형(▶) 직접 그리기: 16x16 칸 */
static void tri_right(Canvas & c, int x, int y, uint32_t fg, uint32_t bg) {
    if (bg != NOBG) c.grect(x, y, 0, 0, 16, 16, bg);
    for (int j = 2; j < 14; j++) { int half = j < 8 ? j - 1 : 14 - j; int len = half * 2; if (len > 12) len = 12; c.grect(x, y, 2, j, len > 0 ? len : 1, 1, fg); }
}
/* t851: 넘침 검사 — --uitest 의 ovf 토큰이 켜면, 클립 없이 그린 글자가 화면 밖 또는 지정 상자(ovf_box) 밖으로 나가면 센다 (FAIL 조건) */
static bool g_ovf_on = false; static int g_ovf_n = 0; static int g_center_ellipsis = 0; static bool g_ovf_box = false; static int g_ovf_x0 = 0, g_ovf_y0 = 0, g_ovf_x1 = 0, g_ovf_y1 = 0; static std::string g_ovf_first;
static bool g_pos_on = false; static std::vector<std::string> g_pos;   /* t855 틀 고정 시험: 상자(B) · 라벨(L = 청록 글자) 시작 좌표 기록 */
static void ovf_box(int x, int y, int w, int h) { if (g_pos_on) { char b_[64]; snprintf(b_, sizeof b_, "B %d %d %d %d", x, y, w, h); g_pos.push_back(b_); } g_ovf_box = true; g_ovf_x0 = x; g_ovf_y0 = y; g_ovf_x1 = x + w; g_ovf_y1 = y + h; }
static void ovf_nobox() { g_ovf_box = false; }
static void ovf_chk(const Canvas & c, int x, int y, int wd, const char * s0) {
    if (c.clx1 < (1 << 29) || wd <= 0 || y < -1000) return;   /* y 가 -1000 아래 = 일부러 화면 밖에 둔 숨김 글 */   /* 클립이 걸린 글은 의도된 잘림(흐르기) */
    bool bad = x < 0 || x + wd > c.w || y < 0 || y + 16 > c.h; if (g_ovf_box && (x < g_ovf_x0 || x + wd > g_ovf_x1 || y < g_ovf_y0 || y + 16 > g_ovf_y1)) bad = true;
    if (bad) { g_ovf_n++; if (g_ovf_first.empty()) { char b[96]; snprintf(b, sizeof b, "x=%d y=%d w=%d ", x, y, wd); g_ovf_first = std::string(b) + (s0 ? s0 : ""); } }
}
/* t852: 메뉴 글꼴 시트(갈무리 등). 반각 = 0열 cp 행 왼쪽 8px, 전각 = 구·점 칸. 시트에 없는(빈) 칸은 옛 경로(FONTX2·점자·일본어 글꼴)로 넘어간다 */
static const BmpFont * g_menu_bmp = NULL;
static bool menu_cell(Canvas & c, int cx, int y, int col, int row, int w, uint32_t fg, uint32_t bg, bool need_ink) {
    const BmpFont & f = *g_menu_bmp; if (need_ink) { bool any = false; for (int j = 0; j < 16 && !any; j++) for (int i = 0; i < w; i++) if (f.ink(col * 16 + i, row * 16 + j)) { any = true; break; } if (!any) return false; }
    for (int j = 0; j < 16; j++) for (int i = 0; i < w; i++) {
        if (f.ink(col * 16 + i, row * 16 + j)) { if (c.shim) shim_put(c, cx + i, y + j, fg, cx, y); else c.gdot(cx + i, y + j, c.gbx(cx) + i * (c.pw ? c.n : 1), c.gby(y) + j * (c.pw ? c.n : 1), fg); } else if (bg != NOBG) c.gdot(cx + i, y + j, c.gbx(cx) + i * (c.pw ? c.n : 1), c.gby(y) + j * (c.pw ? c.n : 1), bg);
    }
    return true;
}
/* v076zg: 설정 화면(S_CONF·S_SCREEN) 기존 그리기를 안 보이는 캔버스에 한 번 돌려 줄 이름·값을 받는 장치 */
struct PBCap { bool on = false, got = false; std::vector<std::string> names; std::vector<int> ys; int isel = -1, base = 0; std::map<int, std::string> val, tv, num; std::map<int, double> bar; std::string title; };   /* v076zn: bar = 막대 값(0..1), num = 막대 옆 숫자 글자 */
static PBCap * g_pbcap = NULL;
/* K-092: 이 캔버스에 플랫을 적용하는가. 아래 화면(변환)·공통 틀 캡처 중에는 그리지 않는다 */
inline bool flat_on(const Canvas & c) { return g_flat && !c.xf() && !(g_pbcap && g_pbcap->on); }
/* K-092b: 가운데 모드를 적용하는가. flat_on 포함(상자 없음) + 좌표 가운데. 그리기와 hit 가 같은 좌표를 쓰게 각 화면의 가운데 그리기에서만 본다 */
inline bool center_on(const Canvas & c) { return g_center && !c.xf() && !(g_pbcap && g_pbcap->on); }
/* 텍스트 그리기. 반각 8px, 전각 16px. 폭 반환. bg=NOBG 면 투명. */
static int text(Canvas & c, int x, int y, const char * s, uint32_t fg, uint32_t bg = NOBG) {
    if (g_pbcap && g_pbcap->on && x >= 338 && x <= 352 && s[0]) g_pbcap->tv[y] = s;
    if (g_pbcap && g_pbcap->on && x >= 560 && x <= 580 && s[0] && g_pbcap->bar.count(y)) g_pbcap->num[y] = s;   /* v076zn: 막대 줄 옆 숫자 */
    int cx = x; const char * s0_ = s; c.gorg = x; if (g_pos_on && fg == CY && x >= 256 && y < 300) { char b_[64]; snprintf(b_, sizeof b_, "L %d %d", x, y); g_pos.push_back(b_); }
    for (;;) {
        uint32_t cp = u8next(s); if (!cp) break;
        if (g_menu_bmp && g_menu_bmp->ok) {
            if (cp < 0x80) { const int ha_ = (g_menu_advp && cp >= 32 && cp < 127) ? g_menu_advp[cp] : g_menu_half; if (cp >= 32 && cp < 127) { menu_cell(c, cx, y, 0, (int)cp, ha_, fg, bg, false); } else if (bg != NOBG) c.grect(cx, y, 0, 0, 8, 16, bg); cx += ha_; continue; }
            const bool kjcp_ = (cp >= 0x3000 && cp <= 0x30FF) || (cp >= 0x3400 && cp <= 0x9FFF) || (cp >= 0xFF00 && cp <= 0xFFEF);   /* t857 (#1857): 가나·한자·전각은 시트(KS 배치)에서 구·점이 달라 한글 칸이 찍힌다(言語→밋몄) - 일본어 글꼴 경로로 */
            int mku, mten; if (!kjcp_ && cp != 0x25B6 && cp != 0xB7 && cp != 0x2026 && !(cp >= 0x3131 && cp <= 0x3163) && bmp_cell(cp, mku, mten) && menu_cell(c, cx, y, mku, mten + 32, 16, fg, bg, true)) { cx += g_menu_full; continue; }
        }
        if (cp < 0x80) { const uint8_t * g = g_sb.glyph(cp); if (g) blit_glyph(c, g, 8, 1, cx, y, fg, bg); else if (bg != NOBG) c.grect(cx, y, 0, 0, 8, 16, bg); cx += g_menu_half; continue; }
        if (cp == 0x25B6) { tri_right(c, cx, y, fg, bg); cx += g_menu_full; continue; }
        if (cp == 0xB7 || cp == 0x2026) {   /* r018: 글꼴에 없는 점 모양 글자(가운뎃점 · 말줄임표)는 직접 그린다 */
            if (bg != NOBG) c.grect(cx, y, 0, 0, 16, 16, bg);
            if (cp == 0xB7) c.grect(cx, y, 7, 7, 2, 2, fg); else { c.grect(cx, y, 2, 12, 2, 2, fg); c.grect(cx, y, 7, 12, 2, 2, fg); c.grect(cx, y, 12, 12, 2, 2, fg); }
            cx += g_menu_full; continue;
        }
        if (cp >= 0x3131 && cp <= 0x3163) {   /* t48c2 (#641): hangul compat jamo are drawn in code (font has syllables only) */
            const uint8_t * jg = jm::glyph(cp); if (jg) { blit_glyph(c, jg, 16, 2, cx, y, fg, bg); cx += g_menu_full; continue; }
        }
        { uint8_t jb[32]; const uint8_t * jg = jp_glyph(cp, jb); if (jg) { blit_glyph(c, jg, 16, 2, cx, y, fg, bg); cx += g_menu_full; continue; } }   /* t52h (#134): 일본어 글꼴 */
        unsigned code = cp2code(cp); const uint8_t * g = code ? g_db.glyph(code) : NULL;
        if (g) blit_glyph(c, g, 16, 2, cx, y, fg, bg); else if (bg != NOBG) c.grect(cx, y, 0, 0, 16, 16, bg);
        cx += g_menu_full;
    }
    if (g_ovf_on) ovf_chk(c, x, y, cx - x, s0_);
    c.gorg = -(1 << 30);
    return c.pw ? (int)ceilf((float)((cx - x) * c.n) / c.k) : cx - x;
}
static int text(Canvas & c, int x, int y, const std::string & s, uint32_t fg, uint32_t bg = NOBG) { return text(c, x, y, s.c_str(), fg, bg); }

/* ---- 창: 1선 둥근 모서리, 창 제목은 테두리 위 가운데 */
static int text_bmp(Canvas & c, const BmpFont & f, int x, int y, const std::string & str, uint32_t fg, uint32_t bg = NOBG) {
    int cx = x; const char * s = str.c_str(); c.gorg = x;
    for (;;) {
        uint32_t cp = u8next(s); if (!cp) break;
        if (cp < 0x80) { const uint8_t * g = g_sb.glyph(cp); if (g) blit_glyph(c, g, 8, 1, cx, y, fg, bg); cx += 8; continue; }
        int ku, ten; if (f.ok && bmp_cell(cp, ku, ten)) {
            for (int j = 0; j < 16; j++) for (int i = 0; i < 16; i++) { if (f.ink(ku * 16 + i, (ten + 32) * 16 + j)) { if (c.shim) shim_put(c, cx + i, y + j, fg, cx, y); else c.gdot(cx + i, y + j, c.gbx(cx) + i * (c.pw ? c.n : 1), c.gby(y) + j * (c.pw ? c.n : 1), fg); } else if (bg != NOBG) c.gdot(cx + i, y + j, c.gbx(cx) + i * (c.pw ? c.n : 1), c.gby(y) + j * (c.pw ? c.n : 1), bg); }
        } else if (bg != NOBG) c.grect(cx, y, 0, 0, 16, 16, bg);
        cx += 16;
    }
    c.gorg = -(1 << 30);
    return c.pw ? (int)ceilf((float)((cx - x) * c.n) / c.k) : cx - x;
}
static std::string fit(const std::string & s, int maxw);
static void rbox(Canvas & c, int x, int y, int w, int h, uint32_t col, const char * title) {
    if (flat_on(c)) {   /* K-095: 플랫 머리글을 상자 위로 — 내용과 한 줄 띄워 겹침 없음. 기본(상자) 모양은 그대로 */
        if (title && *title) text(c, x + 8, y - 12, title, WH, NOBG);
        return;
    }
    /* kx-nova: 상자 안쪽은 비워 둔다(배경 효과가 비침). 글자·선택 막대·테두리는 그대로 불투명. 상자 안쪽 점은 바깥의 70% 밝기 */
    if (c.bgfill) c.darken(x + 1, y + 1, x + w - 1, y + h - 1);
    c.rect(x + 3, y, w - 6, 1, col); c.rect(x + 3, y + h - 1, w - 6, 1, col); c.rect(x, y + 3, 1, h - 6, col); c.rect(x + w - 1, y + 3, 1, h - 6, col);
    c.set(x + 2, y + 1, col); c.set(x + 1, y + 2, col); c.set(x + w - 3, y + 1, col); c.set(x + w - 2, y + 2, col);
    c.set(x + 2, y + h - 2, col); c.set(x + 1, y + h - 3, col); c.set(x + w - 3, y + h - 2, col); c.set(x + w - 2, y + h - 3, col);
    if (title && *title) { std::string tt = title; if (tw(tt) + 8 > w - 16) tt = fit(tt, w - 16 - 8);   /* t39: 상자 제목이 상자 폭을 넘으면 안전망으로 줄인다 */
        int t = tw(tt) + 8; int tx = x + ((w - t) >> 1); c.rect(tx, y - 1, t, 3, K); text(c, tx + 4, y - 8, tt, WH, K); }
}
static void fillbox(Canvas & c, int x, int y, int w, int h, uint32_t bg, uint32_t col, const char * title) {
    if (flat_on(c)) {   /* K-095: 플랫 머리글을 상자 위로 — 내용과 한 줄 띄워 겹침 없음 */
        c.rect(x, y, w, h, bg); c.rect(x, y, w, 1, col); c.rect(x, y + h - 1, w, 1, col); c.rect(x, y, 1, h, col); c.rect(x + w - 1, y, 1, h, col);   /* K-406: 떠 있는 알림은 플랫에서도 바탕을 덮는다(뒤 글자와 겹쳤다) */
        if (title && *title) text(c, x + 8, y - 12, title, WH, NOBG);
        return;
    }
    c.rect(x, y, w, h, bg); rbox(c, x, y, w, h, col, title); }

/* ---- 막대: 왼쪽 라벨 · 트랙(눈금) · 마커 · 오른쪽 라벨. v = 0..1 */
static std::string g_row_val;   /* 정리안 A안: 지금 고른 줄의 값 글자(「저장함: 이름=값」 한 줄용) - choices/barv 가 고른 줄을 그릴 때 적어 둔다 */
static void barv(Canvas & c, int x, int y, int w, double v, const char * l, const char * r, uint32_t fg, bool sel) {
    if (g_pbcap && g_pbcap->on) { g_pbcap->val[y] = r; g_pbcap->bar[y] = v < 0 ? 0.0 : v > 1 ? 1.0 : v; }
    if (sel) { char vb_[24]; snprintf(vb_, sizeof vb_, "%d%%", (int)(v * 100.0 + 0.5)); g_row_val = vb_; }
    int lw = tw(l) + 8, rw = tw(r) + 8, tx = x + lw, tl = w - lw - rw;
    text(c, x, y, l, fg, K);
    c.rect(tx, y + 7, tl, 1, fg);
    for (int i = 0; i <= 10; i++) c.rect(tx + (int)(i * (tl - 1) / 10.0 + 0.5), y + 4, 1, 7, fg);
    if (v < 0) v = 0; if (v > 1) v = 1;
    int mx = tx + (int)(v * (tl - 1) + 0.5);
    c.rect(mx - 2, y + 2, 5, 12, WH);
    text(c, tx + tl + 8, y, r, fg, K);
}
/* 선택지 나열: 현재값 반전. 반환 = 끝 x */
struct ChHit { int x, y, w, h, idx, n, cur; };   /* #638: option rects of the last drawn frame (touch) */
static std::vector<ChHit> g_chit;
static int g_tap_half = 0; static long long g_tap_ms = 0;   /* kx-touch: 값 줄 탭 - 오른쪽 절반 +1 / 왼쪽 절반 -1 / 이름 쪽 2(K-340) (○ 로 들어온 탭 한 번만, 0.4초 안에서만 유효) */
static long long tap_now_ms() { return (long long)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
static int choices(Canvas & c, int x, int y, const char * const * arr, int n, int cur, uint32_t fg, bool rowsel) {
    if (g_pbcap && g_pbcap->on && cur >= 0 && cur < n) g_pbcap->val[y] = arr[cur];
    if (rowsel && cur >= 0 && cur < n) g_row_val = arr[cur];
    int tot_ = 0, sw_ = 0; for (int i = 0; i < n; i++) { tot_ += tw(arr[i]) + 16; sw_ += tw(arr[i]); } const bool tight_ = (x + tot_ - 8 > c.w - 8); const int pad_ = tight_ ? 4 : 8, gap_ = tight_ ? 2 : 8, hp_ = pad_ / 2; int cx = x;   /* t855: 큰 글꼴·영어에서 선택지가 화면 밖으로 나가면 여백을 줄인다 */
    const int room_ = (c.w - 8) - x - n * pad_ - (n - 1) * gap_ + hp_;   /* 그래도 모자라면(15 굵게 영어) 글자 폭에 비례해 …로 줄인다 */
    const bool cut_ = tight_ && sw_ > room_ && room_ > 0;
    for (int i = 0; i < n; i++) {
        const std::string s_ = cut_ ? fit(arr[i], std::max(16, tw(arr[i]) * room_ / sw_)) : std::string(arr[i]);
        int w = tw(s_.c_str()) + pad_;
        { ChHit q = { cx - hp_, y - 2, w, 20, i, n, cur }; g_chit.push_back(q); }
        if (flat_on(c)) {   /* K-092 플랫: 버튼 상자 없음. 고른 값만 노랑 글자로 */
            text(c, cx, y, s_.c_str(), i == cur ? YL : fg, NOBG);
        }
        else if (i == cur) { c.rect(cx - hp_, y - 2, w, 20, WH); text(c, cx, y, s_.c_str(), K, WH); }
        else text(c, cx, y, s_.c_str(), fg, K);
        cx += w + gap_;
    }
    return cx;
}

/* r017: 못 고르는 선택지는 회색(dimmask 의 i 번째 비트가 1). cur 은 반전 */
static int choicesd(Canvas & c, int x, int y, const char * const * arr, int n, int cur, uint32_t fg, unsigned dimmask) {
    int cx = x;
    for (int i = 0; i < n; i++) {
        int w = tw(arr[i]) + 8; bool d = (dimmask >> i) & 1u;
        if (flat_on(c)) {   /* K-092 플랫: 버튼 상자 없음 */
            text(c, cx, y, arr[i], i == cur ? YL : (d ? GY : fg), NOBG);
        }
        else if (i == cur) { c.rect(cx - 4, y - 2, w, 20, d ? GY : WH); text(c, cx, y, arr[i], K, d ? GY : WH); }
        else text(c, cx, y, arr[i], d ? GY : fg, K);
        cx += w + 8;
    }
    return cx;
}

/* ---- OSD(화면 구석 1~2초) */
static void note_draw(Canvas & c, const std::string & s0, int y);
static void osd_draw(Canvas & c, const std::string & s0, bool right, int y = 8) {
    if (s0.empty() || !g_font_ok) return;
    if (s0.find('\n') != std::string::npos) { note_draw(c, s0, y); return; }   /* K-409: 두 줄 안내는 … 로 자르지 않고 줄을 바꾼다(도스의 320 화면) */
    const std::string s = tw(s0) + 16 > c.w - 16 ? fit(s0, c.w - 32) : s0;   /* t673 (#658): 화면 밖으로 나가던 긴 안내를 … 로 줄임 */
    int w = tw(s) + 16, x = right ? c.w - w - 8 : 8;
    c.rect(x, y, w, 24, K); c.rect(x, y, w, 1, WH); c.rect(x, y + 23, w, 1, WH); c.rect(x, y, 1, 24, WH); c.rect(x + w - 1, y, 1, 24, WH);
    text(c, x + 8, y + 4, s, WH, K);
}

/* K-337: 메뉴 알림 상자 — 글이 화면 폭을 넘으면 …로 자르지 않고 줄을 바꾼다(빈칸에서, 빈칸이 없으면 글자에서). 한 줄이면 osd_draw 와 같은 꼴(높이 24). 공용 osd_draw 는 그대로 둔다. */
static void note_draw(Canvas & c, const std::string & s0, int y) {
    if (s0.empty() || !g_font_ok) return;
    const int maxw = c.w - 32; std::vector<std::string> ln; std::string cur;
    for (size_t i = 0; i < s0.size();) { size_t n = 1; while (i + n < s0.size() && ((unsigned char)s0[i + n] & 0xC0) == 0x80) n++;
        if (s0[i] == '\n') { ln.push_back(cur); cur.clear(); i += n; continue; }
        const size_t before = cur.size(); cur.append(s0, i, n); i += n;
        if (tw(cur) > maxw && before > 0) { size_t sp = cur.rfind(' ', before); if (sp != std::string::npos && sp > 0) { ln.push_back(cur.substr(0, sp)); cur = cur.substr(sp + 1); } else { ln.push_back(cur.substr(0, before)); cur = cur.substr(before); } } }
    if (!cur.empty() || ln.empty()) ln.push_back(cur);
    int w = 0; for (auto & l : ln) { const int lw = tw(l) + 16; if (lw > w) w = lw; }
    const int LH = 18, h = (int)ln.size() * LH + 6, x = 8; if (y + h > c.h - 2) y = c.h - 2 - h; if (y < 0) y = 0;
    c.rect(x, y, w, h, K); c.rect(x, y, w, 1, WH); c.rect(x, y + h - 1, w, 1, WH); c.rect(x, y, 1, h, WH); c.rect(x + w - 1, y, 1, h, WH);
    for (size_t i = 0; i < ln.size(); i++) text(c, x + 8, y + 4 + (int)i * LH, ln[i], WH, K);
}

/* ---- 아래 칸(B안 방식): 청록 칸 5+5 */
static void fncells(Canvas & c, const char * const * it, int n) {
    const int CW = 58, GAP = 4, MID = 16, X0 = 6, Y = c.h - 17;
    int extra = 0;   /* t52a (#49): 라벨이 칸보다 넓으면 그 칸만 넓히고 같은 묶음(5+5)의 뒤 칸을 민다 */
    for (int i = 0; i < n && i < 10; i++) { if (i == 5) extra = 0; if (!it[i] || !*it[i]) continue; int w = tw(it[i]); int cw = w + 8 > CW ? w + 8 : CW; int x = X0 + i * (CW + GAP) + (i >= 5 ? MID - GAP : 0) + extra; c.rect(x, Y, cw, 16, CY); text(c, x + ((cw - w) >> 1), Y, it[i], K, CY); extra += cw - CW; }
}

/* ---- 맨 아랫줄(A안): 노란 글자 한 줄. t49a (#812): 마지막 입력 장치(패드/키보드)에 맞춰 기호↔키 이름을 이 한 곳에서 번역하고, 구분자를 줄이며, 폭을 넘으면 두 줄로 나눈다 */
static bool g_khd_nobk = false;   /* v076r: 아래 화면 메뉴가 뒤로 버튼 줄을 따로 가질 때 이미지 안 화살표를 그리지 않음 */
static bool g_panel_lower = false;   /* K-093: draw_panel_xf(아래 화면) 그리는 동안만 true — S_MPLAY는 폴더·곡·버튼 하단판을 그린다 */
static bool g_curvis = true;                     /* v076zn: 커서(선택 칠함) 보임 — 키·패드·스틱 입력이 오면 켜고, 터치로 열거나 탭하면 끈다(안내줄 장치 표기 g_helpdev 와 별개) */
static int g_helpdev = 0;                       /* 0 = 패드 기호, 1 = 키보드 키 이름 (마지막 입력 장치; 마우스는 바꾸지 않음) */
static bool g_pause_full = false;                /* v076zd #4033 6b: 아래 화면 일시정지 격자가 패널 전체 높이를 쓸 때 true(터치 y 를 400 으로 눌러 환산) */
static bool g_help_osk = false;                 /* 한글 화면 키보드 화면(글자 키가 입력이라 별도 문구) */
static bool g_help_two = false;                 /* v0.6.8: 한 번만 - 도움말 칸을 한 줄이어도 두 줄 자리(높이 32, 시작 y=c.h-32)에 그린다(작품 선택: 작품마다 줄 수가 달라 어긋나 보이던 것) */
static bool g_help_fix2 = false;                /* t855 (#1728 틀 고정): 메인·작품 선택은 키 도움말을 항상 두 줄 자리(높이 32)에 그리고 오른쪽 안내(help_right)는 그리지 않는다 - 내용 길이로 칸이 움직이지 않게 */
struct HelpKey { std::string sym, name; };
static std::vector<HelpKey> g_helpkeys;         /* 호스트가 실제 키 매핑 표(gh_keytab)에서 채운다 - 표 한 곳 */
typedef void (*HelpLogFn)(const std::string & text, int padw, int kbdw, int cellw, bool two);
static HelpLogFn g_help_logfn = NULL;
static std::string help_rep(std::string s, const std::string & from, const std::string & to) { size_t p = 0; while ((p = s.find(from, p)) != std::string::npos) { s.replace(p, from.size(), to); p += to.size(); } return s; }
#if defined(__ANDROID__)
#define KH_SCR_ROWS 9
#define KH_SNDLABEL phr_("소리 버퍼 (다음 시작부터)")
static int g_lblcfg = 0;   /* t137: 패드 라벨 방식 0 자동 1 retro 2 xbox */
static int g_sndbuf = 1;   /* t137: 소리 버퍼 단계 0..3 */
static int g_cpucore = 1;   /* t733: CPU 코어 0 호환(normal) 1 빠름(dynamic, 기본). android.ini 에 cpucore 줄이 없으면 1 */
static void (*g_kha_save)(void) = 0;
static std::string g_kha_fontdir;   /* E3R: android.ini fontdir= (빈칸=자동) */
static std::string kh_lbl(std::string s) { int m = g_lblcfg ? g_lblcfg : (gensei_padkind_v == 1 ? 2 : 1); const char * Lb[4] = { m == 1 ? "A" : "B", m == 1 ? "B" : "A", m == 1 ? "Y" : "X", m == 1 ? "X" : "Y" }; s = help_rep(s, "○", Lb[0]); s = help_rep(s, "×", Lb[1]); s = help_rep(s, "□", Lb[2]); s = help_rep(s, "△", Lb[3]); return s; }
#else
#define KH_SCR_ROWS 11
#define KH_SNDLABEL phr_("소리 출력 장치")
static std::string kh_lbl(std::string s) { return s; }
#endif
static std::string g_kha_datadir;   /* K-171b 2단계: 표시용 현재 root(빈칸=미갱신, 앱 층이 갱신) */
static bool g_kha_datadir_dflt = false;   /* K-171b 2단계: datadir= 없음(기본 폴더 상태) */
static bool g_kha_datadir_ui = false;   /* K-171b 2단계: 설정에 데이터 폴더 줄 표시(안드·PC 진단만) */
static std::string help_common(std::string s) {   /* 장치와 무관한 잘림 수정: 구분 「, 」 → 공백 두 칸, 끝의 외로운 「×」 에 「:나감」 */
    s = help_rep(s, ", ", "  ");
    const std::string x = "×"; if (s.size() >= x.size() && s.compare(s.size() - x.size(), x.size(), x) == 0) s += phr_(":나감");
    return s;
}
static std::string help_name(const char * sym) { for (auto & k : g_helpkeys) if (k.sym == sym) return k.name; return sym; }
static std::string help_kbd(std::string s) {
    s = help_rep(s, "○ 또는 ×", help_name("○") + " 또는 " + help_name("×"));
    for (auto & k : g_helpkeys) s = help_rep(s, k.sym + ":", k.name + ":");
    return s;
}
/* t862d (#167 A·B): 입력 장치 2 = 터치. 키 이름 대신 손가락 동작으로 안내(메뉴 터치 규칙: 위아래 끌기=선택, 좌우 끌기=값, 누르기=결정, ← 칸=뒤로, 팝업은 바깥 누르기=취소) */
static bool g_tap2 = false;
static std::string help_touch(const std::string & s0_, bool osk) {
    const std::string s0 = help_rep(s0_, "、", "  ");
    if (osk) return phr_("누르기:입력");
    /* K-420: say what the tap does here ("load", "take out"), taken from the ○ part of the same help text */
    std::string ok; { const std::string o = "○:"; const size_t p = s0.find(o); if (p != std::string::npos) { size_t e = p + o.size(); while (e < s0.size() && s0.compare(e, 2, ", ") != 0 && !(s0[e] == ' ' && (s0.compare(e + 1, 2, "×") == 0 || s0.compare(e + 1, 3, "□") == 0 || s0.compare(e + 1, 3, "△") == 0 || s0.compare(e + 1, 3, "SEL") == 0 || s0.compare(e + 1, 2, "L ") == 0 || s0.compare(e + 1, 2, "L:") == 0 || s0.compare(e + 1, 2, "R:") == 0 || s0[e + 1] == ' '))) e++; ok = s0.substr(p + o.size(), e - p - o.size()); } if (ok.empty()) ok = phr_("tk_ok"); }
    const bool val = s0.find("\xE2\x86\x90\xE2\x86\x92:") != std::string::npos && s0.find("\xE2\x86\x91") != std::string::npos;
    if (g_tap2 || val || s0.find("\xE2\x86\x90\xE2\x86\x92:") != 0) { std::string r_ = help_rep(phr_(g_tap2 ? "ts_tap2" : val ? "tk_drag2" : "tk_drag"), "{O}", ok); if (g_help_noback) { const size_t q_ = r_.rfind("\xE2\x86\x90"); if (q_ != std::string::npos) { r_.erase(q_); while (!r_.empty() && r_.back() == ' ') r_.pop_back(); } } return r_; }
    if (s0.find("\xE2\x86\x90\xE2\x86\x92:") != std::string::npos && s0.find("\xE2\x86\x91") != std::string::npos) return phr_("위아래 끌기:선택  좌우 끌기:값  누르기:결정  ←:뒤로");
    if (s0.find("\xE2\x86\x90\xE2\x86\x92:") == 0) return phr_("누르기:선택  바깥 누르기:취소");
    return phr_("끌기:선택  누르기:결정  ←:뒤로");
}
/* t50a (#873 안 C): 알림 문구의 장치 표식 {SEL} {○} {□} {△} {×} 를 마지막 입력 장치(패드/키보드)에 맞춰 바꾼다 — 도움말과 같은 표(g_helpkeys) 한 곳 */
static std::string dkey(std::string s) {
    if (g_helpdev == 2) { s = help_rep(s, "{SEL}{로}", phr_("tk_btn_with")); s = help_rep(s, "{○}", phr_("tk_tap")); s = help_rep(s, "{×}", "←"); const char * bs[] = { "{SEL}", "{□}", "{△}" }; for (const char * t : bs) s = help_rep(s, t, phr_("tk_btn")); return s; }   /* K-420: the last input was a finger */
    { const std::string sel = help_name("SEL"); s = help_rep(s, "{SEL}{로}", g_helpdev == 1 ? sel + (sel == "Tab" ? "으로" : "로") : std::string("SEL로")); }   /* t52a (#49): 「Tab」은 받침 ㅂ 이라 「으로」 */
    static const char * sy[] = { "SEL", "○", "□", "△", "×" };
    for (const char * y : sy) { std::string tag = std::string("{") + y + "}"; s = help_rep(s, tag, g_helpdev == 1 ? help_name(y) : kh_lbl(std::string(y))); }
    return s;
}
/* t52a (#49): 부팅 화면 아래 F키 줄 — 마지막 입력 장치에 맞춰 기호↔키 이름. 라벨은 문구 파일에서 바꿀 수 있다 */
static void fncells_boot(Canvas & c) {
    std::string a = dkey(phr_("{○}결정")), b = dkey(phr_("{×}취소")), d = dkey(phr_("{△}초기")), u = phr_("↑↓");
    const char * C[10] = { a.c_str(), b.c_str(), d.c_str(), "", "", "", "", "", "", u.c_str() }; fncells(c, C, 10);
}
/* t50a (#873 안 A): 이 도움말이 지금 한 줄인지 두 줄인지(helpline 과 같은 판정, g_help_osk 는 소비하지 않음) */
static int help_rows(const Canvas & c, const std::string & s0) {
    if (g_help_fix2) return 2;
    std::string sp = help_common(s0), sk = help_kbd(sp);
    if (g_help_osk && g_helpdev == 1) sk = phr_("키보드로 입력  Enter:완료  Esc:취소  Backspace:지움  한/영 키:한글/영문");
    return tw(g_helpdev == 2 ? help_touch(s0, g_help_osk) : g_helpdev == 1 ? sk : kh_lbl(sp)) > c.w - 16 ? 2 : 1;
}
/* t855: 도움말이 한 줄일 때의 글줄 폭(두 줄이면 0) — 맨 아랫줄 오른쪽 안내(help_right)가 비켜 줄 자리를 계산 */
static int help_wd(const Canvas & c, const std::string & s0) {
    if (g_help_fix2) return 0;
    std::string sp = help_common(s0), sk = help_kbd(sp); const int w = tw(g_helpdev == 2 ? help_touch(s0, g_help_osk) : g_helpdev == 1 ? sk : kh_lbl(sp)); return w > c.w - 16 ? 0 : w;
}
/* K-420: actions that only a key had (put in, delete, save, sort ...) as buttons at the right of the help line while the last input was a finger.
 * Read from the same help text, so a screen that names a key gets its button without anything to register. */
struct HBtn { int x, y, w, h; char k; }; static std::vector<HBtn> g_hbtn;
static char g_hb_arm = 0; static int g_hb_scr = -1, g_hb_now = -1; static unsigned g_hb_ms = 0;
static std::vector<std::pair<char, std::string> > help_btn_items(const std::string & s_) {
    const std::string s = help_rep(s_, "、", "  ");   /* some Japanese lines are divided with this */
    static const struct { const char * t; char k; } KT[] = { { "↑↓←→:", 0 }, { "↑↓:", 0 }, { "←→:", 0 }, { "○:", 0 }, { "×:", 0 }, { "×", 0 }, { "□:", 's' }, { "△:", 'd' }, { "SELECT:", 't' }, { "SEL:", 't' }, { "R3:", 'p' }, { "L R:", 'v' }, { "L/R:", 'v' }, { "L:", 'q' }, { "R:", 'e' } };
    std::vector<std::pair<char, std::string> > r; std::vector<std::pair<size_t, int> > m;
    for (size_t p = 0; p < s.size(); p++) { if (p && s[p - 1] != ' ') continue; for (int i = 0; i < (int)(sizeof(KT) / sizeof(KT[0])); i++) if (s.compare(p, strlen(KT[i].t), KT[i].t) == 0) { m.push_back(std::make_pair(p, i)); p += strlen(KT[i].t) - 1; break; } }
    for (size_t q = 0; q < m.size(); q++) { const char k = KT[m[q].second].k; if (!k) continue; const size_t b = m[q].first + strlen(KT[m[q].second].t), e = q + 1 < m.size() ? m[q + 1].first : s.size();
        std::string l = s.substr(b, e - b); const size_t br = l.find('('); if (br != std::string::npos && br > 0) l = l.substr(0, br); while (!l.empty() && (l.back() == ' ' || l.back() == ',')) l.pop_back();
        const size_t dq = l.find("  "); if (dq != std::string::npos) l = l.substr(0, dq); while (!l.empty() && l[0] == ' ') l.erase(0, 1); if (!l.empty() && l[0] >= 'a' && l[0] <= 'z') l[0] = (char)(l[0] - 32); if (!l.empty()) r.push_back(std::make_pair(k, l)); }
    return r;
}
static std::string hbtn_label(const std::pair<char, std::string> & b) { return g_hb_arm == b.first && g_hb_scr == g_hb_now ? std::string(phr_("tb_again")) : b.second; }
static int help_btns(Canvas & c, const std::string & s0) {   /* returns the x where they begin */
    g_hbtn.clear(); if (g_helpdev != 2) return c.w; std::vector<std::pair<char, std::string> > v = help_btn_items(s0);
    for (size_t i = 0; i < v.size();) if (v[i].first == 'v') v.erase(v.begin() + (long)i); else i++;   /* places and tabs are tapped themselves */
    if (v.empty()) return c.w; const int H = 24; int W = 0; for (size_t i = 0; i < v.size(); i++) W += tw(hbtn_label(v[i])) + 26; while (W > c.w - 60 && v.size() > 1) { W -= tw(hbtn_label(v.back())) + 26; v.pop_back(); }
    int x = c.w - W - 2; const int y = c.h - H - 1, x0 = x; c.rect(x - 6, y - 1, W + 8, H + 2, K);
    for (size_t i = 0; i < v.size(); i++) { const std::string l = hbtn_label(v[i]); const int w = tw(l) + 20; const bool on = g_hb_arm == v[i].first; const uint32_t f = on ? 0x5A1010 : 0x14323F, o = on ? OR : CY;
        c.rect(x + 1, y, w - 2, H, o); c.rect(x, y + 1, w, H - 2, o); c.rect(x + 2, y + 1, w - 4, H - 2, f); c.rect(x + 1, y + 2, w - 2, H - 4, f); text(c, x + 10, y + 4, l, WH, f);
        HBtn b = { x, y, w, H, v[i].first }; g_hbtn.push_back(b); x += w + 6; }
    return x0;
}
static std::string help_fit(std::string s, int w) {   /* drop the dragging first; what a tap does and the way back stay */
    std::vector<std::string> v; for (size_t b = 0;;) { const size_t e = s.find("  ", b); v.push_back(s.substr(b, e == std::string::npos ? std::string::npos : e - b)); if (e == std::string::npos) break; b = e + 2; }
    auto join = [&]() { std::string r; for (size_t i = 0; i < v.size(); i++) r += (i ? "  " : "") + v[i]; return r; };
    while (tw(join()) > w && v.size() > 2) v.erase(v.begin() + (v.size() > 3 ? 1 : 0));
    return fit(join(), w);
}
static void helpline_(Canvas & c, const std::string & s0);
static void helpline(Canvas & c, const std::string & s0) { helpline_(c, s0); help_btns(c, s0); }
static void helpline_(Canvas & c, const std::string & s0) {
    const int maxw = c.w - 16; const bool osk = g_help_osk; g_help_osk = false;
    std::string sp = help_common(s0), sk = help_kbd(sp);
    if (osk && g_helpdev == 1) sk = phr_("키보드로 입력  Enter:완료  Esc:취소  Backspace:지움  한/영 키:한글/영문");
    std::string s = g_helpdev == 2 ? help_touch(s0, osk) : g_helpdev == 1 ? sk : kh_lbl(sp);
    if (g_helpdev == 2 && !osk) { int bw = 0; const std::vector<std::pair<char, std::string> > v = help_btn_items(s0); for (size_t i = 0; i < v.size(); i++) if (v[i].first != 'v') bw += tw(hbtn_label(v[i])) + 26; if (bw) { const int rw = maxw - bw - 16; g_help_two = false; if (g_help_fix2) c.rect(0, c.h - 32, c.w, 32, K); c.rect(0, c.h - 16, c.w, 16, K); if (rw >= 96) text(c, 8, c.h - 16, help_fit(s, rw), YL, K); return; } }
    const bool f2 = g_help_two; g_help_two = false; bool two = f2 || g_help_fix2 || tw(s) > maxw;
    if (g_help_logfn) g_help_logfn(s0, tw(sp), tw(sk), maxw, tw(sp) > maxw || tw(sk) > maxw);
    if (!two) { c.rect(0, c.h - 16, c.w, 16, K); text(c, 8, c.h - 16, s, YL, K); return; }
    const int maxw2 = c.w - 32;   /* t50a (안 D): 두 줄일 때는 틀(x=16) 안쪽에 맞춘다 */
    /* t851: 어절(구분 공백 두 칸) 단위로 두 줄에 채운다. 두 줄에도 안 들어가는 뒤쪽(덜 중요한) 항목은 생략. 한 항목이 한 줄보다 길면 글자 단위로 줄임(…) */
    std::vector<std::string> tk; { size_t b = 0; for (;;) { size_t e = s.find("  ", b); tk.push_back(s.substr(b, e == std::string::npos ? std::string::npos : e - b)); if (e == std::string::npos) break; b = e + 2; } }
    std::string l1, l2; size_t ti = 0;
    for (int r = 0; r < 2; r++) { std::string & L = r ? l2 : l1; while (ti < tk.size()) { std::string t = fit(tk[ti], maxw2); std::string cand = L.empty() ? t : L + "  " + t; if (tw(cand) > maxw2) { if (L.empty()) { L = t; ti++; } break; } L = cand; ti++; } }
    c.rect(0, c.h - 32, c.w, 32, K); if (g_ovf_on) ovf_box(0, c.h - 32, c.w, 32); text(c, 16, c.h - 32, l1, YL, K); if (!l2.empty()) text(c, 16, c.h - 16, l2, YL, K); ovf_nobox();
}
/* t855 (시안 v3): 맨 아랫줄 = 왼쪽 키 도움말(노랑) + 오른쪽 안내(주황, 남는 폭에 …로 자름). 키 도움말이 두 줄이면 그리지 않는다. helpline 직후에 부른다 */
static void help_right(Canvas & c, const std::string & keys, const std::string & txt) {
    const int kw = help_wd(c, keys); if (kw <= 0 || txt.empty()) return;
    int x = 8 + kw + 20; if (x < 300) x = 300; const int w = c.w - 8 - x; if (w < 48) return;
    text(c, x, c.h - 16, fit(txt, w), OR, K);
}
/* 뒤 화면 어둡게(확인 창 아래) */
static void dim(Canvas & c) { const int nn_ = c.PW() * c.PH(); for (int i = 0; i < nn_; i++) c.p[i] = (c.p[i] >> 1) & 0x7F7F7F; }
static int choices_w(const char * const * arr, int n) { int w = 0; for (int i = 0; i < n; i++) w += tw(arr[i]) + 8 + (i ? 8 : 0); return w; }
/* 폭을 넘으면 … 로 자른다 */
static std::string fit(const std::string & s, int maxw) { if (tw(s) <= maxw) return s; std::string o; const char * p = s.c_str(); for (;;) { const char * q = p; uint32_t cp = u8next(q); if (!cp) break; std::string ch(p, q - p); if (tw(o + ch + "\xE2\x80\xA6") > maxw) break; o += ch; p = q; } return o + "\xE2\x80\xA6"; }
/* t851: 글자 단위 줄바꿈 — 폭 maxw 로 끊고, maxl 줄을 넘으면 마지막 줄 끝을 … 로 줄인다. 줄 머리의 공백은 버린다. maxl<=0 이면 줄 수 제한 없음 */
static std::vector<std::string> wrap_text(const std::string & s, int maxw, int maxl) {
    std::vector<std::string> out; std::string cur; const char * p = s.c_str(); bool trunc = false;
    for (;;) {
        const char * q = p; uint32_t cp = u8next(q); if (!cp) break; std::string ch(p, q - p); p = q;
        if (cur.empty() && cp == ' ') continue;
        if (tw(cur + ch) > maxw && !cur.empty()) { out.push_back(cur); cur.clear(); if (maxl > 0 && (int)out.size() >= maxl) { trunc = true; break; } if (cp == ' ') continue; }
        cur += ch;
    }
    if (!trunc && !cur.empty()) out.push_back(cur);
    if (trunc && !out.empty()) { std::string & L = out.back(); const std::string el = "\xE2\x80\xA6"; while (!L.empty() && tw(L + el) > maxw) { size_t k = L.size() - 1; while (k > 0 && ((unsigned char)L[k] & 0xC0) == 0x80) k--; L.erase(k); } L += el; }
    return out;
}
/* kx-ars: fit the tail instead of the head (file names: the differing part is at the end).
 * Titles and messages keep fit() (head matters); only file-name displays use this. */
static std::string fit_tail(const std::string & s, int maxw) {
    if (tw(s) <= maxw) return s;
    static const std::string el = "\xE2\x80\xA6"; int w = tw(el);
    if (maxw <= w) return el;
    size_t e = s.size(); std::string o;
    for (;;) {
        if (e == 0) break;
        size_t q = e; do { q--; } while (q > 0 && ((unsigned char)s[q] & 0xC0) == 0x80);
        std::string ch = s.substr(q, e - q);
        if (w + tw(ch) > maxw) break;
        o = ch + o; w += tw(ch); e = q;
    }
    return el + o;
}

/* ---- t39: 제목 표시 도우미 (지시 #288) */
/* 끝의 [..] 또는 (..) 묶음(꼬리표)을 보존하며 줄인다: 「대마도전략물어… [원판 일본어]」. 꼬리표가 없거나 머리가 3자(48px) 미만이면 끝 … */
static std::string fit_title(const std::string & s, int maxw) {
    if (tw(s) <= maxw) return s;
    size_t n = s.size(); while (n && s[n - 1] == ' ') n--;
    if (n && (s[n - 1] == ']' || s[n - 1] == ')')) {
        char open = s[n - 1] == ']' ? '[' : '('; size_t p = s.rfind(open, n - 1);
        if (p != std::string::npos && p > 0) {
            std::string tag = s.substr(p, n - p), head = s.substr(0, p); while (!head.empty() && head.back() == ' ') head.pop_back();
            int room = maxw - tw(tag) - 8; if (room >= 48 && !head.empty()) return fit(head, room) + " " + tag;
        }
    }
    return fit(s, maxw);
}
/* 자동 단축: 끝의 ( … )·[ … ] 묶음을 모두 떼고, 끝의 「한글판」「한글패치」를 뗀다 */
static std::string auto_short(const std::string & t) {
    std::string s = t;
    for (int k = 0; k < 4; k++) {
        size_t n = s.size(); while (n && s[n - 1] == ' ') n--; s.resize(n);
        if (!n || (s[n - 1] != ']' && s[n - 1] != ')')) break;
        char open = s[n - 1] == ']' ? '[' : '('; size_t p = s.rfind(open, n - 1); if (p == std::string::npos || p == 0) break;
        { std::string in_ = s.substr(p + 1, n - p - 2); for (auto & c_ : in_) c_ = (char)tolower((unsigned char)c_); if (in_ == "demo") break; }	/* K-362: (Demo) 는 목록 줄임말에서도 남긴다 */
        s.resize(p);
    }
    for (int k = 0; k < 2; k++) {
        size_t n = s.size(); while (n && s[n - 1] == ' ') n--; s.resize(n);
        static const char * sf[] = { phr_("\xED\x95\x9C\xEA\xB8\x80\xED\x8C\x90"), phr_("\xED\x95\x9C\xEA\xB8\x80\xED\x8C\xA8\xEC\xB9\x98") };   /* 한글판 · 한글패치 */
        for (const char * x : sf) { size_t L = strlen(x); if (s.size() > L && s.compare(s.size() - L, L, x) == 0) { s.resize(s.size() - L); break; } }
    }
    size_t n = s.size(); while (n && s[n - 1] == ' ') n--; s.resize(n);
    return s.empty() ? t : s;
}
/* 새로 만드는 파일 이름용: 금지 문자·제어 문자 → _, 끝의 . 과 공백 제거, 예약 이름 뒤에 _, 최대 maxch 글자 */
static std::string safe_name(const std::string & in, int maxch = 48) {
    std::string o; int cnt = 0; const char * p = in.c_str();
    for (;;) {
        const char * q = p; uint32_t cp = u8next(q); if (!cp) break; std::string ch(p, q - p); p = q;
        if (cp < 0x20 || cp == '\\' || cp == '/' || cp == ':' || cp == '*' || cp == '?' || cp == '"' || cp == '<' || cp == '>' || cp == '|') ch = "_";
        if (cnt >= maxch) break; o += ch; cnt++;
    }
    while (!o.empty() && (o.back() == '.' || o.back() == ' ')) o.pop_back();
    while (!o.empty() && o[0] == ' ') o.erase(0, 1);
    if (o.empty()) o = "_";
    std::string u = o; for (auto & ch : u) ch = (char)toupper((unsigned char)ch);
    static const char * rs[] = { "CON", "PRN", "AUX", "NUL", "COM1", "COM2", "COM3", "COM4", "COM5", "COM6", "COM7", "COM8", "COM9", "LPT1", "LPT2", "LPT3", "LPT4", "LPT5", "LPT6", "LPT7", "LPT8", "LPT9" };
    size_t dot = u.find('.'); std::string stem = dot == std::string::npos ? u : u.substr(0, dot);
    for (const char * r : rs) if (stem == r) { o += "_"; break; }
    return o;
}

/* ---- 간이 축소 복사(최근접). src 는 0x00RRGGBB 배열 */
static void blit_scaled(Canvas & c, const uint32_t * src, int sw, int sh, int dx, int dy, int dw, int dh) {
    if (!src || sw <= 0 || sh <= 0) return;
    if (c.xf()) {   /* v076v: 논리 사각형 -> 실제 픽셀 사각형, 최근접 */
        const int X0 = c.PX(dx), Y0 = c.PY(dy), X1 = c.PX(dx + dw), Y1 = c.PY(dy + dh), DW = X1 - X0, DH = Y1 - Y0; if (DW <= 0 || DH <= 0) return;
        for (int Y = Y0; Y < Y1; Y++) { if ((unsigned)Y >= (unsigned)c.PH()) continue; const int sy = (int)((long long)(Y - Y0) * sh / DH); for (int X = X0; X < X1; X++) { if ((unsigned)X >= (unsigned)c.PW()) continue; const int sx = (int)((long long)(X - X0) * sw / DW); c.p[(size_t)Y * c.PW() + X] = src[(size_t)sy * sw + sx] & 0xFFFFFF; } }
        return;
    }
    for (int y = 0; y < dh; y++) { int sy = (int)((long long)y * sh / dh); for (int x = 0; x < dw; x++) { int sx = (int)((long long)x * sw / dw); c.set(dx + x, dy + y, src[(size_t)sy * sw + sx] & 0xFFFFFF); } }
}
/* #M3: 비율 유지로 칸(dw x dh) 안 가운데에 맞춘다. 남는 곳은 건드리지 않음(호출 쪽이 미리 검정으로 칠함) */
static void blit_fit(Canvas & c, const uint32_t * src, int sw, int sh, int dx, int dy, int dw, int dh) {
    if (!src || sw <= 0 || sh <= 0 || dw <= 0 || dh <= 0) return;
    int fw = dw, fh = (int)((long long)sh * dw / sw);
    if (fh > dh) { fh = dh; fw = (int)((long long)sw * dh / sh); }
    if (fw < 1 || fh < 1) return;
    blit_scaled(c, src, sw, sh, dx + (dw - fw) / 2, dy + (dh - fh) / 2, fw, fh);
}
/* 표본 그림(저장 캡처가 없을 때): 코드로 그린 PC-98풍 화면 한 장 */
static void sample_picture(Canvas & c, int dx, int dy, int dw, int dh, bool sq = false) {
    c.rect(dx, dy, dw, dh, 0x000077);
    for (int y = 0; y < dh; y += 8) c.rect(dx, dy + y, dw, 1, 0x0000FF);
    if (!sq) {
        c.rect(dx + dw / 8, dy + dh / 5, dw * 3 / 4, dh * 3 / 5, 0x005500);
        c.rect(dx + dw / 8 + 4, dy + dh / 5 + 4, dw * 3 / 4 - 8, dh * 3 / 5 - 8, K);
    } else {
        const int ix = dx + dw / 10, iw = dw * 4 / 5;
        c.rect(ix, dy + dh / 5, iw, dh * 3 / 5, 0x005500);
        c.rect(ix + 4, dy + dh / 5 + 4, iw - 8, dh * 3 / 5 - 8, K);
    }
    text(c, dx + dw / 2 - 28, dy + dh / 2 - 8, "SAMPLE", WH, K);
}

} /* namespace ov */
