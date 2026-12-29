#pragma once
#include "ui/screens/center.h"
#ifndef __ANDROID__   /* K-173: 외부 장치 목록 (윈도만) */
#include "midi/kh_midi.h"
#endif
/* screens/screen.h -- S8b: S_SCREEN screen. Code moved unchanged from kh_ui.h / screen_table.h (members of struct Ui, defined out of line). */
/* K-344: 줄 이름의 「(16:10)」 은 16:10 일 때만 */
static std::string k344_nm(const char * t, int ratio) { std::string r = t; if (ratio == 0) { const size_t p = r.find("(16:10)"); if (p != std::string::npos) { r.erase(p, 7); while (!r.empty() && r.back() == ' ') r.pop_back(); } } return r; }
inline void Ui::d_screen(Canvas & c) {   /* t48c (#624·#625): 필터 1줄 + 효과 4줄 + 곡면. #587: 범위 둘(전역/이 작품) · 이 작품에서는 전역 전용 줄을 숨기고 맨 아래 「개별 설정 초기화」 · 개별 값 줄 앞 ● */
    if (pb_on(c, in_game) && !g_pbcap) { d_cap_panel(c, false); return; }   /* v076zg */
    if (phos_pg) { d_phos(c); return; }
    if (bgfx_pg) { d_bgfx(c); return; }   /* t662 (#635) */
    titlebar(c, scr_fx_pg ? T("효과") : scr_osd_pg ? T("화면에 띄우는 것") : T("화면"));   /* K-392 */
    Settings & s = eff();
    if (center_on(c)) {   /* K-092c 목업: 가운데 한 덩어리(이름 176·값중심 452·LH34) */
        const std::vector<int> ri2 = rowids(S_SCREEN);
        const int NR2 = (int)ri2.size(), LH2 = center092c::CN_LH, Y02 = center092c::CN_Y0;
        const int CAP2 = 8; const int top2 = lst_win(NR2, sel, CAP2);
        const int rs2 = (sel >= 0 && sel < (int)ri2.size()) ? ri2[sel] : 0;
        const bool own2 = scope == 1 && cur >= 0 && cur < MAXG;
        std::vector<std::string> n2;
        { const std::string nm[27] = { phr_("적용 범위"), phr_("비율"), phr_("필터"), phr_("주사선"), phr_("마스크"), phr_("RGB 번짐"), phr_("빛 번짐"), phr_("곡면"), phr_("창 배율"), phr_("전체화면"), "FPS / Speed", phr_("indiv_reset"), phr_("preset"), phr_("ph_title"), "", std::string(phr_("메뉴 꾸밈")) + "  >", k344_nm(T("화면 위치 (16:10)"), s.ratio), k344_nm(T("세로 이동 (16:10)"), s.ratio), T("배속 표시"), T("FPS 표시"), phr_("backpos"), phr_("모양"), phr_("메뉴 화면비"), scope == 1 ? std::string(T("화면 구성")) + " (" + T("전역") + ")" : std::string(T("화면 구성")), scope == 1 ? std::string(T("번인 방지")) + " (" + T("전역") + ")" : std::string(T("번인 방지")), std::string(T("효과")) + "  >", std::string(T("화면에 띄우는 것")) + "  >" };   /* K-392: 25 효과> · 26 화면에 띄우는 것> */
          static const unsigned long long rb2[27] = { 0u, 1u << 0, 1u << 1, 1u << 5, 1u << 6, 1u << 3, 1u << 4, 1u << 2, 0u, 0u, 1u << 16, 0u, 127u, 1u << 22, 0u, 0u, 1ull << 39, 1u << 30, 1u << 13, 1u << 16, 0u, 0u, 0u, 0u, 0u, 0u, 0u };
          for (int id : ri2) n2.push_back(id == 14 ? std::string(phr_("bg_row")) : (own2 && (ovm[cur] & rb2[id])) ? std::string("\u25cf ") + nm[id] : nm[id]); }
        row_name_now.clear(); if (sel >= 0 && sel < (int)n2.size()) row_name_now = n2[sel];
        auto cval2 = [&](int id) -> std::string {
            char b_[32];
            switch (id) {
            case 0: if (scope_lock) return std::string(scope == 1 ? T("이 작품 변경") : T("전역 기본값 변경")); { const char * sc_[] = { T("전역"), phr_("scope_this") }; return sc_[scope < 0 ? 0 : scope > 1 ? 1 : scope]; }
            case 12: { const int pp = pre_pos(); const std::string pn = pp >= 0 ? pre_name(pp) : std::string(phr_("preset_custom")); if (rs2 == 12) g_row_val = pn; return pn; }
            case 1: { const char * rt[] = { "4:3", "16:10", phr_("정수배") }; return rt[s.ratio < 0 ? 0 : s.ratio > 2 ? 2 : s.ratio]; }
            case 16: { const char * vp_[] = { s.ratio == 0 ? T("자동") : phr_("가운데"), phr_("위"), phr_("아래") }; return vp_[s.vpos < 0 ? 0 : s.vpos > 2 ? 2 : s.vpos]; }
            case 17: snprintf(b_, sizeof b_, "%+d", s.vofs); return b_;
            case 18: { const char * bo_[] = { phr_("끔"), phr_("켬") }; return bo_[s.bosd ? 1 : 0]; }
            case 19: { const char * fp_[] = { phr_("끔"), phr_("켬") }; return fp_[s.fpsd ? 1 : 0]; }
            case 20: { const char * bp_[] = { phr_("bp_tl"), phr_("bp_tr"), phr_("bp_bl"), phr_("bp_br"), phr_("끔") }; return bp_[s.backpos < 0 ? 0 : s.backpos > 4 ? 4 : s.backpos]; }
            case 2: { return std::string(s.shader == 2 ? "nearest" : "sharp"); }
            case 3: case 4: case 5: case 6: { const int fxv = (id == 3 ? s.scan : id == 4 ? s.mask : id == 5 ? s.bleed : s.glow); if (fxv <= 0) return std::string(phr_("끔")); snprintf(b_, sizeof b_, "%d%%", fxv * 10); return b_; }
            case 7: snprintf(b_, sizeof b_, "%.2f", s.curve_f()); return b_;
            case 8: { const char * wm[] = { "x1", "x2", "x3", "x4", "x5", phr_("화면 자동") }; int q = wmult ? wmult - 1 : 5; return wm[q < 0 ? 0 : q > 5 ? 5 : q]; }
            case 9: { const char * fsc[] = { phr_("창 모드"), phr_("전체화면") }; return fsc[fs_now ? 1 : 0]; }
            case 13: { char pb[32]; if (s.phos == 0) snprintf(pb, sizeof pb, "%s", phr_("ph_lv0")); else snprintf(pb, sizeof pb, "%d %d %d %d", s.ph_beam(), s.ph_pers(), s.ph_breath(), s.ph_glow()); return pb; }
            case 14: return std::string(phr_(bgx_fxkey(g.bgfx)));
            case 15: { const char * shm[] = { phr_("shim_m0"), phr_("shim_m1"), phr_("shim_m2") }; return shm[clampi(g.shim, 0, 2)]; }
            case 21: { const char * mfl[] = { phr_("기본"), phr_("플랫"), phr_("플랫(가운데)") }; return mfl[s.menuflat < 0 ? 0 : s.menuflat > 2 ? 2 : s.menuflat]; }
            case 22: { const char * ma[] = { "16:10", "4:3" }; return ma[s.menu_ar ? 1 : 0]; }   /* K-103: 메뉴 화면비 */
            case 23: { const char * du_[] = { T("듀얼"), T("싱글") }; return du_[g.dualscr ? 0 : 1]; }   /* K-342 */
            case 24: { const char * bu_[] = { T("끔"), T("1분"), T("3분"), T("10분") }; return bu_[g.burnmin < 0 ? 0 : g.burnmin > 3 ? 3 : g.burnmin]; }   /* K-367 */
            default: return std::string();
            }
        };
        std::vector<std::string> vnm_; std::vector<std::string> vwr_;
        for (int q_ = top2; q_ < std::min(NR2, top2 + CAP2); q_++) {
            std::string nm_ = (q_ >= 0 && q_ < (int)n2.size()) ? n2[q_] : std::string();
            std::string vv_ = cval2(ri2[q_]);
            std::string w_ = vv_.empty() ? std::string() : (std::string("\xE2\x80\xB9 ") + vv_ + std::string(" \xE2\x80\xBA"));
            vnm_.push_back(nm_); vwr_.push_back(w_);
        }
        int NX2 = center092c::cnx(vnm_, vwr_);
        const int VC2 = center092c::CN_VC;
        for (int q_ = top2; q_ < std::min(NR2, top2 + CAP2); q_++) {
            const int yy = Y02 + (q_ - top2) * LH2;
            const int bh = 30, by = yy - 4;
            const std::string & nm_ = vnm_[q_ - top2]; const std::string & w_ = vwr_[q_ - top2];
            int vleft_ = w_.empty() ? 640 : (VC2 - tw(w_) / 2);
            int avail_ = vleft_ - center092c::CN_GAP - NX2;
            if (avail_ < 40) avail_ = 40;
            if (tw(nm_) > avail_) g_center_ellipsis++;
            { int hw_ = (vleft_ > NX2 ? vleft_ : 640) - (NX2 - 26); Hit ht = { NX2 - 26, by, hw_, bh, q_, sel }; hits.push_back(ht); }
            bool sl_ = q_ == sel;
            if (sl_) text(c, NX2 - 26, yy, "\xE2\x96\xB6", YL, NOBG);
            c.clip(NX2, by, avail_, bh);
            if (sl_) text(c, NX2, yy, nm_, YL, NOBG);
            else text(c, NX2, yy, nm_, center092c::CN_NAME, NOBG);
            c.unclip();
            if (!w_.empty()) { int vx_ = VC2 - tw(w_) / 2; text(c, vx_, yy, w_, sl_ ? YL : center092c::CN_VAL, NOBG); }
        }
        lst_arrows(c, top2, NR2, CAP2, 320, 29, 300);
        { std::string dtx0 = T("값을 바꾸면 이 화면에도 바로 적용됩니다.");
          std::string dtx = dtx0;
          if (save_note_pend) { save_note = std::string(T("저장함: ")) + row_name_now + (g_row_val.empty() ? std::string() : " = " + g_row_val) + (scope == 1 && row_name_now.find(std::string(" (") + T("전역") + ")") != std::string::npos ? "" : scope == 1 ? T(" (이 작품)") : T(" (전역)")); save_note_pend = 0; }
          if (!save_note.empty() && ts_ms < save_note_until) center092c::cdesc(c, save_note, center092c::CN_DESC_Y);
          else center092c::cdesc(c, dtx, center092c::CN_DESC_Y); }
        center092c::chelp(c, T("↑↓:선택  ←→:값  ○:결정"));
        return;
    }
    rbox(c, 16, 24, 288, 220, WH, scr_fx_pg ? T("효과") : scr_osd_pg ? T("화면에 띄우는 것") : T("화면"));   /* K-392 */
    const std::vector<int> ri = rowids(S_SCREEN);
    const int PY = menu_tall() ? 18 : (ri.size() > 12 ? 15 : 16);   /* kx-bg: one more row on the global page */   /* t858: 14·15px급 글꼴은 목록·값 열 피치 18 */
    const bool own = scope == 1 && cur >= 0 && cur < MAXG; const bool ind = own && ovm[cur] != 0u;
    static const unsigned long long rb[27] = { 0u, 1u << 0, 1u << 1, 1u << 5, 1u << 6, 1u << 3, 1u << 4, 1u << 2, 0u, 0u, 1u << 16, 0u, 127u, 1u << 22, 0u, 0u, 1ull << 39, 1u << 30, 1u << 13, 1u << 16, 0u, 0u, 0u, 0u, 0u, 0u, 0u };   /* K-092: 21 = 모양(전역 전용) · K-103: 22 = 메뉴 화면비(전역 전용, 개별값 없음) · K-367: 24 번인 방지(전역) */
    std::vector<std::string> n;
    { const std::string nm[27] = { phr_("적용 범위"), phr_("비율"), phr_("필터"), phr_("주사선"), phr_("마스크"), phr_("RGB 번짐"), phr_("빛 번짐"), phr_("곡면"), phr_("창 배율"), phr_("전체화면"), "FPS / Speed", phr_("indiv_reset"), phr_("preset"), phr_("ph_title"), "", std::string(phr_("메뉴 꾸밈")) + "  >", k344_nm(T("화면 위치 (16:10)"), s.ratio), k344_nm(T("세로 이동 (16:10)"), s.ratio), T("배속 표시"), T("FPS 표시"), phr_("backpos"), phr_("모양"), phr_("메뉴 화면비"), scope == 1 ? std::string(T("화면 구성")) + " (" + T("전역") + ")" : std::string(T("화면 구성")), scope == 1 ? std::string(T("번인 방지")) + " (" + T("전역") + ")" : std::string(T("번인 방지")), std::string(T("효과")) + "  >", std::string(T("화면에 띄우는 것")) + "  >" };   /* K-392: 25·26 폴더 */
      for (int id : ri) n.push_back(id == 14 ? std::string(phr_("bg_row")) : (own && (ovm[cur] & rb[id])) ? std::string("● ") + nm[id] : nm[id]); }
    const int rs = (sel >= 0 && sel < (int)ri.size()) ? ri[sel] : 0;
    const int NR = (int)ri.size(), CAP = 184 / PY; const int top = lst_win(NR, sel, CAP);   /* t848: 마지막 줄이 상자 아래 테두리에 닿지 않게 한 줄 덜 */   /* kx-nova: 스크롤 */
    { std::vector<bool> dm(n.size(), false); for (size_t q = 0; q < ri.size(); q++) if (ri[q] == 13 && s.ratio == 2) dm[q] = true;
      const size_t e2 = (size_t)std::min(NR, top + CAP); std::vector<std::string> n2(n.begin() + top, n.begin() + e2); std::vector<bool> d2(dm.begin() + top, dm.begin() + e2); (g_pbcap ? (void)(g_pbcap->base = top) : (void)0, items(c, 40, 44, 256, n2, sel - top, PY, &d2)); }
    lst_arrows(c, top, NR, CAP, 296, 29, 228);
    rbox(c, 320, 24, 304, 220, WH, phr_("선택지"));
    auto row = [&](int i) { return rs == i; };
    auto Y = [&](int id) { int k = -1; for (size_t i = 0; i < ri.size(); i++) if (ri[i] == id) k = (int)i; if (k < 0 || k < top || k >= top + CAP) return -20000; return 44 + (k - top) * PY; };
    const char * sc[] = { T("전역"), phr_("scope_this") }; if (scope_lock) text(c, 344, Y(0), scope == 1 ? T("이 작품 고정") : T("전역 기본값 고정"), scope == 1 ? YL : WH, K); else choices(c, 344, Y(0), sc, 2, scope, WH, row(0));
    { for (int q_ = top; q_ < std::min(NR, top + CAP); q_++) { const int id_ = ri[q_]; if (id_ == 0 || id_ == 12 || id_ == 15 || id_ == 25 || id_ == 26) continue;   /* 정리안 A안: 값 출처 꼬리표 (K-392: 폴더 줄은 꼬리표 없음) */
        const bool ov_ = own && (ovm[cur] & rb[id_]) != 0u; const bool sl_ = q_ == sel;
        int ex_ = 0; if (scope == 0 && rb[id_]) for (int gi_ = 0; gi_ < (int)games.size() && gi_ < MAXG; gi_++) if (ovm[gi_] & rb[id_]) ex_++;   /* t822: 예외 N작품 */
        const bool fa_ = !ov_ && ex_ == 0 && kh_factory_row(true, id_, s);   /* t822: 출하값 */
        char tg_[24]; snprintf(tg_, sizeof tg_, "%s%d", T("예외"), ex_ > 9 ? 9 : ex_);
        { const char * tag_ = ov_ ? T("이 작품") : ex_ > 0 ? tg_ : fa_ ? T("출하값") : T("전역"); text(c, 296 - tw(tag_), 44 + (q_ - top) * PY, tag_, ov_ ? YL : ex_ > 0 ? OR : fa_ ? CY : GY, sl_ ? WH : K); } } }   /* #1478 B3: 꼬리표 오른쪽 정렬 */
    row_name_now.clear(); if (sel >= 0 && sel < (int)n.size()) { row_name_now = n[sel]; if (row_name_now.compare(0, 4, "● ") == 0) row_name_now.erase(0, 4); }
    { const int pp = pre_pos(); const int nb = PRE_NB + (int)presets.size(); const std::string pn = pp >= 0 ? pre_name(pp) : std::string(phr_("preset_custom")); if (row(12)) g_row_val = pn; (void)nb; text(c, 344, Y(12), std::string("< ") + pn + " >", row(12) ? CY : WH, K); }   /* 빌드 6: 프리셋 줄 */
    { const char * du_[] = { T("듀얼"), T("싱글") }; choices(c, 344, Y(23), du_, 2, g.dualscr ? 0 : 1, WH, row(23)); }   /* K-342: 화면 구성 */
    if (scope == 0) { const char * bu_[] = { T("끔"), T("1분"), T("3분"), T("10분") }; choices(c, 344, Y(24), bu_, 4, g.burnmin < 0 ? 0 : g.burnmin > 3 ? 3 : g.burnmin, WH, row(24)); }   /* K-367: 번인 방지(전역) */
    const char * rt[] = { "4:3", "16:10", phr_("정수배") }; choices(c, 344, Y(1), rt, 3, s.ratio, WH, row(1));
    { const char * vp_[] = { s.ratio == 0 ? T("자동") : phr_("가운데"), phr_("위쪽"), phr_("아래쪽") };   /* K-344: 4:3·정사각 화면에서 0 = 자동(위) */  choices(c, 344, Y(16), vp_, 3, s.vpos, s.ratio != 2 ? WH : GY, row(16)); }   /* t848 (K-245: 4:3 도 활성) */
    { char vb_[16]; snprintf(vb_, sizeof vb_, "%+d", s.vofs); barv(c, 340, Y(17), 216, (s.vofs + 40) / 80.0, "-40", "+40", s.ratio != 2 ? WH : GY, row(17)); text(c, 566, Y(17), vb_, WH, K); }   /* v076c 3841: 세로 이동 */
    { const char * bo_[] = { phr_("끔"), phr_("켬") }; choices(c, 344, Y(18), bo_, 2, s.bosd, WH, row(18)); }   /* v076c: 배속 표시(오버레이에서 이동) */
    { const char * fp_[] = { phr_("끔"), phr_("켬") }; choices(c, 344, Y(19), fp_, 2, s.fpsd ? 1 : 0, WH, row(19)); }   /* v076c: FPS 표시 */
    if (scope == 0) { const char * bp_[] = { phr_("bp_tl"), phr_("bp_tr"), phr_("bp_bl"), phr_("bp_br"), phr_("끔") }; choices(c, 344, Y(20), bp_, 5, s.backpos, WH, row(20)); }   /* v076c: 뒤로가기 위치 */
    const char * sh[] = { "sharp", "nearest" }; choices(c, 344, Y(2), sh, 2, s.shader == 2 ? 1 : 0, WH, row(2));   /* t856 (슨상 07:47 「샤퍼는 삭제 해도 되고」): sharper 삭제 - 저장된 3 은 sharp 로 읽음 */
    char b[16]; const int fxv[4] = { s.scan, s.mask, s.bleed, s.glow };
    for (int i = 0; i < 4; i++) { int y = Y(3 + i); if (fxv[i] <= 0) snprintf(b, sizeof b, "%s", phr_("끔")); else snprintf(b, sizeof b, "%d%%", fxv[i] * 10); barv(c, 340, y, 216, fxv[i] / 10.0, phr_("끔"), phr_("최대"), WH, row(3 + i)); text(c, 566, y, b, WH, K); }
    snprintf(b, sizeof b, "%.2f", s.curve_f()); barv(c, 340, Y(7), 216, s.curve / 10.0, phr_("평면"), phr_("최대"), WH, row(7)); text(c, 566, Y(7), b, WH, K);
#if !defined(__ANDROID__)
    if (scope == 0) { const char * wm[] = { "x1", "x2", "x3", "x4", "x5", phr_("사용자 지정") }; unsigned dmk = 0; for (int i = 0; i < WMN; i++) if (i + 1 > wmax) dmk |= 1u << i;
      choicesd(c, 344, Y(8), wm, 6, wmult ? wmult - 1 : 5, WH, dmk);
      const char * fsc[] = { phr_("창 모드"), phr_("전체화면") }; choices(c, 344, Y(9), fsc, 2, fs_now ? 1 : 0, WH, row(9)); }   /* t52i (B3) */
#endif
    { char pb[32]; if (s.phos == 0) snprintf(pb, sizeof pb, "%s", phr_("ph_lv0")); else snprintf(pb, sizeof pb, "%d %d %d %d", s.ph_beam(), s.ph_pers(), s.ph_breath(), s.ph_glow());
      text(c, 344, Y(13), std::string(pb) + "  >", s.ratio == 2 ? GY : WH, K); }
    if (scope == 0) text(c, 344, Y(14), std::string(phr_(bgx_fxkey(g.bgfx))) + "  >", WH, K);   /* kx-bg */   /* t662 (#635): phosphor page summary */
    if (scope == 0) { const char * shm[] = { phr_("shim_m0"), phr_("shim_m1"), phr_("shim_m2") }; text(c, 344, Y(15), std::string(shm[clampi(g.shim, 0, 2)]) + "  >", WH, K); }   /* #1478: 메뉴 꾸밈 줄 */
    if (scope == 0) { const char * mfl[] = { phr_("기본"), phr_("플랫"), phr_("플랫(가운데)") }; choices(c, 344, Y(21), mfl, 3, s.menuflat, WH, row(21)); }   /* K-092: 모양. K-092b: 플랫(가운데) 추가 */
    if (scope == 0) { const char * ma[] = { "16:10", "4:3" }; choices(c, 344, Y(22), ma, 2, s.menu_ar ? 1 : 0, WH, row(22)); }   /* K-103: 메뉴 화면비(전역 전용, 기본 16:10) */
    char wb[192]; if (wmult) snprintf(wb, sizeof wb, phr_("창 x%d (%dx%d) · 회색 = 모니터에 안 들어감 · Alt+[ ]"), wmult, 640 * wmult, 480 * wmult); else snprintf(wb, sizeof wb, phr_("창 사용자 지정 %dx%d · 테두리로 끈 크기 · Alt+[ ]"), winw, winh);
    static std::string wd; wd = wb;
    static const char * dd[] = { "desc_scope", "desc_ratio", "desc_filter", "desc_scan", "desc_mask", "desc_bleed", "desc_glow", "desc_curve" };
    int exn_ = 0; if (scope == 0 && rs > 0 && rs < 14 && rb[rs]) for (int gi_ = 0; gi_ < (int)games.size() && gi_ < MAXG; gi_++) if (ovm[gi_] & rb[rs]) exn_++;   /* t822: 예외 N작품 */
    char exb_[96]; snprintf(exb_, sizeof exb_, "%s %d%s", T("예외"), exn_, T("작품: 이 줄 값을 따로 씀"));
    /* #1478 B1·B2: 미리보기 상자 제거 → 주황 안내 상자를 두 줄로 접어 고정 표시(흐르는 한 줄 대신). 아래에 한 줄 상태·저장함 */
    { const std::string dtx = rs == 24 ? dkey(T("번인 방지: 가만히 있는 화면을 자동으로 끄거나 어둡게 하고 그림을 조금씩 옮겨 자국을 줄입니다.")) : rs == 23 ? dkey(T("화면 구성: 듀얼 = 아래 화면에 조작판을 띄웁니다. 싱글 = 위 화면만 쓰고 아래 화면은 비워 둡니다(공략집 등 다른 앱용).")) : rs == 22 ? dkey(phr_("메뉴 화면비: 메뉴를 16:10 정본(정사각 픽셀, 가로 누르기 없음)으로 볼지, 4:3판(가로 1/1.2 누름, 옛 모양)으로 볼지 정합니다. 게임 화면의 비율(줄 1)은 바꾸지 않습니다.")) : rs == 21 ? dkey(T("모양: 메뉴의 테두리·칸·버튼 상자를 없앤 플랫 표시입니다. 글자와 화살표만 남습니다. 기본은 지금 모양 그대로. 플랫(가운데)은 같은 내용을 화면 가운데 한 덩어리로 모읍니다.")) : rs == 25 ? dkey(T("효과: 프리셋·필터·주사선·마스크·RGB 번짐·빛 번짐·곡면·형광체를 정합니다.")) : rs == 26 ? dkey(T("화면에 띄우는 것: FPS 표시·배속 표시·뒤로가기 위치를 정합니다.")) : rs == 18 ? dkey(T("배속 표시: 배속 중임을 화면에 알려 줍니다. (배속 방식·배율은 속도에서 정합니다.)")) : rs == 19 ? dkey(T("FPS 표시: 속도(FPS)를 화면 구석에 보입니다. 이 작품만 따로 정할 수도 있습니다.")) : rs == 20 ? dkey(T("뒤로가기 위치: 화면 한 귀퉁이에 뒤로가기 표시를 둘 곳을 정합니다.")) : rs == 17 ? dkey(T("세로 이동: 게임 화면을 위(-)·아래(+)로 PC-98 도트 단위로 옮깁니다(±40). ○ = 0 으로 되돌림. 넘치는 부분은 잘리고 빈 곳은 검정입니다. 이 작품만 따로 정할 수도 있습니다.")) : rs == 16 ? dkey(T("화면 위치: 게임 화면을 화면 위·가운데·아래 중 어디에 붙일지 정합니다. 남는 검은 띠는 반대쪽으로 모이고, 오버레이 버튼은 4:3 기준 자리에 그대로 있습니다.")) : rs < 8 ? dkey(phr_(dd[rs])) : rs == 15 ? dkey(phr_("set_d4")) : rs == 14 ? dkey(phr_("desc_bg")) : rs == 13 ? dkey(phr_("desc_phos")) : rs == 12 ? dkey(phr_("desc_preset")) : rs == 11 ? dkey(phr_("desc_indiv_reset")) : rs == 9 ? dkey(phr_("desc_fullscr")) : wd;
      std::vector<std::string> dl = wrap_words(ind ? std::string(phr_("indiv_pre")) + "  ·  " + dtx : dtx, 560); if (dl.size() > 3) dl.resize(3);   /* v076zi #4078-3⑤: 설정 하위와 같은 「● 개별  ·  설명」 꼴 */
      const int dh = dl.size() > 2 ? 72 : 52; desc(c, 252, dh, dl);
      const int ny = 252 + dh + 8;
      if (save_note_pend) { save_note = std::string(T("저장함: ")) + row_name_now + (g_row_val.empty() ? std::string() : " = " + g_row_val) + (scope == 1 && row_name_now.find(std::string(" (") + T("전역") + ")") != std::string::npos ? "" : scope == 1 ? T(" (이 작품)") : T(" (전역)")); save_note_pend = 0; }
      if (!save_note.empty() && ts_ms < save_note_until) { if (flat_on(c)) { std::string st2_ = fit(save_note, 560); int sx2_ = 320 - tw(st2_) / 2; c.rect(sx2_ - 8, ny - 2, tw(st2_) + 16, 20, K); text(c, sx2_, ny, st2_, YL, K); } else { c.rect(16, ny - 2, 608, 20, K); text(c, 24, ny, fit(save_note, 592), YL, K); } }   /* t822: 잔상 지움 + K-092c 플랫 띠 */
      else text(c, 24, ny, fit(exn_ > 0 ? std::string(exb_) : std::string(T("값을 바꾸면 이 화면에도 바로 적용됩니다.")), 592), exn_ > 0 ? OR : WH, K); }
    const bool ibk = own && (rs < 15 || (rs >= 16 && rs <= 19)) && (ovm[cur] & indiv_bit(S_SCREEN, rs));
    helpline(c, ibk ? phr_("indiv_help") : phr_("↑↓:선택, ←→:값, ○:결정, ×:취소(되돌림), △:출하 시 설정"));
}
inline Act Ui::k_screen_conf(UKey k, Act & a) {
    if (scr == S_CONF && tmini) { if (k == UK_CANCEL) { tmini = false; a.t = A_RESUME; return a; }   /* t862f: 작은 창 — × = 게임으로 돌아감 */
        if (k == UK_OK || k == UK_LEFT || k == UK_RIGHT) { const std::vector<int> ri_ = rowids(S_CONF); const int id_ = (sel >= 0 && sel < (int)ri_.size()) ? ri_[sel] : 0; const int d_ = k == UK_LEFT ? -1 : 1; Settings & s_ = g;
            if (id_ == 55) { if (k != UK_LEFT) { a.t = A_EXTRA; a.arg = 7; a.game = cur; } return a; }
            if (id_ == 52) { int q_ = (s_.touchbar ? 1 + s_.tstyle : 0) + (d_ < 0 ? 2 : 1); q_ %= 3; s_.touchbar = q_ ? 1 : 0; if (q_) s_.tstyle = q_ - 1; }
            else if (id_ == 53) { int q_ = (s_.touchui != 1 ? 0 : s_.touchmode ? 2 : 1) + (d_ < 0 ? 2 : 1); q_ %= 3; s_.touchui = q_ ? 1 : 0; if (q_) s_.touchmode = q_ == 2 ? 1 : 0; }
            else if (id_ == 54) { if (s_.touchmode) s_.touchdir2 = s_.touchdir2 ? 0 : 1; else s_.touchdir = s_.touchdir ? 0 : 1; }
            else if (id_ == 56) s_.tstick = s_.tstick ? 0 : 1;
            else if (id_ == 57) s_.tmmode = s_.tmmode ? 0 : 1;
            else if (id_ == 58) s_.taccel = (s_.taccel + d_ + 3) % 3;
            else if (id_ == 59) s_.tsens = (s_.tsens + d_ + 3) % 3;
            else if (id_ == 60) s_.trclick = s_.trclick ? 0 : 1;
            else return a;
            save_now = true; dirty = true; a.t = A_APPLY; return a; } }   /* 누르기·좌우 = 값 바꿈(바로 저장) */
    if (k == UK_CANCEL && scr == S_SCREEN && ov::g_helpdev == 2 && backup_has) { backup_has = false; dirty = true; }   /* K-348: 손으로 쓸 때 뒤로(화살표) = 바꾼 값 그대로 두고 나감. 손에는 「결정」 이 따로 없어 되돌리면 값을 남길 길이 없다. 패드·키보드의 취소(되돌림)는 그대로 */
    if (scr == S_SCREEN && phos_pg) return k_phos(k, a);
    if (scr == S_SCREEN && bgfx_pg) return k_bgfx(k, a);   /* t662 (#635) */
    if (scr == S_CONF && bgfx_pg) return k_bgfx(k, a);   /* K-392: 메뉴와 글꼴 > 배경 효과 */
    if (scr == S_SCREEN && (scr_fx_pg || scr_osd_pg) && k == UK_CANCEL) { const int fid = scr_fx_pg ? 25 : 26; scr_fx_pg = false; scr_osd_pg = false; sel = rowidx(S_SCREEN, fid); return a; }   /* K-392: 하위 폴더에서 뒤로 = 폴더 줄 위 */
    const Scr scr0 = scr; const std::vector<int> ri = rowids(scr0); const int sidx = sel; const int sid = (sidx >= 0 && sidx < (int)ri.size()) ? ri[sidx] : 0;
    if (k == UK_TRI && scope == 1 && cur >= 0 && cur < MAXG) {   /* build 9: triangle on a marked line = that line back to the global value */
        const unsigned long long ib = indiv_bit(scr0, sid);   /* K-394: 개별 비트가 있는 줄은 전부 (82 MIDI 음원 포함 — 옛 목록에서 빠졌었다) */
        if (ib && (ovm[cur] & ib)) { ov_set(cur, ovm[cur] & ~ib); sync_t(cur); dirty = true; a.t = A_APPLY; return a; }
    }
    struct Gd { Ui & u; Scr s0; int sidx, sid, gi; bool have; Settings pre;   /* #587: 줄 위치 ↔ 실제 줄 번호 · 이 작품 범위에서 바뀐 줄만 개별 값으로 */
        ~Gd() { if (u.scr != s0) return; if (u.nav_skip) { u.nav_skip = false; return; } if (u.sel == sid) u.sel = sidx;
                if (have && u.scope == 1 && u.cur == gi && gi >= 0 && gi < Ui::MAXG) { unsigned long long d = Ui::diff_bits(pre, u.t[gi]); if (d) u.ov_set(gi, u.ovm[gi] | d); u.sync_t(gi); } } } gd{ *this, scr0, sidx, sid, cur, false, Settings() };
    if (scope == 1 && cur >= 0 && cur < MAXG) { sync_t(cur); gd.pre = t[cur]; gd.have = true; }
    sel = sid;
    do { {
        if (k == UK_CANCEL && (((scr == S_SCREEN) && sel >= 11 && sel <= 15) || ((scr == S_CONF) && (sel == 14 || sel == 61 || sel == 86 || (sel >= 38 && sel <= 47))))) { if (!(scr == S_SCREEN)) { cb_has = false; a.t = A_APPLY; dirty = true; }   /* t52i: × = 뒤로. 값은 바뀐 순간부터 저장 대상 */ if ((scr == S_SCREEN) && backup_has) { dirty = true; eff() = backup; if (bk_cur >= 0 && bk_cur < MAXG) { ov_set(bk_cur, bk_ovm); sync_t(bk_cur); } backup_has = false; a.t = A_APPLY; if (wmult != bk_wmult || winw != bk_winw || winh != bk_winh) { wmult = bk_wmult; winw = bk_winw; winh = bk_winh; a.t = A_WINMULT; a.arg = wmult; } } leave_cfg(); break; }   /* t853 (#1646): 뒤로(×)를 삼키던 줄들 - 개별 초기화 · 폴더 줄 · 화면 설정 11~15 - 186줄과 같은 동작 */
        if ((scr == S_SCREEN && sel == 11) || (scr == S_CONF && sel == 14 && conf_grp != 17)) { if (k == UK_OK) { sel = sidx; indiv_yn_open(scr0, false); break; } }   /* 개별 설정 초기화 (K-394: 다른 키는 삼키지 않는다) */
        if (scr == S_CONF && sel == 13 && (k == UK_OK || k == UK_LEFT || k == UK_RIGHT)) { lang_step(k == UK_LEFT ? -1 : 1); break; }   /* K-037: 언어 한 칸(lang_step: 디바운스 250ms) — 문구만 갈아끼움, 목록 재로딩 없음 */
        if (scr == S_CONF && sel == 15 && conf_grp != 17 && (k == UK_OK || k == UK_LEFT || k == UK_RIGHT)) { if (k != UK_LEFT) kha_datadir_pick(); break; }   /* K-171b 2단계: 데이터 폴더 다시 지정(○·→) */
        if (scr == S_CONF && sel == 51 && k == UK_OK) { open_font(3, S_CONF); break; }
        if (scr == S_CONF && sel >= 11 && sel <= 12 && (k == UK_OK || k == UK_LEFT || k == UK_RIGHT)) { if (k == UK_OK) open_font(sel - 11, S_CONF); break; }   /* t52f: 글꼴 행 — K-394: △는 장 전체 되돌림으로 흘려보낸다 */
        if (scr == S_CONF && sel == 37 && (k == UK_OK || k == UK_RIGHT)) { go(S_LINES, 0); break; }   /* t844: 줄 음량 */
        if (scr == S_CONF && sel == 90 && k == UK_OK) { kha_appsaves_go(); break; }   /* K-412 */
        if (scr == S_CONF && (sel == 88 || sel == 89) && (k == UK_OK || k == UK_RIGHT)) { go(sel == 88 ? S_HELP : S_ABOUT, 0); break; }   /* K-393: 시스템 장의 조작 안내·정보 — K-394: 다른 키는 아래로 흘려보낸다 */
        if (scr == S_CONF && ((sel >= 38 && sel <= 47) || sel == 61 || sel == 86) && (k == UK_OK || k == UK_RIGHT)) {   /* #1478: 폴더 줄 · 패드 버튼(41) · 진단(46) · 부팅 시퀀스 다시 보기(47) — K-394: ×·△는 장 처리로 */
            const int ch = conf_child(sel);
            if (ch) { conf_grp = ch; go(S_CONF, 0); nav_skip = true; }
            else if (sel == 41) { pad_from_game = false; go(S_PAD, 0); }   /* K-060b #15 */
            else if (sel == 42) { touch_from_conf = true; go(S_TOUCH, 0); }   /* K-390: 터치 키 배치(범위 계승) */
            else if (sel == 46) { diag_wait = 0; diag_ans.clear(); diag_ret = S_CONF; go(S_DIAG, 0); }
            else if (sel == 47 && k == UK_OK) { a.t = A_EXTRA; a.arg = 2; a.game = cur; }
            break; }
        if (scr == S_CONF && sel == 4 && conf_grp != 0 && (k == UK_OK || k == UK_LEFT || k == UK_RIGHT)) { Settings & s4 = edit(); s4.pad = s4.pad == 1 ? 0 : 1; dirty = true; a.t = A_APPLY; save_note_pend = 1; save_note_until = ts_ms + 2500; return a; }   /* #1478: 결정 버튼 = 컨트롤러 페이지 줄 */
        if (scr == S_CONF && sel == 4 && conf_grp == 0 && (k == UK_OK || k == UK_LEFT || k == UK_RIGHT)) { if (k == UK_OK) { pad_from_game = false; go(S_PAD, 0); } break; }   /* t48e (#646) · K-060b #15 */
#if defined(__ANDROID__)
        if (scr == S_CONF && sel == 81 && (k == UK_OK || k == UK_LEFT || k == UK_RIGHT)) { g_sndbuf = (g_sndbuf + (k == UK_LEFT ? 3 : 1)) % 4; if (g_kha_save) g_kha_save(); dirty = true; break; }   /* t137: 소리 버퍼 · M3-7 */
#endif
#if defined(__ANDROID__)
        if (scr == S_CONF && sel == 28 && (k == UK_OK || k == UK_LEFT || k == UK_RIGHT)) { if (scope == 1 && cur >= 0 && cur < MAXG) { const int cv_ = (ovm[cur] & (1u << 31)) ? t[cur].cpucore : g_cpucore; t[cur].cpucore = cv_ ? 0 : 1; ov_set(cur, ovm[cur] | (1u << 31)); dirty = true; a.t = A_APPLY; save_note_pend = 1; save_note_until = ts_ms + 2500; return a; } g_cpucore = g_cpucore ? 0 : 1; if (g_kha_save) g_kha_save(); dirty = true; break; }   /* v076y: 이 작품 범위면 작품별 값(비트 31) */   /* t733: CPU 코어 빠름/호환 (다음 시작부터) */
        if (scr == S_CONF && sel == 27 && (k == UK_OK || k == UK_LEFT || k == UK_RIGHT)) {   /* E3R: 글꼴 폴더(27) */
            if (k == UK_LEFT || k == UK_RIGHT) {
                if (ov::g_kha_fontdir.empty()) { if (!kha_fontdir_pick()) break; }
                else kha_fontdir_set("");
            } else if (ov::g_kha_fontdir.empty()) kha_font_rescan();
            else if (!kha_fontdir_pick()) break;
            dirty = true; break; }
#endif   /* E3R */
        bool scr_s = scr == S_SCREEN; int nrow = scr_s ? 11 : 14;
        if (scr_s && sel == 9 && (k == UK_LEFT || k == UK_RIGHT || k == UK_OK)) { a.t = A_FULLSCR; return a; }   /* t52i (B3): 전체화면 줄 - 좌우·○ 로 바로 오간다 */
        if (scr_s && sel == 12 && (k == UK_LEFT || k == UK_RIGHT || k == UK_OK)) {   /* 빌드 6: 프리셋 - ←→ 고르면 바로 적용(즉시 미리보기), ○ = 저장 칸에서 저장 · 내 프리셋에서 삭제 확인 */
            const int np = (int)presets.size(), tot = pre_total(); int p = pre_pos();
            if (k == UK_OK) {
                if (p >= PRE_NB && p < PRE_NB + np) { sel = sidx; yn_open(scr0, YN_PREDEL, phr_("preset_q1"), phr_("preset_q2"), std::string(), p); }
                else if (p == PRE_NB + np && np < PRE_MAX) { pre_add(eff()); }
                break; }
            if (p < 0) p = (k == UK_RIGHT) ? tot - 1 : 0;
            p = (p + (k == UK_RIGHT ? 1 : tot - 1)) % tot; pre_i = p;
            if (p < PRE_NB + np) { pre_copy(eff(), pre_get(p)); a.t = A_APPLY; dirty = true; save_note_pend = 1; save_note_until = ts_ms + 2500; }
            return a; }
        if (scr_s && sel == 13) { if (k == UK_OK || k == UK_RIGHT) { phos_pg = true; sel = 0; } return a; }
        if (scr_s && sel == 14) { if (k == UK_OK || k == UK_RIGHT) { bgfx_pg = true; sel = 0; } return a; }   /* kx-bg */   /* t662 (#635): open the phosphor page */
        if (scr_s && sel == 15) { if (k == UK_OK || k == UK_RIGHT) { go(S_SHIM, 0); } return a; }   /* #1478: 메뉴 꾸밈 (전역 범위) */
        if (scr_s && sel == 25 && (k == UK_OK || k == UK_RIGHT)) { scr_fx_pg = true; scr_osd_pg = false; sel = 0; return a; }   /* K-392: 효과 > — K-394: 다른 키는 삼키지 않는다 */
        if (scr_s && sel == 26 && (k == UK_OK || k == UK_RIGHT)) { scr_osd_pg = true; scr_fx_pg = false; sel = 0; return a; }   /* K-392: 화면에 띄우는 것 > */
        if (scr == S_CONF && conf_grp == 17 && sel == 14 && (k == UK_OK || k == UK_RIGHT)) { bgfx_pg = true; sel = 0; return a; }   /* K-392: 메뉴와 글꼴 > 배경 효과 (화면 줄 14) */
        if (scr == S_CONF && conf_grp == 17 && sel == 15 && (k == UK_OK || k == UK_RIGHT)) { go(S_SHIM, 0); return a; }   /* K-392: 메뉴와 글꼴 > 메뉴 꾸밈 (화면 줄 15) */
        if (scr == S_CONF && conf_grp == 17 && sel == 21 && (k == UK_LEFT || k == UK_RIGHT || k == UK_OK)) { g.menuflat = clampi(g.menuflat + (k == UK_LEFT ? -1 : 1), 0, 2); dirty = true; a.t = A_APPLY; save_note_pend = 1; save_note_until = ts_ms + 2500; return a; }   /* K-392: 모양 (화면 줄 21) */
        if (scr == S_CONF && conf_grp == 17 && sel == 22 && (k == UK_LEFT || k == UK_RIGHT || k == UK_OK)) { g.menu_ar = clampi(g.menu_ar + (k == UK_LEFT ? -1 : 1), 0, 1); dirty = true; a.t = A_APPLY; save_note_pend = 1; save_note_until = ts_ms + 2500; return a; }   /* K-392: 메뉴 화면비 (화면 줄 22) */
        /* K-060b #8: CONF-15 조작 삭제 (SCREEN-19 한 곳만) */
        if (scr == S_SCREEN && sel == 19 && (k == UK_LEFT || k == UK_RIGHT || k == UK_OK)) { Settings & fs_ = eff(); fs_.fpsd = fs_.fpsd ? 0 : 1; a.t = A_APPLY; dirty = true; return a; }   /* v076c: FPS 표시(전역) — 화면 페이지로 이동 */
        if (sel == 0 && k == UK_OK && scope == 0 && !scope_lock) { ov::g_tap_half = 0; sel = sidx; indiv_yn_open(scr0, true); break; }   /* t147d: 전역 범위에서 ○ = 전역 일괄 적용 켬/끔 */
        if (scr == S_CONF && sel == 55 && in_game && (k == UK_OK || k == UK_RIGHT)) { a.t = A_EXTRA; a.arg = 7; a.game = cur; return a; }   /* t862c: 터치 배치 편집 — K-394: 다른 키는 삼키지 않는다 */
        if (scr_s && sel == 17 && k == UK_OK) { Settings & sv_ = edit(); sv_.vofs = 0; dirty = true; a.t = A_APPLY; save_note_pend = 1; save_note_until = ts_ms + 2500; return a; }   /* v076c 3841: ○ = 0 으로 되돌리기 */
        if (scr == S_CONF && sel == 78 && k == UK_OK) { Settings & s78_ = edit(); s78_.fmresp = (s78_.fmresp + 1) % 3; dirty = true; a.t = A_APPLY; save_note_pend = 1; save_note_until = ts_ms + 2500; return a; }   /* zz15 */
        if (scr == S_CONF && sel == 79 && k == UK_OK) { Settings & s79_ = edit(); std::vector<std::string> so_; midi_sf_opts(so_); s79_.midi_sf = midi_sf_step_name(so_, s79_.midi_sf, 1); dirty = true; a.t = A_APPLY; save_note_pend = 1; save_note_until = ts_ms + 2500; return a; }   /* K-007: SF 다음 후보 */
        if (scr == S_CONF && sel == 82 && k == UK_OK) { Settings & s82_ = edit();
#if defined(__ANDROID__)
            s82_.midi_synth = (s82_.midi_synth + 1) % 3;
#else   /* K-173: 외부까지 4종 */
            s82_.midi_synth = (s82_.midi_synth + 1) % 4;
#endif
            dirty = true; a.t = A_APPLY; save_note_pend = 1; save_note_until = ts_ms + 2500; return a; }   /* K-071: MIDI 음원 GM/MT-32/CM-32L 다음 후보 (82행). K-083: 3종 */
#if !defined(__ANDROID__)   /* K-173: 외부 장치 줄 (85행, 윈도만). 목록 순환 */
        if (scr == S_CONF && sel == 85 && (k == UK_OK || k == UK_LEFT || k == UK_RIGHT)) {
            Settings & s85_ = edit();
            std::vector<std::string> ec_, er_;
            kh_midi_ext_lists(ec_, er_);
            const int d85_ = k == UK_LEFT ? -1 : 1;
            const int n85_ = (int)ec_.size() <= 0 ? 1 : (int)ec_.size();
            int p85_ = 0;
            for (size_t qi = 0; qi < ec_.size(); qi++) if (ec_[qi] == s85_.midi_extdev) p85_ = (int)qi;
            p85_ = (p85_ + d85_ + n85_) % n85_;
            s85_.midi_extdev = p85_ >= 0 && p85_ < (int)ec_.size() ? ec_[(size_t)p85_] : std::string();
            dirty = true; a.t = A_APPLY; save_note_pend = 1; save_note_until = ts_ms + 2500; return a; }
#endif
        if (scr == S_CONF && sel == 83 && k == UK_OK) { Settings & s83_ = edit(); s83_.midi_reverb = (s83_.midi_reverb + 1) % 4; dirty = true; a.t = A_APPLY; save_note_pend = 1; save_note_until = ts_ms + 2500; return a; }   /* K-109: MIDI 리버브 다음 후보 (83행) */
        if (scr == S_CONF && sel == 84 && k == UK_OK) { Settings & s84_ = edit(); s84_.midi_chorus = (s84_.midi_chorus + 1) % 4; dirty = true; a.t = A_APPLY; save_note_pend = 1; save_note_until = ts_ms + 2500; return a; }   /* K-109: MIDI 코러스 다음 후보 (84행) */
        Settings & s = (sel == 0) ? eff() : edit();
        UKey kk = k;   /* kx-touch: 선택지 없는 값 줄을 탭(○)하면 오른쪽 절반 = 오른쪽 키, 왼쪽 절반 = 왼쪽 키 */
        if (k == UK_OK && ov::g_tap_half != 0) { const int th = ov::g_tap_half; const bool fresh = ov::tap_now_ms() - ov::g_tap_ms < 400; ov::g_tap_half = 0;
            bool sl = false; if (fresh) { /* K-340: 목록에 없는 값 줄은 손으로 누르면 ○ 로 처리돼 윗단으로 빠졌다 — 0·33·36·67~76·80·86, 화면 21·22 넣음 */ if (scr_s) sl = (sel >= 0 && sel <= 8) || (sel >= 16 && sel <= 18) || (sel >= 20 && sel <= 24);   /* K-367: 24 번인 방지 탭 절반 */ else sl = (sel >= 0 && sel <= 2) || sel == 33 || sel == 36 || (sel >= 67 && sel <= 76) || sel == 80 || sel == 87 || (sel >= 48 && sel <= 50) || sel == 52 || sel == 53 || sel == 54 || (sel >= 5 && sel <= 10) || (sel >= 16 && sel <= 26) || sel == 34 || sel == 35 || (sel >= 29 && sel <= 32) || (sel >= 56 && sel <= 60) || (sel >= 62 && sel <= 66); }
            if (fresh && (th == 2 || sel == 0)) {   /* sel 0 = 적용 범위: 위 화면에서는 오른쪽 선택지를 눌러 바꾼다 */ if (sl) { dirty = true; return a; } }   /* K-340: 이름 쪽 = 줄만 고름(○ 로 치면 저장하고 윗단으로 나가 버린다) */
            else if (sl) kk = th > 0 ? UK_RIGHT : UK_LEFT; }
        if (kk == UK_LEFT || kk == UK_RIGHT) {
            int d = (kk == UK_RIGHT) ? 1 : -1;
            if (scr_s && sel == 8) {   /* 창 배율(전역): 모니터에 들어가는 다음/이전 배율 */
                int m = wm_next(d); if (m > 0) { wmult = m; a.t = A_WINMULT; a.arg = m; dirty = true; }
                return a;
            }
            if (sel == 0) { if (!scope_lock) scope_step(d); }
            else if (scr_s) {
                if (sel == 1) s.ratio = clampi(s.ratio + d, 0, 2);
                if (sel == 2) { int fi_ = s.shader == 2 ? 1 : 0; fi_ += d > 0 ? 1 : -1; if (fi_ < 0) fi_ = 0; if (fi_ > 1) fi_ = 1; s.shader = fi_ == 1 ? 2 : 0; }   /* t48c: 필터 = sharp / nearest */
                if (sel == 16) { s.vpos = clampi(s.vpos + d, 0, 2); if (s.ratio != 2) { if (s.vpos == 1) s.ovpos_edge = 0; else if (s.vpos == 2) s.ovpos_edge = 1; } }   /* t848: 화면 위치 · t849: 위 → 오버레이 변 아래, 아래 → 변 위, 가운데 → 사용자 값 유지(16:10 일 때만) */
                if (sel == 17) s.vofs = clampi(s.vofs + d, -40, 40);   /* v076c 3841 */
                if (sel == 18) s.bosd = clampi(s.bosd + d, 0, 1);   /* v076c */
                if (sel == 20) s.backpos = clampi(s.backpos + d, 0, 4);   /* v076c */
                if (sel == 23) { g.dualscr = g.dualscr ? 0 : 1; save_now = true; }   /* K-342: 화면 구성 = 늘 전역 값 */
                if (sel == 24) { g.burnmin = clampi(g.burnmin + d, 0, 3); save_now = true; }   /* K-367: 번인 방지 = 늘 전역 값 */
                if (sel == 21) s.menuflat = clampi(s.menuflat + d, 0, 2);   /* K-092: 모양. K-092b: 2 플랫(가운데) 추가 */
                if (sel == 22) s.menu_ar = clampi(s.menu_ar + d, 0, 1);   /* K-103: 메뉴 화면비 0 16:10 / 1 4:3 */
                { if (sel == 3) s.scan = clampi(s.scan + d, 0, 10); if (sel == 4) s.mask = clampi(s.mask + d, 0, 10); if (sel == 5) s.bleed = clampi(s.bleed + d, 0, 10); if (sel == 6) s.glow = clampi(s.glow + d, 0, 10); if (sel == 7) s.curve = clampi(s.curve + d, 0, 10); }   /* t48c: 필터와 상관없이 효과를 켠다. 바꾸면 A_APPLY 로 곧바로 화면에 반영 */
                a.t = A_APPLY;
            } else {
                if (sel == 1) s.bgm = clampi(s.bgm + d, 0, 8);
                if (sel == 2) s.se = clampi(s.se + d, 0, 8);
                if (sel == 78) s.fmresp = (s.fmresp + d + 3) % 3;   /* zz15 */
                if (sel == 79) { std::vector<std::string> so2_; midi_sf_opts(so2_); s.midi_sf = midi_sf_step_name(so2_, s.midi_sf, d); }   /* K-007 */
#if defined(__ANDROID__)
                if (sel == 82) s.midi_synth = (s.midi_synth + d + 3) % 3;   /* K-071: MIDI 음원 GM/MT-32/CM-32L (82행). K-083: 3종 */
#else   /* K-173: 외부까지 4종 */
                if (sel == 82) s.midi_synth = (s.midi_synth + d + 4) % 4;
                if (sel == 85) { std::vector<std::string> ec2_, er2_; kh_midi_ext_lists(ec2_, er2_); const int n2_ = (int)ec2_.size() <= 0 ? 1 : (int)ec2_.size(); int p2_ = 0; for (size_t qi = 0; qi < ec2_.size(); qi++) if (ec2_[qi] == s.midi_extdev) p2_ = (int)qi; p2_ = (p2_ + d % n2_ + n2_) % n2_; s.midi_extdev = p2_ >= 0 && p2_ < (int)ec2_.size() ? ec2_[(size_t)p2_] : std::string(); }   /* K-173: 외부 장치 다음·이전 후보 (85행) */
#endif
                if (sel == 83) s.midi_reverb = (s.midi_reverb + d + 4) % 4;   /* K-109: MIDI 리버브 0..3 (83행) */
                if (sel == 84) s.midi_chorus = (s.midi_chorus + d + 4) % 4;   /* K-109: MIDI 코러스 0..3 (84행) */
                if (sel == 36) s.vo = clampi(s.vo + d, 0, 8);   /* t831: 음성·PCM */
                if ((sel >= 70 && sel <= 76) || sel == 80) {   /* M15c: 통로 슬라이더 0..100 (←→ 5씩, 값 바꾸면 A_APPLY -> gh_apply_volume) (K-009: 80 MIDI) */
                    int *vp_ = sel == 70 ? &s.vol_fm : sel == 71 ? &s.vol_ssg : sel == 72 ? &s.vol_ssgv : sel == 73 ? &s.vol_rhy : sel == 74 ? &s.vol_adp : sel == 75 ? &s.vol_p86 : sel == 76 ? &s.vol_cd : &s.vol_midi;
                    *vp_ = clampi(*vp_ + d * 5, 0, 100); }
                if (sel == 5) s.bmult = clampi(s.bmult + d, 0, 4);
                if (sel == 18) { if (dos_scope() && scope == 1) s.cpuspd = dos_spd_val(clampi(dos_spd_pos() + d, 0, 4)); else s.cpuspd = clampi((s.cpuspd > 3 ? 0 : s.cpuspd) + d, 0, 3); }
                if (sel == 6) s.bmode = clampi(s.bmode + d, 0, 2);
                if (sel == 7) s.bsound = clampi(s.bsound + d, 0, 2);
                if (sel == 16) s.dsnd = clampi(s.dsnd + d, 0, 2);   /* #641 */
                if (sel == 17) s.dvol = clampi(s.dvol + d, 0, 8);
                if (sel == 19) s.pwrseq = clampi(s.pwrseq + d, 0, 2);
                if (sel == 20) s.hddhum = clampi(s.hddhum + d, 0, 2);
                if (sel == 21) s.hvol = clampi(s.hvol + d, 0, 8);
                if (sel == 26) s.mclick = clampi(s.mclick + d, 0, 1); /*E1R*/
                if (sel == 34) s.vibe = clampi(s.vibe + d, 0, 1);   /* t794 */
                if (sel == 35) s.vibe_pct = clampi(s.vibe_pct + d * 10, 20, 300);   /* t822: 진동 세기 */
                if (sel == 29) s.touchfx = clampi(s.touchfx + d, 0, 3);   /* kx-touch */
                if (sel == 30) s.tfxsz = clampi(s.tfxsz + d, 0, 1);
                if (sel == 31) s.tfxmouse = clampi(s.tfxmouse + d, 0, 1);
                if (sel == 32) s.tmouse = clampi(s.tmouse + d, 0, 1);
                if (sel == 33) s.backpos = clampi(s.backpos + d, 0, 4);   /* kx-touch */
                if (sel == 8) s.boot = clampi(s.boot + d, 0, 1); if (sel == 9) s.bosd = clampi(s.bosd + d, 0, 1);
                if (sel == 10) s.ovbtn = clampi(s.ovbtn + d, 0, 1);   /* E2R: split */
                if (sel == 22) s.ovpos_mode = clampi(s.ovpos_mode + d, 0, 1);   /* E2R */
                if (sel == 23) s.ovpos_edge = clampi(s.ovpos_edge + d, 0, 3);   /* E2R */
                if (sel == 24) s.ovpos_align = clampi(s.ovpos_align + d, 0, 2);   /* E2R */
                if (sel == 25) s.ovpos_free = clampi(s.ovpos_free + d * 5, 0, 100);   /* E2R */
                if (sel == 48) s.ovsize = clampi(s.ovsize + d, 0, 3);   /* t848 */
                if (sel == 49) s.ovalpha = clampi(s.ovalpha + d, 0, 3);
                if (sel == 50) s.ovauto = s.ovauto ? 0 : 1;
                if (sel == 67) { const bool pn_ = g_ui_panel_fn && g_ui_panel_fn(); const int cv_ = s.topctl < 0 ? (pn_ ? 0 : 1) : s.topctl; s.topctl = cv_ ? 0 : 1; save_now = true; }   /* v076c 3851 */
                if (sel == 68) { g.appicon = g.appicon ? 0 : 1; save_now = true; }   /* K-341: 어느 범위에서 눌러도 전역 값 */   /* v076c 3852 */
                if (sel == 87 && env.special && env.setkey) { const bool off_ = env.special(cur, NULL, false) == 0; env.setkey(cur, "special", off_ ? "1" : "0"); env.special(cur, NULL, true); }   /* K-342 */
                if (sel == 69) { s.padlayout = s.padlayout ? 0 : 1; save_now = true; }   /* v076e: 아래 화면 배치 */
                if (sel == 52) { { int q_ = (s.touchbar ? 1 + s.tstyle : 0) + (d < 0 ? 2 : 1); q_ %= 3; s.touchbar = q_ ? 1 : 0; if (q_) s.tstyle = q_ - 1; } save_now = true; }
                if (sel == 53) { int q_ = (s.touchui != 1 ? 0 : s.touchmode ? 2 : 1) + (d < 0 ? 2 : 1); q_ %= 3; s.touchui = q_ ? 1 : 0; if (q_) s.touchmode = q_ == 2 ? 1 : 0; save_now = true; }   /* t862a */
                if (sel == 54) { if (s.touchmode) s.touchdir2 = s.touchdir2 ? 0 : 1; else s.touchdir = s.touchdir ? 0 : 1; save_now = true; }   /* t860: 터치 키 표시 - 고르는 즉시 저장 */
                if (sel == 56) { s.tstick = s.tstick ? 0 : 1; save_now = true; }   /* t869: 마우스 페이지 */
                if (sel == 57) { s.tmmode = s.tmmode ? 0 : 1; save_now = true; }
                if (sel == 58) { s.taccel = (s.taccel + d + 3) % 3; save_now = true; }
                if (sel == 59) { s.tsens = (s.tsens + d + 3) % 3; save_now = true; }
                if (sel == 60) { s.trclick = s.trclick ? 0 : 1; save_now = true; }
                if (sel == 62) s.stk_l = clampi(s.stk_l + d, 0, 2);   /* t869: 패드 스틱 (옛 패드 버튼 화면 줄) */
                if (sel == 63) s.stk_r = clampi(s.stk_r + d, 0, 2);
                if (sel == 64) s.stk_sp = clampi(s.stk_sp + d, 1, 3);
                if (sel == 65) s.dz_l = clampi(s.dz_l + d, 0, 3);
                if (sel == 66) s.dz_r = clampi(s.dz_r + d, 0, 3);
                a.t = A_APPLY;
            }
            dirty = true; (void)nrow;
            if (sel != 0) { save_note_pend = 1; save_note_until = ts_ms + 2500; }   /* 정리안 A안: 문구는 다음 그림에서(새 값이 그려진 뒤) 만든다 */
        } else if (k == UK_TRI) {   /* K-393: 지금 장에 보이는 줄의 값만 처음 값으로 (목록은 rowids/pg_leaf에서 뽑는다) */
            Settings def; Settings & e = eff();
            const std::vector<int> vis = scr_s ? ri : (conf_grp ? pg_leaf(conf_grp) : ri);
            for (int id : vis) {
                if (scr_s) {
                    switch (id) {
                    case 1: e.ratio = Settings::factory_ratio(); break;   /* K-369 */
                    case 2: e.shader = def.shader; break;
                    case 3: e.scan = def.scan; break;
                    case 4: e.mask = def.mask; break;
                    case 5: e.bleed = def.bleed; break;
                    case 6: e.glow = def.glow; break;
                    case 7: e.curve = def.curve; break;
                    case 12: e.shader = def.shader; e.scan = def.scan; e.mask = def.mask; e.bleed = def.bleed; e.glow = def.glow; e.curve = def.curve; e.phos = def.phos; break;   /* K-396b: 비율은 화면 장의 줄이라 안 건드린다 */
                    case 13: e.phos = def.phos; break;
                    case 16: e.vpos = def.vpos; break;
                    case 17: e.vofs = def.vofs; break;
                    case 18: e.bosd = def.bosd; break;
                    case 19: e.fpsd = def.fpsd; break;
                    case 20: e.backpos = def.backpos; break;
                    case 21: e.menuflat = def.menuflat; break;
                    case 22: e.menu_ar = def.menu_ar; break;
                    case 23: e.dualscr = def.dualscr; break;
                    case 24: e.burnmin = def.burnmin; break;
                    default: break;
                    }
                } else if (conf_grp == 17 && id == 14) { g.bgfx = def.bgfx; g.bgspd = def.bgspd; g.bgbri = def.bgbri; }
                else if (conf_grp == 17 && id == 15) { g.shim = def.shim; g.shim_amp = def.shim_amp; g.shim_spd = def.shim_spd; g.shim_glow = def.shim_glow; g.shim_col = def.shim_col; }
                else if (conf_grp == 17 && id == 21) { e.menuflat = def.menuflat; }
                else if (conf_grp == 17 && id == 22) { e.menu_ar = def.menu_ar; }
                else switch (id) {
                    case 1: e.bgm = def.bgm; break;
                    case 2: e.se = def.se; break;
                    case 3: e.device = def.device; break;   /* K-394: 소리 출력 장치도 되돌림 */
                    case 5: e.bmult = def.bmult; break;
                    case 6: e.bmode = def.bmode; break;
                    case 7: e.bsound = def.bsound; break;
                    case 8: e.boot = def.boot; break;
                    case 9: e.bosd = def.bosd; break;
                    case 10: e.ovbtn = def.ovbtn; break;
                    case 16: e.dsnd = def.dsnd; break;
                    case 17: e.dvol = def.dvol; break;
                    case 18: e.cpuspd = def.cpuspd; break;
                    case 19: e.pwrseq = def.pwrseq; break;
                    case 20: e.hddhum = def.hddhum; break;
                    case 21: e.hvol = def.hvol; break;
                    case 22: e.ovpos_mode = def.ovpos_mode; break;
                    case 23: e.ovpos_edge = def.ovpos_edge; break;
                    case 24: e.ovpos_align = def.ovpos_align; break;
                    case 25: e.ovpos_free = def.ovpos_free; break;
                    case 26: e.mclick = def.mclick; break;
#if defined(__ANDROID__)
                    case 28: e.cpucore = def.cpucore; if (scope == 0) { g_cpucore = def.cpucore ? 1 : 0; if (g_kha_save) g_kha_save(); } break;
                    case 81: g_sndbuf = 1; if (g_kha_save) g_kha_save(); break;   /* 출하 기본 단계 1 (kh_draw.h 기본값) */
#endif
                    case 29: e.touchfx = def.touchfx; break;
                    case 30: e.tfxsz = def.tfxsz; break;
                    case 31: e.tfxmouse = def.tfxmouse; break;
                    case 32: e.tmouse = def.tmouse; break;
                    case 33: e.backpos = def.backpos; break;
                    case 52: e.touchbar = def.touchbar; e.tstyle = def.tstyle; break;   /* K-394: 터치 줄 셋 */
                    case 53: e.touchmode = def.touchmode; e.touchui = 0; break;
                    case 54: e.touchdir = def.touchdir; e.touchdir2 = def.touchdir2; break;
                    case 34: e.vibe = def.vibe; break;
                    case 35: e.vibe_pct = def.vibe_pct; break;
                    case 36: e.vo = def.vo; break;
                    case 48: e.ovsize = def.ovsize; break;
                    case 49: e.ovalpha = def.ovalpha; break;
                    case 50: e.ovauto = def.ovauto; break;
                    case 56: e.tstick = def.tstick; break;
                    case 57: e.tmmode = def.tmmode; break;
                    case 58: e.taccel = def.taccel; break;
                    case 59: e.tsens = def.tsens; break;
                    case 60: e.trclick = def.trclick; break;
                    case 62: e.stk_l = def.stk_l; break;
                    case 63: e.stk_r = def.stk_r; break;
                    case 64: e.stk_sp = def.stk_sp; break;
                    case 65: e.dz_l = def.dz_l; break;
                    case 66: e.dz_r = def.dz_r; break;
                    case 67: e.topctl = def.topctl; break;
                    case 68: e.appicon = def.appicon; break;
                    case 69: e.padlayout = def.padlayout; break;
                    case 70: e.vol_fm = def.vol_fm; break;
                    case 71: e.vol_ssg = def.vol_ssg; break;
                    case 72: e.vol_ssgv = def.vol_ssgv; break;
                    case 73: e.vol_rhy = def.vol_rhy; break;
                    case 74: e.vol_adp = def.vol_adp; break;
                    case 75: e.vol_p86 = def.vol_p86; break;
                    case 76: e.vol_cd = def.vol_cd; break;
                    case 78: e.fmresp = def.fmresp; break;
                    case 79: e.midi_sf = def.midi_sf; break;
                    case 80: e.vol_midi = def.vol_midi; break;
                    case 82: e.midi_synth = def.midi_synth; break;
                    case 83: e.midi_reverb = def.midi_reverb; break;
                    case 84: e.midi_chorus = def.midi_chorus; break;
                    case 85: e.midi_extdev = def.midi_extdev; break;
                    default: break;
                }
            }
            { const char * pgn_ = scr_s ? (scr_fx_pg ? T("효과") : scr_osd_pg ? T("화면에 띄우는 것") : T("화면"))
                : conf_grp == 1 ? T("소리") : conf_grp == 2 ? phr_("조작") : conf_grp == 3 ? T("시스템") : conf_grp == 13 ? T("칩별 음량") : conf_grp == 14 ? T("MIDI") : conf_grp == 15 ? phr_("snd_disk") : conf_grp == 16 ? T("속도") : conf_grp == 17 ? T("메뉴와 글꼴") : conf_grp == 5 ? T("터치") : conf_grp == 6 ? T("화면 위 버튼") : conf_grp == 11 ? phr_("마우스") : conf_grp == 12 ? phr_("패드 스틱") : phr_("설정");
              save_note = std::string(pgn_) + ": " + std::string(T("이 장의 설정만 되돌립니다")); save_note_pend = 0; save_note_until = ts_ms + 2500; }
            dirty = true; a.t = A_APPLY; }
        else if (k == UK_CANCEL) { if (!scr_s) { cb_has = false; a.t = A_APPLY; dirty = true; }   /* t52i: × = 뒤로. 값은 바뀐 순간부터 저장 대상 */ if (scr_s) { backup_has = false; dirty = true; a.t = A_APPLY; }   /* K-409: 화면 설정만 취소 때 되돌아가던 것. 어디서나 바꾸면 남고 취소는 나가기만 */ leave_cfg(); }
        else if (k == UK_OK) { backup_has = false; cb_has = false; dirty = true; a.t = A_APPLY; leave_cfg(); }
        break; }
    } while (0);
    return a;
}
