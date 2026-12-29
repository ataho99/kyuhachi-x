/* app/kh_burn.h -- K-367: 번인 방지. 아래 화면 끄기(안드로이드 패널)·위 화면 어둡기(메뉴 한정)·픽셀 미세이동.
 * 판정 순수 함수(시간·플래그만으로 계산)를 한곳에 모아 자체 검사 가능하게 떼어 둔다. 상태는 이 파일의 정적 변수에 둔다(한 TU).
 * SDL·gApp·gh_log 는 이 헤더보다 먼저 포함된 것들을 쓴다(gensei_host.cpp: SDL.h → kh_ui.h → state.h 뒤). */
#pragma once
#include <stdlib.h>

/* ---- 순수 판정 ---- */
static inline int kh_burn_timeout_ms_of(int burnmin, int burnsec_test) {
    if (burnsec_test > 0) return burnsec_test * 1000;
    return burnmin == 1 ? 60000 : burnmin == 2 ? 180000 : burnmin == 3 ? 600000 : 0;
}
static inline int kh_burn_shift_interval_ms_of(int burnmin, int burnsec_test) {
    (void)burnmin;
    return burnsec_test > 0 ? burnsec_test * 1000 : 60000;   /* K-367 3-1: 1분에 한 칸 */
}
static inline bool kh_burn_lower_should_off(int timeout_ms, bool enabled, bool touching, unsigned now, unsigned last_act) {
    if (!enabled || timeout_ms <= 0 || touching) return false;
    return (unsigned)(now - last_act) >= (unsigned)timeout_ms;   /* unsigned 뺄셈이라 시계 한 바퀴를 넘어도 맞다 */
}
enum KhBurnSrc { KB_LOWER_TOUCH = 0, KB_GAME_PAD, KB_GAME_KEY, KB_MENU_OPEN, KB_MENU_CLOSE, KB_MENU_INPUT, KB_OUTSIDE_INPUT, KB_RESUME, KB_SURFACE, KB_COUNT };
static inline bool kh_burn_lower_touch_wakes_upper(bool in_game) { return !in_game; }   /* K-370: 게임 밖에서 아래를 만지면 위도 같이 깬다. 게임 중(메뉴 포함)은 아래만 */
static inline bool kh_burn_lower_wakes(int src, bool game_running, bool in_game_menu, bool lower_menu_on) {
    (void)game_running;
    switch (src) {
    case KB_LOWER_TOUCH: return true;
    case KB_GAME_PAD: case KB_GAME_KEY: return false;   /* 게임 중 패드·글쇠는 아래 화면을 깨우지 않는다 */
    case KB_MENU_OPEN: case KB_MENU_CLOSE: return true;
    case KB_MENU_INPUT: return true;    /* 아래 화면에 메뉴가 떠 있을 때의 아무 입력 */
    case KB_OUTSIDE_INPUT: return true; /* 게임 밖의 아무 입력 */
    case KB_RESUME: case KB_SURFACE: return true;
    default: return false;
    }
}
static inline int kh_burn_tri(int step) {   /* 가운데→+4→가운데→-4→가운데 (16단계 한 바퀴) */
    static const int T[16] = { 0, 1, 2, 3, 4, 3, 2, 1, 0, -1, -2, -3, -4, -3, -2, -1 };
    int s = step % 16; if (s < 0) s += 16; return T[s];
}
static const char * kh_burn_src_name(int src) {
    static const char * const N[KB_COUNT] = { "touch", "gamepad", "gamekey", "menu_open", "menu_close", "menu_input", "outside", "resume", "surface" };
    return (src >= 0 && src < KB_COUNT) ? N[src] : "?";
}

