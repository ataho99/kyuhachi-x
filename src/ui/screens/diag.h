#pragma once
/* screens/diag.h -- S_DIAG: 설정 > 진단 (메뉴 정리안 §7, 슨상 결정 2026-11-16 14:35).
   * 진동 시험 · 컨트롤러 정보 · 진단 로그 저장 · 클립보드 복사 · 진단 로그(끔/켬, v076zz14). 실제 일은 호스트(app/diag_host.h)가 Env::diag / diag_save / diag_logpath 로 한다. */
inline void Ui::d_diag(Canvas & c) {
    if (pb_on(c, in_game)) {   /* K-387: 아래 화면 큰 단추 꼴 */
        std::vector<PBRow> pr;
        { PBRow w; w.a = T("진동 시험"); w.hit = 0; pr.push_back(w); }
        { PBRow w; w.a = T("컨트롤러 정보"); w.hit = 1; pr.push_back(w); }
        { PBRow w; w.a = T("진단 로그 저장"); w.hit = 2; pr.push_back(w); }
        { PBRow w; w.a = T("클립보드 복사"); w.hit = 3; pr.push_back(w); }
        { PBRow w; w.a = T("진단 로그"); w.b = g.zzdiag ? phr_("켬") : phr_("끔"); w.hit = 4; w.tri = true; pr.push_back(w); }
        std::vector<std::string> hd = { T("진단") };
        std::vector<std::string> ft;
        { size_t p = 0; int ln = 0; const int mxln = diag_wait ? 2 : 4; while (p < diag_out.size() && ln < mxln) { size_t e = diag_out.find('\n', p); if (e == std::string::npos) e = diag_out.size(); ft.push_back(diag_out.substr(p, e - p)); ln++; p = e + 1; } }
        if (!diag_wait && !diag_ans.empty()) ft.push_back(std::string(T("응답: ")) + diag_ans);
        if (g.zzdiag) { const std::string lp = env.diag_logpath ? env.diag_logpath() : std::string(); if (!lp.empty()) ft.push_back(std::string(T("로그 파일: ")) + lp); }
        ft.push_back(T("이름·일련번호는 가려집니다."));   /* K-390: 안내 도로 넣음 */
        ft.push_back(T("진동이 안 될 때: 진동 시험 → 진단 로그 저장 → 그 파일(또는 복사한 글)을 올려 주세요."));
        pb_draw(*this, c, pr, sel, hd, ft, 1, true, 130, (int)WH, diag_wait ? 124 : 0);   /* K-390: 결과 글은 흰색으로 단추 밑에 */
        if (diag_wait) {   /* K-390: 응답 단추 둘은 맨 아래 나란히 (자리 고정, ◀▶ 없음) */
            const int PHr = c.PH() > 200 ? c.PH() : 400, RX = c.ox, RW = (int)(640.0f * c.k), mg = 8, gp = 12, BH = 104, BY = PHr - mg - BH;
            const int bw2 = (RW - 2 * mg - gp) / 2;
            const char * lb2[2] = { T("느꼈음"), T("못 느꼈음") };
            for (int q = 0; q < 2; q++) {
                const int X0 = RX + mg + q * (bw2 + gp);
                c.pfill(X0, BY, X0 + bw2, BY + BH, K); pb_ob(c, X0, BY, bw2, BH, WH);
                int nn = 3; const std::string lb = pb_fitn(lb2[q], nn, bw2 - 24);
                pb_text(c, X0 + (bw2 - tw(lb) * nn) / 2, BY + (BH - 16 * nn) / 2, lb, nn, CY, NOBG);
                Ui::Hit ht = { (int)floorf((float)(X0 - RX) / c.k), (int)floorf((float)BY * 400.0f / (float)PHr), (int)ceilf((float)bw2 / c.k), (int)ceilf((float)BH * 400.0f / (float)PHr), -340 - q, sel }; hits.push_back(ht);
            }
        }
        return;
    }
    titlebar(c, "");
    rbox(c, 16, 24, 288, 224, WH, T("진단"));
    std::vector<std::string> a = { T("진동 시험"), T("컨트롤러 정보"), T("진단 로그 저장"), T("클립보드 복사"), T("진단 로그") };
    items(c, 40, 46, 256, a, sel, 28);
    { const char * zz[] = { phr_("끔"), phr_("켬") }; choices(c, 200, 46 + 4 * 28, zz, 2, g.zzdiag ? 1 : 0, WH, sel == 4); }   /* v076zz14: 켜기 칸 */
    if (g.zzdiag) {   /* v076zz14: 켜면 로그 파일 위치를 화면에 표시(라벨 + 경로 최대 3줄, 잘림 없음) */
        const std::string lp = env.diag_logpath ? env.diag_logpath() : std::string();
        if (!lp.empty()) {
            text(c, 40, 180, T("로그 파일: "), CY, K);
            std::vector<std::string> pl = wrap(lp, 248, 3);
            { std::vector<std::string> chk = wrap(lp, 248, 4); if (chk.size() > 3 && pl.size() == 3) pl[2] = fit(pl[2], 240); }   /* 4줄째가 있으면 끝줄에 … */
            for (size_t i = 0; i < pl.size(); i++) text(c, 40, 196 + (int)i * 16, pl[i], CY, K);
        }
    }
    rbox(c, 320, 24, 304, 224, WH, T("결과"));
    { size_t p = 0; int ln = 0; const std::string & o = diag_out;
      while (p < o.size() && ln < 9) { size_t e = o.find('\n', p); if (e == std::string::npos) e = o.size(); text(c, 332, 44 + ln * 20, fit(o.substr(p, e - p), 280), WH, K); ln++; p = e + 1; } }
    if (diag_wait) text(c, 332, 200, T("느꼈나요? ←: 느꼈음 →: 못 느꼈음"), YL, K);
    else if (!diag_ans.empty()) text(c, 332, 200, std::string(T("응답: ")) + diag_ans, CY, K);
    desc(c, 264, 64, { T("진동이 안 될 때: 진동 시험 → 진단 로그 저장 →"), T("그 파일(또는 복사한 글)을 올려 주세요."), T("이름·일련번호는 가려집니다.") });   /* t822: 3줄로 나눠 화면 안에 */
    helpline(c, T("↑↓:선택, ○:실행, ×:뒤로"));
}
inline void Ui::k_diag(UKey k, Act & a) {
    (void)a;
    if (k == UK_UP) sel = (sel + 4) % 5;
    else if (k == UK_DOWN) sel = (sel + 1) % 5;
    else if (k == UK_LEFT || k == UK_RIGHT) {
        if (diag_wait) { diag_ans = (k == UK_LEFT) ? T("느꼈음") : T("못 느꼈음"); diag_wait = 0; }   /* 원래 동작 우선 */
        else if (sel == 4) { g.zzdiag = g.zzdiag ? 0 : 1; dirty = true; save_now = true; a.t = A_APPLY; }   /* v076zz14: 켜기 칸 ←→ */
    }
    else if (k == UK_OK) {
        if (sel == 4) { g.zzdiag = g.zzdiag ? 0 : 1; dirty = true; save_now = true; a.t = A_APPLY; }   /* v076zz14: 켜기 칸 ○ */
        else {
        if (!env.diag) { diag_out = T("이 실행에서는 진단을 쓸 수 없습니다."); return; }
        if (sel == 0) { diag_ans.clear(); diag_out = env.diag(0, std::string()); diag_wait = 1; }
        else if (sel == 1) diag_out = env.diag(2, std::string());
        else if (sel == 2) { const std::string p = env.diag_save ? env.diag_save(env.diag(3, diag_ans)) : std::string(); diag_out = p.empty() ? std::string(T("저장하지 못했습니다.")) : std::string(T("저장함:")) + "\n" + p; }
        else if (sel == 3) { if (env.clip_set) { env.clip_set(env.diag(3, diag_ans)); diag_out = T("진단 로그를 클립보드에 복사했습니다."); } }
        }
    } else if (k == UK_CANCEL) { diag_wait = 0; if (diag_ret == S_PICK) go(S_PICK, pick); else go(S_CONF, rowidx(S_CONF, 46)); }
}
