#pragma once
/* screen_table.h -- S8a: Ui::draw and Ui::key dispatch. The switch bodies are the original ones; home-flow screens call screens/*.h. */
#include "ui/screens/pbig.h"   /* v076zg: 아래 화면 공통 틀 */
#include "ui/screens/tags.h"   /* t822: 출하값·예외 N작품 도우미 */
#include "ui/screens/infopane.h"
#include "ui/screens/main.h"
#include "ui/screens/pick.h"
#include "ui/screens/start.h"
#include "ui/screens/extra.h"
#include "ui/screens/diag.h"   /* 정리안: 설정 > 진단 */
#include "ui/screens/lines.h"   /* t844: 줄 음량 */
#include "ui/screens/about.h"
#include "ui/screens/quit.h"
#include "ui/screens/lang.h"
#include "ui/screens/stem.h"
#include "ui/kh_bgfx.h"
#include "ui/screens/tidy.h"
#include "ui/screens/cheat.h"
#include "ui/screens/bgfx.h"
#include "ui/screens/sort.h"
#include "ui/screens/swap.h"
#include "ui/screens/swapi.h"
#include "ui/screens/add.h"
#include "ui/screens/ent.h"
#include "ui/screens/entmenu.h"
#include "ui/screens/tpl.h"
#include "ui/screens/edit.h"
#include "ui/screens/file.h"
#include "ui/screens/keyseq.h"
#include "ui/screens/step.h"
#include "ui/screens/swaped.h"
#include "ui/screens/name.h"
#include "ui/screens/yn.h"
#include "ui/screens/hddask.h"
#include "ui/screens/screen.h"
#include "ui/screens/phos.h"
#include "ui/screens/conf.h"
#include "ui/screens/save.h"
#include "ui/screens/dfiles.h"   /* K-415 */
#include "ui/screens/game.h"
#include "ui/screens/keys.h"
#include "ui/screens/help.h"
#include "ui/screens/pad.h"
#include "ui/screens/padkey.h"
#include "ui/screens/kbpick.h"
#include "ui/screens/set.h"
#include "ui/screens/share.h"
#include "ui/screens/shim.h"
#include "ui/screens/indiv.h"
#include "ui/screens/hot.h"
#include "ui/screens/ext.h"
#include "ui/screens/font.h"
#include "ui/screens/fontmk.h"   /* t865 */
#include "ui/screens/osk.h"
#include "ui/screens/exepick.h"
#include "ui/screens/touch.h"   /* t859-K: S_TOUCH */
#include "ui/screens/mplay.h"   /* K-088: S_MPLAY MIDI 플레이어 */

/* K-108: 별/UI 층 분리. UI 는 변화 있을 때만 재그리해 캐시(별 빠진 상태), 별은 매 프레임 합성.
 * 겹침 순서는 기존과 동일(별 뒤, UI 불투명·상자 안쪽 어둡게·glow). 별 위치는 시간 기준 그대로(K-106).
 * 캐시는 S_MAIN/S_PICK + 효과 미리보기(S_SCREEN+bgfx_pg)의 640x400 메뉴에만. 게임중·bgfx==0·변환캔버스·그 밖 화면은 기존 경로.
 * UI 무효화 = 입력(U::key) + 500ms 하트비트(bgfx==0과 동일) + 상태키(scr/sel/cur/fxe/모양/언어/목록수).
 * 합성은 캐시 복사+별점 수준(d=star*F/100+glow, 메뉴 전체 재그리기 없음). K-104 센서 안 깨우기·아래 화면·게임·소리 불변. */
