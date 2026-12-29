#pragma once
/* screens/pad.h -- S_PAD: 패드 버튼 배정. K-405: 눌러서 찾기 · 십자키 한 번에 · 추가 버튼을 한 목록에. 줄의 뜻은 Ui::pad_ids() 가 정한다(줄 번호로 버튼을 세지 말 것) */
inline void Ui::dpad_put(int m) {
    static const char * const A[4] = { "up", "dn", "lt", "rt" }, * const N[4] = { "kp8", "kp2", "kp4", "kp6" };
    for (int q = 0; q < 4; q++) { const std::string k = pad_key(8 + q);
        if (scope == 1) { if (env.pad_set && cur >= 0 && cur < (int)games.size()) env.pad_set(cur, k, m ? N[q] : A[q]); }
        else if (m) gpad[k] = N[q]; else gpad.erase(k); }
    dirty = true; save_now = true;
}
inline void Ui::pad_find_go() {
    if (!env.pad_find) return;
    int pb = -1; std::string x; env.pad_find(0, pb, x); pad_find = true; pad_find_t0 = ts_ms; pad_msg.clear();
}
inline void Ui::pad_poll() {
    if (!pad_find || !env.pad_find) return;
    int pb = -1; std::string x; const int r = env.pad_find(1, pb, x);
    if (r == 0) return;
    pad_find = false;
    if (r == 1 && pb >= 0 && pb < PAD_N) { sel = pad_row(pb); open_padkey(pb); return; }
    if (r != 3 || x.empty()) return;
    const std::string id = x.substr(0, x.find('|', x.find('|') + 1) + 1); int fs = -1;
    for (int n = 0; n < 8; n++) { const std::string v = xb_get(n); if (v.empty()) { if (fs < 0) fs = n; } else if (v.compare(0, id.size(), id) == 0) { sel = pad_row(100 + n); open_padkey(PAD_N + n); return; } }
    if (fs < 0) { pad_msg = phr_("map_full"); return; }
    pad_new = x; pad_new_keep = sel; sel = 0;
}
inline void Ui::pad_add_new(Act & a) {
    int fs = -1; for (int n = 0; n < 8 && fs < 0; n++) if (xb_get(n).empty()) fs = n;
    const std::string x = pad_new; pad_new.clear(); sel = pad_new_keep; if (fs < 0) return;
    gpad[std::string("btn_xreg") + std::to_string(fs)] = x; dirty = true; save_now = true; a.t = A_APPLY;
    if (env.pad_cap) { int z = 0; bool zb = false; env.pad_cap(3, z, zb); }
    sel = pad_row(100 + fs); open_padkey(PAD_N + fs);
}
inline void Ui::d_pad(Canvas & c) {
    pad_poll(); if (scr != S_PAD) { d_padkey(c); return; }
    Settings & s = eff(); std::map<std::string, std::string> wm; if (scope == 1 && env.pad_get && cur >= 0 && cur < (int)games.size()) env.pad_get(cur, wm);
    auto val = [&](int i, bool & fw, bool & df) -> std::string {
        std::string k = pad_key(i); fw = false; df = false;
        auto it = wm.find(k); if (it != wm.end() && !it->second.empty()) { fw = true; return it->second; }
        auto g2 = gpad.find(k); if (g2 != gpad.end() && !g2->second.empty()) return g2->second;
        df = true; return i < PAD_N ? pad_default(i) : std::string("none"); };
    const std::vector<int> id = pad_ids(); const int dp = dpad_set();
    static const char * const DN[3] = { "map_dp_arrow", "map_dp_num", "map_dp_mix" };
    const std::string newq = pad_new.empty() ? std::string() : std::string(phr_("map_new")) + " (" + pad_new.substr(pad_new.rfind('|') + 1) + ")";
    const int left = std::max(0, 5 - (int)((ts_ms - pad_find_t0) / 1000));
    if (in_game && c.xf() && g_ui_panel_fn && g_ui_panel_fn()) {   /* v076zn: 아래 화면 새 틀 */
        std::vector<PBRow> pr; std::vector<std::string> hd = { phr_("패드 버튼") }, ft;
        if (!newq.empty()) { hd[0] = newq; const char * yn[2] = { "map_yes", "map_no" }; for (int q = 0; q < 2; q++) { PBRow w; w.a = phr_(yn[q]); w.hit = q; pr.push_back(w); } pb_draw(*this, c, pr, sel, hd, ft); return; }
        if (pad_find) { hd[0] = phr_("map_wait"); PBRow w; w.a = std::string(phr_("map_no")) + "  " + std::to_string(left) + phr_("map_sec"); w.hit = sel; pr.push_back(w); ft.push_back(phr_("map_wait_sub")); pb_draw(*this, c, pr, -1, hd, ft); return; }
        for (size_t q = 0; q < id.size(); q++) { PBRow w; w.hit = (int)q; const int b = id[q];
            if (b == -1) { w.a = phr_("map_find"); w.col = YL; }
            else if (b == -2) { w.a = phr_("적용 범위"); w.b = phr_(scope == 1 ? "map_this" : "map_all"); w.tri = true; }
            else if (b == -3) { w.a = phr_("pad_decide"); w.b = pad_tag(s.pad == 1 ? 1 : 0); w.tri = true; }
            else if (b == -4) { w.a = phr_("map_dp_all"); w.b = phr_(DN[dp]); w.tri = true; }
            else if (b == -5) { w.a = phr_("ext_add"); w.col = YL; }
            else { const int i = b >= 100 ? PAD_N + b - 100 : b; bool fw, df; const std::string v = val(i, fw, df); w.a = std::string(fw ? "* " : "") + pad_row_name(i); w.b = pad_show_s(v); w.one = true; }
            pr.push_back(w); }
        if (!pad_msg.empty()) ft.push_back(pad_msg); else if (dp == 0) { ft.push_back(phr_("map_dp_note")); ft.push_back(phr_("map_dp_note2")); }
        pb_keys = std::string(phr_("map_keys")) + ", R:" + phr_("tab_hot"); pb_draw(*this, c, pr, sel, hd, ft); return;
    }
    titlebar(c, "");
    rbox(c, 16, 24, 288, 296, WH, (std::string("[") + phr_("패드 버튼") + "] " + phr_("tab_hot") + (ov::g_helpdev == 2 ? "" : " (R)")).c_str());
    std::vector<std::string> r; std::vector<uint32_t> col;
    for (int b : id) { std::string t; uint32_t cl = 0;
        if (b == -1) { t = phr_("map_find"); cl = YL; } else if (b == -2) t = phr_("적용 범위"); else if (b == -3) t = phr_("pad_decide");
        else if (b == -4) t = std::string(phr_("map_dp_all")) + ": " + phr_(DN[dp]); else if (b == -5) { t = phr_("ext_add"); cl = YL; }
        else { const int i = b >= 100 ? PAD_N + b - 100 : b; bool fw, df; val(i, fw, df); t = std::string(fw ? "* " : "  ") + fit(pad_row_name(i), 220); }
        r.push_back(t); col.push_back(cl); }
    rowlist(c, 40, 44, 256, 11, r, pad_new.empty() ? sel : pad_new_keep, 24, &col);
    const int cb = pad_new.empty() && sel >= 0 && sel < (int)id.size() ? id[sel] : -9;
    rbox(c, 320, 24, 304, 296, WH, phr_("인포메이션"));
    const char * sc[] = { phr_("map_all"), phr_("map_this") }; choices(c, 344, 44, sc, 2, scope, WH, cb == -2);
    const bool six_ = env.pad6 && env.pad6(); auto lyn = [&](int i) { const std::string l = pad_letter(i, six_); return l.empty() ? pad_row_name(i) : six_ ? l : l + " (" + pad_pos(i) + ")"; };
    const std::string ly0 = lyn(0), ly1 = lyn(1); const char * ly[] = { ly0.c_str(), ly1.c_str() }; choices(c, 344, 68, ly, 2, s.pad == 1 ? 1 : 0, WH, cb == -3);
    static const int LC[8] = { 12, 4, 8, 10, 11, 9, 14, 6 }, RC[8] = { 13, 5, 7, 2, 0, 1, 15, 3 };   /* 패드 왼쪽 · 오른쪽 버튼 (위에서 아래로) */
    for (int side = 0; side < 2; side++) {
        const int gx = side ? 474 : 322;
        rbox(c, gx, 96, 148, 204, GY, NULL);
        for (int k = 0; k < 8; k++) {   /* 이름 왼쪽 · 값 오른쪽 끝. 십자키는 자리가 모자라면 화살표만 */
            const int b = side ? RC[k] : LC[k]; bool fw, df; std::string v = pad_show_s(val(b, fw, df)), t = pad_tag(b); if (v == phr_("배정 없음")) v = phr_("map_none");
            if (tw(t) + tw(v) + 4 > 140 && b >= 8 && b <= 11) t = t.substr(t.rfind(' ') + 1);
            const int yy = 104 + k * 24; const bool on = cb == b;
            if (on) c.rect(gx + 3, yy - 3, 142, 22, WH);
            for (size_t q_ = 0; q_ < id.size(); q_++) if (id[q_] == b) hits.push_back(Hit(gx, yy - 4, 148, 24, (int)q_, sel));   /* K-420 */
            c.clip(gx + 4, yy - 3, 140, 22); text(c, gx + 4, yy, t, on ? K : WH, on ? WH : K); text(c, gx + 144 - tw(v), yy, v, on ? K : (fw ? YL : CY), on ? WH : K); c.unclip();
        }
    }
    std::string ln;
    if (!pad_msg.empty()) ln = pad_msg; else if (cb == -1 || cb == -5) ln = phr_("map_find_help"); else if (cb == -2) ln = phr_(scope == 1 ? "map_this_help" : "map_all_help"); else if (cb == -3) ln = phr_("pad_decide_help");
    else if (cb == -4 || (cb >= 8 && cb <= 11 && dp == 0)) ln = dp == 0 ? std::string(phr_("map_dp_note")) + " " + phr_("map_dp_note2") : std::string(phr_("map_dp_help"));
    else if (cb >= 0) { const int i = cb >= 100 ? PAD_N + cb - 100 : cb; bool fw, df; const std::string v = val(i, fw, df); ln = pad_row_name(i) + ": " + pad_show(v) + (df && i < 2 && h88_() && !pad_88() ? std::string("  (PC-88: ") + pad_show(i ? "space" : "ret") + ")" : std::string()) + ((scope == 1 && !fw && cb < 100) ? (df ? std::string(phr_(" (기본)")) : std::string(" (") + phr_("map_all") + ")") : std::string()); }
    desc(c, 324, 44, { fit(dkey(ln), 560) });
    for (int q_ = 1; q_ <= 2; q_++) hits.push_back(Hit(330, q_ == 1 ? 40 : 65, 290, 24, q_, sel));   /* scope · decide button: rows 1 and 2 of pad_ids() */
    if (pad_find || !newq.empty()) hits.clear();
    if (pad_find) { fillbox(c, 100, 110, 440, 110, K, YL, NULL); text(c, 124, 128, fit(phr_("map_wait"), 400), YL, K); text(c, 124, 160, fit(phr_("map_wait_sub"), 400), WH, K); text(c, 124, 188, std::to_string(left) + phr_("map_sec"), CY, K); }
    if (!newq.empty()) { fillbox(c, 100, 110, 440, 120, K, YL, NULL); text(c, 124, 128, fit(newq, 400), YL, K);
        for (int q = 0; q < 2; q++) { const int yy = 160 + q * 28; const bool on = sel == q; if (on) c.rect(118, yy - 4, 404, 24, WH); text(c, 124, yy, phr_(q ? "map_no" : "map_yes"), on ? K : WH, on ? WH : K); Hit ht = { 118, yy - 4, 404, 24, q, sel }; hits.push_back(ht); } }
    if (in_game && scope != 1 && dp == 0 && env.pad_def && cur >= 0 && cur < (int)games.size() && !env.pad_def(cur, 8).empty() && cb != -2) text(c, 330, 304, fit(phr_("map_dbnote"), 288), OR, K);   /* K-420: this game has its own layout (Rusty = number pad) */
    helpline(c, ov::g_helpdev == 2 && !pad_find && newq.empty() ? std::string(phr_("map_keys")) + ", R:" + phr_("tab_hot") : std::string(phr_("map_keys")));
}
inline void Ui::k_pad(UKey k, Act & a) {
    struct Gp { Ui & u; bool have; Settings pre; int gi; ~Gp() { if (have && u.scope == 1 && u.cur == gi && gi >= 0 && gi < Ui::MAXG) { unsigned long long d = Ui::diff_bits(pre, u.t[gi]); if (d) u.ov_set(gi, u.ovm[gi] | d); u.sync_t(gi); } } } gp{ *this, false, Settings(), cur };   /* #587: 이 작품에서 바꾼 줄만 개별 값 */
    if (pad_find) { int z = 0; std::string x; pad_poll(); if (pad_find) { if (env.pad_find) env.pad_find(2, z, x); pad_find = false; } return; }   /* 기다리는 동안 온 메뉴 키(손가락의 취소)는 끝내기만 */
    if (!pad_new.empty()) {
        if (k == UK_UP || k == UK_DOWN) sel = sel ? 0 : 1;
        else if (k == UK_CANCEL || (k == UK_OK && sel == 1)) { pad_new.clear(); sel = pad_new_keep; }
        else if (k == UK_OK) pad_add_new(a);
        return; }
    if (scope == 1 && cur >= 0 && cur < MAXG) { sync_t(cur); gp.pre = t[cur]; gp.have = true; }
    const std::vector<int> id = pad_ids(); const int n = (int)id.size(); if (sel < 0 || sel >= n) sel = 0; const int b = id[sel];
    if (k != UK_NONE) pad_msg.clear();
    if (k == UK_R) { pad_sel_keep = sel; scr = S_HOT; sel = 0; hot_cap = false; }
    else if (k == UK_UP) sel = (sel + n - 1) % n;
    else if (k == UK_DOWN) sel = (sel + 1) % n;
    else if (k == UK_LEFT || k == UK_RIGHT || k == UK_OK) {
        const int d = k == UK_LEFT ? -1 : 1; const bool ok = k == UK_OK;
        if (b == -2) { if (ok) scope_step(scope == 1 ? -1 : 1); else scope_step(d); }
        else if (b == -3) { Settings & s = edit(); const int nv = ok ? (s.pad == 1 ? 0 : 1) : clampi(s.pad + d, 0, 1); if (nv != s.pad) { s.pad = nv; dirty = true; a.t = A_APPLY; } }
        else if (b == -4) { dpad_put(dpad_set() == 0 ? 1 : 0); a.t = A_APPLY; }
        else if (ok && (b == -1 || b == -5)) pad_find_go();
        else if (ok && b >= 100) open_padkey(PAD_N + b - 100);
        else if (ok && b >= 0) open_padkey(b);
    } else if (k == UK_TRI && b >= 100) {   /* 추가 버튼 지우기 */
        gpad.erase(std::string("btn_xreg") + std::to_string(b - 100)); gpad.erase(std::string("btn_ext") + std::to_string(b - 100)); dirty = true;
        if (env.pad_cap) { int z = 0; bool zb = false; env.pad_cap(3, z, zb); } a.t = A_APPLY;
    } else if (k == UK_TRI) {   /* 출하 시 설정: 이 범위의 버튼 줄을 모두 지움, 결정 방식은 일본식 */
        if (scope == 0) { gpad.clear(); Settings d0; Settings & e0 = eff(); e0.pad = d0.pad; }
        else if (cur >= 0 && cur < (int)games.size()) { if (env.pad_get && env.pad_set) { std::map<std::string, std::string> m; env.pad_get(cur, m); for (auto & kv : m) env.pad_set(cur, kv.first, std::string()); } gp.have = false; ov_set(cur, ovm[cur] & ~(1ull << 9)); sync_t(cur); }
        dirty = true; a.t = A_APPLY;
    } else if (k == UK_CANCEL) { if (pad_from_game) { pad_from_game = false; go(S_GAME, 0); } else go(S_CONF, rowidx(S_CONF, 41)); }
}
