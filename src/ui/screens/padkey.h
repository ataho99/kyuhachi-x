#pragma once
/* screens/padkey.h -- S8b: S_PADKEY screen. Code moved unchanged from kh_ui.h / screen_table.h (members of struct Ui, defined out of line). */
inline void Ui::d_padkey(Canvas & c) {
    const bool ist = pk_row >= TOUCH_PK;   /* t859-K: 터치 줄 키 고르기 */
    if (pb_on(c, in_game)) {   /* K-387: 아래 화면 큰 단추 꼴 (여러 열) */
        std::vector<PBRow> pr; std::string curv = ist ? touch_val(pk_row - TOUCH_PK) : pad_norm(pad_val(pk_row));
        { PBRow w; w.a = std::string(phr_("자판에서 고르기")) + " >"; w.hit = -330; w.col = CY; pr.push_back(w); }   /* K-390: 자판으로 들어가는 길 (첫 쪽 맨 앞) */
        for (size_t oi = 0; oi < pk_opts.size(); oi++) { const std::string & o = pk_opts[oi]; std::string lab = o.empty() ? ((scope == 1 && (pk_row < PAD_N || ist)) ? std::string(phr_(ist ? "전역 따름 (작품 값 지움)" : "map_follow")) : std::string(phr_("기본값")) + (ist ? std::string() : " (" + pad_show(pk_row < PAD_N ? pad_default(pk_row) : std::string("none")) + ")")) : pad_show(o); PBRow w; w.a = std::string(o == curv && !o.empty() ? "● " : "  ") + lab; w.hit = (int)oi; pr.push_back(w); }
        std::vector<std::string> hd = { phr_("키 고르기: ") + (ist ? touch_row_name(pk_row - TOUCH_PK) : (pk_row == 14 || pk_row == 15 ? pad_tag(pk_row) : pad_row_name(pk_row))) };
        std::vector<std::string> ft = { (scope == 1 ? (ist ? phr_("touch_save_this") : (pk_row < PAD_N ? phr_("map_this") : phr_("map_all"))) : phr_("map_all")), phr_("배정 없음 = 이 버튼은 아무 것도 보내지 않음") };
        if (!ist) ft.push_back(phr_("마우스 왼/오른 = 게임 마우스 버튼"));
        ft.push_back(phr_(kbt::g_dos ? "dos_keys" : "STOP COPY GRPH XFER NFER HELP 등 PC-98 키를 고를 수 있습니다."));
        pb_draw(*this, c, pr, sel, hd, ft, 2); return;
    }
    titlebar(c, "");
    rbox(c, 16, 24, 288, 296, WH, (phr_("키 고르기: ") + (ist ? touch_row_name(pk_row - TOUCH_PK) : (pk_row == 14 || pk_row == 15 ? pad_tag(pk_row) : pad_row_name(pk_row)))).c_str());
    std::vector<std::string> r; std::vector<uint32_t> col; std::string curv = ist ? touch_val(pk_row - TOUCH_PK) : pad_norm(pad_val(pk_row));
    for (auto & o : pk_opts) { std::string lab = o.empty() ? ((scope == 1 && (pk_row < PAD_N || ist)) ? std::string(phr_(ist ? "전역 따름 (작품 값 지움)" : "map_follow")) : std::string(phr_("기본값")) + (ist ? std::string() : " (" + pad_show(pk_row < PAD_N ? pad_default(pk_row) : std::string("none")) + ")")) : pad_show(o); r.push_back(std::string(o == curv && !o.empty() ? "● " : "  ") + fit(lab, 220)); col.push_back(0); }
    rowlist(c, 40, 48, 256, 9, r, sel, 24, &col);
    rbox(c, 320, 24, 304, 296, WH, phr_("인포메이션"));
    text(c, 340, 44, fit((ist ? touch_row_name(pk_row - TOUCH_PK) : (pk_row == 14 || pk_row == 15 ? pad_tag(pk_row) : pad_row_name(pk_row))) + ": " + (sel < (int)pk_opts.size() ? (pk_opts[sel].empty() ? std::string(phr_("기본")) : pad_show(pk_opts[sel])) : std::string("-")), 270), YL, K);
    text(c, 340, 74, fit((scope == 1 ? (ist ? phr_("touch_save_this") : (pk_row < PAD_N ? phr_("map_this") : phr_("map_all"))) : phr_("map_all")), 270), CY, K);
    text(c, 340, 104, phr_("배정 없음 = 이 버튼은"), WH, K);
    text(c, 340, 124, phr_("아무 것도 보내지 않음"), WH, K);
    if (!ist) text(c, 340, 154, phr_("마우스 왼/오른 = 게임 마우스 버튼"), WH, K);
    desc(c, 324, 44, { phr_(kbt::g_dos ? "dos_keys" : "STOP COPY GRPH XFER NFER HELP 등 PC-98 키를 고를 수 있습니다.") });
    helpline(c, phr_("pk_help2"));
}
inline void Ui::k_padkey(UKey k, Act & a) {
    auto mv = [&](int & s, int cnt) { if (cnt < 1) cnt = 1; if (k == UK_UP) s = (s + cnt - 1) % cnt; else if (k == UK_DOWN) s = (s + 1) % cnt; };
    do {
            if (k == UK_SQ) { kb_open(); break; }
            mv(sel, (int)pk_opts.size());
            if (k == UK_OK && sel < (int)pk_opts.size()) {
                const std::string o = pk_opts[sel]; const bool ist = pk_row >= TOUCH_PK;   /* t859-K */
                std::string key = ist ? touch_key(pk_row - TOUCH_PK) : pad_key(pk_row);
                if (ist) { if (scope == 1 && env.touch_set && cur >= 0 && cur < (int)games.size()) env.touch_set(cur, key, o); else { if (o.empty()) gpad.erase(key); else gpad[key] = o; } }
                else if (scope == 1 && pk_row < PAD_N) { if (env.pad_set && cur >= 0 && cur < (int)games.size()) env.pad_set(cur, key, o); }
                else { if (o.empty()) gpad.erase(key); else gpad[key] = o; }
                dirty = true; save_now = true; scr = pk_back(); sel = pad_sel_keep; lst_top = pad_top_keep;   /* K-389: 들어갔다 나와도 목록 첫 줄 그대로 */ a.t = A_APPLY;
            } else if (k == UK_CANCEL) { scr = pk_back(); sel = pad_sel_keep; lst_top = pad_top_keep; }   /* K-389 */
            break;
    } while (0);
}
