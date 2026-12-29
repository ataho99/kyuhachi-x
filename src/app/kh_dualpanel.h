/* app/kh_dualpanel.h -- v076b: 듀얼스크린 기기의 아래 화면 조작판.
 * Java KhDual(Presentation+SurfaceView) 이 Surface 와 터치를 JNI 로 넘긴다. gl 스레드가 같은 EGL 컨텍스트로 두 번째 EGLSurface 에 조작판을 그린다.
 * 터치는 메인 스레드(GFX_Events)에서 기존 입력 경로로 보낸다: 키 = kbov::key_down/up, 트랙패드 = gh_tpad_finger, L/R = gh_ctl_fire, 메뉴·저장·불러오기·속도 = gh_ov_act.
 * 해상도 고정 없음: 모든 크기는 표면 크기(W,H)와 밀도(dens)에서 비율로 계산. 이미지 파일 없음(소프트웨어 그리기).
 * 윗 메뉴 스타일: 검정 바탕 · 흰 2px 테두리 · 청록 글자 · 눌림 = 반전. */
#pragma once
#include "input/kh_padconst.h"   /* K-060b #14: L/R·트랙패드·strip 길게 상수 공유 */
#include <mutex>
#include <vector>
#include <string>
#include <cstring>
#include <cstdlib>
#if defined(__ANDROID__)
#include <jni.h>
#include <dlfcn.h>
static void gh_touch_key(SDL_Keycode k);   /* ui_env.h */
static void gh_touch_feed(const SDL_Event & e);
#endif   /* v076p: 메뉴 직접 터치 */

