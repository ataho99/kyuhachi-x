#pragma once
/* screens/pbig.h -- v076zg #4077: 아래 화면(패널) 전용 공통 틀.
 *  - pb_text: 글씨를 칸 틀과 같은 「실제 픽셀」 좌표로 그린다(캔버스 640x400 밖 y 도 안 잘림 = 일시정지 끝내기 글씨 원인 해결).
 *  - pb_ob: 외곽선 ④ (오른쪽·아래 3px + 오른쪽 아래 둥근 모서리) 하나로 통일.
 *  - pb_draw: 큰 칸 목록(1열·여러 열) + 값 칸(◀ 값 ▶). 제목줄·Information·설명 상자·안내줄 없음, 위 130px 는 ← 자리(머리말 작은 글씨만).
 *  - Ui::d_cap_panel: 설정(S_CONF·S_SCREEN) 은 기존 그리기를 안 보이는 화면에 한 번 돌려 줄 이름·값을 받아 같은 틀로 다시 그린다. */
struct PBRow { std::string a, b; bool dim = false, tri = false, br = false; uint32_t col = 0; int hit = 0; double bar = -1; };   /* br: 둘째 줄 글씨도 밝게(저장 시각) */

static int pb_text(Canvas & c, int X, int Y, const std::string & s, int n, uint32_t fg, uint32_t bg) {   /* 왼쪽 위 = 실제 픽셀 (X,Y), 도트 n 배 */
    const int ow = c.w, oh = c.h, on = c.n, oxx = c.ox, oyy = c.oy, c0 = c.clx0, c1 = c.cly0, c2 = c.clx1, c3 = c.cly1; const float k = c.k; c.unclip();
    c.n = n; c.ox = 0; c.oy = 0; c.w = (int)ceilf((float)c.PW() / k) + 64; c.h = (int)ceilf((float)c.PH() / k) + 64;
    const int tx = (int)floorf((float)X / k + 0.5f), ty = (int)floorf((float)Y / k + 0.5f);
    const int r = text(c, tx, ty, s, fg, bg);
    c.w = ow; c.h = oh; c.n = on; c.ox = oxx; c.oy = oyy; c.clx0 = c0; c.cly0 = c1; c.clx1 = c2; c.cly1 = c3; return r;
}
static void pb_ob(Canvas & c, int X0, int Y0, int w, int h, uint32_t col) {   /* 외곽선 ④ */
    const int lw = 3, rd = 12; c.pfill(X0, Y0 + h - lw, X0 + w - rd, Y0 + h, col); c.pfill(X0 + w - lw, Y0, X0 + w, Y0 + h - rd, col);
    const int cx = X0 + w - rd, cy = Y0 + h - rd, ro2 = rd * rd, ri = rd - lw, ri2 = ri * ri;
    for (int j = 0; j < rd; j++) for (int i = 0; i < rd; i++) { const int d2 = i * i + j * j; if (d2 < ro2 && d2 >= ri2) c.pfill(cx + i, cy + j, cx + i + 1, cy + j + 1, col); }
}
static void pb_tri(Canvas & c, int X, int Y, int h, bool right, uint32_t col) {   /* 높이 h · 너비 h/2 삼각형 */
    const int w = h / 2 > 0 ? h / 2 : 1;
    for (int i = 0; i < w; i++) { const int hh = h * (w - i) / (2 * w); const int x = right ? X + i : X + w - 1 - i; c.pfill(x, Y + h / 2 - hh, x + 1, Y + h / 2 + hh + 1, col); }
}
static std::string pb_fitn(const std::string & s, int & n, int maxw) {   /* 칸 폭 maxw(실제 픽셀) 에 맞게 배율을 줄이고, 그래도 넘으면 … 로 자른다 */
    while (n > 1 && tw(s) * n > maxw) n--;
    return tw(s) * n > maxw ? fit(s, maxw / n) : s;
}
static void pb_draw(Ui & U, Canvas & c, const std::vector<PBRow> & rows, int sel, const std::vector<std::string> & head, const std::vector<std::string> & foot, int ncol = 1, bool touch = true) {
    g_pause_full = true;
    const int PHr = c.PH() > 200 ? c.PH() : 400, RX = c.ox, RW = (int)(640.0f * c.k), mg = 8, gp = 10, RY = 130, cw0 = RW - 2 * mg;
    for (size_t i = 0; i < head.size() && i < 2; i++) { int n = 3; const std::string s = pb_fitn(head[i], n, RW - 150 - mg); pb_text(c, RX + 130, 22 + (int)i * 56, s, n, i == 0 ? CY : YL, NOBG); }
    std::vector<std::string> fl; int footH = 0;
    if (!foot.empty()) { for (size_t i = 0; i < foot.size(); i++) { const std::vector<std::string> w = Ui::wrap_words(foot[i], (cw0 - 24) / 2); for (size_t j = 0; j < w.size(); j++) fl.push_back(w[j]); } if (fl.size() > 6) fl.resize(6); footH = (int)fl.size() * 36 + 20; }
    const int R = (int)rows.size(); if (R <= 0) return;
    const int top0 = RY + mg, bot = PHr - mg - footH, nrow = (R + ncol - 1) / ncol, minh = 84;
    int idx = -1; for (int i = 0; i < R; i++) if (rows[i].hit == sel) idx = i;
    const int maxvis = std::max(1, (bot - top0 + gp) / (minh + gp));
    int vis = nrow, first = 0; if (nrow > maxvis) { vis = maxvis; first = U.lst_win(nrow, idx >= 0 ? idx / ncol : 0, vis); }
    int rh = (bot - top0 - (vis - 1) * gp) / vis; if (rh > 230) rh = 230;
    const int cw = (cw0 - (ncol - 1) * gp) / ncol;
    if (nrow > vis) { if (first > 0) pb_tri(c, RX + RW - 120, 30, 36, false, WH); if (first + vis < nrow) pb_tri(c, RX + RW - 60, 30, 36, true, WH); }   /* 목록이 더 있음: ◀ ▶ 대신 위·아래 대신 작은 표시 */
    for (int r = first; r < first + vis && r < nrow; r++) for (int col = 0; col < ncol; col++) {
        const int i = r * ncol + col; if (i >= R) break; const PBRow & w = rows[i];
        const int X0 = RX + mg + col * (cw + gp), Y0 = top0 + (r - first) * (rh + gp), cx = X0 + cw / 2, cy = Y0 + rh / 2;
        const bool on = w.hit == sel && g_curvis;
        const uint32_t fg = on ? K : (w.dim ? GY : (w.col ? w.col : CY)), bg = on ? WH : K;
        if (on) c.pfill(X0, Y0, X0 + cw, Y0 + rh, WH);
        pb_ob(c, X0, Y0, cw, rh, on ? K : WH);
        const int maxw = cw - 24; int za0 = 0, za1 = 0, zb0 = 0, zb1 = 0; const int FG = 40;   /* K-340: ◀ ▶ 를 누르는 자리(실제 픽셀, 손가락 여유 FG). 그 밖 = 이름 쪽 */
        if (!w.b.empty() && w.tri && w.bar >= 0) {   /* v076zn: 슬라이더 줄 = 이름 ◀ ■■■□□ 70 ▶ (한 줄, 안 들어가면 이름 위·막대 아래) */
            const int NB = 10; int nn = 3; std::string a = w.a; const int th = 32, aw = 16 + 14, bw = 14, bg_ = 4, barw = NB * bw + (NB - 1) * bg_;
            const int numw = tw(w.b) * 2; const int right_ = 20 + 2 * aw + barw + 12 + numw;
            int ax, by, nameY; bool one = tw(a) * nn + 24 + right_ <= cw;
            if (one) { nameY = cy - 8 * nn; by = cy - th / 2; ax = X0 + cw - right_; }
            else { int n1 = 3; a = pb_fitn(w.a, n1, maxw); nn = n1; nameY = Y0 + 10; by = Y0 + rh - th - 12; ax = X0 + (cw - right_) / 2; }
            pb_text(c, one ? X0 + 20 : cx - tw(a) * nn / 2, nameY, a, nn, fg, bg);
            pb_tri(c, ax, by, th, false, fg);
            const int fillb = (int)(w.bar * NB + 0.5); const int bx0 = ax + aw;
            for (int q = 0; q < NB; q++) { const int bx = bx0 + q * (bw + bg_); if (q < fillb) c.pfill(bx, by + 4, bx + bw, by + th - 4, fg); else { c.pfill(bx, by + 4, bx + bw, by + 6, fg); c.pfill(bx, by + th - 6, bx + bw, by + th - 4, fg); c.pfill(bx, by + 4, bx + 2, by + th - 4, fg); c.pfill(bx + bw - 2, by + 4, bx + bw, by + th - 4, fg); } }
            const int nx = bx0 + barw + 12; pb_text(c, nx, by + (th - 32) / 2, w.b, 2, fg, bg);
            pb_tri(c, nx + numw + 6, by, th, true, fg); za0 = ax - FG; za1 = zb0 = (ax + nx + numw + 6 + th / 2) / 2; zb1 = X0 + cw;
        } else if (!w.b.empty() && w.tri) {   /* 값 칸: 한 줄 = 이름 ◀ 값 ▶ (#4078-2). 한 줄에 안 들어가면 이름 위·값 아래 */
            int nn = 3, nv = 3; std::string a = w.a, b = w.b; const int gap = 40;
            auto need_ = [&]() { return tw(a) * nn + tw(b) * nv + 2 * (16 * nv / 2 + 18) + gap + 40; };
            while (need_() > cw && (nn > 1 || nv > 1)) { if (nn >= nv && nn > 1) nn--; else if (nv > 1) nv--; else nn--; }
            if (need_() <= cw) {
                const int th = 16 * nv, ty = cy - th / 2, aw = 16 * nv / 2 + 18, vx = X0 + cw - 20 - (tw(b) * nv + 2 * aw);
                pb_text(c, X0 + 20, cy - 8 * nn, a, nn, fg, bg);
                pb_tri(c, vx, ty, th, false, fg); pb_text(c, vx + aw, ty, b, nv, fg, bg); pb_tri(c, vx + aw + tw(b) * nv + 18 - th / 2 + th / 2, ty, th, true, fg); za0 = vx - FG; za1 = zb0 = vx + aw + tw(b) * nv / 2; zb1 = X0 + cw;
            } else {
                int n1 = 3, n2 = 3; a = pb_fitn(w.a, n1, maxw); b = pb_fitn(w.b, n2, maxw - 2 * (16 * n2 + 24));
                const int th = 16 * n1 + 8 + 16 * n2, ty0 = cy - th / 2; pb_text(c, cx - tw(a) * n1 / 2, ty0, a, n1, fg, bg);
                const int vy = ty0 + 16 * n1 + 8, th2 = 16 * n2; pb_text(c, cx - tw(b) * n2 / 2, vy, b, n2, fg, bg);
                pb_tri(c, X0 + 24, vy, th2, false, fg); pb_tri(c, X0 + cw - 24 - th2 / 2, vy, th2, true, fg); za0 = X0; za1 = X0 + 24 + th2 / 2 + FG; zb0 = X0 + cw - 24 - th2 / 2 - FG; zb1 = X0 + cw;
            }
        } else if (!w.b.empty()) {   /* 이름 + 작은 둘째 줄 */
            int nm = rh >= 80 ? 3 : (rh >= 60 ? 2 : 1), ns = nm == 3 ? 2 : 1; const std::string a = pb_fitn(w.a, nm, maxw), b = pb_fitn(w.b, ns, maxw);
            const int th = 16 * nm + 8 + 16 * ns, ty0 = cy - th / 2;
            pb_text(c, cx - tw(a) * nm / 2, ty0, a, nm, fg, bg); pb_text(c, cx - tw(b) * ns / 2, ty0 + 16 * nm + 8, b, ns, on ? K : (w.br ? WH : GY), bg);
        } else {
            int nm = rh >= 80 ? 3 : (rh >= 60 ? 2 : 1); const std::string a = pb_fitn(w.a, nm, maxw);
            pb_text(c, cx - tw(a) * nm / 2, cy - 8 * nm, a, nm, fg, bg);
        }
        if (touch && w.hit >= 0) { Ui::Hit ht = { (int)floorf((float)(X0 - RX) / c.k), (int)floorf((float)Y0 * 400.0f / (float)PHr), (int)ceilf((float)cw / c.k), (int)ceilf((float)rh * 400.0f / (float)PHr), w.hit, sel }; if (zb1 > 0) { ht.la0 = (int)((float)(za0 - RX) / c.k); ht.la1 = (int)((float)(za1 - RX) / c.k); ht.ra0 = (int)((float)(zb0 - RX) / c.k); ht.ra1 = (int)ceilf((float)(zb1 - RX) / c.k); } U.hits.push_back(ht); }
    }
    for (size_t i = 0; i < fl.size(); i++) pb_text(c, RX + mg + 12, PHr - mg - footH + 10 + (int)i * 36, fl[i], 2, GY, NOBG);
}
static bool pb_on(const Canvas & c, bool in_game) { return in_game && c.xf() && g_ui_panel_fn && g_ui_panel_fn(); }   /* 게임 중 + 아래 화면 패널 */
inline void Ui::d_cap_panel(Canvas & c, bool isconf) {   /* 설정 목록·값을 한 번 받아 큰 칸 틀로 */
    static std::vector<uint32_t> sb_; sb_.assign((size_t)640 * 400, 0u); Canvas sc = { sb_.data(), 640, 400 };
    PBCap cap; cap.on = true; g_pbcap = &cap; ov::g_chit.clear(); hits.clear();
    if (isconf) d_conf(sc); else d_screen(sc);
    g_pbcap = NULL; ov::g_chit.clear(); hits.clear();
    std::vector<PBRow> r;
    for (size_t q = 0; q < cap.names.size(); q++) {
        PBRow w; w.a = cap.names[q]; w.hit = (int)q + cap.base; const int y = cap.ys[q]; const std::map<int, std::string> * mm[2] = { &cap.val, &cap.tv };
        for (int m = 0; m < 2 && !w.tri; m++) for (std::map<int, std::string>::const_iterator it = mm[m]->begin(); it != mm[m]->end(); ++it) if (std::abs(it->first - y) <= 3) { w.b = it->second; if (w.b.size() > 4 && w.b.compare(0, 2, "< ") == 0 && w.b.compare(w.b.size() - 2, 2, " >") == 0) w.b = w.b.substr(2, w.b.size() - 4);   /* v076zi #4096-3: 칸 틀이 이미 ◀ ▶ 를 그린다 — 「< 값 >」 겹괄호 제거 */ w.tri = true; break; }
        for (std::map<int, double>::const_iterator bt = cap.bar.begin(); bt != cap.bar.end(); ++bt) if (std::abs(bt->first - y) <= 3) { w.bar = bt->second; w.tri = true; for (std::map<int, std::string>::const_iterator nt = cap.num.begin(); nt != cap.num.end(); ++nt) if (std::abs(nt->first - bt->first) <= 3) { w.b = nt->second; break; } break; }
        r.push_back(w);
    }
    std::vector<std::string> head; if (!cap.title.empty()) head.push_back(cap.title);
    { static int pbtop_ = 0; const int lt_ = lst_top; lst_top = pbtop_; pb_draw(*this, c, r, cap.isel >= 0 ? cap.isel + cap.base : -1, head, std::vector<std::string>()); pbtop_ = lst_top; lst_top = lt_; }   /* v076zt: 번호는 목록 전체 기준(top 포함), 칸 틀 자체 스크롤은 d_conf 의 lst_top 과 따로 둔다 */
}
static int g_rdpg = 0;   /* v076zn: 읽기 화면(조작 안내·정보) 쪽 번호 — 위·아래 키로 넘김 */
static void pb_read(Ui & U, Canvas & c, const std::string & title, const std::vector<std::pair<std::string, uint32_t> > & src, const std::string & foot) {   /* 읽기 화면 새 틀: 글씨 n=2(줄 높이 40px), 줄이 많으면 쪽 넘김 */
    g_pause_full = true; const int PHr = c.PH() > 200 ? c.PH() : 400, RX = c.ox, RW = (int)(640.0f * c.k), mg = 8, RY = 130, lh = 40;
    { int n = 3; const std::string s = pb_fitn(title, n, RW - 150 - mg); pb_text(c, RX + 130, 22, s, n, CY, NOBG); }
    std::vector<std::pair<std::string, uint32_t> > L;
    for (size_t i = 0; i < src.size(); i++) { if (src[i].first.empty()) continue; const std::vector<std::string> w = Ui::wrap_words(src[i].first, (RW - 2 * mg - 32) / 2); for (size_t j = 0; j < w.size(); j++) L.push_back(std::make_pair(w[j], src[i].second)); }
    const int footH = foot.empty() ? 0 : 52, per = std::max(1, (PHr - RY - mg - footH) / lh), np = (int)((L.size() + per - 1) / per);
    if (g_rdpg < 0) g_rdpg = 0; if (g_rdpg > np - 1) g_rdpg = std::max(0, np - 1);
    for (int i = 0; i < per; i++) { const size_t q = (size_t)g_rdpg * per + i; if (q >= L.size()) break; pb_text(c, RX + mg + 16, RY + i * lh, L[q].first, 2, L[q].second, NOBG); }
    if (np > 1) { if (g_rdpg > 0) pb_tri(c, RX + RW - 120, 30, 36, false, WH); if (g_rdpg < np - 1) pb_tri(c, RX + RW - 60, 30, 36, true, WH); }
    if (!foot.empty()) { char b[24]; snprintf(b, sizeof b, " %d/%d", g_rdpg + 1, np); pb_text(c, RX + mg + 16, PHr - mg - 40, foot + (np > 1 ? std::string(b) : std::string()), 2, GY, NOBG); }
}
