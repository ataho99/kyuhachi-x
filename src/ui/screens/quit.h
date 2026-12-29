#pragma once
#include "ui/screens/center.h"
/* screens/quit.h -- S8a: S_QUIT screen. v076ze #4052·#4062: 아래 화면 전용 확인창(#4029 시안) = 「게임을 끝낼까요?」 + 취소/끝내기(빨강) 2버튼, 안내줄 없음. 위 화면 조작판이 없을 땐 기존 3선택. */
inline void Ui::d_quit(Canvas & c) {
    if (in_game && c.xf() && g_ui_panel_fn && g_ui_panel_fn()) {
        g_pause_full = true; const int PHr = c.PH() > 200 ? c.PH() : 400; const int RX = c.ox, RW = (int)(640.0f * c.k), mg = 8, gp = 10;
        const int c2 = (RW - 2 * mg - gp) / 2; const int bh = PHr * 14 / 100, by0 = PHr * 48 / 100;
        auto put_ = [&](const std::string & s, int n, int cxr, int cyr, int maxw, uint32_t fg, uint32_t bg) {   /* v076zg: 실제 픽셀 좌표 글씨 */
            std::string t = pb_fitn(s, n, maxw); pb_text(c, cxr - tw(t) * n / 2, cyr - 8 * n, t, n, fg, bg); };
        auto ob_ = [&](int X0, int Y0, int w, int h, uint32_t col) { pb_ob(c, X0, Y0, w, h, col); };   /* 외곽선 ④ */
        put_(phr_("게임을 끝낼까요?"), 3, RX + RW / 2, PHr * 34 / 100, RW - 2 * mg, WH, NOBG);
        put_(phr_(can_auto ? "pg_yn2" : "pg_yn2_lost"), 2, RX + RW / 2, PHr * 42 / 100, RW - 2 * mg, WH, NOBG);
        hits.clear(); ov::g_chit.clear();
        for (int b = 0; b < 2; b++) {
            const int idx = b == 0 ? 2 : 0; const bool on = quitsel == idx && g_curvis; const int X0 = RX + mg + b * (c2 + gp);
            const uint32_t line = b == 0 ? WH : 0xFF5A5A, fill = b == 0 ? 0x14323F : 0x2A0000;
            c.pfill(X0, by0, X0 + c2, by0 + bh, on ? line : fill); ob_(X0, by0, c2, bh, on ? (b == 0 ? K : WH) : line);
            put_(b == 0 ? std::string(phr_("취소")) : std::string(phr_("pg_quit")), 3, X0 + c2 / 2, by0 + bh / 2, c2 - 24, on ? (b == 0 ? K : WH) : line, NOBG);
            Hit ht = { (int)floorf((float)(X0 - RX) / c.k), (int)floorf((float)by0 * 400.0f / (float)PHr), (int)ceilf((float)c2 / c.k), (int)ceilf((float)bh * 400.0f / (float)PHr), idx, quitsel }; hits.push_back(ht); }
        return;
    }
    g_pause_full = false;
    const char * q[] = { phr_("취소"), phr_("pg_quit") }; int cw = choices_w(q, 2); int bw = cw + 64 > 360 ? cw + 64 : 360, bx, by;   /* K-060b #12: 2택(취소·끝내기) — 상·하단 같은 모양 */
    const char * msg = in_game ? phr_(can_auto ? "pg_yn2" : "pg_yn2_lost") : phr_("설정을 저장하고 끝냅니까?"); if (tw(msg) + 40 > bw) bw = tw(msg) + 40;
    confirm_box(c, bw, 112, phr_("확인"), bx, by);
    text(c, bx + ((bw - tw(msg)) >> 1), by + 30, msg, WH, K);
    choices(c, bx + ((bw - cw) >> 1) + 4, by + 70, q, 2, quitsel, WH, false);
    hits.clear(); ov::g_chit.clear();   /* kx-touch: 두 칸 탭 = 위/아래 키(칸 이동) + 결정 */
    for (int i = 0, hx = bx + ((bw - cw) >> 1) + 4; i < 2; i++) {
        Hit ht = { i ? hx - 6 : hx - 82, by + 54, tw(q[i]) + 90, 50, i, quitsel }; hits.push_back(ht); hx += tw(q[i]) + 16; }
    if (center_on(c)) center092b::chelp(c, T("←→:선택  ○:결정"));
    else helpline(c, phr_("←→:선택, ○:결정, ×:취소"));
}
inline void Ui::k_quit(UKey k, Act & a) {
        const bool pm_ = in_game && g_ui_panel_fn && g_ui_panel_fn() && g_pause_full;   /* 아래 화면 2버튼: 0=끝내기(오른쪽) 2=취소(왼쪽) */
        if (pm_) { if (k == UK_LEFT || k == UK_DOWN) quitsel = 2; if (k == UK_RIGHT || k == UK_UP) quitsel = 0; if (quitsel == 1) quitsel = 2; }
        else {
        if ((k == UK_LEFT || k == UK_UP) && quitsel > 0) quitsel--; if ((k == UK_RIGHT || k == UK_DOWN) && quitsel < 1) quitsel++; }   /* kx-touch: 탭이 보내는 키 · K-060b #12: 2택 */
        if (k == UK_CANCEL) { if (in_game) go(S_GAME, 10); else scr = S_MAIN; }   /* K-060b #15: GAME 행 +1 */
        if (k == UK_OK) { const bool quit_ = pm_ ? (quitsel == 0) : (quitsel != 0); if (quit_) { a.t = A_QUIT; a.arg = 1; } else { if (in_game) go(S_GAME, 10); else scr = S_MAIN; } }   /* K-079: 아래 화면 0=끝내기(오른쪽)·2=취소(왼쪽) — pm_ 이면 0=끝내기, 아니면 기존(0=취소·1=끝내기) · K-060b #12 · #15: GAME 행 +1 */
}