namespace kd {
typedef void * Ptr;
struct Rect { int x = 0, y = 0, w = 0, h = 0; bool has(int px, int py) const { return px >= x && px < x + w && py >= y && py < y + h; } };
struct Touch { int act; int pid; float x, y; int vw, vh; };
enum { NSTRIP = 6 };   /* K-095: 윗줄 6칸 중 4번을 디스크에서 배치로 — 동작은 place_act 그대로 */
static const char * const k_strip[NSTRIP] = { "ts_menu", "ts_save", "ts_load", "ts_speed", "ts_place", "ts_updown" };   /* K-095: [4]=배치(strip_act→place). M3-6: 전부 번역 키로 통일 */
/* 메뉴 저장 불러오기 속도 디스크 볼륨▲ 볼륨▼ 치트 배치 위아래 -- v076k: 전부 연결(디스크·치트 = 메뉴를 그 화면으로 열기, 볼륨 = BGM·효과음·음성 함께 ±1, 배치 = 키보드 있음/없음) */
static const bool k_wired[NSTRIP] = { true, true, true, true, true, true };
static const bool kC_twopage = false;   /* K-097: C 두 판 스위치. false=초창기 풀배열(제네릭 전키 격자, 위)+트랙패드·L/R(아래). true=K-095 두 판으로 복귀(코드 삭제 없음). 저장된 g_cpage 값은 그대로 둔다 */

struct Lay {
    int W = 0, H = 0; float d = 2.625f; int m = 0, g = 0; bool collapsed = false;
    Rect strip[NSTRIP], kb, pad, bL, bR, tabK, tabP; int rh = 0;
    bool big = false; int nbig = 0; Rect bigk[24]; int bigi[24] = {};   /* v076za B1: 큰 키 격자 */
    int ssc = 1;   /* v076zc: 윗줄 버튼 공통 글자 배율(모든 버튼 같은 크기) */
    int nk0 = 0; Rect k0r[128]; int k0i[128] = {};   /* v076zq #4102-27: 새 키 배치 — 놓인 키만 칸 좌표를 가짐 / K-091: C 풀배열 106칸이라 64→128 */
    bool hasPlace = false; Rect placeR = {};   /* K-091: 세트 교체(배치) 버튼 — 배열 안 한 칸, 띠에 없음 */
};
static const char * strip_name(int i) {
    return k_strip[i]; }   /* K-097: C 6번째 칸도 「위아래」(ts_updown). K-095 판전환(ts_c_prev/ts_c_next)은 kC_twopage 와 함께 꺼 둠 */   /* v076ze #4059: ja 윗줄 4글자 라벨(メニュー·ディスク)이 배율을 깎던 것 — 윗줄 전용 짧은 이름 */   /* K-095: 띠 6개([4]=배치). K-060b 당시 7개 시절 sw 를 6칸으로 계산해 「위아래」가 화면 밖으로 나갔음 — 아래 padmode0 분기 참조 */
static Rect keyrect(const Lay & L, int i);   /* K-097: 전방 선언(아래 정의). C 직접 배치에서 제네릭 격자식을 빌려 쓴다 */
/* 비율 배치 규칙: 윗줄 6버튼 / 키보드 / 아래에 트랙패드 + L·R. 아래 자리가 90dp 보다 작으면 [키보드|패드] 탭으로 접는다 */
/* K-139: 배치 B·C 의 윗줄도 A 와 같은 크기(1240x1080 기준 y8~96 6칸)와 같은 글씨 배율 */
static void k139_strip(Lay & L, int W, int H) {
    const float fx = (float)W / 1240.0f, fy = (float)H / 1080.0f;
    const int sx0 = (int)(8 * fx + 0.5f), sg = (int)(4 * fx + 0.5f), sw = (W - 2 * sx0 - 5 * sg) / 6, sy = (int)(8 * fy + 0.5f), sh2 = (int)(88 * fy + 0.5f);
    for (int i = 0; i < NSTRIP; i++) L.strip[i] = { sx0 + i * (sw + sg), sy, sw, sh2 };
    int twmax = 8; for (int i = 0; i < NSTRIP; i++) { const int t = ov::tw(phr_(strip_name(i))) + 2; if (t > twmax) twmax = t; }
    int sc = (int)((float)(sh2 - 8) * 0.66f / 16.0f); if (sc < 1) sc = 1; if (sc > 5) sc = 5; const int pad = (int)(2.0f * L.d);
    for (; sc > 1; sc--) { if ((long)twmax * sc + 2 * pad <= sw) break; }
    L.ssc = sc;
}
/* K-139: 배치 C 의 좁은 칸 4개만 줄임 표기 (나머지는 K-098 그대로 전체 이름) */
static const char * k139_c_label(const char * s) {
    return !strcmp(s, "STOP") ? "STP" : !strcmp(s, "COPY") ? "CPY" : !strcmp(s, "CTRL") ? "CTL" : !strcmp(s, "CAPS") ? "CAP" : s;
}
static void calc_layout(Lay & L, int W, int H, float d) {
    L.W = W; L.H = H; L.d = d > 0.5f ? d : 2.625f; L.big = false; L.nbig = 0; L.nk0 = 0; L.hasPlace = false; L.placeR = {};   /* v076zc #4027 A: 이전 계산의 큰 키가 패드 모드에 남던 버그(Lay 를 다시 쓰므로 매번 비움) */
    L.m = (int)fmaxf(6.0f * L.d, 0.013f * W); L.g = (int)fmaxf(3.0f * L.d, 0.0065f * W);
    if (kh_burn_enabled()) L.m += 4;   /* K-367: 미세이동 ±4에서도 가장자리 글쇠가 잘리지 않게 바깥 여백 확보 */
    int sh = (int)fmaxf(32.0f * L.d, 0.074f * H); int bw = W - 2 * L.m - (NSTRIP - 1) * L.g; if (bw < 7) bw = 7;
    {   /* v076zc #4027-2: 윗줄 글씨 = 전부 같은 배율. 버튼 폭은 글자 길이에 비례해 나눈다(글씨는 줄이지 않고 폭을 배분) */
        int tws[NSTRIP]; for (int i = 0; i < NSTRIP; i++) { tws[i] = ov::tw(phr_(strip_name(i))) + 2; if (tws[i] < 8) tws[i] = 8; }
        int sc = (int)((float)(sh - 8) * 0.66f / 16.0f); if (sc < 1) sc = 1; if (sc > 5) sc = 5; const int pad = (int)(2.0f * L.d);   /* v076zq #4102-27 4: 윗줄 글씨 키움(칸 높이의 66%, 좌우 여백 2dp) */
        int twmax = 8; for (int i = 0; i < NSTRIP; i++) if (tws[i] > twmax) twmax = tws[i];   /* v076zd #4048-3: 9칸 전부 같은 폭, 글씨는 가장 긴 라벨이 칸에 들어가는 한 크기 */
        for (; sc > 1; sc--) { if ((long)twmax * sc + 2 * pad <= bw / NSTRIP) break; }
        L.ssc = sc; long sumw = 0; int wi[NSTRIP]; for (int i = 0; i < NSTRIP; i++) { wi[i] = 100; sumw += wi[i]; }
        int x = L.m; for (int i = 0; i < NSTRIP; i++) {
            int w = (int)((long long)wi[i] * bw / (sumw > 0 ? sumw : 1)); if (i == NSTRIP - 1) w = W - L.m - x; if (w < 4) w = 4;
            L.strip[i].x = x; L.strip[i].y = L.m; L.strip[i].h = sh; L.strip[i].w = w; x += w + L.g; }
    }
    const float u = (float)(W - 2 * L.m) / 25.5f; const int top = L.m + sh + L.g;
    int rh = (int)fminf(0.489f * H / 6.0f, 1.5f * u); if (rh < 8) rh = 8;
    int below = H - L.m - (top + 6 * rh) - L.g; const int padMin = (int)(90.0f * L.d);
    L.collapsed = below < padMin; int kby = top; int ph_y = 0, ph_h = 0;
    if (L.collapsed) {
        const int th = (int)(32.0f * L.d); const int tw = (W - 2 * L.m - L.g) / 2;
        L.tabK = { L.m, top, tw, th }; L.tabP = { L.m + tw + L.g, top, W - L.m - (L.m + tw + L.g), th };
        kby = top + th + L.g; int avail = H - L.m - kby; rh = (int)fminf((float)avail / 6.0f, 1.7f * u); if (rh < 8) rh = 8;
        ph_y = kby; ph_h = H - L.m - kby;
    } else { L.tabK = {}; L.tabP = {}; ph_y = top + 6 * rh + L.g; ph_h = H - L.m - ph_y; }
    L.rh = rh; L.kb = { L.m, kby, W - 2 * L.m, 6 * rh };
    int pw = (int)(0.679f * (W - 2 * L.m)); if (pw > W - 2 * L.m - 2 * (int)(24 * L.d)) pw = W - 2 * L.m - 2 * (int)(24 * L.d);
    L.pad = { L.m, ph_y, pw, ph_h > 0 ? ph_h : 0 };
    int rx = L.m + pw + L.g, rw = W - L.m - rx, hh = (ph_h - L.g) / 2; if (hh < 0) hh = 0;
    L.bL = { rx, ph_y, rw, hh }; L.bR = { rx, ph_y + hh + L.g, rw, hh };
    if (kbov::g_padlayout) { const int fw = W - 2 * L.m; L.pad = Rect{}; L.bL = { L.m, ph_y, fw, hh }; L.bR = { L.m, ph_y + hh + L.g, fw, hh }; }   /* v076e: 트랙패드 없음 → 트랙패드 자리 비우고 L·R 폭 전체 */
    if (kbov::g_padmode == 1 && kbov::g_kbswap == 0) {   /* v076k 배치2: 키보드 없음 — 트랙패드가 위, L·R 이 그 아래 (K-025: kbswap=1 은 새 배치 — 아래 별도 분기) */
        L.collapsed = false; L.tabK = {}; L.tabP = {}; L.kb = Rect{};
        const int fw = W - 2 * L.m; const int avail = H - L.m - top; int bh = (int)fmaxf(0.28f * (float)avail, (float)padconst::LR_W * L.d); if (bh > avail / 2) bh = avail / 2; if (bh < 0) bh = 0;   /* K-060b #14: L/R 버튼 최소 높이 = 공유 LR_W(상단 OVBTN L/R 칸과 같은 상수) */
        const int pht = avail - bh - L.g; L.pad = { L.m, top, fw, pht > 0 ? pht : 0 };
        const int hw = (fw - L.g) / 2; L.bL = { L.m, top + (pht > 0 ? pht : 0) + L.g, hw, bh }; L.bR = { L.m + hw + L.g, L.bL.y, fw - hw - L.g, bh };
        {   /* K-095: 키 없는 배치도 윗줄 배치로 순환 — 배열안 배치 없음 */ }
    }
    if (kbov::g_padmode == 1 && kbov::g_kbswap == 1) {   /* K-025 새 배치: 트랙패드+L·R 위, 키 2줄(ESC~A, S~▶) 아래. 맨 윗줄 메뉴 막대는 기본 틀 그대로. 그리기(draw_panel)·터치(on_touch)가 같은 L.k0r/L.pad 좌표를 씀 */
        k139_strip(L, W, H);
        const float fx = (float)W / 1240.0f, fy = (float)H / 1080.0f;
        auto X = [&](float v) { return (int)(v * fx + 0.5f); }; auto Y = [&](float v) { return (int)(v * fy + 0.5f); };
        L.collapsed = false; L.tabK = {}; L.tabP = {}; L.big = false; L.nbig = 0; L.nk0 = 0; L.kb = Rect{}; L.hasPlace = false; L.placeR = {};
        auto place = [&](int idx, float x, float y, float w, float h) { if (idx < 0 || L.nk0 >= 128) return; const int x0 = X(x), x1 = X(x + w), y0 = Y(y), y1 = Y(y + h); L.k0i[L.nk0] = idx; L.k0r[L.nk0] = { x0, y0, x1 - x0, y1 - y0 }; L.nk0++; };
        const bool BSW = (kbov::g_kset == 1 && kbov::g_kswap[1] != 0);   /* K-039 B 스왑ON = 키 2줄 위·트랙패드+L·R 아래로 뒤집기 */
        const float ky = BSW ? 110.0f : 644.0f, py = BSW ? 544.0f : 110.0f;   /* K-182: 슨상이 편집기에서 짠 B 배치(키 세 줄, 오른쪽 역T). 기본 = 패드 위·키 아래, 위아래 = 편집기에서 본 모양 */
        struct KP { const char * lb; short x, row, w; };   /* x·w = 1240 기준, row 0~2 (줄 간격 144, 높이 134) */
        static const KP kp[] = {
            { "ESC", 10, 0, 146 }, { "CTRL", 163, 0, 146 }, { "SHIFT", 316, 0, 146 }, { "STOP", 469, 0, 146 }, { "COPY", 620, 0, 146 }, { "1", 775, 0, 146 }, { "2", 928, 0, 146 }, { "3", 1081, 0, 146 },
            { "A", 10, 1, 146 }, { "S", 163, 1, 146 }, { "D", 316, 1, 146 }, { "RET", 469, 1, 299 }, { "UP", 928, 1, 146 },
            { "Z", 10, 2, 146 }, { "X", 163, 2, 146 }, { "C", 316, 2, 146 }, { "SPACE", 469, 2, 299 }, { "LT", 775, 2, 146 }, { "DN", 928, 2, 146 }, { "RT", 1081, 2, 146 } };
        for (size_t i = 0; i < sizeof(kp) / sizeof(kp[0]); i++) place(kbov::find_label(kp[i].lb), (float)kp[i].x, ky + 144.0f * (float)kp[i].row, (float)kp[i].w, 134.0f);
        auto box = [&](Rect & r, float x, float y, float w, float h) { const int x0 = X(x), x1 = X(x + w), y0 = Y(y), y1 = Y(y + h); r = { x0, y0, x1 - x0, y1 - y0 }; };
        box(L.pad, 10.0f, py, 818.0f, 522.0f); box(L.bL, 840.0f, py, 390.0f, 255.0f); box(L.bR, 840.0f, py + 267.0f, 390.0f, 255.0f);   /* (0,1)A 와 같은 위칸: 트랙패드+L·R 위, 키는 y620~1028 (K-039 B 스왑ON이면 상하 반전) */
        if (kbov::g_padlayout) { L.pad = Rect{}; box(L.bL, 10.0f, py, 604.0f, 522.0f); box(L.bR, 626.0f, py, 604.0f, 522.0f); }   /* v076e: 트랙패드 없음 → L·R 폭 전체 */
        { static int ln_ = -1; const int sig = L.nk0 * 2 + (BSW ? 1 : 0); if (ln_ != sig) { ln_ = sig; gh_log("KD layK025 pad-top+2keys nk0=%d K039Bflip=%d", L.nk0, BSW ? 1 : 0); } }
    }
    if (kbov::g_padmode == 2) {   /* v076za 배치3 큰 키: 위 = 큰 키 격자(키 최소 48dp·열 최대 10·간격 g), 아래 = 트랙패드·L·R 그대로 */
        /* K-181: 방향키 4개는 격자에서 빼서 오른쪽 아래 역T(▲ 위, ◀▼▶ 아래)로. 자리 = 세트 A·B와 같은 오른쪽(x792~1232). 터치 판정도 같은 bigk 표라 그림과 같이 옮겨감 */
        static const char * const bl3[] = { "ESC", "RET", "SPACE", "SHIFT", "CTRL", "Z", "X", "C", "V", "A", "S", "D", "1", "2", "3", "4" };
        const bool wasc = L.collapsed;   /* v076zb: 키보드 모드가 접힘(탭)이 아닐 때만 키보드 6줄 높이에 맞춘다 */
        L.collapsed = false; L.tabK = {}; L.tabP = {}; L.kb = Rect{}; L.big = true; L.nbig = 0;
        const int fw = W - 2 * L.m; const int kmin = (int)(48.0f * L.d);
        const float rbx = 792.0f, rbw = 440.0f;   /* 오른쪽 역T 자리(1240 기준, A·B와 같음) */
        const int rix = L.m + (int)((W - 2 * L.m) * rbx / 1240.0f), riw = (int)((W - 2 * L.m) * rbw / 1240.0f);
        const int glw = rix - L.g - L.m;   /* 왼쪽 격자 폭 */
        int cols = (glw + L.g) / (kmin + L.g); if (cols > 10) cols = 10; if (cols < 1) cols = 1;
        const int kw = (glw - (cols - 1) * L.g) / cols;
        int ids[24]; int n = 0; for (size_t j = 0; j < sizeof(bl3) / sizeof(bl3[0]) && n < 24; j++) { const int ix = kbov::find_label(bl3[j]); if (ix >= 0) ids[n++] = ix; }
        int rows = (n + cols - 1) / cols; const int availTop = wasc ? H - L.m - top - padMin - L.g : 6 * L.rh;
        int maxr = (availTop + L.g) / (kmin + L.g); if (maxr < 1) maxr = 1;
        if (rows > maxr) { rows = maxr; if (rows * cols < n) n = rows * cols; }
        int kh = wasc ? kw : 100000; const int hfit = (availTop - (rows - 1) * L.g) / (rows > 0 ? rows : 1); if (kh > hfit) kh = hfit; if (kh < 8) kh = 8;
        for (int j = 0; j < n; j++) { const int r = j / cols, cc = j % cols; L.bigk[j] = { L.m + cc * (kw + L.g), top + r * (kh + L.g), kw, kh }; L.bigi[j] = ids[j]; }
        L.nbig = n;
        {   /* 오른쪽 아래 역T: 위줄 가운데 UP, 아랫줄 LT DN RT (같은 자리·같은 칸 크기) */
            const int aw = (riw - 2 * L.g) / 3, ah = (availTop - L.g) / 2;
            const int ax = rix + riw - (3 * aw + 2 * L.g), ay = top + availTop - (2 * ah + L.g);
            const int up = kbov::find_label("UP"), lt = kbov::find_label("LT"), dn = kbov::find_label("DN"), rt = kbov::find_label("RT");
            if (L.nbig + 4 <= 24 && aw > 0 && ah >= 8) {
                L.bigk[L.nbig] = { ax + aw + L.g, ay, aw, ah }; L.bigi[L.nbig] = up; L.nbig++;
                L.bigk[L.nbig] = { ax, ay + ah + L.g, aw, ah }; L.bigi[L.nbig] = lt; L.nbig++;
                L.bigk[L.nbig] = { ax + aw + L.g, ay + ah + L.g, aw, ah }; L.bigi[L.nbig] = dn; L.nbig++;
                L.bigk[L.nbig] = { ax + 2 * (aw + L.g), ay + ah + L.g, aw, ah }; L.bigi[L.nbig] = rt; L.nbig++;
            }
        }
        {   /* K-095: 큰 키 격자 배치칸 제거 — 남는 칸은 비움 */ }
        const int gb = wasc ? top + rows * kh + (rows - 1) * L.g : top + 6 * L.rh; const int py = gb + L.g; const int phh = H - L.m - py;
        int pw2 = (int)(0.679f * fw); if (pw2 > fw - 2 * (int)(24 * L.d)) pw2 = fw - 2 * (int)(24 * L.d);
        L.pad = { L.m, py, pw2, phh > 0 ? phh : 0 };
        const int rx2 = L.m + pw2 + L.g, rw2 = W - L.m - rx2, hh2 = ((phh > 0 ? phh : 0) - L.g) / 2; const int hq = hh2 < 0 ? 0 : hh2;
        L.bL = { rx2, py, rw2, hq }; L.bR = { rx2, py + hq + L.g, rw2, hq };
        if (kbov::g_padlayout) { L.pad = Rect{}; L.bL = { L.m, py, fw, hq }; L.bR = { L.m, py + hq + L.g, fw, hq }; }
    }
    if (kbov::g_padmode == 3) {   /* K-097: C = 초창기 풀배열(제네릭 전키 격자, 위) + 트랙패드·L/R(아래, 세트 A와 같은 경로). K-095 두 판 코드는 kC_twopage 로 꺼 둠(삭제 없음, 아래 if 안). 저장된 g_cpage 값은 건드리지 않는다. */
        k139_strip(L, W, H);
        L.collapsed = false; L.tabK = {}; L.tabP = {}; L.big = false; L.nbig = 0; L.nk0 = 0; L.kb = Rect{}; L.hasPlace = false; L.placeR = {};
        L.pad = Rect{}; L.bL = Rect{}; L.bR = Rect{};
        if (kC_twopage) {
        const float fx = (float)W / 1240.0f, fy = (float)H / 1080.0f;
        auto X = [&](float v) { return (int)(v * fx + 0.5f); }; auto Y = [&](float v) { return (int)(v * fy + 0.5f); };
        const bool SW = (kbov::g_kbswap != 0);   /* K-095: 저장된 스왑이 있어도 깨지지 않게 상하 반전으로만 반영 */
        const int page = kbov::g_cpage ? 1 : 0;
        const float yBase = 106.0f, ySpan = 966.0f;
        const float rowH = (page == 0) ? (ySpan / 8.0f) : (ySpan / 7.0f), keyH = rowH - 4.0f, q = 17.0f, kgap = 4.0f;
        auto put = [&](int idx, float x, float y, float w) {
            if (idx < 0 || L.nk0 >= 128) return;
            float yy = y;
            if (SW) yy = yBase + (yBase + ySpan - (y + keyH)) - yBase + yBase - yBase; /* 상하 반전: y' = 106+(1072-(y+keyH)) */
            if (SW) yy = yBase + ySpan - (y - yBase + keyH);
            const int x0 = X(x), x1 = X(x + w), y0 = Y(yy), y1 = Y(yy + keyH);
            L.k0i[L.nk0] = idx; L.k0r[L.nk0] = { x0, y0, x1 - x0, y1 - y0 }; L.nk0++;
        };
        auto brow = [&](float y0, const char * const * lb, const int * nth, const int * w4, int n) { float x = 8.0f; for (int i = 0; i < n; i++) { const float wpx = (float)w4[i] * q; put(kbov::find_label(lb[i], nth[i]), x, y0, wpx - kgap); x += wpx; } };
        auto rowY = [&](int r) { return yBase + rowH * (float)r; };
        if (page == 0) {
            static const char * const u1[] = { "ESC", "1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "-", "^", "\\", "BS" }; static const int u1n[] = { 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0 }; static const int u1w[] = { 6,4,4,4,4,4,4,4,4,4,4,4,4,4,8 };
            static const char * const u2[] = { "TAB", "Q", "W", "E", "R", "T", "Y", "U", "I", "O", "P", "@", "[", "RET" }; static const int u2n[] = { 0,0,0,0,0,0,0,0,0,0,0,0,0,0 }; static const int u2w[] = { 12,4,4,4,4,4,4,4,4,4,4,4,4,6 };
            static const char * const u3[] = { "CTRL", "CAPS", "A", "S", "D", "F", "G", "H", "J", "K", "L", ";", ":", "]" }; static const int u3n[] = { 0,0,0,0,0,0,0,0,0,0,0,0,0,0 }; static const int u3w[] = { 6,6,4,4,4,4,4,4,4,4,4,4,4,4 };
            static const char * const u4[] = { "SHIFT", "Z", "X", "C", "V", "B", "N", "M", ",", ".", "/", "_", "SHIFT" }; static const int u4n[] = { 0,0,0,0,0,0,0,0,0,0,0,0,1 }; static const int u4w[] = { 12,4,4,4,4,4,4,4,4,4,4,4,10 };
            brow(rowY(0), u1, u1n, u1w, 15); brow(rowY(1), u2, u2n, u2w, 14); brow(rowY(2), u3, u3n, u3w, 14); brow(rowY(3), u4, u4n, u4w, 13);
            {   /* R4 KNA 5키 */
                static const char * const kna[] = { "KANA", "GRPH", "NFER", "SPACE", "XFER" };
                static const int knan[] = { 0,0,0,0,0 }; static const int knaw[] = { 8,8,8,34,8 };
                brow(rowY(4), kna, knan, knaw, 5);
            }
            {   /* R5 STP 6키 */
                static const char * const stp[] = { "STOP", "COPY", "INS", "DEL", "HOME", "HELP" };
                static const int stpn[] = { 0,0,0,0,0,0 }; static const int stpw[] = { 6,6,6,6,6,6 };
                brow(rowY(5), stp, stpn, stpw, 6);
            }
            {   /* R6-R7: 역T. R6 UP 가운데, R7 LT DN RT (K-095: 오른쪽 아래 크게) */
                const float ay6 = rowY(6), ay7 = rowY(7);
                const float aw = 107.0f, ag = 4.0f;
                const float cx = 8.0f + 1224.0f - 3.0f * (aw + ag) / 2.0f - aw / 2.0f;   /* 오른쪽 아래: 3키 폭 + 간격의 가운데가 오른쪽에 */
                put(kbov::find_label("UP", 0), cx - aw / 2.0f, ay6, aw);
                put(kbov::find_label("LT", 0), cx - aw * 1.5f - ag, ay7, aw);
                put(kbov::find_label("DN", 0), cx - aw / 2.0f, ay7, aw);
                put(kbov::find_label("RT", 0), cx + aw / 2.0f + ag, ay7, aw);
            }
        } else {
            static const char * const f10[] = { "f1", "f2", "f3", "f4", "f5", "f6", "f7", "f8", "f9", "f10" }; static const int f10n[] = { 0,0,0,0,0,0,0,0,0,0 }; static const int f10w[] = { 6,6,6,6,6,6,6,6,6,6 };
            static const char * const vrow[] = { "v1", "v2", "v3", "v4", "v5", "RLUP", "RLDN", "HOME", "HELP", "ESC" }; static const int vrown[] = { 0,0,0,0,0,0,0,0,0,0 }; static const int vroww[] = { 4,4,4,4,4,6,6,6,6,6 };
            brow(rowY(0), f10, f10n, f10w, 10); brow(rowY(1), vrow, vrown, vroww, 10);
            {   /* R2-R6 왼쪽 텐키 4열 x 5행 + 오른쪽 큰 역T */
                const float nx0 = 8.0f;
                const float w4c = 4.0f * q - kgap;
                const float r2 = rowY(2), r3 = rowY(3), r4 = rowY(4), r5 = rowY(5), r6 = rowY(6);
                put(kbov::find_label("-", 1), nx0, r2, w4c); put(kbov::find_label("/", 1), nx0 + 4.0f * q, r2, w4c);
                put(kbov::find_label("*", 0), nx0 + 8.0f * q, r2, w4c); put(kbov::find_label("+", 0), nx0 + 12.0f * q, r2, w4c);
                put(kbov::find_label("7", 1), nx0, r3, w4c); put(kbov::find_label("8", 1), nx0 + 4.0f * q, r3, w4c);
                put(kbov::find_label("9", 1), nx0 + 8.0f * q, r3, w4c); put(kbov::find_label("=", 0), nx0 + 12.0f * q, r3, w4c);
                put(kbov::find_label("4", 1), nx0, r4, w4c); put(kbov::find_label("5", 1), nx0 + 4.0f * q, r4, w4c);
                put(kbov::find_label("6", 1), nx0 + 8.0f * q, r4, w4c);
                put(kbov::find_label("1", 1), nx0, r5, w4c); put(kbov::find_label("2", 1), nx0 + 4.0f * q, r5, w4c);
                put(kbov::find_label("3", 1), nx0 + 8.0f * q, r5, w4c);
                put(kbov::find_label("0", 1), nx0, r6, w4c); put(kbov::find_label(",", 1), nx0 + 4.0f * q, r6, w4c);
                put(kbov::find_label(".", 1), nx0 + 8.0f * q, r6, w4c); put(kbov::find_label("EN", 0), nx0 + 12.0f * q, r6, w4c);
            }
            {   /* 오른쪽 큰 역T: R2-R6 5행 높이 (1판 2행보다 크게). UP 위, LT DN RT 아래 */
                const float rx0 = 8.0f + 22.0f * q;
                const float rw = 1224.0f - 22.0f * q;
                const float aw2 = 160.0f, ag2 = 8.0f;
                const float cx2 = rx0 + rw / 2.0f;
                const float upY = rowY(2), dnY = rowY(4);
                const float upH = rowH * 2.0f - 4.0f, dnH = rowH * 2.0f - 4.0f;
                auto putH = [&](int idx, float x, float y, float w, float h) {
                    if (idx < 0 || L.nk0 >= 128) return;
                    float yy = y; if (SW) yy = yBase + ySpan - (y - yBase + h);
                    const int x0 = X(x), x1 = X(x + w), y0 = Y(yy), y1 = Y(yy + h);
                    L.k0i[L.nk0] = idx; L.k0r[L.nk0] = { x0, y0, x1 - x0, y1 - y0 }; L.nk0++;
                };
                putH(kbov::find_label("UP", 0), cx2 - aw2 / 2.0f, upY, aw2, upH);
                putH(kbov::find_label("LT", 0), cx2 - aw2 * 1.5f - ag2, dnY, aw2, dnH);
                putH(kbov::find_label("DN", 0), cx2 - aw2 / 2.0f, dnY, aw2, dnH);
                putH(kbov::find_label("RT", 0), cx2 + aw2 / 2.0f + ag2, dnY, aw2, dnH);
            }
        }
        L.rh = Y(yBase + rowH) - Y(yBase);
        } else {
            const float fx = (float)W / 1240.0f, fy = (float)H / 1080.0f;
            auto X = [&](float v) { return (int)(v * fx + 0.5f); }; auto Y = [&](float v) { return (int)(v * fy + 0.5f); };
            const bool SW = (kbov::g_kbswap != 0);   /* K-097: 위아래 스왑(세트 A와 같은 의미). 0=키 위·패드 아래, 1=패드 위·키 아래 */
            auto box = [&](Rect & r, float x, float y, float w, float h) { const int x0 = X(x), x1 = X(x + w), y0 = Y(y), y1 = Y(y + h); r = { x0, y0, x1 - x0, y1 - y0 }; };
            const float kbY = SW ? 608.0f : 106.0f, pdY = SW ? 106.0f : 576.0f;
            /* K-097: 초창기 풀배열을 직접 배치 — 제네릭 전키 격자(kbt::g_keys 전부, RET 2행 포함)를 윗단에 그대로 옮긴다.
             * keyrect 와 같은 식(격자 비례+v076ze 열 맞춤)으로 계산해 k0 표에 넣는다. 그리기·터치는 k0 표 경로(세트 A와 같은 코드). */
            Lay kb; kb.kb = { X(8.0f), Y(kbY), X(8.0f + 1224.0f) - X(8.0f), Y(kbY + 462.0f) - Y(kbY) };
            kb.rh = kb.kb.h / 6; if (kb.rh < 8) kb.rh = 8;
            for (int i = 0; i < kbt::g_nkeys && i < 160 && L.nk0 < 128; i++) {
                Rect r = keyrect(kb, i);
                if (r.w <= 0 || r.h <= 0) continue;
                L.k0i[L.nk0] = i; L.k0r[L.nk0] = r; L.nk0++;
            }
            L.kb = kb.kb; L.rh = kb.rh;
            box(L.pad, 8.0f, pdY, 820.0f, SW ? 494.0f : 496.0f);   /* 세트 A와 같은 칸(트랙패드·L·R 동작도 같은 경로) */
            box(L.bL, 838.0f, pdY, 394.0f, SW ? 242.0f : 244.0f); box(L.bR, 838.0f, pdY + 252.0f, 394.0f, SW ? 242.0f : 244.0f);
            if (kbov::g_padlayout) { L.pad = Rect{}; box(L.bL, 8.0f, pdY, 610.0f, 242.0f); box(L.bR, 622.0f, pdY, 610.0f, 242.0f); }   /* 트랙패드 없음 → L·R 폭 전체 */
            { static int ln_ = -1; const int sig = L.nk0 + L.kb.y + L.pad.y + (SW ? 100000 : 0); if (ln_ != sig) { ln_ = sig; gh_log("KD layK097C kb=(%d,%d %dx%d rh=%d) nk0=%d pad=(%d,%d %dx%d) SW=%d", L.kb.x, L.kb.y, L.kb.w, L.kb.h, L.rh, L.nk0, L.pad.x, L.pad.y, L.pad.w, L.pad.h, SW ? 1 : 0); } }
        }
    }
    if (kbov::g_padmode == 0) {   /* K-091 세트 A: 새 키 배치. 기준 1240x1080 을 아래 화면 크기에 비례해 늘림. kbswap 0 = 키 위·트랙패드 아래 1 = 트랙패드 위·키 아래. padlayout=1 이면 패드 숨기고 L·R 폭 전체(예전 generic 분기 대신 여기서 처리 — 띠 6개·배치칸 유지) */
        const float fx = (float)W / 1240.0f, fy = (float)H / 1080.0f;
        auto X = [&](float v) { return (int)(v * fx + 0.5f); }; auto Y = [&](float v) { return (int)(v * fy + 0.5f); };
        L.collapsed = false; L.tabK = {}; L.tabP = {}; L.big = false; L.nbig = 0; L.nk0 = 0; L.kb = Rect{}; L.hasPlace = false; L.placeR = {};
        /* K-091 #3 고치기 전 상태(작업본_K083): 윗줄 sw = (W-2*sx0-5*sg)/6 으로 6칸 계산인데 버튼이 7개라 7번째 「위아래」가 밖으로 나감. 1240x1080 기준 sx0=8 sg=4 sw=200, 7번째 x=8+6*204=1232 w=200 → 1232~1432로 화면(1240) 밖 192px. 지금은 띠 6개라 sw 6칸이 맞음 */
        const int sx0 = X(8), sg = X(4), sw = (W - 2 * sx0 - 5 * sg) / 6, sy = Y(8), sh2 = Y(88);   /* 윗줄 탭: y8~96, 6칸 */
        for (int i = 0; i < NSTRIP; i++) L.strip[i] = { sx0 + i * (sw + sg), sy, sw, sh2 };
        { int twmax = 8; for (int i = 0; i < NSTRIP; i++) { int t = ov::tw(phr_(strip_name(i))) + 2; if (t > twmax) twmax = t; }
          int sc = (int)((float)(sh2 - 8) * 0.66f / 16.0f); if (sc < 1) sc = 1; if (sc > 5) sc = 5; const int pad = (int)(2.0f * L.d);
          for (; sc > 1; sc--) { if ((long)twmax * sc + 2 * pad <= sw) break; } L.ssc = sc; }
        const bool A = kbov::g_kbswap != 0; const float ky0 = A ? 612.0f : 106.0f;
        auto place = [&](int idx, float x, float y, float w, float h) { if (idx < 0 || L.nk0 >= 128) return; const int x0 = X(x), x1 = X(x + w), y0 = Y(y), y1 = Y(y + h); L.k0i[L.nk0] = idx; L.k0r[L.nk0] = { x0, y0, x1 - x0, y1 - y0 }; L.nk0++; };
        auto row = [&](float x0, float wtot, int r, const char * const * lb, const int * wt, int n) { float sum = 0; for (int i = 0; i < n; i++) sum += (float)wt[i]; const float u = (wtot - 4.0f * (float)(n - 1)) / sum; float x = x0; for (int i = 0; i < n; i++) { const float w = u * (float)wt[i]; place(kbov::find_label(lb[i]), x, ky0 + 90.0f * (float)r, w, 86.0f); x += w + 4.0f; } };
        static const char * const l0[] = { "f1", "f2", "f3", "f4", "f5", "f6", "f7", "f8", "f9", "f10" }; static const int w0[] = { 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 };
        static const char * const l1[] = { "ESC", "1", "2", "3", "4", "STOP", "COPY" }; static const int w1[] = { 1, 1, 1, 1, 1, 1, 1 };
        static const char * const l2[] = { "CTRL", "A", "S", "D", "RET" }; static const int w2[] = { 1, 1, 1, 1, 1 };
        static const char * const l3[] = { "SHIFT", "Z", "X", "C", "V", "BS" }; static const int w3[] = { 1, 1, 1, 1, 1, 1 };
        static const char * const l4[] = { "KANA", "GRPH", "SPACE", "XFER" }; static const int w4[] = { 1, 1, 3, 1 };
        row(8.0f, 772.0f, 0, l0, w0, 10); row(8.0f, 772.0f, 1, l1, w1, 7); row(8.0f, 772.0f, 2, l2, w2, 5); row(8.0f, 772.0f, 3, l3, w3, 6); row(8.0f, 772.0f, 4, l4, w4, 4);   /* 왼쪽 묶음 x8~780: f1~f10 / ESC 1~4 STP CPY / CTL A S D RET / SFT Z X C V BS / KNA GRP SPC XFR */
        static const char * const r0[] = { "v1", "v2", "v3", "v4", "v5" }; static const int rw0[] = { 1, 1, 1, 1, 1 };
        static const char * const r1[] = { "RLUP", "RLDN", "HOME", "HELP" }; static const int rw1[] = { 1, 1, 1, 1 };
        static const char * const r4[] = { "INS", "DEL", "TAB", "EN" }; static const int rw4[] = { 1, 1, 1, 1 };
        row(792.0f, 440.0f, 0, r0, rw0, 5); row(792.0f, 440.0f, 1, r1, rw1, 4); row(792.0f, 440.0f, 2, r4, rw4, 4);   /* 오른쪽 묶음 x792~1232 · v076zs A(B2+중앙): INS DEL TAB EN 이 위로 */
        { const float aw = 107.0f, ag = 4.0f, ax0 = 792.0f + (440.0f - (3.0f * aw + 2.0f * ag)) / 2.0f, ay1 = ky0 + 90.0f * 3.0f, ay2 = ky0 + 90.0f * 4.0f;   /* v076zs: 방향키 4개 = 오른쪽 아래 영역(x792~1232 · 두 줄)의 가로·세로 중앙 (슨상 10:10) */
          place(kbov::find_label("UP"), ax0 + aw + ag, ay1, aw, 86.0f); place(kbov::find_label("LT"), ax0, ay2, aw, 86.0f); place(kbov::find_label("DN"), ax0 + aw + ag, ay2, aw, 86.0f); place(kbov::find_label("RT"), ax0 + 2.0f * (aw + ag), ay2, aw, 86.0f);
          {   /* K-095: A 배치칸 제거 — 빈칸으로 둠 */ } }
        auto box = [&](Rect & r, float x, float y, float w, float h) { const int x0 = X(x), x1 = X(x + w), y0 = Y(y), y1 = Y(y + h); r = { x0, y0, x1 - x0, y1 - y0 }; };
        if (!A) { box(L.pad, 8.0f, 576.0f, 820.0f, 496.0f); box(L.bL, 838.0f, 576.0f, 394.0f, 244.0f); box(L.bR, 838.0f, 828.0f, 394.0f, 244.0f); }
        else { box(L.pad, 8.0f, 106.0f, 820.0f, 494.0f); box(L.bL, 838.0f, 106.0f, 394.0f, 242.0f); box(L.bR, 838.0f, 358.0f, 394.0f, 242.0f); }
        if (kbov::g_padlayout) { L.pad = Rect{}; const float py = A ? 106.0f : 576.0f; box(L.bL, 8.0f, py, 610.0f, 242.0f); box(L.bR, 622.0f, py, 610.0f, 242.0f); }   /* K-091: 트랙패드 없음 → L·R 폭 전체(배치칸은 그대로) */
    }
}
static Rect keyrect(const Lay & L, int i) {
    if (L.nk0 > 0) { for (int j = 0; j < L.nk0; j++) if (L.k0i[j] == i) return L.k0r[j]; return Rect{}; }   /* v076zq: 새 배치 — 놓이지 않은 키는 빈 칸(그리지도 누르지도 않음) */
    const kbt::Key & k = kbt::g_keys[i]; Rect r; int x10 = k.x4 * 10, w10 = k.w4 * 10;
    if (kbov::g_padmode == 3 || kbov::g_padmode == 0) {   /* v076ze #4059·#4061: 구멍 없이 채움 + 열 맞춤. 윗줄 v1~v5 는 f10 바로 뒤(72)부터 오른쪽 끝(102)까지, INS~RLDN~HOME 은 67~86, 텐키 위 「-」「/」 는 4칸 폭, 아랫줄 ▲ 와 ◀▼▶ 도 67~86 */
        if (k.row == 0 && k.x4 >= 74) { const int q = (k.x4 - 74) / 4; x10 = 720 + 60 * q; w10 = 60; }
        else if (k.x4 == 67 && k.row >= 1 && k.row <= 3) { x10 = 670; w10 = 95; }
        else if (k.x4 == 73 && k.row >= 1 && k.row <= 3) { x10 = 765; w10 = 95; }
        else if (k.row == 1 && k.x4 == 86) { x10 = 860; w10 = 80; }
        else if (k.row == 1 && k.x4 == 90) { x10 = 940; w10 = 80; }
        else if (k.row == 4 && k.x4 == 73) { x10 = 733; w10 = 64; }   /* K-191: ▲ 는 ▼ 바로 위 같은 폭(ㅗ) */
        else if (k.row == 5 && k.x4 == 67) { x10 = 670; w10 = 63; }
        else if (k.row == 5 && k.x4 == 73) { x10 = 733; w10 = 64; }
        else if (k.row == 5 && k.x4 == 79) { x10 = 797; w10 = 63; }
    }
    const int G = kbt::KB_GRID_W4 * 10;
    int x0 = L.kb.x + (int)((long long)x10 * L.kb.w / G), x1 = L.kb.x + (int)((long long)(x10 + w10) * L.kb.w / G);
    r.x = x0 + 1; r.w = x1 - x0 - 2; r.y = L.kb.y + k.row * L.rh + 1; r.h = k.rows * L.rh - 2; return r;
}

/* ---- 공유 상태(JNI 스레드 · 메인 스레드 · gl 스레드) */
static std::mutex g_mx;
static void * g_nw = 0;            /* ANativeWindow* */
static int g_sw = 0, g_sh = 0; static float g_dens = 2.625f;
static bool g_nw_new = false;      /* 새 창 -> gl 스레드가 EGLSurface 만들기 */
static void * g_dpy = 0; static void * g_surf = 0; static void * g_cfg = 0;
static std::vector<Touch> g_q;
static volatile bool g_dirty = true; static unsigned g_last_post = 0;
static int g_tab = 0;                                   /* 접힘 모드: 0 키보드 1 패드 */
static int g_strip_dn = -1; static bool g_l_dn = false, g_r_dn = false, g_pad_dn = false;
static bool g_place_dn = false;   /* K-091: 배열 안 배치 버튼 눌림 표시 */
static bool g_touch_any = false;   /* K-367: 아래 화면 손가락이 닿아 있음 (미세이동 연기 판정) */

/* ---- dlopen 한 함수들 */
#if defined(__ANDROID__)
static void * (*p_fromSurface)(JNIEnv *, jobject) = 0; static void (*p_release)(void *) = 0;
typedef void * (*pf_gcd)(void); typedef unsigned (*pf_mk)(void *, void *, void *, void *); typedef void * (*pf_cws)(void *, void *, void *, const int *);
static struct EGLF {
    void * (*GetCurrentDisplay)(void); void * (*GetCurrentContext)(void); void * (*GetCurrentSurface)(int);
    unsigned (*QueryContext)(void *, void *, int, int *); unsigned (*ChooseConfig)(void *, const int *, void **, int, int *);
    void * (*CreateWindowSurface)(void *, void *, void *, const int *); unsigned (*DestroySurface)(void *, void *);
    unsigned (*MakeCurrent)(void *, void *, void *, void *); unsigned (*SwapBuffers)(void *, void *); unsigned (*SwapInterval)(void *, int); int (*GetError)(void);
    bool ok;
} E;
static bool load_dl(void) {
    static int tried = 0; if (tried) return E.ok; tried = 1; E.ok = false;
    void * la = dlopen("libandroid.so", RTLD_NOW); void * le = dlopen("libEGL.so", RTLD_NOW);
    if (!la || !le) { gh_log("KD dlopen fail android=%p egl=%p", la, le); return false; }
    p_fromSurface = (void * (*)(JNIEnv *, jobject))dlsym(la, "ANativeWindow_fromSurface"); p_release = (void (*)(void *))dlsym(la, "ANativeWindow_release");
#define LE_(m, n) E.m = (decltype(E.m))dlsym(le, n); if (!E.m) { gh_log("KD dlsym %s fail", n); return false; }
    LE_(GetCurrentDisplay, "eglGetCurrentDisplay"); LE_(GetCurrentContext, "eglGetCurrentContext"); LE_(GetCurrentSurface, "eglGetCurrentSurface");
    LE_(QueryContext, "eglQueryContext"); LE_(ChooseConfig, "eglChooseConfig"); LE_(CreateWindowSurface, "eglCreateWindowSurface"); LE_(DestroySurface, "eglDestroySurface");
    LE_(MakeCurrent, "eglMakeCurrent"); LE_(SwapBuffers, "eglSwapBuffers"); LE_(SwapInterval, "eglSwapInterval"); LE_(GetError, "eglGetError");
#undef LE_
    if (!p_fromSurface || !p_release) { gh_log("KD ANativeWindow dlsym fail"); return false; }
    E.ok = true; return true;
}

/* ---- JNI */
static void drop_surface_locked(void) {   /* g_mx 를 쥔 채로 */
    if (g_surf && g_dpy && E.ok) { E.DestroySurface(g_dpy, g_surf); gh_log("KD EGLSurface 파괴"); }
    g_surf = 0;
    if (g_nw && p_release) p_release(g_nw);
    g_nw = 0; g_nw_new = false;
}
#endif
} // namespace kd
#if defined(__ANDROID__)
#include <SDL_syswm.h>
/* K-413: asked by SDLSurface.surfaceChanged on the UI thread, where the surface is also set and cleared. SDL 2.32 makes an EGL surface from data->native_window without looking at it: NULL there was a crash in ANativeWindow_setBuffersGeometry */
extern "C" JNIEXPORT jboolean JNICALL Java_org_libsdl_app_SDLSurface_khNoSurface(JNIEnv *, jclass) {
    SDL_Window * w = gApp.win; SDL_SysWMinfo wi; SDL_VERSION(&wi.version); if (!w || !SDL_GetWindowWMInfo(w, &wi)) return JNI_FALSE;
    const bool no = wi.info.android.window == NULL; if (no) { gh_log("SURFACE changed without a window, ask again"); unsigned h = SDL_GetTicks() + 500u; if (!h) h = 1; if (g_kha_hold != 0xFFFFFFFFu) g_kha_hold = h; }   /* the drawing thread lets go for a moment and takes the new surface; without this the game ran on behind a black screen until the home button */ return no ? JNI_TRUE : JNI_FALSE;
}
extern "C" JNIEXPORT void JNICALL Java_org_libsdl_app_KhDual_nativeSurface(JNIEnv * env, jclass, jobject surface, jint w, jint h, jfloat dens) {
    std::lock_guard<std::mutex> lk(kd::g_mx);
    if (!kd::load_dl()) return;
    kd::drop_surface_locked();
    if (!surface) { gh_log("KD nativeSurface null (닫힘)"); return; }
    kd::g_nw = kd::p_fromSurface(env, surface); kd::g_sw = w; kd::g_sh = h; kd::g_dens = dens; kd::g_nw_new = kd::g_nw != 0; kd::g_dirty = true;
    gh_log("KD nativeSurface %dx%d dens=%.3f nw=%p", (int)w, (int)h, (double)dens, kd::g_nw);
}
extern "C" JNIEXPORT void JNICALL Java_org_libsdl_app_KhDual_nativeTouch(JNIEnv *, jclass, jint act, jint pid, jfloat x, jfloat y, jint vw, jint vh) {
    std::lock_guard<std::mutex> lk(kd::g_mx);
    if (kd::g_q.size() < 512) kd::g_q.push_back({ (int)act, (int)pid, (float)x, (float)y, (int)vw, (int)vh });
}
#endif

namespace kd {
/* ---- 그리기 (ov::Canvas 소프트웨어) */
static const uint32_t C_BG = 0x000000, C_BD = 0xFFFFFF;
#define C_FG (ovs::g_col)      /* K-422: the letter colour of the menu */
#define C_DIM (ovs::dim())
static bool g_inact = false;   /* v076l: 게임 부팅 전·메뉴 열림 = 조작판 비활성 → 전체를 흐리게 */
/* v076zc #4031-2·#4035: 외곽선 ④ = 오른쪽·아래 선 + 오른쪽 아래 둥근 모서리. 작은 키(폭 ≤100px) 선 2px·반지름 3 / 큰 버튼 선 3px·반지름 10 / 넓은 칸(rdo>0) 반지름 지정 */
static void frame_rb(ov::Canvas & c, const Rect & r, uint32_t bd, int rdo = 0) {
    const bool small = r.w <= 100; int lw = small ? 2 : 3; int rd = rdo > 0 ? rdo : 10;   /* K-191: 슨상 「전부 둥글게」 - 작은 키도 모서리 반지름 10 */
    if (rd > r.w / 2) rd = r.w / 2; if (rd > r.h / 2) rd = r.h / 2; if (rd < lw) rd = lw;
    c.rect(r.x, r.y + r.h - lw, r.w - rd, lw, bd); c.rect(r.x + r.w - lw, r.y, lw, r.h - rd, bd);
    const int cx = r.x + r.w - rd, cy = r.y + r.h - rd; const int ro2 = rd * rd, ri = rd - lw, ri2 = ri * ri;
    for (int j = 0; j < rd; j++) for (int i = 0; i < rd; i++) { const int dx = i, dy = j, d2 = dx * dx + dy * dy; if (d2 < ro2 && d2 >= ri2) c.set(cx + i, cy + j, bd); }
}
static void frame(ov::Canvas & c, const Rect & r, uint32_t bd) { frame_rb(c, r, bd, 0); }
/* v076zc #4031-3: 방향키 = 꽉 찬 삼각형(◀▼▲▶). 도트 글꼴 글리프를 쓰지 않고 칸 안에 직접 그린다. 크기 = 글씨 높이와 같게 */
static void tri(ov::Canvas & c, const Rect & r, int dir, uint32_t col, bool sq = false) {   /* dir 0 ◀ 1 ▼ 2 ▲ 3 ▶ */
    int sc = (int)fminf((float)(r.h - 8) * 0.55f / 16.0f, (float)(r.w - 8) / 16.0f); if (sc < 1) sc = 1; if (sc > 5) sc = 5;
    int s = 14 * sc; if (s > r.w - 8) s = r.w - 8; if (s > r.h - 8) s = r.h - 8; if (s < 5) s = 5;
    const int cx = r.x + r.w / 2, cy = r.y + r.h / 2, hs = s / 2;
    const int hsx = sq ? hs + hs / 5 : hs;   /* K-103 4:3판(가로 1/1.2로 눌림): 가로로 1.2배 넓게 그려 화면에서 16:10 정본과 같은 모양으로 */
    for (int j = -hs; j <= hs; j++) for (int i = -hsx; i <= hsx; i++) {
        int a, b;
        if (dir == 0 || dir == 3) { a = i * hs / (hsx > 0 ? hsx : 1); b = j; }
        else { a = j; b = i * hs / (hsx > 0 ? hsx : 1); }
        if (dir == 1 || dir == 3) a = -a;
        /* a 가 -hs..hs: a=-hs 가 뾰족한 끝, a=+hs 가 밑변 */
        const int half = (a + hs) * hs / (2 * hs > 0 ? 2 * hs : 1);   /* 밑변 쪽으로 갈수록 반폭 증가 */
        if (b >= -half && b <= half) c.set(cx + i, cy + j, col);
    }
}
static const char * short_key(const char * s) {   /* v076zc #4036: 키 글자 3글자 통일(키캡 이름 앞 3글자 기준, 글씨 크기는 그대로) */
    static const char * const m[][2] = { {"STOP","STP"}, {"COPY","CPY"}, {"KANA","KNA"}, {"GRPH","GRP"}, {"NFER","NFR"}, {"XFER","XFR"}, {"PGUP","PUP"}, {"PGDN","PDN"}, {"RLUP","RUP"}, {"RLDN","RDN"}, {"HOME","HOM"}, {"HELP","HLP"}, {"SPACE","SPC"}, {"SHIFT","SFT"}, {"CTRL","CTL"}, {"CAPS","CAP"} };
    for (size_t i = 0; i < sizeof(m) / sizeof(m[0]); i++) if (!strcmp(s, m[i][0])) return m[i][1];
    return s;
}
static int dir_of(const char * s) { return !strcmp(s, "LT") ? 0 : !strcmp(s, "DN") ? 1 : !strcmp(s, "UP") ? 2 : !strcmp(s, "RT") ? 3 : -1; }
/* 16px 글꼴을 정수 배로 키워 상자 가운데에 놓는다 */
static void label(ov::Canvas & c, const Rect & r, const char * s, uint32_t fg, uint32_t bg, int fixsc = 0) {
    int tw = ov::tw(s); if (tw <= 0) return; int sc = (int)fminf((float)(r.h - 8) * 0.55f / 16.0f, (float)(r.w - 8) / (float)tw); if (sc < 1) sc = 1; if (sc > 5) sc = 5;
    if (fixsc > 0) sc = fixsc;   /* v076zc: 윗줄 버튼은 전부 같은 배율 */
    std::vector<uint32_t> tmp((size_t)(tw + 2) * 18, bg); ov::Canvas t; t.p = tmp.data(); t.w = tw + 2; t.h = 18; t.shim = false; t.bgfill = false;
    ov::text(t, 1, 1, s, fg, bg);
    const int ow = (tw + 2) * sc, oh = 18 * sc; const int ox = r.x + (r.w - ow) / 2, oy = r.y + (r.h - oh) / 2;
    c.clip(r.x + 1, r.y + 2, r.w - 2, r.h - 4);
    for (int j = 0; j < oh; j++) for (int i = 0; i < ow; i++) { uint32_t v = tmp[(size_t)(j / sc) * (tw + 2) + (i / sc)]; if (v != bg) c.set(ox + i, oy + j, v); }
    c.unclip();
}
static void button(ov::Canvas & c, const Rect & r, const char * s, bool down, bool dim, int fixsc = 0) {
    if (g_inact) { down = false; dim = true; }
    uint32_t bg = down ? C_BD : C_BG, fg = down ? C_BG : (dim ? C_DIM : C_FG), bd = dim ? C_DIM : C_BD;
    if (down) c.rect(r.x, r.y, r.w, r.h, bg); frame(c, r, bd);   /* v076p: 눌렀을 때만 칠함 */
    const int dr = dir_of(s); if (dr >= 0) { tri(c, r, dr, fg); return; }   /* v076zc: 방향키 = 삼각형 */
    label(c, r, short_key(s), fg, bg, fixsc);
}
static void button_full(ov::Canvas & c, const Rect & r, const char * s, bool down, bool dim, int fixsc = 0) {   /* K-098: 세트 C 전용 — 정답 라벨 그대로(약어·삼각형 변환 없음). 칸에 안 들어가면 label()이 그 칸만 작게. A·B는 button() 그대로 */
    if (g_inact) { down = false; dim = true; }
    uint32_t bg = down ? C_BD : C_BG, fg = down ? C_BG : (dim ? C_DIM : C_FG), bd = dim ? C_DIM : C_BD;
    if (down) c.rect(r.x, r.y, r.w, r.h, bg); frame(c, r, bd);
    label(c, r, s, fg, bg, fixsc);
}
static void place_button(ov::Canvas & c, const Rect & r, const char * s, bool down) {   /* K-091: 배치 버튼 — 키와 다른 색(짙은 파랑 바탕·노랑 글·노랑 테두리)으로 구분 */
    if (g_inact) down = false;
    const uint32_t bg = down ? 0xFFFF00u : 0x002244u, fg = down ? 0x002244u : 0xFFFF00u, bd = 0xFFFF00u;
    if (down) c.rect(r.x, r.y, r.w, r.h, bg); else { c.rect(r.x, r.y, r.w, 3, bd); }
    frame(c, r, bd);
    label(c, r, s, fg, down ? bg : C_BG);
}
#if defined(__ANDROID__)
static int g_cx = 0, g_cy = 0, g_cw = 640, g_ch = 400; static bool g_menu_on = false; static std::vector<uint32_t> g_menu_px; static int g_nav_dn = -1; static unsigned g_nav_next[10];
static const char * const k_nav[8] = { "\xEC\xB7\xA8\xEC\x86\x8C", "\xE2\x86\x90", "\xE2\x86\x91", "\xE2\x86\x93", "\xE2\x86\x92", "\xED\x99\x95\xEC\x9D\xB8", "\x4C", "\x52" };
static const SDL_Keycode k_navk[8] = { SDLK_ESCAPE, SDLK_LEFT, SDLK_UP, SDLK_DOWN, SDLK_RIGHT, SDLK_RETURN, SDLK_q, SDLK_e };   /* 취소 ← ↑ ↓ → 확인 L R */
static std::vector<uint32_t> g_xpx; static int g_xw = 0, g_xh = 0, g_xox = 0, g_xoy = 0; static float g_xk = 1.0f; static bool g_xok = false, g_xarrow_on = false; static Rect g_xarrow;   /* v076w: 아래 화면 크기로 변환해 그린 메뉴(g_xok 일 때만 씀) */
static void menu_geo(const Lay & L, Rect & img, Rect * nav) {   /* v076p: 버튼 없이 메뉴 그림이 아래 화면을 꽉 채움(비율 유지) */
    const int m = L.m; int bh = 0; int ih = (L.W - 2 * m) * g_ch / g_cw; if (ih > L.H - 2 * m) ih = L.H - 2 * m;   /* v076u: 가로세로 비율 유지(글자 안 늘어남), 남는 위아래는 비움 */   /* v076s: 뒤로 버튼 줄 없음 */ if (ih < 40) ih = 40; const int iw = ih * g_cw / g_ch;   /* v076r: 메뉴 그림이 패널 폭을 꽉 채움 + 아래 뒤로 버튼 줄 */
    img = Rect{ (L.W - iw) / 2, (L.H - ih) / 2, iw, ih };   /* v076t: 안쪽으로 6px — 아래 안내줄이 테두리에 닿지 않게 */ if (nav) { for (int i = 0; i < 8; i++) nav[i] = Rect{ 0, 0, 0, 0 }; nav[0] = g_xok ? (g_xarrow_on ? g_xarrow : Rect{ 0, 0, 0, 0 }) : Rect{ m, m + ih + m, iw, bh }; }   /* v076w: 변환 메뉴면 뒤로 화살표 자리 */
}
__attribute__((unused)) static void menu_geo_old(const Lay & L, Rect & img, Rect * nav) {   /* v076m: 위 = 메뉴 그림(640x400 비율), 아래 = 조작 버튼 8개 한 줄 */
    const int m = L.m, g = L.g; int iw = L.W - 2 * m, ih = iw * g_ch / g_cw; const int minnav = (int)(70.0f * L.d);
    if (L.H - 3 * m - ih < minnav) { ih = L.H - 3 * m - minnav; if (ih < 40) ih = 40; iw = ih * g_cw / g_ch; }
    img = Rect{ (L.W - iw) / 2, m, iw, ih }; const int ny = m + ih + m; int nh = L.H - ny - m; if (nh < 20) nh = 20; const int bw = (L.W - 2 * m - 7 * g) / 8;
    for (int i = 0; i < 8; i++) nav[i] = Rect{ m + i * (bw + g), ny, bw, nh };
}
#endif
#if defined(__ANDROID__)
static void draw_menu_panel(std::vector<uint32_t> & buf, const Lay & L) {
    if (g_xok && g_xw == L.W && g_xh == L.H && g_xpx.size() == (size_t)L.W * L.H) { g_inact = false; buf = g_xpx; for (auto & p : buf) p |= 0xFF000000u; return; }   /* v076w: 이미 패널 크기로 그려 둔 메뉴 */
    g_inact = false; buf.assign((size_t)L.W * L.H, C_BG); ov::Canvas c; c.p = buf.data(); c.w = L.W; c.h = L.H; c.shim = false; c.bgfill = false;   /* v076t: 패널 바탕 비 효과 끔 — 메뉴 그림 안의 비 하나만 */
    Rect img, nav[8]; menu_geo(L, img, nav);
    /* v076zx #4822: 변환 메뉴(g_xok)가 아직 없을 때 옛 640x400 그림·틀을 아래 화면에 그리지 않는다(예전 메뉴가 잠깐 보이던 것) — 검은 바탕만 */
    if (false && g_menu_px.size() == (size_t)640 * 400) { std::vector<uint32_t> cr((size_t)g_cw * g_ch); for (int y = 0; y < g_ch; y++) memcpy(&cr[(size_t)y * g_cw], &g_menu_px[(size_t)(g_cy + y) * 640 + g_cx], (size_t)g_cw * 4); ov::blit_scaled(c, cr.data(), g_cw, g_ch, img.x, img.y, img.w, img.h); }
    (void)k_nav; (void)nav;
    { Rect tr{ L.W / 4, L.H / 2 - 20, L.W / 2, 40 }; label(c, tr, phr_("menu_preparing"), C_FG, C_BG); }   /* K-060b #17: 준비 전 검은 화면 대신 「메뉴 준비 중」 한 줄 */
    for (auto & p : buf) p |= 0xFF000000u;
}
#endif
static void panel_no_menu(std::vector<uint32_t> & buf, const Lay & L);
static void panel_ui(ov::Canvas & c, const Lay & L);
static void k111_stars(std::vector<uint32_t> & buf, const Lay & L, int ms, double & t_fx, double & t_blit);
#if defined(__ANDROID__)
static void draw_panel(std::vector<uint32_t> & buf, const Lay & L) {
    if (g_menu_on) { draw_menu_panel(buf, L); return; }
    panel_no_menu(buf, L);
}
#endif
static void panel_full_ms(std::vector<uint32_t> & buf, const Lay & L, int ms) {
    g_inact = !gApp.boot_tick;
    buf.assign((size_t)L.W * L.H, 0x000000u);
    double tfx_ = 0, tbl_ = 0; k111_stars(buf, L, ms, tfx_, tbl_);
    ov::Canvas c; c.p = buf.data(); c.w = L.W; c.h = L.H; c.shim = false; c.bgfill = false;
    panel_ui(c, L);
    for (auto & p : buf) p |= 0xFF000000u;
}
static void panel_no_menu(std::vector<uint32_t> & buf, const Lay & L) {
    panel_full_ms(buf, L, (int)SDL_GetTicks());
}
static void panel_ui(ov::Canvas & c, const Lay & L) {   /* v076m: 메뉴가 열려 있으면 아래 화면 = 메뉴 */
    g_inact = !gApp.boot_tick;
    /* K-111: background+stars+alpha are done by the caller - UI only here */
    for (int i = 0; i < NSTRIP; i++) button(c, L.strip[i], phr_(strip_name(i)), g_strip_dn == i, !k_wired[i], L.ssc);   /* v076zc: 윗줄 글씨 배율 공통 / K-091 띠 6개 */
    if (L.hasPlace) place_button(c, L.placeR, phr_("ts_place"), g_place_dn);   /* K-091: 배열 안 배치 버튼(띠에 없음, 다른 색) */
    if (L.collapsed) { button(c, L.tabK, phr_("\xED\x82\xA4\xEB\xB3\xB4\xEB\x93\x9C"), g_tab == 0, false); button(c, L.tabP, phr_("\xED\x8C\xA8\xEB\x93\x9C"), g_tab == 1, false); }
    if (L.big) for (int j = 0; j < L.nbig; j++) { const int ki = L.bigi[j]; bool dn = kbov::g_pressed[ki] || kbov::g_latch[ki]; button(c, L.bigk[j], kbt::dosname(kbt::g_keys[ki].label), dn, false); }   /* v076za B1 */
    if ((!L.collapsed || g_tab == 0) && (kbov::g_padmode == 0 || kbov::g_padmode == 3 || (kbov::g_padmode == 1 && kbov::g_kbswap == 1))) {   /* K-025: 새 배치(1,1)도 k0 키 그림 */
        const bool full = (kbov::g_padmode == 3);   /* K-098: C만 정답 라벨(전체 이름·방향키 문자). A·B 불변 */
        int ksc = 5;   /* v076zd #4047-3: 키보드 글씨는 전부 한 크기 — 가장 불리한 칸(가장 긴 3글자·가장 작은 칸)에 맞춤. K-098: C는 전체 이름 기준 */
        for (int i = 0; i < kbt::g_nkeys && i < 160; i++) { const char * lb = full ? k139_c_label(kbt::dosname(kbt::g_keys[i].label)) : short_key(kbt::dosname(kbt::g_keys[i].label)); if (!full && dir_of(lb) >= 0) continue; const Rect r = keyrect(L, i); if (r.w <= 0) continue; const int tw = ov::tw(lb); if (tw <= 0) continue;
            int s1 = (int)fminf((float)(r.h - 8) * 0.55f / 16.0f, (float)(r.w - 24) / (float)tw);   /* v076zq #4102-27 6: 글씨 좌우 여백 12px 이상 */  if (s1 < 1) s1 = 1; if (s1 < ksc) ksc = s1; }
        for (int i = 0; i < kbt::g_nkeys && i < 160; i++) { Rect r = keyrect(L, i); if (r.w <= 0) continue; bool dn = kbov::g_pressed[i] || kbov::g_latch[i];
            int ks_ = ksc; { const char * lb_ = full ? k139_c_label(kbt::dosname(kbt::g_keys[i].label)) : short_key(kbt::dosname(kbt::g_keys[i].label)); const int tw_ = ov::tw(lb_); if ((full || dir_of(lb_) < 0) && tw_ > 0) { int s2 = (int)fminf(3.0f, fminf((float)(r.h - 8) * 0.62f / 16.0f, (float)(((lb_[0] == 'f' || lb_[0] == 'F') && lb_[1] >= '0' && lb_[1] <= '9') ? r.w : (full && k139_c_label(kbt::dosname(kbt::g_keys[i].label)) != kbt::dosname(kbt::g_keys[i].label)) ? r.w + 2 : r.w - 10) / (float)tw_)); /* K-136: 펑션 키는 f10도 f1~f9와 같은 크기 */ if (s2 < 1) s2 = 1; if (s2 > ks_) ks_ = s2; } }   /* v076zs B: 키 글씨 약 1.5배 — 칸마다 너비에 맞춰(최대 3배, 좌우 5px 여백). K-098: C는 넘치는 칸만 작게 */
            if (full && dir_of(kbt::dosname(kbt::g_keys[i].label)) < 0) button_full(c, r, k139_c_label(kbt::dosname(kbt::g_keys[i].label)), dn, false, ks_); else button(c, r, kbt::dosname(kbt::g_keys[i].label), dn, false, ks_); }   /* K-191: C 의 방향키도 세모 */
    }
    if (!L.collapsed || g_tab == 1) {
        if (L.pad.w > 0) {   /* v076e: 트랙패드 없음이면 그리지 않음 */
        if (g_pad_dn) c.rect(L.pad.x, L.pad.y, L.pad.w, L.pad.h, 0x103030); frame(c, L.pad, g_inact ? C_DIM : C_BD);
        label(c, Rect{ L.pad.x + L.pad.w / 4, L.pad.y + L.pad.h / 3, L.pad.w / 2, L.pad.h / 3 }, phr_("\xED\x8A\xB8\xEB\x9E\x99\xED\x8C\xA8\xEB\x93\x9C"), C_DIM, g_pad_dn ? 0x103030 : C_BG); }
        if (L.bL.w > 0 && L.bR.w > 0) { button(c, L.bL, "L", g_l_dn, false); button(c, L.bR, "R", g_r_dn, false); }
    }
}

/* ---- gl 스레드: 위 화면 swap 직후 불린다 */

/* K-111: lower star layer split (same idea as upper K-108: UI cached, stars composited).
 * Composite output is pixel-identical to the old full redraw (panel_full_ms) -
 * guaranteed by the dual-render mask. Stage times go to the K111 perf log.
 * (Headless has no GL, so EGL upload/swap times are logged as unknown.) */
static double k111_tfx = 0, k111_tblit = 0;
static unsigned k111_nfx = 0;
static void k111_stars(std::vector<uint32_t> & buf, const Lay & L, int ms, double & t_fx, double & t_blit) {
    const int fh = 640 * L.H / (L.W > 0 ? L.W : 1);
    t_fx = 0; t_blit = 0; if (fh < 40 || fh > 2000) return;
    static std::vector<uint32_t> fx; fx.assign((size_t)640 * fh, 0u);
    ov::Canvas fc; fc.p = fx.data(); fc.w = 640; fc.h = fh; fc.shim = false; fc.bgfill = true;
    fc.rect(0, 0, 640, fh, 0x000000);
    const double fq_ = (double)SDL_GetPerformanceFrequency();
    const uint64_t a_ = SDL_GetPerformanceCounter();
    ui::bgx::draw(fc, gApp.ui_.g, ms, -1);
    const uint64_t b_ = SDL_GetPerformanceCounter();
    ov::Canvas c; c.p = buf.data(); c.w = L.W; c.h = L.H; c.shim = false; c.bgfill = false;
    ov::blit_scaled(c, fx.data(), 640, fh, 0, 0, L.W, L.H);
    const uint64_t d_ = SDL_GetPerformanceCounter();
    t_fx = (double)(b_ - a_) * 1000.0 / fq_; t_blit = (double)(d_ - b_) * 1000.0 / fq_;
    k111_tfx += t_fx; k111_tblit += t_blit; k111_nfx++;
}
/* K-115: star-only small draw (no CPU upscale). Device GL path uploads this small
 * buffer (640xfh) and lets the GPU expand it with k115_star_src. The CPU reference
 * path (k111_stars above: fx draw + blit_scaled) is kept intact for headless/desktop
 * tests. Star dots' shape/size/position/order vs UI (stars behind UI) unchanged:
 * same ui::bgx::draw call into the same 640xfh canvas. */
#if defined(__ANDROID__)
static void k115_fx_small(std::vector<uint32_t> & fx, int & fw, int & fh, const Lay & L, int ms, double & t_fx) {
    fh = 640 * L.H / (L.W > 0 ? L.W : 1);
    fw = 640;
    t_fx = 0; if (fh < 40 || fh > 2000) { fx.clear(); fw = 0; return; }
    fx.assign((size_t)640 * fh, 0u);
    ov::Canvas fc; fc.p = fx.data(); fc.w = 640; fc.h = fh; fc.shim = false; fc.bgfill = true;
    fc.rect(0, 0, 640, fh, 0x000000);
    const double fq_ = (double)SDL_GetPerformanceFrequency();
    const uint64_t a_ = SDL_GetPerformanceCounter();
    ui::bgx::draw(fc, gApp.ui_.g, ms, -1);
    const uint64_t b_ = SDL_GetPerformanceCounter();
    t_fx = (double)(b_ - a_) * 1000.0 / fq_;
}
#endif
/* K-115: CPU mimic of the GL star-sampling rule (integer arithmetic).
 * GL shader (k115_star_src, device only): s = vec2(u,1-v)*uSrcSize - 0.5*uSrcSize/uDstSize
 * (+1e-4 epsilon); src = floor(s); tuv = (src+0.5)/uSrcSize. At fragment centers
 * u = (dx+0.5)/dw, 1-v = (dy+0.5)/dh this yields sx = floor(dx*sw/dw),
 * sy = floor(dy*sh/dh) -- the same formula as the non-xf branch of ov::blit_scaled
 * (src/ui/kh_draw.h:541: sx=(x*sw)/dw, sy=(y*sh)/dh, &0xFFFFFF mask). */
#if !defined(__ANDROID__)
static void k115_expand_mimic(uint32_t * dst, const uint32_t * src, int sw, int sh, int dw, int dh) {
    for (int y = 0; y < dh; y++) { const int sy = (int)((long long)y * sh / dh); for (int x = 0; x < dw; x++) { const int sx = (int)((long long)x * sw / dw); dst[(size_t)y * dw + x] = src[(size_t)sy * sw + sx] & 0xFFFFFFu; } }
}
#endif
struct K111Key {
    int w, h, padmode, padlayout, kbswap, kset, cpage, s0, s1, s2;
    int tab, lang, inact, sdn; bool ldn, rdn, pdn, pldn; unsigned ph, densb;
};
static std::vector<uint32_t> k111_ui;
static std::vector<uint8_t> k111_mask;
static K111Key k111_key;
static bool k111_ok = false;
static unsigned k111_hits = 0, k111_miss = 0;
static inline unsigned k111_phash(void) {
    unsigned h = 2166136261u;
    for (int i = 0; i < 160; i++) { h ^= kbov::g_pressed[i] ? 1u : 0u; h *= 16777619u; }
    for (int i = 0; i < 160; i++) { h ^= kbov::g_latch[i] ? 1u : 0u; h *= 16777619u; }
    return h;
}
static K111Key k111_curkey(const Lay & L, float dens) {
    K111Key k; k.w = L.W; k.h = L.H;
    k.padmode = kbov::g_padmode; k.padlayout = kbov::g_padlayout; k.kbswap = kbov::g_kbswap;
    k.kset = kbov::g_kset; k.cpage = kbov::g_cpage;
    k.s0 = kbov::g_kswap[0]; k.s1 = kbov::g_kswap[1]; k.s2 = kbov::g_kswap[2];
    k.tab = g_tab; k.lang = gApp.ui_.lang; k.inact = g_inact ? 1 : 0; k.sdn = g_strip_dn;
    k.ldn = g_l_dn; k.rdn = g_r_dn; k.pdn = g_pad_dn; k.pldn = g_place_dn; k.ph = k111_phash();
    unsigned u; memcpy(&u, &dens, 4); k.densb = u;
    return k;
}
static inline bool k111_keyeq(const K111Key & a, const K111Key & b) {
    return a.w == b.w && a.h == b.h && a.padmode == b.padmode && a.padlayout == b.padlayout
        && a.kbswap == b.kbswap && a.kset == b.kset && a.cpage == b.cpage
        && a.s0 == b.s0 && a.s1 == b.s1 && a.s2 == b.s2 && a.tab == b.tab && a.lang == b.lang
        && a.inact == b.inact && a.sdn == b.sdn && a.ldn == b.ldn && a.rdn == b.rdn
        && a.pdn == b.pdn && a.pldn == b.pldn && a.ph == b.ph && a.densb == b.densb;
}
static double k111_rebuild(const Lay & L) {
    const double fq_ = (double)SDL_GetPerformanceFrequency();
    const uint64_t a_ = SDL_GetPerformanceCounter();
    const int W = L.W, H = L.H; const size_t n = (size_t)W * H;
    static std::vector<uint32_t> t0, t1;
    t0.assign(n, 0x000000u); t1.assign(n, 0x00FF00FFu);
    ov::Canvas c0; c0.p = t0.data(); c0.w = W; c0.h = H; c0.shim = false; c0.bgfill = false;
    ov::Canvas c1; c1.p = t1.data(); c1.w = W; c1.h = H; c1.shim = false; c1.bgfill = false;
    panel_ui(c0, L); panel_ui(c1, L);
    k111_ui.assign(n, 0u); k111_mask.assign(n, 0u);
    for (size_t i = 0; i < n; i++) { k111_ui[i] = t0[i] & 0xFFFFFFu; k111_mask[i] = (t0[i] == t1[i]) ? 1u : 0u; }
    const uint64_t b_ = SDL_GetPerformanceCounter();
    return (double)(b_ - a_) * 1000.0 / fq_;
}
static void k111_compose(std::vector<uint32_t> & buf, const Lay & L, int ms, double & t_fx, double & t_blit, double & t_comp) {
    if (buf.size() != (size_t)L.W * L.H) buf.assign((size_t)L.W * L.H, 0u);
    k111_stars(buf, L, ms, t_fx, t_blit);
    const uint64_t a_ = SDL_GetPerformanceCounter();
    const size_t n = (size_t)L.W * L.H;
    const uint32_t * u = k111_ui.data(); const uint8_t * m = k111_mask.data();
    for (size_t i = 0; i < n; i++) buf[i] = (m[i] ? u[i] : buf[i]) | 0xFF000000u;
    const uint64_t b_ = SDL_GetPerformanceCounter();
    t_comp = (double)(b_ - a_) * 1000.0 / (double)SDL_GetPerformanceFrequency();
}
#if !defined(__ANDROID__)
/* K-115 수치 검증: GL 샘플링 흉내(k115_expand_mimic) vs 기존 CPU 확대(ov::blit_scaled).
 * 여러 하단 크기에서 픽셀 비교, 불일치 0이어야 함. GL 쉐이더 자체는 헤드리스에서 못
 * 돌리므로 쉐이더 소스 대응은 결과.md 줄 대조표로 적는다. */
static unsigned k115_verify_expand(void) {
    static const int SZ[][2] = { {1400,1050}, {1920,1200}, {1240,1080}, {1280,720}, {800,600} };
    unsigned total = 0;
    for (size_t si = 0; si < sizeof SZ / sizeof SZ[0]; si++) {
        const int dw = SZ[si][0], dh = SZ[si][1];
        const int sw = 640, sh = 640 * dh / dw;
        std::vector<uint32_t> src((size_t)sw * sh), d1((size_t)dw * dh), d2((size_t)dw * dh);
        for (size_t i = 0; i < src.size(); i++) { const uint32_t h = ui::bgx::hash((uint32_t)i * 2654435761u + 97u); src[i] = h & 0xFFFFFFu; }
        ov::Canvas c; c.p = d1.data(); c.w = dw; c.h = dh; c.shim = false; c.bgfill = false;
        ov::blit_scaled(c, src.data(), sw, sh, 0, 0, dw, dh);
        k115_expand_mimic(d2.data(), src.data(), sw, sh, dw, dh);
        unsigned diff = 0; for (size_t i = 0; i < d1.size(); i++) if ((d1[i] & 0xFFFFFFu) != d2[i]) diff++;
        total += diff;
        gh_log("K115 sample cmp W=%d H=%d sw=%d sh=%d diff=%u", dw, dh, sw, sh, diff);
    }
    gh_log("K115 sample done totaldiff=%u", total);
    return total;
}
static void k111_selftest(const std::string & dir) {
    gh_log("K111 selftest start lang=%d", gApp.ui_.lang);
    const int sg_bgfx = gApp.ui_.g.bgfx, sg_spd = gApp.ui_.g.bgspd, sg_bri = gApp.ui_.g.bgbri;
    const int sv_pm = kbov::g_padmode, sv_pl = kbov::g_padlayout, sv_ks = kbov::g_kbswap;
    const int sv_kset = kbov::g_kset, sv_cpage = kbov::g_cpage;
    int sv_ksw[3] = { kbov::g_kswap[0], kbov::g_kswap[1], kbov::g_kswap[2] };
    const unsigned sv_bt = gApp.boot_tick;
    const int sv_tab = g_tab, sv_sdn = g_strip_dn;
    const bool sv_l = g_l_dn, sv_r = g_r_dn, sv_p = g_pad_dn, sv_pl2 = g_place_dn;
    bool sv_pr[160], sv_la[160];
    for (int i = 0; i < 160; i++) { sv_pr[i] = kbov::g_pressed[i]; sv_la[i] = kbov::g_latch[i]; kbov::g_pressed[i] = false; kbov::g_latch[i] = false; }
    g_tab = 0; g_strip_dn = -1; g_l_dn = g_r_dn = g_pad_dn = g_place_dn = false;
    gApp.ui_.g.bgfx = 1; gApp.ui_.g.bgspd = 0; gApp.ui_.g.bgbri = 1;
    gApp.boot_tick = 0;
    k111_tfx = k111_tblit = 0; k111_nfx = 0; k111_hits = k111_miss = 0; k111_ok = false;
    const float dens = 2.625f;
    struct Cfg { int W, H, pm, ks, pl; const char * nm; };
    static const Cfg cfgs[] = {
        {1400,1050, 0,0,0, "43_A"}, {1400,1050, 0,0,1, "43_A_nopad"},
        {1400,1050, 1,0,0, "43_B_padonly"}, {1400,1050, 1,0,1, "43_B_nopad"},
        {1400,1050, 1,1,0, "43_B_2key"}, {1400,1050, 3,0,0, "43_C"},
        {1400,1050, 2,0,0, "43_big"},
        {1920,1200, 0,0,0, "1610_A"}, {1920,1200, 0,0,1, "1610_A_nopad"},
        {1920,1200, 1,0,0, "1610_B_padonly"}, {1920,1200, 1,0,1, "1610_B_nopad"},
        {1920,1200, 1,1,0, "1610_B_2key"}, {1920,1200, 3,0,0, "1610_C"},
        {1920,1200, 2,0,0, "1610_big"},
        {1240,1080, 0,0,0, "1240_A"},
    };
    const double fq_ = (double)SDL_GetPerformanceFrequency();
    const int ms0 = 20000;
    unsigned alldiff = 0;
    { const unsigned vd_ = k115_verify_expand(); gh_log("K115 selftest expand totaldiff=%u", vd_); if (vd_ != 0) alldiff++; }   /* K-115 수치 검증 (GL 규칙 = CPU 참조 규칙) */
    for (size_t ci = 0; ci < sizeof cfgs / sizeof cfgs[0]; ci++) {
        const Cfg & cf = cfgs[ci];
        kbov::g_padmode = cf.pm; kbov::g_kbswap = cf.ks; kbov::g_padlayout = cf.pl; kbov::g_kset = 0;
        Lay L; calc_layout(L, cf.W, cf.H, dens);
        std::vector<uint32_t> oldb, newb;
        const uint64_t a_ = SDL_GetPerformanceCounter();
        panel_full_ms(oldb, L, ms0);
        const uint64_t b_ = SDL_GetPerformanceCounter();
        const double oldms = (double)(b_ - a_) * 1000.0 / fq_;
        const K111Key kk = k111_curkey(L, dens);
        double rbms = 0;
        if (!k111_ok || !k111_keyeq(kk, k111_key)) { rbms = k111_rebuild(L); k111_key = kk; k111_ok = true; k111_miss++; }
        else k111_hits++;
        double tfx = 0, tbl = 0, tcp = 0;
        k111_compose(newb, L, ms0, tfx, tbl, tcp);
        unsigned diff = 0;
        if (oldb.size() != newb.size()) diff = 0xFFFFFFFFu;
        else { for (size_t i = 0; i < oldb.size(); i++) if (oldb[i] != newb[i]) { diff++; if (diff > 50) break; } }
        if (diff != 0) alldiff++;
        gh_log("K111 cmp cfg=%s W=%d H=%d diff=%u old=%.1fms rebuild=%.1fms fx=%.1fms blit=%.1fms comp=%.1fms", cf.nm, cf.W, cf.H, diff, oldms, rbms, tfx, tbl, tcp);
        char pp[512]; snprintf(pp, sizeof pp, "%s\\k111_%s_fx1.png", dir.c_str(), cf.nm);
        gh_png(pp, newb.data(), cf.W, cf.H);
    }
    {   /* all fx kinds on the same path + determinism (same ms -> same pixels) */
        kbov::g_padmode = 0; kbov::g_kbswap = 0; kbov::g_padlayout = 0;
        Lay L; calc_layout(L, 1920, 1200, dens);
        for (int fx = 1; fx <= 12; fx++) {
            gApp.ui_.g.bgfx = fx;
            g_inact = !gApp.boot_tick;
            k111_rebuild(L); k111_key = k111_curkey(L, dens); k111_ok = true; k111_miss++;
            std::vector<uint32_t> b1, b2;
            double tfx = 0, tbl = 0, tcp = 0, u2 = 0, u3 = 0, u4 = 0;
            k111_compose(b1, L, ms0, tfx, tbl, tcp);
            k111_compose(b2, L, ms0, u2, u3, u4);
            unsigned diff = 0;
            if (b1.size() != b2.size()) diff = 0xFFFFFFFFu;
            else for (size_t i = 0; i < b1.size(); i++) if (b1[i] != b2[i]) diff++;
            gh_log("K111 fx n=%d det=%u fxms=%.2f compms=%.2f", fx, diff, tfx, tcp);
            if (fx <= 6) { char pp[512]; snprintf(pp, sizeof pp, "%s\\k111_1610_A_fx%d.png", dir.c_str(), fx); gh_png(pp, b1.data(), 1920, 1200); }
        }
        gApp.ui_.g.bgfx = 1;
    }
    {   /* pressed keys + in-game look (bright panel) take the same path */
        kbov::g_padmode = 0; kbov::g_kbswap = 0; kbov::g_padlayout = 0;
        kbov::g_pressed[10] = true; kbov::g_pressed[40] = true; kbov::g_latch[5] = true;
        gApp.boot_tick = 1;
        Lay L; calc_layout(L, 1400, 1050, dens);
        std::vector<uint32_t> oldb, newb;
        panel_full_ms(oldb, L, ms0);
        k111_rebuild(L); k111_key = k111_curkey(L, dens); k111_ok = true; k111_miss++;
        double tfx = 0, tbl = 0, tcp = 0;
        k111_compose(newb, L, ms0, tfx, tbl, tcp);
        unsigned diff = 0;
        if (oldb.size() != newb.size()) diff = 0xFFFFFFFFu;
        else { for (size_t i = 0; i < oldb.size(); i++) if (oldb[i] != newb[i]) { diff++; if (diff > 50) break; } }
        if (diff != 0) alldiff++;
        gh_log("K111 cmp cfg=pressed_game diff=%u", diff);
        char pp[512]; snprintf(pp, sizeof pp, "%s\\k111_43_A_pressed.png", dir.c_str());
        gh_png(pp, newb.data(), 1400, 1050);
        kbov::g_pressed[10] = kbov::g_pressed[40] = kbov::g_latch[5] = false;
        gApp.boot_tick = 0;
    }
    {   /* time-based check: same ms -> same phase; +1000ms moves fx1 stars by 12/24/48px (spd0) */
        for (int tc = 0; tc < 2; tc++) {
            const int W = 640, H = tc ? 350 : 400;
            static std::vector<uint32_t> px0; px0.assign((size_t)W * H, 0u);
            ov::Canvas c0; c0.p = px0.data(); c0.w = W; c0.h = H; c0.shim = false; c0.bgfill = true;
            gApp.ui_.g.bgfx = 1; gApp.ui_.g.bgspd = 0; gApp.ui_.g.bgbri = 1;
            ui::bgx::draw(c0, gApp.ui_.g, ms0, -1);
            int ok = 0;
            for (int i = 0; i < 3; i++) {
                const int ly = i % 3;
                const uint32_t h = ui::bgx::hash((uint32_t)i * 7919u + 13u);
                const int bx = (int)(h % (uint32_t)W), by = (int)((h >> 10) % (uint32_t)H);
                static const double V[3] = { 12.0, 20.0, 32.0 };
                double x = (double)bx - V[gApp.ui_.g.bgspd] * (double)(1 << ly) * ((double)ms0 / 1000.0);
                x = std::fmod(x, (double)W); if (x < 0) x += (double)W;
                bool found = false;
                for (int xx = (int)x - 3; xx <= (int)x + 3; xx++) {
                    const int qx = (xx % W + W) % W;
                    if (px0[(size_t)by * W + qx] != 0) { found = true; break; }
                }
                if (found) ok++;
            }
            gh_log("K111 phase size=%dx%d ok=%d/3", W, H, ok);
        }
        gApp.ui_.g.bgfx = 1;
    }
    {   /* 50ms gate: ~20fps on desktop CPU (GL upload/swap excluded headless) */
        kbov::g_padmode = 0; kbov::g_kbswap = 0; kbov::g_padlayout = 0;
        Lay L; calc_layout(L, 1920, 1200, dens);
        g_inact = !gApp.boot_tick;
        k111_rebuild(L); k111_key = k111_curkey(L, dens); k111_ok = true;
        std::vector<uint32_t> fb;
        const uint64_t p0_ = SDL_GetPerformanceCounter();
        const unsigned t0 = SDL_GetTicks();
        unsigned last = t0, n = 0; double csum = 0, fsum = 0, bsum = 0, cmax = 0;
        for (;;) {
            const unsigned now = SDL_GetTicks();
            if (now - t0 >= 6000u) break;
            if (now - last >= 48u) {
                double tfx = 0, tbl = 0, tcp = 0;
                k111_compose(fb, L, (int)now, tfx, tbl, tcp);
                fsum += tfx; bsum += tbl; csum += tcp; if (tcp > cmax) cmax = tcp; n++; last = now;
            } else { SDL_Delay(1); }
        }
        const double dt = (double)(SDL_GetPerformanceCounter() - p0_) / fq_;
        gh_log("K111 perf tag=lower_20fps fps=%.1f draws=%u comp_avg=%.2fms comp_max=%.2fms fx_avg=%.2fms blit_avg=%.2fms gate=50ms bgfx=1 size=1920x1200 gl_up_swap=unknown mk=0.00ms st_pre=0.00ms draw=%.2fms fin=0.00ms oth=0.00ms", (double)n / dt, n, n ? csum / n : 0, cmax, n ? fsum / n : 0, n ? bsum / n : 0, n ? (fsum + bsum + csum) / n : 0);
    }
    {   /* stars off: old full-draw cost + 500ms gate (2fps heartbeat kept) */
        kbov::g_padmode = 0; kbov::g_kbswap = 0; kbov::g_padlayout = 0;
        Lay L; calc_layout(L, 1400, 1050, dens);
        double sum = 0, mx = 0;
        std::vector<uint32_t> b0;
        for (int k = 0; k < 10; k++) {
            const uint64_t a_ = SDL_GetPerformanceCounter();
            gApp.ui_.g.bgfx = 0; panel_full_ms(b0, L, ms0);
            const uint64_t d_ = SDL_GetPerformanceCounter();
            const double m = (double)(d_ - a_) * 1000.0 / fq_; sum += m; if (m > mx) mx = m;
            gApp.ui_.g.bgfx = 1;
        }
        gh_log("K111 perf tag=star_off full_avg=%.2fms full_max=%.2fms gate=500ms bgfx=0 mk=0.00ms st_pre=0.00ms draw=%.2fms fin=0.00ms oth=0.00ms", sum / 10.0, mx, sum / 10.0);
        gApp.ui_.g.bgfx = 1;
    }
    gApp.ui_.g.bgfx = sg_bgfx; gApp.ui_.g.bgspd = sg_spd; gApp.ui_.g.bgbri = sg_bri;
    kbov::g_padmode = sv_pm; kbov::g_padlayout = sv_pl; kbov::g_kbswap = sv_ks;
    kbov::g_kset = sv_kset; kbov::g_cpage = sv_cpage;
    kbov::g_kswap[0] = sv_ksw[0]; kbov::g_kswap[1] = sv_ksw[1]; kbov::g_kswap[2] = sv_ksw[2];
    gApp.boot_tick = sv_bt;
    g_tab = sv_tab; g_strip_dn = sv_sdn; g_l_dn = sv_l; g_r_dn = sv_r; g_pad_dn = sv_p; g_place_dn = sv_pl2;
    for (int i = 0; i < 160; i++) { kbov::g_pressed[i] = sv_pr[i]; kbov::g_latch[i] = sv_la[i]; }
    k111_ok = false;
    gh_log("K111 selftest done alldiff=%u", alldiff);
}
static bool k111_done = false;
static void k111_stub_hook(void) {
    static unsigned last_ = 0; static double sum_ = 0, mx_ = 0; static unsigned n_ = 0;
    const unsigned now = SDL_GetTicks();
    if (last_ != 0) { const double dt = (double)(now - last_); sum_ += dt; if (dt > mx_) mx_ = dt; n_++; if (n_ % 200 == 0) gh_log("K111 hookstub n=%u avg=%.1fms max=%.1fms", n_, sum_ / (double)n_, mx_); }
    last_ = now;
}
static void k111_maybe_selftest(void) {
    if (k111_done) return; k111_done = true;
    if (!::getenv("K111_SELFTEST")) return;
    if (gApp.uitest_dir.empty()) { gh_log("K111 selftest skip (no uitest_dir)"); return; }
    k111_selftest(gApp.uitest_dir);
}
#endif
} // namespace kd

#if defined(__ANDROID__)
static GLuint g_tex = 0; static int g_tw = 0, g_th = 0; static std::vector<uint32_t> g_buf, g_up;
static kd::Lay g_lay; static bool g_err_once = false;
/* K-115: two-texture lower path. Star layer = small (640xfh) texture uploaded every
 * frame, GPU expands it (k115_star_src, same nearest rule as ov::blit_scaled).
 * UI layer (k111_ui+mask -> straight-alpha RGBA) is uploaded only when rebuilt.
 * g_buf full-composite upload is gone from the steady-state star path (menu and
 * bgfx==0 paths below keep the old single-texture upload: they redraw rarely). */
static GLuint k115_tex_star = 0, k115_tex_ui = 0;
static int k115_star_tw = 0, k115_star_th = 0, k115_ui_tw = 0, k115_ui_th = 0;
static std::vector<uint32_t> k115_fx, k115_star_up, k115_ui_up, k115_ui_tex;
static GProg k115_sp; static bool k115_sp_tried = false; static bool k115_star_old = false;
static const char * k115_star_src =
    "varying vec2 vUV;\n#ifdef VERTEX\nattribute vec2 aPos;\nattribute vec2 aUV;\nvoid main(){ gl_Position = vec4(aPos, 0.0, 1.0); vUV = aUV; }\n#endif\n"
    "#ifdef FRAGMENT\nuniform sampler2D uTex;\nuniform vec2 uSrcSize;\nuniform vec2 uOutSize;\nvoid main(){\n"
    "  vec2 h = 0.5 * uSrcSize / uOutSize;\n"
    "  vec2 s = vUV * uSrcSize - h + vec2(0.0001);\n"   /* K-325: 1-v 로 뒤집혀 비가 거꾸로 올라갔다 */
    "  vec2 src = floor(s);\n"
    "  vec2 tuv = vec2((src.x + 0.5) / uSrcSize.x, (src.y + 0.5) / uSrcSize.y);\n"
    "  gl_FragColor = vec4(texture2D(uTex, tuv).rgb, 1.0);\n}\n#endif\n";

/* K-325: 별층과 UI 층을 사각형 하나로 한 번에 칠한다(화면 전체를 두 번 칠하지 않게). 별 표본 식은 k115_star_src 와 같다. 실패하면 예전 두 번 칠하기. */
static pf_ActTex k325_at = 0; static GProg k325_sp; static bool k325_sp_tried = false;
static const char * k325_one_src =
    "varying vec2 vUV;\n#ifdef VERTEX\nattribute vec2 aPos;\nattribute vec2 aUV;\nvoid main(){ gl_Position = vec4(aPos, 0.0, 1.0); vUV = aUV; }\n#endif\n"
    "#ifdef FRAGMENT\nuniform sampler2D uTex;\nuniform sampler2D uGTex;\nuniform vec2 uSrcSize;\nuniform vec2 uOutSize;\nvoid main(){\n"
    "  vec4 ui = texture2D(uGTex, vUV);\n"
    "  vec2 src = floor(vUV * uSrcSize - 0.5 * uSrcSize / uOutSize + vec2(0.0001));\n"
    "  vec3 st = texture2D(uTex, (src + vec2(0.5)) / uSrcSize).rgb;\n"
    "  gl_FragColor = vec4(mix(st, ui.rgb, ui.a), 1.0);\n}\n#endif\n";
static volatile bool g_star = false;
static double k111_afx = 0, k111_ablit = 0, k111_acomp = 0, k111_afull = 0, k111_atex = 0, k111_aswap = 0;
static double k111_amk = 0, k111_apre = 0, k111_adraw = 0, k111_afin = 0;   /* K-115: mk/st_pre/draw/fin 5초 평균용 누적 */
static unsigned k111_anstar = 0, k111_anfull = 0, k111_admax = 0;
static unsigned k111_aw0 = 0; static uint64_t k111_ap0 = 0;
static unsigned k111_ahl = 0; static double k111_ahsum = 0, k111_ahmax = 0; static unsigned k111_ahn = 0, k111_aover = 0;
static void k111_hook_enter(unsigned now) {
    if (k111_ahl != 0) {
        const double dt = (double)(now - k111_ahl);
        k111_ahsum += dt; if (dt > k111_ahmax) k111_ahmax = dt; k111_ahn++;
        if (dt > 50.0) k111_aover++;
    }
    k111_ahl = now;
}
static void k111_hook_tail(unsigned now) {
    if (k111_aw0 == 0) { k111_aw0 = now; k111_ap0 = SDL_GetPerformanceCounter(); return; }
    if (now - k111_aw0 >= 5000u) {
        const double dt = (double)(SDL_GetPerformanceCounter() - k111_ap0) / (double)SDL_GetPerformanceFrequency();
        const unsigned gate = gApp.boot_tick ? 33u : 50u;
        gh_log("K111 perf fps=%.1f draws=%u draw_max=%ums full_avg=%.2fms(n=%u) fx=%.2fms blit=%.2fms comp=%.2fms tex=%.2fms swap=%.2fms hook_avg=%.1fms hook_max=%.1fms hook_over50=%u bgfx=%d gate=%ums hits=%u miss=%u mk=%.2fms st_pre=%.2fms draw=%.2fms fin=%.2fms oth=%.2fms",
            dt > 0 ? (double)k111_anstar / dt : 0.0, k111_anstar, k111_admax,
            k111_anfull ? k111_afull / (double)k111_anfull : 0.0, k111_anfull,
            k111_anstar ? k111_afx / (double)k111_anstar : 0.0,
            k111_anstar ? k111_ablit / (double)k111_anstar : 0.0,
            k111_anstar ? k111_acomp / (double)k111_anstar : 0.0,
            k111_anstar ? k111_atex / (double)k111_anstar : 0.0,
            k111_anstar ? k111_aswap / (double)k111_anstar : 0.0,
            k111_ahn ? k111_ahsum / (double)k111_ahn : 0.0, k111_ahmax, k111_aover,
            (int)gApp.ui_.g.bgfx, gate, kd::k111_hits, kd::k111_miss,
            k111_anstar ? k111_amk / (double)k111_anstar : 0.0,
            k111_anstar ? k111_apre / (double)k111_anstar : 0.0,
            k111_anstar ? k111_adraw / (double)k111_anstar : 0.0,
            k111_anstar ? k111_afin / (double)k111_anstar : 0.0,
            (k111_ahn ? k111_ahsum / (double)k111_ahn : 0.0) - (k111_anstar ? (k111_ablit + k111_acomp + k111_atex + k111_aswap + k111_afx + k111_amk) / (double)k111_anstar : 0.0));
        k111_afx = k111_ablit = k111_acomp = k111_afull = k111_atex = k111_aswap = 0;
        k111_amk = k111_apre = k111_adraw = k111_afin = 0;
        k111_anstar = k111_anfull = k111_admax = 0; k111_aw0 = now; k111_ap0 = SDL_GetPerformanceCounter();
        k111_ahl = now; k111_ahsum = 0; k111_ahmax = 0; k111_ahn = 0; k111_aover = 0;
    }
}

namespace kd {
/* K-268: 「게임 중」 판정 = 게스트가 떴고(boot_tick != 0) 메뉴가 닫혀 있고(!gApp.menu_open, !g_menu_on) — 이때 하단 별 효과 갱신을 멈춘다.
 * 런처(boot_tick == 0)·메뉴·일시정지(메뉴가 일시정지를 겸함)·하단만 보일 땐 예전처럼 돈다. */
static inline bool k268_game_running(void) { return gApp.boot_tick != 0 && !gApp.menu_open && !g_menu_on; }
/* K-268 측정 로그: 위 화면 루프 간격 + 에뮬 프레임/초(gApp.frames) + 게임 중 여부, 5초마다 */
static unsigned k268_ul = 0, k268_w0 = 0, k268_n = 0, k268_over = 0; static double k268_sum = 0, k268_max = 0; static unsigned long long k268_f0 = 0;
static void k268_upper(unsigned now) {
    if (k268_ul != 0) { const double dt = (double)(now - k268_ul); k268_sum += dt; if (dt > k268_max) k268_max = dt; k268_n++; if (dt > 50.0) k268_over++; }
    k268_ul = now;
    if (k268_w0 == 0) { k268_w0 = now; k268_f0 = (unsigned long long)gApp.frames; return; }
    if (now - k268_w0 >= 5000u) {
        const unsigned long long ef = (unsigned long long)gApp.frames;
        gh_log("K268 upper dt_avg=%.1fms dt_max=%.1fms over50=%u n=%u bgfx=%d game=%d emu_frames=%llu emu_fps=%.2f", k268_n ? k268_sum / (double)k268_n : 0.0, k268_max, k268_over, k268_n, (int)gApp.ui_.g.bgfx, k268_game_running() ? 1 : 0, ef, (double)(ef - k268_f0) * 1000.0 / (double)(now - k268_w0));
        k268_f0 = ef; k268_w0 = now; k268_sum = 0; k268_max = 0; k268_n = 0; k268_over = 0;
    }
}
static void hook(void) {
    k268_upper(SDL_GetTicks());
    const uint64_t hk0_ = SDL_GetPerformanceCounter(); auto kms_ = [](uint64_t a_) { return (double)(SDL_GetPerformanceCounter() - a_) * 1000.0 / (double)SDL_GetPerformanceFrequency(); }; double dm_ = 0, tm_ = 0;   /* v076zm 진단 */
    std::unique_lock<std::mutex> lk(g_mx, std::try_to_lock); if (!lk.owns_lock()) { static int nb_ = 0; if (gApp.menu_open && nb_ < 300) { nb_++; gh_log("KD hook skip (g_mx busy)"); } return; }
    struct HG_ { uint64_t t0; ~HG_() { const double ms = (double)(SDL_GetPerformanceCounter() - t0) * 1000.0 / (double)SDL_GetPerformanceFrequency(); static int n = 0; if (ms > 4.0 && n < 600) { n++; gh_log("KD hook hold %.1fms", ms); } } } hg_ = { hk0_ };
    if (!g_nw || !E.ok) return;
    void * dpy = E.GetCurrentDisplay(), * ctx = E.GetCurrentContext(), * sd = E.GetCurrentSurface(0x3059 /*EGL_DRAW*/), * sr = E.GetCurrentSurface(0x305A /*EGL_READ*/);
    if (!dpy || !ctx || !sd || !sr) return;   /* 현재 면을 못 얻으면 건드리지 않는다 */
    if (!g_surf) {
        int cid = 0; if (!E.QueryContext(dpy, ctx, 0x3028 /*EGL_CONFIG_ID*/, &cid)) return;
        const int at[] = { 0x3028, cid, 0x3038 }; void * cfg = 0; int n = 0;
        if (!E.ChooseConfig(dpy, at, &cfg, 1, &n) || n < 1) { if (!g_err_once) { g_err_once = true; gh_log("KD eglChooseConfig fail err=0x%x", E.GetError()); } return; }
        const int na[] = { 0x3038 }; g_surf = E.CreateWindowSurface(dpy, cfg, g_nw, na); g_dpy = dpy; g_cfg = cfg; g_nw_new = false;
        if (!g_surf) { if (!g_err_once) { g_err_once = true; gh_log("KD eglCreateWindowSurface fail err=0x%x", E.GetError()); } return; }
        gh_log("KD EGLSurface 생성 %dx%d cfg=%d", g_sw, g_sh, cid); g_dirty = true; g_tex = 0; g_tw = g_th = 0;
        kh_burn_lower_activity(KB_SURFACE, SDL_GetTicks());   /* K-367: 화면 자리가 새로 생겨도 켜진 채로 센다 */
    }
    if (g_sw <= 0 || g_sh <= 0) return;
    const unsigned now = SDL_GetTicks();
    k111_hook_enter(now);
    { static int pl_last_ = -1; const int pl_ = (kbov::g_padlayout * 2 + kbov::g_kbswap) * 4 + kbov::g_padmode; if (pl_last_ != pl_) { pl_last_ = pl_; g_dirty = true; } }
    { static int gr_ = -1; const int gr = k268_game_running() ? 1 : 0; if (gr_ != gr) { gr_ = gr; g_dirty = true; k111_ok = false; } }   /* K-276: 게임 중↔밖 바뀌면 다시 그림(별 있는 판↔없는 판) */
    { static int ia_ = -1; const int ia = gApp.boot_tick ? 0 : 1; if (ia_ != ia) { ia_ = ia; g_dirty = true; } }   /* v076l: 활성/비활성 바뀌면 다시 그림 */   /* v076e: 배치 바뀌면 다시 그림 */
    int burn_dx_ = 0, burn_dy_ = 0;   /* K-367: 아래 화면 미세이동 오프셋 */
    {   /* K-367: 번인 방지 - 아래 화면 끄기/깨우기/미세이동 */
        if (!g_burn.edge_init) { g_burn.edge_init = true; g_burn.prev_menu_open = gApp.menu_open; g_burn.prev_menu_on = g_menu_on; }
        else {
            if (g_menu_on != g_burn.prev_menu_on) { kh_burn_lower_activity(g_menu_on ? KB_MENU_OPEN : KB_MENU_CLOSE, now); g_dirty = true; }
            if (gApp.menu_open != g_burn.prev_menu_open) { kh_burn_lower_activity(gApp.menu_open ? KB_MENU_OPEN : KB_MENU_CLOSE, now); g_dirty = true; }
        }
        g_burn.prev_menu_open = gApp.menu_open; g_burn.prev_menu_on = g_menu_on;
        const int lt_ = kh_burn_lower_tick(now, g_touch_any);
        if (lt_ == 2) { k111_hook_tail(now); return; }   /* 꺼진 채: 다시 그리지도 스왑하지도 않고 별 틱도 멈춘다 */
        if (lt_ == 1) {   /* 방금 꺼짐: 검게 한 번만 그린다 */
            if (E.MakeCurrent(dpy, g_surf, g_surf, ctx)) { glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT); E.SwapBuffers(dpy, g_surf); E.MakeCurrent(dpy, sd, sr, ctx); if (gApp.tex_gl) glBindTexture(GL_TEXTURE_2D, gApp.tex_gl); }
            k111_hook_tail(now); return;
        }
        if (lt_ == 3) g_dirty = true;
        if (kh_burn_lower_shift_tick(now, g_touch_any)) { kh_burn_lower_offset(burn_dx_, burn_dy_); gh_log("BURN shift x=%d y=%d", burn_dx_, burn_dy_); g_dirty = true; }
        else kh_burn_lower_offset(burn_dx_, burn_dy_);
    }
    /* K-325: 별 틱 = 게임 중엔 위 화면 스왑마다(12ms 문턱 = 120Hz 패널에서도 60 상한), 런처는 위 화면 효과와 같은 50ms, 메뉴는 메뉴 스레드가 바뀔 때 알리므로 500ms. keepalive 없음(K-297). */
    { static unsigned fxl_ = 0; const unsigned step_ = g_menu_on ? 500u : gApp.boot_tick ? 12u : 50u; if (gApp.ui_.g.bgfx > 0 && now - fxl_ >= step_) { fxl_ = now; if (g_menu_on) g_dirty = true; else g_star = true; } }
    if (!g_dirty && !g_star) return;   /* K-297: keepalive 없음 — 바뀔 때(g_dirty/g_star)만 그리고 업로드·스왑 */
    bool k115_two_ = false; int k115_fh_ = 0; bool k115_ui_up_ = false; double fin_ = 0;   /* K-115: 2-텍스처 경로 상태 (tm_ 은 위 선언 재사용) */
    { const uint64_t mk0_ = SDL_GetPerformanceCounter(); if (!E.MakeCurrent(dpy, g_surf, g_surf, ctx)) { if (!g_err_once) { g_err_once = true; gh_log("KD eglMakeCurrent(아래) fail err=0x%x", E.GetError()); } return; } k111_amk += kms_(mk0_); }   /* K-115 mk: 아래 면 MakeCurrent */
    E.SwapInterval(dpy, 0);
    const int fxm_ = gApp.ui_.g.bgfx;   /* K-297: 게임 중에도 배경 효과 그대로 (K-276 게이트 제거) */
    const bool sized_ = (g_buf.size() != (size_t)g_sw * g_sh);
    if (g_menu_on) {
        if (g_dirty || sized_) { const uint64_t d0_ = SDL_GetPerformanceCounter(); calc_layout(g_lay, g_sw, g_sh, g_dens); draw_menu_panel(g_buf, g_lay); dm_ = kms_(d0_); if (dm_ > k111_admax) k111_admax = (unsigned)dm_; g_dirty = false; if (g_tex) { g_tw = 0; } }
        g_star = false;
    } else if (fxm_ <= 0) {
        if (g_dirty || sized_) { const uint64_t d0_ = SDL_GetPerformanceCounter(); calc_layout(g_lay, g_sw, g_sh, g_dens); panel_no_menu(g_buf, g_lay); dm_ = kms_(d0_); if (dm_ > k111_admax) k111_admax = (unsigned)dm_; g_dirty = false; k111_ok = false; if (g_tex) { g_tw = 0; } }
        g_star = false;
    } else {
        /* K-115: 별은 작은 텍스처로, UI 는 바뀔 때만. 매 프레임 L.WxL.H 합성+전체 업로드 없음. */
        const bool lsz_ = (g_lay.W != g_sw || g_lay.H != g_sh);   /* K-325: 이 경로는 g_buf 를 안 쓴다 — g_buf 크기(sized_)로 보면 메뉴를 한 번 열 때까지 늘 참이라 매번 UI 전체를 다시 그리고 올렸다 */
        if (g_dirty || lsz_) calc_layout(g_lay, g_sw, g_sh, g_dens);
        g_inact = !gApp.boot_tick;
        const K111Key kk_ = k111_curkey(g_lay, g_dens);
        if (g_dirty || lsz_ || !k111_ok || (int)k111_ui.size() != g_lay.W * g_lay.H || !k111_keyeq(kk_, k111_key)) {
            const uint64_t d0_ = SDL_GetPerformanceCounter(); const double rb_ = k111_rebuild(g_lay);
            dm_ = rb_; if (rb_ > k111_admax) k111_admax = (unsigned)rb_;
            k111_afull += rb_; k111_anfull++; k111_miss++;
            k111_key = kk_; k111_ok = true;
            g_dirty = false; if (g_tex) { g_tw = 0; }
            {   /* K-115: UI 텍스처(직접 알파) 재구축. 마스크 1 = UI 불투명, 0 = 별 보임 */
                const size_t n_ = (size_t)g_lay.W * g_lay.H;
                k115_ui_tex.assign(n_, 0u);
                for (size_t i = 0; i < n_; i++) k115_ui_tex[i] = k111_mask[i] ? (0xFF000000u | k111_ui[i]) : 0x00000000u;
                k115_ui_up_ = true;
            }
        } else { k111_hits++; dm_ = 0; }
        k111_apre += kms_(hk0_);   /* K-115 st_pre: 훅 진입~별 그리기 직전(면 전환+레이아웃+UI재구축 포함) */
        double tfx_ = 0, tbl_ = 0, tcp_ = 0;
        if (k115_star_old) {   /* 쉐이더 빌드 실패 폴백: 옛 CPU 합성 경로 그대로 (blit/comp 실측 유지) */
            k111_compose(g_buf, g_lay, (int)now, tfx_, tbl_, tcp_);
        } else {
            int fw_ = 0, fh_ = 0;
            k115_fx_small(k115_fx, fw_, fh_, g_lay, (int)now, tfx_);
            k115_fh_ = fh_;   /* blit/comp 는 실기 경로에서 0 (CPU 확대·합성 제거) */
        }
        k111_afx += tfx_; k111_ablit += tbl_; k111_acomp += tcp_;
        k111_adraw += tfx_ + tbl_ + tcp_;   /* K-115 draw: 그리기 전체 (신경로 = fx만) */
        if (!k115_sp_tried) { k115_sp_tried = true; if (!gl_build(k115_star_src, k115_sp, false, "k115-star")) { k115_sp.ok = false; k115_star_old = true; gh_log("K115 star shader FAIL -> old CPU path"); } }
        k115_two_ = !k115_star_old && k115_sp.ok && k115_fh_ >= 40 && k115_fh_ <= 2000;
        if (!k115_two_) {   /* 폴백·비정상 크기: 옛 합성 결과를 올림 (아래 공용 업로드 분기) */
            if (!k115_star_old) { double u1_ = 0, u2_ = 0, u3_ = 0; k111_compose(g_buf, g_lay, (int)now, u1_, u2_, u3_); k111_afx += u1_; k111_ablit += u2_; k111_acomp += u3_; k111_adraw += u1_ + u2_ + u3_; tfx_ += u1_; tbl_ += u2_; tcp_ += u3_; }
        }
        k111_anstar++; g_star = false;
    }
    if (k115_two_) {   /* K-115: 작은 별 텍스처(매 프레임) + UI 텍스처(바뀔 때만), GL 블렌딩 합성 */
        const uint64_t f0_ = SDL_GetPerformanceCounter();   /* K-115 fin: 그리기 후 GL 호출 구간 */
        if (k115_tex_star == 0) { glGenTextures(1, &k115_tex_star); glBindTexture(GL_TEXTURE_2D, k115_tex_star); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE); k115_star_tw = k115_star_th = 0; }
        glBindTexture(GL_TEXTURE_2D, k115_tex_star);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        { const uint64_t t0_ = SDL_GetPerformanceCounter();
          if (k115_star_tw != 640 || k115_star_th != k115_fh_) { glTexImage2D(GL_TEXTURE_2D, 0, GH_INTFMT, 640, k115_fh_, 0, GH_PIXFMT, GL_UNSIGNED_BYTE, gh_up(k115_fx, (size_t)640 * k115_fh_, k115_star_up)); k115_star_tw = 640; k115_star_th = k115_fh_; }
          else glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 640, k115_fh_, GH_PIXFMT, GL_UNSIGNED_BYTE, gh_up(k115_fx, (size_t)640 * k115_fh_, k115_star_up));
          tm_ = kms_(t0_); k111_atex += tm_; }
        if (k115_tex_ui == 0) { glGenTextures(1, &k115_tex_ui); glBindTexture(GL_TEXTURE_2D, k115_tex_ui); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE); k115_ui_tw = k115_ui_th = 0; }
        glBindTexture(GL_TEXTURE_2D, k115_tex_ui);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        if (k115_ui_up_ || k115_ui_tw != g_lay.W || k115_ui_th != g_lay.H) {
            const uint64_t t1_ = SDL_GetPerformanceCounter(); const size_t n_ = (size_t)g_lay.W * g_lay.H;
            if (k115_ui_tw != g_lay.W || k115_ui_th != g_lay.H) { glTexImage2D(GL_TEXTURE_2D, 0, GH_INTFMT, g_lay.W, g_lay.H, 0, GH_PIXFMT, GL_UNSIGNED_BYTE, gh_up(k115_ui_tex, n_, k115_ui_up)); k115_ui_tw = g_lay.W; k115_ui_th = g_lay.H; }
            else glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, g_lay.W, g_lay.H, GH_PIXFMT, GL_UNSIGNED_BYTE, gh_up(k115_ui_tex, n_, k115_ui_up));
            const double tu_ = kms_(t1_); tm_ += tu_; k111_atex += tu_;
        }
        glViewport(burn_dx_, -burn_dy_, g_sw, g_sh); glDisable(GL_BLEND);   /* K-367: 미세이동 (GL y는 아래가 원점) */
        if (!k325_sp_tried) { k325_sp_tried = true; k325_at = (pf_ActTex)SDL_GL_GetProcAddress("glActiveTexture"); if (!k325_at || !gl_build(k325_one_src, k325_sp, false, "k325-one")) { k325_sp.ok = false; gh_log("K325 one-pass FAIL -> two-pass"); } else gh_log("K325 one-pass OK"); }
        if (k325_sp.ok) {
            k325_at(GLP_TEXTURE0 + 1); glBindTexture(GL_TEXTURE_2D, k115_tex_ui); k325_at(GLP_TEXTURE0); glBindTexture(GL_TEXTURE_2D, k115_tex_star);
            F.UseProgram(k325_sp.p); if (k325_sp.uTex >= 0) F.Uniform1i(k325_sp.uTex, 0); if (k325_sp.uGTex >= 0) F.Uniform1i(k325_sp.uGTex, 1);
            if (k325_sp.uSrc >= 0) F.Uniform2f(k325_sp.uSrc, 640.0f, (float)k115_fh_);
            if (k325_sp.uOut >= 0) F.Uniform2f(k325_sp.uOut, (float)g_sw, (float)g_sh);
            F.BindBuffer(GL_ARRAY_BUFFER, gApp.vbo); F.EnableVertexAttribArray(0); F.EnableVertexAttribArray(1);
            F.VertexAttribPointer(0, 2, GL_FLOAT, 0, 16, (const void *)0); F.VertexAttribPointer(1, 2, GL_FLOAT, 0, 16, (const void *)8);
            glDrawArrays(GL_TRIANGLE_STRIP, 0, 4); glBindTexture(GL_TEXTURE_2D, gApp.tex_gl);
        } else if (gApp.prog_ov.ok) {   /* k115_sp.ok 는 위에서 보장 (실패면 k115_two_ 가 false) */
            glBindTexture(GL_TEXTURE_2D, k115_tex_star);   /* #5: the UI upload above left the UI texture bound */ F.UseProgram(k115_sp.p); if (k115_sp.uTex >= 0) F.Uniform1i(k115_sp.uTex, 0);
            if (k115_sp.uSrc >= 0) F.Uniform2f(k115_sp.uSrc, 640.0f, (float)k115_fh_);
            if (k115_sp.uOut >= 0) F.Uniform2f(k115_sp.uOut, (float)g_sw, (float)g_sh);
            F.BindBuffer(GL_ARRAY_BUFFER, gApp.vbo); F.EnableVertexAttribArray(0); F.EnableVertexAttribArray(1);
            F.VertexAttribPointer(0, 2, GL_FLOAT, 0, 16, (const void *)0); F.VertexAttribPointer(1, 2, GL_FLOAT, 0, 16, (const void *)8);
            glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);   /* 별층: 작은 텍스처를 GL 확대 */
            glBindTexture(GL_TEXTURE_2D, k115_tex_ui);
            glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            F.UseProgram(gApp.prog_ov.p); if (gApp.prog_ov.uTex >= 0) F.Uniform1i(gApp.prog_ov.uTex, 0);
            F.BindBuffer(GL_ARRAY_BUFFER, gApp.vbo); F.EnableVertexAttribArray(0); F.EnableVertexAttribArray(1);
            F.VertexAttribPointer(0, 2, GL_FLOAT, 0, 16, (const void *)0); F.VertexAttribPointer(1, 2, GL_FLOAT, 0, 16, (const void *)8);
            glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);   /* UI층: 불투명 마스크로 별 위에 합성 */
            glDisable(GL_BLEND); glBindTexture(GL_TEXTURE_2D, gApp.tex_gl);
        }
        fin_ = kms_(f0_); k111_afin += fin_;
    } else {
    if (g_tex == 0) { glGenTextures(1, &g_tex); glBindTexture(GL_TEXTURE_2D, g_tex); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE); g_tw = g_th = 0; }
    glBindTexture(GL_TEXTURE_2D, g_tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    { const uint64_t t0_ = SDL_GetPerformanceCounter(); glTexImage2D(GL_TEXTURE_2D, 0, GH_INTFMT, g_sw, g_sh, 0, GH_PIXFMT, GL_UNSIGNED_BYTE, gh_up(g_buf, (size_t)g_sw * g_sh, g_up)); tm_ = kms_(t0_); k111_atex += tm_; } g_tw = g_sw; g_th = g_sh;
    { const uint64_t f0_ = SDL_GetPerformanceCounter();
    glViewport(burn_dx_, -burn_dy_, g_sw, g_sh); glDisable(GL_BLEND);   /* K-367: 미세이동 (GL y는 아래가 원점) */
    if (gApp.prog_ov.ok) {
        F.UseProgram(gApp.prog_ov.p); if (gApp.prog_ov.uTex >= 0) F.Uniform1i(gApp.prog_ov.uTex, 0);
        F.BindBuffer(GL_ARRAY_BUFFER, gApp.vbo); F.EnableVertexAttribArray(0); F.EnableVertexAttribArray(1);
        F.VertexAttribPointer(0, 2, GL_FLOAT, 0, 16, (const void *)0); F.VertexAttribPointer(1, 2, GL_FLOAT, 0, 16, (const void *)8);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    }
    fin_ = kms_(f0_); k111_afin += fin_; }
    }
    { const uint64_t s0_ = SDL_GetPerformanceCounter(); E.SwapBuffers(dpy, g_surf); const double sm_ = kms_(s0_); k111_aswap += sm_; static int ln_ = 0; if ((gApp.menu_open || sm_ > 4.0) && ln_ < 3000) { ln_++; gh_log("KD lower-swap draw=%.1f tex=%.1f swap=%.1f since_hook=%.1f", dm_, tm_, sm_, kms_(hk0_)); } } g_last_post = now; { static bool lm_ = false; if (g_menu_on && !lm_) gh_log("MENULAT swap menu"); lm_ = g_menu_on; }
    { const uint64_t mk1_ = SDL_GetPerformanceCounter(); E.MakeCurrent(dpy, sd, sr, ctx); k111_amk += kms_(mk1_); }   /* K-115 mk: 위 화면 면으로 복귀 */
    glBindTexture(GL_TEXTURE_2D, gApp.tex_gl);
    k111_hook_tail(now);
}
} // namespace kd
#if defined(__ANDROID__)
static void khd_gl_hook(void) { kd::hook(); }
static bool khd_panel_on(void) { return kd::g_nw != 0; }
static bool khd_xf_ready(void) { std::lock_guard<std::mutex> lk(kd::g_mx); return kd::g_xok && kd::g_menu_on; }   /* v076zx #4822: 변환 메뉴가 이미 아래 화면에 올라 있으면 메뉴 스레드가 640x400 메뉴를 또 그릴 필요 없다 */
static void khd_menu_frame(const uint32_t * px) { std::lock_guard<std::mutex> lk(kd::g_mx); if (kd::g_menu_px.size() != (size_t)640 * 400) kd::g_menu_px.assign((size_t)640 * 400, 0u); if (!kd::g_menu_on) { g_khd_nosq = true; ov::g_khd_nobk = true; gh_log("MENULAT first menu frame"); }   /* K-097 추가3: 펼침 표시만으로 입력 장치를 터치로 바꾸지 않는다(막 켠 상태 숨김 유지). 터치로 연 메뉴는 OBTN 경로가 이미 helpdev=2 로 둔다 */
    if (!kd::g_menu_on || memcmp(kd::g_menu_px.data(), px, (size_t)640 * 400 * 4) != 0) { memcpy(kd::g_menu_px.data(), px, (size_t)640 * 400 * 4); kd::g_menu_on = true; kd::g_dirty = true; } }   /* v076m */