inline void Ui::draw(Canvas & c) {
    kbt::g_dos = dos_scope();   /* K-409 */
    c.shim = !in_game && g.shim != 0 && !c.xf();
    ov::g_flat = (g.menuflat >= 1) && scr != S_OSK && !tmini;   /* K-092: 플랫 모양. K-092b: 1 플랫·2 플랫(가운데) 모두 상자 없음. 화면 키보드·작은 창·아래 화면은 그대로 */
    ov::g_center = (g.menuflat == 2) && scr != S_OSK && !tmini;   /* K-092b: 가운데 모드 */
    g_shim.mode = g.shim; g_shim.amp = g.shim_amp; g_shim.spd = g.shim_spd; g_shim.glow = g.shim_glow; g_shim.col = g.shim_col; g_shim.ms = ts_ms;
    const bool pn_ = g_ui_panel_fn && g_ui_panel_fn();   /* v076o: 아래 화면에 메뉴가 있으면 배경 효과 상시 */
    const int fxe = bgfx_pv() >= 0 ? bgfx_pv() : g.bgfx;   /* kx-bg: the effect page previews the cursor row */
    const bool idle_scr = !in_game && (scr == S_MAIN || scr == S_PICK || (scr == S_SCREEN && bgfx_pg));
    const bool star_on = idle_scr && fxe > 0 && !c.xf() && !c.nobg && c.w == 640 && c.h == 400;
    if (!star_on) {
        if (c.shim) g_shim_mask.assign((size_t)c.PW() * c.PH(), 0);
        draw_body(c);
        if (c.shim) { shim_glow(c); c.shim = false; }
        k108_ok = false;
        return;
    }
    const int coarse = ts_ms / 500;   /* UI 하트비트 500ms(bgfx==0과 동일). 별 합성은 50ms(uitest 루프). */
    const bool key_ok = k108_ok && k108_scr == (int)scr && k108_sel == sel && k108_cur == cur
        && k108_fxe == fxe && k108_shim == g.shim && k108_flat == (int)g.menuflat
        && k108_games == (int)games.size() && k108_lang == lang && k108_coarse == coarse && k108_doff == dsc_off(ts_ms);   /* K-326: 설명이 올라가는 동안만 추가로 다시 그림 */
    if (!key_ok) {
        /* K-108 이중 렌더: 같은 UI 를 바탕 0x646464(A)/검정(B)에. A-B=어둡게 비율*100, B=glow+불투명색. */
        static std::vector<uint32_t> tA, tB;
        tA.assign((size_t)640 * 400, 0x00646464u); tB.assign((size_t)640 * 400, 0u);
        Canvas qA = { tA.data(), 640, 400 }, qB = { tB.data(), 640, 400 };
        qA.shim = qB.shim = c.shim; qA.bgfill = qB.bgfill = true;
        if (c.shim) g_shim_mask.assign((size_t)640 * 400, 0);
        draw_body(qA, true, 0x00646464u);   /* hits 갱신. 상자 어둡게·glow 유지, 별·바탕 제외 */
        if (c.shim) g_shim_mask.assign((size_t)640 * 400, 0);
        draw_body(qB, true, 0u);
        if (qA.shim) { shim_glow(qA); qA.shim = false; }
        if (qB.shim) { shim_glow(qB); qB.shim = false; }
        k108_pack.assign((size_t)640 * 400, 0u);
        for (size_t i = 0; i < (size_t)640 * 400; i++) {
            const uint32_t a = tA[i], b = tB[i];
            const int dr = (int)((a >> 16) & 255u) - (int)((b >> 16) & 255u);
            const int dg = (int)((a >> 8) & 255u) - (int)((b >> 8) & 255u);
            const int db = (int)(a & 255u) - (int)(b & 255u);
            int f = (dr + dg + db) / 3; if (f < 0) f = 0; if (f > 255) f = 255;   /* 100=투명, 70=1회 어둡게, 0=불투명 */
            k108_pack[i] = ((uint32_t)f << 24) | (b & 0xFFFFFFu);
        }
        k108_scr = (int)scr; k108_sel = sel; k108_cur = cur; k108_fxe = fxe;
        k108_shim = g.shim; k108_flat = (int)g.menuflat; k108_games = (int)games.size();
        k108_lang = lang; k108_coarse = coarse; k108_doff = dsc_off(ts_ms); k108_ok = true; k108_miss++;
    } else k108_hits++;
    if (c.shim) g_shim_mask.assign((size_t)c.PW() * c.PH(), 0);
    c.unclip();
    c.rect(0, 0, c.w, c.h, K);
    c.bgfill = true;
    bgx::draw(c, g, ts_ms, fxe);   /* 전 효과(fx 1~12) 같은 합성 경로. 위치는 시간 기반(K-106). */
    uint32_t * d = c.p;
    const uint32_t * s = k108_pack.data();
    const size_t n = (size_t)640 * 400;
    for (size_t i = 0; i < n; i++) {
        const uint32_t p = s[i]; const unsigned f = p >> 24;
        if (f == 0) { d[i] = p & 0xFFFFFFu; continue; }   /* 불투명 UI 그대로 */
        const uint32_t st = d[i], gl = p & 0xFFFFFFu;
        const unsigned r = (((st >> 16) & 255u) * f) / 100u + ((gl >> 16) & 255u);
        const unsigned g2 = (((st >> 8) & 255u) * f) / 100u + ((gl >> 8) & 255u);
        const unsigned b2 = ((st & 255u) * f) / 100u + (gl & 255u);
        d[i] = ((r > 255u ? 255u : r) << 16) | ((g2 > 255u ? 255u : g2) << 8) | (b2 > 255u ? 255u : b2);
    }
    c.shim = false;
}
/* v076w: 아래 화면(pw x ph 실제 픽셀)에 메뉴를 그린다. 바깥(패널 전체)에 배경 효과를 먼저 깔고, 메뉴(640x400)는 가운데에 변환 캔버스로, 뒤로 화살표는 구석에 따로 */
inline ov::PanelXf Ui::draw_panel_xf(std::vector<uint32_t> & out, int pw, int ph, bool arrow, const std::string & bw, const std::string & osd) {
    const ov::PanelXf X = ov::panel_xf(pw, ph, arrow);
    out.assign((size_t)pw * ph, 0u);
    const int fxe = bgfx_pv() >= 0 ? bgfx_pv() : g.bgfx;
    Canvas c = { out.data(), 640, 400 }; c.pw = pw; c.ph = ph; c.k = X.k; c.n = X.n; c.ox = X.ox; c.oy = X.oy; c.nobg = true;
    ov::XfScope xs_(c);
    if (fxe > 0) {
        Canvas f = { out.data(), (int)ceilf((float)pw / X.k) + 2, (int)ceilf((float)ph / X.k) + 2 }; f.pw = pw; f.ph = ph; f.k = X.k; f.n = X.n; f.ox = 0; f.oy = 0; f.bgfill = true;
        bgx::draw(f, g, ts_ms, fxe);
    }
    ov::g_panel_lower = true;   /* K-093: 아래 화면 = S_MPLAY 하단판(실기기·헤드리스 mplaypanel 공통) */
    draw(c);
    ov::g_panel_lower = false;
    if (!bw.empty()) ov::osd_draw(c, bw, false, 336);
    if (!osd.empty()) ov::osd_draw(c, osd, true);
    if (X.arrow) ov::draw_back_arrow(out.data(), pw, ph, X.ax, X.ay, X.an);
    return X;
}
inline void Ui::draw_body(Canvas & c, bool for_cache, uint32_t fill) {
    g_pause_full = false; hits.clear(); ov::g_chit.clear(); ov::g_hbtn.clear(); ov::g_tap2 = tap2(); if (ov::g_hb_arm && (ov::g_hb_scr != (int)scr || SDL_GetTicks() - ov::g_hb_ms > 4000u)) ov::g_hb_arm = 0; ov::g_hb_now = (int)scr; pb_keys.clear();   /* v076zg: 틀 쓰는 화면이 다시 켠다 */
    jp_refresh();   /* t52h (#134) */
    c.bgfill = false;
    const bool pn_ = g_ui_panel_fn && g_ui_panel_fn();   /* v076o: 아래 화면에 메뉴가 있으면 배경 효과 상시 */
    if (for_cache) {
        /* K-108 캐시 구축: 지정 바탕(fill)으로 칠하고 별 제외, 상자 어둡게(darken)·glow는 유지. */
        if (!c.nobg) c.rect(0, 0, c.w, c.h, fill);
        c.bgfill = true;
    } else if (pn_ || (scr != S_GAME && scr != S_KEYS && !(in_game && (scr == S_QUIT || scr == S_SWAP || scr == S_SWAPI)))) {
        if (!c.nobg) c.rect(0, 0, c.w, c.h, K);
        const int fxe = bgfx_pv() >= 0 ? bgfx_pv() : g.bgfx;   /* kx-bg: the effect page previews the cursor row */
        if ((!in_game || pn_) && fxe > 0) { c.bgfill = true; if (!c.nobg) bgx::draw(c, g, ts_ms, fxe); }   /* kx-bg: behind everything */
    }
    ov::g_help_noback = scr == S_MAIN || (!ov::g_panel_lower && (g.backpos < 0 || g.backpos > 3));   /* the lower screen always has its own back button */
    switch (scr) {
    case S_MAIN: d_main(c, 0); break;
    case S_START: if (start_ret == S_PICK) { d_pick(c); d_main(c, 3); } else d_main(c, 1); break;
    case S_QUIT: if (in_game) d_quit(c); else d_main(c, 2); break;
    case S_SWAP: d_swap(c); break;
    case S_SWAPI: d_swapi(c); break;
    case S_ABOUT: d_about(c); break;
    case S_DIAG: d_diag(c); break; case S_LINES: d_lines(c); break;
    case S_PICK: d_pick(c); break;
    case S_SCREEN: d_screen(c); break;
    case S_CONF: d_conf(c); break;
    case S_SAVE: d_save(c); break; case S_DFILES: d_dfiles(c); break;
    case S_EXTRA: d_extra(c); break;
    case S_GAME: d_game(c); break;
    case S_KEYS: d_keys(c); break;
    case S_HELP: d_help(c); break;
    case S_ADD: d_add(c); break;
    case S_SORT: d_sort(c); break; case S_ENT: d_ent(c); break; case S_ENTMENU: d_entmenu(c); break; case S_TPL: d_tpl(c); break; case S_EDIT: d_edit(c); break;
    case S_FILE: d_file(c); break; case S_KEYSEQ: d_keyseq(c); break; case S_STEP: d_step(c); break; case S_SWAPED: d_swaped(c); break; case S_FONT: d_font(c); break;
    case S_OSK: d_osk(c); break; case S_NAME: d_name(c); break; case S_YN: d_yn(c, yn_ret); break; case S_HDDASK: d_hddask(c); break; case S_LANG: d_lang(c); break; case S_STEM: d_stem(c); break; case S_TIDY: d_tidy(c); break; case S_CHEAT: d_cheat(c); break;
    case S_EXEPICK: d_exepick(c); break;
    case S_PAD: d_pad(c); break; case S_PADKEY: d_padkey(c); break; case S_HOT: d_hot(c); break; case S_EXT: d_ext(c); break; case S_KBPICK: d_kbpick(c); break; case S_SET: d_set(c); break; case S_GKB: d_gkb(c); break;
    case S_TOUCH: d_touch(c); break;   /* t859-K */
    case S_MPLAY: d_mplay(c); break;   /* K-088 */
    case S_SHARE: d_share(c); break; case S_SHIMP: d_shimp(c); break; case S_SHPREV: d_shprev(c); break; case S_SHIM: d_shim(c); break;
    }
    {   /* K-097 추가3: 왼쪽 위 뒤로(⇦)는 back_arrow_on() 중앙 판정(기본 숨김·마지막 입력 터치일 때만). 메인 제외·nobk·helpdev==2 는 함수 안 */
#if defined(__ANDROID__)
        const bool sb = true;
#else
        static const bool sb = getenv("KH_BACKARROW") != NULL;
#endif
        int bx0 = 0, by0 = 0;   /* kx-touch: thick outline-only arrow (interior transparent) with a faint glow; position = setting backpos */
        if (sb && back_arrow_on() && back_xy(bx0, by0)) {
            const int ox = (g.backpos & 1) ? 606 : 2, oy = by0 + ((g.backpos & 2) ? 5 : 1);   /* 32 x 21: ends before the title text and above the frame of the window */
            ov::back_btn([&](int x, int y, uint32_t col) { c.set(ox + x, oy + y, col); }, 32, 21, 5);
        }

    }
}

