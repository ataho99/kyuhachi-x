#pragma once
/* kh_tsimple.h -- K-420: simple touch layout (the default). At most three buttons and one menu button on screen;
 * the rest of the screen is one surface: a trackpad or an analog stick that appears under the finger.
 * Pure state, geometry and the position file only; the host (app/tsimple_host.h) sends the keys and forwards
 * trackpad fingers. The older layouts stay in kh_tlay.h for people who arranged their own. */
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>
#include <mutex>
namespace ts3 {
enum { N_BTN = 4 };                                    /* 0 = menu, 1..3 = buttons */
enum { AREA_AUTO = 0, AREA_PAD, AREA_STICK };
enum { TI_MENU = 0, TI_SAVE, TI_LOAD, TI_FAST, TI_KEYS, TI_AREA, TI_MOVE, TI_N };   /* tiles under the menu button */
enum { TE_DONE = 0, TE_RESET, TE_COUNT, TE_NUM, TE_N };                                     /* tiles while moving buttons */
struct Rect { int x, y, w, h; };
struct Pt { int x, y; };
struct Geo {
    int dw, dh, gx, gy, gw, gh; float mm;              /* window, picture, pixels per millimetre */
    int split;                                         /* 1 = controls below the picture */
    int d[N_BTN]; Pt c[N_BTN]; bool on[N_BTN]; int R;  /* diameters, centres, shown, stick radius */
    int nt; Rect t[TI_N];                              /* open tiles */
    int u, k;                                          /* one line width and one text scale for everything drawn */
};
struct Rec { std::string id; int w, h, n, area; int x[N_BTN], y[N_BTN]; bool pos; int num; };   /* num 1 = the stick sends the number pad, whatever the pad is set to */   /* id "*" = games without their own; x,y in 1/1000 */
static std::vector<Rec> g_rec; static bool g_loaded = false; static std::string g_file;
static int g_show = 0, g_open = 0, g_edit = 0, g_top = 0; static unsigned g_open_t = 0, g_ask = 0;
static unsigned g_mask = 0;                            /* pressed buttons */
static int g_stk_on = 0, g_sx = 0, g_sy = 0, g_kx = 0, g_ky = 0; static unsigned g_dirs = 0;   /* bit 0 L 1 R 2 U 3 D */

static inline int iabs(int a) { return a < 0 ? -a : a; }
static inline int clampi(int v, int a, int b) { return v < a ? a : v > b ? b : v; }
static inline bool in_r(const Rect & r, int x, int y) { return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h; }

/* ---- file: one line per game and window size, id last (it may hold spaces) */
static void load(void) {
    g_loaded = true; g_rec.clear(); FILE * f = fopen(g_file.c_str(), "rb"); if (!f) return;
    char b[1024];
    while (fgets(b, sizeof b, f)) {
        Rec r; int k = 0, pos = 0;
        if (sscanf(b, "T %dx%d %d %d %d %d,%d %d,%d %d,%d %d,%d %n", &r.w, &r.h, &r.n, &r.area, &pos, &r.x[0], &r.y[0], &r.x[1], &r.y[1], &r.x[2], &r.y[2], &r.x[3], &r.y[3], &k) != 13 || k <= 0) continue;
        r.id = b + k; while (!r.id.empty() && (r.id.back() == '\n' || r.id.back() == '\r')) r.id.pop_back();
        r.pos = pos != 0; r.n = clampi(r.n, 1, 3); r.num = r.area >= 10 ? 1 : 0; r.area = clampi(r.area % 10, 0, 2); if (!r.id.empty()) g_rec.push_back(r);
    }
    fclose(f);
}
static bool save(void) {
    const std::string t = g_file + ".new"; FILE * f = fopen(t.c_str(), "wb"); if (!f) return false; bool ok = true;
    for (auto & r : g_rec) ok = fprintf(f, "T %dx%d %d %d %d %d,%d %d,%d %d,%d %d,%d %s\n", r.w, r.h, r.n, r.area + 10 * r.num, r.pos ? 1 : 0, r.x[0], r.y[0], r.x[1], r.y[1], r.x[2], r.y[2], r.x[3], r.y[3], r.id.c_str()) > 0 && ok;
    ok = fclose(f) == 0 && ok; if (!ok) { remove(t.c_str()); return false; }
#ifdef _WIN32
    remove(g_file.c_str());
#endif
    return rename(t.c_str(), g_file.c_str()) == 0;
}
static Rec * find(const std::string & id, int w, int h) { for (auto & r : g_rec) if (r.w == w && r.h == h && r.id == id) return &r; return 0; }
static Rec get(const std::string & id, int w, int h) {   /* this game's, else the last arrangement made in any game, else built-in */
    Rec * p = find(id, w, h); Rec r; if (p) return *p;
    r.id = id; r.w = w; r.h = h; r.n = 3; r.area = AREA_AUTO; r.pos = false; r.num = 0; for (int i = 0; i < N_BTN; i++) r.x[i] = r.y[i] = 0;
    if ((p = find("*", w, h)) != 0) { r.pos = p->pos; for (int i = 0; i < N_BTN; i++) { r.x[i] = p->x[i]; r.y[i] = p->y[i]; } }
    return r;
}
static void put(const Rec & r, bool all) {
    Rec * p = find(r.id, r.w, r.h); if (p) *p = r; else g_rec.push_back(r);
    if (all) { Rec c = r; c.id = "*"; c.area = AREA_AUTO; c.n = 3; c.num = 0; p = find("*", r.w, r.h); if (p) *p = c; else g_rec.push_back(c); }
    save();
}

/* ---- geometry. ratio = height of the picture for a width of 1 */
static bool wants_split(int dw, int dh, double ratio, float mm) { return (double)dh - (double)dw * ratio >= 50.0 * mm; }
static void tiles(Geo & g, int n, int w, int h, int top) {
    const int gap = 4 * g.k; int per = n;
    while (per > 1 && per * (w + gap) + gap > g.dw) per--;
    if (per < n && per > (n + 1) / 2) per = (n + 1) / 2;
    g.nt = n;
    for (int i = 0; i < n; i++) { const int row = i / per, in = row == (n - 1) / per ? n - row * per : per; const int x0 = (g.dw - in * w - (in - 1) * gap) / 2; g.t[i] = Rect{ x0 + (i % per) * (w + gap), top + row * (h + gap), w, h }; }
}
/* K-422: the open row is one window cut into cells, each as wide as its icon and words. g_tw = the words, in dots (host) */
static int g_tw[TI_N] = { 32, 32, 64, 32, 32, 80, 48 };
static int icon_w(int i, int & off) { static const int O[TI_N + 1] = { 13, 13, 13, 13, 5, 7, 10, 11 }, W[TI_N + 1] = { 14, 14, 14, 15, 28, 26, 20, 19 }; off = O[i]; return W[i]; }
static void row(Geo & g, int top, int mar) {
    const int avail = g.dw / g.k - 2 * mar, h = 32; int need[TI_N], all = 0, o; for (int i = 0; i < TI_N; i++) { need[i] = icon_w(i, o) + 5 + g_tw[i] + 12; all += need[i]; } if (all > avail && all - 6 * TI_N <= avail) for (int i = 0; i < TI_N; i++) { need[i] -= 6; all -= 6; }   /* a little tighter before a second line */
    const int per = all <= avail ? TI_N : (TI_N + 1) / 2; g.nt = TI_N; int widest = 0; for (int a = 0; a < TI_N; a += per) { int s = 0; for (int i = a; i < a + per && i < TI_N; i++) s += need[i]; if (s > widest) widest = s; }
    const int wide = per == TI_N ? (avail < all + 16 * TI_N ? avail : all + 16 * TI_N) : widest > avail ? g.dw / g.k - 2 : widest + 16 * per < avail ? widest + 16 * per : avail;
    for (int a = 0, r = 0; a < TI_N; a += per, r++) { const int b = a + per < TI_N ? a + per : (int)TI_N; int s = 0, x = 0; for (int i = a; i < b; i++) s += need[i]; const int more = wide - s, x0 = per == TI_N ? mar : (g.dw / g.k - wide) / 2;
        for (int i = a; i < b; i++) { const int w = i == b - 1 ? wide - x : need[i] + (more > 0 ? more / (b - a) : more * need[i] / s); g.t[i] = Rect{ (x0 + x) * g.k, top + r * h * g.k, w * g.k, h * g.k }; x += w; } } }
static void layout(Geo & g, const Rec & r, int nbtn, int size_pct, bool keys_up) {
    const int sh = g.dw < g.dh ? g.dw : g.dh; const float mm = g.mm;
    const int below = g.dh - (g.gy + g.gh), side = g.dw - (g.gx + g.gw); g.split = below >= (int)(49 * mm) ? 1 : 0;
    int D = (int)((g.split ? 12.0f : 10.5f) * mm * size_pct / 100.0f), M;
    D = clampi(D, sh * 9 / 100, sh * 24 / 100); M = D;   /* the menu button is one of them */
    g.k = clampi((D + 26) / 54, 1, 9); D = D / g.k * g.k; if (D < 54 * g.k) D = 54 * g.k; M = D; g.u = g.k;   /* k = window pixels per dot; never under 54 dots, so three Hangul fit with room */
    const int m = (int)(3 * mm); g.R = clampi((int)(9.0f * mm), sh * 8 / 100, sh * 22 / 100);
    g.R = g.R / g.k * g.k; g.d[0] = M; for (int i = 1; i < N_BTN; i++) g.d[i] = D;
    if (g.split) {                                       /* controls under the picture */
        const int y0 = g.gy + g.gh; g.c[0] = Pt{ g.dw / 2, y0 + m + M / 2 };
        g.c[1] = Pt{ g.dw - m - D / 2, y0 + below * 34 / 100 }; g.c[2] = Pt{ g.c[1].x - D * 45 / 100, g.c[1].y + D * 120 / 100 }; g.c[3] = Pt{ g.c[2].x - D * 105 / 100, g.c[2].y + D * 80 / 100 };
    } else if (below >= D + m && side < D) {             /* a strip below, none beside: one row */
        const int y = g.gy + g.gh + below / 2; g.c[0] = Pt{ m + M / 2, y };
        for (int i = 1; i < N_BTN; i++) g.c[i] = Pt{ g.dw - m - D / 2 - (nbtn - i) * (D + m), y };
    } else {                                             /* over the picture, beside it first */
        const int cx = side > D + 2 * m ? g.dw - side / 2 : g.dw - m - D / 2, pitch = D + (int)(2.5f * mm); const int y1 = g.dh * 60 / 100 - (nbtn - 1) * pitch / 2;
        g.c[0] = Pt{ g.gx > M + 2 * m ? g.gx / 2 : m + M / 2, m + M / 2 };
        for (int i = 1; i < N_BTN; i++) g.c[i] = Pt{ cx, y1 + (i - 1) * pitch };
    }
    if (r.pos) for (int i = 0; i < N_BTN; i++) g.c[i] = Pt{ (int)((long long)r.x[i] * g.dw / 1000), (int)((long long)r.y[i] * g.dh / 1000) };
    for (int i = 0; i < N_BTN; i++) { g.c[i].x = clampi(g.c[i].x, g.d[i] / 2 + 2, g.dw - g.d[i] / 2 - 2); g.c[i].y = clampi(g.c[i].y, g.d[i] / 2 + 2, g.dh - g.d[i] / 2 - 2); g.on[i] = i == 0 || (i <= nbtn && !keys_up && !g_open); }
    g.nt = 0; const int top = g.split ? g.c[0].y + D / 2 + m : (int)(2 * mm); if (g_edit) tiles(g, TE_N, 112 * g.k, 32 * g.k, g.split ? g.gy + 3 * g.k : top);   /* over the picture, off the buttons */
    else if (g_open) row(g, g.split ? top : m, m / g.k);
}
static int hit(const Geo & g, int x, int y) {            /* nearest button whose enlarged circle holds the point */
    int best = -1; double bd = 1e18;
    for (int i = 0; i < N_BTN; i++) if (g.on[i]) { const double dx = x - g.c[i].x, dy = y - g.c[i].y, d2 = dx * dx + dy * dy, r = g.d[i] * 0.62; if (d2 <= r * r && d2 < bd) { bd = d2; best = i; } }
    return best;
}
static int hit_tile(const Geo & g, int x, int y) { for (int i = 0; i < g.nt; i++) if (in_r(g.t[i], x, y)) return i;
    if (g_open && !g_edit) for (int i = 0; i < g.nt; i++) { Rect r = g.t[i]; r.y -= 10 * g.k; r.h += 20 * g.k; if (in_r(r, x, y)) return i; }   /* the row is low so that little is covered; a finger may land just beside it */
    return -1; }
static unsigned stick_dirs(int dx, int dy, int R) {      /* eight ways, each 45 degrees wide */
    const double d2 = (double)dx * dx + (double)dy * dy, t = R * 0.30; if (d2 < t * t) return 0;
    const double ax = iabs(dx), ay = iabs(dy); unsigned m = 0;
    if (ax > ay * 0.4142) m |= dx < 0 ? 1u : 2u; if (ay > ax * 0.4142) m |= dy < 0 ? 4u : 8u; return m;
}
static void stick_move(int x, int y, int R) {            /* the base follows a finger that goes past the edge, so turning back is quick */
    int dx = x - g_sx, dy = y - g_sy; const double d2 = (double)dx * dx + (double)dy * dy;
    if (d2 > (double)R * R) { double l = 1; while (l * l < d2) l *= 1.01; g_sx = x - (int)(dx * R / l); g_sy = y - (int)(dy * R / l); }
    g_kx = x; g_ky = y;
}

static Rect panel(const Geo & g) {                       /* dark sheet behind the open tiles */
    int x0 = 1 << 30, y0 = 1 << 30, x1 = 0, y1 = 0; const int m = g.k; for (int i = 0; i < g.nt; i++) { const Rect & r = g.t[i]; if (r.x < x0) x0 = r.x; if (r.y < y0) y0 = r.y; if (r.x + r.w > x1) x1 = r.x + r.w; if (r.y + r.h > y1) y1 = r.y + r.h; }
    return Rect{ x0 - m, y0 - m, x1 - x0 + 2 * m, y1 - y0 + 2 * m };
}

/* ---- what the GL thread draws: a list of sprites, copied under a lock */
enum { SP_BTN = 0, SP_BASE, SP_KNOB, SP_TILE, SP_PILL, SP_NOTE, SP_PANEL };
struct Item { int kind, x, y, w, h, on, icon, alpha, u, k; unsigned col; int sty; char txt[80]; };
struct Frame { int n; Item it[20]; Frame() : n(0) { } };
static Frame g_frame; static std::mutex g_fm;
static int g_u = 1, g_k = 1, g_isty = 0; static unsigned g_icol = 0;   /* colour and style are part of what a kept picture is found by */
static void add(Frame & f, int kind, int x, int y, int w, int h, int on, int icon, int alpha, const char * txt) {
    if (f.n >= 20) return; Item & i = f.it[f.n++]; memset(&i, 0, sizeof i); i.kind = kind; i.x = x; i.y = y; i.w = w; i.h = h; i.on = on; i.icon = icon; i.alpha = alpha; i.u = g_u; i.k = g_k; i.col = g_icol; i.sty = g_isty; snprintf(i.txt, sizeof i.txt, "%s", txt ? txt : "");
}
}   /* namespace ts3 */
