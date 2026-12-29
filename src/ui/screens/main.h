#pragma once
#include "ui/screens/center.h"
/* screens/main.h -- S8a: S_MAIN screen. #1478 메뉴 개편 v1: 메인 5줄 (게임 시작 · 작품 선택 · 도구 · 설정 · 끝내기). K-098: 도구 줄 추가. 세이브 관리는 시작 팝업 4번째 줄, 이 작품은 작품 선택 맨 아래 줄로 옮김. */
inline void Ui::d_main(Canvas & c, int mode) {
    struct Fx_ { Fx_(bool on) { g_help_fix2 = on; } ~Fx_() { g_help_fix2 = false; } } fx_(mode != 3);   /* t855 틀 고정 */
    if (center_on(c) && (mode == 1 || mode == 2)) {   /* K-095: 확인창 뒤 배경도 가운데(기본 아님). Fx_ 중첩 회피용 저장/복원 */
        const bool svf_ = g_help_fix2;
        d_main(c, 0);
        g_help_fix2 = svf_;
    }
    if (mode == 0 && center_on(c)) {   /* K-095: 플랫(가운데) 메인에 정보(스샷+표+설명2줄)를 메뉴 옆에. 같은 함수(info_pane/desc_box) 재사용. K-099: 5줄에 맞춰 최근 실행을 아래로 (메뉴끝 180 → 제목 192 → 목록 214). K-101: 왼쪽 「메인메뉴」 제목 (인포메이션과 같은 y=28·WH·NOBG, 머리줄 0~16·메뉴 첫줄 57과 겹침 0) */
        titlebar(c, "");
        text(c, 24, 28, phr_("메인메뉴"), WH, NOBG);   /* K-101: 가운데 왼쪽 열 제목 (오른쪽 인포메이션 264,28 과 같은 높이·색·꼴) */
        const int msel = mainsel;
        const int X = 16, W = 200;   /* K-095 시안: 왼쪽 메뉴(16~216), 오른쪽 인포(256~624, info_pane 그대로) 옆에 */
        std::vector<std::string> m; menu_names(m);
        /* 메인 5줄 (K-098: 도구 추가) */
        for (size_t i = 0; i < m.size(); i++) {
            int yy = 60 + (int)i * mpitch(); int bh = 22, by = yy - 3;
            { Hit ht = { X - 6, by, W, bh, (int)i, msel }; hits.push_back(ht); }
            bool sl = (int)i == msel;
            if (sl) text(c, X - 16, yy, "\xE2\x96\xB6", YL, NOBG);
            c.clip(X, by, W - 12, bh);
            if (sl) text(c, X, yy, m[i], YL, NOBG);
            else text(c, X, yy, fit(m[i], W - 12), center092b::CN_NAME, NOBG);
            c.unclip();
        }
        std::vector<int> rc; recent_runs(rc);
        { std::string rl = phr_("최근 실행"); text(c, X + (W - tw(rl)) / 2, 192, rl, GY, NOBG); }
        if (rc.empty()) { std::string e = phr_("(아직 없음)"); text(c, X + (W - tw(e)) / 2, 214, e, GY, NOBG); }
        else {
            for (size_t k = 0; k < rc.size() && k < 3; k++) {
                int gi_ = rc[k]; int yy = 214 + (int)k * 22; int bh = 20, by = yy - 2;
                int idx = mbase() + (int)k;
                { Hit ht = { X - 6, by, W, bh, idx, msel }; hits.push_back(ht); }
                bool sl = idx == msel;
                const std::string full = kh_disp(games[gi_].title);
                std::string shown = fit(full, W - 12);
                if (sl) {
                    text(c, X - 16, yy, "\xE2\x96\xB6", YL, NOBG);
                    const int key = (int)scr * 4096 + msel * 16 + ((int)rc.size() & 15);
                    if (key != it_key) { it_key = key; it_since = ts_ms; }
                    int off = mq_calc(tw(full), W - 12, it_since);
                    text(c, X - off, yy, off ? full : shown, YL, NOBG);
                } else text(c, X, yy, shown, center092b::CN_NAME, NOBG);
            }
        }
        const int sv_cur = cur; int vg = cur; if (msel >= mbase() && msel - mbase() < (int)rc.size()) vg = rc[msel - mbase()];
        if (vg >= 0 && vg < (int)games.size()) cur = vg;
        info_pane(c, game(), cur);   /* K-095: 오른쪽 인포(스샷+표, 같은 함수) */
        {   /* 설명 2줄: 아래 상자(같은 desc_box 함수) */
            static const char * md0[] = { T("현재 작품을 이어하기(마지막 저장) 또는 처음부터 시작합니다. 세이브 관리도 여기서 합니다."), T("작품을 고릅니다. 고른 작품이 현재 작품이 됩니다. 이 작품의 설정도 목록 맨 아래에 있습니다."), T("도구 모음(MIDI 플레이어 등)을 엽니다. 뒤로는 메인으로 돌아옵니다."), T("전역 기본 설정(디스플레이·사운드·조작·실행환경)과 조작 안내·정보입니다."), T("설정을 저장하고 끝냅니다.") };
            const std::string hp = md0[mdi(msel)];
            const std::string kk0 = T("↑↓:선택, ○:결정, ×:취소, SELECT:이 작품");   /* K-105: 기본 모양과 같은 키 안내. UK_SELECT는 k_main에서 모드 무관 S_EXTRA행이라 동작함. 기본과 같은 문자열·같은 장치 번역(helpline식)으로 그린다 */
            desc_box(c, game(), hp, kk0);
            { std::string sp_ = help_common(kk0), sk_ = help_kbd(sp_);   /* helpline과 같은 장치 표기 */
              center092b::chelp(c, g_helpdev == 2 ? help_touch(kk0, false) : g_helpdev == 1 ? sk_ : kh_lbl(sp_)); }
        }
        cur = sv_cur;
        return;
    }
    if (mode != 3 && !(center_on(c) && (mode == 1 || mode == 2))) {
    titlebar(c, "");
    const bool fl_ = flat_on(c);   /* K-095: 플랫은 머리글(28~44)과 한 줄 띄워 겹침 없음. 기본은 픽셀 불변. K-099: 5줄에 맞춰 구분선·최근 실행을 아래로 */
    if (fl_) { rbox(c, 16, 24, 232, 272, WH, NULL); text(c, 24, 28, phr_("메인메뉴"), WH, NOBG); }   /* K-099: 플랫 제목을 머리줄(0~16)과 간격 (12→28). 기본 상자 모양 불변 */
    else rbox(c, 16, 24, 232, 272, WH, phr_("메인메뉴"));   /* t855 시안 v3: 왼쪽 상자 = 메뉴 5 + 최근 실행 3 (K-098) */
    const int msel = mode == 2 ? mi(S_QUIT) : mainsel;
    const int y0_ = fl_ ? 64 : 41, yR_ = fl_ ? 202 : 182, yL_ = fl_ ? 224 : 204, yL2_ = fl_ ? 224 : 204;
    const int ySep_ = fl_ ? 194 : 174;
    std::vector<std::string> m; menu_names(m); items(c, 30, y0_, 216, m, msel, mpitch());
    std::vector<int> rc; recent_runs(rc);
    if (!flat_on(c)) { c.rect(30, ySep_, 202, 1, GY); }   /* K-099: 기본 구분선도 5줄 아래로 (148→174). K-092 플랫: 구분선 없음 */
    else { c.rect(30, ySep_, 202, 1, GY); }   /* K-095: 플랫도 머리글과 구분되는 옅은 구분선. K-099: 171→194 */
    text(c, 30, yR_, phr_("최근 실행"), GY, K);
    if (rc.empty()) text(c, 30, yL_, phr_("(아직 없음)"), GY, K);
    else { std::vector<std::string> rn; for (int gi_ : rc) rn.push_back(games[gi_].title); items(c, 30, yL2_, 216, rn, msel, 22, NULL, mbase()); }
    const int sv_cur = cur; int vg = cur; if (msel >= mbase() && msel - mbase() < (int)rc.size()) vg = rc[msel - mbase()];
    if (vg >= 0 && vg < (int)games.size()) cur = vg;   /* 인포·설명은 고른 줄의 작품(최근 실행이면 그 작품)으로 그린다 */
    info_pane(c, game(), cur);
    static const char * md[] = { T("현재 작품을 이어하기(마지막 저장) 또는 처음부터 시작합니다. 세이브 관리도 여기서 합니다."), T("작품을 고릅니다. 고른 작품이 현재 작품이 됩니다. 이 작품의 설정도 목록 맨 아래에 있습니다."), T("도구 모음(MIDI 플레이어 등)을 엽니다. 뒤로는 메인으로 돌아옵니다."), T("전역 기본 설정(디스플레이·사운드·조작·실행환경)과 조작 안내·정보입니다."), T("설정을 저장하고 끝냅니다.") };
    { const std::string kk = T("↑↓:선택, ○:결정, ×:취소, SELECT:이 작품"); const std::string hp = md[mdi(msel)];
      const bool shown = desc_box(c, game(), hp, kk);
      if (mode == 0) { helpline(c, kk); if (shown) help_right(c, kk, hp); } }
    cur = sv_cur;
    }
    if (mode == 1 || mode == 3) {
        const UiGame * gm = game(); bool hs = has_save(gm); int bx, by; confirm_box(c, 400, 224, phr_("게임 시작"), bx, by);
        bool blk = gm && !blk_cur().empty();
        text(c, bx + 24, by + 24, gm ? ttl_fit(*gm, 352) : std::string(), blk ? GY : CY, K);
        std::vector<std::string> a = { hs ? phr_("이어하기   슬롯 ") + slot_lbl(gm->lastslot) + "  " + gm->slot[gm->lastslot].stamp : std::string(phr_("이어하기   (저장 없음)")), phr_("처음부터"), phr_(gm && gm_mach(*gm) == 3 ? "실행 파일 고르기" : "시스템 디스크만 부팅"), phr_("세이브 관리") };
        std::vector<bool> dm = { !hs || blk, blk, blk, false }; items(c, bx + 30, by + 60, 340, a, startsel, 26, &dm);
        if (blk) { text(c, bx + 24, by + 184, fit(phr_("실행 불가: ") + blk_cur(), 352), OR, K); }
        if (center_on(c)) center092b::chelp(c, T("↑↓:선택  ○:결정  ×:취소"));
        else helpline(c, phr_("↑↓:선택, ○:결정, ×:취소"));
    }
    if (mode == 2) d_quit(c);
}
inline void Ui::k_main(UKey k, Act & a) {
    do {
            if (k == UK_OK && mainsel >= mbase()) { std::vector<int> rc; recent_runs(rc); const int ri = mainsel - mbase(); if (ri < (int)rc.size()) { cur = rc[ri]; back = S_MAIN; startsel = has_save(game()) ? 0 : 1; start_ret = S_MAIN; go(S_START, 0); } }   /* t855: 최근 실행 = 그 작품 시작 팝업 (K-098: 5부터) */
            else if (k == UK_OK) {
                const int id = mid(mainsel);   /* K-404 */
                if (id == MID_TOOL) { if (tab != TAB_TOOL) gtab = tab; tab = TAB_TOOL; rebuild_vis(cur); pick = pos_of(cur); reorder = false; back = S_MAIN; go(S_PICK, 0); break; }   /* K-098: 메인 「도구」 = 도구 탭 내용 그대로, 뒤로 가면 메인 */
                static const Scr to[MID_QUIT + 1] = { S_START, S_PICK, S_PICK, S_PICK, S_PICK, S_SET, S_QUIT };
                if (to[id] == S_QUIT && !in_game) { a.t = A_QUIT; a.arg = 1; break; }   /* K-060b #12: 게임 밖 = 확인 없이 종료(저장할 게 없음) */
                back = S_MAIN; if (to[id] == S_SET) { conf_grp = 0; scope = 0; scope_lock = 1; enter_conf_cfg(); } if (to[id] == S_PICK) { if (msplit()) set_mach(id); pick = pos_of(cur); reorder = false; } if (to[id] == S_QUIT) quitsel = 0;
                if (to[id] == S_START && no_games()) { go(S_ADD, 0); break; }   /* K-409 */
                if (to[id] == S_START) { startsel = has_save(game()) ? 0 : 1; start_ret = S_MAIN; }
                go(to[id], 0);
            } else if (k == UK_CANCEL) { go(S_QUIT, 0); quitsel = 0; }
            else if (k == UK_SELECT) go(S_EXTRA, 0);
            break;
    } while (0);
}
