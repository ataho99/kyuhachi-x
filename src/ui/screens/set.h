#pragma once
#include "ui/screens/center.h"
/* screens/set.h -- build 5b-1: settings hub (screen / sound / control / system) and the in-game keyboard submenu. */
/* 메뉴 정리안 1안: 설정 = 전역 기본값 허브 (화면·소리·조작·시스템·셰이더 + 진단·조작 안내·정보). 「이 작품 설정」(범위 고정)에서는 앞 4줄만 */
inline void Ui::d_set(Canvas & c) {
    if (pb_on(c, in_game)) {   /* v076zg: 아래 화면 공통 큰 칸 틀 — 설명은 칸 안 작은 둘째 줄 */
        const bool wk_ = scope_lock && scope == 1; std::vector<PBRow> r;
        static const char * md_[] = { "set_d0", "set_d1", "set_d2" };
        std::vector<std::string> m_ = { T("화면"), T("소리"), T("조작"), T("시스템") }; if (!wk_) { m_.push_back(T("조작 안내")); m_.push_back(T("정보·라이선스")); }
        for (size_t i = 0; i < m_.size(); i++) { PBRow w; w.a = m_[i]; w.b = i == 3 ? std::string(T("시작 화면·언어·CPU 속도·배속·앱 아이콘·글꼴·진단")) : i == 4 ? std::string(T("조작 방법 안내를 봅니다.")) : i == 5 ? std::string(T("버전·라이선스를 봅니다.")) : std::string(phr_(md_[i])); w.hit = (int)i; r.push_back(w); }
        std::vector<std::string> hd; hd.push_back(wk_ ? T("이 작품 설정") : phr_("set_title")); pb_draw(*this, c, r, sel, hd, std::vector<std::string>()); return;
    }
    titlebar(c, "");
    const bool wk = scope_lock && scope == 1;
    if (center_on(c)) {   /* K-092b 플랫(가운데): 허브 한 열 화면 중앙 */
        std::vector<std::string> m = { T("화면"), T("소리"), T("조작"), T("시스템") };
        if (!wk) { m.push_back(T("조작 안내")); m.push_back(T("정보·라이선스")); }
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
        static const char * md[] = { "set_d0", "set_d1", "set_d2" };
        const int si = sel >= 0 && sel < (int)m.size() ? sel : 0;
        std::string info = si == 3 ? std::string(T("시스템: 시작 화면·언어·CPU 속도·배속·앱 아이콘·글꼴·진단")) : si >= 4 ? std::string(si == 4 ? T("조작 방법 안내를 봅니다.") : T("버전·라이선스를 봅니다.")) : std::string(phr_(md[si]));
        center092c::cdesc(c, info, center092c::CN_DESC_Y);
        center092b::chelp(c, T("↑↓:선택  ○:결정"));
        return;
    }
    rbox(c, 16, 24, 288, 224, WH, wk ? T("이 작품 설정") : phr_("set_title"));
    std::vector<std::string> m = { T("화면"), T("소리"), T("조작"), T("시스템") };   /* #1478: 허브 6줄 (앞 4줄 = 설정 페이지, 뒤 2줄 = 조작 안내·정보) */
    if (!wk) { m.push_back(T("조작 안내")); m.push_back(T("정보·라이선스")); }
    items(c, 40, 42, 256, m, sel, wk ? 28 : 28);
    info_box(c, 320, 24, 304, 224);
    static const char * md[] = { "set_d0", "set_d1", "set_d2" };
    static const char * md2[] = { T("조작 방법 안내를 봅니다."), T("버전·라이선스를 봅니다.") };
    const int si = sel >= 0 && sel < (int)m.size() ? sel : 0;
    { std::vector<std::string> dl_ = { si == 3 ? std::string(T("시스템: 시작 화면·언어·CPU 속도·배속·앱 아이콘·글꼴·진단")) : si >= 4 ? std::string(phr_(md2[si - 4])) : std::string(phr_(md[si])) }; if (wk) dl_.push_back(T("이 작품만 따로 정합니다. 바꾼 줄은 노랑 ● 입니다."));   /* t857 (#1858): 인포 칸 밖으로 넘치던 안내를 설명 칸 둘째 줄로 */
      desc(c, 264, 64, dl_); }
    helpline(c, phr_("set_help"));
}
inline void Ui::k_set(UKey k, Act & a) {
    (void)a;
    const bool wk = scope_lock && scope == 1; const int n = wk ? 4 : 6;
    if (k == UK_UP) sel = (sel + n - 1) % n;
    else if (k == UK_DOWN) sel = (sel + 1) % n;
    else if (k == UK_OK) {
        if (sel == 0) { scr_from = S_SET; enter_screen_cfg(); go(S_SCREEN, 0); }
        else if (sel == 4) go(S_HELP, 0);
        else if (sel == 5) go(S_ABOUT, 0);
        else { conf_grp = sel; enter_conf_cfg(); go(S_CONF, 0); }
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