/* ---- 상태 ---- */
struct KhBurnState {
    bool init = false;
    unsigned last_upper_act = 0, last_lower_act = 0, shift_epoch = 0;
    bool upper_dim = false, lower_off = false;
    bool drawn_dim = false; int drawn_step = -1;   /* 위 화면: 마지막으로 그린 어둡기·미세이동 단계 */
    int lower_step = 0; unsigned lower_step_last = 0; bool lower_step_init = false;
    bool prev_menu_open = false, prev_menu_on = false, edge_init = false;
};
static KhBurnState g_burn;
static inline void kh_burn_init(unsigned now) {
    if (g_burn.init) return; g_burn.init = true;
    g_burn.last_upper_act = now; g_burn.last_lower_act = now; g_burn.shift_epoch = now;
}
static inline bool kh_burn_enabled(void) { return gApp.ui_.g.burnmin > 0; }
static inline int kh_burn_timeout_ms(void) { return kh_burn_timeout_ms_of(gApp.ui_.g.burnmin, gApp.ui_.g.burnsec_test); }
static inline int kh_burn_shift_interval_ms(void) { return kh_burn_shift_interval_ms_of(gApp.ui_.g.burnmin, gApp.ui_.g.burnsec_test); }

/* ---- 아래 화면 ---- */
static inline void kh_burn_lower_activity(int src, unsigned now) {
    kh_burn_init(now);
    const bool game_running = gApp.boot_tick != 0 && !gApp.menu_open;
    const bool wakes = kh_burn_lower_wakes(src, game_running, gApp.menu_open, false);
    if (!wakes) return;
    if (g_burn.lower_off) { g_burn.lower_off = false; gh_log("BURN lower on why=%s", kh_burn_src_name(src)); }
    g_burn.last_lower_act = now;
}
/* tick: 0=무변화 1=지금 꺼짐(검게 한 번 그릴 것) 2=꺼진 채로 있음(그리지 말 것) 3=지금 켜짐(다시 그릴 것) */
static inline int kh_burn_lower_tick(unsigned now, bool touching) {
    kh_burn_init(now);
    if (!kh_burn_enabled()) {
        if (g_burn.lower_off) { g_burn.lower_off = false; gh_log("BURN lower on why=off-setting"); return 3; }
        return 0;
    }
    if (g_burn.lower_off) return 2;
    if (kh_burn_lower_should_off(kh_burn_timeout_ms(), true, touching, now, g_burn.last_lower_act)) {
        g_burn.lower_off = true; gh_log("BURN lower off why=timeout"); return 1;
    }
    return 0;
}
/* 아래 화면 미세이동 단계 전진(손가락이 닿아 있으면 옮기지 않고 다음 간격으로 미룬다). 반환: 이번에 단계가 바뀜 */
static inline bool kh_burn_lower_shift_tick(unsigned now, bool touching) {
    kh_burn_init(now);
    if (!kh_burn_enabled()) { g_burn.lower_step = 0; g_burn.lower_step_init = false; return false; }
    const unsigned iv = (unsigned)kh_burn_shift_interval_ms();
    if (!g_burn.lower_step_init) { g_burn.lower_step_init = true; g_burn.lower_step_last = now; g_burn.lower_step = 0; return false; }
    if ((unsigned)(now - g_burn.lower_step_last) < iv) return false;
    g_burn.lower_step_last = now;
    if (touching) return false;
    g_burn.lower_step++; return true;
}
static inline void kh_burn_lower_offset(int & dx, int & dy) {
    if (!kh_burn_enabled()) { dx = dy = 0; return; }
    dx = kh_burn_tri(g_burn.lower_step); dy = kh_burn_tri(g_burn.lower_step + 4);
}

