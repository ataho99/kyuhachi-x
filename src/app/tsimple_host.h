#pragma once
/* tsimple_host.h -- K-420: glue for the simple touch layout (input/kh_tsimple.h). Included by kbd_event.h.
 * Buttons 1, 2, 3 send whatever the real pad's confirm, cancel and START send, so one assignment serves both;
 * in a mouse game with the trackpad they are the left and right mouse buttons. */
static bool gh_tpad_finger(const SDL_Event & e); static bool gh_abs_finger(const SDL_Event & e);
static bool g_ts_force = getenv("KH_TSFORCE") != NULL;    /* test only: no touch screen needed, the left mouse button is a finger */
static bool gh_ts_old_moved(void) {                      /* did this person arrange the older layout? then keep it */
    std::string cp = std::string(gApp.cfgpath); size_t k = cp.find_last_of("/\\"); FILE * f = fopen(((k == std::string::npos ? std::string() : cp.substr(0, k + 1)) + "touchlay.ini").c_str(), "r"); if (!f) return false;
    char b[200]; bool mv = false; while (fgets(b, sizeof b, f)) { int w, h, m, s, x, y; if (b[0] == 'X' || (b[0] == 'H' && sscanf(b, "H %dx%d %d %d", &w, &h, &m, &s) == 4 && s) || (sscanf(b, "L %dx%d %d %d %d %d", &w, &h, &m, &s, &x, &y) == 6 && (x || y))) mv = true; }
    fclose(f); return mv;
}
static bool gh_ts_on(void) {
    int & v = gApp.ui_.g.touchui;
    if (v < 0) { v = gh_ts_old_moved() ? 1 : 0; gh_log("TS touchui unset -> %d (%s)", v, v ? "own older layout kept" : "simple"); }
    return v == 0;
}
static ts3::Rec g_ts_rec; static bool g_ts_have = false;
struct TsPtr { bool act; long long id; int kind, key, ox, oy, mv; };   /* 0 button 1 stick 2 trackpad 3 tile 4 moving a button 5 nothing */
static TsPtr g_ts_p[8]; struct TsBind { int kind; int pb; };           /* 0 none 1 left 2 right 3 pad button */
static TsBind g_ts_sent[ts3::N_BTN]; static bool g_ts_used = false;
static float gh_ts_mm(int dw, int dh) {                  /* pixels per millimetre; an implausible answer = a 6.1 inch phone */
    static int lw = 0, lh = 0; static float v = 0; if (v > 0 && lw == dw && lh == dh) return v; lw = dw; lh = dh;
    float d = 0, x = 0, y = 0; const int sh = dw < dh ? dw : dh; const int di = gApp.win ? SDL_GetWindowDisplayIndex(gApp.win) : 0;
    bool ok = SDL_GetDisplayDPI(di < 0 ? 0 : di, &d, &x, &y) == 0 && x > 1; v = ok ? x / 25.4f : 0;
    if (!ok || sh / v < 40 || sh / v > 260) v = sh / 65.0f;
    if (g_ts_force && atof(getenv("KH_TSFORCE")) > 1) v = (float)atof(getenv("KH_TSFORCE"));   /* test only: pixels per millimetre */
    gh_log("TS mm %dx%d dpi=%.0f/%.0f/%.0f -> %.2f px/mm short=%.0fmm", dw, dh, (double)d, (double)x, (double)y, (double)v, (double)(sh / v)); return v;
}
/* Does this game read the mouse? "mouse=required" is what every game without an entry of its own gets, so it says nothing.
 * The bus mouse is read at port 7FD9h: count those reads. Steady reading for three seconds = a mouse game. */
