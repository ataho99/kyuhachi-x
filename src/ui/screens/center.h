#pragma once
/* screens/center.h -- K-092c: 플랫(가운데) 목업 규격. menuflat==2 일 때만 사용.
 * 640x400 기준: 머리줄(제목 왼쪽·버전 오른쪽 초록), 목록 가운데 한 덩어리
 * (이름 x~176 왼쪽 정렬, 값 x~452 중심), 줄높이 34, 선택줄 ▶(x~150)+노랑+‹ 값 ›,
 * 비선택 이름 0xD0D0D0·값 0x909090, 오른쪽 칸 없음, 설명 y~330 주황·안내 y~384.
 * 이름 잘림 0: 이름폭을 값열 앞까지 넓게 + 넘치면 덩어리 시작 x를 왼쪽으로.
 * 그리기=hit: 여기서 push하는 hits가 터치 판정의 전부(g_chit는 가운데서 쓰지 않음). */
#include "ui/kh_draw.h"
#include <string>
#include <vector>

namespace center092c {
using ov::Canvas;
using ov::text; using ov::tw; using ov::fit; using ov::fit_tail;
using ov::YL; using ov::WH; using ov::CY; using ov::GY; using ov::OR; using ov::GR; using ov::K; using ov::NOBG;

static const uint32_t CN_NAME = 0xD0D0D0u;
static const uint32_t CN_VAL = 0x909090u;
static const int CN_NX0 = 176;
static const int CN_VC = 452;
static const int CN_LH = 34;
static const int CN_Y0 = 56;
static const int CN_DESC_Y = 330;
static const int CN_NX_MIN = 40;
static const int CN_GAP = 12;

/* 한 줄 가운데 글(배경 없음, 빈 곳 전용) */
inline void ctext(Canvas & c, const std::string & s, int y, uint32_t fg) {
    if (s.empty()) return;
    std::string t = fit(s, 560);
    int x = 320 - tw(t) / 2;
    text(c, x, y, t, fg, NOBG);
}
/* 설명 한 줄: 아래 가운데 주황 + 뒤에 어두운 띠(테두리 없음) */
inline void cdesc(Canvas & c, const std::string & s, int y) {
    if (s.empty()) return;
    if (tw(s) > 560) ov::g_center_ellipsis++;
    std::string t = fit(s, 560);
    int x = 320 - tw(t) / 2;
    c.rect(x - 8, y - 2, tw(t) + 16, 20, K);
    text(c, x, y, t, OR, K);
}
/* 토스트/알림 한 줄: 가운데 + 어두운 띠(플랫 겹침 방지, 테두리 없음) */
inline void ctoast(Canvas & c, const std::string & s, int y, uint32_t fg) {
    if (s.empty()) return;
    if (tw(s) > 560) ov::g_center_ellipsis++;
    std::string t = fit(s, 560);
    int x = 320 - tw(t) / 2;
    c.rect(x - 8, y - 2, tw(t) + 16, 20, K);
    text(c, x, y, t, fg, K);
}
/* 조작 안내: 맨 아래 가운데 짧게 */
inline void chelp(Canvas & c, const std::string & s) {
    std::string t = fit(s, 560);
    int x = 320 - tw(t) / 2;
    c.rect(0, c.h - 16, c.w, 16, K);
    text(c, x, c.h - 16, t, YL, K);
}
/* 머리줄: 제목 왼쪽·버전 오른쪽(초록) */
inline void ctitle(Canvas & c, const std::string & title, const std::string & ver) {
    text(c, 16, 0, title, WH, NOBG);
    if (!ver.empty()) { int w = tw(ver); text(c, 640 - w - 16, 0, ver, GR, NOBG); }
}
/* 값 한 개를 값 중심(452)에: "‹ 값 ›" */
inline void cval(Canvas & c, const std::string & v, int y, bool sel) {
    std::string w = std::string("\xE2\x80\xB9 ") + v + std::string(" \xE2\x80\xBA");
    int x = CN_VC - tw(w) / 2;
    text(c, x, y, w, sel ? YL : CN_VAL, NOBG);
}
inline void cval_raw(Canvas & c, const std::string & w, int y, bool sel) {
    int x = CN_VC - tw(w) / 2;
    text(c, x, y, w, sel ? YL : CN_VAL, NOBG);
}
/* 이름 열 시작 x: 값과 겹치지 않게 왼쪽으로. names/valw는 같은 순서. */
inline int cnx(const std::vector<std::string> & names, const std::vector<std::string> & wrapped) {
    int nx = CN_NX0;
    for (size_t i = 0; i < names.size() && i < wrapped.size(); i++) {
        int vw = tw(wrapped[i]);
        int vleft = CN_VC - vw / 2;
        int need = vleft - CN_GAP - tw(names[i]);
        if (need < nx) nx = need;
    }
    if (nx < CN_NX_MIN) nx = CN_NX_MIN;
    return nx;
}

}  // namespace center092c
namespace center092b = center092c;
