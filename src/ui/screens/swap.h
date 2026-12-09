#pragma once
#include "ui/screens/center.h"
/* screens/swap.h -- S8a: S_SWAP screen. Code moved unchanged from kh_ui.h (members of struct Ui, defined out of line). */
inline void Ui::d_swap(Canvas & c) {
    if (pb_on(c, in_game)) {   /* v076zg: 아래 화면 공통 큰 칸 틀 */
        const UiGame * g_ = game(); std::vector<PBRow> r;
        if (!g_ || g_->fds.empty()) { PBRow w; w.a = phr_("pb_nodisk"); w.dim = true; w.hit = -1; r.push_back(w); }
        else for (int d = 0; d < 2; d++) { PBRow w; w.a = std::string(d ? "B " : "A ") + phr_("pb_drive"); w.b = g_->cur_fd[d].empty() ? std::string(phr_("(비어 있음)")) : fit_tail(kh_disp(g_->cur_fd[d]), 400); w.hit = d; r.push_back(w); }
        std::vector<std::string> hd; hd.push_back(phr_("pg_swap"));
        pb_draw(*this, c, r, swapdrv, hd, std::vector<std::string>()); return;
    }
    const UiGame * gm = game();
    if (center_on(c)) {   /* K-092b: 디스크 목록도 가운데 한 열 */
        if (!gm || gm->fds.empty()) { center092b::ctext(c, phr_("교체할 디스크가 없습니다."), 150, GY); center092b::chelp(c, T("×:돌아가기")); return; }
        std::vector<std::string> a = { phr_("A 드라이브  ") + (gm->cur_fd[0].empty() ? std::string(phr_("(비어 있음)")) : fit_tail(kh_disp(gm->cur_fd[0]), 300)), phr_("B 드라이브  ") + (gm->cur_fd[1].empty() ? std::string(phr_("(비어 있음)")) : fit_tail(kh_disp(gm->cur_fd[1]), 300)) };
        const int X = 140, W = 360;
        for (size_t i = 0; i < a.size(); i++) {
            int yy = 120 + (int)i * 30;
            { Hit ht = { X - 6, yy - 3, W, 22, (int)i, swapdrv }; hits.push_back(ht); }
            bool sl = (int)i == swapdrv;
            if (sl) text(c, X - 16, yy, "\xE2\x96\xB6", YL, NOBG);
            c.clip(X, yy - 3, W - 12, 22);
            if (sl) text(c, X, yy, a[i], YL, NOBG);
            else text(c, X, yy, fit(a[i], W - 12), center092b::CN_NAME, NOBG);
            c.unclip();
        }
        center092c::cdesc(c, phr_("바꿀 드라이브를 고릅니다."), center092c::CN_DESC_Y);
        center092b::chelp(c, T("↑↓:선택  ○:결정"));
        return;
    }
    c.rect(120, 16, 400, 336, K); rbox(c, 128, 24, 384, 320, WH, phr_("디스크 교체"));
    if (!gm || gm->fds.empty()) { text(c, 160, 60, phr_("교체할 디스크가 없습니다."), GY, K); helpline(c, phr_("×:돌아가기")); return; }
    std::vector<std::string> a = { phr_("A 드라이브  ") + (gm->cur_fd[0].empty() ? std::string(phr_("(비어 있음)")) : fit_tail(kh_disp(gm->cur_fd[0]), 190)), phr_("B 드라이브  ") + (gm->cur_fd[1].empty() ? std::string(phr_("(비어 있음)")) : fit_tail(kh_disp(gm->cur_fd[1]), 190)) };
    items(c, 160, 48, 330, a, swapdrv, 30);
    text(c, 160, 130, phr_("바꿀 드라이브를 고릅니다."), WH, K);
    helpline(c, phr_("↑↓:선택, ○:디스크 고르기, ×:돌아가기"));
}
inline void Ui::k_swap(UKey k, Act & a) {
    do {
            if (k == UK_OK) { if (game() && !game()->fds.empty()) { swapsel = 0; const UiGame * g = game(); for (size_t i = 0; i < g->fds.size(); i++) if (g->fds[i] == g->cur_fd[swapdrv]) swapsel = (int)i; go(S_SWAPI, 0); } }
            else if (k == UK_CANCEL) go(S_GAME, 4);   /* K-060b #15: GAME 행 +1 */
            break;
    } while (0);
}
