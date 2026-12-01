#pragma once
/* screens/game.h -- pause menu (build 5b-1: 8 lines; settings hub, keyboard submenu, 8-slot save / load screen). */
static void gh_log(const char * fmt, ...);   /* v076zf #4071: 진단 로그(정의는 app/opts_log.h, 같은 번역단위) */
inline void Ui::d_game(Canvas & c) {
    /* the host lays the game picture underneath (draw does not clear it) */
    const int exr = stage_next_label.empty() ? 0 : 22;
    if (c.xf() && g_ui_panel_fn && g_ui_panel_fn()) {   /* v076zc #4029·#4033: 아래 화면 전용 일시정지 = 2열 큰 버튼. 칸을 누르면 바로 실행(기존 탭 처리기가 선택+결정), 이어하기 위·끝내기 아래 전폭, 남는 높이는 줄마다 균등 배분, 안내줄·정보창 없음 */
        std::vector<std::string> a = { phr_("pg_resume"), phr_("pg_save"), phr_("pg_load"), phr_("pg_swap"), phr_("pg_set"), T("전역으로 저장"), phr_("pg_kb"), phr_("pg_cheat"), phr_("pg_main"), phr_("pg_quit") };
        const bool nx_ = !stage_next_label.empty(); if (nx_) a.push_back(fit(stage_next_label, 280));
        const bool sn_ = save_note_until > ts_ms && !save_note.empty();
        g_pause_full = true; const int PHr = c.PH() > 200 ? c.PH() : 400; const int RX = c.ox, RY = 130, RW = (int)(640.0f * c.k), RH = PHr - 130, mg = 8, gp = 10;   /* v076zd #4033 6b: 위 130px 는 ← 자리, 그 아래 패널 끝까지 줄 높이 균등 */
        const int R = 1 + 4 + (nx_ ? 1 : 0) + 1; const int rh = (RH - 2 * mg - (R - 1) * gp) / R; const int c2 = (RW - 2 * mg - gp) / 2, c1 = RW - 2 * mg;
        auto px_ = [&](int X, int Y, uint32_t col) { c.pfill(X, Y, X + 1, Y + 1, col); };
        auto ob_ = [&](int X0, int Y0, int w, int h, uint32_t col) {   /* 외곽선 ④: 오른쪽·아래 3px + 오른쪽 아래 반지름 12 */
            const int lw = 3, rd = 12; c.pfill(X0, Y0 + h - lw, X0 + w - rd, Y0 + h, col); c.pfill(X0 + w - lw, Y0, X0 + w, Y0 + h - rd, col);
            const int cx = X0 + w - rd, cy = Y0 + h - rd, ro2 = rd * rd, ri = rd - lw, ri2 = ri * ri;
            for (int j = 0; j < rd; j++) for (int i = 0; i < rd; i++) { const int d2 = i * i + j * j; if (d2 < ro2 && d2 >= ri2) px_(cx + i, cy + j, col); } };
        int dbgq_ = 0; static int dbgq_cnt_ = 0;
        auto put_ = [&](const std::string & s, int n, int cxr, int cyr, int maxw, uint32_t fg, uint32_t bg) {   /* 글씨 배율 n(도트 n 배)로 칸 가운데에. 칸에 안 들어가면 n 을 줄인다 */
            int tw_ = tw(s); const int n0_ = n; while (n > 1 && tw_ * n > maxw) n--;
            const int X = cxr - tw_ * n / 2, Y = cyr - 8 * n; const int old = c.n; c.n = n;
            const int tx_ = (int)floorf((float)(X - c.ox) / c.k + 0.5f), ty_ = (int)floorf((float)(Y - c.oy) / c.k + 0.5f);
            const int ret_ = text(c, tx_, ty_, s, fg, bg); c.n = old;
            if (dbgq_ && dbgq_cnt_ < 90) { dbgq_cnt_++; const unsigned char * u_ = (const unsigned char *)s.c_str();
                gh_log("QDIAG pause idx=%d str=[%02X %02X %02X %02X] len=%d tw=%d n=%d(n0=%d) maxw=%d cx=%d cy=%d X=%d Y=%d tx=%d ty=%d ret=%d fg=%06X bg=%08X | c.w=%d c.h=%d ox=%d oy=%d k=%.4f cn=%d pw=%d shim=%d clx1=%d PH=%d xf=%d", dbgq_ - 1, u_[0], s.size() > 1 ? u_[1] : 0, s.size() > 2 ? u_[2] : 0, s.size() > 3 ? u_[3] : 0, (int)s.size(), tw_, n, n0_, maxw, cxr, cyr, X, Y, tx_, ty_, ret_, (unsigned)fg, (unsigned)bg, c.w, c.h, c.ox, c.oy, c.k, c.n, (int)c.pw, (int)c.shim, (int)c.clx1, c.PH(), (int)c.xf()); } };
        int r_ = 0; int ci_ = 0;
        auto cell_ = [&](int idx, int col, int ncol) {
            const int cw = ncol == 1 ? c1 : c2; const int X0 = RX + mg + (ncol == 1 ? 0 : col * (c2 + gp)), Y0 = RY + mg + r_ * (rh + gp);
            const bool on = idx == sel && g_helpdev != 2; const bool qt_ = idx == 9;   /* v076ze #4062: 터치로 열면 선택 칠함 없음(이어하기만 흰 칸 현상 해소). 끝내기 = 시안 빨강(순수 RD 는 글씨가 안 그려져서 FF5A5A) */
            const uint32_t RDq_ = 0xFF5A5A; const uint32_t fillc_ = qt_ ? RDq_ : WH, linec_ = qt_ ? RDq_ : WH, txtc_ = qt_ ? RDq_ : CY;
            if (qt_ && !on) c.pfill(X0, Y0, X0 + cw, Y0 + rh, 0x2A0000); if (on) c.pfill(X0, Y0, X0 + cw, Y0 + rh, fillc_);
            ob_(X0, Y0, cw, rh, on ? (qt_ ? WH : K) : linec_);
            const std::string main_ = (idx == 5 && sn_) ? save_note : a[idx];
            if (idx == 5 && !sn_) { put_(a[idx], 3, X0 + cw / 2, Y0 + rh / 2 - 14, cw - 24, on ? K : CY, on ? WH : K); put_(T("모든 작품의 기본값이 됩니다"), 2, X0 + cw / 2, Y0 + rh / 2 + 30, cw - 24, on ? K : CY, on ? WH : K); }
            else { dbgq_ = (idx == 0 || idx == 8 || idx == 9) ? idx + 1 : 0; if (dbgq_ && dbgq_cnt_ < 90) gh_log("QDIAG pause cell idx=%d X0=%d Y0=%d cw=%d rh=%d RW=%d RH=%d PHr=%d on=%d sel=%d helpdev=%d", idx, X0, Y0, cw, rh, RW, RH, PHr, (int)on, sel, (int)g_helpdev);
                put_(main_, 3, X0 + cw / 2, Y0 + rh / 2, cw - 24, on ? (qt_ ? WH : K) : txtc_, on ? fillc_ : (qt_ ? NOBG : K)); dbgq_ = 0; }
            Hit ht = { (int)floorf((float)(X0 - RX) / c.k), (int)floorf((float)Y0 * 400.0f / (float)PHr), (int)ceilf((float)cw / c.k), (int)ceilf((float)rh * 400.0f / (float)PHr), idx, sel }; hits.push_back(ht); (void)ci_; };
        cell_(0, 0, 1); r_++;
        for (int i = 1; i <= 8; i += 2) { cell_(i, 0, 2); cell_(i + 1, 1, 2); r_++; }
        if (nx_) { cell_(10, 0, 1); r_++; }
        cell_(9, 0, 1);
        return;
    }
    g_pause_full = false; if (!c.bgfill) c.rect(40, 8, 560, 366, K); rbox(c, 48, 12, 544, 358, WH, phr_("pg_title"));   /* v076t: 상자를 화면 폭에 가깝게 */   /* t822: 줄 하나 늘어 상자 22px 키움 */
    std::vector<std::string> a = { phr_("pg_resume"), phr_("pg_save"), phr_("pg_load"), phr_("pg_swap"),
        phr_("pg_set"), T("전역으로 저장"), phr_("pg_kb"), phr_("pg_cheat"), phr_("pg_main"), phr_("pg_quit") };
    if (!stage_next_label.empty()) a.push_back(fit(stage_next_label, 280));
    items(c, 96, 40, 450, a, sel, 26);
    { const std::string h0 = phr_("pg_help"), hc = help_common(h0);   /* t862d (#167 D): 안내 줄은 창 안 맨 아래 줄 — 화면 밑 별도 상자 폐지 */
      const std::string hs = g_helpdev == 2 ? help_touch(h0, false) : g_helpdev == 1 ? help_kbd(hc) : kh_lbl(hc);
      const bool sn_ = save_note_until > ts_ms && !save_note.empty(); text(c, 64, 340, fit(sn_ ? save_note : hs, 512), sn_ ? WH : YL, K); (void)exr; }
}
inline void Ui::k_game(UKey k, Act & a) {
    if (k == UK_CANCEL) { a.t = A_RESUME; return; }
    if (k != UK_OK) return;
    switch (sel) {
    case 0: a.t = A_RESUME; break;
    case 1: save_mode = true; go(S_SAVE, 0); break;
    case 2: save_mode = false; go(S_SAVE, 0); break;
    case 3: swapdrv = 0; go(S_SWAP, 0); break;
    case 4: conf_grp = 0; scope = 1; scope_lock = 0; enter_conf_cfg(); go(S_SET, 0); break;   /* v076r: 게임 중 설정 = 이 작품 즉시 저장으로 열림 (위 「전역」 탭도 고를 수 있음) */
    case 5: if (cur >= 0 && cur < MAXG) { g = effective(cur); dirty = true; save_now = true; a.t = A_APPLY; save_note = T("전역 기본값으로 저장했습니다"); save_note_until = ts_ms + 2500; } break;   /* v076r: 이 작품의 현재 설정 전부를 전역으로 저장 */   /* t822: 게임 중 「이 작품 설정」 (범위 고정 = 이 작품) */
    case 6: go(S_GKB, 0); break;
    case 7: open_cheat(); break;
    case 8: yn_open(S_GAME, YN_MAINMENU, phr_("pg_yn1"), phr_("pg_yn2"), phr_("pg_yn3")); break;
    case 9: go(S_QUIT, 0); quitsel = (g_ui_panel_fn && g_ui_panel_fn()) ? 2 : 0; break;   /* v076ze: 아래 화면 확인창은 취소가 먼저 선택 */
    case 10: if (!stage_next_label.empty()) a.t = A_NEXTSTAGE; break;
    }
}
