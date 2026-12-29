#pragma once
/* screens/infopane.h -- #M4 (슨상 18:58 확정): 정보 칸 그리기 공용 함수. 작품 선택(A2, 인포 408 폭)과 메인메뉴(시안 A, 오른쪽 상자 304 폭)가 같이 쓴다.
   제목 = info_title · 캡처 칸 = info_cap(비율 유지 맞춤, #M3) · 오른쪽 열 = info_cols. Members of struct Ui, defined out of line. */

/* 제목 = 항상 한 줄(#M5, 슨상 19:12). big = 1.5배(작품 선택, 24px) / 아니면 1.0배 굵게(노랑) + 일본어 제목은 아래 작은 줄(메인메뉴, #M2 ①).
   big: 16px 글꼴 점마다 2x2 를 3/2 간격으로 찍어 획이 고르게(2px). 칸 폭을 넘으면 옆으로 흐른다(마키): 1초 쉼 → 왼쪽으로 → 끝에서 0.8초 → 처음. 넘치지 않으면 정지.
   같은 제목이면 이어서, 제목이 바뀌면 처음부터. 흐르기 코드는 kh_ui.h dline/mq_off 와 같은 규칙(hold0 1000 · hold1 800) - 속도만 상수 KH_MQ_MSPP(1px 당 ms)로 뺐다.
   big 의 일본어 제목(처리안, #M5 3번): 한 줄에 다 들어가면 한글 제목 바로 뒤. 아니면 칸 오른쪽 끝에 고정하고 한글 제목이 그 앞에서 잘려 흐른다(겹침 없음). 일본어 제목이 칸 폭의 1/3 보다 길면 생략. */
