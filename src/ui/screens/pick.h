#pragma once
#include "ui/screens/center.h"
/* screens/pick.h -- S8a: S_PICK screen (v0.6.8 A2 레이아웃: 목록 192 폭 · 인포 408 폭 · 타이틀 캡처 224x140 y66 고정(#M3·#M5, 비율 유지) · 제목 한 줄+흐르기(#M5) · 좌우 상자 세로 길이 동일). K-098: 탭 4개(전체·즐겨찾기·최근·패치, 도구 제외). Members of struct Ui, defined out of line. */
inline void Ui::d_pick(Canvas & c) {
    struct Fx_ { Fx_() { g_help_fix2 = true; } ~Fx_() { g_help_fix2 = false; } } fx_;   /* t855 틀 고정: 키 도움말 두 줄 자리 고정 */
    if (center_on(c)) {   /* K-092b 플랫(가운데): 탭·목록 한 열 화면 중앙 */
        titlebar(c, tab == TAB_TOOL ? phr_("tab_s_tool") : list_name());
        { int x0 = 26; std::string nms[4];
          const int LIM = 222;
          auto setn = [&](int mode) { for (int t = 0; t < 4; t++) { std::string b = tab_name(t); if (mode >= 1) { static const char * sk[4] = { "tab_s_all", "tab_s_fav", "tab_s_rec", "tab_s_pat" }; const char * sn = phr_(sk[t]); if (strcmp(sn, sk[t]) != 0) b = sn; } nms[t] = b; } };
          int pd_ = 8; auto tot = [&]() { int s = 0; for (int t = 0; t < 4; t++) s += tw(nms[t]) + pd_ + 2; return s - 2; };
          for (int mode = 0; mode <= 3; mode++) { pd_ = mode >= 3 ? 4 : 8; setn(mode); if (tot() <= 560) break; }
          int totw = tot(); int x = 320 - totw / 2;
          for (int t = 0; t < 4 && tab != TAB_TOOL; t++) { const std::string & nm = nms[t]; int w = tw(nm) + pd_;
              if (t == tab) text(c, x + 2, 45, nm, YL, NOBG);
              else text(c, x + 2, 45, nm, CY, NOBG);
              { Hit th_ = { x - 2, 42, w, 21, -100 - t, pick }; hits.push_back(th_); }
              x += w + 2; } (void)x0; }
        int nv = (int)vis.size(), n = nv + (tab == TAB_TOOL ? 0 : 2);
        if (pick != pick_seen) { pick_seen = pick; pick_since = ts_ms; }
        const int VIS = 9, PT = 24, LX = 213, LWD = 214, AVAIL = 194, Y0 = 70; int top = pick - 4; if (top > n - VIS) top = n - VIS; if (top < 0) top = 0;
        for (int k = 0; k < VIS && top + k < n; k++) {
            int i = top + k, yy = Y0 + k * PT; bool add = i >= nv; int gi = add ? -1 : vis[i]; const bool ownr = i == nv + 1;
            bool d = !add && !blk_row(gi).empty(), fv = !add && games[gi].fav; int wn = add ? 0 : row_warn(gi);
            const std::string pl_ = (add || ownr) ? std::string() : games[gi].plang; std::string bl_; for (char ch_ : pl_) bl_ += (char)toupper((unsigned char)ch_); if (bl_.size() > 2) bl_.resize(2);
            const int bw_ = bl_.empty() ? 0 : tw(bl_) + 6;
            int s0 = fv ? 16 : 0, ww = wn ? 16 : 0, av = AVAIL - s0 - ww - (bw_ ? bw_ + 2 : 0); std::string full = ownr ? std::string(phr_("이 작품  >")) : add ? std::string(phr_("+ 작품 추가")) : kh_disp(games[gi].title); bool sl = i == pick;
            { Hit ht = { LX - 8, yy - 3, LWD + 2, 22, i, pick }; hits.push_back(ht); }
            if (sl) text(c, LX - 16, yy, "\xE2\x96\xB6", d ? GY : YL, NOBG);
            if (fv) text(c, LX, yy, "★", sl ? YL : YL, NOBG);
            if (wn) text(c, LX + AVAIL - 16, yy, "※", OR, NOBG);
            if (bw_) { const int bx_ = LX + AVAIL - ww - bw_; text(c, bx_ + 3, yy, bl_, sl ? CY : K, NOBG); }
            c.clip(LX + s0, yy - 3, av, 22);
            { std::string shown = add ? full : ttl_fit(games[gi], av);
              if (sl) { const std::string ft = add ? full : kh_disp(games[gi].title); const int o_ = mq_calc(tw(ft), av, pick_since); text(c, LX + s0 - o_, yy, o_ ? ft : shown, d ? GY : YL, NOBG); } else text(c, LX + s0, yy, shown, d ? GY : center092b::CN_NAME, NOBG); }
            c.unclip();
        }
        if (top > 0) { std::string u = "↑"; text(c, 320 - tw(u)/2, 52, u, CY, NOBG); } if (top + VIS < n) { std::string dd = "↓"; text(c, 320 - tw(dd)/2, 286, dd, CY, NOBG); }
        if (pick == nv + 1) { center092b::cdesc(c, phr_("이 작품  >: 현재 작품의 실행 방법 · 이 작품 설정 · 언어 · 즐겨찾기"), center092c::CN_DESC_Y); center092b::chelp(c, T("↑↓:선택  ○:결정  ×:취소")); return; }
        if (pick >= nv) { center092b::cdesc(c, std::string(phr_("+ 작품 추가: 이미지 파일 · 폴더 · 게임 폴더 지정.")), center092c::CN_DESC_Y); center092b::chelp(c, T("↑↓:선택  ○:결정  ×:취소")); return; }
        int gi = vis[pick]; const UiGame & gb = games[gi];
        { std::string ev; { int ei = row_ent(gi); if (ei < 0) ev = phr_("자동 판정"); else { std::vector<int> v = tvents(gi); int idx = 0; for (size_t q = 0; q < v.size(); q++) if (v[q] == ei) idx = (int)q; ev = std::string(phr_(gb.ents[ei].label.c_str())) + " (" + std::to_string(idx+1) + "/" + std::to_string((int)v.size()) + ")"; } }
          std::string info = kh_disp(gb.title) + "  ·  " + (gb.company.empty() ? std::string("-") : gb.company) + "  ·  " + ev;
          center092b::cdesc(c, info, center092c::CN_DESC_Y); }
        center092b::chelp(c, T("↑↓:선택  ○:결정  ×:취소"));
        return;
    }
    titlebar(c, tab == TAB_TOOL ? phr_("tab_s_tool") : list_name());
    std::string bt = tab == TAB_TOOL ? std::string(phr_("tab_s_tool")) : (msplit() && mach ? std::string(flat_on(c) && g_helpdev == 2 ? "     " : "") + list_name() + "  " : std::string()) + std::string(sortfav ? "★" : "") + sort_name(sortm) + (reorder ? phr_("  [순서 이동]") : "");   /* t851: 「작품 선택」 머리말은 위 제목줄에 이미 있어 뺀다 */
    rbox(c, 16, 24, 232, 272, WH, bt.c_str());
    { int x = 26; std::string nms[4];
      const int LIM = 222;   /* 목록 상자 192 폭 안쪽 (x 26 ~ 198). t851: 탭 폭 = 글자폭+8, 간격 2 를 정확히 더해 넘치면 단계별로 줄인다. K-098: 4개 */
      auto setn = [&](int mode) { for (int t = 0; t < 4; t++) { std::string b = tab_name(t); if (mode >= 1) { static const char * sk[4] = { "tab_s_all", "tab_s_fav", "tab_s_rec", "tab_s_pat" }; const char * sn = phr_(sk[t]); if (strcmp(sn, sk[t]) != 0) b = sn; }
              nms[t] = b; } };   /* v076zu #4102-47: 탭 이름에 개수를 붙이지 않는다 */
      int pd_ = 8;
      auto tot = [&]() { int s = 0; for (int t = 0; t < 4; t++) s += tw(nms[t]) + pd_ + 2; return s - 2; };
      for (int mode = 0; mode <= 3; mode++) { pd_ = mode >= 3 ? 4 : 8; setn(mode); if (tot() <= LIM) break; }
      if (g_ovf_on) ovf_box(16, 42, 232, 24);
      for (int t = 0; t < 4 && tab != TAB_TOOL; t++) { const std::string & nm = nms[t]; int w = tw(nm) + pd_; if (t == tab && flat_on(c)) text(c, x + 2, 45, nm, YL, NOBG);   /* K-092 플랫 */
            else if (t == tab) { c.rect(x - 2, 42, w, 21, WH); text(c, x + 2, 45, nm, K, WH); } else text(c, x + 2, 45, nm, CY, K); { Hit th_ = { x - 2, 42, w, 21, -100 - t, pick }; hits.push_back(th_); }   /* v076zv #4795: 탭 터치 — i = -100-탭번호 */
 x += w + 2; } ovf_nobox(); }
    int nv = (int)vis.size(), n = nv + (tab == TAB_TOOL ? 0 : 2);   /* #1478: nv = 작품 추가 · nv+1 = 이 작품 ▶ */
    if (pick != pick_seen) { pick_seen = pick; pick_since = ts_ms; }
    const int VIS = 9, PT = 24, LX = 32, LWD = 214, AVAIL = 194, Y0 = 70; int top = pick - 4; if (top > n - VIS) top = n - VIS; if (top < 0) top = 0;
    for (int k = 0; k < VIS && top + k < n; k++) {
        int i = top + k, yy = Y0 + k * PT; bool add = i >= nv; int gi = add ? -1 : vis[i]; const bool ownr = i == nv + 1;
        bool d = !add && !blk_row(gi).empty(), fv = !add && games[gi].fav; int wn = add ? 0 : row_warn(gi);
        const std::string pl_ = (add || ownr) ? std::string() : games[gi].plang; std::string bl_; for (char ch_ : pl_) bl_ += (char)toupper((unsigned char)ch_); if (bl_.size() > 2) bl_.resize(2);
        const int bw_ = bl_.empty() ? 0 : tw(bl_) + 6;   /* #4102-47: 패치 언어 뱃지 [KO] [EN] … - 원판은 없음 */
        int s0 = fv ? 16 : 0, ww = wn ? 16 : 0, av = AVAIL - s0 - ww - (bw_ ? bw_ + 2 : 0); std::string full = ownr ? std::string(phr_("이 작품  >")) : add ? std::string(phr_("+ 작품 추가")) : kh_disp(games[gi].title); bool sl = i == pick;
        { Hit ht = { LX - 8, yy - 3, LWD + 2, 22, i, pick }; hits.push_back(ht); }   /* t55a */
        if (sl && flat_on(c)) text(c, LX - 16, yy, "\xE2\x96\xB6", d ? GY : YL, NOBG);   /* K-092 플랫: 반전 막대 없음 */
        if (sl && !flat_on(c)) c.rect(LX - 8, yy - 3, LWD + 2, 22, d ? GY : WH);
        if (fv) text(c, LX, yy, "★", sl ? (flat_on(c) ? YL : K) : YL, sl ? (flat_on(c) ? NOBG : (d ? GY : WH)) : K);
        if (wn) text(c, LX + AVAIL - 16, yy, "※", sl ? (flat_on(c) ? OR : K) : OR, sl ? (flat_on(c) ? NOBG : (d ? GY : WH)) : K);
        if (bw_) { const int bx_ = LX + AVAIL - ww - bw_; if (!flat_on(c)) c.rect(bx_, yy + 1, bw_, 16, sl ? K : CY); text(c, bx_ + 3, yy, bl_, sl ? (flat_on(c) ? CY : (d ? GY : WH)) : K, sl ? (flat_on(c) ? NOBG : K) : CY); }   /* K-092 플랫: 뱃지 상자 없음 */
        c.clip(LX + s0, yy - 3, av, 22);
        { std::string shown = add ? full : ttl_fit(games[gi], av);   /* 글자 단위로 자르고 …  (선택 줄도 같은 방식 - 반쪽 글자가 보이지 않게) */
          if (sl) { const std::string ft = add ? full : kh_disp(games[gi].title); const int o_ = mq_calc(tw(ft), av, pick_since); text(c, LX + s0 - o_, yy, o_ ? ft : shown, flat_on(c) ? (d ? GY : YL) : K, flat_on(c) ? NOBG : (d ? GY : WH)); } else text(c, LX + s0, yy, shown, d ? GY : CY, flat_on(c) ? NOBG : K); }   /* t851: 선택 줄은 길면 흐른다 (인포 제목과 같은 규칙) · K-092 플랫 */
        c.unclip();
    }
    if (top > 0) text(c, 232, 30, "↑", CY, K); if (top + VIS < n) text(c, 232, 278, "↓", CY, K);
    if (pick == nv + 1) {   /* #1478: 이 작품 ▶ */
        rbox(c, 256, 24, 368, 272, WH, phr_("인포메이션"));
        const UiGame * og = game(); text(c, 272, 48, og ? ttl_fit(*og, 336) : std::string(), CY, K);
        { const std::vector<std::string> w_ = wrap_text(phr_("이 작품의 실행 방법·설정·언어·즐겨찾기·") + std::string(" ") + phr_("슬롯 규칙·디스크를 처음으로 (게임 안 세이브 지움)를 엽니다."), 336, 3); for (size_t q_ = 0; q_ < w_.size(); q_++) text(c, 272, 78 + (int)q_ * 20, w_[q_], WH, K); }
        const std::string kk = phr_("↑↓:선택, ○:이 작품 화면, ×:취소");
        desc_box(c, NULL, phr_("이 작품  >: 현재 작품의 실행 방법 · 이 작품 설정 · 언어 · 즐겨찾기"), kk); helpline(c, kk); return;
    }
    if (pick >= nv) {
        rbox(c, 256, 24, 368, 272, WH, phr_("인포메이션"));
        text(c, 272, 48, phr_("새 작품을 등록합니다."), YL, K);
        text(c, 272, 78, phr_("이미지 파일(zip 포함)이나 폴더를"), WH, K); text(c, 272, 98, phr_("고르면 형식과 구조를 판정해"), WH, K); text(c, 272, 118, phr_("자동으로 등록합니다."), WH, K);
        text(c, 272, 158, phr_("게임 폴더를 지정해 두면 켤 때마다"), CY, K); text(c, 272, 178, phr_("새 작품을 찾아 자동 등록합니다."), CY, K);
        const std::string kk = phr_("↑↓:선택, ○:작품 추가 화면, ×:취소");
        desc_box(c, NULL, std::string(phr_("+ 작품 추가: 이미지 파일 · 폴더 · 게임 폴더 지정. ")) + phr_("회색 작품은 아직 실행할 수 없는 작품입니다 (사유는 인포메이션)."), kk); helpline(c, kk); return;
    }
    int gi = vis[pick]; const UiGame & gb = games[gi]; const UiGame & g = games[(cur >= 0 && cur < (int)games.size()) ? cur : gi];
    info_pane(c, &gb, gi);   /* t855 시안 v3: 제목 · 캡처 200x125 · 2열 4행 (screens/infopane.h) - 메인과 같은 함수 */
    const std::string kk = reorder ? phr_("↑↓:순서 이동, ○ 또는 ×:끝") : tvents(gi).size() > 1 ? phr_("↑↓:작품, ←→:페이지, L R:탭, ○:정함, □:편집, △:정렬, R3:실행 방법, SEL:부가, ×") : phr_("↑↓:작품, ←→:페이지, L R:탭, ○:정함, □:편집, △:정렬, SEL:부가, ×");
    std::string fb_ = phr_("목록에서 작품을 고르면 위 정보가 바뀝니다. ○ 로 시작하고, 마지막 저장이 있으면 이어하기를 고를 수 있습니다.");
    if (gb.id.empty() && !gb.disk[0].empty()) fb_ = gb.disk[0];   /* K-410: 목록이 비었을 때 = 게임을 어디에 넣는지 */
    if (gb.istool) { if (gb.id == "diag") fb_ = phr_("앱 상태와 설정 문제를 진단합니다.");
#if defined(__ANDROID__)
        else if (gb.id == "dbedit") fb_ = phr_("게임 제목과 소개를 고칩니다. 앱으로 돌아오면 목록에 바로 보입니다");   /* K-373: 안드에서는 앱 안에서 편집 */
#else
        else if (gb.id == "dbedit") fb_ = phr_("브라우저에서 게임 데이터베이스를 편집합니다.");
#endif
        else if (gb.id == "midplay") fb_ = phr_("미디 파일을 골라 듣습니다."); }   /* K-369: 도구마다 자기 설명 */
    const bool shown = desc_box(c, &gb, fb_, kk);
    helpline(c, kk);
    if (shown && !reorder) help_right(c, kk, (g.lastslot >= 0 && g.slot[g.lastslot].used ? std::string(phr_("마지막 저장 ")) + g.slot[g.lastslot].stamp : std::string(phr_("처음부터 시작합니다"))) + phr_(" · 이 작품의 설정은 맨 아래"));
}
inline void Ui::k_pick(UKey k, Act & a) {
    do { {
            int nv = (int)vis.size();
            if (reorder) { if (k == UK_OK || k == UK_CANCEL) { reorder = false; dirty = true; a.t = A_APPLY; } break; }
            if (k == UK_L || k == UK_R) { int keep = cur; if (tab == TAB_TOOL) { tab = (k == UK_R ? TAB_ALL : TAB_PAT); } else tab = (tab + (k == UK_R ? 1 : 3)) % 4; rebuild_vis(keep); dirty = true; break; }   /* K-098: 탭 4개 순환. 도구 화면에서 L/R이면 전체/패치로 */
            if (k == UK_LEFT || k == UK_RIGHT) { int p2 = pick + (k == UK_RIGHT ? 9 : -9); const int pmax = tab == TAB_TOOL ? nv - 1 : nv + 1; if (p2 > pmax) p2 = pmax; if (p2 < 0) p2 = 0; if (p2 != pick) { pick = p2; if (pick < nv) sync_cur(); } break; }   /* v0.6.8: ←→ = 한 화면(10줄)씩 페이지 넘김, 끝에서는 처음/마지막 항목에서 멈춤 */
            if (pick >= nv) { if (k == UK_OK) { if (pick == nv) go(S_ADD, 0); else if (game() && !game()->id.empty()) { go(S_EXTRA, 0); back = S_PICK; } } else if (k == UK_CANCEL) go(S_MAIN, 0); break; }
            int gi = vis[pick];
            if (k == UK_PROF) { entg = gi; ent_from_extra = false; msg.clear(); std::vector<int> v = vents(gi); int ei = row_ent(gi), idx = 0; for (size_t q = 0; q < v.size(); q++) if (v[q] == ei) idx = (int)q; scr = S_ENT; sel = idx; break; }   /* M3-4: R3 = SQ 와 같은 실행 방법 화면 */
            if (k == UK_OK && games[gi].nosrc) { open_tidy_for(a, games[gi].id); }   /* #144-2: 원본 없음 = 실행 대신 목록 정리(다시 찾기 / 빼기) */
            else if (k == UK_OK) { sync_cur(); if (!game() || game()->id.empty()) go(S_ADD, 0);   /* K-409: 빈 목록에서 결정 = 게임 넣기 */ else { start_ret = S_PICK; if (has_save(game()) || !blk_cur().empty()) { startsel = has_save(game()) ? 0 : 1; go(S_START, startsel); } else { startsel = 1; start_ok(a); } } }   /* t52i (B1): 홈 = 작품 목록, ○ = 시작 */
            else if (k == UK_CANCEL) go(S_MAIN, 0);
            else if (k == UK_SELECT) { sync_cur(); go(S_EXTRA, 0); back = S_PICK; }
            else if (k == UK_SQ) { entg = gi; ent_from_extra = false; msg.clear(); std::vector<int> v = vents(gi); int ei = row_ent(gi), idx = 0; for (size_t q = 0; q < v.size(); q++) if (v[q] == ei) idx = (int)q; scr = S_ENT; sel = idx; }
            else if (k == UK_TRI) { sel = sortm; scr = S_SORT; }
            break; }
    } while (0);
}