static void khd_menu_crop(int x, int y, int w, int h) { std::lock_guard<std::mutex> lk(kd::g_mx); if (kd::g_cx != x || kd::g_cy != y || kd::g_cw != w || kd::g_ch != h) { kd::g_cx = x; kd::g_cy = y; kd::g_cw = w; kd::g_ch = h; kd::g_dirty = true; } }   /* v076n */
static void khd_menu_render_xf(ui::Ui & U, const std::string & bw, const std::string & osd) {   /* v076w: 메뉴 스레드. 아래 화면 크기로 변환해 다시 그려 넘긴다(위 화면·640x400 경로는 그대로) */
    const int pw = kd::g_sw, ph = kd::g_sh; if (pw < 64 || ph < 64 || pw > 4096 || ph > 4096) return;
    static std::vector<uint32_t> pb; const ov::PanelXf X = U.draw_panel_xf(pb, pw, ph, U.back_arrow_panel_on(), bw, osd);   /* K-389: 아래 화면 ←는 g_khd_nobk를 보지 않음(위 화면 숨김과 분리). 패드·키·무입력=숨김 */
    std::lock_guard<std::mutex> lk(kd::g_mx);
    if (kd::g_xpx.size() != pb.size() || memcmp(kd::g_xpx.data(), pb.data(), pb.size() * 4) != 0) { kd::g_xpx = pb; kd::g_dirty = true; }
    const int aw_ = X.ax * 2 + X.aw > 120 ? X.ax * 2 + X.aw : 120, ah_ = X.ay * 2 + X.ah > 120 ? X.ay * 2 + X.ah : 120;   /* v076zc #4029-2: ← 터치 영역 ≥120x120px (그림은 그대로) */
    kd::g_xw = pw; kd::g_xh = ph; kd::g_xk = X.k; kd::g_xox = X.ox; kd::g_xoy = X.oy; kd::g_xarrow = kd::Rect{ 0, 0, aw_, ah_ }; kd::g_xarrow_on = X.arrow; if (!kd::g_xok) gh_log("MENULAT xf ready"); kd::g_xok = true;
}
static void khd_menu_end(void) { std::lock_guard<std::mutex> lk(kd::g_mx); if (kd::g_menu_on) { ov::g_khd_nobk = false; g_khd_nosq = false; kd::g_menu_on = false; kd::g_xok = false; kd::g_nav_dn = -1; kd::g_dirty = true; } }
#endif


