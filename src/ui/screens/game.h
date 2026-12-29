#pragma once
#include "ui/screens/center.h"
/* screens/game.h -- pause menu (build 5b-1: 8 lines; settings hub, keyboard submenu, 8-slot save / load screen). */
inline void Ui::d_game(Canvas & c) {
    /* the host lays the game picture underneath (draw does not clear it) */
    const int exr = stage_next_label.empty() ? 0 : 22;
    if (c.xf() && g_ui_panel_fn && g_ui_panel_fn()) {   /* v076zc #4029·#4033: 아래 화면 전용 일시정지 = 2열 큰 버튼. 칸을 누르면 바로 실행(기존 탭 처리기가 선택+결정), 이어하기 위·끝내기 아래 전폭, 남는 높이는 줄마다 균등 배분, 안내줄·정보창 없음 */
        std::vector<std::string> a = { phr_("pad_assign"), phr_("pg_resume"), phr_("pg_save"), phr_("pg_load"), phr_("pg_swap"), phr_("pg_set"), phr_("pg_allgames"), phr_("pg_kb"), phr_("pg_cheat"), phr_("pg_main"), phr_("pg_quit") };   /* K-060b #15: 맨 위에 바로가기 */
        a.push_back(fit(phr_("pg_restart"), 280));   /* K-041b: 게임 재시작(끝내기 뒤 · 다음 단계 앞) */
        const bool nx_ = !stage_next_label.empty(); if (nx_) a.push_back(fit(stage_next_label, 280));
        const bool sn_ = save_note_until > ts_ms && !save_note.empty();
        g_pause_full = true; const int PHr = c.PH() > 200 ? c.PH() : 400; const int RX = c.ox, RY = 130, RW = (int)(640.0f * c.k), RH = PHr - 130, mg = 8, gp = 10;   /* v076zd #4033 6b: 위 130px 는 ← 자리, 그 아래 패널 끝까지 줄 높이 균등 */
        const int R = 1 + 4 + 1 + (nx_ ? 1 : 0) + 1; const int rh = (RH - 2 * mg - (R - 1) * gp) / R; const int c2 = (RW - 2 * mg - gp) / 2, c1 = RW - 2 * mg;   /* K-041b: 재시작 전폭 1행 추가 */
        auto ob_ = [&](int X0, int Y0, int w, int h, uint32_t col) { pb_ob(c, X0, Y0, w, h, col); };   /* v076zg: 외곽선 ④ 공통 */
        auto put_ = [&](const std::string & s, int n, int cxr, int cyr, int maxw, uint32_t fg, uint32_t bg) {   /* 칸 가운데 글씨 — 실제 픽셀 좌표(pb_text) */
            std::string t = pb_fitn(s, n, maxw); pb_text(c, cxr - tw(t) * n / 2, cyr - 8 * n, t, n, fg, bg); };
        int r_ = 0; int ci_ = 0;
        auto cell_ = [&](int idx, int col, int ncol) {
            const int cw = ncol == 1 ? c1 : c2; const int X0 = RX + mg + (ncol == 1 ? 0 : col * (c2 + gp)), Y0 = RY + mg + r_ * (rh + gp);
            const bool on = idx == sel && g_curvis; const bool qt_ = idx == 10;   /* v076ze #4062: 터치로 열면 선택 칠함 없음(이어하기만 흰 칸 현상 해소). 끝내기 = 시안 빨강(순수 RD 는 글씨가 안 그려져서 FF5A5A) */
            const uint32_t RDq_ = 0xFF5A5A; const uint32_t fillc_ = qt_ ? RDq_ : WH, linec_ = qt_ ? RDq_ : WH, txtc_ = qt_ ? RDq_ : CY;
            if (qt_ && !on) c.pfill(X0, Y0, X0 + cw, Y0 + rh, 0x2A0000); if (on) c.pfill(X0, Y0, X0 + cw, Y0 + rh, fillc_);
            ob_(X0, Y0, cw, rh, on ? (qt_ ? WH : K) : linec_);
            const std::string main_ = (idx == 5 && sn_) ? save_note : a[idx];
            if (idx == 6) { put_(a[idx], 3, X0 + cw / 2, Y0 + rh / 2 - 14, cw - 24, on ? K : CY, on ? WH : K); put_(T("모든 작품의 기본값이 됩니다"), 2, X0 + cw / 2, Y0 + rh / 2 + 30, cw - 24, on ? K : CY, on ? WH : K); }   /* K-387: 이 밑글은 「전역으로 저장」 칸의 것 (설정은 이 작품 범위로 열림) */
            else put_(main_, 3, X0 + cw / 2, Y0 + rh / 2, cw - 24, on ? (qt_ ? WH : K) : txtc_, on ? fillc_ : (qt_ ? NOBG : K));
            Hit ht = { (int)floorf((float)(X0 - RX) / c.k), (int)floorf((float)Y0 * 400.0f / (float)PHr), (int)ceilf((float)cw / c.k), (int)ceilf((float)rh * 400.0f / (float)PHr), idx, sel }; hits.push_back(ht); (void)ci_; };
        cell_(0, 0, 1); r_++;
        for (int i = 1; i <= 7; i += 2) { cell_(i, 0, 2); cell_(i + 1, 1, 2); r_++; }
        cell_(9, 0, 1); r_++;                       /* 메인 메뉴 */
        cell_(10, 0, 2); cell_(11, 1, 2); r_++;     /* K-134: 끝내기 · 게임 재시작 한 줄 (전에는 겹쳐 그려짐) */
        if (nx_) { cell_(12, 0, 1); r_++; }   /* K-041b: 다음 단계는 재시작(11) 뒤 */
        return;
    }
    g_pause_full = false; if (!c.bgfill) c.rect(40, 8, 560, 366, K);
    if (center_on(c)) {   /* K-092b 플랫(가운데): 한 열 화면 중앙. 아래 화면 분기는 위에서 이미 return */
        std::vector<std::string> ac = { phr_("pad_assign"), phr_("pg_resume"), phr_("pg_save"), phr_("pg_load"), phr_("pg_swap"),
            phr_("pg_set"), phr_("pg_allgames"), phr_("pg_kb"), phr_("pg_cheat"), phr_("pg_main"), phr_("pg_quit") };
        ac.push_back(fit(phr_("pg_restart"), 280));   /* K-134: 플랫(가운데)에도 재시작 */
        if (!stage_next_label.empty()) ac.push_back(fit(stage_next_label, 280));
        const int X = 110, W = 420;   /* 110..530, 중심 320 */
        for (size_t i = 0; i < ac.size(); i++) {
            int yy = 50 + (int)i * 26; int bh = 22, by = yy - 3;
            { Hit ht = { X - 6, by, W, bh, (int)i, sel }; hits.push_back(ht); }
            bool sl = (int)i == sel;
            if (sl) text(c, X - 16, yy, "\xE2\x96\xB6", YL, NOBG);
            c.clip(X, by, W - 12, bh);
            if (sl) text(c, X, yy, ac[i], YL, NOBG);
            else text(c, X, yy, fit(ac[i], W - 12), center092b::CN_NAME, NOBG);
            c.unclip();
        }
        { const bool sn_ = save_note_until > ts_ms && !save_note.empty();
          center092c::cdesc(c, sn_ ? save_note : std::string(phr_("pg_help")), center092c::CN_DESC_Y); (void)exr; }
        center092b::chelp(c, T("↑↓:선택  ○:결정  ×:닫기"));
        return;
    }
    rbox(c, 48, 12, 544, 358, WH, phr_("pg_title"));   /* v076t: 상자를 화면 폭에 가깝게 */   /* t822: 줄 하나 늘어 상자 22px 키움 */
    std::vector<std::string> a = { phr_("pad_assign"), phr_("pg_resume"), phr_("pg_save"), phr_("pg_load"), phr_("pg_swap"),
        phr_("pg_set"), phr_("pg_allgames"), phr_("pg_kb"), phr_("pg_cheat"), phr_("pg_main"), phr_("pg_quit") };   /* K-060b #15: 맨 위에 「패드 버튼」 바로가기 1줄 → 6단→2단 */
    a.push_back(fit(phr_("pg_restart"), 280));   /* K-041b: 게임 재시작(끝내기 뒤 · 다음 단계 앞) */
    if (!stage_next_label.empty()) a.push_back(fit(stage_next_label, 280));
    items(c, 96, 40, 450, a, sel, 26);
    { const std::string h0 = phr_("pg_help"), hc = help_common(h0);   /* t862d (#167 D): 안내 줄은 창 안 맨 아래 줄 — 화면 밑 별도 상자 폐지 */
      const std::string hs = g_helpdev == 2 ? help_touch(h0, false) : g_helpdev == 1 ? help_kbd(hc) : kh_lbl(hc);
      const bool sn_ = save_note_until > ts_ms && !save_note.empty(); text(c, 64, 348, fit(sn_ ? save_note : hs, 512), sn_ ? WH : YL, K); (void)exr; }   /* K-105: 알림/안내줄 340→348. 12줄(끝 326·선택막대 밑 345)과 2~5px 간격, 상자 밑(370) 안. t862d 창 안 맨 아래 줄 유지 */
}
inline void Ui::k_game(UKey k, Act & a) {
    if (k == UK_CANCEL) { a.t = A_RESUME; return; }
    if (k != UK_OK) return;
    switch (sel) {
    case 0: pad_from_game = true; go(S_PAD, 0); break;   /* K-060b #15: 패드 버튼 바로가기 (GAME→PAD→PADKEY = 2단) */
    case 1: a.t = A_RESUME; break;
    case 2: { save_mode = true; go(S_SAVE, 0); slotsel = 2; const UiGame * gs_ = game(); for (int i = 2; gs_ && i < 5; i++) if (!gs_->slot[i].used) { slotsel = i; break; } } break;   /* K-409: 커서는 첫 빈 일반 칸(다 찼으면 일반 1) */
    case 3: { save_mode = false; go(S_SAVE, 0); const UiGame * gl_ = game(); if (gl_ && gl_->lastslot >= 0) slotsel = gl_->lastslot; } break;   /* K-410: 커서는 제일 새 저장 */
    case 4: swapdrv = 0; go(S_SWAP, 0); break;
    case 5: conf_grp = 0; scope = 1; scope_lock = in_game ? 0 : 1; enter_conf_cfg(); go(S_SET, 0); break;   /* K-060b #9: 게임 중 설정은 들어온 길과 무관하게 게임 중이면 6줄 (v076r: 이 작품 즉시 저장으로 열림) */
    case 6: if (cur >= 0 && cur < MAXG) yn_open(S_GAME, YN_ALLGAMES, phr_("ag_q1"), phr_("ag_q2"), phr_("ag_q3")); break;   /* v076r: 이 작품의 현재 설정 전부를 전역으로 저장 */   /* t822: 게임 중 「이 작품 설정」 (범위 고정 = 이 작품) */
    case 7: go(S_GKB, 0); break;
    case 8: open_cheat(); break;
    case 9: yn_open(S_GAME, YN_MAINMENU, phr_("pg_yn1"), phr_(can_auto ? "pg_yn2" : "pg_yn2_lost"), phr_("pg_yn3")); break;
    case 10: go(S_QUIT, 0); quitsel = (g_ui_panel_fn && g_ui_panel_fn()) ? 2 : 0; break;   /* v076ze: 아래 화면 확인창은 취소가 먼저 선택 */
    case 11: yn_open(S_GAME, YN_RESTART, phr_("pg_rs1"), phr_("pg_rs2"), phr_("pg_rs3")); break;   /* K-041b: 게임 재시작 확인 2택(기본=취소=아니오, yn_open ynsel=1) */
    case 12: if (!stage_next_label.empty()) a.t = A_NEXTSTAGE; break;
    }
}