#include "inout.h"
static unsigned g_ts_mrd = 0; static IO_ReadHandler * g_ts_mprev = NULL; static bool g_ts_mouse = false;
static Bitu gh_ts_mread(Bitu port, Bitu iolen) { g_ts_mrd++; return g_ts_mprev(port, iolen); }
static void gh_ts_mouse_tick(void) {
    static int game = -1; static unsigned t0 = 0, last = 0; static int run = 0; static bool opt = false; const unsigned now = SDL_GetTicks();
    static bool hint = false;   /* K-422: the line about the trackpad waits for a longer note to finish */
    if (hint && !(gApp.osd_until && now < gApp.osd_until)) { hint = false; if (g_ts_mouse && ts3::g_show && gApp.boot_tick && !gApp.menu_open) gh_osd(T("마우스를 쓰는 게임입니다. 화면 전체가 트랙패드가 됩니다"), 3000); }
    if (!gApp.boot_tick) { game = -1; hint = false; return; }
    if (game != gApp.cur_game) { game = gApp.cur_game; g_ts_mouse = false; run = 0; t0 = now; last = g_ts_mrd;
        auto m = gApp.prof_.kv.find("mouse"), d = gApp.prof_.kv.find("mouse_src"); const bool own = m != gApp.prof_.kv.end() && d == gApp.prof_.kv.end() && !gApp.ui_.games.empty() && gApp.cur_game >= 0 && gApp.cur_game < (int)gApp.ui_.games.size() && !gApp.ui_.games[(size_t)gApp.cur_game].autoreg;
        opt = m != gApp.prof_.kv.end() && m->second == "optional"; if (m != gApp.prof_.kv.end() && ((own && m->second == "required") || m->second == "pointer")) { g_ts_mouse = true; gh_log("TS mouse: the game's own entry says %s", m->second.c_str()); } }
    if (g_ts_mouse || opt || gApp.menu_open) { t0 = now; last = g_ts_mrd; return; }
    IO_ReadHandler *& h = io_readhandlers[0][0x7FD9]; if (h && h != gh_ts_mread) { g_ts_mprev = h; h = gh_ts_mread; }   /* the core puts its own back at the first access; taken again here */
    if (now - t0 < 1000) return; const unsigned n = g_ts_mrd - last; t0 = now; last = g_ts_mrd; run = n >= 12 ? run + 1 : 0;
    if (run >= 3) { for (auto & p : g_ts_p) if (p.act) return; g_ts_mouse = true; gh_log("TS mouse: %u reads in the last second, the surface becomes a trackpad", n); if (g_ts_rec.area == ts3::AREA_AUTO && ts3::g_show) hint = true; }
}
static int gh_ts_area(void) { return g_ts_rec.area != ts3::AREA_AUTO ? g_ts_rec.area : gApp.mouse_game && g_ts_mouse ? ts3::AREA_PAD : ts3::AREA_STICK; }
static int gh_ts_max(void) { return gApp.mouse_game && gh_ts_area() == ts3::AREA_PAD ? 2 : 3; }   /* a mouse has two buttons */
static TsBind gh_ts_bind(int i) {
    if (gApp.mouse_game && gh_ts_area() == ts3::AREA_PAD) return TsBind{ i == 1 ? 1 : i == 2 ? 2 : 0, 0 };
    const int pb = i == 1 ? (kh_western ? PB_SOUTH : PB_EAST) : i == 2 ? (kh_western ? PB_EAST : PB_SOUTH) : PB_START;
    if (kh_padmouse && i < 3) return TsBind{ i, 0 };
    const GPadBind & b = kh_pb[pb]; return b.type == PBT_ML ? TsBind{ 1, 0 } : b.type == PBT_MR ? TsBind{ 2, 0 } : b.type == PBT_NONE ? TsBind{ 0, 0 } : TsBind{ 3, pb };
}
static std::string gh_ts_label(int i) {
    const TsBind t = gh_ts_bind(i); if (t.kind == 1) return T("왼쪽"); if (t.kind == 2) return T("오른쪽"); if (t.kind == 0) return "";
    const GPadBind & b = kh_pb[t.pb]; if (b.type == PBT_FN) return b.fn == FN_BOOST_HOLD || b.fn == FN_BOOST_TOG ? T("빨리") : b.fn == FN_MENU ? T("메뉴") : "FN";
    if (b.key == KBD_space) return "SPACE"; if (b.key == KBD_enter) return "ENTER"; if (b.key == KBD_esc) return "ESC";
    for (int k = 0; k < kbt::g_nkeys; k++) if (kbov::kbd_of(k) == (int)b.key) return kbt::dosname(kbt::g_keys[k].label);
    return std::to_string(i);
}
static void gh_ts_send(int i, bool d) {
    if (i < 1 || i >= ts3::N_BTN) return; if (d) g_ts_sent[i] = gh_ts_bind(i); const TsBind b = g_ts_sent[i];
    if (d) ts3::g_mask |= 1u << i; else ts3::g_mask &= ~(1u << i);
    gh_log("TS button %d %s kind=%d pb=%d", i, d ? "down" : "up", b.kind, b.pb);
    if (b.kind == 1 || b.kind == 2) kh_vmouse_button(b.kind - 1, d); else if (b.kind == 3) kh_bind_fire(b.pb, d, "TOUCH");
}
static void gh_ts_dirs(unsigned m) {
    static const int PB[4] = { PB_DLEFT, PB_DRIGHT, PB_DUP, PB_DDOWN }; static const KBD_KEYS NP[4] = { KBD_kp4, KBD_kp6, KBD_kp8, KBD_kp2 }; const unsigned o = ts3::g_dirs; ts3::g_dirs = m;
    for (int i = 0; i < 4; i++) if (((o ^ m) >> i) & 1u) { const bool d = ((m >> i) & 1u) != 0; if (g_ts_rec.num) kh_key(NP[i], d, "TOUCH STICK NUM"); else kh_bind_fire(PB[i], d, "TOUCH STICK"); }
}
static void gh_ts_drop(TsPtr & p) {
    if (p.kind == 0 && p.key > 0) gh_ts_send(p.key, false); else if (p.kind == 1) { gh_ts_dirs(0); ts3::g_stk_on = 0; }
    p.act = false;
}
static void gh_ts_release(void) {
    for (auto & p : g_ts_p) if (p.act) { if (p.kind == 2) { SDL_Event u; SDL_zero(u); u.type = SDL_FINGERUP; u.tfinger.fingerId = (SDL_FingerID)p.id; u.tfinger.x = u.tfinger.y = -1; gh_tpad_finger(u); } gh_ts_drop(p); }
}
static bool gh_ts_update(ts3::Geo & g, int & ww, int & wh) {
    const bool run = !gApp.headless && gApp.win && gApp.use_gl && gApp.boot_tick, simple = run && gh_ts_on() && (g_ts_force || SDL_GetNumTouchDevices() > 0);
    bool ok = simple && !gApp.menu_open && !(gApp.loading && !gApp.noload); kbov::g_row_off = simple; int dw = 0, dh = 0;
    if (simple) { SDL_GL_GetDrawableSize(gApp.win, &dw, &dh); if (dw > 0 && dh > 0) ts3::g_top = ts3::wants_split(dw, dh, gh_fit_eff() == FIT_1610 ? 0.625 : 0.75, gh_ts_mm(dw, dh)) ? 1 : 0; } else ts3::g_top = 0;
    if (ok && !ts3::g_edit && !g_ts_force) { for (auto & p : g_ts_p) if (p.act) kbov::g_topctl_flash = SDL_GetTicks() + 3000u; if (!kbov::topctl_on()) ok = false; }
    if (ok) ok = gh_kb_geom(ww, wh, g.dw, g.dh, g.gx, g.gy, g.gw, g.gh);
    g_osd_low = ok && ts3::g_show;
    if (ok) {
        if (!ts3::g_loaded) { std::string cp = std::string(gApp.cfgpath); size_t k = cp.find_last_of("/\\"); ts3::g_file = (k == std::string::npos ? std::string() : cp.substr(0, k + 1)) + "touchbtn.ini"; ts3::load(); }
        const int gi = gApp.cur_game; const std::string id = gi >= 0 && gi < (int)gApp.ui_.games.size() ? gApp.ui_.games[gi].id : std::string("*");
        if (!g_ts_have || g_ts_rec.id != id || g_ts_rec.w != g.dw || g_ts_rec.h != g.dh) { gh_ts_release(); g_ts_rec = ts3::get(id, g.dw, g.dh); g_ts_have = true; g_ts_used = false; }
        g.mm = gh_ts_mm(g.dw, g.dh); static const int SZ[4] = { 80, 100, 125, 150 }; int n = g_ts_rec.n; if (gApp.mouse_game && gh_ts_area() == ts3::AREA_PAD && n > 2) n = 2;
        if (!gApp.ui_.g.touchbar && !ts3::g_edit) n = 0;                      /* touch keys switched off: the menu button alone stays */
        { const char * w[ts3::TI_N] = { T("메뉴"), T("저장"), T("불러오기"), T("빨리"), T("자판"), T("ts_topad"), T("옮기기") }; for (int i = 0; i < ts3::TI_N; i++) ts3::g_tw[i] = ov::tw(w[i]); ts3::g_tw[ts3::TI_LOAD] = std::max(ts3::g_tw[ts3::TI_LOAD], ov::tw(T("한 번 더"))); ts3::g_tw[ts3::TI_AREA] = std::max(ts3::g_tw[ts3::TI_AREA], ov::tw(T("ts_tostick"))); }
        const int sz = kbov::g_ov_size; ts3::layout(g, g_ts_rec, n, SZ[sz < 0 ? 0 : sz > 3 ? 3 : sz], kbov::g_vis);
        for (int i = 1; i < ts3::N_BTN; i++) if (g.on[i] && gh_ts_bind(i).kind == 0) g.on[i] = false;
        if (!kbov::g_ov_on && !ts3::g_open) g.on[0] = false;                  /* K-422: the overlay buttons are switched off: 0.8.2 showed none of them then */
        if (ts3::g_edit) g.on[0] = true;
    }
    if (!ok) { gh_ts_release(); ts3::g_open = 0; ts3::g_edit = 0; }
    static int lk = -1; const int key = ok ? g.dw * 31 + g.dh * 7 + g.split * 3 + gh_ts_area() : 0;
    if (key != lk) { lk = key; if (ok) gh_log("TS geo %dx%d pic=%d,%d %dx%d split=%d area=%d d=%d/%d menu=(%d,%d) b1=(%d,%d) b2=(%d,%d) b3=(%d,%d)", g.dw, g.dh, g.gx, g.gy, g.gw, g.gh, g.split, gh_ts_area(), g.d[0], g.d[1], g.c[0].x, g.c[0].y, g.c[1].x, g.c[1].y, g.c[2].x, g.c[2].y, g.c[3].x, g.c[3].y); else gh_log("TS hidden"); }
    if (ok && !gApp.menu_open && gh_ts_area() == ts3::AREA_STICK && gApp.ui_.g.touchbar && !ts3::find("!keys", 0, 0)) {   /* once ever: what the letters on the buttons are */
        static unsigned at = 0; const unsigned nw = SDL_GetTicks(); if (!at) at = nw; else if (nw - at > 4000) { ts3::Rec h; h.id = "!keys"; h.w = h.h = 0; h.n = 1; h.area = 0; h.num = 0; h.pos = false; for (int i = 0; i < ts3::N_BTN; i++) h.x[i] = h.y[i] = 0; ts3::g_rec.push_back(h); ts3::save(); gh_osd(T("ts_keyhint"), 7000); } }
    ts3::g_show = ok ? 1 : 0; return ok;
}
static void gh_ts_frame(const ts3::Geo & g, bool ok) {
    ts3::Frame f; static ts3::Frame last; g_fps_cover = ok && !g.split && (ts3::g_open || ts3::g_edit);
    if (ok) {
        ts3::g_u = g.u; ts3::g_k = g.k; ts3::g_icol = ovs::BTN.edge ^ ovs::BTN.face; ts3::g_isty = ovs::g_style;
        static const int AL[4] = { 170, 255, 255, 255 }; const int av = kbov::g_ov_alpha, al = ts3::g_edit || g.split ? 255 : AL[av < 0 ? 0 : av > 3 ? 3 : av];
        const bool stick = gh_ts_area() == ts3::AREA_STICK && gApp.ui_.g.touchbar;
        if (stick && ts3::g_stk_on) {
            const int R = g.R, K = R * 46 / 100 / g.k * g.k; ts3::add(f, ts3::SP_BASE, ts3::g_sx - R, ts3::g_sy - R, 2 * R + g.k, 2 * R + g.k, 0, -1, 255, "");
            ts3::add(f, ts3::SP_KNOB, ts3::g_kx - K, ts3::g_ky - K, 2 * K + g.k, 2 * K + g.k, 0, -1, 255, "");
        } else if (stick && !g_ts_used && !ts3::g_edit && !kbov::g_vis) {      /* until the first touch: where a stick can appear */
            const int R = g.R, cx = g.split ? g.dw * 26 / 100 : R + (int)(1.5f * g.mm), cy = g.split ? g.gy + g.gh + (g.dh - g.gy - g.gh) * 60 / 100 : g.dh * 66 / 100; ts3::add(f, ts3::SP_BASE, cx - R, cy - R, 2 * R + g.k, 2 * R + g.k, 0, -1, 150, "");
        }
        for (int i = 0; i < ts3::N_BTN; i++) if (g.on[i] && !(i == 0 && ts3::g_open && !g.split)) {   /* the open row lies over this button: its lit edge stuck out below */
            const int w = g.d[i]; const bool x = i == 0 && kbov::g_vis;
            ts3::add(f, ts3::SP_BTN, g.c[i].x - w / 2, g.c[i].y - w / 2, w, w, i == 0 ? (ts3::g_open || (ts3::g_mask & 1u) ? 1 : 0) : ((ts3::g_mask >> i) & 1u) ? 1 : 0, i == 0 ? (x ? (int)ts3::TI_KEYS : (int)ts3::TI_MENU) : -1, al, i ? gh_ts_label(i).c_str() : "");
        }
        if (ts3::g_edit) {
            const std::string t[ts3::TE_N] = { T("다 됨"), T("처음 자리로"), std::string(T("단추 수")) + " " + std::to_string(std::min(g_ts_rec.n, gh_ts_max())), g_ts_rec.num ? T("스틱: 숫자판") : T("스틱: 방향키") };
            for (int i = 0; i < g.nt; i++) ts3::add(f, ts3::SP_PILL, g.t[i].x, g.t[i].y, g.t[i].w, g.t[i].h, i == ts3::TE_NUM && g_ts_rec.num ? 1 : 0, -1, 255, t[i].c_str());
            const int nw = std::min(g.dw / g.k, ov::tw(T("단추를 끌어서 옮기세요")) + 24) * g.k, nh = g.t[0].h, ny = g.t[g.nt - 1].y + g.t[g.nt - 1].h + (int)(1.5f * g.mm); ts3::add(f, ts3::SP_NOTE, (g.dw - nw) / 2, ny, nw, nh, 0, -1, 255, T("단추를 끌어서 옮기세요"));
        } else if (ts3::g_open) {
            const bool st = gh_ts_area() == ts3::AREA_STICK, ask = ts3::g_ask && (int)(SDL_GetTicks() - ts3::g_ask) < 4000;
            const char * t[ts3::TI_N] = { T("메뉴"), T("저장"), ask ? T("한 번 더") : T("불러오기"), T("빨리"), T("자판"), st ? T("ts_topad") : T("ts_tostick"), T("옮기기") };
            const ts3::Rect b = ts3::panel(g); ts3::add(f, ts3::SP_PANEL, b.x, b.y, b.w, b.h, 0, -1, 255, "");
            for (int i = 0; i < g.nt; i++) ts3::add(f, ts3::SP_TILE, g.t[i].x, g.t[i].y, g.t[i].w, g.t[i].h, ((i == ts3::TI_FAST && gApp.boost_on) || (i == ts3::TI_LOAD && ask) || (i == ts3::TI_KEYS && kbov::g_vis) ? 1 : 0) | (i > 0 && g.t[i].y == g.t[i - 1].y ? 2 : 0) | (g.t[i].y != g.t[0].y ? 4 : 0), i == ts3::TI_AREA && !st ? (int)ts3::TI_N : i, 255, t[i]);
        }
    }
    if (f.n == last.n && !memcmp(f.it, last.it, sizeof(ts3::Item) * f.n)) return; last = f; std::lock_guard<std::mutex> lk(ts3::g_fm); ts3::g_frame = f;
}
static void gh_ts_tile(int i) {
    const unsigned now = SDL_GetTicks(); gh_log("TS tile %d edit=%d", i, ts3::g_edit);
    if (ts3::g_edit) {
        if (i == ts3::TE_DONE) { ts3::g_edit = 0; gh_osd(T("단추 자리를 기억했습니다"), 1500); }
        else if (i == ts3::TE_RESET) { g_ts_rec.pos = false; g_ts_rec.n = 3; ts3::put(g_ts_rec, true); }
        else if (i == ts3::TE_COUNT) { { const int mx = gh_ts_max(), now_n = std::min(g_ts_rec.n, mx); g_ts_rec.n = now_n <= 1 ? mx : now_n - 1; } ts3::put(g_ts_rec, false); }
        else if (i == ts3::TE_NUM) { gh_ts_dirs(0); g_ts_rec.num = g_ts_rec.num ? 0 : 1; ts3::put(g_ts_rec, false); gh_osd(g_ts_rec.num ? T("스틱이 숫자판(8 4 6 2)을 누릅니다") : T("스틱이 방향키를 누릅니다"), 2500); }
        return;
    }
    ts3::g_open_t = now;
    if (i == ts3::TI_LOAD) { if (!(ts3::g_ask && (int)(now - ts3::g_ask) < 4000)) { ts3::g_ask = now ? now : 1; return; } }   /* loading throws away the present: two taps */
    ts3::g_ask = 0; ts3::g_open = 0;
    switch (i) {
    case ts3::TI_MENU: gh_ov_act(1); break;
    case ts3::TI_SAVE: gh_ov_act(2); break;
    case ts3::TI_LOAD: gh_ov_act(3); break;
    case ts3::TI_FAST: gh_ov_act(4); break;
    case ts3::TI_KEYS: gh_kb_toggle(); break;
    case ts3::TI_AREA: g_ts_rec.area = gh_ts_area() == ts3::AREA_STICK ? ts3::AREA_PAD : ts3::AREA_STICK; ts3::put(g_ts_rec, false); g_ts_used = false; gh_osd(g_ts_rec.area == ts3::AREA_PAD ? T("화면 전체가 트랙패드입니다") : T("화면 어디든 누르면 스틱이 나옵니다"), 1800); break;
    case ts3::TI_MOVE: ts3::g_edit = 1; break;
    default: break;
    }
}
static bool gh_ts_event(const SDL_Event & e0) {
    SDL_Event e = e0; ts3::Geo g; int ww = 0, wh = 0;
    const bool fing = e.type == SDL_FINGERDOWN || e.type == SDL_FINGERUP || e.type == SDL_FINGERMOTION;
    const bool echo = ((e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEBUTTONUP) && e.button.which == SDL_TOUCH_MOUSEID) || (e.type == SDL_MOUSEMOTION && e.motion.which == SDL_TOUCH_MOUSEID);
    bool fake = false;
    if (!fing && !echo) {
        if (!g_ts_force || !gApp.win) return false; int mx, my; int w = 640, h = 400; SDL_GetWindowSize(gApp.win, &w, &h);   /* test only */
        if (e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEBUTTONUP) { if (e.button.button != SDL_BUTTON_LEFT || e.button.x < 0) return false; mx = e.button.x; my = e.button.y; } else if (e.type == SDL_MOUSEMOTION) { mx = e.motion.x; my = e.motion.y; } else return false;
        SDL_Event t; SDL_zero(t); t.type = e.type == SDL_MOUSEBUTTONDOWN ? SDL_FINGERDOWN : e.type == SDL_MOUSEBUTTONUP ? SDL_FINGERUP : SDL_FINGERMOTION; t.tfinger.fingerId = 77; t.tfinger.x = (float)mx / (float)w; t.tfinger.y = (float)my / (float)h; e = t; fake = true;
    }
    if (!gh_ts_update(g, ww, wh)) return false;
    if (echo) return true;                                /* fingers are handled here; drop SDL's mouse copy of them */
    const long long id = (long long)e.tfinger.fingerId; const int x = (int)(e.tfinger.x * g.dw), y = (int)(e.tfinger.y * g.dh); TsPtr * p = 0; for (auto & q : g_ts_p) if (q.act && q.id == id) p = &q;
    if (e.type == SDL_FINGERDOWN) {
        kbov::g_topctl_flash = SDL_GetTicks() + 3000u; if (p) gh_ts_drop(*p);
        if (kbov::g_vis && !ts3::g_open && !ts3::g_edit) { int vx = -1000, vy = -1000; if (gh_kb_win2virt(x * ww / g.dw, y * wh / g.dh, vx, vy) && kbov::in_panel(vx, vy)) return false; }
        p = 0; for (auto & q : g_ts_p) if (!q.act) { p = &q; break; } if (!p) return true;
        *p = TsPtr{ true, id, 5, -1, x, y, 0 }; const int t = ts3::hit_tile(g, x, y), b = ts3::hit(g, x, y);
        if (t >= 0) { p->kind = 3; p->key = t; }
        else if (ts3::g_edit) { if (b >= 0) { p->kind = 4; p->key = b; p->ox = x - g.c[b].x; p->oy = y - g.c[b].y; } }
        else if (b == 0) { p->kind = 0; p->key = 0; ts3::g_mask |= 1u; }
        else if (ts3::g_open) { ts3::g_open = 0; ts3::g_ask = 0; }
        else if (b > 0) { p->kind = 0; p->key = b; if (!((ts3::g_mask >> b) & 1u)) gh_ts_send(b, true); else p->kind = 5; }
        else if (gh_ts_area() == ts3::AREA_STICK) { if (!ts3::g_stk_on && gApp.ui_.g.touchbar) { p->kind = 1; g_ts_used = true; ts3::g_sx = ts3::g_kx = x; ts3::g_sy = ts3::g_ky = y; ts3::g_stk_on = 1; } }
        else { const bool pic = x >= g.gx && x < g.gx + g.gw && y >= g.gy && y < g.gy + g.gh; p->kind = 2; p->key = gh_tmouse_eff == 1 && pic ? 1 : 0; if (p->key) gh_abs_finger(e); else gh_tpad_finger(e); }
        gh_ts_frame(g, true); return true;
    }
    if (!p) return fake;                                  /* began elsewhere (the on-screen keyboard, or before this was shown) */
    if (e.type == SDL_FINGERMOTION) {
        const int mv = ts3::iabs(x - p->ox) + ts3::iabs(y - p->oy); if (mv > p->mv) p->mv = mv;
        if (p->kind == 0 && p->key > 0) { const int b = ts3::hit(g, x, y); if (b > 0 && b != p->key && !((ts3::g_mask >> b) & 1u)) { gh_ts_send(p->key, false); p->key = b; gh_ts_send(b, true); } }
        else if (p->kind == 1) { ts3::stick_move(x, y, g.R); gh_ts_dirs(ts3::stick_dirs(ts3::g_kx - ts3::g_sx, ts3::g_ky - ts3::g_sy, g.R)); }
        else if (p->kind == 2) { if (p->key) gh_abs_finger(e); else gh_tpad_finger(e); }
        else if (p->kind == 4) {
            if (!g_ts_rec.pos) { for (int i = 0; i < ts3::N_BTN; i++) { g_ts_rec.x[i] = g.c[i].x * 1000 / g.dw; g_ts_rec.y[i] = g.c[i].y * 1000 / g.dh; } g_ts_rec.pos = true; }
            g_ts_rec.x[p->key] = ts3::clampi((x - p->ox) * 1000 / g.dw, 0, 1000); g_ts_rec.y[p->key] = ts3::clampi((y - p->oy) * 1000 / g.dh, 0, 1000); p->mv = 9999;
            gh_ts_update(g, ww, wh);
        }
        gh_ts_frame(g, true); return true;
    }
    const TsPtr q = *p; if (q.kind == 2) { if (q.key) gh_abs_finger(e); else gh_tpad_finger(e); } gh_ts_drop(*p);
    if (q.kind == 0 && q.key == 0) { ts3::g_mask &= ~1u; if (ts3::hit(g, x, y) == 0) { if (kbov::g_vis) gh_kb_toggle(); else { ts3::g_open = ts3::g_open ? 0 : 1; ts3::g_ask = 0; ts3::g_open_t = SDL_GetTicks(); } } }
    else if (q.kind == 3 && ts3::hit_tile(g, x, y) == q.key) gh_ts_tile(q.key);
    else if (q.kind == 4 && q.mv == 9999) ts3::put(g_ts_rec, true);
    const bool ok = gh_ts_update(g, ww, wh); gh_ts_frame(g, ok); return true;
}
static void gh_ts_tick(void) {
    if (gh_ts_on()) gh_ts_mouse_tick();
    ts3::Geo g; int ww = 0, wh = 0; const bool ok = gh_ts_update(g, ww, wh); if (ts3::g_open && (int)(SDL_GetTicks() - ts3::g_open_t) > 10000) { ts3::g_open = 0; ts3::g_ask = 0; g.nt = 0; } gh_ts_frame(g, ok);
}
static void gh_ts_menu_opened(void) { gh_ts_release(); ts3::g_open = ts3::g_edit = 0; ts3::g_show = 0; ts3::Geo g; gh_ts_frame(g, false); }
