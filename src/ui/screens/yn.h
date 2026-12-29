#pragma once
#include "ui/screens/center.h"
/* screens/yn.h -- S8c: S_YN screen. Code moved unchanged from kh_ui.h (members of struct Ui, defined out of line). */
inline void Ui::d_yn(Canvas & c, Scr under) {
    if (yn_frames < 1000000) yn_frames++;   /* t854: 입력 잠금용 프레임 수 */
    if (!(in_game && c.xf() && g_ui_panel_fn && g_ui_panel_fn())) switch (under) { case S_EDIT: d_edit(c); break; case S_KEYSEQ: d_keyseq(c); break; case S_ENT: d_ent(c); break; case S_MAIN: d_main(c, 0); break; case S_ENTMENU: d_ent(c); break; case S_GAME: c.rect(0, 376, 640, 24, K); break; /* t853b #1647: 일시정지 상자를 뒤에 그리지 않는다(확인창과 겹침) */ case S_SAVE: d_save(c); break; case S_EXTRA: d_extra(c); break; case S_TIDY: d_tidy(c); break; case S_PICK: d_pick(c); break; default: break; }   /* K-342: 작품 목록에서 바로 시작할 때 */   /* t52e (#131): 게임 메뉴·슬롯·부가 위에도 확인창 */
    if (in_game && c.xf() && g_ui_panel_fn && g_ui_panel_fn()) {   /* v076zn #4102-19: 아래 화면 새 틀 확인창 — 본문 2줄+안내줄, 버튼 「취소 / <실행 이름>」 */
        g_pause_full = true; const int PHr = c.PH() > 200 ? c.PH() : 400; const int RX = c.ox, RW = (int)(640.0f * c.k), mg = 8, gp = 10;
        const int c2 = (RW - 2 * mg - gp) / 2; const int bh = PHr * 14 / 100, by0 = PHr * 66 / 100;
        auto put_ = [&](const std::string & s, int n, int cxr, int cyr, int maxw, uint32_t fg, uint32_t bg) { std::string t = pb_fitn(s, n, maxw); pb_text(c, cxr - tw(t) * n / 2, cyr - 8 * n, t, n, fg, bg); };
        std::vector<std::string> L; for (int i = 0; i < 3; i++) if (!yn_msg[i].empty()) { const std::vector<std::string> w = wrap_words(yn_msg[i], (RW - 2 * mg - 24) / 3); for (size_t j = 0; j < w.size(); j++) L.push_back(w[j]); }
        if (L.size() > 6) L.resize(6);
        const int lh = 54, y0 = RX >= 0 ? 150 : 150; for (size_t i = 0; i < L.size(); i++) put_(L[i], 3, RX + RW / 2, y0 + (int)i * lh, RW - 2 * mg, (int)i + 1 == (int)L.size() ? YL : WH, NOBG);
        const char * al = phr_("yn_a_run"); if (yn_act == YN_MAINMENU) al = phr_("pg_main"); else if (yn_act == YN_RESTART) al = phr_("pg_restart"); else if (yn_act == YN_DELSLOT || yn_act == YN_DELETE || yn_act == YN_PREDEL) al = phr_("yn_a_del"); else if (yn_act == YN_INDIVRESET || yn_act == YN_INDIVALL || yn_act == YN_DISKRESET || yn_act == YN_RESET) al = phr_("yn_a_reset");
        hits.clear(); ov::g_chit.clear();
        for (int b = 0; b < 2; b++) {
            const int idx = b == 0 ? 1 : 0; const bool on = ynsel == idx && g_curvis; const int X0 = RX + mg + b * (c2 + gp);
            const uint32_t line = b == 0 ? WH : 0xFF5A5A, fill = b == 0 ? 0x14323F : 0x2A0000;
            c.pfill(X0, by0, X0 + c2, by0 + bh, on ? line : fill); pb_ob(c, X0, by0, c2, bh, on ? (b == 0 ? K : WH) : line);
            put_(b == 0 ? std::string(phr_("취소")) : std::string(al), 3, X0 + c2 / 2, by0 + bh / 2, c2 - 24, on ? (b == 0 ? K : WH) : line, NOBG);
            Hit ht = { (int)floorf((float)(X0 - RX) / c.k), (int)floorf((float)by0 * 400.0f / (float)PHr), (int)ceilf((float)c2 / c.k), (int)ceilf((float)bh * 400.0f / (float)PHr), idx, ynsel }; hits.push_back(ht); }
        return;
    }
    g_pause_full = false;
    int bw = (yn_act == YN_INDIVRESET || yn_act == YN_INDIVALL) ? 600 : 520, bx, by;   /* t672 (#656): 420 -> 520 (영어 본문이 … 로 잘리던 것) · K-384: 개별 초기화 목록 줄은 600 */ std::vector<std::string> yl_; for (int i = 0; i < 3; i++) if (!yn_msg[i].empty()) { if (tw(yn_msg[i]) <= bw - 48) yl_.push_back(yn_msg[i]); else for (auto & w_ : wrap_words(yn_msg[i], bw - 48)) yl_.push_back(w_); }   /* K-420: long lines go on, the box grows; they used to end in "..." with the question cut off */
    const int yx_ = yl_.size() > 3 ? ((int)yl_.size() - 3) * 22 : 0; confirm_box(c, bw, 150 + yx_, phr_("확인"), bx, by);
    for (size_t i = 0; i < yl_.size(); i++) text(c, bx + 24, by + 22 + (int)i * 22, yl_[i], WH, K);
    const char * q[] = { yn_act == YN_SPECIAL ? T("특별 설정 사용") : phr_("예"), yn_act == YN_SPECIAL ? T("그냥 실행") : phr_("아니오") }; int cw = choices_w(q, 2); const int cx0 = bx + ((bw - cw) >> 1) + 4;
    choices(c, cx0, by + 100 + yx_, q, 2, ynsel, WH, false);
    hits.clear(); ov::g_chit.clear();   /* 4: 확인창 터치 - 예/아니오 두 칸만 받는다(뒤 화면 줄은 막음). 탭 = 위/아래 키 + 결정 */
    for (int i = 0, hx = cx0; i < 2; i++) { Hit ht = { i ? hx - 6 : hx - 82, by + 84 + yx_, tw(q[i]) + 90, 50, i, ynsel };   /* K-420: a finger is wider than the word; the two meet in the middle */ hits.push_back(ht); hx += tw(q[i]) + 16; }
    if (yn_act == YN_SPECIAL) { if (center_on(c)) center092b::chelp(c, T("←→:선택  ○:결정  ×:취소")); else helpline(c, T("←→:선택  ○:결정  ×:취소")); }
    else if (center_on(c)) center092b::chelp(c, T("←→:선택  ○:결정"));
    else helpline(c, phr_("←→:선택, ○:결정, ×:아니오"));
}
inline void Ui::k_yn(UKey k, Act & a) {
    do {
        if (yn_frames < yn_lock_frames && (k == UK_LEFT || k == UK_RIGHT || k == UK_UP || k == UK_DOWN)) break;   /* t854: 열린 직후 이어진 방향·터치 입력으로 예가 골라지지 않게 */
        const bool pn_ = in_game && g_ui_panel_fn && g_ui_panel_fn() && g_pause_full;   /* v076zq #4102-30: 아래 화면 새 틀 확인창 = 왼쪽 취소 · 오른쪽 실행. 방향 줄 뒤에 else 로 이어져 결정·취소가 안 타던 것을 갈라 놓음 */
        if (k == UK_LEFT || k == UK_UP || k == UK_RIGHT || k == UK_DOWN) {
            if (pn_) { if (k == UK_LEFT || k == UK_DOWN) ynsel = 1; else ynsel = 0; }
            else { if (k == UK_LEFT || k == UK_UP) ynsel = 0; else ynsel = 1; }
        }
        else if (k == UK_OK) { if (ynsel == 0 || yn_act == YN_SPECIAL) a = yn_do(); else if (yn_act == YN_DATADIR_FIRST) { kha_datadir_first_no(); scr = yn_ret; } else scr = yn_ret; }   /* K-171b-fix3 ④: 첫 묻기 아니오도 기록(다시 묻지 않음) */
        else if (k == UK_CANCEL) { if (yn_act == YN_DATADIR_FIRST) kha_datadir_first_no(); scr = yn_ret; }   /* K-171b-fix3 ④: 첫 묻기 ×도 기록 */
        break;
    } while (0);
}