inline Act Ui::key(UKey k) {
    k108_ok = false;   /* K-108: 입력은 UI 캐시 무효(다음 draw에서 재구축) */
    Act a; if (k == UK_NONE) return a;
    if (kh_burn_upper_key()) return a;   /* K-367: 어둡게 한 위 화면을 깨운 그 키는 메뉴로 안 넘긴다 */
    if (new_scr()) { Act r2 = key2(k); if (pend.t != A_NONE) { r2 = pend; pend = Act(); } return r2; }
    if (scr == S_QUIT) { k_quit(k, a); return a; }
    if (scr == S_GAME && g_pause_full && g_ui_panel_fn && g_ui_panel_fn() && (k == UK_UP || k == UK_DOWN || k == UK_LEFT || k == UK_RIGHT)) {   /* v076zn: 아래 화면 일시정지 = 2열 격자 — 방향키 상하좌우 */
        const bool nx_ = !stage_next_label.empty(); std::vector<std::vector<int>> g_ = { {0}, {1, 2}, {3, 4}, {5, 6}, {7, 8}, {9}, {10, 11} }; if (nx_) g_.push_back({12});   /* K-134: 그리는 배치(game.h)와 같은 표 */
        static int lastcol_ = 0; int rr = 0, cc = 0; for (size_t i = 0; i < g_.size(); i++) for (size_t j = 0; j < g_[i].size(); j++) if (g_[i][j] == sel) { rr = (int)i; cc = (int)j; }
        const int R_ = (int)g_.size();
        if (k == UK_LEFT) { if (g_[rr].size() > 1) { cc = 0; lastcol_ = 0; } }
        else if (k == UK_RIGHT) { if (g_[rr].size() > 1) { cc = 1; lastcol_ = 1; } }
        else { if (g_[rr].size() > 1) lastcol_ = cc; rr = (k == UK_UP) ? (rr + R_ - 1) % R_ : (rr + 1) % R_; cc = g_[rr].size() > 1 ? lastcol_ : 0; }
        sel = g_[rr][cc < (int)g_[rr].size() ? cc : 0]; return a;
    }
    if ((scr == S_HELP || scr == S_ABOUT) && in_game && g_ui_panel_fn && g_ui_panel_fn() && (k == UK_UP || k == UK_DOWN)) { g_rdpg += (k == UK_UP ? -1 : 1); return a; }   /* v076zn: 읽기 화면 쪽 넘김 */
    int n = nitems(), & cs = curSel(); if (n < 1) n = 1;
    if (k == UK_UP || k == UK_DOWN) {
        if (scr == S_PICK && reorder) { int p2 = pick + (k == UK_UP ? -1 : 1); if (pick < (int)vis.size() && p2 >= 0 && p2 < (int)vis.size()) { std::swap(vis[pick], vis[p2]); pick = p2; renumber_order(); dirty = true; } return a; }
        cs = (k == UK_UP) ? (cs + n - 1) % n : (cs + 1) % n; if (scr == S_SAVE && in_game && save_mode && cs == 0) cs = (k == UK_UP) ? n - 1 : 1; if (scr == S_PICK && pick < (int)vis.size()) sync_cur(); return a;
    }
    switch (scr) {
    case S_MAIN: k_main(k, a); break;
    case S_PICK: k_pick(k, a); break;
    case S_ADD: k_add(k, a); break;
    case S_SCREEN: case S_CONF: return k_screen_conf(k, a);
    case S_SAVE: k_save(k, a); break; case S_DFILES: k_dfiles(k, a); break;
    case S_START: k_start(k, a); break;
    case S_SWAP: k_swap(k, a); break;
    case S_SWAPI: k_swapi(k, a); break;
    case S_ABOUT: k_about(k, a); break;
    case S_DIAG: k_diag(k, a); break; case S_LINES: k_lines(k, a); break;
    case S_EXTRA: k_extra(k, a); break;
    case S_HELP: k_help(k, a); break;
    case S_GAME: k_game(k, a); break;
    case S_KEYS: k_keys(k, a); break;
    default: break;
    }
    return a;
}
