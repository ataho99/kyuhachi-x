#pragma once
#include "ui/screens/center.h"
/* screens/save.h -- S8b: S_SAVE screen. Code moved unchanged from kh_ui.h / screen_table.h (members of struct Ui, defined out of line). */
inline void Ui::d_save(Canvas & c) {
    const int dfi_ = sv_dfi(), sp_ = sv_rows() > 9 ? 26 : 30;   /* K-415: the last row is not a slot */
    if (pb_on(c, in_game)) {   /* v076zg: 아래 화면 공통 큰 칸 틀 — 슬롯 5칸(비어 있음은 칸 안 둘째 줄) */
        const UiGame * gp_ = game(); std::vector<PBRow> r;
        for (int i = 0; i < sv_rows(); i++) { const SlotInfo * s_ = gp_ && i != dfi_ ? &gp_->slot[i] : NULL; const bool u = s_ && s_->used; PBRow w; w.a = i == dfi_ ? std::string(phr_("df_title")) : slot_name(i); w.b = i == dfi_ ? std::string(phr_("df_row2")) : (sv_arm == i && save_mode) ? std::string(phr_("sv_over")) : (u ? s_->stamp : std::string(phr_("(비어 있음)"))); w.dim = in_game && save_mode && i == 0; w.br = u && !(sv_arm == i && save_mode); w.br = u && !(sv_arm == i && save_mode);   /* v076zh: 이름은 항상 밝게, 빈 칸은 둘째 줄 문구로만 구별 */ w.hit = i; r.push_back(w); }
        std::vector<std::string> hd; hd.push_back(save_mode ? phr_("pt_save") : phr_("pt_load"));   /* v076zi #4096-1: 제목 = 단추 이름 (세이브 / 로드) */
        pb_draw(*this, c, r, slotsel, hd, std::vector<std::string>()); return;
    }
    titlebar(c, (in_game && save_mode) ? phr_("pt_save") : (in_game ? phr_("pt_load") : phr_("세이브 관리")));
    const UiGame * gm = game();
    if (center_on(c)) {   /* K-092b 플랫(가운데): 슬롯 한 열 화면 중앙. 인포 칸 대신 선택 슬롯 정보를 설명 줄로 */
        const int X = 110, W = 420;   /* 110..530, 중심 320 */
        for (int i = 0; i < sv_rows(); i++) {
            int yy = 60 + i * sp_; const SlotInfo * si0 = gm && i != dfi_ ? &gm->slot[i] : NULL; bool u = si0 && si0->used;
            std::string s = i == dfi_ ? std::string(phr_("df_title")) : slot_name(i) + "   " + (u ? si0->stamp : phr_("(비어 있음)"));
            s = fit(s, W - 12);
            if (!(in_game && save_mode && i == 0)) { Hit ht = { X - 6, yy - 7, W, sp_, i, slotsel }; hits.push_back(ht); }
            if (i == slotsel) { text(c, X - 16, yy, "\xE2\x96\xB6", YL, NOBG); text(c, X, yy, s, YL, NOBG); }
            else text(c, X, yy, s, u && !(in_game && save_mode && i == 0) ? center092b::CN_NAME : GY, NOBG);
        }
        if (sv_arm == slotsel && in_game && save_mode) center092c::cdesc(c, phr_("sv_over"), center092c::CN_DESC_Y);
        else {
            const SlotInfo * si = gm && slotsel != dfi_ ? &gm->slot[slotsel] : NULL;
            std::string info;
            if (si && si->used) {
                std::string sz = std::to_string(si->bytes / 1048576) + "." + std::to_string((si->bytes / 104858) % 10) + "MB";
                std::string d0 = si->da.empty() ? gm->disk[0] : si->da;
                std::string d1 = si->db.empty() ? gm->disk[1] : si->db;
                info = si->stamp + "  ·  " + sz;
                if (!d0.empty()) info += "  ·  " + fit_tail(kh_disp(d0), 200);
                if (!d1.empty()) info += "  ·  " + fit_tail(kh_disp(d1), 200);
            } else info = phr_(slotsel == dfi_ ? "df_row2" : "비어 있는 슬롯입니다.");
            center092c::cdesc(c, info, center092c::CN_DESC_Y);
        }
        center092b::chelp(c, T("↑↓:선택  ○:결정  ×:취소")); if (slotsel != dfi_) help_btns(c, phr_("↑↓:선택, ○:불러오기, △:삭제, ×:취소"));
        return;
    }
    rbox(c, 16, 24, 288, 296, WH, gm ? ttl_suf(*gm, phr_("슬롯"), 256).c_str() : phr_("슬롯"));
    for (int i = 0; i < sv_rows(); i++) {
        int yy = 44 + i * sp_; const SlotInfo * si = gm && i != dfi_ ? &gm->slot[i] : NULL; bool u = si && si->used;
        std::string s = i == dfi_ ? std::string(phr_("df_title")) : slot_name(i) + "   " + (u ? si->stamp : phr_("(비어 있음)"));
        if (!(in_game && save_mode && i == 0)) hits.push_back(Hit(34, yy + 8 - sp_ / 2, 256, sp_, i, slotsel));   /* K-420: the automatic slot cannot be saved into */
        if (i == slotsel && flat_on(c)) { text(c, 24, yy, "\xE2\x96\xB6", YL, NOBG); text(c, 40, yy, s, YL, NOBG); }   /* K-092 플랫: 반전 막대 없음 */
        else if (i == slotsel) { c.rect(34, yy - 3, 256, 22, WH); text(c, 40, yy, s, K, WH); } else text(c, 40, yy, s, u && !(in_game && save_mode && i == 0) ? CY : GY, K);
    }
    if (sv_arm == slotsel && in_game && save_mode) text(c, 40, 192, phr_("sv_over"), YL, K);
    rbox(c, 320, 24, 304, 296, WH, phr_("인포메이션"));
    const SlotInfo * si = gm && slotsel != dfi_ ? &gm->slot[slotsel] : NULL;
    if (si && si->used) {
        const bool k103sq_ = (this->g.menu_ar == 1); const int k103cw_ = k103sq_ ? 256 : 214, k103ch_ = k103sq_ ? 133 : 134, k103cx_ = 344 + (256 - k103cw_) / 2, k103cy_ = 44 + (160 - k103ch_) / 2;   /* K-103 두 판 모두 화면 16:10: 4:3판 256x133(눌리면 16:10), 16:10 정본 214x134(직행 16:10). */
        c.rect(k103cx_ - 1, k103cy_ - 1, k103cw_ + 2, k103ch_ + 2, GY); c.rect(k103cx_, k103cy_, k103cw_, k103ch_, K); if (!si->th.empty()) blit_fit(c, si->th.data(), si->tw_, si->th_, k103cx_, k103cy_, k103cw_, k103ch_);   /* #M3: 비율 유지 */ else sample_picture(c, k103cx_, k103cy_, k103cw_, k103ch_, k103sq_);
        std::string l[4] = { phr_("저장 시각  ") + si->stamp, phr_("상태 파일  ") + std::to_string(si->bytes / 1048576) + "." + std::to_string((si->bytes / 104858) % 10) + "MB", si->da.empty() ? gm->disk[0] : si->da, si->db.empty() ? gm->disk[1] : si->db };
        for (int i = 0; i < 4; i++) if (!l[i].empty()) text(c, 344, 214 + i * 20, l[i], WH, K);
    } else text(c, 344, 120, phr_(slotsel == dfi_ ? "df_row2" : "비어 있는 슬롯입니다."), slotsel == dfi_ ? WH : GY, K);
    desc(c, 328, 44, { in_game ? (save_mode ? phr_("sv_desc_save") : slotsel == 5 ? phr_("sv_desc_before") : slotsel == 6 ? phr_("sv_desc_before2") : phr_("sv_desc_load")) : phr_(slotsel == dfi_ ? "df_desc" : "선택한 슬롯에서 이어서 시작합니다.") }, -1, in_game ? (save_mode ? phr_("sv_help_save") : phr_("↑↓:선택, ○:불러오기, △:삭제, ×:취소")) : phr_(slotsel == dfi_ ? "df_help1" : "↑↓:선택, ○:불러오기, △:삭제, ×:취소"));
    helpline(c, in_game ? (save_mode ? phr_("sv_help_save") : phr_("↑↓:선택, ○:불러오기, △:삭제, ×:취소")) : phr_(slotsel == dfi_ ? "df_help1" : "↑↓:선택, ○:불러오기, △:삭제, ×:취소"));
}
inline void Ui::k_save(UKey k, Act & a) {
    do {
        if (k != UK_OK) sv_arm = -1;
        if (k == UK_OK && slotsel == sv_dfi()) { df_open(); break; }
        if (k == UK_OK && in_game && save_mode && slotsel == 0) break;   /* K-409: 자동 칸은 앱이 나갈 때 덮는 자리라 세이브에서 고르지 못한다 */
        if (k == UK_OK && in_game && save_mode) { const UiGame * gq = game(); if (gq && slotsel >= 0 && slotsel < 5 && gq->slot[slotsel].used && sv_arm != slotsel) { sv_arm = slotsel; break; } sv_arm = -1; a.t = A_SAVE; a.game = cur; a.slot = slotsel; }
        else if (k == UK_OK) { if (!in_game && !blk_cur().empty()) { startsel = 1; start_ret = S_MAIN; go(S_START, 1); break; } a.t = A_LOAD; a.game = cur; a.slot = slotsel; }   /* t48b2 (#632): 메뉴에서 슬롯 불러오기도 block 이면 같은 「게임 시작」 팝업(사유 표시)으로 막는다. 게임 안(in_game)은 이미 돌고 있어 해당 없음 */
        else if (k == UK_TRI) { const UiGame * gm0 = game(); if (gm0 && slotsel >= 0 && slotsel < 5 && gm0->slot[slotsel].used) yn_open(S_SAVE, YN_DELSLOT, phr_("슬롯 ") + slot_lbl(slotsel) + phr_("의 저장을 지웁니다."), phr_("지운 저장은 되돌릴 수 없습니다."), phr_("지울까요?"), slotsel); }   /* t52e (#131 ②) */
        else if (k == UK_CANCEL) { if (!in_game && save_from_start) { save_from_start = false; startsel = 3; go(S_START, 3); } else { go(in_game ? S_GAME : S_MAIN, 0); if (in_game) sel = save_mode ? 2 : 3; } }   /* K-060b #15: GAME 행 +1 */
        break;
    } while (0);
}