/* ---- 위 화면 어둡기 ---- */
static inline bool kh_burn_upper_blocked(void) {
    const ui::Ui & U = gApp.ui_;
    if (U.scr == ui::S_YN) return true;         /* 사용자가 답해야 하는 창 */
    if (U.diag_wait) return true;               /* 진단 대기 중 */
    return false;
}
static inline void kh_burn_set_upper(bool on, const char * why) {
    if (g_burn.upper_dim == on) return;
    g_burn.upper_dim = on;
    gh_log("BURN upper %s why=%s", on ? "dim" : "on", why);
}
static inline bool kh_burn_upper_should(unsigned now) {
    kh_burn_init(now);
    if (!kh_burn_enabled()) return false;
    if (gApp.boot_tick) return false;           /* 게임 중·게임 중 메뉴에서는 절대 안 건드린다 */
    if (kh_burn_upper_blocked()) return false;
    return (unsigned)(now - g_burn.last_upper_act) >= (unsigned)kh_burn_timeout_ms();
}
static inline void kh_burn_upper_eval(unsigned now) {
    if (kh_burn_upper_should(now)) kh_burn_set_upper(true, "timeout");
    else if (g_burn.upper_dim) kh_burn_set_upper(false, kh_burn_upper_blocked() ? "blocked" : (gApp.boot_tick ? "game" : "off"));
}
static inline void kh_burn_lower_from_ui_input(unsigned now) {
    if (!gApp.boot_tick) kh_burn_lower_activity(KB_OUTSIDE_INPUT, now);
    else if (gApp.menu_open) kh_burn_lower_activity(KB_MENU_INPUT, now);
}
/* Ui::key 앞단: 어둡기 켜져 있으면 깨우고 삼킨다(true). 꺼져 있으면 활동 시각만 갱신한다. */
static bool kh_burn_upper_key(void) {
    const unsigned now = SDL_GetTicks(); kh_burn_init(now);
    if (!kh_burn_enabled()) return false;
    if (g_burn.upper_dim) {
        kh_burn_set_upper(false, "key");
        g_burn.last_upper_act = now;
        kh_burn_lower_from_ui_input(now);
        return true;
    }
    g_burn.last_upper_act = now;
    kh_burn_lower_from_ui_input(now);
    return false;
}
static bool kh_burn_upper_pointer(void) {
    const unsigned now = SDL_GetTicks(); kh_burn_init(now);
    if (!kh_burn_enabled()) return false;
    if (g_burn.upper_dim) {
        kh_burn_set_upper(false, "pointer");
        g_burn.last_upper_act = now;
        kh_burn_lower_from_ui_input(now);
        return true;
    }
    g_burn.last_upper_act = now;
    kh_burn_lower_from_ui_input(now);
    return false;
}
/* SDL 이벤트 앞단 (GFX_Events·런처 루프 공용): 위 화면 깨움 삼킴 여부와 아래 화면 깨움을 처리한다.
 * 반환 true = 이 이벤트는 삼켰다(깨운 그 입력). */
static inline bool kh_burn_sdl_activity(const SDL_Event & e) {
    const unsigned now = SDL_GetTicks(); kh_burn_init(now);
    const bool down = e.type == SDL_KEYDOWN || e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_FINGERDOWN || e.type == SDL_CONTROLLERBUTTONDOWN || e.type == SDL_JOYBUTTONDOWN;
    const bool motion = e.type == SDL_MOUSEMOTION || e.type == SDL_FINGERMOTION;
    if (e.type == SDL_APP_WILLENTERFOREGROUND || e.type == SDL_APP_DIDENTERFOREGROUND) {
        kh_burn_lower_activity(KB_RESUME, now);
        g_burn.drawn_dim = !g_burn.upper_dim; g_burn.drawn_step = -999;   /* 다음 그림에서 다시 그리게 */
        return false;
    }
    if (!down && !motion) return false;
    if (!kh_burn_enabled()) return false;
    if (g_burn.upper_dim) {
        if (gApp.boot_tick) return false;   /* 어둡기는 게임 밖에서만 켜지므로 여기 닿지 않는다 */
        const char * why = e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEMOTION ? "mouse" : e.type == SDL_FINGERDOWN || e.type == SDL_FINGERMOTION ? "touch" : (e.type == SDL_CONTROLLERBUTTONDOWN || e.type == SDL_JOYBUTTONDOWN) ? "pad" : "key";
        kh_burn_set_upper(false, why);
        g_burn.last_upper_act = now;
        kh_burn_lower_from_ui_input(now);
        return true;
    }
    g_burn.last_upper_act = now;
    if (down) kh_burn_lower_from_ui_input(now);
    return false;
}

