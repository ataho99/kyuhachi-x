#pragma once
/* screens/help.h -- S8b: S_HELP screen. Code moved unchanged from kh_ui.h / screen_table.h (members of struct Ui, defined out of line). */
/* 5b-4 (#479): help body symbols to Retroid labels (position + name), same rule as the pad screen */
static inline std::string help_btn(std::string s) {
#if defined(__ANDROID__)
    int m = g_lblcfg ? g_lblcfg : (gensei_padkind_v == 1 ? 2 : 1);
    if (m == 1) {
        s = help_rep(s, "\xE2\x97\x8B", "\xE2\x86\x92(A)");
        s = help_rep(s, "\xC3\x97", "\xE2\x86\x93(B)");
        s = help_rep(s, "\xE2\x96\xA1", "\xE2\x86\x90(Y)");
        s = help_rep(s, "\xE2\x96\xB3", "\xE2\x86\x91(X)");
        return s;
    }
#endif
    return kh_lbl(s);
}
inline void Ui::d_help(Canvas & c) {   /* t52i (B2·B3): 조작 안내 = 한 장 표. 배속은 「입력 → 동작」 표 */
    const bool pnl_ = in_game && c.xf() && g_ui_panel_fn && g_ui_panel_fn();   /* v076zn: 아래 화면 새 틀 */
    if (!pnl_) { titlebar(c, phr_("조작 안내"));
    rbox(c, 16, 24, 608, 344, WH, phr_("조작 안내")); }
    static const char * L[] = {
        phr_("패드    ○:결정(스페이스)  ×:취소(Esc)  □:빨리 넘김(CAPS)"),
        phr_("        △:메뉴(F12)  START:Enter  십자키/왼스틱:방향키"),
        phr_("배속    입력 → 동작"),
        phr_("        누르는 동안   R2 / F11"),
        phr_("        켜고 끄기     L3 / ScrollLock / Alt+F11"),
        phr_("        빨리 넘김     □ / CAPS  (글 넘기기)"),
        phr_("화면    Alt+Enter:전체화면  Alt+1/2/3:비율  Alt+S:셰이더"),
        phr_("        Alt+위/아래:곡면 세기  Alt+[ ]:창 배율"),
        phr_("저장    메뉴의 저장/불러오기, Alt+F5 / Alt+F9 는 슬롯 1"),
        phr_("키보드  그 밖의 키는 PC-98 키로 그대로 전달"),
        phr_("        F10 / 숫자 1-7 / KANA 는 메뉴의 「PC-98 키 보내기」로만 보냄"),
        phr_("help_menu4") };   /* K-060b B-02: 메뉴 여는 길 4개 유지 + 도움말 한 줄 */
    std::string ln[12]; for (int i = 0; i < 12; i++) ln[i] = L[i];
#if defined(__ANDROID__)
    /* #B4: 안드로이드는 윈도 Alt 키 안내(화면 2줄 · 저장 1줄)를 터치/패드 안내로 바꿈. 메뉴(△) = 일시정지 메뉴(F12), 설정 > 화면에 비율·셰이더·곡면 */
    ln[6] = phr_("화면    메뉴(△) > 설정 > 화면: 비율·셰이더·곡면·잔광");
    ln[7] = phr_("        터치: 메뉴 화면의 줄과 탭을 직접 눌러 고름");
    ln[8] = phr_("저장    메뉴(△)의 저장/불러오기 (슬롯 5칸)");
#endif
    if (pnl_) {   /* K-389: 아래 화면에서는 한 줄에 한 가지씩, 누르는 것 → 하는 일 꼴로 (빈칸·없는 글자 없음) */
        static const char * PL[] = {
            phr_("일시정지 메뉴 열기: 위 화면 버튼 · 아래 화면 줄 · 삼각형/F12 · SELECT+START"),   /* K-390: 여는 법 넷을 한 줄에 */
            phr_("정하기: 결정 버튼을 누릅니다"),
            phr_("뒤로 가기: 취소 버튼을 누릅니다"),
            phr_("줄 넘기기: 끌어서 넘깁니다"),
            phr_("빠르게 넘기기: 빨리 넘김 버튼을 누릅니다"),
            phr_("배속: 누르는 동안 R2 · F11"),
            phr_("배속 켜고 끄기: L3 · ScrollLock"),
            phr_("저장·불러오기: 메뉴에서 저장하고 불러옵니다"),
            phr_("PC-98 키 보내기: 메뉴에서 키를 골라 보냅니다"),
            phr_("비율·효과: 설정에서 정합니다") };
        std::vector<std::pair<std::string, uint32_t> > rl;
        for (size_t i = 0; i < sizeof(PL) / sizeof(PL[0]); i++) rl.push_back(std::make_pair(help_btn(std::string(PL[i])), i == 0 ? (uint32_t)CY : (uint32_t)WH));   /* K-390: 기기 버튼 이름(라벨 설정)을 따름 */
        pb_read(*this, c, phr_("조작 안내"), rl, phr_("○ 또는 ×:돌아가기")); return; }
    for (int i = 0; i < 12; i++) text(c, 40, 46 + i * 26, help_btn(ln[i]), ln[i][0] != ' ' ? CY : WH, K);   /* K-060b B-02: 12줄·피치 26 (상자 344 안에 들어감) */
    helpline(c, phr_("○ 또는 ×:돌아가기"));
}
inline void Ui::k_help(UKey k, Act & a) {
    do {
        if (k == UK_OK || k == UK_CANCEL) { g_rdpg = 0; conf_grp = 3; go(S_CONF, rowidx(S_CONF, 88)); }   /* K-393: 시스템 장의 조작 안내 줄로 */
        break;
    } while (0);
}
