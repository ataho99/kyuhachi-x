#pragma once
/* screens/quit.h -- S8a: S_QUIT screen. v076ze #4052·#4062: 아래 화면 전용 확인창(#4029 시안) = 「게임을 끝낼까요?」 + 취소/끝내기(빨강) 2버튼, 안내줄 없음. 위 화면 조작판이 없을 땐 기존 3선택. */
static void gh_log(const char * fmt, ...);   /* v076zf #4071 진단 */
inline void Ui::d_quit(Canvas & c) {
    if (in_game && c.xf() && g_ui_panel_fn && g_ui_panel_fn()) {
        g_pause_full = true; const int PHr = c.PH() > 200 ? c.PH() : 400; const int RX = c.ox, RW = (int)(640.0f * c.k), mg = 8, gp = 10;
        const int c2 = (RW - 2 * mg - gp) / 2; const int bh = PHr * 14 / 100, by0 = PHr * 48 / 100;
        auto put_ = [&](const std::string & s, int n, int cxr, int cyr, int maxw, uint32_t fg, uint32_t bg) {
            int tw_ = tw(s); const int n0_ = n; while (n > 1 && tw_ * n > maxw) n--;
            const int X = cxr - tw_ * n / 2, Y = cyr - 8 * n; const int old = c.n; c.n = n;
            const int tx_ = (int)floorf((float)(X - c.ox) / c.k + 0.5f), ty_ = (int)floorf((float)(Y - c.oy) / c.k + 0.5f);
            const int ret_ = text(c, tx_, ty_, s, fg, bg); c.n = old;
            static int qc_ = 0; if (qc_ < 40) { qc_++; const unsigned char * u_ = (const unsigned char *)s.c_str();
                gh_log("QDIAG confirm str=[%02X %02X %02X %02X] len=%d tw=%d n=%d(n0=%d) maxw=%d cx=%d cy=%d X=%d Y=%d tx=%d ty=%d ret=%d fg=%06X bg=%08X | c.w=%d c.h=%d ox=%d oy=%d k=%.4f cn=%d pw=%d shim=%d clx1=%d PH=%d xf=%d", u_[0], s.size() > 1 ? u_[1] : 0, s.size() > 2 ? u_[2] : 0, s.size() > 3 ? u_[3] : 0, (int)s.size(), tw_, n, n0_, maxw, cxr, cyr, X, Y, tx_, ty_, ret_, (unsigned)fg, (unsigned)bg, c.w, c.h, c.ox, c.oy, c.k, c.n, (int)c.pw, (int)c.shim, (int)c.clx1, c.PH(), (int)c.xf()); } };
        auto ob_ = [&](int X0, int Y0, int w, int h, uint32_t col) {
            const int lw = 3, rd = 12; c.pfill(X0, Y0 + h - lw, X0 + w - rd, Y0 + h, col); c.pfill(X0 + w - lw, Y0, X0 + w, Y0 + h - rd, col); c.pfill(X0, Y0, X0 + w - rd, Y0 + lw, col); c.pfill(X0, Y0, X0 + lw, Y0 + h, col); };
        put_(phr_("게임을 끝낼까요?"), 3, RX + RW / 2, PHr * 37 / 100, RW - 2 * mg, WH, NOBG);
        hits.clear(); ov::g_chit.clear();
        for (int b = 0; b < 2; b++) {
            const int idx = b == 0 ? 2 : 0; const bool on = quitsel == idx && g_helpdev != 2; const int X0 = RX + mg + b * (c2 + gp);
            const uint32_t line = b == 0 ? WH : 0xFF5A5A, fill = b == 0 ? 0x14323F : 0x2A0000;
            c.pfill(X0, by0, X0 + c2, by0 + bh, on ? line : fill); ob_(X0, by0, c2, bh, on ? (b == 0 ? K : WH) : line);
            put_(b == 0 ? std::string(phr_("취소")) : std::string(phr_("pg_quit")), 3, X0 + c2 / 2, by0 + bh / 2, c2 - 24, on ? (b == 0 ? K : WH) : line, NOBG);
            Hit ht = { (int)floorf((float)(X0 - RX) / c.k), (int)floorf((float)by0 * 400.0f / (float)PHr), (int)ceilf((float)c2 / c.k), (int)ceilf((float)bh * 400.0f / (float)PHr), idx, quitsel }; hits.push_back(ht); }
        return;
    }
    g_pause_full = false;
    const char * q[] = { phr_("설정 저장하고 끝냄"), phr_("저장 안 함"), phr_("취소") }; int cw = choices_w(q, 3); int bw = cw + 64 > 360 ? cw + 64 : 360, bx, by;
    confirm_box(c, bw, 112, phr_("확인"), bx, by);
    const char * msg = phr_("설정을 저장하고 끝냅니까?"); text(c, bx + ((bw - tw(msg)) >> 1), by + 30, msg, WH, K);
    choices(c, bx + ((bw - cw) >> 1) + 4, by + 70, q, 3, quitsel, WH, false);
    hits.clear(); ov::g_chit.clear();   /* kx-touch: 세 칸 탭 = 위/아래 키(칸 이동) + 결정 */
    for (int i = 0, hx = bx + ((bw - cw) >> 1) + 4; i < 3; i++) {
        Hit ht = { hx - 2, by + 67, tw(q[i]) + 12, 24, i, quitsel }; hits.push_back(ht); hx += tw(q[i]) + 16; }
    helpline(c, phr_("←→:선택, ○:결정, ×:취소"));
}
inline void Ui::k_quit(UKey k, Act & a) {
        const bool pm_ = in_game && g_ui_panel_fn && g_ui_panel_fn() && g_pause_full;   /* 아래 화면 2버튼: 0=끝내기(오른쪽) 2=취소(왼쪽) */
        if (pm_) { if (k == UK_LEFT || k == UK_DOWN) quitsel = 2; if (k == UK_RIGHT || k == UK_UP) quitsel = 0; if (quitsel == 1) quitsel = 2; }
        else {
        if (k == UK_LEFT && quitsel > 0) quitsel--; if (k == UK_RIGHT && quitsel < 2) quitsel++;
        if (k == UK_UP && quitsel > 0) quitsel--; if (k == UK_DOWN && quitsel < 2) quitsel++;   /* kx-touch: 탭이 보내는 키 */ }
        if (k == UK_CANCEL) { if (in_game) go(S_GAME, 9); else scr = S_MAIN; }
        if (k == UK_OK) { if (quitsel == 2) { if (in_game) go(S_GAME, 9); else scr = S_MAIN; } else { a.t = A_QUIT; a.arg = quitsel == 0 ? 1 : 0; } }
}