static const int KH_MQ_MSPP = 20;   /* 1px 당 ms (20 → 초당 50px, #M5 40~60) */
static const int KH_MQ_HOLD0 = 1000, KH_MQ_HOLD1 = 800;
/* K-006: 현재 음원 한 줄 (타이틀 인포 표시용. 발성 없음 — midi_resolve 존재 판정만 보여준다) */
inline const char * midi_path_name(int v) {
    if (v == 1) return phr_("기본 GM");
    if (v == 2) return phr_("사용자 SF");
    if (v == 3) return phr_("ROM 음원");
    return phr_("자동");
}
template <class E_> inline const char * midi_res_short(const E_ & env, int setting) {   /* 배지용: 실제로 쓰이는 음원 재료 ROM / SF / GM */
    const bool hr = midi_has_rom("midi_roms") || kh_user_has(env, "midi_roms/mt32", "MT32_CONTROL.ROM", NULL) || kh_user_has(env, "midi_roms/cm32l", "CM32L_CONTROL.ROM", NULL) || kh_user_has(env, "midi_roms/sc55mk2", "rom1.bin", NULL);
    const bool hs = midi_has_sf("soundfonts") || kh_user_has_sf(env);
    const int r = midi_resolve(setting, hr, hs);
    return r == 3 ? "ROM" : r == 2 ? "SF" : "GM";
}
template <class E_> inline std::string midi_disp_value(const E_ & env, int setting) {
    /* K-171b: 사용자층 병합 목록도 본다(안드·시험). E_ 는 Ui::Env. */
    const bool hr = midi_has_rom("midi_roms") || kh_user_has(env, "midi_roms/mt32", "MT32_CONTROL.ROM", NULL) || kh_user_has(env, "midi_roms/cm32l", "CM32L_CONTROL.ROM", NULL) || kh_user_has(env, "midi_roms/sc55mk2", "rom1.bin", NULL);
    const bool hs = midi_has_sf("soundfonts") || kh_user_has_sf(env);
    const int r = midi_resolve(setting, hr, hs);
    if (setting < 1 || setting > 3) return std::string(phr_("자동")) + " \xE2\x86\x92 " + midi_path_name(r);
    if (r == setting) return midi_path_name(r);
    return std::string(midi_path_name(setting)) + " \xE2\x86\x92 " + midi_path_name(r);
}
inline void Ui::info_title(Canvas & c, const UiGame & gb, bool blk, int X, int W, bool big, int tyo) {
    if (gb.istool && scr == S_MAIN) { const char * m = phr_("아직 추가한 작품이 없습니다."); text(c, X + (W - tw(m)) / 2, tyo >= 0 ? tyo : flat_on(c) ? 60 : 34, m, GY, K); return; }   /* 0.8.3: no game yet. It said Diagnostics */
    const uint32_t tc = blk ? WH : YL;
    const std::string ti = kh_disp(gb.title);   /* K-057 B안: 그리기 직전 변환(파일 접근 쪽 gb.title 원본은 그대로) */
    const int w1 = tw(ti), sw = big ? w1 * 3 / 2 : w1, ty = tyo >= 0 ? tyo : big ? (flat_on(c) ? 62 : 36) : (flat_on(c) ? 60 : 34);   /* K-095: 플랫은 머리글(12~28)과 한 줄 띄움. 기본은 픽셀 불변. K-105: 작은 제목 합성 굵기(2x1) 제거 - 내장 8x16/16x16 글꼴의 1px 틈(M·W·레·를·뷁)을 메워 네모로 보이던 것. 노랑+가운데는 유지, 보통 글자와 같은 점으로 그린다 */
    const int jw = (big && (!gb.title_jp.empty() && gb.title_jp != gb.title)) ? tw(gb.title_jp) : 0;
    int tavail = W; bool jp_right = false;   /* tavail = 제목이 쓸 수 있는 폭 */
    if (jw > 0 && sw + 20 + jw > W && jw * 3 <= W) { tavail = W - jw - 16; jp_right = true; }
    const int Xc = (!big && sw <= W) ? X + (W - sw) / 2 : X;   /* t855: 시안 v3 - 작은 제목은 가운데 */
    static std::string lk; static int since = 0;
    { const std::string key = ti + (big ? "|B" : "|S"); if (key != lk) { lk = key; since = ts_ms; } }
    int off = 0;
    if (sw > tavail) {
        const int maxoff = sw - tavail + 8, span = maxoff * KH_MQ_MSPP, cyc = KH_MQ_HOLD0 + span + KH_MQ_HOLD1;
        int e = ts_ms - since; if (e < 0) e = 0; const int tcy = e % cyc;
        off = tcy < KH_MQ_HOLD0 ? 0 : tcy < KH_MQ_HOLD0 + span ? (tcy - KH_MQ_HOLD0) / KH_MQ_MSPP : maxoff;
    }
    if (w1 > 0) {
        if (!big) {   /* K-105: 작은 제목은 보통 굵기로. 합성 2x1은 1px 카운터를 메움(M "##.#.##."→"########" 실측). 흐를 때는 칸 클립 안에서 같은 점으로 이동 */
            if (tyo >= 0 && sw <= tavail) for (int oy_ = -1; oy_ <= 1; oy_++) for (int ox_ = -1; ox_ <= 1; ox_++) if (ox_ || oy_) text(c, Xc + ox_, ty + oy_, ti, K, NOBG);   /* 그림 위 제목: 검은 테두리 */
            if (sw > tavail) { c.clip(X, ty, tavail + 1, 16); text(c, Xc - off, ty, ti, tc, NOBG); c.unclip(); }
            else text(c, Xc, ty, ti, tc, NOBG);
        } else {
        std::vector<uint32_t> buf((size_t)w1 * 16, 0u); Canvas t; t.p = buf.data(); t.w = w1; t.h = 16; { const bool ovs_ = ov::g_ovf_on; ov::g_ovf_on = false; text(t, 0, 0, ti, 1u, NOBG); ov::g_ovf_on = ovs_; }   /* t852: 제목 점 추출용 임시 캔버스 - 넘침 검사 제외 */
        const int pw = 2, ph = 2;   /* 한 점 = big 2x2 */
        for (int j = 0; j < 16; j++) for (int i = 0; i < w1; i++) if (buf[(size_t)j * w1 + i]) {
            const int px = Xc + i * 3 / 2 - off;
            if (px < X || px + pw > X + tavail + 1) continue;   /* 칸 밖은 그리지 않는다(바깥 clip 을 건드리지 않으려고 점마다 거른다) */
            c.rect(px, ty + j * 3 / 2, pw, ph, tc); }
        }
    }
    if (!big) { if ((!gb.title_jp.empty() && gb.title_jp != gb.title)) { const std::string jj_ = fit(gb.title_jp, W); const int jx_ = X + (W - tw(jj_)) / 2; if (tyo >= 0) { for (int oy_ = -1; oy_ <= 1; oy_++) for (int ox_ = -1; ox_ <= 1; ox_++) if (ox_ || oy_) text(c, jx_ + ox_, ty + 18 + oy_, jj_, K, NOBG); } text(c, jx_, ty + 18, jj_, CY, tyo >= 0 ? NOBG : K); } return; }
    if (jw > 0) { if (jp_right) text(c, X + W - jw, 44, gb.title_jp, CY, K); else if (sw + 20 + jw <= W) text(c, X + sw + 20, 44, gb.title_jp, CY, K); }
}

