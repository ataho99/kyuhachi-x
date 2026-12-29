#pragma once
/* screens/touch.h -- S_TOUCH: 터치 8칸 키 재배정 (t859-K). S_PAD 맨 끝 줄에서 진입, scope 계승, 뒤로가기는 S_PAD.
 * 줄 구성 = 적용 범위 + 재배정 8줄(←→↑↓ Enter Esc Space Tab) + 고정 4줄(MENU/KBD/L/R, 표시만).
 * ○=키 고르기(S_PADKEY·S_KBPICK 재사용, 터치용 목록) · △=초기화(삭제=기본값) · ×=뒤로(S_PAD). */
inline void Ui::d_touch(Canvas & c) {
    if (!(in_game && c.xf() && g_ui_panel_fn && g_ui_panel_fn())) titlebar(c, phr_("터치 키 배치"));   /* K-391: 제목은 터치 키 배치 */
    std::map<std::string, std::string> wm; if (scope == 1 && env.touch_get && cur >= 0 && cur < (int)games.size()) env.touch_get(cur, wm);   /* 한 번만 읽는다 */
    auto val = [&](int i, bool & fw, bool & df) -> std::string {
        std::string k = touch_key(i); fw = false; df = false;
        auto it = wm.find(k); if (it != wm.end() && !it->second.empty()) { fw = true; return it->second; }
        auto g2 = gpad.find(k); if (g2 != gpad.end() && !g2->second.empty()) return g2->second;
        df = true; return touch_default(i); };
    if (in_game && c.xf() && g_ui_panel_fn && g_ui_panel_fn()) {   /* v076zn: 아래 화면 새 틀 */
        std::vector<PBRow> pr; { PBRow w; w.a = phr_("적용 범위"); w.b = scope == 1 ? phr_("scope_this") : phr_("전역"); w.hit = 0; w.tri = true; pr.push_back(w); }
        for (int i = 0; i < TOUCH_N; i++) { bool fw, df; std::string v = val(i, fw, df); PBRow w; w.a = std::string(fw ? "* " : "") + touch_row_name(i); w.b = pad_show(v); w.hit = i + 1; w.one = true; pr.push_back(w); }   /* K-391: 이름 왼쪽·지금 키 오른쪽 같은 크기 한 줄 */
        static const char * const FX2[4] = { "MENU", "KBD", "L", "R" };
        for (int i = 0; i < 4; i++) { PBRow w; w.a = FX2[i]; w.b = phr_("touch_fixed"); w.dim = true; w.hit = 9 + i; pr.push_back(w); }
        std::vector<std::string> hd; hd.push_back(phr_("터치 키 배치")); pb_draw(*this, c, pr, sel, hd, std::vector<std::string>()); return;
    }
    rbox(c, 16, 24, 288, 296, WH, phr_("터치 키 배치"));
    std::vector<std::string> r; r.push_back(phr_("적용 범위"));
    for (int i = 0; i < TOUCH_N; i++) { bool fw, df; val(i, fw, df); r.push_back(std::string(fw ? "* " : "  ") + fit(touch_row_name(i), 220)); }
    static const char * const FX[4] = { "MENU", "KBD", "L", "R" };
    for (int i = 0; i < 4; i++) r.push_back(std::string("  ") + fit(std::string(FX[i]) + " (" + phr_("touch_fixed") + ")", 220));
    std::vector<uint32_t> col(r.size(), 0u);
    rowlist(c, 40, 44, 256, 11, r, sel, 24, &col);
    rbox(c, 320, 24, 304, 296, WH, phr_("인포메이션"));
    const char * sc[] = { phr_("전역"), phr_("scope_this") }; choices(c, 344, 44, sc, 2, scope, WH, sel == 0);
    std::string ln;
    if (sel == 0) ln = phr_("전역=모든 작품, 이 작품=이 작품만. 작품 값이 우선.");
    else if (sel >= 1 && sel <= 8) { bool fw, df; std::string v = val(sel - 1, fw, df); ln = touch_row_name(sel - 1) + " → " + pad_show(v) + ((scope == 1 && !fw) ? (df ? phr_(" (기본)") : phr_(" (전역)")) : (scope == 0 && df ? phr_(" (기본)") : "")); }
    else ln = std::string(FX[sel - 9]) + " (" + phr_("touch_fixed") + ")";
    desc(c, 324, 44, { fit(dkey(ln), 560) });
    helpline(c, phr_("↑↓:선택, ←→:값, ○:키 고르기, ×:뒤로, △:출하 시 설정"));
}
inline void Ui::k_touch(UKey k, Act & a) {
    auto mv = [&](int & s, int cnt) { if (cnt < 1) cnt = 1; if (k == UK_UP) s = (s + cnt - 1) % cnt; else if (k == UK_DOWN) s = (s + 1) % cnt; };
    do { {
            mv(sel, 13);
            if (k == UK_LEFT || k == UK_RIGHT) {
                int d = (k == UK_RIGHT) ? 1 : -1;
                if (sel == 0) { scope_step(d); }
            } else if (k == UK_OK) {
                if (sel >= 1 && sel <= 8) open_touchkey(sel - 1);
            } else if (k == UK_TRI) {   /* 출하 시 설정: 이 범위의 터치 8줄을 모두 지움(삭제=기본값) */
                if (scope == 0) { for (int i = 0; i < TOUCH_N; i++) gpad.erase(touch_key(i)); }
                else if (cur >= 0 && cur < (int)games.size() && env.touch_set) { for (int i = 0; i < TOUCH_N; i++) env.touch_set(cur, touch_key(i), std::string()); }
                dirty = true; save_now = true; a.t = A_APPLY;
            } else if (k == UK_CANCEL) { if (touch_from_conf) { touch_from_conf = false; conf_grp = 5; go(S_CONF, rowidx(S_CONF, 42)); } else go(S_PAD, PAD_N + 1); }   /* K-390: 들어온 자리로 복귀 */
            break; }
    } while (0);
}