/* ---- 메인 스레드: GFX_Events 에서 매 루프 부른다. 터치 대기열을 기존 입력 경로로 보낸다 */
#if defined(__ANDROID__)
namespace kd {
struct Own { bool on = false; int pid = 0; int type = 0; int idx = 0; unsigned t0 = 0; };   /* type: 1 키 2 줄 3 탭 4 패드 5 L 6 R 9 배열안 배치 */
static Own g_own[10];
static void place_act(bool down) {   /* K-095: 윗줄 배치 — 손 뗄 때 세트 순환, 키 입력 없음 (구 K-091 배열안 배치와 동일) */
    if (down) return;
    kbov::release_all();
    kbov::g_kset = (kbov::g_kset + 1) % 3;
    kbov::g_k39_used = 1; kbov::k39_apply(); g_dirty = true;
    gh_log("K095 배치 set=%d swap=%d (padmode=%d kbswap=%d)", kbov::g_kset, kbov::g_kswap[kbov::g_kset], kbov::g_padmode, kbov::g_kbswap);
}
static void pad_ev(int type, int pid, float bx, float by) {
    SDL_Event e; memset(&e, 0, sizeof e); e.type = type; int ww = 640, wh = 400; if (gApp.win) SDL_GetWindowSize(gApp.win, &ww, &wh); if (ww <= 0) ww = 640; if (wh <= 0) wh = 400;
    e.tfinger.touchId = 0x4B44; e.tfinger.fingerId = 7000 + pid; e.tfinger.x = bx / (float)ww; e.tfinger.y = by / (float)wh; e.tfinger.pressure = 1.0f;
    gh_tpad_finger(e);
}
static void strip_act(int i, bool down, unsigned dt) {
    if (!k_wired[i]) { if (down) gh_log("KD 줄 버튼 %d 미연결(호출 자리 못 찾음)", i); return; }
    if (down) return;
    if (i == 0) gh_ov_act(1); else if (i == 1) gh_ov_act(2); else if (i == 2) gh_ov_act(dt >= padconst::STRIP_LONG_MS ? 3 : 5); else if (i == 3) gh_ov_act(4);
    else if (i == 4) { place_act(false); }    /* K-095: 윗줄 배치 = 배열안 배치와 동일(세트 순환) */
    else if (i == 5) {   /* K-097: A·B·C 공통 위아래 = 현재 세트 위·아래 스왑 토글. K-095 C 판전환 코드는 kC_twopage 로 꺼 둠(아래, 삭제 없음) */
        if (kC_twopage && kbov::g_kset == 2) {
            kbov::release_all();
            kbov::g_cpage ^= 1;
            kbov::g_k39_used = 1; kbov::k39_apply();
            gApp.ui_.g.cpage = kbov::g_cpage;
            gApp.ui_.dirty = true;
            ui::settings_save(gApp.ui_, gApp.cfgpath);
            g_dirty = true;
            gh_log("K095 page cpage=%d", kbov::g_cpage);
        } else {
        (void)dt; kbov::g_kswap[kbov::g_kset] ^= 1;
        kbov::g_k39_used = 1; kbov::k39_apply(); g_dirty = true;
        gh_log("K097 위아래 set=%d swap=%d (padmode=%d kbswap=%d)", kbov::g_kset, kbov::g_kswap[kbov::g_kset], kbov::g_padmode, kbov::g_kbswap); } }
}
static void menu_touch(int ty, int pid, int px, int py, const Rect & img) {   /* v076p: 아래 화면 터치 → 메뉴 가상 좌표(640x400)로 바꿔 위 화면 메뉴 터치와 같은 처리기에 넘김 */
    if (img.w <= 0 || img.h <= 0) return;
    const bool pf_ = g_xok && ov::g_pause_full && g_xh > 0;   /* v076zs E: S_GAME 만이 아니라 전체 높이 틀(pb_draw)을 쓰는 모든 아래 화면(설정·세이브·디스크 …) — Hit 가 Y0*400/PH 로 놓이므로 같은 식으로 되돌림 */   /* v076zd: 일시정지 격자는 패널 전체 높이 → y 를 400 으로 눌러 환산 */
    const double vx = g_xok ? (double)(px - g_xox) / g_xk : g_cx + (double)(px - img.x) * g_cw / img.w, vy = pf_ ? (double)py * 400.0 / (double)g_xh : g_xok ? (double)(py - g_xoy) / g_xk : g_cy + (double)(py - img.y) * g_ch / img.h;   /* v076w: 변환 메뉴면 변환의 거꾸로 */
    SDL_Event e; SDL_zero(e); e.type = ty; e.tfinger.fingerId = 9000 + pid; e.tfinger.x = (float)(vx / 640.0 + 10.0); e.tfinger.y = (float)(vy / 400.0 + 10.0); e.tfinger.pressure = 1.0f;
    if (ty == SDL_FINGERUP) gh_log("KD 메뉴 탭 v=(%d,%d)", (int)vx, (int)vy);
    gh_touch_feed(e);
}
static void on_touch(const Touch & t) {
    Lay L; { std::lock_guard<std::mutex> lk(g_mx); L = g_lay; if (L.W <= 0) calc_layout(L, g_sw, g_sh, g_dens); }
    const int W = L.W > 0 ? L.W : t.vw, H = L.H > 0 ? L.H : t.vh; if (W <= 0 || H <= 0) return;
    float bx = t.vw > 0 ? t.x * (float)W / (float)t.vw : t.x, by = t.vh > 0 ? t.y * (float)H / (float)t.vh : t.y; int ix = (int)bx, iy = (int)by;
    { int ldx_ = 0, ldy_ = 0; kh_burn_lower_offset(ldx_, ldy_); bx -= (float)ldx_; by -= (float)ldy_; ix -= ldx_; iy -= ldy_; }   /* K-367: 미세이동을 빼고 자리 계산 */
    const unsigned now = SDL_GetTicks();
    const int a = t.act; /* 0 DOWN 1 UP 2 MOVE 3 CANCEL 5 PTR_DOWN 6 PTR_UP */
    int si = -1; for (int i = 0; i < 10; i++) if (g_own[i].on && g_own[i].pid == t.pid) si = i;
    if (a == 0 || a == 5) {
        if (g_burn.lower_off) {   /* K-367: 꺼진 아래 화면을 깨운 그 손짓은 글쇠·트랙패드로 안 넘긴다 (손 뗄 때까지 삼킴) */
            kh_burn_lower_activity(KB_LOWER_TOUCH, now); g_dirty = true;
            if (kh_burn_lower_touch_wakes_upper(gApp.boot_tick != 0)) { kh_burn_set_upper(false, "lower-touch-outside"); g_burn.last_upper_act = now; }   /* K-370: 게임 밖에서는 위도 같이 깬다 */
            if (si < 0) for (int i = 0; i < 10; i++) if (!g_own[i].on) { si = i; break; }
            if (si >= 0) { Own o; o.on = true; o.pid = t.pid; o.t0 = now; o.type = 10; o.idx = 0; g_own[si] = o; g_touch_any = true; }
            return;
        }
        kh_burn_lower_activity(KB_LOWER_TOUCH, now);   /* K-367: 아래 화면을 만지면 타이머를 다시 센다 */
        if (kh_burn_lower_touch_wakes_upper(gApp.boot_tick != 0)) { kh_burn_set_upper(false, "lower-touch-outside"); g_burn.last_upper_act = now; }   /* K-370 */
        if (si >= 0) return; for (int i = 0; i < 10; i++) if (!g_own[i].on) { si = i; break; } if (si < 0) return;
        ov::g_helpdev = 2; ov::g_curvis = false;   /* K-097 추가3: 아래 화면 손가락 = 마지막 입력이 터치(위 화살표 판정과 같은 상태) */
        Own o; o.on = true; o.pid = t.pid; o.t0 = now; o.type = 0;
        if (gApp.menu_open) { if (!g_menu_on) return; Rect img_, nv_[8]; menu_geo(L, img_, nv_); if (nv_[0].has(ix, iy)) { o.type = 8; o.idx = 0; g_own[si] = o; g_touch_any = true; g_nav_dn = 0; g_dirty = true; return; } o.type = 7; o.idx = 0; g_own[si] = o; g_touch_any = true; menu_touch(SDL_FINGERDOWN, t.pid, ix, iy, img_); return; }   /* v076p: 메뉴 직접 터치 */
        for (int i = 0; i < NSTRIP && !o.type; i++) if (L.strip[i].has(ix, iy)) { o.type = 2; o.idx = i; }
        if (!o.type && L.hasPlace && L.placeR.has(ix, iy)) { o.type = 9; o.idx = 0; }   /* K-091: 배열 안 배치 버튼 — 띠보다 먼저는 아니고 띠 다음, 키·패드보다 먼저 */
        if (!o.type && L.collapsed) { if (L.tabK.has(ix, iy)) { o.type = 3; o.idx = 0; } else if (L.tabP.has(ix, iy)) { o.type = 3; o.idx = 1; } }
        if (!o.type && L.big) for (int j = 0; j < L.nbig; j++) if (L.bigk[j].has(ix, iy)) { o.type = 1; o.idx = L.bigi[j]; break; }   /* v076za B1: 큰 키 */
        if (!o.type && (!L.collapsed || g_tab == 0) && (kbov::g_padmode == 0 || kbov::g_padmode == 3 || (kbov::g_padmode == 1 && kbov::g_kbswap == 1))) for (int i = 0; i < kbt::g_nkeys && i < 160; i++) if (keyrect(L, i).has(ix, iy)) { o.type = 1; o.idx = i; break; }   /* K-025: 새 배치(1,1)도 k0 키 터치 */
        if (!o.type && (!L.collapsed || g_tab == 1)) {
            if (L.pad.has(ix, iy)) o.type = 4; else if (L.bL.has(ix, iy)) o.type = 5; else if (L.bR.has(ix, iy)) o.type = 6;
        }
        if (!o.type) return;
        g_own[si] = o;
        { static int kbn_ = 0; if (kbn_ < 400) { kbn_++;   /* v076zr #4102-34: 터치 키 기록(상시, 400줄까지) */
            if (o.type == 1 && o.idx >= 0 && o.idx < kbt::g_nkeys) gh_log("KB tap %d,%d -> %s/0x%02X (idx=%d padmode=%d kbswap=%d)", ix, iy, kbt::g_keys[o.idx].label, kbt::g_keys[o.idx].scan, o.idx, kbov::g_padmode, kbov::g_kbswap);
            else if (o.type == 2) gh_log("KB tap %d,%d -> 윗줄 탭 %d", ix, iy, o.idx);
            else if (o.type == 9) gh_log("KB tap %d,%d -> 배치(배열) (padmode=%d kbswap=%d kset=%d)", ix, iy, kbov::g_padmode, kbov::g_kbswap, kbov::g_kset);
            else if (o.type == 4 || o.type == 5 || o.type == 6) gh_log("KB tap %d,%d -> %s (padmode=%d kbswap=%d)", ix, iy, o.type == 4 ? "트랙패드" : (o.type == 5 ? "L" : "R"), kbov::g_padmode, kbov::g_kbswap); } }
        switch (o.type) {
        case 1: kbov::key_down(o.idx); break;
        case 2: g_strip_dn = o.idx; strip_act(o.idx, true, 0); break;
        case 9: g_place_dn = true; place_act(true); break;   /* K-091: 누를 땐 표시만, 동작은 뗄 때 */
        case 3: g_tab = o.idx; kbov::release_all(); g_dirty = true; break;   /* K-060b #13: 탭 바꾸면 눌린 키·수식키 잠금 해제 */
        case 4: g_pad_dn = true; pad_ev(SDL_FINGERDOWN, t.pid, bx, by); break;
        case 5: g_l_dn = true; gh_ctl_fire(ctlzone::BTN_L, true); break;
        case 6: g_r_dn = true; gh_ctl_fire(ctlzone::BTN_R, true); break;
        }
        g_touch_any = true;   /* K-367: 누르고 있는 동안은 미세이동 안 함 */
        g_dirty = true; return;
    }
    if (si < 0) return;
    Own & o = g_own[si];
    if (a == 2) { if (o.type == 4) pad_ev(SDL_FINGERMOTION, t.pid, bx, by); else if (o.type == 7) { Rect img_; menu_geo(L, img_, 0); menu_touch(SDL_FINGERMOTION, t.pid, ix, iy, img_); } return; }
    if (a == 1 || a == 6 || a == 3) {
        switch (o.type) {
        case 1: kbov::key_up(o.idx); break;
        case 2: { bool inside = L.strip[o.idx].has(ix, iy) && a != 3; if (inside) strip_act(o.idx, false, now - o.t0); g_strip_dn = -1; break; }
        case 9: { bool inside = L.hasPlace && L.placeR.has(ix, iy) && a != 3; if (inside) place_act(false); g_place_dn = false; break; }   /* K-091: 손 뗄 때 세트 순환, 키 입력 없음 */
        case 7: { Rect img_; menu_geo(L, img_, 0); menu_touch(SDL_FINGERUP, t.pid, ix, iy, img_); break; }
        case 8: { Rect img_, nv_[8]; menu_geo(L, img_, nv_); g_nav_dn = -1; g_dirty = true; if (a != 3 && nv_[0].has(ix, iy)) { gh_log("KD 뒤로 버튼 -> Esc"); gh_touch_key(SDLK_ESCAPE); } break; }
        case 4: g_pad_dn = false; pad_ev(SDL_FINGERUP, t.pid, bx, by); break;
        case 5: g_l_dn = false; gh_ctl_fire(ctlzone::BTN_L, false); break;
        case 6: g_r_dn = false; gh_ctl_fire(ctlzone::BTN_R, false); break;
        }
        o.on = false; g_dirty = true;
        { bool any_ = false; for (int i = 0; i < 10; i++) if (g_own[i].on) any_ = true; g_touch_any = any_; }   /* K-367 */
    }
}
static void nav_repeat(void) {   /* v076m: ← ↑ ↓ → 누르고 있으면 반복(볼륨 슬라이더 등) */
    if (!gApp.menu_open || !g_menu_on) return; const unsigned now = SDL_GetTicks();
    for (int i = 0; i < 10; i++) if (g_own[i].on && g_own[i].type == 7 && g_own[i].idx >= 1 && g_own[i].idx <= 4 && now >= g_nav_next[i]) { gh_touch_key(k_navk[g_own[i].idx]); g_nav_next[i] = now + 110u; }
}
} // namespace kd