/* 타이틀 캡처 칸(w x h). 마지막 저장 그림이 있으면 비율 유지로 맞춰 그리고(남는 곳은 검정), 없으면 안내 글. g 가 NULL 이면 빈 칸. */
inline void Ui::info_cap(Canvas & c, const UiGame * g, int x, int y, int w, int h) {
    c.rect(x - 1, y - 1, w + 2, h + 2, GY); c.rect(x, y, w, h, K); if (cover_draw(c, g, x, y, w, h)) return;
    bool okc = g && !g->thmb.empty() && g->tw_ >= 64 && g->th_ >= 40 && g->thmb.size() >= (size_t)g->tw_ * (size_t)g->th_;   /* t855 (#1727): 크기가 이상하거나 */
    if (okc) { size_t lit = 0; const size_t n = (size_t)g->tw_ * (size_t)g->th_, st = n > 4000 ? n / 4000 : 1; size_t tot = 0; for (size_t q = 0; q < n; q += st) { tot++; if (g->thmb[q] & 0xF0F0F0) lit++; } if (lit * 100 < tot * 3) okc = false; }   /* 거의 검은(3% 미만) 그림도 깨진 캡처로 본다 */
    if (okc) {   /* t855: 저장 그림 둘레의 검은 여백은 잘라내고 그림 부분만 칸에 맞춘다(노바 캡처: 환세쾌도전 그림이 칸 가운데에 작게 찍히던 것) */
        const int W_ = g->tw_, H_ = g->th_; int x0 = W_, y0 = H_, x1 = -1, y1 = -1;
        for (int j = 0; j < H_; j++) for (int i = 0; i < W_; i++) if ((g->thmb[(size_t)j * W_ + i] & 0xFFFFFF) > 0x202020) { if (i < x0) x0 = i; if (i > x1) x1 = i; if (j < y0) y0 = j; if (j > y1) y1 = j; }
        const int cw_ = x1 - x0 + 1, ch_ = y1 - y0 + 1;
        if (x1 >= x0 && cw_ >= 64 && ch_ >= 40 && (long long)cw_ * ch_ * 100 < (long long)W_ * H_ * 92) { std::vector<uint32_t> cr_((size_t)cw_ * ch_); for (int j = 0; j < ch_; j++) for (int i = 0; i < cw_; i++) cr_[(size_t)j * cw_ + i] = g->thmb[(size_t)(y0 + j) * W_ + x0 + i]; blit_fit(c, cr_.data(), cw_, ch_, x, y, w, h); }
        else blit_fit(c, g->thmb.data(), g->tw_, g->th_, x, y, w, h);
    }
    else { const char * m = phr_("타이틀 캡처 없음"); text(c, x + (w - tw(m)) / 2, y + h / 2 - 8, m, GY, K); }
}

