#pragma once
#include "ui/screens/center.h"
#include "app/kh_datadir.h"   /* K-171b 2단계: 데이터 폴더 줄(15) 표시용 기본 root */
#ifndef __ANDROID__   /* K-173: 외부 장치 목록·폴백 문구 (윈도만) */
#include "midi/kh_midi.h"
#endif
/* screens/conf.h -- S8b: S_CONF screen. #587: 범위 둘(전역/이 작품) · 이 작품에서는 전역 전용 줄(소리 버퍼·글꼴·언어)을 숨기고 맨 아래 「개별 설정 초기화」 · 개별 값 줄 앞 ● */
/* K-173: 외부 장치 목록 표시·단계. pos는 conf의 위치 (못 찾으면 0). */
static int k173_ext_pos(const std::vector<std::string> &confs, const std::string &cur) {
    for (size_t i = 0; i < confs.size(); i++) if (confs[i] == cur) return (int)i;
    return 0;   /* 못 찾으면(장치가 빠지면) 기본으로 */
}
#ifndef __ANDROID__   /* K-173: 장치 열거 (윈도만) */
static void k173_ext_lists(std::vector<std::string> &confs, std::vector<std::string> &disps) {
    std::vector<std::string> raws;
    kh_midi_ext_lists(confs, raws);
    disps.clear();
    for (size_t i = 0; i < confs.size(); i++) {
        if (i == 0) disps.push_back(phr_("기본 장치"));
        else disps.push_back(confs[i] + ": " + raws[i]);
    }
}
#endif
/* K-007: soundfonts 폴더의 .sf2/.sf3 목록(정렬). 없으면 빈칸. 엔진 호출 없음. */
inline void Ui::midi_sf_opts(std::vector<std::string> & out) const {
    out.clear();
    if (env.list_dir) for (auto & f : env.list_dir("soundfonts")) if (!f.dir) out.push_back(f.name);
    midi_sf_names(out);
}
/* K-109: 리버브/코러스 4단계 이름 (끔·약·기본·강). 기본(2) = 기존과 같은 소리. */
static std::string k109_fx_lbl(int v) {
    const char * w_[] = { phr_("끔"), T("약"), phr_("기본"), T("강") };
    return w_[v < 0 ? 0 : v > 3 ? 3 : v];
}
inline void Ui::d_conf(Canvas & c) {
    if (!tmini && pb_on(c, in_game) && !g_pbcap) { d_cap_panel(c, true); return; }   /* v076zg: 게임 중 설정 하위 = 아래 화면 공통 틀 */
    if (bgfx_pg) { d_bgfx(c); return; }   /* K-392: 메뉴와 글꼴 > 배경 효과 */
    const std::string pgt = conf_grp == 1 ? std::string(T("소리")) : conf_grp == 2 ? std::string(phr_("조작")) : conf_grp == 3 ? std::string(T("시스템")) : conf_grp == 13 ? std::string(T("칩별 음량")) : conf_grp == 14 ? std::string(T("MIDI")) : conf_grp == 15 ? std::string(phr_("snd_disk")) : conf_grp == 16 ? std::string(T("속도")) : conf_grp == 17 ? std::string(T("메뉴와 글꼴")) : conf_grp == 4 ? std::string(phr_("컨트롤러")) : conf_grp == 5 ? std::string(T("터치")) : conf_grp == 6 ? std::string(T("화면 위 버튼")) : conf_grp == 7 ? std::string(T("성능")) : conf_grp == 8 ? std::string(phr_("글꼴 설정")) : conf_grp == 9 ? std::string(T("배속")) : conf_grp == 10 ? std::string(phr_("표시")) : conf_grp == 11 ? std::string(phr_("마우스")) : conf_grp == 12 ? std::string(phr_("패드 스틱")) : std::string(phr_("소리/패드/배속 설정"));   /* #1478: 페이지 이름 */
    if (!tmini) titlebar(c, pgt.c_str());
    Settings & s = eff();
    std::vector<std::string> ec85_(1, std::string()), ed85_(1, phr_("기본 장치"));   /* K-173: 85행 장치 표시 (윈도에서만 채움, 아래 n 목록·cval2_·choices에서 씀) */
#if !defined(__ANDROID__)
    k173_ext_lists(ec85_, ed85_);
#endif
    if (!tmini) rbox(c, 16, 24, 288, conf_grp == 3 ? 272 : 296, WH, conf_grp >= 1 ? pgt.c_str() : phr_("동작 환경 설정"));   /* K-396: 시스템 장은 설명 상자(304~)와 안 겹치게 */
    const std::vector<int> ri = rowids(S_CONF);
    const bool own = scope == 1 && cur >= 0 && cur < MAXG; const bool ind = own && ovm[cur] != 0u;
    static const unsigned long long rb[90] = { 0u, 1u << 7, 1u << 8, 0u, (1u << 9) | (31u << 17), 1u << 10, 1u << 11, 1u << 14, 1u << 12, 1u << 13, 1u << 15, 0u, 0u, 0u, 0u, 0u, 1u << 23, 1u << 24, 1u << 25, 1u << 26, 1u << 27, 1u << 28, 1ull << 32, 1ull << 33, 1ull << 34, 1ull << 35, 0u, 0u, 1u << 31, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u << 29, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1ull << 36, 1ull << 37, 1ull << 38, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u << 17, 1u << 18, 1u << 21, 1u << 19, 1u << 20, 0u, 0u, 0u , 1ull << 40, 1ull << 41, 1ull << 42, 1ull << 43, 1ull << 44, 1ull << 45, 1ull << 46, 0u, 1ull << 48, 1ull << 50, 1ull << 51, 0u, 1ull << 52, 1ull << 53, 1ull << 54, 1ull << 55, 0u, 0u, 0u, 0u};   /* M3-7: 81 비트 없음(전역만) */ /* K-071: 82 MIDI 음원 = 비트 52 */ /* K-109: 83 리버브 = 비트 53 · 84 코러스 = 비트 54 */ /* K-173: 85 외부 장치 = 비트 55 */ /* t831: 36 = 음성·PCM(vo) */ /* t869: 49~61 = 0 · 62 sk_l 63 sk_r 64 sk_sp 65 dz_l 66 dz_r */ /*E1R: 23-25 reserved, 26 mclick global */ /* E3R: 27 fontdir */ /* t733: 28 cpucore */ /* K-007: 79 SF 파일 선택 = 비트 50 */ /* K-009: 80 MIDI = 비트 51 */
    if (tmini) {   /* t862f: 오버레이 TK 길게 누름 → 터치 설정 작은 창(게임 일시정지 위) */
        const int H_ = 20 * (int)ri.size() + 74;
        c.rect(120, 16, 400, H_ + 24, K); rbox(c, 128, 24, 384, H_ + 8, WH, T("터치 설정"));
        for (int q_ = 0; q_ < (int)ri.size(); q_++) { const int id_ = ri[q_]; const int y_ = 44 + 20 * q_; const bool sl_ = q_ == sel;
            const char * nm_ = id_ == 52 ? phr_("tst_row") : id_ == 53 ? T("터치 모드") : id_ == 54 ? T("방향 입력") : id_ == 55 ? T("터치 배치 편집") : id_ == 56 ? T("스틱 조종") : id_ == 57 ? T("마우스 방식") : id_ == 58 ? T("마우스 가속") : id_ == 59 ? T("마우스 감도") : T("두 손가락 우클릭");
            { std::vector<std::string> one_(1, nm_); items(c, 144, y_, 140, one_, sl_ ? 0 : -1, 20); }
            if (id_ == 53) { const char * a_[] = { T("간단"), T("키보드"), T("키보드+마우스") }; choices(c, 296, y_, a_, 3, s.touchui != 1 ? 0 : s.touchmode ? 2 : 1, WH, sl_); }
            else if (id_ == 54) { const char * a_[] = { T("십자"), T("아날로그") }; choices(c, 296, y_, a_, 2, (s.touchmode ? s.touchdir2 : s.touchdir) ? 1 : 0, WH, sl_); }
            else if (id_ == 55) { const char * a_[] = { T("편집") }; choices(c, 296, y_, a_, 1, 0, WH, sl_); }
            else if (id_ == 52) { const char * a_[] = { phr_("끔"), phr_("tst_frame"), phr_("tst_text") }; choices(c, 296, y_, a_, 3, s.touchbar ? 1 + s.tstyle : 0, WH, sl_); }
            else if (id_ == 56) { const char * a_[] = { T("방향키"), T("마우스") }; choices(c, 296, y_, a_, 2, s.tstick, WH, sl_); }
            else if (id_ == 57) { const char * a_[] = { T("트랙패드"), T("길게 누름") }; choices(c, 296, y_, a_, 2, s.tmmode, WH, sl_); }
            else if (id_ == 58) { const char * a_[] = { phr_("끔"), T("약"), T("강") }; choices(c, 296, y_, a_, 3, s.taccel, WH, sl_); }
            else if (id_ == 59) { const char * a_[] = { T("낮음"), T("보통"), T("높음") }; choices(c, 296, y_, a_, 3, s.tsens, WH, sl_); }
            else { const char * a_[] = { phr_("끔"), phr_("켬") }; choices(c, 296, y_, a_, 2, s.trclick, WH, sl_); } }
        { const std::string h0_ = phr_("↑↓:선택, ←→:값, ○:결정, ×:뒤로, △:출하 시 설정"), hc_ = help_common(h0_);
          const std::string hs_ = g_helpdev == 2 ? help_touch(h0_, false) : g_helpdev == 1 ? help_kbd(hc_) : kh_lbl(hc_);
          { size_t m_ = hs_.find(' ', hs_.size() / 2); const int y0_ = 44 + 20 * (int)ri.size() + 6;   /* t862g: 도움말 두 줄로(잘림 방지) */
            if (m_ == std::string::npos) text(c, 138, y0_, fit(hs_, 364), YL, K);
            else { text(c, 138, y0_, fit(hs_.substr(0, m_), 364), YL, K); text(c, 138, y0_ + 18, fit(hs_.substr(m_ + 1), 364), YL, K); } } }
        return;
    }
    std::vector<std::string> n;
    /* K-083: MIDI 음원 82행 값줄. 0 GM, 1 MT-32, 2 CM-32L 순서. ROM 없으면 NO_ROM→GM 폴백 안내만
     * (다른 ROM으로 몰래 대체하지 않는다. MT-32값의 K-081 cm32l 대체는 엔진이 하고 여기는 둘 다 있을 때만 안내 없음). */
    /* K-171b: 사용자층 병합 목록도 본다(안드·시험). 윈도 제품은 오늘과 동일. */
    const bool has_cm32l_ = midi_has_cm32l("midi_roms") || kh_rom_pair(env, false, "cm32l", "CM32L_CONTROL.ROM", "CM32L_PCM.ROM");
    const bool has_mt32_ = midi_has_mt32("midi_roms") || kh_rom_pair(env, false, "mt32", "MT32_CONTROL.ROM", "MT32_PCM.ROM");
    const std::string synth_lbl =
#if !defined(__ANDROID__)   /* K-173: 외부 MIDI 장치 (윈도만) */
        (s.midi_synth == 3)
        ? (std::string(phr_("외부 MIDI 장치")) + (kh_midi_ext_note() ? std::string(" (") + kh_midi_ext_note() + ")" : std::string()))
        :
#endif
        (s.midi_synth == 2)
        ? (std::string("CM-32L") + (!has_cm32l_ ? std::string(" (") + T("CM-32L ROM이 없어 기본 GM으로 냅니다") + ")" : std::string()))
        : (s.midi_synth == 1)
        ? (std::string("MT-32") + ((!has_mt32_ && !has_cm32l_) ? std::string(" (") + T("MT-32 ROM이 없어 기본 GM으로 냅니다") + ")" : std::string()))
        : std::string("GM");
#if defined(__ANDROID__)
    const int synth_idx = s.midi_synth < 0 ? 0 : s.midi_synth > 2 ? 2 : s.midi_synth;
#else   /* K-173: 외부까지 4종 */
    const int synth_idx = s.midi_synth < 0 ? 0 : s.midi_synth > 3 ? 3 : s.midi_synth;
#endif
    { const std::string nm[91] = { /*E1R*/ /* E3R */ T("적용 범위"), T("BGM 음량"), T("효과음 음량"),   /* E2R */
      KH_SNDLABEL,   /* E3R */
        (conf_grp ? phr_("pad_decide") : phr_("pad_assign")), phr_("배속 배율"), phr_("배속 방식"), phr_("배속 중 소리"),
      phr_("부팅 시퀀스"), phr_("배속 표시"), T("버튼 표시"),
        phr_("게임 글꼴 (한글)"),   /* E3R */
      phr_("게임 글꼴 (일본어)"), phr_("언어 / Language / 言語"), phr_("indiv_reset"), phr_("데이터 폴더"),   /* K-171b 2단계: 15 (전역만) */
        phr_("snd_disk"),   /* E3R */ phr_("snd_dvol"), phr_("CPU 속도"), phr_("기동음"),   /* K-392: 기동음 이름으로 */
      phr_("HDD 회전음"), phr_("회전음 음량"), T("위치 모드"), T("위치 변"),
      T("위치 정렬"), T("직접 위치"), phr_("메뉴 클릭음"),
        phr_("글꼴 폴더"), phr_("cpu_core"),
        phr_("touchfx"), phr_("tfxsz"), phr_("tfxmouse"), phr_("tmouse"), phr_("backpos"), phr_("set_vibe"), T("진동 세기"), phr_("snd_voice"), T("줄 음량 설정"),
      std::string(T("칩별 음량")) + "  >", std::string(T("터치")) + "  >", std::string(T("화면 위 버튼")) + "  >", std::string(phr_("pad_assign")) + "  >", std::string(phr_("touch_row"))   /* K-390: 42 = 터치 키 배치 자리 (값에 → 포함) */, std::string(T("MIDI")) + "  >", std::string(phr_("글꼴 설정")) + "  >", std::string(phr_("패드 스틱")) + "  >"   /* K-390: 45 = 패드 스틱 자리 */, std::string(phr_("진단")) + "  >", phr_("부팅 시퀀스 다시 보기"), T("오버레이 크기"), T("오버레이 평소 진하기"), T("패드 연결 시 숨김"), phr_("메뉴 글꼴"), phr_("tst_row"), T("터치 모드"), T("방향 입력"), T("터치 배치 편집"), T("터치 스틱 조종"), T("마우스 방식"), T("마우스 가속"), T("마우스 감도"), T("두 손가락 우클릭"), std::string(phr_("마우스")) + "  >", phr_("pad_stk_l"), phr_("pad_stk_r"), phr_("pad_msp"), phr_("pad_dz_l"), phr_("pad_dz_r"), T("위 화면 조작 표시"), T("앱 아이콘"), T("아래 화면 배치") , T("FM"), T("SSG"), T("SSG 음성"), T("리듬"), T("ADPCM"), T("PCM86"), T("CD음원"), T("ch_waitgame"), T("FM 보드 응답"), phr_("사용자 SF 파일"), T("MIDI"), KH_SNDLABEL, T("MIDI 음원"), T("리버브"), T("코러스"), T("외부 MIDI 장치"), std::string(phr_("snd_disk")) + "  >", T("특별 설정"), std::string(T("조작 안내")) + "  >", std::string(T("정보·라이선스")) + "  >"};   /* M3-7: 81 안드 소리 버퍼(전역만) */ /* K-071: 82 MIDI 음원 */   /* E3R / t733 / t869: 56~66 */ /*E1R: 26 mclick */ /* E2R: 22-25 overlay */ /* K-007: 79 SF 파일 선택(경로 2일 때만 보임) */ /* K-009: 80 MIDI */ /* K-021: 70~76·80 항상 표시(안 열린 줄은 dim+「· 아직 안 열림」) */
      for (int id : ri) n.push_back(id == 90 ? std::string(phr_("appsaves_row")) : id == 68 ? (scope == 1 ? nm[id] + " (" + T("전역") + ")" : nm[id]) : id == 54 ? nm[54] + std::string(s.touchmode ? T(" (키보드+마우스 모드)") : T(" (키보드 모드)")) : ((own && (ovm[cur] & rb[id])) ? std::string("● ") + nm[id] : nm[id])); }   /* K-393: MIDI 줄 이름에서 값을 뺀다 */
    if (conf_grp == 17) for (size_t q = 0; q < ri.size() && q < n.size(); q++) { if (ri[q] == 14) n[q] = phr_("bg_row"); else if (ri[q] == 15) n[q] = std::string(phr_("메뉴 꾸밈")) + "  >"; else if (ri[q] == 21) n[q] = phr_("모양"); else if (ri[q] == 22) n[q] = phr_("메뉴 화면비"); }   /* K-392: 화면 줄 넷은 이 장에서만 이 이름으로 */
    { /* K-393: 안 열린 통로의 「아직 안 열림」은 이름이 아니라 설명 칸에서 안내한다 */ }
    const int rs = (sel >= 0 && sel < (int)ri.size()) ? ri[sel] : 0;
    const int NR = (int)ri.size(), CAP = 14; const int top = lst_win(NR, sel, CAP);   /* kx-nova: 상자에 안 들어가면 스크롤 */
    if (center_on(c)) {   /* K-092c 목업: 가운데 한 덩어리(이름 176·값중심 452·LH34·태그 없음) */
        const std::vector<int> ri2_ = ri;
        const int NR2_ = (int)ri2_.size(), LH2_ = center092c::CN_LH, Y02_ = center092c::CN_Y0;
        const int CAP2_ = 8; const int top2_ = lst_win(NR2_, sel, CAP2_);
        const int rs2_ = (sel >= 0 && sel < (int)ri2_.size()) ? ri2_[sel] : 0;
        auto row2_ = [&](int id) { return rs2_ == id; };
        auto ry2_ = [&](int id) { int k = -1000; for (size_t qq = 0; qq < ri2_.size(); qq++) if (ri2_[qq] == id) k = (int)qq; if (k < top2_ || k >= top2_ + CAP2_) return -20000; return Y02_ + (k - top2_) * LH2_; };
        row_name_now.clear(); if (sel >= 0 && sel < (int)n.size()) { row_name_now = n[sel]; if (row_name_now.compare(0, 4, "● ") == 0) row_name_now.erase(0, 4); }
        // 값 문자열(선택줄 값 자리·설명줄용). 태그(개별/전역 등)는 그리지 않음.
        auto cval2_ = [&](int id) -> std::string {
            char b_[32];
            if (conf_grp == 17 && id == 14) return std::string(phr_(bgx_fxkey(g.bgfx)));   /* K-392: 배경 효과 */
            if (conf_grp == 17 && id == 15) { const char * shm_[] = { phr_("shim_m0"), phr_("shim_m1"), phr_("shim_m2") }; return shm_[clampi(g.shim, 0, 2)]; }   /* 메뉴 꾸밈 */
            if (conf_grp == 17 && id == 21) { const char * mfl_[] = { phr_("기본"), phr_("플랫"), phr_("플랫(가운데)") }; return mfl_[g.menuflat < 0 ? 0 : g.menuflat > 2 ? 2 : g.menuflat]; }   /* 모양 */
            if (conf_grp == 17 && id == 22) { const char * ma_[] = { "16:10", "4:3" }; return ma_[g.menu_ar ? 1 : 0]; }   /* 메뉴 화면비 */
            switch (id) {
            case 0: if (scope_lock) return std::string(scope == 1 ? T("이 작품 변경") : T("전역 기본값 변경")); { const char * sc_[] = { T("전역"), phr_("scope_this") }; return sc_[scope < 0 ? 0 : scope > 1 ? 1 : scope]; }
            case 1: snprintf(b_, sizeof b_, "%d", s.bgm); return b_;
            case 2: snprintf(b_, sizeof b_, "%d", s.se); return b_;
            case 36: snprintf(b_, sizeof b_, "%d", s.vo); return b_;
            case 70: snprintf(b_, sizeof b_, "%d", s.vol_fm); return b_;
            case 71: snprintf(b_, sizeof b_, "%d", s.vol_ssg); return b_;
            case 72: snprintf(b_, sizeof b_, "%d", s.vol_ssgv); return b_;
            case 73: snprintf(b_, sizeof b_, "%d", s.vol_rhy); return b_;
            case 74: snprintf(b_, sizeof b_, "%d", s.vol_adp); return b_;
            case 75: snprintf(b_, sizeof b_, "%d", s.vol_p86); return b_;
            case 76: snprintf(b_, sizeof b_, "%d", s.vol_cd); return b_;
            case 80: snprintf(b_, sizeof b_, "%d", s.vol_midi); return b_;
            case 77: return std::string();
            case 37: return std::string(T("이 작품 ..."));
            case 78: { const char * fq_[] = { T("자동(권장)"), T("강제 켜기"), T("예전 방식") }; return fq_[s.fmresp < 0 ? 0 : s.fmresp > 2 ? 2 : s.fmresp]; }
            case 82: {
#if defined(__ANDROID__)
                const char * ms_[] = { "GM", "MT-32", "CM-32L" }; int q = s.midi_synth < 0 ? 0 : s.midi_synth > 2 ? 2 : s.midi_synth; return ms_[q];
#else   /* K-173: 외부까지 4종 */
                int q = s.midi_synth < 0 ? 0 : s.midi_synth > 3 ? 3 : s.midi_synth;
                if (q == 3) return std::string(phr_("외부 MIDI 장치"));
                const char * ms_[] = { "GM", "MT-32", "CM-32L" }; return ms_[q];
#endif
            }
            case 85: return ed85_[(size_t)k173_ext_pos(ec85_, s.midi_extdev)];   /* K-173: 외부 장치 */
            case 83: return k109_fx_lbl(s.midi_reverb);   /* K-109: 리버브 */
            case 84: return k109_fx_lbl(s.midi_chorus);   /* K-109: 코러스 */
            case 79: { std::vector<std::string> sfs_; midi_sf_opts(sfs_); std::string sv_ = s.midi_sf.empty() ? (sfs_.empty() ? phr_("없음") : phr_("자동 (탐색 기본)")) : s.midi_sf; return sv_; }
            case 3: return std::string(phr_("기본 장치"));
            case 4: { static std::string pdj_, pdw_; { auto cut__ = [](const char * q) { std::string t_ = q; size_t k_ = t_.find(" ("); if (k_ != std::string::npos) t_.resize(k_); return t_; }; pdj_ = cut__(phr_("일본식")); pdw_ = cut__(phr_("서양식")); } const char * pdv[] = { pdj_.c_str(), pdw_.c_str() }; return pdv[s.pad == 1 ? 1 : 0]; }   /* K-387: 결정 버튼 값은 패드 버튼과 같은 말(일본식 쪽) */
            case 5: { const char * bm[] = { "x2", "x3", "x4", "x6", "x8" }; return bm[s.bmult < 0 ? 0 : s.bmult > 4 ? 4 : s.bmult]; }
            case 6: { const char * bk[] = { phr_("홀드"), phr_("토글"), phr_("둘 다") }; return bk[s.bmode < 0 ? 0 : s.bmode > 2 ? 2 : s.bmode]; }
            case 7: { const char * bs[] = { phr_("끔"), phr_("빠르게"), phr_("음높이 유지") }; return bs[s.bsound < 0 ? 0 : s.bsound > 2 ? 2 : s.bsound]; }
            case 16: { const char * ds[] = { phr_("dsnd_off"), phr_("dsnd_seek"), phr_("dsnd_on") }; return ds[s.dsnd < 0 ? 0 : s.dsnd > 2 ? 2 : s.dsnd]; }
            case 18: if (dos_scope()) { const char * ds_[] = { "3k", "6k", "12k", "25k", phr_("최대") }; return ds_[dos_spd_pos()]; } { const char * cs[] = { "4.5k", "12k", "24k", phr_("최대") }; return cs[s.cpuspd < 0 ? 0 : s.cpuspd > 3 ? 3 : s.cpuspd]; }
            case 17: snprintf(b_, sizeof b_, "%d", s.dvol); return b_;
            case 19: { const char * pw[] = { phr_("끔"), phr_("pwr_short"), phr_("pwr_long") }; return pw[s.pwrseq < 0 ? 0 : s.pwrseq > 2 ? 2 : s.pwrseq]; }
            case 20: { const char * hh[] = { phr_("끔"), phr_("게임 중만"), phr_("메뉴 포함") }; return hh[s.hddhum < 0 ? 0 : s.hddhum > 2 ? 2 : s.hddhum]; }
            case 21: snprintf(b_, sizeof b_, "%d", s.hvol); return b_;
            case 26: { const char * mc[] = { phr_("끔"), phr_("켬") }; return mc[s.mclick ? 1 : 0]; }
            case 34: { const char * vb[] = { phr_("vibe_off"), phr_("vibe_on") }; return vb[s.vibe ? 1 : 0]; }
            case 35: snprintf(b_, sizeof b_, "%d%%", s.vibe_pct); return b_;
            case 29: { const char * tf[] = { phr_("끔"), phr_("tfx_dot"), phr_("tfx_butterfly"), phr_("tfx_user") }; return tf[s.touchfx < 0 ? 0 : s.touchfx > 3 ? 3 : s.touchfx]; }
            case 30: { const char * tz[] = { phr_("tfx_small"), phr_("tfx_large") }; return tz[s.tfxsz ? 1 : 0]; }
            case 31: { const char * tm[] = { phr_("끔"), phr_("켬") }; return tm[s.tfxmouse ? 1 : 0]; }
            case 32: { const char * tq[] = { phr_("tmouse_pad"), phr_("tmouse_abs") }; return tq[s.tmouse ? 1 : 0]; }
            case 33: { const char * bp[] = { phr_("bp_tl"), phr_("bp_tr"), phr_("bp_bl"), phr_("bp_br"), phr_("끔") }; return bp[s.backpos < 0 ? 0 : s.backpos > 4 ? 4 : s.backpos]; }
            case 57: { const char * a57[] = { T("트랙패드"), T("길게 누름") }; return a57[s.tmmode ? 1 : 0]; }
            case 58: { const char * a58[] = { phr_("끔"), T("약"), T("강") }; return a58[s.taccel < 0 ? 0 : s.taccel > 2 ? 2 : s.taccel]; }
            case 59: { const char * a59[] = { T("낮음"), T("보통"), T("높음") }; return a59[s.tsens < 0 ? 0 : s.tsens > 2 ? 2 : s.tsens]; }
            case 60: { const char * a60[] = { phr_("끔"), phr_("켬") }; return a60[s.trclick ? 1 : 0]; }
            case 56: { const char * a56[] = { T("방향키"), T("마우스") }; return a56[s.tstick ? 1 : 0]; }
            case 62: { const char * rl_[] = { phr_("pad_stk_off"), phr_("pad_stk_on"), phr_("pad_role_mouse") }; return rl_[s.stk_l < 0 ? 0 : s.stk_l > 2 ? 2 : s.stk_l]; }
            case 63: { const char * rl_[] = { phr_("pad_stk_off"), phr_("pad_stk_on"), phr_("pad_role_mouse") }; return rl_[s.stk_r < 0 ? 0 : s.stk_r > 2 ? 2 : s.stk_r]; }
            case 64: { const char * ms2_[] = { phr_("pad_msp1"), phr_("pad_msp2"), phr_("pad_msp3") }; return ms2_[s.stk_sp < 1 ? 0 : s.stk_sp > 3 ? 2 : s.stk_sp - 1]; }
            case 65: { const char * dz_[] = { phr_("pad_dz0"), phr_("pad_dz1"), phr_("pad_dz2"), phr_("pad_dz3") }; return dz_[s.dz_l < 0 ? 0 : s.dz_l > 3 ? 3 : s.dz_l]; }
            case 66: { const char * dz_[] = { phr_("pad_dz0"), phr_("pad_dz1"), phr_("pad_dz2"), phr_("pad_dz3") }; return dz_[s.dz_r < 0 ? 0 : s.dz_r > 3 ? 3 : s.dz_r]; }
            case 67: { const bool pn_ = g_ui_panel_fn && g_ui_panel_fn(); const int tv_ = s.topctl < 0 ? (pn_ ? 0 : 1) : s.topctl; const char * tc_[] = { phr_("끔"), phr_("켬") }; return tc_[tv_ ? 1 : 0]; }
            case 52: { const char * tb_[] = { phr_("끔"), phr_("tst_frame"), phr_("tst_text") }; return tb_[s.touchbar ? 1 + s.tstyle : 0]; }
            case 53: { const char * tm_[] = { T("간단"), T("키보드"), T("키보드+마우스") }; return tm_[s.touchui != 1 ? 0 : s.touchmode ? 2 : 1]; }
            case 54: { const char * td_[] = { T("십자"), T("아날로그") }; return td_[(s.touchmode ? s.touchdir2 : s.touchdir) ? 1 : 0]; }
            case 55: return std::string(T("편집"));
            case 51: return mfont_label(font_ui);
            case 11: return (font_kr.empty() ? (std::string(phr_("기본")) + " (" + fnt_nice_("kyuhachi_font") + ")") : fnt_nice_(font_kr));
            case 12: return (font_jp.empty() ? (std::string(phr_("기본")) + " (" + fnt_nice_("jp_default") + ")") : fnt_nice_(font_jp));
            case 13: { const char * lg[] = { "한국어", "English", "にほんご" }; return lg[lang < 0 ? 0 : lang > 2 ? 2 : lang]; }
            case 15: { std::string dp_ = ov::g_kha_datadir.empty() ? std::string(khd::default_root()) : ov::g_kha_datadir;   /* K-171b 2단계 */
                if (ov::g_kha_datadir_dflt) dp_ += std::string(" (") + phr_("기본") + ")"; return dp_; }
            case 22: { const char * om[] = { phr_("정렬 배치"), phr_("직접 지정") }; return om[s.ovpos_mode ? 1 : 0]; }
            case 23: { const char * oe[] = { phr_("하"), phr_("상"), phr_("좌"), phr_("우") }; return oe[s.ovpos_edge < 0 ? 0 : s.ovpos_edge > 3 ? 3 : s.ovpos_edge]; }
            case 24: { const char * oa[] = { phr_("왼쪽"), phr_("가운데"), phr_("오른쪽"), phr_("위쪽"), phr_("아래쪽") }; return (s.ovpos_mode == 0) ? oa[s.ovpos_align < 0 ? 0 : s.ovpos_align > 2 ? 2 : s.ovpos_align] : oa[3 + 0]; }
            case 25: snprintf(b_, sizeof b_, "%d", s.ovpos_free); return b_;
            case 48: { const char * os_[] = { T("작게"), T("보통"), T("크게"), T("아주 크게") }; return os_[s.ovsize < 0 ? 0 : s.ovsize > 3 ? 3 : s.ovsize]; }
            case 49: { const char * oa_[] = { T("연하게"), T("보통"), T("진하게"), T("항상 진하게") }; return oa_[s.ovalpha < 0 ? 0 : s.ovalpha > 3 ? 3 : s.ovalpha]; }
            case 50: { const char * oh_[] = { phr_("끔"), phr_("켬") }; return oh_[s.ovauto ? 1 : 0]; }
#if defined(__ANDROID__)
            case 28: { const char * cq_[] = { phr_("cpucore_fast"), phr_("cpucore_compat") }; const int cc_ = (scope == 1 && cur >= 0 && cur < MAXG && (ovm[cur] & (1u << 31))) ? t[cur].cpucore : g_cpucore; return cq_[cc_ ? 0 : 1]; }   /* K-341 */
#endif
            case 68: { const char * ai_[] = { T("B 베이지"), T("A 검정") }; return ai_[g.appicon ? 1 : 0]; }   /* K-341 */
            case 87: { const char * sp_[] = { T("사용"), T("안 함") }; return sp_[env.special && env.special(cur, NULL, false) == 0 ? 1 : 0]; }   /* K-342 */
            case 69: { const char * pl_[] = { T("트랙패드 있음"), T("트랙패드 없음") }; return pl_[s.padlayout ? 1 : 0]; }
            case 8: { const char * bt[] = { phr_("켬"), phr_("끔") }; return bt[s.boot ? 1 : 0]; }
            case 9: { const char * bo[] = { phr_("끔"), phr_("켬") }; return bo[s.bosd ? 1 : 0]; }
            case 10: { const char * ob[] = { phr_("끔"), phr_("켬") }; return ob[s.ovbtn ? 1 : 0]; }
            default: return std::string();
            }
        };
        // 1패스: 이름·값 폭으로 덩어리 시작 x 결정(이름 잘림 0)
        std::vector<std::string> vnm_; std::vector<std::string> vwr_;
        for (int q_ = top2_; q_ < std::min(NR2_, top2_ + CAP2_); q_++) {
            std::string nm_ = (q_ >= 0 && q_ < (int)n.size()) ? n[q_] : std::string();
            std::string vv_ = cval2_(ri2_[q_]);
            std::string w_ = vv_.empty() ? std::string() : (std::string("\xE2\x80\xB9 ") + vv_ + std::string(" \xE2\x80\xBA"));
            vnm_.push_back(nm_); vwr_.push_back(w_);
        }
        int NX2_ = center092c::cnx(vnm_, vwr_);
        const int VC2_ = center092c::CN_VC;
        for (int q_ = top2_; q_ < std::min(NR2_, top2_ + CAP2_); q_++) {
            const int id_ = ri2_[q_]; const int yy = Y02_ + (q_ - top2_) * LH2_;
            const int bh = 30, by = yy - 4;
            const std::string & nm_ = vnm_[q_ - top2_]; const std::string & w_ = vwr_[q_ - top2_];
            int vleft_ = w_.empty() ? 640 : (VC2_ - tw(w_) / 2);
            int avail_ = vleft_ - center092c::CN_GAP - NX2_;
            if (avail_ < 40) avail_ = 40;
            if (tw(nm_) > avail_) g_center_ellipsis++;
            { int hw_ = (vleft_ > NX2_ ? vleft_ : 640) - (NX2_ - 26); Hit ht = { NX2_ - 26, by, hw_, bh, q_, sel }; hits.push_back(ht); }
            bool sl_ = q_ == sel;
            if (sl_) text(c, NX2_ - 26, yy, "\xE2\x96\xB6", YL, NOBG);
            c.clip(NX2_, by, avail_, bh);
            if (sl_) text(c, NX2_, yy, nm_, YL, NOBG);
            else text(c, NX2_, yy, nm_, center092c::CN_NAME, NOBG);
            c.unclip();
            if (!w_.empty()) { int vx_ = VC2_ - tw(w_) / 2; text(c, vx_, yy, w_, sl_ ? YL : center092c::CN_VAL, NOBG); }
        }
        lst_arrows(c, top2_, NR2_, CAP2_, 320, 29, 300);
        { std::string dts;
          if (scope == 0 && rs2_ > 0 && rs2_ < 36) { int n_ = 0; for (int gi_ = 0; gi_ < (int)games.size() && gi_ < MAXG; gi_++) { /* rb 미참조: 전역줄만 */ } (void)n_; }
          if (dts.empty()) { if (save_note_pend) { save_note = std::string(T("저장함: ")) + row_name_now + (g_row_val.empty() ? std::string() : " = " + g_row_val) + (scope == 1 && row_name_now.find(std::string(" (") + T("전역") + ")") != std::string::npos ? "" : scope == 1 ? T(" (이 작품)") : T(" (전역)")); save_note_pend = 0; } if (!save_note.empty() && ts_ms < save_note_until) dts = save_note; }
          if (conf_grp == 3) dts = std::string(T("CPU 속도와 배속은 속도로, 언어와 글꼴은 메뉴와 글꼴로 옮겼습니다.")) + (dts.empty() ? std::string() : "  ·  " + dts);   /* K-392: 시스템 첫머리 안내 */
          if (dts.empty()) dts = T("값을 바꾸면 이 화면에도 바로 적용됩니다.");
          center092c::cdesc(c, dts, center092c::CN_DESC_Y); }
        center092c::chelp(c, T("↑↓:선택  ←→:값  ○:결정"));
        return;
    }
    { std::vector<std::string> n2(n.begin() + top, n.begin() + std::min(NR, top + CAP)); if (g_pbcap) g_pbcap->base = top;
      const int gg1_ = (cur >= 0 && cur < Ui::MAXG && cur < (int)games.size()) ? cur : -1;   /* K-021: 안 열린 통로 줄 흐리게(dim) — 열린 줄과 글자색 구분 */
      const unsigned dseen1_ = (gg1_ >= 0 && (scope == 1 || in_game)) ? effective(gg1_).ch_seen : g.ch_seen;
      std::vector<bool> dim2; for (int q_ = top; q_ < std::min(NR, top + CAP); q_++) { const int id_ = ri[q_];
        dim2.push_back((id_ >= 70 && id_ <= 76) ? !(dseen1_ & (1u << (id_ - 70))) : id_ == 80 ? !(dseen1_ & (1u << 7)) : id_ == 77 ? true : false); }   /* K-393: 77은 흐린 한 줄 */
      items(c, 40, 44, 256, n2, sel - top, 19, &dim2); }
    { const int e2_ = std::min(NR, top + CAP); for (int q_ = top; q_ < e2_; q_++) { const int id_ = ri[q_]; if (id_ == 0 || id_ == 37 || id_ == 51 || id_ == 61 || id_ == 86 || id_ == 87 || id_ == 88 || id_ == 89 || id_ == 90 || (id_ >= 38 && id_ <= 47) || (conf_grp == 17 && (id_ == 14 || id_ == 15 || id_ == 21 || id_ == 22))) continue;   /* 정리안 A안: 줄마다 값 출처 꼬리표 (전역 = 회색 · 이 작품이 따로 가진 값 = 노랑) */
        const bool ov_ = own && (ovm[cur] & rb[id_]) != 0u; const bool sl_ = q_ == sel;
        int ex_ = 0; if (scope == 0 && rb[id_]) for (int gi_ = 0; gi_ < (int)games.size() && gi_ < MAXG; gi_++) if (ovm[gi_] & rb[id_]) ex_++;   /* t822: 예외 N작품 */
        const bool fa_ = !ov_ && ex_ == 0 && kh_factory_row(false, id_, s);   /* t822: 출하값 */
        char tg_[24]; snprintf(tg_, sizeof tg_, "%s%d", T("예외"), ex_ > 9 ? 9 : ex_);
        { const char * tag_ = ov_ ? T("이 작품") : ex_ > 0 ? tg_ : fa_ ? T("출하값") : T("전역"); text(c, 296 - tw(tag_), 44 + 19 * (q_ - top), tag_, ov_ ? YL : ex_ > 0 ? OR : fa_ ? CY : GY, sl_ ? WH : K); } } }   /* #1478 B3: 꼬리표 오른쪽 정렬(여백 8) */
    row_name_now.clear(); if (sel >= 0 && sel < (int)n.size()) { row_name_now = n[sel]; if (row_name_now.compare(0, 4, "● ") == 0) row_name_now.erase(0, 4); }
    lst_arrows(c, top, NR, CAP, 296, 29, 304);
    rbox(c, 320, 24, 304, conf_grp == 3 ? 272 : 296, WH, phr_("인포메이션"));
    auto row = [&](int i) { return rs == i; };
    auto ry = [&](int id) { int k = -1000; for (size_t i = 0; i < ri.size(); i++) if (ri[i] == id) k = (int)i; if (k < top || k >= top + CAP) return -20000; return 44 + 19 * (k - top); };
    const char * sc[] = { T("전역"), phr_("scope_this") }; if (scope_lock) text(c, 344, ry(0), scope == 1 ? T("이 작품 고정") : T("전역 기본값 고정"), scope == 1 ? YL : WH, K); else choices(c, 344, ry(0), sc, 2, scope, WH, row(0));
    char b[8];
    snprintf(b, sizeof b, "%d", s.bgm); barv(c, 340, ry(1), 216, s.bgm / 8.0, phr_("끔"), phr_("최대"), WH, row(1)); text(c, 574, ry(1), b, WH, K);
    snprintf(b, sizeof b, "%d", s.se); barv(c, 340, ry(2), 216, s.se / 8.0, phr_("끔"), phr_("최대"), WH, row(2)); text(c, 574, ry(2), b, WH, K);
    snprintf(b, sizeof b, "%d", s.vo); barv(c, 340, ry(36), 216, s.vo / 8.0, phr_("끔"), phr_("최대"), WH, row(36)); text(c, 574, ry(36), b, WH, K);   /* t831: 음성·PCM */
    {   /* M15c: 이 게임에서 소리가 난 통로만 슬라이더 (값 0..100, 기본 100) */
      int gg_ = (cur >= 0 && cur < Ui::MAXG && cur < (int)games.size()) ? cur : -1;   /* rowids와 같은 표시 조건 */
      const unsigned dseen_ = (gg_ >= 0 && (scope == 1 || in_game)) ? effective(gg_).ch_seen : g.ch_seen;
      const int cv_[7] = { s.vol_fm, s.vol_ssg, s.vol_ssgv, s.vol_rhy, s.vol_adp, s.vol_p86, s.vol_cd };
      char cb_[16]; for (int cc_ = 0; cc_ < 7; cc_++) { const int cid_ = 70 + cc_; if (!(dseen_ & (1u << cc_))) continue;
        snprintf(cb_, sizeof cb_, "%d", cv_[cc_]); barv(c, 340, ry(cid_), 216, cv_[cc_] / 100.0, "0", "100", WH, row(cid_)); text(c, 574, ry(cid_), cb_, WH, K); }
      if (dseen_ & (1u << 7)) { char mb_[16]; snprintf(mb_, sizeof mb_, "%d", s.vol_midi); barv(c, 340, ry(80), 216, s.vol_midi / 100.0, "0", "100", WH, row(80)); text(c, 574, ry(80), mb_, WH, K); }   /* K-009: MIDI 줄 옆 음원은 줄 이름에 (midi_disp_value) — 여기는 FM·SSG와 같은 볼륨 슬라이더 */
      else text(c, 344, ry(80), fit(phr_("아직 안 열림"), 270), GY, K);   /* K-394: 아래 화면에서도 빈 줄이 되지 않게 */
      }   /* K-393: 채널 없음 안내는 이름 한 줄(흐리게)만 — 값 칸에 같은 글을 또 그리지 않는다 */
    if (in_game && !ln_name.empty()) text(c, 344, ry(37), T("줄 음량 설정  ▶"), row(37) ? K : WH, row(37) ? WH : K);   /* t844 */
    { const char * fq_[] = { T("자동(권장)"), T("강제 켜기"), T("예전 방식") }; choices(c, 344, ry(78), fq_, 3, s.fmresp, WH, row(78)); }   /* zz15: FM 보드 응답 */
    { /* K-066: MIDI 음원 (게임별, 기본 GM. ROM 없으면 골라도 GM으로 폴백). K-083: GM/MT-32/CM-32L 3종. K-173: 외부(윈도만) 4종 */
#if defined(__ANDROID__)
      const char * ms_[] = { "GM", "MT-32", "CM-32L" }; choices(c, 344, ry(82), ms_, 3, synth_idx, WH, row(82));
#else
      const char * ms_[] = { "GM", "MT-32", "CM-32L", phr_("외부 MIDI 장치") }; choices(c, 344, ry(82), ms_, 4, synth_idx, WH, row(82));
#endif
    }   /* K-071: MIDI 음원 = 82행 (81은 안드 소리 버퍼) */
#if !defined(__ANDROID__)   /* K-173: 외부 장치 선택 (82행이 외부일 때만 줄이 보임) */
    { std::vector<const char *> ea85_;
      for (size_t qi = 0; qi < ed85_.size(); qi++) ea85_.push_back(ed85_[qi].c_str());
      const int ep85_ = k173_ext_pos(ec85_, s.midi_extdev);
      choices(c, 344, ry(85), ea85_.data(), (int)ea85_.size(), ep85_, WH, row(85)); }
#endif
    { /* K-109: MIDI 리버브 (끔·약·기본·강, 기본 = 기존과 같은 소리). FluidSynth + munt 둘 다. K-173: 외부(실기)에는 안 걸려 어둡게 */
      const char * fx_[] = { phr_("끔"), T("약"), phr_("기본"), T("강") };
#if defined(__ANDROID__)
      choices(c, 344, ry(83), fx_, 4, s.midi_reverb < 0 ? 0 : s.midi_reverb > 3 ? 3 : s.midi_reverb, WH, row(83));
#else
      choices(c, 344, ry(83), fx_, 4, s.midi_reverb < 0 ? 0 : s.midi_reverb > 3 ? 3 : s.midi_reverb, s.midi_synth == 3 ? GY : WH, row(83));
#endif
    }
    { /* K-109: MIDI 코러스 (끔·약·기본·강). SC-55(FluidSynth)만 — MT-32/CM-32L일 때는 어둡게. K-173: 외부도 어둡게 */
      const char * fx_[] = { phr_("끔"), T("약"), phr_("기본"), T("강") }; const bool fxmt_ = (s.midi_synth == 1 || s.midi_synth == 2);
#if defined(__ANDROID__)
      choices(c, 344, ry(84), fx_, 4, s.midi_chorus < 0 ? 0 : s.midi_chorus > 3 ? 3 : s.midi_chorus, fxmt_ ? GY : WH, row(84));
#else
      choices(c, 344, ry(84), fx_, 4, s.midi_chorus < 0 ? 0 : s.midi_chorus > 3 ? 3 : s.midi_chorus, (fxmt_ || s.midi_synth == 3) ? GY : WH, row(84));
#endif
    }
    {   /* K-007: 사용자 SF 파일 선택(경로 2일 때만 줄이 보임, ry(79)=-20000이면 화면 밖) */
      std::vector<std::string> sfs_; midi_sf_opts(sfs_);
      std::string sv_ = s.midi_sf.empty() ? (sfs_.empty() ? phr_("없음") : phr_("자동 (목록 기본)")) : s.midi_sf;
      text(c, 344, ry(79), fit(sv_, 270), sfs_.empty() ? GY : WH, K); }
    if (scope == 0) {
#if defined(__ANDROID__)
    { const char * sb[] = { "512", "1024", "2048", "4096" }; choices(c, 344, ry(81), sb, 4, g_sndbuf, WH, row(81)); }   /* M3-7 */
#else
    text(c, 344, ry(3), phr_("기본 장치"), row(3) ? K : WH, row(3) ? WH : K);
#endif
    }
    { static std::string pdj, pdw; { auto cut_ = [](const char * q) { std::string t = q; size_t k = t.find(" ("); if (k != std::string::npos) t.resize(k); return t; }; pdj = cut_(phr_("일본식")); pdw = cut_(phr_("서양식")); } const char * pdv[] = { pdj.c_str(), pdw.c_str() };   /* K-387: 패드 버튼 입구 값도 컨트롤러와 같은 말 */
      if (conf_grp == 0) text(c, 344, ry(4), pdv[s.pad == 1 ? 1 : 0], row(4) ? K : WH, row(4) ? WH : K);
      else choices(c, 344, ry(4), pdv, 2, s.pad == 1 ? 1 : 0, WH, row(4)); }   /* #1478: 결정 버튼 = 컨트롤러 페이지 줄 (패드 버튼은 41) */   /* t48e (#646): 고정 글자 → 패드 버튼 화면 입구 */
    const char * bm[] = { "x2", "x3", "x4", "x6", "x8" };
    const char * cs[] = { "4.5k", "12k", "24k", phr_("최대") }; choices(c, 344, ry(5), bm, 5, s.bmult, WH, row(5));
    const char * bk[] = { phr_("홀드"), phr_("토글"), phr_("둘 다") }; choices(c, 344, ry(6), bk, 3, s.bmode, WH, row(6));
    const char * bs[] = { phr_("끔"), phr_("빠르게"), phr_("음높이 유지") }; choices(c, 344, ry(7), bs, 3, s.bsound, WH, row(7));
    { const char * ds[] = { phr_("dsnd_off"), phr_("dsnd_seek"), phr_("dsnd_on") }; choices(c, 344, ry(16), ds, 3, s.dsnd, WH, row(16)); }   /* #641 */
    if (dos_scope()) { const char * ds_[] = { "3k", "6k", "12k", "25k", phr_("최대") }; choices(c, 344, ry(18), ds_, 5, dos_spd_pos(), WH, row(18)); }   /* K-409 */
    else choices(c, 344, ry(18), cs, 4, s.cpuspd > 3 ? 0 : s.cpuspd, WH, row(18));
    { char b2[8]; snprintf(b2, sizeof b2, "%d", s.dvol); barv(c, 340, ry(17), 216, s.dvol / 8.0, phr_("끔"), phr_("최대"), WH, row(17)); text(c, 574, ry(17), b2, WH, K); }
    { const char * pw[] = { phr_("끔"), phr_("pwr_short"), phr_("pwr_long") }; choices(c, 344, ry(19), pw, 3, s.pwrseq, WH, row(19)); }
    { const char * hh[] = { phr_("끔"), phr_("게임 중만"), phr_("메뉴 포함") }; choices(c, 344, ry(20), hh, 3, s.hddhum, WH, row(20)); }
    if (conf_grp != 17) { char b3[8]; snprintf(b3, sizeof b3, "%d", s.hvol); barv(c, 340, ry(21), 216, s.hvol / 8.0, phr_("끔"), phr_("최대"), WH, row(21)); text(c, 574, ry(21), b3, WH, K); }   /* K-392: 메뉴와 글꼴에서 21 = 모양이라 회전음 음량은 숨김 */
    { const char * mc[] = { phr_("끔"), phr_("켬") }; /*E1R*/
      choices(c, 344, ry(26), mc, 2, s.mclick, WH, row(26)); } /*E1R*/
    { const char * vb[] = { phr_("vibe_off"), phr_("vibe_on") }; choices(c, 344, ry(34), vb, 2, s.vibe, WH, row(34)); }   /* t794 */
    { char pb_[16]; snprintf(pb_, sizeof pb_, "%d%%", s.vibe_pct); barv(c, 340, ry(35), 216, (s.vibe_pct - 20) / 280.0, "20%", "300%", WH, row(35)); text(c, 574, ry(35), pb_, WH, K); }   /* t822: 진동 세기 */
    { const char * tf[] = { phr_("끔"), phr_("tfx_dot"), phr_("tfx_butterfly"), phr_("tfx_user") }; choices(c, 344, ry(29), tf, 4, s.touchfx, WH, row(29)); }   /* kx-touch */
    { const char * tz[] = { phr_("tfx_small"), phr_("tfx_large") }; choices(c, 344, ry(30), tz, 2, s.tfxsz, WH, row(30)); }
    { const char * tm[] = { phr_("끔"), phr_("켬") }; choices(c, 344, ry(31), tm, 2, s.tfxmouse, WH, row(31)); }
    { const char * tq[] = { phr_("tmouse_pad"), phr_("tmouse_abs") }; choices(c, 344, ry(32), tq, 2, s.tmouse, WH, row(32)); }
    {   /* t869: 마우스 페이지 — 종속 줄(트랙패드일 때만 / 아날로그일 때만 / 마우스 역할일 때만)은 값을 회색으로 */
      const auto tc_ = s.tmouse == 0 ? WH : GY; const auto sk_ = (s.touchmode && s.touchdir2) ? WH : GY;
      const char * a57[] = { T("트랙패드"), T("길게 누름") }; choices(c, 344, ry(57), a57, 2, s.tmmode, tc_, row(57));
      const char * a58[] = { phr_("끔"), T("약"), T("강") }; choices(c, 344, ry(58), a58, 3, s.taccel, tc_, row(58));
      const char * a59[] = { T("낮음"), T("보통"), T("높음") }; choices(c, 344, ry(59), a59, 3, s.tsens, WH, row(59));
      const char * a60[] = { phr_("끔"), phr_("켬") }; choices(c, 344, ry(60), a60, 2, s.trclick, tc_, row(60));
      const char * a56[] = { T("방향키"), T("마우스") }; if (g.touchui == 1) choices(c, 344, ry(56), a56, 2, s.tstick, sk_, row(56));
      const char * rl_[] = { phr_("pad_stk_off"), phr_("pad_stk_on"), phr_("pad_role_mouse") }, * ms_[] = { phr_("pad_msp1"), phr_("pad_msp2"), phr_("pad_msp3") }, * dz_[] = { phr_("pad_dz0"), phr_("pad_dz1"), phr_("pad_dz2"), phr_("pad_dz3") };
      choices(c, 344, ry(62), rl_, 3, s.stk_l < 0 ? 0 : s.stk_l > 2 ? 2 : s.stk_l, WH, row(62));
      choices(c, 344, ry(63), rl_, 3, s.stk_r < 0 ? 0 : s.stk_r > 2 ? 2 : s.stk_r, WH, row(63));
      choices(c, 344, ry(64), ms_, 3, s.stk_sp < 1 ? 0 : s.stk_sp > 3 ? 2 : s.stk_sp - 1, (s.stk_l == 2 || s.stk_r == 2) ? WH : GY, row(64));
      choices(c, 344, ry(65), dz_, 4, s.dz_l < 0 ? 0 : s.dz_l > 3 ? 3 : s.dz_l, s.stk_l != 0 ? WH : GY, row(65));
      choices(c, 344, ry(66), dz_, 4, s.dz_r < 0 ? 0 : s.dz_r > 3 ? 3 : s.dz_r, s.stk_r != 0 ? WH : GY, row(66)); }
    { const char * bp[] = { phr_("bp_tl"), phr_("bp_tr"), phr_("bp_bl"), phr_("bp_br"), phr_("끔") }; choices(c, 344, ry(33), bp, 5, s.backpos, WH, row(33)); }
    const char * bt[] = { phr_("켬"), phr_("끔") }; choices(c, 344, ry(8), bt, 2, s.boot, WH, row(8));
    { const char * bo[] = { phr_("끔"), phr_("켬") }; choices(c, 344, ry(9), bo, 2, s.bosd, WH, row(9)); }
    { const char * ob[] = { phr_("끔"), phr_("켬") }; choices(c, 344, ry(10), ob, 2, s.ovbtn, WH, row(10)); }   /* t52f (#132) */
    if (scope == 0) { const char * tc_[] = { phr_("끔"), phr_("켬") }; const bool pn_ = g_ui_panel_fn && g_ui_panel_fn(); const int tv_ = s.topctl < 0 ? (pn_ ? 0 : 1) : s.topctl; choices(c, 344, ry(67), tc_, 2, tv_, WH, row(67)); }   /* v076c 3851 */
#if defined(__ANDROID__)
    { const char * cq[] = { phr_("cpucore_fast"), phr_("cpucore_compat") }; { const int cc_ = (scope == 1 && cur >= 0 && cur < MAXG && (ovm[cur] & (1u << 31))) ? t[cur].cpucore : g_cpucore; choices(c, 344, ry(28), cq, 2, cc_ ? 0 : 1, WH, row(28)); } }   /* t733: CPU 코어 */   /* K-341: 전역 묶음 밖으로 */
    { const char * ai_[] = { T("B 베이지"), T("A 검정") }; choices(c, 344, ry(68), ai_, 2, g.appicon ? 1 : 0, WH, row(68)); }   /* K-341: 줄은 「이 작품」 범위에서도 보이니 값도 그린다(전역 값) */   /* v076c 3852 */
#endif
    if (scope == 1 && env.special) { const char * sp_[] = { T("사용"), T("안 함") }; choices(c, 344, ry(87), sp_, 2, env.special(cur, NULL, false) == 0 ? 1 : 0, WH, row(87)); }   /* K-342 */
    if (scope == 0 && g_ui_panel_fn && g_ui_panel_fn()) { const char * pl_[] = { T("트랙패드 있음"), T("트랙패드 없음") }; choices(c, 344, ry(69), pl_, 2, s.padlayout ? 1 : 0, WH, row(69)); }   /* v076e: 아래 화면 배치 */
    if (conf_grp != 17) { const char * om[] = { phr_("정렬 배치"), phr_("직접 지정") };   /* E2R */
      choices(c, 344, ry(22), om, 2, s.ovpos_mode, WH, row(22)); }   /* K-392: 메뉴와 글꼴에서 22 = 메뉴 화면비 */
    { const char * oe[] = { phr_("하"), phr_("상"), phr_("좌"), phr_("우") };   /* E2R */
      choices(c, 344, ry(23), oe, 4, s.ovpos_edge, WH, row(23)); }
    if (s.ovpos_mode == 0) {   /* E2R */
      if (s.ovpos_edge <= 1) { const char * oa[] = { phr_("왼쪽"), phr_("가운데"), phr_("오른쪽") };
        choices(c, 344, ry(24), oa, 3, s.ovpos_align, WH, row(24)); }
      else { const char * oa[] = { phr_("위쪽"), phr_("가운데"), phr_("아래쪽") };
        choices(c, 344, ry(24), oa, 3, s.ovpos_align, WH, row(24)); } }
    else { char b4[8]; snprintf(b4, sizeof b4, "%d", s.ovpos_free);   /* E2R */
      barv(c, 340, ry(25), 216, s.ovpos_free / 100.0, "0", "100", WH, row(25));
      text(c, 574, ry(25), b4, WH, K); }
    { const char * os_[] = { T("작게"), T("보통"), T("크게"), T("아주 크게") }; choices(c, 344, ry(48), os_, 4, s.ovsize, WH, row(48));   /* t848 */
      const char * oa_[] = { T("연하게"), T("보통"), T("진하게"), T("항상 진하게") }; choices(c, 344, ry(49), oa_, 4, s.ovalpha, WH, row(49));
      const char * oh_[] = { phr_("끔"), phr_("켬") }; choices(c, 344, ry(50), oh_, 2, s.ovauto ? 1 : 0, WH, row(50)); }
    if (scope == 0) { const char * tb_[] = { phr_("끔"), phr_("tst_frame"), phr_("tst_text") }; choices(c, 344, ry(52), tb_, 3, s.touchbar ? 1 + s.tstyle : 0, WH, row(52)); }   /* t860 */
    if (scope == 0) { const char * tm_[] = { T("간단"), T("키보드"), T("키보드+마우스") }; choices(c, 344, ry(53), tm_, 3, s.touchui != 1 ? 0 : s.touchmode ? 2 : 1, WH, row(53));   /* t862a */
      const char * td_[] = { T("십자"), T("아날로그") }; if (g.touchui == 1) choices(c, 344, ry(54), td_, 2, (s.touchmode ? s.touchdir2 : s.touchdir) ? 1 : 0, WH, row(54)); }
    if (scope == 0 && in_game) { const char * te_[] = { T("편집") }; choices(c, 344, ry(55), te_, 1, 0, WH, row(55)); }   /* t862c */
    /* K-060b #8: CONF-15 그리기 삭제 (SCREEN-19로 통일, #639 분기 제거) */
    if (scope == 0) {
    text(c, 344, ry(51), fit(mfont_label(font_ui), 250), row(51) ? K : WH, row(51) ? WH : K);
    text(c, 344, ry(11), fit(font_kr.empty() ? (std::string(phr_("기본")) + " (" + fnt_nice_("kyuhachi_font") + ")") : fnt_nice_(font_kr), 250), row(11) ? K : WH, row(11) ? WH : K);
    text(c, 344, ry(12), fit(font_jp.empty() ? (std::string(phr_("기본")) + " (" + fnt_nice_("jp_default") + ")") : fnt_nice_(font_jp), 250), row(12) ? K : WH, row(12) ? WH : K);
    { const char * lg[] = { "한국어", "English", "にほんご" }; choices(c, 344, ry(13), lg, 3, lang, WH, row(13)); }   /* t52g (#133): 언어 */
    if (conf_grp != 17) { std::string ddv = ov::g_kha_datadir.empty() ? std::string(khd::default_root()) : ov::g_kha_datadir;   /* K-171b 2단계: 15 */
      if (ov::g_kha_datadir_dflt) ddv += std::string(" (") + phr_("기본") + ")";
      text(c, 344, ry(15), fit(ddv, 250), row(15) ? K : WH, row(15) ? WH : K); }   /* K-392: 메뉴와 글꼴에서 15 = 메뉴 꾸밈 */
    if (conf_grp == 17) {   /* K-392: 화면 줄 넷의 값 (배경 효과·메뉴 꾸밈·모양·메뉴 화면비) */
      text(c, 344, ry(14), std::string(phr_(bgx_fxkey(g.bgfx))) + "  >", WH, K);
      { const char * shm_[] = { phr_("shim_m0"), phr_("shim_m1"), phr_("shim_m2") }; text(c, 344, ry(15), std::string(shm_[clampi(g.shim, 0, 2)]) + "  >", WH, K); }
      { const char * mfl_[] = { phr_("기본"), phr_("플랫"), phr_("플랫(가운데)") }; choices(c, 344, ry(21), mfl_, 3, g.menuflat, WH, row(21)); }
      { const char * ma_[] = { "16:10", "4:3" }; choices(c, 344, ry(22), ma_, 2, g.menu_ar ? 1 : 0, WH, row(22)); } }
#if defined(__ANDROID__)
    { std::string fdv = ov::g_kha_fontdir.empty() ? std::string(phr_("글꼴 폴더: 자동")) : ov::g_kha_fontdir;   /* E3R */
      text(c, 344, ry(27), fit(fdv, 250), row(27) ? K : WH, row(27) ? WH : K); }
#endif   /* E3R */
    }
#if defined(__ANDROID__)
    static const char * dd[] = { "desc_scope", "desc_bgm", "desc_se", "desc_sndbuf", "desc_pad", "desc_bmult", "desc_bmode", "desc_bsound", "desc_boot", "desc_bosd", "desc_ovbtn", "desc_fontkr", "desc_fontjp", "desc_lang", "desc_indiv_reset", "desc_fps", "desc_dsnd", "desc_dvol" };
#else
    static const char * dd[] = { "desc_scope", "desc_bgm", "desc_se", "desc_snddev", "desc_pad", "desc_bmult", "desc_bmode", "desc_bsound", "desc_boot", "desc_bosd", "desc_ovbtn", "desc_fontkr", "desc_fontjp", "desc_lang", "desc_indiv_reset", "desc_fps", "desc_dsnd", "desc_dvol" };
#endif
    static const char * const fd[10] = { T("칩별 음량: FM·SSG·리듬 등 통로별 음량과 FM 보드 응답을 정합니다."), T("터치: 터치 모드·방향 입력·키 표시·배치 편집·터치 효과를 한곳에서 정합니다."), T("화면 위 버튼: 화면 위 조작 표시, 버튼 줄의 표시·위치·크기·진하기를 정합니다."), T("패드 버튼: 패드 버튼마다 키·기능을 배정합니다."), T("표시: 터치할 때 나오는 표시의 종류와 크기를 정합니다."), T("MIDI: MIDI 음원·사용자 SF 파일·리버브·코러스를 정합니다."), T("글꼴 설정: 한글·일본어 글꼴과 글꼴 폴더를 정합니다."), T("패드 스틱: 왼쪽·오른쪽 스틱의 역할과 속도·데드존을 정합니다."), T("진단: 진동 시험·컨트롤러 정보·진단 로그를 만듭니다."), T("이 작품의 부팅 연출을 다시 봅니다.") };   /* K-392: 38 칩별 음량 · 43 MIDI · 45 패드 스틱 설명 */
    std::string dt = dkey(phr_(rs == 78 ? T("FM 보드 응답: 게임이 FM 음원 보드를 찾는 방식. 자동(권장)이 대부분의 게임에 맞습니다. 소리가 안 나면 강제 켜기, 예전 버전처럼 답하게 하려면 예전 방식(일부 게임은 소리가 안 남). 게임을 다시 켜야 확실합니다.") : rs == 28 ? T("CPU 코어: 빠름은 동적 코어, 호환은 일반 코어. 바꾼 값은 앱을 다시 시작해야 적용됩니다.") : rs == 87 ? T("특별 설정: 이 게임에 필요한 설정을 앱이 맞춰 줍니다. 바꾼 값은 다음에 켤 때 적용됩니다.") : rs == 69 ? T("아래 화면 배치: 트랙패드 있음 = 키보드 아래에 트랙패드와 L·R 버튼. 없음 = 트랙패드 없이 L·R 버튼을 넓게.") : rs == 68 ? T("앱 아이콘: 런처에 보이는 아이콘을 B(베이지, 기본) 또는 A(검정)로 바꿉니다. 바꾸면 앱이 다시 시작되며, 런처에 반영되기까지 몇 초 걸립니다.") : rs == 67 ? T("위 화면 조작 표시: 위 화면에 그리는 조작 그림(키·방향·트랙패드)을 보일지 정합니다. 아래 조작판이 켜져 있으면 처음엔 끔, 아니면 켬. 패드·키보드가 연결돼 있으면 켜 두어도 그림은 숨고, 화면을 만지면 잠깐 다시 보입니다.") : (rs >= 38 && rs <= 47) ? fd[rs - 38] : rs == 61 ? T("마우스: 터치 방식·가속·감도, 터치 스틱, 패드 스틱 마우스, 클릭 표시를 한곳에서 정합니다.") : rs == 56 ? T("터치 스틱 조종: 방향 입력이 아날로그일 때 화면 스틱으로 방향키 대신 마우스를 움직입니다. 터치 모드가 키보드+마우스이고 방향 입력이 아날로그일 때만 적용됩니다.") : rs == 57 ? T("마우스 방식: 트랙패드에서 커서를 움직이는 방법. 트랙패드 = 손가락을 끌면 바로 움직입니다. 길게 누름 = 0.3초 가만히 누른 뒤 끌어야 움직입니다. 게임 마우스 터치가 트랙패드일 때만 적용됩니다.") : rs == 58 ? T("마우스 가속: 손가락을 빠르게 끌수록 커서가 더 멀리 갑니다. 끔·약·강. 게임 마우스 터치가 트랙패드일 때만 적용됩니다.") : rs == 59 ? T("마우스 감도: 트랙패드 이동량과 터치 스틱 속도를 정합니다. 낮음·보통·높음.") : rs == 60 ? T("두 손가락 우클릭: 켜면 두 손가락 탭이 오른쪽 클릭이 됩니다. 게임 마우스 터치가 트랙패드일 때만 적용됩니다.") : (rs == 62 || rs == 63) ? "pad_stk_help" : rs == 64 ? "pad_msp_help" : (rs == 65 || rs == 66) ? "pad_dz_help" : rs == 48 ? T("오버레이 크기: 화면 위 버튼 줄의 크기. 작게 80% · 보통 100% · 크게 125% · 아주 크게 150%.") : rs == 49 ? T("오버레이 평소 진하기: 만지지 않을 때 버튼 줄의 진하기. 연하게·보통·진하게·항상 진하게.") : rs == 50 ? T("패드 연결 시 숨김: 켜면 게임패드가 연결돼 있는 동안 버튼 줄을 숨깁니다.") : rs == 37 ? T("줄 음량: 이 작품의 소리를 줄(음성·효과음·음악 등)별로 따로 조절합니다. ○ 로 들어갑니다.") : rs == 36 ? "desc_vo" : rs == 33 ? "desc_backpos" : rs == 32 ? "desc_tmouse" : rs == 31 ? "desc_tfxmouse" : rs == 30 ? "desc_tfxsz" : rs == 29 ? "desc_touchfx" : rs == 28 ? "desc_cpucore" : rs == 27   /* E3R */
        ? "desc_fontdir" : rs == 22 ? "desc_ovpos_mode" : rs == 23 ?   /* E2R */
      "desc_ovpos_edge" : rs == 24 ? "desc_ovpos_align" : rs == 25 ? "desc_ovpos_free" :
      rs == 19 ? "desc_pwrseq" : rs == 20 ? "desc_hddhum" : rs == 21 ? "desc_hvol" :
      rs == 35 ? T("진동 세기: 기기 진동의 세기 (20~300%, 기본 100). ←→ 로 10씩. 설정 > 시스템 > 진단 > 진동 시험으로 확인") : rs == 34 ? "desc_vibe" : rs == 26 ? "desc_mclick" /*E1R*/ : rs == 18 ? "desc_cpuspd" :
        rs == 15 ? "desc_datadir" : rs == 55 && g.touchui != 1 ? T("터치 배치 편집: 게임 화면에서 단추를 끌어 옮깁니다. 자리는 게임마다 기억합니다. 게임 중 메뉴에서만 열립니다.") : rs == 55 ? T("터치 배치 편집: 키 묶음을 끌어 옮기고, 키를 더하거나 내보내고 가져옵니다. 게임 중 메뉴에서만 열립니다.") : rs == 53 && g.touchui != 1 ? T("터치 모드: 간단 = 단추 셋과 메뉴 단추만 보이고, 나머지 화면 전체가 스틱이나 트랙패드입니다.") : rs == 53 ? T("터치 모드: 키보드 = 방향·확인 키만 화면에 보입니다. 키보드+마우스 = 마우스 조작 영역과 L R 버튼이 더해집니다.") : rs == 54 ? T("방향 입력: 십자 = 방향 키 4개, 아날로그 = 화면 왼쪽을 누르면 그 자리에 스틱이 생깁니다.") : rs == 52 ? phr_("tst_desc") : rs == 51 ? T("메뉴 글꼴: 메뉴·설정 화면의 글자 모양. ○ 로 들어가 고릅니다.") : rs == 83 ? T("리버브: MIDI 울림의 양. 끔·약·기본·강. 기본은 바꾸기 전과 같은 소리. SC-55·MT-32·CM-32L 모두 걸린다.") : rs == 84 ? T("코러스: MIDI 겹울림. SC-55 음원에서만 걸린다(MT-32·CM-32L에서는 이 줄이 어두움). 기본은 바꾸기 전과 같은 소리.") : rs == 81 ? "desc_sndbuf" : (rs >= 0 && rs < 18) ? dd[rs] : ""));   /* M3-7 */   /* t854: 행 51 설명 추가 + dd[] 범위 막기 (노바 크래시 #1674: dd[51] 배열 밖 읽기) */   /* E3R */
    if (conf_grp == 17 && rs == 14) dt = dkey(phr_("desc_bg"));   /* K-392: 배경 효과 */
    else if (conf_grp == 17 && rs == 15) dt = dkey(phr_("set_d4"));   /* 메뉴 꾸밈 */
    else if (conf_grp == 17 && rs == 21) dt = dkey(T("모양: 메뉴의 테두리·칸·버튼 상자를 없앤 플랫 표시입니다. 글자와 화살표만 남습니다. 기본은 지금 모양 그대로. 플랫(가운데)은 같은 내용을 화면 가운데 한 덩어리로 모읍니다."));
    else if (conf_grp == 17 && rs == 22) dt = dkey(phr_("메뉴 화면비: 메뉴를 16:10 정본(정사각 픽셀, 가로 누르기 없음)으로 볼지, 4:3판(가로 1/1.2 누름, 옛 모양)으로 볼지 정합니다. 게임 화면의 비율(줄 1)은 바꾸지 않습니다."));
    else if (rs == 86) dt = dkey(T("디스크 소리: 디스크 소리·음량·기동음·HDD 회전음을 정합니다."));
    if (rs == 90) dt = dkey(phr_("appsaves_desc"));   /* K-412 */
    else if (rs == 88) dt = dkey(T("조작 방법 안내를 봅니다."));
    else if (rs == 89) dt = dkey(T("버전·라이선스를 봅니다."));
    else if (rs == 77) dt = dkey(T("게임을 켜면 채널이 나타납니다."));
    else if (rs >= 70 && rs <= 76) { const unsigned dseen2_ = (cur >= 0 && cur < Ui::MAXG && cur < (int)games.size() && (scope == 1 || in_game)) ? effective(cur).ch_seen : g.ch_seen; if (!(dseen2_ & (1u << (rs - 70)))) dt = dkey(T("아직 안 열림: 게임을 켜면 채널이 나타납니다.")) + "  ·  " + dt; }
    else if (rs == 80) { const unsigned dseen2_ = (cur >= 0 && cur < Ui::MAXG && cur < (int)games.size() && (scope == 1 || in_game)) ? effective(cur).ch_seen : g.ch_seen; if (!(dseen2_ & (1u << 7))) dt = dkey(T("아직 안 열림: 게임을 켜면 채널이 나타납니다.")) + "  ·  " + dt; }
    if (rs == 42) dt = dkey(phr_("desc_tkplace"));
    if (rs == 18 && dos_scope()) dt = dkey(T("dos_spd_help"));   /* K-409 */
    else if (rs == 18) { static const char * const ce[4] = { "cpu_eq0", "cpu_eq1", "cpu_eq2", "cpu_eq3" }; const int cq = s.cpuspd < 0 ? 0 : s.cpuspd > 3 ? 3 : s.cpuspd; dt += std::string("  ·  ") + phr_(ce[cq]); }   /* #S2: 지금 단계의 실재 기종 기준 환산(DOSBox-X 위키 cycles 표 + PC-98 기종 클럭). 한 줄이 길면 desc_mq 가 흐른다 */
    if (ind) dt = std::string(phr_("indiv_pre")) + "  ·  " + dt;
    { const char * hp_ = phr_("↑↓:선택, ←→:값, ○:결정, ×:뒤로, △:출하 시 설정");
      if (conf_grp == 3) { std::vector<std::string> ln3; ln3.push_back(T("CPU 속도와 배속은 속도로, 언어와 글꼴은 메뉴와 글꼴로 옮겼습니다.")); std::vector<std::string> w3 = clamp_lines(wrap_words(dt, 560), 2, 560); ln3.insert(ln3.end(), w3.begin(), w3.end()); desc(c, 304, 68, ln3, -1, hp_); }   /* K-393: 시스템 안내 한 줄 + 범위 설명 두 줄 */
      else desc(c, 328, 44, clamp_lines(wrap_words(dt, 560), 2, 560), -1, hp_); }   /* t848: 흐르는 한 줄 대신 두 줄로 접어 고정 표시 */
    if (save_note_pend) { save_note = std::string(T("저장함: ")) + row_name_now + (g_row_val.empty() ? std::string() : " = " + g_row_val) + (scope == 1 && row_name_now.find(std::string(" (") + T("전역") + ")") != std::string::npos ? "" : scope == 1 ? T(" (이 작품)") : T(" (전역)")); save_note_pend = 0; }
    if (!save_note.empty() && ts_ms < save_note_until) { if (flat_on(c)) { std::string st_ = fit(save_note, 560); int sx_ = 320 - tw(st_) / 2; c.rect(sx_ - 8, 300 - 2, tw(st_) + 16, 20, K); text(c, sx_, 300, st_, YL, K); } else { c.rect(336, 300, 280, 18, K); text(c, 344, 302, fit(save_note, 270), YL, K); } }   /* t822: 잔상 지움 + K-092c 플랫 띠 */
    else if (scope == 0 && rs > 0 && rs < 36 && rb[rs]) { int n_ = 0; for (int gi_ = 0; gi_ < (int)games.size() && gi_ < MAXG; gi_++) if (ovm[gi_] & rb[rs]) n_++;   /* t822: 예외 N작품 설명줄 */
        if (n_ > 0) { char eb_[96]; snprintf(eb_, sizeof eb_, "%s %d%s", T("예외"), n_, T("작품: 이 줄 값을 따로 씀")); text(c, 344, 302, fit(eb_, 270), OR, K); } }   /* 정리안: 저장함 한 줄 */
    if (scope == 0 && (rs == 11 || rs == 12)) { const std::string & fl = font_now(); if (!fl.empty()) text(c, 344, 288, fit(fl, 270), CY, K); }   /* build 5b-3: font now applied to the current work */
    const bool ibk = own && (rs < 38 || (rs >= 48 && rs <= 50) || (rs >= 62 && rs <= 66) || (rs >= 70 && rs <= 76) || rs == 78 || rs == 79 || rs == 80) && (ovm[cur] & indiv_bit(S_CONF, rs));   /* M15c (K-007: 79 SF 파일) (K-009: 80 MIDI) */
    helpline(c, ibk ? phr_("indiv_help") : phr_("↑↓:선택, ←→:값, ○:결정, ×:뒤로, △:출하 시 설정"));
}
/* build 5b-3: "now applied: <font> (source)" for the current work. priority: launch method (font=) > work language default (font_kind) > system. */
inline const std::string & Ui::font_now() {
    if (fnow_cur == cur && fnow_kr == font_kr && fnow_jp == font_jp) return fnow_line;
    fnow_cur = cur; fnow_kr = font_kr; fnow_jp = font_jp; fnow_line.clear();
    if (cur < 0 || cur >= (int)games.size() || !env.values) return fnow_line;
    std::vector<ValRow> vr; if (!env.values(cur, vr)) return fnow_line;
    std::string fv, kd;
    for (auto & r : vr) { if (r.val.empty() || r.val[0] == '(') continue; if (r.key == "font") fv = r.val; else if (r.key == "font_kind") kd = r.val; }
    std::string nm, src;
    if (!fv.empty()) { nm = fv; src = phr_("fsrc_ent"); }
    else if (kd == "jp") { nm = font_jp.empty() ? std::string("jp_default") : font_jp; src = phr_("fsrc_lang"); }
    else if (kd == "kr") { nm = !font_kr.empty() ? font_kr : (env.font_bold && env.font_bold(cur)) ? std::string("kr_tangba_bold") : std::string("kyuhachi_font"); src = phr_("fsrc_lang"); }
    else { nm = font_kr.empty() ? std::string("kyuhachi_font") : font_kr; src = phr_("fsrc_sys"); }
    fnow_line = std::string(phr_("font_now")) + " " + fnt_nice_(nm) + " (" + src + ")";
    return fnow_line;
}
