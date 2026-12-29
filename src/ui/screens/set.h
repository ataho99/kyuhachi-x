#pragma once
#include "ui/screens/center.h"
/* screens/set.h -- build 5b-1: settings hub (screen / sound / control / system) and the in-game keyboard submenu. */
/* K-392: 첫 장 = 화면·소리·조작·속도·메뉴와 글꼴·시스템 (+조작 안내·정보, 이 작품 설정 초기화) */
static const char * k392_hub_name(int code) {
    switch (code) { case 0: return T("화면"); case 1: return T("소리"); case 2: return phr_("조작"); case 3: return T("속도"); case 4: return T("메뉴와 글꼴"); case 5: return T("시스템"); case 6: return T("조작 안내"); default: return T("정보·라이선스"); }
}
static std::string k392_hub_desc(int code) {
    switch (code) {
    case 0: return phr_("set_d0"); case 1: return phr_("set_d1"); case 2: return phr_("set_d2");
    case 3: return phr_("set_d5"); case 4: return phr_("set_d6");
    case 5: return T("시스템: 부팅·데이터 폴더·특별 설정·진단·조작 안내·정보를 정합니다.");
    case 6: return T("조작 방법 안내를 봅니다."); default: return T("버전·라이선스를 봅니다."); }
}
inline void Ui::d_set(Canvas & c) {
    const std::vector<int> hub = hub_items();
    if (pb_on(c, in_game)) {   /* v076zg: 아래 화면 공통 큰 칸 틀 — 설명은 칸 안 작은 둘째 줄 */
        const bool wk_ = scope_lock && scope == 1; std::vector<PBRow> r;
        for (size_t i = 0; i < hub.size(); i++) { PBRow w; w.a = k392_hub_name(hub[i]); w.b = k392_hub_desc(hub[i]); w.hit = (int)i; r.push_back(w); }
        if (scope == 1) { PBRow w; w.a = phr_("이 작품 설정 초기화"); w.b = phr_("이 작품 값을 전역 기본값으로 되돌립니다. 세이브는 그대로입니다."); w.hit = (int)hub.size(); r.push_back(w); }   /* K-390: 초기화를 첫 장 맨 끝으로 */
        std::vector<std::string> hd; hd.push_back(wk_ ? T("이 작품 설정") : phr_("set_title")); pb_draw(*this, c, r, sel, hd, std::vector<std::string>()); return;
    }
    titlebar(c, "");
    const bool wk = scope_lock && scope == 1;
    if (center_on(c)) {   /* K-092b 플랫(가운데): 허브 한 열 화면 중앙 */
        std::vector<std::string> m;
        for (size_t i = 0; i < hub.size(); i++) m.push_back(k392_hub_name(hub[i]));
        if (scope == 1) m.push_back(phr_("이 작품 설정 초기화"));   /* K-390 */
        const int X = 170, W = 300;
        for (size_t i = 0; i < m.size(); i++) {
            int yy = 90 + (int)i * 28; int bh = 22, by = yy - 3;
            { Hit ht = { X - 6, by, W, bh, (int)i, sel }; hits.push_back(ht); }
            bool sl = (int)i == sel;
            if (sl) text(c, X - 16, yy, "\xE2\x96\xB6", YL, NOBG);
            c.clip(X, by, W - 12, bh);
            if (sl) text(c, X, yy, m[i], YL, NOBG);
            else text(c, X, yy, fit(m[i], W - 12), center092b::CN_NAME, NOBG);
            c.unclip();
        }
        const int si = sel >= 0 && sel < (int)m.size() ? sel : 0;
        std::string info = (scope == 1 && si == (int)m.size() - 1) ? std::string(phr_("이 작품 값을 전역 기본값으로 되돌립니다. 세이브는 그대로입니다.")) : k392_hub_desc(hub[(size_t)std::min(si, (int)hub.size() - 1)]);
        center092c::cdesc(c, info, center092c::CN_DESC_Y);
        center092b::chelp(c, T("↑↓:선택  ○:결정"));
        return;
    }
    rbox(c, 16, 24, 288, 224, WH, wk ? T("이 작품 설정") : phr_("set_title"));
    std::vector<std::string> m;
    for (size_t i = 0; i < hub.size(); i++) m.push_back(k392_hub_name(hub[i]));
    if (scope == 1) m.push_back(phr_("이 작품 설정 초기화"));   /* K-390: 첫 장 맨 끝 */
    items(c, 40, 42, 256, m, sel, wk ? 28 : 28);
    info_box(c, 320, 24, 304, 224);
    const int si = sel >= 0 && sel < (int)m.size() ? sel : 0;
    { std::vector<std::string> dl_ = { (scope == 1 && si == (int)m.size() - 1) ? std::string(phr_("이 작품 값을 전역 기본값으로 되돌립니다. 세이브는 그대로입니다.")) : k392_hub_desc(hub[(size_t)std::min(si, (int)hub.size() - 1)]) }; if (wk) dl_.push_back(T("이 작품만 따로 정합니다. 바꾼 줄은 노랑 ● 입니다."));   /* t857 (#1858): 인포 칸 밖으로 넘치던 안내를 설명 칸 둘째 줄로 */
      desc(c, 264, 64, dl_); }
    helpline(c, phr_("set_help"));
}
inline void Ui::k_set(UKey k, Act & a) {
    (void)a;
    const bool wk = scope_lock && scope == 1;
    const std::vector<int> hub = hub_items();
    const int n = (int)hub.size() + (scope == 1 ? 1 : 0);   /* K-392: 이 작품 범위면 맨 끝에 초기화 줄 */
    if (k == UK_UP) sel = (sel + n - 1) % n;
    else if (k == UK_DOWN) sel = (sel + 1) % n;
    else if (k == UK_OK) {
        if (scope == 1 && sel == (int)hub.size()) { indiv_yn_open(S_SET, false); }   /* K-390: 이 작품 설정 초기화 */
        else if (sel >= 0 && sel < (int)hub.size()) {
            const int code = hub[(size_t)sel];
            if (code == 0) { scr_from = S_SET; conf_grp = 0; enter_screen_cfg(); go(S_SCREEN, 0); }
            else if (code == 6) go(S_HELP, 0);
            else if (code == 7) go(S_ABOUT, 0);
            else { conf_grp = code == 1 ? 1 : code == 2 ? 2 : code == 3 ? 16 : code == 4 ? 17 : 3; enter_conf_cfg(); go(S_CONF, 0); }
        }
    } else if (k == UK_CANCEL) {
        conf_grp = 0;
        if (wk) { scope_lock = 0; if (in_game) { scope = 0; go(S_GAME, 6); } else go(S_EXTRA, 1); }   /* 이 작품 설정에서 나오면 「이 작품」으로 */   /* K-060b #15: GAME 행 +1 */
        else { scope_lock = 0; if (in_game) go(S_GAME, 5); else go(S_MAIN, 0); }   /* K-060b #15: GAME 행 +1 */
    }
}
inline void Ui::d_gkb(Canvas & c) {
    if (pb_on(c, in_game)) {   /* v076zg */
        std::vector<PBRow> r; const std::string sp_ = "";
        auto add_ = [&](const std::string & a, const std::string & b, int h) { PBRow w; w.a = a; w.b = b; w.hit = h; r.push_back(w); };
        add_(phr_("gkb_keys"), "", 0); add_(phr_("gkb_kbd"), kb_vis ? phr_("gkb_on") : phr_("gkb_off"), 1); add_(phr_("gkb_btn"), kb_btn ? phr_("gkb_show") : phr_("gkb_hide"), 2);
        add_(phr_("gkb_sh"), kb_sh ? phr_("gkb_apply") : phr_("gkb_no"), 3); add_(phr_("gkb_shot"), "", 4); (void)sp_;
        std::vector<std::string> hd; hd.push_back(phr_("pg_kb")); pb_draw(*this, c, r, sel, hd, std::vector<std::string>()); return;
    }
    titlebar(c, "");
    rbox(c, 16, 24, 368, 224, WH, phr_("pg_kb"));
    const std::string sp = "  ";
    std::vector<std::string> a = { phr_("gkb_keys"),
        std::string(phr_("gkb_kbd")) + sp + (kb_vis ? phr_("gkb_on") : phr_("gkb_off")),
        std::string(phr_("gkb_btn")) + sp + (kb_btn ? phr_("gkb_show") : phr_("gkb_hide")),
        std::string(phr_("gkb_sh")) + sp + (kb_sh ? phr_("gkb_apply") : phr_("gkb_no")), phr_("gkb_shot") };
    items(c, 40, 46, 336, a, sel, 28);
    helpline(c, phr_("gkb_help"));
}
inline void Ui::k_gkb(UKey k, Act & a) {
    if (k == UK_UP) sel = (sel + 4) % 5;
    else if (k == UK_DOWN) sel = (sel + 1) % 5;
    else if (k == UK_OK) {
        if (sel == 0) go(S_KEYS, 0);
        else if (sel == 1) a.t = A_KBD;
        else if (sel == 2) a.t = A_KBBTN;
        else if (sel == 3) a.t = A_KBSH;
        else a.t = A_SHOT;
    } else if (k == UK_CANCEL) go(S_GAME, 7);   /* K-060b #15: GAME 행 +1 */
}