/* 오른쪽 열: 발매사 · 연도 · 장르 · (디스크 · 제작 — rows == 6 일 때만) · 판정/사유/안내. RX = 라벨 x, RV = 값 x, RW = 값 폭, ry = 첫 줄 y. dim = 작품 없음(값 회색). */
inline void Ui::info_cols(Canvas & c, const UiGame & gb, const UiGame & g, bool blk, const std::string & bk, int RX, int RV, int RW, int ry, int rows, bool dim) {
    const uint32_t vc = dim ? GY : WH;
    auto jw = [](const std::string & s) { size_t p = s.find(" ("), q = s.find(" · "), m = p < q ? p : q; return m == std::string::npos ? s : s.substr(0, m); };   /* 괄호·점 뒤 설명은 아래 안내 상자로 - 칸에는 짧은 낱말만 */
    auto rr = [&](const char * lab, const std::string & v, uint32_t col) { const std::string vv = v.empty() ? std::string("-") : v; text(c, RX, ry, lab, CY, K);
        if (rows < 6 && tw(vv) > RW && tw(vv) <= RW + (RV - RX)) { ry += 20; text(c, RX, ry, vv, col, K); ry += 20; return; }   /* t852: 메인 정보 칸 - 값이 좁은 칸에 안 들어가면 「…」로 자르지 않고 다음 줄 왼쪽 끝에서부터 그린다 */
        text(c, RV, ry, fit(vv, RW), col, K); ry += 20; };
    if (rows < 6) {   /* t851 (B): 메인 정보 칸 - 빈 칸(「-」) 줄은 숨기고, 아는 다른 값(디스크 구성 · 제작(한글패치) · 기동 상태 · 저장 수)으로 채운다. 판정 줄은 그대로 맨 아래 */
        struct R { const char * l; std::string v; uint32_t c; }; std::vector<R> inf;
        if (!gb.company.empty()) inf.push_back({ phr_("발매사"), gb.company, vc });
        if (!gb.year.empty()) inf.push_back({ phr_("연도"), gb.year, vc });
        if (!gb.genre.empty()) inf.push_back({ phr_("장르"), gb.genre, vc });
        if (Ui::gm_mach(gb) > 1) inf.push_back({ phr_("기종"), Ui::mach_name(Ui::gm_mach(gb)), vc });   /* K-362 · K-409 */
        if (inf.size() < 3 && !g.disknote.empty()) { std::string dk = disk_tr(g.disknote); if (tw(dk) > RW) { size_t p; while ((p = dk.find(" + ")) != std::string::npos) dk.replace(p, 3, "+"); } inf.push_back({ phr_("디스크"), dk, vc }); }
        if (inf.size() < 3 && !gb.patch.empty()) inf.push_back({ phr_("제작"), gb.patch, vc });
        if (inf.size() < 3 && !gb.bootst.empty() && gb.bootst != "NA") { const std::string & st = gb.bootst; if (st == "OK") inf.push_back({ phr_("기동"), gb.bootconf == "눈" ? phr_("바로 됨") : phr_("바로됨(자동)"), vc }); else if (st == "SYS") inf.push_back({ phr_("기동"), phr_("시스템 필요"), OR }); else if (st == "HDI") inf.push_back({ phr_("기동"), phr_("HD 설치 필요"), OR }); else if (st == "NOSYS") inf.push_back({ phr_("기동"), phr_("시스템 없음"), OR }); else if (st == "FAIL") inf.push_back({ phr_("기동"), phr_("안 됨"), GY }); }
        if (inf.size() < 3) { int ns = 0; for (int q = 0; q < 10; q++) if (q != 5 && q != 6 && g.slot[q].used) ns++; if (ns > 0) inf.push_back({ phr_("저장"), std::to_string(ns), vc }); }
        if (inf.empty() && dim) { rr(phr_("발매사"), std::string(), vc); }
        for (auto & r : inf) rr(r.l, r.v, r.c);
    } else { rr(phr_("발매사"), gb.company, vc); rr(phr_("연도"), gb.year, vc); rr(phr_("장르"), gb.genre, vc); }
    if (rows >= 6) {
        { std::string dk = g.disknote.empty() ? std::string("-") : disk_tr(g.disknote);   /* 칸이 좁으면 「FD 2장 + HDD」→「FD 2장+HDD」→「FD 2+HDD」 */
          if (tw(dk) > RW) { size_t p; while ((p = dk.find(" + ")) != std::string::npos) dk.replace(p, 3, "+"); }
          if (tw(dk) > RW) { const std::string u_ = phr_("장"); size_t p = dk.find(u_); if (p != std::string::npos) dk.erase(p, u_.size()); }
          rr(phr_("디스크"), dk, vc); }
        rr(phr_("제작"), gb.patch, vc);
    }
    if (blk) rr(phr_("사유"), bk, OR); else if (!dn_cur().empty()) rr(phr_("안내"), jw(kh_jtr(dn_cur())), OR); else rr(phr_("판정"), g.jshort.empty() ? std::string("-") : jw(kh_jtr(g.jshort)), vc);
    if (rows >= 6 && !blk) {   /* #L5/#L6: 기동 줄 - 작품 선택 화면에서만(메인 정보 칸은 4줄). 실행 불가 사유가 뜨는 작품은 같은 자리 겹침 방지로 안 그린다. 7줄×20 = 캡처 칸 높이 140 */
        const std::string & st = gb.bootst; std::string v; uint32_t col = GY;
        if (st == "NA") return;   /* extras·ROM 은 줄 없음 */
        if (st == "OK") { v = gb.bootconf == "눈" ? phr_("바로 됨") : phr_("바로됨(자동)"); col = WH; }
        else if (st == "SYS") { v = phr_("시스템 필요"); col = OR; }
        else if (st == "HDI") { v = phr_("HD 설치 필요"); col = OR; }
        else if (st == "NOSYS") { v = phr_("시스템 없음"); col = OR; }
        else if (st == "FAIL") { v = phr_("안 됨"); col = GY; }
        else { v = phr_("미확인"); col = GY; }
        rr(phr_("기동"), v, col);
    }
}

