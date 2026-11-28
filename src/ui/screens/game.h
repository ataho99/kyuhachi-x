#pragma once
/* screens/game.h -- pause menu (build 5b-1: 8 lines; settings hub, keyboard submenu, 8-slot save / load screen). */
inline void Ui::d_game(Canvas & c) {
    /* the host lays the game picture underneath (draw does not clear it) */
    const int exr = stage_next_label.empty() ? 0 : 22;
    if (!c.bgfill) c.rect(40, 8, 560, 366, K); rbox(c, 48, 12, 544, 358, WH, phr_("pg_title"));   /* v076t: 상자를 화면 폭에 가깝게 */   /* t822: 줄 하나 늘어 상자 22px 키움 */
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
    case 9: go(S_QUIT, 0); quitsel = 0; break;
    case 10: if (!stage_next_label.empty()) a.t = A_NEXTSTAGE; break;
    }
}