/* ---- 위 화면 미세이동 ---- */
static inline int kh_burn_upper_step(unsigned now) {
    kh_burn_init(now);
    if (!kh_burn_enabled()) return -1;
    const unsigned iv = (unsigned)kh_burn_shift_interval_ms();
    return (int)((unsigned)(now - g_burn.shift_epoch) / iv);
}
static inline void kh_burn_shift_for_rect(int dw, int dh, int x, int y, int rw, int rh, int & dx, int & dy) {
    dx = dy = 0;
    if (!kh_burn_enabled() || rw <= 0 || rh <= 0) return;
    const int st = kh_burn_upper_step(SDL_GetTicks());
    int ox = kh_burn_tri(st), oy = kh_burn_tri(st + 4);
    const int l = x, r = dw - (x + rw), t = y, b = dh - (y + rh);
    dx = ox < -l ? -l : ox > r ? r : ox;
    dy = oy < -t ? -t : oy > b ? b : oy;
}
/* 런처 스킵 최적화 우회 판정: 어둡기 상태나 미세이동 단계가 마지막으로 그린 것과 다르면 그릴 것 */
static inline bool kh_burn_upper_needs_draw(unsigned now) {
    kh_burn_upper_eval(now);
    if (g_burn.upper_dim != g_burn.drawn_dim) return true;
    return kh_burn_upper_step(now) != g_burn.drawn_step;
}
static inline void kh_burn_upper_mark_drawn(unsigned now) {
    g_burn.drawn_dim = g_burn.upper_dim;
    g_burn.drawn_step = kh_burn_upper_step(now);
}
/* 헤드리스 게임에서 미세이동 단계 기록용 (GL 스레드가 없을 때 gh_frame_hook 이 부른다): 원본 오프셋만 */
static inline void kh_burn_log_shift_raw(unsigned now) {
    if (!kh_burn_enabled()) return;
    const int st = kh_burn_upper_step(now);
    static int last_st_ = -9999;
    if (st == last_st_) return;
    last_st_ = st;
    gh_log("BURN shift x=%d y=%d", kh_burn_tri(st), kh_burn_tri(st + 4));
}

/* ---- 자체 검사 (합격 4) ---- */
static inline int kh_burn_selftest(void) {
    int pass = 0, total = 0;
    auto ck = [&](bool ok, const char * nm) { total++; if (ok) pass++; else gh_log("BURN selftest FAIL %s", nm); };
    ck(!kh_burn_lower_should_off(1000, true, true, 5000, 0), "touching-blocks-off");
    ck(kh_burn_lower_should_off(1000, true, false, 5000, 0), "timeout-off");
    ck(!kh_burn_lower_should_off(1000, true, false, 999, 0), "not-yet");
    ck(!kh_burn_lower_should_off(0, false, false, 999999, 0), "disabled");
    ck(!kh_burn_lower_should_off(100, true, false, 5u, 0xFFFFFFF0u), "wrap-before");
    ck(kh_burn_lower_should_off(100, true, false, 200u, 0xFFFFFFF0u), "wrap-after");
    ck(!kh_burn_lower_wakes(KB_GAME_PAD, true, false, false), "game-pad-no-wake");
    ck(!kh_burn_lower_wakes(KB_GAME_KEY, true, false, false), "game-key-no-wake");
    ck(kh_burn_lower_wakes(KB_MENU_OPEN, true, false, false), "menu-open-wakes");
    ck(kh_burn_lower_wakes(KB_MENU_CLOSE, true, false, false), "menu-close-wakes");
    ck(kh_burn_lower_wakes(KB_MENU_INPUT, true, true, true), "menu-input-wakes");
    ck(kh_burn_lower_wakes(KB_OUTSIDE_INPUT, false, false, false), "outside-wakes");
    ck(kh_burn_lower_wakes(KB_RESUME, true, false, false), "resume-wakes");
    ck(kh_burn_lower_wakes(KB_SURFACE, true, false, false), "surface-wakes");
    ck(kh_burn_lower_wakes(KB_LOWER_TOUCH, true, false, false), "touch-wakes");
    ck(kh_burn_lower_touch_wakes_upper(false), "lower-touch-outside-wakes-upper");   /* K-370 */
    ck(!kh_burn_lower_touch_wakes_upper(true), "lower-touch-ingame-upper-stays");   /* K-370 */
    ck(kh_burn_tri(0) == 0 && kh_burn_tri(4) == 4 && kh_burn_tri(8) == 0 && kh_burn_tri(12) == -4 && kh_burn_tri(16) == 0, "tri");
    gh_log("BURN selftest pass=%d/%d", pass, total);
    return pass;
}
static inline void kh_burn_maybe_selftest(void) {
    static bool done_ = false; if (done_) return; done_ = true;
    if (!getenv("KH_BURN_SELFTEST")) return;
    kh_burn_selftest();
}
