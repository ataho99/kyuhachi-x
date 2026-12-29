#pragma once
/* screens/extra.h -- S_EXTRA = 「이 작품」 (메뉴 정리안 1안, 슨상 결정 2026-11-16 14:35 「네 추천 안대로」).
   * 옛 「부가」를 해체: 조작 안내·정보·라이선스 → 설정(6·7번째 줄), 적용값 보기 → 각 설정 줄의 출처 꼬리표로 대체.
   * 줄은 번호가 아니라 id 로 찾는다 (Ui::extra_ids): 10 실행 방법 · 11 이 작품 설정 · 8 언어 · 5 즐겨찾기 · 2 부팅 시퀀스 다시 보기 · 12 슬롯 규칙 · 6 디스크 처음으로 (세이브 지움) */
inline std::string ex_rule_label(const Ui & u, const std::string & r) {
    if (!u.ex_rule_cmd) return T("해당 없음 (.cmd 없음)");
    return r == "ini" ? T("game.ini 규칙 (.cmd 무시)") : r == "cmd" ? T(".cmd 규칙 (고정)") : T(".cmd 규칙 (자동: .cmd 가 있으면 우선)");
}
inline void Ui::d_extra(Canvas & c) {
    titlebar(c, T("이 작품"));
    const UiGame * gm = game();
    rbox(c, 16, 24, 288, 244, WH, gm ? ttl_suf(*gm, T("이 작품"), 256).c_str() : T("이 작품"));
    const std::string fv = std::string(phr_("즐겨찾기: ")) + (games.empty() || !games[base_of(cur)].fav ? phr_("☆ 끔") : phr_("★ 켬"));
    ex_rule_cmd = false;   /* .cmd 가 이 작품 폴더에 있나 (있어야 슬롯 규칙을 고를 수 있다) */
    if (gm && ::g_has_cmd_fn) {   /* t822: .cmd 찾는 곳 = 이미지 폴더 → 게임 폴더 → srcdir (실행 쪽 gh_apply_cmd 와 같게) · 작품 바뀔 때만 다시 */
        static int c_cur = -2; static std::string c_dir; static bool c_res = false; static std::string c_rule; static int c_ep = -1; static decltype(ts_ms) c_t = 0;
        if (c_cur != cur || c_ep != ex_rule_epoch || c_dir != imgdir_of(cur) || ts_ms - c_t > 1500 || ts_ms < c_t) { c_ep = ex_rule_epoch; c_cur = cur; c_dir = imgdir_of(cur); c_t = ts_ms; c_rule.clear(); bool r = ::g_has_cmd_fn(c_dir) || ::g_has_cmd_fn(games[cur].dir);
            if (env.resolved) { ent::Kv kv; if (env.resolved(cur, kv)) { { auto ir = kv.find("slot_rule"); if (ir != kv.end()) c_rule = ir->second; } auto ic = kv.find("cmdfile"); if (ic != kv.end() && !ic->second.empty() && ic->second != "-") r = true; auto is = kv.find("srcdir"); if (!r && is != kv.end() && !is->second.empty() && is->second != "-" && ::g_has_cmd_fn(is->second)) r = true; } }   /* 실행 쪽 해석이 기록한 cmdfile·srcdir */
            if (!r && env.values) { std::vector<ValRow> vr; if (env.values(cur, vr)) for (auto & q : vr) { if (q.val.empty() || q.val[0] == '(') continue; if ((q.key == "srcdir" && ::g_has_cmd_fn(q.val)) || q.key == "cmdfile") r = true; } }
            c_res = r; }
        ex_rule_cmd = c_res; ex_rule_str = c_rule; }
    std::vector<std::string> a = { T("실행 방법  >"), T("이 작품 설정  >"), phr_("lang_set"), fv, std::string(T("슬롯 규칙")) + ": " + ex_rule_label(*this, ex_rule_str), T("디스크 처음으로 (세이브 지움)") };
    const bool dosg_ = gm && gm_mach(*gm) == 3; if (dosg_) a[5] = phr_("dos_reset");   /* K-409: 도스에는 디스크가 없다. 바뀐 파일만 처음으로 */
    std::vector<bool> dm(a.size(), false); dm[4] = !ex_rule_cmd; items(c, 40, 44, 256, a, sel, 24, &dm);
    rbox(c, 320, 24, 304, 244, WH, phr_("인포메이션"));
    if (gm) { std::string bn = gm->boot_note; if (bn.size() == 2 && bn[0] == '\x01') { bn = phr_("boot_fmt"); const size_t q = bn.find("{L}"); if (q != std::string::npos) bn.replace(q, 3, std::string(1, gm->boot_note[1])); } else if (!bn.empty()) bn = phr_(bn.c_str()); if (dosg_) bn.clear(); std::string l[4] = { gm->disk[0], gm->disk[1], "", bn }; for (int i = 0; i < 4; i++) if (!l[i].empty()) text(c, 344, 44 + i * 22, l[i], i == 3 ? CY : WH, K); }
    {   /* K-068: 지금 적용되는 글꼴 출처 한 줄 (부팅과 같은 실제 프로필 판정). 조용함이면 빈 문자열이라 표시하지 않는다 */
        std::string fl_;
        if (gm && cur >= 0 && cur < (int)games.size())
            fl_ = ::khf_work_line(gm->id, gm->dir, gm->fds);
        if (!fl_.empty()) text(c, 344, 132, fit(fl_, 270), WH, K);
    }
    if (!save_note.empty() && ts_ms < save_note_until) { if (flat_on(c)) { std::string st3_ = fit(save_note, 560); int sx3_ = 320 - tw(st3_) / 2; c.rect(sx3_ - 8, 244 - 2, tw(st3_) + 16, 20, K); text(c, sx3_, 244, st3_, YL, K); } else { c.rect(336, 244, 280, 18, K); text(c, 344, 246, fit(save_note, 270), YL, K); } }   /* t825: 저장함 한 줄 */
    static const char * dsc[] = { T("디스크·CD·자동 입력·글꼴 등 이 작품이 실행되는 방법을 보고 고칩니다."), T("화면·소리·조작·시스템을 이 작품만 따로 정합니다. (바꾼 줄은 노랑 ●)"), T("이 작품의 언어(글꼴 자동 선택)를 정합니다."), T("작품 목록에서 먼저 보이게 합니다."), T(".cmd 파일이 있을 때 디스크 배치를 .cmd 로 할지 game.ini 로 할지 고릅니다."), T("게임 안 세이브가 지워지고 디스크가 원본 상태로 돌아갑니다.") };
    if (dosg_) { dsc[0] = "dos_run_desc"; dsc[5] = "dos_reset_desc"; }
    desc(c, 276, 56, { phr_(dsc[sel >= 0 && sel < 6 ? sel : 0]) });
    if (dosg_) { dsc[0] = T("디스크·CD·자동 입력·글꼴 등 이 작품이 실행되는 방법을 보고 고칩니다."); dsc[5] = T("게임 안 세이브가 지워지고 디스크가 원본 상태로 돌아갑니다."); }
    helpline(c, phr_("↑↓:선택, ○:결정, ×:취소"));
}
inline void Ui::k_extra(UKey k, Act & a) {
    const std::vector<int> ids = extra_ids(); const int id = (sel >= 0 && sel < (int)ids.size()) ? ids[sel] : -1;
    if (k == UK_OK) {
        if (id == 10) { const int gi = base_of(cur); if (gi >= 0 && gi < (int)games.size()) { entg = gi; msg.clear(); std::vector<int> v = vents(gi); int ei = row_ent(gi), idx = 0; for (size_t q = 0; q < v.size(); q++) if (v[q] == ei) idx = (int)q; ent_from_extra = true; scr = S_ENT; sel = idx; } }   /* 실행 방법 = 작품 선택 □ 와 같은 목록 (× = 이 작품으로 돌아옴) */
        else if (id == 11) { scope = 1; scope_lock = in_game ? 0 : 1; conf_grp = 0; enter_conf_cfg(); go(S_SET, 0); }   /* K-060b #9: 이 작품 설정 = 들어온 길과 무관하게 게임 중이면 6줄·아니면 4줄 */
        else if (id == 8) { int b = base_of(cur); if (b >= 0 && b < (int)games.size()) open_lang(std::vector<std::string>(1, games[b].id), std::vector<std::string>(), S_EXTRA); }   /* build 3: language per work */
        else if (id == 5) { int keep = cur, b = base_of(cur); if (b >= 0 && b < (int)games.size()) { games[b].fav = !games[b].fav; dirty = true; rebuild_vis(keep); } }
        else if (id == 12) {   /* 슬롯 규칙: "" → cmd → ini 순환, 작품 단위 (user.ini [game] slot_rule) */
            if (ex_rule_cmd && env.setkey && cur >= 0) {
                ent::Kv kv; std::string r; if (env.resolved && env.resolved(cur, kv)) { auto it = kv.find("slot_rule"); if (it != kv.end()) r = it->second; }
                const std::string nx = r.empty() ? "cmd" : r == "cmd" ? "ini" : ""; env.setkey(cur, "slot_rule", nx); if (env.reload) env.reload(cur); ex_rule_epoch++;
                save_note = std::string(T("저장함: 슬롯 규칙 = ")) + (nx == "ini" ? "game.ini" : nx == "cmd" ? T(".cmd(고정)") : T(".cmd(자동)")) + T(" (이 작품)"); save_note_until = ts_ms + 2500; } }
        else if (id == 6) {   /* K-393: 앱이 만든 하드를 쓰는 항목이 있으면 「설치한 것도 지워집니다」를 더한다 (.bak 이야기는 적지 않는다) */
            bool has_inst = false;
            if (cur >= 0 && cur < (int)games.size()) {
                const int b0 = base_of(cur);
                std::string idl = (b0 >= 0 && b0 < (int)games.size()) ? games[b0].id : std::string(); for (auto & ch : idl) ch = (char)tolower((unsigned char)ch);
                if (b0 >= 0 && b0 < (int)games.size()) for (auto & e2 : games[b0].ents) { auto idc = e2.kv.find("disk_c"); if (idc != e2.kv.end() && !idc->second.empty() && kh_hdd_prefix(idc->second) == idl) { has_inst = true; break; } }
            }
            yn_open(S_EXTRA, YN_DISKRESET, phr_(cur >= 0 && cur < (int)games.size() && gm_mach(games[cur]) == 3 ? "dos_reset_q1" : "게임 안 세이브가 지워지고 디스크가"), phr_(has_inst ? "diskreset_q2i" : "diskreset_q2"), std::string(phr_(env.df_can && env.df_can(cur) ? "diskreset_out" : "diskreset_noout")) + " " + phr_("계속할까요?"));   /* t52e (#131 2) + K-393 */
        }
    } else if (k == UK_CANCEL) go(back == S_PICK ? S_PICK : S_MAIN, 0);
}
