/* gensei_kbov_t52f.h -- t46x 화면 키보드 오버레이 + t52f(#132) 오버레이 버튼 5개 (경로 B: 호스트가 게시 프레임 g_pub 위에 직접 합성).
 * 호스트 gensei_host.cpp 가 include (단일 번역 단위). SDL 이벤트는 모른다: 포인터는 가상 640x400 좌표로 받는다(kbov::pointer).
 * 입력층(SDL)은 호스트의 gh_kbd_event 한 함수 — 안드로이드는 그 함수만 바꾼다. 키 표 = gensei_kbtable_t46.h.
 * 눌림 상태는 이 안의 별도 집합이다 — 호스트의 g_key_down(sendkey·bootkeys·autokeys 공유 1칸)을 건드리지 않는다.
 * t52f: 버튼 줄 = [0]화면 키보드(기존 자리) [1]메뉴 [2]빠른 저장 [3]빠른 불러오기(길게) [4]배속 토글. 동작은 호스트 콜백 g_act 로. */
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdarg.h>
#include "input/kh_kbtable.h"
#include "input/kh_ctlzone.h"   /* t860: 터치 바 y 를 오버레이 줄 위로 올리는 sync_ky */

namespace kbov {
/* ---- 배치 (가상 640x400) */
static const int PX = 8, PY = 214, PW = 624, PH = 150;            /* 키보드 패널 */
static const int GX = PX + 6, GY = PY + 3;                         /* 키 격자 원점 */
static const int BX = 4, BY = 368, BW = 40, BH = 28;               /* 버튼(보이는 크기). 칸 0 = 화면 키보드 버튼 */
static const int HX = 0, HY = 364, HW = 48, HH = 36;               /* 칸 0 히트 영역(기존) */
static const int NSLOT = 7, PITCH = 44;                            /* t52f: 버튼 5칸, 피치 44 (히트 영역은 칸마다 ±2 로 빈틈 없이) */
static const unsigned LP_MS = 600, WAKE_MS = 3000, FADE_MS = 1000; /* 길게 누름 · 진하게 유지 · 옅어지는 시간 */
static const int IDLE_A = 110;                                     /* 평소 불투명도(0..255) */
enum { OV_KBD = 0, OV_MENU = 1, OV_SAVE = 2, OV_LOAD = 3, OV_BOOST = 4, OV_TBAR = 5, OV_TMODE = 6 };
enum { ACT_MENU = 1, ACT_SAVE = 2, ACT_LOAD = 3, ACT_BOOST = 4, ACT_LOADSHORT = 5, ACT_TBAR = 6, ACT_TSET = 7, ACT_TMODE = 13 };
static inline int sx(int s) { return BX + s * PITCH; }
static int g_ov_mode = 0;   /* E2R: 0 align 1 free */
static int g_ov_edge = 0;   /* E2R: 0 bottom 1 top 2 left 3 right */
static int g_ov_align = 0;  /* E2R: horiz 0 left 1 mid 2 right, vert 0 top 1 mid 2 bot */
static int g_ov_free = 0;   /* E2R: free pos 0..100 */
static const int OV_M = 4;  /* E2R: inner margin from the game screen edge */
static int g_ov_size = 1;   /* t848: 크기 0 작게(80%) 1 보통 2 크게(125%) 3 아주 크게(150%) */
static int g_ov_alpha = 1;  /* t848: 평소 진하기 0 연하게 1 보통 2 진하게 3 항상 진하게 */
static inline int ov_k(void) { static const int k[4] = { 205, 256, 320, 384 }; return k[g_ov_size < 0 ? 0 : g_ov_size > 3 ? 3 : g_ov_size]; }   /* 256 = 100% */
static inline int sc_(int v) { return v * ov_k() / 256; }
static inline int ov_len(void) { return NSLOT * sc_(BW) + (NSLOT - 1) * (sc_(PITCH) - sc_(BW)); }   /* E2R, t848 크기 */
static inline int ov_vlen(void) { return NSLOT * sc_(BH) + (NSLOT - 1) * (sc_(PITCH) - sc_(BH)); }   /* E2R, t848 크기 */
static inline int ov_base(int full, int len, int align, int free_) {   /* E2R: row start */
    if (g_ov_mode == 1) { int f = free_ < 0 ? 0 : free_ > 100 ? 100 : free_;
        return OV_M + (full - 2 * OV_M - len) * f / 100; }
    if (align <= 0) return OV_M; if (align == 1) return (full - len) / 2;
    return full - OV_M - len; }
static inline void ov_rect(int s, int & x, int & y, int & w, int & h) {   /* E2R */
    if (g_ov_edge <= 1) { int x0 = ov_base(640, ov_len(), g_ov_align, g_ov_free);
        x = x0 + s * sc_(PITCH); y = g_ov_edge == 0 ? 400 - OV_M - sc_(BH) : OV_M; w = sc_(BW); h = sc_(BH); }
    else { int y0 = ov_base(400, ov_vlen(), g_ov_align, g_ov_free);
        x = g_ov_edge == 3 ? 640 - OV_M - sc_(BW) : OV_M; y = y0 + s * sc_(PITCH); w = sc_(BW); h = sc_(BH); }
    if (x < 0) x = 0; if (y < 0) y = 0;
    if (x + w > 640) x = 640 - w; if (y + h > 400) y = 400 - h; }
static bool g_dirty = true;   /* p685 moved up (used by apply_pos) */
static inline void apply_pos(int mode, int edge, int align, int free_) {   /* E2R */
    g_ov_mode = mode; g_ov_edge = edge; g_ov_align = align; g_ov_free = free_;
    g_dirty = true; }

/* ---- 호스트가 채우는 연결 */
typedef bool (*SendFn)(int kbd, bool down);   /* true = 실제로 코어에 보냈음 */
typedef bool (*BoolFn)(void);
typedef void (*LogFn)(const char * s);
typedef void (*ActFn)(int act);
typedef unsigned (*NowFn)(void);
static SendFn g_send = 0; static BoolFn g_ibm_fn = 0, g_caps_fn = 0, g_kana_fn = 0, g_boost_fn = 0; static LogFn g_logfn = 0; static ActFn g_act = 0; static NowFn g_now = 0;
static void logf_(const char * fmt, ...) { if (!g_logfn) return; char b[256]; va_list ap; va_start(ap, fmt); vsnprintf(b, sizeof b, fmt, ap); va_end(ap); g_logfn(b); }

/* ---- 상태 */
static bool g_vis = false;            /* 키보드 보임 */
static bool g_btn_on = true;          /* 화면 키보드 버튼(칸 0) 표시(설정 kbbtn) */
static int g_cli_btn = -1;            /* 시험: --kbbtn 값(−1 = 설정을 따름) */
static bool g_ov_on = true;           /* t52f: 오버레이 버튼 줄 전체 표시(설정 ovbtn). 꺼지면 버튼은 모두 숨고 Alt+K 는 그대로 */
static bool g_ov_auto = false;        /* t848: 패드가 연결되어 있으면 버튼 줄을 숨김(설정 ovauto) */
static bool (*g_pad_fn)(void) = 0;    /* t848: 호스트가 채움 - 실제 패드가 연결돼 있는가 */
static int g_topctl = -1;               /* v076c #3851: 위 화면 조작 표시 -1 자동(아래 조작판 켜짐=끔, 꺼짐=켬) 0 끔 1 켬 */
static bool (*g_panel_fn)(void) = 0;    /* v076c: 아래 화면 조작판이 켜져 있는가(호스트가 채움) */
static bool g_row_off = false;   /* K-420: the simple touch layout is in use, its one menu button replaces the row */
static inline bool ov_on(void) { return !g_row_off && g_ov_on && !(g_ov_auto && g_pad_fn && g_pad_fn()) && !(g_panel_fn && g_panel_fn() && g_topctl <= 0); }   /* v076k: 아래 조작판이 켜져 있으면 위 버튼 줄 숨김(위 화면 조작 표시를 「켬」으로 두면 보임) */
static int g_kbswap = 0;   /* v076zq #4102-28/29: 아래 화면 키보드 배치 0 = 트랙패드 아래·키 위(기본 B) 1 = 트랙패드 위·키 아래(A). settings.ini kbswap */
static int g_padmode = 0;   /* v076k: 아래 화면 배치 0 = 배치1(키보드+트랙패드+L·R) 1 = 배치2(키보드 없음, 트랙패드 위·L·R 아래) (K-025: kbswap=1 과 함께면 새 배치 — 트랙패드+L·R 위, 키 2줄 아래) */
static int g_padlayout = 0;   /* v076e: 아래 화면 배치 0 트랙패드 있음 1 없음 (설정 반영은 state_io.h) */
static int g_kset = 0;   /* K-039: 아래 화면 세트 0=A(풀배열+트랙패드·L/R) 1=B(간단 2줄) 2=C(예전 풀배열). 배치 버튼 짧게 누름으로 순환. 런타임만(저장 없음) */
static int g_kswap[3] = { 0, 0, 0 };   /* K-039: 세트별 위·아래 스왑 기억. A=kswap[0]→kbswap, B=kswap[1]→키 위/아래 뒤집기, C=kswap[2]→kbswap(키 위/아래 앵커) */
static int g_k39_used = 0;   /* K-039: 배치 버튼을 한 번이라도 눌렀으면 1 — 이후 설정 다시 읽어도 k39 배치를 유지(저장 없음) */
static int g_cpage = 0;   /* K-095: C 두 판 중 보이는 판 0=1판 1=2판. 설정에 저장해 다음 실행에도 유지 */
static inline void k39_apply(void) {   /* K-039: (kset,kswap) → (padmode,kbswap). 호출 뒤 kd::g_dirty=true 필요(호출처가) */
    if (g_kset == 1) { g_padmode = 1; g_kbswap = 1; }   /* B: K-025 2줄. 위/아래 뒤집기는 calc_layout 이 g_kset/g_kswap[1] 로 직접 */
    else if (g_kset == 2) { g_padmode = 3; g_kbswap = g_kswap[2] ? 1 : 0; }   /* K-097: C = 초창기 풀배열(위)+트랙패드·L/R(아래). 스왑=위·아래 뒤집기(A와 같은 의미). K-095 두 판은 kd::kC_twopage 로 꺼 둠 */
    else { g_padmode = 0; g_kbswap = g_kswap[0] ? 1 : 0; }   /* A: 풀배열+트랙패드·L/R. 스왑=kbswap(키 위↔패드 위) */
}
static bool (*g_hwin_fn)(void) = 0;    /* v076c: 패드·물리 키보드가 연결돼 있는가 */
static unsigned g_topctl_flash = 0;     /* v076c: 숨김 중 화면을 만지면 잠깐 다시 보임(만료 ms) */
static inline bool topctl_on(void) { const bool pn = g_panel_fn && g_panel_fn(); const bool want = g_topctl < 0 ? !pn : g_topctl != 0; if (!want) return false; if (g_hwin_fn && g_hwin_fn()) return g_topctl_flash && SDL_GetTicks() < g_topctl_flash; return true; }
static inline int idle_a(void) { static const int a[4] = { 60, 110, 180, 255 }; return a[g_ov_alpha < 0 ? 0 : g_ov_alpha > 3 ? 3 : g_ov_alpha]; }
static int g_cli_ov = -1;             /* 시험: --ovbtn 값 */
static bool g_force_strong = false;   /* 시험: --ovstrong (항상 진하게) */
static int g_down_slot = -1;          /* 누르고 있는 칸 */
static unsigned g_wake_t = 0; static bool g_lp_on = false, g_lp_fired = false; static unsigned g_lp_t0 = 0; static bool g_lastboost = false;
static int g_lp_slot = OV_LOAD;   /* t862e: 길게 누름 대상 칸(빠른 불러오기·터치 키 표시) */
static bool g_pressed[160];                           /* 키 index → 눌림(일반·토글) */
static bool g_latch[160];                             /* 수식키 잠금 */
static bool g_sent[160];                              /* 코어에 실제로 down 을 보냈는가 */
static int g_cnt[512];                                /* KBD 값별 down 개수(같은 KBD 가 둘 이상 겹치지 않게) */
struct Ptr { bool act; int key; };                    /* key: −1 키 없음(빈틈), −2 키보드 버튼(칸 0), −10−s 버튼 칸 s(1..4), ≥0 키 index */
static Ptr g_p[4] = { { false, -1 }, { false, -1 }, { false, -1 }, { false, -1 } };
static bool g_lastcaps = false, g_lastkana = false; static bool g_lasttb = false; static BoolFn g_tbar_fn = 0; static BoolFn g_tmode_fn = 0; static bool g_lasttm = false;   /* t860: 터치 키 표시 상태 */
static uint32_t g_img[640 * 400];                     /* 가상 640x400 ARGB (알파 = 상위 바이트) */

static inline unsigned now_(void) { return g_now ? g_now() : 0u; }
static inline int key_x(int i) { return GX + kbt::g_keys[i].x4 * (kbt::KB_UNIT_PX / 4); }
static inline int key_y(int i) { return GY + kbt::g_keys[i].row * kbt::KB_UNIT_PX; }
static inline int key_w(int i) { return kbt::g_keys[i].w4 * (kbt::KB_UNIT_PX / 4) - 2; }
static inline int key_h(int i) { return kbt::g_keys[i].rows * kbt::KB_UNIT_PX - 2; }
static inline bool in_rect(int x, int y, int rx, int ry, int rw, int rh) { return x >= rx && x < rx + rw && y >= ry && y < ry + rh; }
static inline void sync_ky(void) { int ny = (ov_on() && g_ov_edge == 0) ? 400 - OV_M - sc_(BH) - 4 - ctlzone::KEY_H : ctlzone::KEY_Y; if (ny != ctlzone::g_key_y) { ctlzone::g_key_y = ny; g_dirty = true; } }   /* t860 #2071: 오버레이 줄(아래)과 터치 바가 겹치지 않게 바를 위로 */
static bool slot_shown(int s) { return ov_on() && (s != OV_KBD || g_btn_on); }
static int slot_at(int x, int y) {   /* E2R: same ov_rect as draw */
    if (!ov_on()) return -1;   /* E2R: bounds come from ov_rect */
    for (int s = 0; s < NSLOT; s++) { if (!slot_shown(s)) continue;   /* E2R */
        int rx, ry, rw, rh; ov_rect(s, rx, ry, rw, rh); bool hz = g_ov_edge <= 1;
        int ex = hz ? 2 : 4, ey = hz ? 4 : 2; if (hz && s == 0) { rx -= 2; rw += 2; }
        if (x >= rx - ex && x < rx + rw + ex && y >= ry - ey && y < ry + rh + ey) return s; }
    return -1;
}
static inline bool in_btn(int x, int y) { return slot_at(x, y) >= 0; }
static inline bool in_panel(int x, int y) { return g_vis && in_rect(x, y, PX, PY, PW, PH); }
static bool in_ui(int x, int y) { return in_btn(x, y) || in_panel(x, y); }
static bool any_owned(void) { for (int i = 0; i < 4; i++) if (g_p[i].act) return true; return false; }
static bool active(void) { return g_vis || ov_on() || any_owned(); }
static void wake(void) { g_wake_t = now_(); }
static int find_label(const char * lbl, int nth = 0) { for (int i = 0; i < kbt::g_nkeys; i++) if (!strcmp(kbt::g_keys[i].label, lbl)) { if (nth-- == 0) return i; } return -1; }
static bool key_center(int i, int & vx, int & vy) { if (i < 0 || i >= kbt::g_nkeys) return false; vx = key_x(i) + key_w(i) / 2; vy = key_y(i) + key_h(i) / 2; return true; }
static int hit_key(int vx, int vy) { for (int i = 0; i < kbt::g_nkeys; i++) if (in_rect(vx, vy, key_x(i), key_y(i), key_w(i), key_h(i))) return i; return -1; }
static int kbd_of(int i) { const kbt::Key & k = kbt::g_keys[i]; bool ibm = g_ibm_fn ? g_ibm_fn() : false; return (ibm && k.kbd_ibm >= 0) ? k.kbd_ibm : k.kbd; }

/* 코어로 보내기: 같은 KBD 값은 0→1 일 때만 down, 1→0 일 때만 up */
static void send_key(int i, bool down) {
    int kv = kbd_of(i); if (kv < 0 || kv >= 512) return;
    if (down) {
        if (g_cnt[kv] == 0 && g_send) { g_sent[i] = g_send(kv, true); }
        else if (g_cnt[kv] == 0) g_sent[i] = false; else g_sent[i] = true;
        if (g_sent[i]) g_cnt[kv]++;
    } else {
        if (g_sent[i]) { if (--g_cnt[kv] == 0 && g_send) g_send(kv, false); g_sent[i] = false; }
    }
    logf_("key=%s kbd=%d scan=0x%02X %s%s", kbt::g_keys[i].label, kv, kbt::g_keys[i].scan, down ? "down" : "up", (down && !g_sent[i]) ? " (미전송: never_map 또는 부팅 전)" : "");
    g_dirty = true;
}
static void release_all(void) {
    int n = 0;
    for (int i = 0; i < kbt::g_nkeys && i < 160; i++) { if (g_sent[i]) { send_key(i, false); n++; } g_pressed[i] = false; g_latch[i] = false; }
    for (int i = 0; i < 4; i++) { g_p[i].act = false; g_p[i].key = -1; }
    g_down_slot = -1; g_lp_on = false; g_lp_fired = false; g_dirty = true;
    if (n) logf_("release_all: %d키 해제", n);
}
static void set_visible(bool v) {
    if (g_vis == v) return;
    if (!v) release_all();
    g_vis = v; g_dirty = true;
    logf_("키보드 %s (ibm배열=%d caps=%d kana=%d)", v ? "켬" : "끔", g_ibm_fn ? (int)g_ibm_fn() : -1, g_caps_fn ? (int)g_caps_fn() : -1, g_kana_fn ? (int)g_kana_fn() : -1);
}
static void key_down(int i) {
    const kbt::Key & k = kbt::g_keys[i];
    if (k.kind == kbt::K_MOD) {   /* 탭 잠금 / 재탭 해제 */
        if (!g_latch[i]) { g_latch[i] = true; send_key(i, true); } else { g_latch[i] = false; send_key(i, false); }
    } else { g_pressed[i] = true; send_key(i, true); }
}
static void key_up(int i) {
    const kbt::Key & k = kbt::g_keys[i];
    if (k.kind == kbt::K_MOD) return;
    g_pressed[i] = false; send_key(i, false);
}
static bool (*g_pickfn)(int) = 0;   /* t863: 터치 배치 편집이 키를 고르는 중이면 호스트가 채운 함수가 키 index 를 받고 true 를 돌려줌(그 키는 코어로 안 보냄) */
static const char * slot_name(int s) { return s == OV_MENU ? "menu" : s == OV_SAVE ? "save" : s == OV_LOAD ? "load" : s == OV_BOOST ? "boost" : s == OV_TBAR ? "tbar" : s == OV_TMODE ? "tmode" : "kbd"; }
/* 빠른 불러오기 길게 누름: 호스트 메인 루프가 매 프레임 부른다 */
static void tick(void) {
    if (g_lp_on && !g_lp_fired && now_() - g_lp_t0 >= LP_MS) {
        g_lp_fired = true;
        if (g_lp_slot == OV_TBAR) { logf_("OVBTN tbar 길게 눌림 %u ms -> 터치 설정 창", now_() - g_lp_t0); if (g_act) g_act(ACT_TSET); }
        else { logf_("OVBTN load 길게 눌림 %u ms -> 실행", now_() - g_lp_t0); if (g_act) g_act(ACT_LOAD); }
        g_dirty = true;
    }
}
/* 포인터: phase 0 누름 · 1 뗌 · 2 이동. (vx,vy) = 가상 640x400 좌표. true = 소비(게임으로 안 감) */
static bool pointer(int id, int phase, int vx, int vy) {
    if (id < 0 || id >= 4) return false;
    wake();   /* 마우스가 움직이거나 터치가 있으면 몇 초 진하게 */
    Ptr & p = g_p[id];
    if (phase == 0) {
        int s = slot_at(vx, vy);
        if (s >= 0) {
            p.act = true; p.key = s == OV_KBD ? -2 : -10 - s; g_down_slot = s; g_dirty = true;
            if (s == OV_LOAD || s == OV_TBAR) { g_lp_slot = s; g_lp_on = true; g_lp_fired = false; g_lp_t0 = now_(); logf_("OVBTN %s 누름", slot_name(s)); }
            return true;
        }
        if (g_vis && in_panel(vx, vy)) { int k = hit_key(vx, vy); p.act = true; p.key = k; if (k >= 0) { if (g_pickfn && g_pickfn(k)) p.key = -1; else key_down(k); } g_dirty = true; return true; }
        return false;
    }
    if (!p.act) return false;
    if (phase == 2) return true;
    if (p.key == -2) { if (slot_at(vx, vy) == OV_KBD) set_visible(!g_vis); g_down_slot = -1; }
    else if (p.key <= -11) {
        int s = -10 - p.key; bool inside = slot_at(vx, vy) == s; g_down_slot = -1;
        if (s == OV_TBAR) { const bool fired_ = g_lp_fired; g_lp_on = false; if (fired_) inside = false; }   /* t862e: 길게 눌러 설정 창이 열렸으면 뗄 때 켬/끔 안 함 */
        if (s == OV_LOAD) {
            if (g_lp_on && !g_lp_fired && inside) { logf_("OVBTN load 짧게 누름 %u ms -> 동작 안 함", now_() - g_lp_t0); if (g_act) g_act(ACT_LOADSHORT); }
            g_lp_on = false;
        } else if (inside) { logf_("OVBTN %s 눌림 -> 실행", slot_name(s)); if (g_act) g_act(s == OV_MENU ? ACT_MENU : s == OV_SAVE ? ACT_SAVE : s == OV_TBAR ? ACT_TBAR : s == OV_TMODE ? ACT_TMODE : ACT_BOOST); }
    }
    else if (p.key >= 0) key_up(p.key);
    p.act = false; p.key = -1; g_dirty = true; return true;
}

}   /* namespace kbov */