static void khd_pump(void) {
    std::vector<kd::Touch> q; { std::lock_guard<std::mutex> lk(kd::g_mx); q.swap(kd::g_q); } kd::nav_repeat();
    static int logn = 0;
    for (auto & t : q) { if (logn < 400) { logn++; gh_log("KD touch act=%d pid=%d x=%d y=%d view=%dx%d", t.act, t.pid, (int)t.x, (int)t.y, t.vw, t.vh); } kd::on_touch(t); }
    /* 눌림 표시(키 반전)용 레이아웃을 gl 스레드와 공유: 마지막 계산본 */
}
#endif
#else
static void khd_gl_hook(void) { kd::k111_stub_hook(); }
static bool khd_panel_on(void) { kd::k111_maybe_selftest(); return false; }
static bool khd_xf_ready(void) { return false; }
static void khd_pump(void) {}
static void khd_menu_frame(const uint32_t *) {}
static void khd_menu_end(void) {}
static void khd_menu_crop(int, int, int, int) {}
static void khd_menu_render_xf(ui::Ui &, const std::string &, const std::string &) {}   /* v076w: 아래 화면 없는 빌드 */
#endif
static bool g_khd_reg = (kbov::g_panel_fn = khd_panel_on, ui::g_ui_panel_fn = khd_panel_on, true);   /* v076c #3851 */