/* 메인메뉴 오른쪽 상자 = 「지금 고른 작품」 (#M1 시안 A). 상자 (320,24) 304x224, 안쪽 x=344 폭 276. 작품 선택 화면과 같은 제목·캡처·열 함수를 쓴다. */
inline void Ui::d_main_info(Canvas & c) {
    rbox(c, 320, 24, 304, 224, WH, phr_("인포메이션"));
    struct OvfG_ { OvfG_() { if (ov::g_ovf_on) ov::ovf_box(322, 26, 300, 220); } ~OvfG_() { ov::ovf_nobox(); } } ovfg_;   /* t852: 인포 칸 넘침 검사 - 상자 안쪽을 벗어나는 글자를 센다 */
    const UiGame * gm = game(); const int X = 344, W = 276, CAPY = 70; const bool k103sq_ = (this->g.menu_ar == 1); const int CW = k103sq_ ? 173 : 144, CH = 90;   /* K-103 두 판: 4:3판(눌림) 173x90 → 화면 16:10, 16:10 정본(직행) 144x90 → 화면 16:10. K-098 173x90은 4:3판 값 그대로. */
    static const UiGame none = UiGame();
    const UiGame & g = gm ? *gm : none; const bool blk = gm && !blk_cur().empty(); const std::string bk = kh_jtr(blk_cur());
    int LB = 0; { const char * const lb[10] = { phr_("발매사"), phr_("연도"), phr_("장르"), phr_("판정"), phr_("사유"), phr_("안내"), phr_("디스크"), phr_("제작"), phr_("기동"), phr_("기종") }; for (int q = 0; q < 10; q++) { int t = tw(lb[q]) + 8; if (t > LB) LB = t; } }   /* K-362: 기종 포함 */
    const int RX = X + CW + 8, RV = RX + LB, RW = X + W - RV;
    if (!gm) text(c, X, 34, phr_("(고른 작품 없음)"), GY, K); else info_title(c, g, blk, X, W, false);
    info_cap(c, gm, X, CAPY, CW, CH);
    info_cols(c, g, g, blk, bk, RX, RV, RW, CAPY + 2, 4, !gm);
    if (!gm) { text(c, X, 178, phr_("작품 선택에서 작품을 고르면"), GY, K); text(c, X, 198, phr_("여기에 정보가 나옵니다."), GY, K); return; }
    int L2 = 0; { const char * const lb[4] = { phr_("플레이"), phr_("저장"), phr_("실행"), phr_("음원") }; for (int q = 0; q < 4; q++) { int t = tw(lb[q]) + 8; if (t > L2) L2 = t; } }   /* K-037: 음원 라벨 포함 — EN Sound source 가 값과 겹치던 것 수정 */
    const int setv = (cur >= 0 && cur < MAXG) ? effective(cur).midi_path : this->g.midi_path;   /* K-006: 현재 음원 */
    const std::string mv = midi_disp_value(env, setv);
    const bool wrap_ = tw(mv) > W - L2;   /* K-037: 값이 칸을 넘으면 다음 줄에 줄 전체로 (잘림 0) */
    int y = wrap_ ? 160 : CAPY + CH + 10; const int pt_ = wrap_ ? 17 : 20;   /* wrap 때는 상자(24..248) 안에 들게 160 시작·17px */
    text(c, X, y, phr_("플레이"), CY, K); text(c, X + L2, y, fit(play_str(g.play_s), W - L2), WH, K); y += pt_;
    { std::string st = phr_("없음"); if (g.lastslot >= 0 && g.slot[g.lastslot].used) st = phr_("슬롯 ") + slot_lbl(g.lastslot) + "  " + g.slot[g.lastslot].stamp;
      text(c, X, y, phr_("저장"), CY, K); text(c, X + L2, y, fit(st, W - L2), WH, K); y += pt_; }
    { const int gi = cur; int ei = row_ent(gi); std::string ev; uint32_t col = WH;
      if (ei < 0) ev = phr_("자동 판정"); else { std::vector<int> v = tvents(gi); int idx = 0; for (size_t q = 0; q < v.size(); q++) if (v[q] == ei) idx = (int)q; const UiEnt & e = g.ents[ei];
        ev = std::string(phr_(e.label.c_str())) + " (" + std::to_string(idx + 1) + "/" + std::to_string((int)v.size()) + ")"; if (ent_warn(gi, ei)) col = OR; }
      text(c, X, y, phr_("실행"), CY, K); text(c, X + L2, y, fit(ev, W - L2), col, K); }
    if (!wrap_) { text(c, X, y + pt_, phr_("음원"), CY, K); text(c, X + L2, y + pt_, fit(mv, W - L2), WH, K); }
    else { text(c, X, y + pt_, phr_("음원"), CY, K); text(c, X, y + pt_ * 2, fit(mv, W), WH, K); }   /* K-037: 값 줄 가로 전체 */
}

/* ===== t855 시안 v3 (#1667): 오른쪽 인포 상자(256,24 · 368x272) = 제목(가운데) · 캡처 200x125 · 정보 2열 4행 · 바닥 여백. 메인·작품 선택 공용.
   왼쪽 열 = 발매사 · 장르 · 판정(사유/안내) · 플레이 / 오른쪽 열 = 연도 · 디스크 · 저장 · 실행. gi = 실행 방법 줄이 가리키는 작품 index */
inline void Ui::info_pane(Canvas & c, const UiGame * gm, int gi) {
    if (flat_on(c) && scr == S_MAIN) { rbox(c, 256, 24, 368, 272, WH, NULL); text(c, 264, 28, phr_("인포메이션"), WH, NOBG); }   /* K-099: 메인 플랫 제목을 머리줄(0~16)과 간격 (12→28). 작품 선택은 불변 */
    else rbox(c, 256, 24, 368, 272, WH, phr_("인포메이션"));
    const bool fl0_ = flat_on(c);   /* K-095: 플랫 머리글(12~28)을 ovf 상자에 포함해 오탐 없음. 기본은 그대로 */
    struct OvfG_ { bool fl; OvfG_(bool f) : fl(f) { if (ov::g_ovf_on) { if (fl) ov::ovf_box(258, 12, 364, 282); else ov::ovf_box(258, 26, 364, 268); } } ~OvfG_() { ov::ovf_nobox(); } } ovfg_(fl0_);
    static const UiGame none = UiGame(); const UiGame & g = gm ? *gm : none; prof_w = 0;
    const int X = 268, W = 344;
    const bool fl_ = flat_on(c);   /* K-095: 플랫은 머리글(12~28)과 한 줄 띄움. 기본은 픽셀 불변 */
    if (!gm) { const int y0_ = fl_ ? 60 : 34; text(c, X, y0_, phr_("(고른 작품 없음)"), GY, K); text(c, X, fl_ ? 110 : 100, phr_("작품 선택에서 작품을 고르면"), GY, K); text(c, X, fl_ ? 130 : 120, phr_("여기에 정보가 나옵니다."), GY, K); if (khd::android_branch() && !khd::user_writable_flag()) { const std::vector<std::string> wl_ = wrap_text(phr_("작품 추가 > 목록 갱신에서 파일 권한을 주세요"), W, 2); for (size_t q_ = 0; q_ < wl_.size(); q_++) text(c, X, (fl_ ? 130 : 120) + 20 + (int)q_ * 18, wl_[q_], CY, K); }   /* K-368/K-370: 권한 없이 게임 0개면 까닭 한 줄 */
        return; }
    const bool blk = !blk_cur().empty(); const std::string bk = kh_jtr(blk_cur());
    const bool hasJp_ = gm && !gm->title_jp.empty() && gm->title_jp != gm->title;
    std::string pt_; if (gm && (!gm->patch_by.empty() || !gm->patch.empty())) pt_ = std::string(phr_("패치")) + ": " + gm->patch_by + (gm->patch_by.empty() || gm->patch.empty() ? "" : " ") + gm->patch;   /* K-346: 제목 아래 한 줄 — 패치 만든 이·판(같은 게임의 다른 패치판을 가린다) */
    if (gm && Ui::gm_mach(*gm) > 1) pt_ += (pt_.empty() ? "" : " · ") + std::string(phr_("기종")) + ": " + Ui::mach_name(Ui::gm_mach(*gm));   /* K-362 · K-409 */
    if (gm && !gm->savekeys.empty()) pt_ += (pt_.empty() ? "" : " · ") + std::string(phr_("저장")) + " " + gm->savekeys + (gm->loadkeys.empty() ? "" : " · " + std::string(phr_("불러오기")) + " " + gm->loadkeys);   /* K-366 */
    const int dn_ = (hasJp_ ? 18 : 0) + (pt_.empty() ? 0 : 18);   /* 제목 아래에 놓이는 줄만큼 제목을 올린다 */
    const bool k103sq_ = (this->g.menu_ar == 1); const int TOPY = fl_ ? 46 : 32, CAPY = fl_ ? (hasJp_ ? 104 : 97) : (hasJp_ ? 80 : 70), RT_ = k103sq_ ? 192 : 160, CH = std::min((fl_ ? 236 : 230) - CAPY, 36800 / RT_ + TOPY - CAPY), CW = CH * RT_ / 100;   /* 음원 줄 삭제로 캡처 아래 끝을 더 내림(비율 유지: 16:10 1.6 · 4:3판 1.92, 4:3판은 폭 368 안으로 높이 제한) */ { const int NH = CAPY + CH - TOPY, NW = CW * NH / CH; info_cap(c, gm, 256 + (368 - NW) / 2, TOPY, NW, NH); if (gm) { const int bx_ = 256 + (368 - NW) / 2, by_ = CAPY + CH - 20 - dn_; c.darken(bx_, by_, bx_ + NW, CAPY + CH); c.darken(bx_, by_, bx_ + NW, CAPY + CH);
        const int sv_ = (gi >= 0 && gi < MAXG) ? effective(gi).midi_path : this->g.midi_path; const unsigned cs_ = (gi >= 0 && gi < MAXG) ? effective(gi).ch_seen : 0u;   /* 음원 배지(캡처 우상단): 기본 FM, 게임이 MIDI 통로를 연 적이 있으면(ch_seen bit7) 「♪」 + 쓰는 재료 */
        const std::string bd_ = (cs_ & 0x80u) ? std::string("\xE2\x99\xAA ") + midi_res_short(env, sv_) : std::string("FM"); const int bw_ = tw(bd_) + 10, bxx_ = bx_ + NW - bw_ - 3, byy_ = TOPY + 3;
        c.rect(bxx_ - 1, byy_ - 1, bw_ + 2, 20, CY); c.rect(bxx_, byy_, bw_, 18, K); text(c, bxx_ + 5, byy_ + 1, bd_, CY, K); } }   /* 캡처: 제목 높이부터 (아래 끝 그대로) */
    info_title(c, g, blk, X, W, false, CAPY + CH - 18 - dn_);
    if (gm->id.empty() && khd::android_branch() && !khd::user_writable_flag()) { const std::vector<std::string> wl_ = wrap_text(phr_("작품 추가 > 목록 갱신에서 파일 권한을 주세요"), W, 2); for (size_t q_ = 0; q_ < wl_.size(); q_++) text(c, X, CAPY + CH + 6 + (int)q_ * 18, wl_[q_], CY, K); return; }   /* K-370: 빈 목록 플레이스홀더(기기 첫 화면)에서도 까닭을 띄운다 */
    if (!pt_.empty()) { const std::string s_ = fit(pt_, W); const int px_ = X + (W - tw(s_)) / 2, py_ = CAPY + CH - 18; for (int oy_ = -1; oy_ <= 1; oy_++) for (int ox_ = -1; ox_ <= 1; ox_++) if (ox_ || oy_) text(c, px_ + ox_, py_ + oy_, s_, K, NOBG); text(c, px_, py_, s_, WH, NOBG); }   /* 제목은 캡처 아래쪽, 발매사 줄 바로 위에 */   /* K-102: box smaller (16:10 kept, canvas ~1.92) + title gap. K-103: 4:3판 211x110·173x90(눌리면 화면 16:10), 16:10 정본 176x110·144x90(직행 화면 16:10). */
    auto jw = [](const std::string & s) { size_t p = s.find(" ("), q = s.find(" · "), m = p < q ? p : q; return m == std::string::npos ? s : s.substr(0, m); };
    struct Cell { std::string lab, v; uint32_t col; };
    std::string ev; uint32_t evc = WH; bool multi = false;
    { int ei = row_ent(gi); if (ei < 0) ev = phr_("자동 판정"); else { std::vector<int> v = tvents(gi); int idx = 0; for (size_t q = 0; q < v.size(); q++) if (v[q] == ei) idx = (int)q; const UiEnt & e = g.ents[ei];
        ev = std::string(phr_(e.label.c_str())) + " (" + std::to_string(idx + 1) + "/" + std::to_string((int)v.size()) + ")"; if (ent_warn(gi, ei)) evc = OR; multi = v.size() > 1; } }
    std::string jl = blk ? phr_("사유") : !dn_cur().empty() ? phr_("안내") : phr_("판정"); std::string jv = blk ? bk : !dn_cur().empty() ? jw(kh_jtr(dn_cur())) : g.jshort.empty() ? std::string() : jw(kh_jtr(g.jshort)); const uint32_t jc = (blk || !dn_cur().empty()) ? OR : WH;
    Cell c1[3] = { { phr_("발매사"), g.company, WH }, { jl, jv, jc }, { phr_("플레이"), play_str(g.play_s), WH } };   /* 장르·저장 줄 삭제(슨상), 판정(사유·안내)은 유지 */
    Cell c2[3] = { { phr_("연도"), g.year, WH }, { phr_("디스크"), disk_tr(g.disknote), WH }, { phr_("실행"), ev, evc } };
    int L1 = 0, L2 = 0; for (int q = 0; q < 3; q++) { L1 = std::max(L1, tw(c1[q].lab) + 8); L2 = std::max(L2, tw(c2[q].lab) + 8); }
    L1 = std::max(L1, tw(phr_("사유")) + 8); L1 = std::max(L1, tw(phr_("안내")) + 8);
    const int X2 = X + 180, V1 = X2 - 8 - (X + L1), V2 = X + W - (X2 + L2);
    const int yBase_ = fl_ ? 242 : 236, yStep_ = fl_ ? 17 : 18;   /* K-102: box-table gap, no overlap with table/desc. */
    for (int r = 0; r < 3; r++) {
        const int y = yBase_ + r * yStep_;   /* K-095: 플랫은 위로 당겨 상자에 맞춤. 기본은 픽셀 불변. K-006: 5번째 줄(음원) 자리 확보 */
        { const std::string v = c1[r].v.empty() ? std::string("-") : c1[r].v; text(c, X, y, c1[r].lab, CY, K); text(c, X + L1, y, fit(v, V1), c1[r].col, K); }
        { std::string v = c2[r].v.empty() ? std::string("-") : c2[r].v; text(c, X2, y, c2[r].lab, CY, K);
          if (r == 1 && tw(v) > V2) { size_t p; while ((p = v.find(" + ")) != std::string::npos) v.replace(p, 3, "+"); if (tw(v) > V2) { size_t p2 = v.find("장"); if (p2 != std::string::npos) v.erase(p2, std::string("장").size()); } }
          if (r == 2 && !multi && tw(v) > V2 - 14) v = v.substr(0, v.find(" ("));   /* K-409: 「基本 (1/1)」 이 안 들어가면 숫자를 뺀다 */
          if (r == 2) { text(c, X2 + L2, y, fit(v, V2 - 14), c2[r].col, K); if (multi) { text(c, X2 + L2 + V2 - 12, y, "▶", CY, K); prof_x = X2; prof_y = y - 3; prof_w = X + W - X2; prof_h = 22; } }   /* t855 틀 고정: 값 폭(V2-14)과 ▶ 자리는 실행 방법 수와 상관없이 고정 */
          else text(c, X2 + L2, y, fit(v, V2), c2[r].col, K); }   /* K-006 */
    }
}

/* 아래 상자(16,304 · 608x72) = 게임 설명(소개 줄들을 이어 흐름으로, 3줄까지 · 넘치면 …) · 설명이 없으면 fallback(도움말). keys = 맨 아랫줄 키 도움말(두 줄이면 상자가 줄어든다) */
inline bool Ui::desc_box(Canvas & c, const UiGame * gm, const std::string & fallback, const std::string & keys) {
    std::string flow; if (gm) {
        if (phr_lang_cur == 0 && !gm->nk_ko_desc.empty() && gm->intro[0].empty() && gm->intro[1].empty() && gm->intro[2].empty()) flow = gm->nk_ko_desc;   /* K-023: 한글 소개(앱 언어 한국어·DB 한글 있음·기존 소개 없음일 때만, 없으면 기존대로) */
        else for (int q = 0; q < 3; q++) if (!gm->intro[q].empty()) { if (!flow.empty()) flow += " "; flow += gm->intro[q]; } }
    const bool has = !flow.empty();
    desc(c, 304, 72, { has ? flow : fallback }, has ? 0 : -1, keys.c_str(), true);
    return has;
}
