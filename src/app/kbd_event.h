/* app/kbd_event.h -- S9b: keyboard overlay glue, key/game events. Moved unchanged from gensei_host.cpp lines 672-840 (as of t54t). Included in place; single translation unit. */
/* E(t858): + ctlzone(kbm) 앞단. 기본 입력(키보드·게임패드) 경로는 무수정. */
/* E2(t858): + K_TAB(12번째 칸) 전송 · 눌림 미러(ctlzone::g_down + kbov::g_dirty) · 그리기 가시 훅(gh_ctl_visible). 그 외 E 로직 무변경. */
#include "input/kh_ctlzone.h"
#if defined(__ANDROID__)
/* t85: min key-hold table (key id < 256); gh_kbhold_tick() is called every frame from gfx_events.h */
static unsigned gh_kbhold_down[256]; static bool gh_kbhold_pend[256]; static unsigned gh_kbhold_due[256];
static void gh_kbhold_tick(void) { unsigned now = SDL_GetTicks(); for (int i = 0; i < 256; i++) if (gh_kbhold_pend[i] && (int)(now - gh_kbhold_due[i]) >= 0) { gh_kbhold_pend[i] = false; gh_kbhold_down[i] = 0; gh_kb_addkey((KBD_KEYS)i, false); } }
#endif
/* ---- 키보드 → PC-98 */
static KBD_KEYS gh_sdlkey(SDL_Keycode k) {
    static const KBD_KEYS L[26] = { KBD_a, KBD_b, KBD_c, KBD_d, KBD_e, KBD_f, KBD_g, KBD_h, KBD_i, KBD_j, KBD_k, KBD_l, KBD_m, KBD_n, KBD_o, KBD_p, KBD_q, KBD_r, KBD_s, KBD_t, KBD_u, KBD_v, KBD_w, KBD_x, KBD_y, KBD_z };
    static const KBD_KEYS N[10] = { KBD_0, KBD_1, KBD_2, KBD_3, KBD_4, KBD_5, KBD_6, KBD_7, KBD_8, KBD_9 };
    static const KBD_KEYS F[9] = { KBD_f1, KBD_f2, KBD_f3, KBD_f4, KBD_f5, KBD_f6, KBD_f7, KBD_f8, KBD_f9 };
    if (k >= SDLK_a && k <= SDLK_z) return L[k - SDLK_a];
    if (k >= SDLK_0 && k <= SDLK_9) return N[k - SDLK_0];
    if (k >= SDLK_F1 && k <= SDLK_F9) return F[k - SDLK_F1];
    switch (k) {
    case SDLK_RETURN: case SDLK_KP_ENTER: return KBD_enter; case SDLK_ESCAPE: return KBD_esc; case SDLK_BACKSPACE: return KBD_backspace; case SDLK_TAB: return KBD_tab; case SDLK_SPACE: return KBD_space;
    case SDLK_UP: return KBD_up; case SDLK_DOWN: return KBD_down; case SDLK_LEFT: return KBD_left; case SDLK_RIGHT: return KBD_right;
    case SDLK_INSERT: return KBD_insert; case SDLK_DELETE: return KBD_delete; case SDLK_HOME: return KBD_home; case SDLK_END: return KBD_end; case SDLK_PAGEUP: return KBD_pageup; case SDLK_PAGEDOWN: return KBD_pagedown;
    case SDLK_CAPSLOCK: return KBD_capslock; case SDLK_LSHIFT: return KBD_leftshift; case SDLK_RSHIFT: return KBD_rightshift; case SDLK_LCTRL: return KBD_leftctrl; case SDLK_RCTRL: return KBD_rightctrl;
    case SDLK_MINUS: return KBD_minus; case SDLK_EQUALS: return KBD_equals; case SDLK_LEFTBRACKET: return KBD_leftbracket; case SDLK_RIGHTBRACKET: return KBD_rightbracket;
    case SDLK_SEMICOLON: return KBD_semicolon; case SDLK_QUOTE: return KBD_quote; case SDLK_COMMA: return KBD_comma; case SDLK_PERIOD: return KBD_period; case SDLK_SLASH: return KBD_slash;
    case SDLK_BACKSLASH: return KBD_backslash; case SDLK_BACKQUOTE: return KBD_grave;
    case SDLK_KP_0: return KBD_kp0; case SDLK_KP_1: return KBD_kp1; case SDLK_KP_2: return KBD_kp2; case SDLK_KP_3: return KBD_kp3; case SDLK_KP_4: return KBD_kp4; case SDLK_KP_5: return KBD_kp5;
    case SDLK_KP_6: return KBD_kp6; case SDLK_KP_7: return KBD_kp7; case SDLK_KP_8: return KBD_kp8; case SDLK_KP_9: return KBD_kp9;
    case SDLK_KP_PLUS: return KBD_kpplus; case SDLK_KP_MINUS: return KBD_kpminus; case SDLK_KP_MULTIPLY: return KBD_kpmultiply; case SDLK_KP_DIVIDE: return KBD_kpdivide; case SDLK_KP_PERIOD: return KBD_kpperiod;   /* K-422 */
    default: return KBD_NONE;
    }
}
/* ---- t46x: 화면 키보드(경로 B) 호스트 글루 — SDL 입력층은 이 블록뿐이다(안드로이드는 이 블록만 교체). 키 표 = gensei_kbtable.h, 상태·그리기 = gensei_kbov.h */
extern bool pc98_force_ibm_layout; extern bool pc98_caps(void); extern bool pc98_kana(void);
static bool gh_kb_send(int k, bool d) {   /* 코어로 보냄. 부팅 전·never_map 키는 보내지 않는다(기존 gh_game_event 와 같은 조건) */
    KBD_KEYS kk = (KBD_KEYS)k;
    if (!gApp.boot_tick || kk == KBD_NONE) return false;
    if ((int)kk < 256 && kh_never[(int)kk]) return false;
    gh_kb_addkey(kk, d); gApp.kbsent_total++; if (gApp.ui_.scr == ui::S_OSK) gApp.kbsent_text++; return true;
}
static bool gh_kb_ibm(void) { return pc98_force_ibm_layout; }
static bool gh_kb_caps(void) { return pc98_caps(); }
static bool gh_kb_kana(void) { return pc98_kana(); }
static void gh_kb_log(const char * s) { gh_log("KBOV %s", s); }
static void gh_apply_settings(const ui::Settings & s, bool vol);   /* v076k: state_io.h 뒤쪽에 정의 */
/* t52f (#132): 오버레이 버튼 동작. 빠른 저장·불러오기는 Alt+F5 / Alt+F9 와 같은 슬롯 1, 배속은 ScrollLock 과 같은 토글 */
static void gh_ov_act(int a) {
    if (a == 5) { gh_osd(phr_("길게 누르세요"), 1500); gh_log("OVBTN load 짧게 누름 -> 동작 안 함 (「길게 누르세요」 표시)"); return; }
    if (!gApp.boot_tick) { gh_log("OVBTN act=%d 무시 (아직 부팅 전)", a); return; }
    if (a == 1) { gApp.menu_req = true;
#if defined(__ANDROID__)
        ov::g_helpdev = 2; ov::g_curvis = false;   /* t862e: 오버레이 ≡ 버튼(터치)으로 연 메뉴는 열 때부터 안내 장치 = 터치 */
#endif
        gh_log("OVBTN menu -> g_menu_req"); }
    else if (a == 2) { std::string p = gh_slot_path(); bool ok = gh_do_save(p, false); gh_log("OVBTN save quick %s", ok ? "OK" : "FAIL"); gh_osd(ok ? phr_("퀵 슬롯에 저장했습니다") : phr_("저장에 실패했습니다"), 2000); }
    else if (a == 3) { std::string p = gh_slot_path(true); bool ok = gh_do_load(p); gh_log("OVBTN load quick %s", ok ? "OK" : "FAIL"); gh_osd(ok ? std::string(phr_("퀵 슬롯을 불러왔습니다")) : gh_load_fail_msg(phr_("불러오기에 실패했습니다")), ok || g_load_why_.empty() ? 2000 : 9000); }
    else if (a == 6) { ui::Ui & U_ = gApp.ui_; U_.g.touchbar = U_.g.touchbar ? 0 : 1; ui::settings_save(U_, gApp.cfgpath); kbov::g_dirty = true; gh_log("OVBTN tbar -> touchbar=%d (settings.ini 저장)", U_.g.touchbar); gh_osd(U_.g.touchbar ? phr_("터치 키 켜짐") : phr_("터치 키 꺼짐"), 1500); }   /* t860 #2068 */
    else if (a == 7) { gApp.tset_req = true; gApp.menu_req = true; ov::g_helpdev = 2; ov::g_curvis = false; gh_log("OVBTN tbar 길게 -> 터치 설정 창 요청 (g_menu_req)"); }
    else if (a == 4) { gApp.boost_tog = !gApp.boost_tog; gh_boost_update(); gh_log("OVBTN boost toggle -> tog=%d on=%d", (int)gApp.boost_tog, (int)gApp.boost_on); }
    else if (a == 8 || a == 9) { gApp.menu_goto = a == 8 ? 1 : 2; gApp.menu_req = true;   /* v076k 치트(8)·디스크(9) */
#if defined(__ANDROID__)
        ov::g_helpdev = 2; ov::g_curvis = false;
#endif
        gh_log("OVBTN %s -> menu_goto=%d", a == 8 ? "cheat" : "disk", gApp.menu_goto); }
    else if (a == 10 || a == 11) {   /* v076k 볼륨 ▲▼: BGM·효과음·음성을 함께 0..8 안에서 ±1 */
        ui::Ui & U_ = gApp.ui_; const int d_ = a == 10 ? 1 : -1; const int gi_ = gApp.cur_game;
        auto adj_ = [&](ui::Settings & s_) { s_.bgm = s_.bgm + d_ < 0 ? 0 : s_.bgm + d_ > 8 ? 8 : s_.bgm + d_; s_.se = s_.se + d_ < 0 ? 0 : s_.se + d_ > 8 ? 8 : s_.se + d_; s_.vo = s_.vo + d_ < 0 ? 0 : s_.vo + d_ > 8 ? 8 : s_.vo + d_; };
        adj_(U_.g); if (gi_ >= 0 && U_.ovm[gi_]) adj_(U_.t[gi_]);
        ui::settings_save(U_, gApp.cfgpath); const ui::Settings es_ = U_.effective(gi_); gh_apply_settings(es_, true);
        char b_[16]; snprintf(b_, sizeof b_, " %d/8", es_.bgm); gh_osd(std::string(phr_("볼륨")) + b_, 1200); gh_log("OVBTN volume %s -> bgm=%d se=%d vo=%d", a == 10 ? "up" : "down", es_.bgm, es_.se, es_.vo); }
    else if (a == 13) {   /* K-241: 터치 방식 전환 (트랙패드 <-> 직접 탭), 작품별로 기억(fbit 56 tmouse) */
        ui::Ui & U_ = gApp.ui_; const int gi_ = gApp.cur_game; const int nv_ = U_.effective(gi_).tmouse ? 0 : 1;
        if (gi_ >= 0 && gi_ < ui::Ui::MAXG) { U_.sync_t(gi_); U_.t[gi_].tmouse = nv_; U_.ov_set(gi_, U_.ovm[gi_] | ui::Ui::fbit_of("tmouse")); } else U_.g.tmouse = nv_;
        ui::settings_save(U_, gApp.cfgpath); gh_apply_settings(U_.effective(gi_), false); kbov::g_dirty = true;
        gh_log("OVBTN tmode -> tmouse=%d game=%d (작품별 저장)", nv_, gi_);
        gh_osd(std::string(nv_ ? phr_("터치: 직접 탭") : phr_("터치: 트랙패드")) + (gApp.mouse_game ? "" : " (이 게임은 마우스 미사용)"), 1800); }
    else if (a == 12) { ui::Ui & U_ = gApp.ui_; { const int pm_ = U_.g.padmode, sw_ = U_.g.kbswap; if (pm_ == 0 && sw_ == 0) U_.g.kbswap = 1; else if (pm_ == 0) { U_.g.kbswap = 0; U_.g.padmode = 2; } else if (pm_ == 2) U_.g.padmode = 1; else if (pm_ == 1 && sw_ == 0) U_.g.kbswap = 1; else { U_.g.kbswap = 0; U_.g.padmode = 0; } }   /* v076zq #4102-28 + K-025: 키 위(기본) → 트랙패드 위 → 큰 키 → 패드만 → 패드 위+키 2줄 → 키 위 */ kbov::g_padmode = U_.g.padmode; kbov::g_kbswap = U_.g.kbswap; kbov::g_dirty = true; ui::settings_save(U_, gApp.cfgpath); gh_log("OVBTN layout K025 -> padmode=%d kbswap=%d (settings.ini 저장)", U_.g.padmode, U_.g.kbswap); }   /* v076k 배치 전환 */
}
static bool gh_ov_boostlit(void) { return gApp.boost_on; }
static bool gh_ov_tmodelit(void) { return gh_tmouse_eff != 0; }   /* K-241 */
static bool gh_ov_tbarlit(void) { return gApp.ui_.g.touchbar != 0; }   /* t860 */
static unsigned gh_ov_now(void) { return (unsigned)SDL_GetTicks(); }
static bool g_kb_inited = (kbov::g_send = gh_kb_send, kbov::g_ibm_fn = gh_kb_ibm, kbov::g_caps_fn = gh_kb_caps, kbov::g_kana_fn = gh_kb_kana, kbov::g_logfn = gh_kb_log, kbov::g_act = gh_ov_act, kbov::g_boost_fn = gh_ov_boostlit, kbov::g_tbar_fn = gh_ov_tbarlit, kbov::g_tmode_fn = gh_ov_tmodelit, kbov::g_now = gh_ov_now, true);
static void gh_kb_cursor(void) {   /* 키보드가 보이는 동안은 커서를 보이게(전체화면 마우스 클릭용). 끄면 원래대로 */
    if (!gApp.win) return;
    if (kbov::g_vis) { if (gApp.kb_prevcur < 0) gApp.kb_prevcur = SDL_ShowCursor(SDL_QUERY) == SDL_ENABLE ? 1 : 0; SDL_ShowCursor(SDL_ENABLE); }
    else if (gApp.kb_prevcur >= 0) { SDL_ShowCursor(gApp.kb_prevcur ? SDL_ENABLE : SDL_DISABLE); gApp.kb_prevcur = -1; }
}
static void gh_kb_toggle(void) { kbov::set_visible(!kbov::g_vis); gh_kb_cursor(); gh_osd(kbov::g_vis ? ts3::g_show ? T("자판 단추를 누르면 꺼집니다") : phr_("화면 키보드 켜짐 (Alt+K 로 끔)") : phr_("화면 키보드 꺼짐"), 1500); }
/* 빌드 5a: 패드 버튼에 배정한 큐하치 기능 (kh_input12 가 부른다). 메뉴가 열려 있거나 부팅 전이면 무시, 배속 누름의 놓기는 항상 받는다 */
static void gh_next_disk(void) {   /* build 5a-2: next disk of the swap list (drive B if it holds a disk, else A) */
    ui::Ui & U = gApp.ui_; const int gi = gApp.cur_game;
    if (gi < 0 || gi >= (int)U.games.size()) return;
    auto fit = gApp.fdfiles.find(U.games[gi].id);
    if (fit == gApp.fdfiles.end() || fit->second.size() < 2) { gh_osd(phr_("pad_nodisk"), 2500); return; }
    const int slot = U.games[gi].cur_fd[1].empty() ? 0 : 1; const int n = (int)fit->second.size(); int idx = -1;
    for (int i = 0; i < n && i < (int)U.games[gi].fds.size(); i++) if (U.games[gi].fds[i] == U.games[gi].cur_fd[slot]) idx = i;
    const int nx = (idx + 1) % n;
    const bool ok = kh88_on() ? kh88_menu_swap(slot, fit->second[nx].c_str()) : gh_attach(slot, fit->second[nx].c_str(), true);   /* K-404: 88 은 엔진 안에서 */
    if (ok && nx < (int)U.games[gi].fds.size()) U.games[gi].cur_fd[slot] = U.games[gi].fds[nx];
    gh_log("DISKSWAP(pad) drive=%c idx=%d %s", slot ? 'B' : 'A', nx, ok ? "OK" : "FAIL");
    gh_osd(ok ? std::string(slot ? "B" : "A") + std::string(" ") + phr_("pad_drv") + std::string(" ") + (nx < (int)U.games[gi].fds.size() ? U.games[gi].fds[nx] : std::string()) : std::string(phr_("pad_swapfail")), 3000);
}
static void gh_pad_fn(int fn, bool d) {
    static const char * const NM[FN_N] = { "-", "menu", "boost_hold", "boost_toggle", "quick_save", "quick_load", "osk", "screenshot", "next_disk", "fps" };
    gh_log("PADFN %s %s", fn > 0 && fn < FN_N ? NM[fn] : "?", d ? "down" : "up");
    if (fn == FN_BOOST_HOLD) { if (d && (gApp.menu_open || !gApp.boot_tick)) return; gApp.boost_hold = d; gh_boost_update(); return; }
    if (!d || gApp.menu_open || !gApp.boot_tick) return;
    switch (fn) {
    case FN_MENU: gApp.menu_req = true; break;
    case FN_BOOST_TOG: gApp.boost_tog = !gApp.boost_tog; gh_boost_update(); break;
    case FN_QSAVE: gh_ov_act(2); break;
    case FN_QLOAD: gh_ov_act(3); break;
    case FN_OSK: gh_kb_toggle(); break;
    case FN_SHOT: gApp.scr_req = true; break;
    case FN_NEXTDISK: gh_next_disk(); break;
    case FN_FPS: gh_fps_toggle(); break;
    default: break;
    }
}
static bool g_padfn_inited = (kh_fn_hook = gh_pad_fn, true);
static bool gh_kb_geom(int & ww, int & wh, int & dw, int & dh, int & rx, int & ry, int & rw, int & rh) {   /* 창 ↔ 화면 표시 사각형: GL 스레드와 같은 gl_rect 로 계산(곡면 왜곡은 반영하지 않음) */
    if (!gApp.win || gApp.fbw <= 0 || gApp.fbh <= 0) return false;
    SDL_GetWindowSize(gApp.win, &ww, &wh); SDL_GL_GetDrawableSize(gApp.win, &dw, &dh);
    if (ww <= 0 || wh <= 0 || dw <= 0 || dh <= 0) return false;
    gl_rect(dw, dh, gApp.fbw, gApp.fbh, gh_fit_eff(), rx, ry, rw, rh); return rw > 0 && rh > 0;
}
static bool gh_ov_geom(int & ww, int & wh, int & dw, int & dh, int & rx, int & ry, int & rw, int & rh) {   /* t848: 오버레이 틀(16:10 이어도 4:3 틀). 셰이더 적용 모드(kbshader)는 오버레이가 프레임에 구워져 그림과 같이 움직이므로 그림 사각형 그대로 */
    if (!gh_kb_geom(ww, wh, dw, dh, rx, ry, rw, rh)) return false;
    if ((gh_fit_eff() == FIT_1610 || gh_fit_eff() == FIT_43) && !gApp.kbshader) gl_ovrect(dw, dh, gh_fit_eff(), rx, ry, rw, rh, rx, ry, rw, rh);   /* K-245: 4:3 위 붙이기도 같은 틀 */
    return rw > 0 && rh > 0;
}
static bool gh_kb_curved(void) { return (int)gApp.shader == (int)SH_CRT && (int)gApp.fit != (int)FIT_INT && gApp.curve > 0.0f && gApp.kbshader != 0; }   /* GL 스레드와 같은 조건: crt 셰이더 + 곡면 > 0 (정수배는 nearest 로 바뀌어 곡면 없음) */
static void gh_kb_warp(double & u, double & v) {   /* 화면 uv(0..1) → 프레임 uv. pc98_crt_t42.glsl 의 warp() 와 같은 식 */
    double c = (double)gApp.curve, px = u * 2.0 - 1.0, py = v * 2.0 - 1.0; double nx = px * (1.0 + py * py * c), ny = py * (1.0 + px * px * c * 1.33); u = nx * 0.5 + 0.5; v = ny * 0.5 + 0.5;
}
static bool gh_kb_win2virt(int mx, int my, int & vx, int & vy) {   /* t848: 오버레이 틀 기준 */
    int ww, wh, dw, dh, rx, ry, rw, rh; if (!gh_ov_geom(ww, wh, dw, dh, rx, ry, rw, rh)) return false;
    double u = ((double)mx * dw / ww - rx) / rw, v = ((double)my * dh / wh - ry) / rh;
    if (gh_kb_curved()) gh_kb_warp(u, v);   /* 곡면: 화면 위치 → 셰이더가 읽는 프레임 위치(오버레이도 같은 프레임에 그려져 같이 휜다) */
    vx = (int)(u * 640.0 + (u < 0 ? -0.5 : 0.5)); vy = (int)(v * 400.0 + (v < 0 ? -0.5 : 0.5)); return true;
}
static bool gh_menu_win2virt(int mx, int my, int & vx, int & vy) {   /* t48b: 메뉴 프레임(640x400, 창 맞춤 gl_rect) 위의 창 좌표 → 가상 좌표. 곡면이면 셰이더 warp 와 같은 식 */
    if (!gApp.win) return false; int ww = 0, wh = 0, dw = 0, dh = 0, rx, ry, rw, rh; SDL_GetWindowSize(gApp.win, &ww, &wh); SDL_GL_GetDrawableSize(gApp.win, &dw, &dh);
    if (ww <= 0 || wh <= 0 || dw <= 0 || dh <= 0) return false;
    gl_rect(dw, dh, 640, 400, gh_fit_eff(), rx, ry, rw, rh); if (rw <= 0 || rh <= 0) return false;
    double u = ((double)mx * dw / ww - rx) / rw, v = ((double)my * dh / wh - ry) / rh;
    if ((int)gApp.shader == (int)SH_CRT && (int)gApp.fit != (int)FIT_INT && gApp.curve > 0.0f) gh_kb_warp(u, v);
    vx = (int)(u * 640.0 + (u < 0 ? -0.5 : 0.5)); vy = (int)(v * 400.0 + (v < 0 ? -0.5 : 0.5)); if (gh_menu_sq()) vx = gh_menu_ux(vx); return true;
}
static bool gh_kb_virt2win(int vx, int vy, int & wx, int & wy) {   /* 시험 전용 역변환: 곡면이면 warp 의 역을 고정점 반복으로 푼다 */
    int ww, wh, dw, dh, rx, ry, rw, rh; if (!gh_ov_geom(ww, wh, dw, dh, rx, ry, rw, rh)) return false;
    double qu = vx / 640.0, qv = vy / 400.0, u = qu, v = qv;
    if (gh_kb_curved()) { for (int it = 0; it < 40; it++) { double a = u, b = v; gh_kb_warp(a, b); u -= (a - qu); v -= (b - qv); } }
    wx = (int)((rx + u * rw) * ww / dw + 0.5); wy = (int)((ry + v * rh) * wh / dh + 0.5); return true;
}
/* 마우스 이벤트 → 오버레이. 숨김 상태(+버튼 꺼짐)면 0건 소비. 보임 상태에서도 패널·버튼 영역 밖은 false(게임으로 그대로 감 — 마우스 게임도 같은 규칙, 대장방 판정 #1169 5⒝) */
static bool gh_kbd_event(const SDL_Event & e) {
    if (gApp.headless || !gApp.win || !gApp.use_gl || !gApp.boot_tick || gApp.menu_open || (gApp.loading && !gApp.noload)) return false;
    int ph, mx, my;
    bool fin = false; static bool fown = false;   /* t147: 손가락 좌표로 직접 판정 + 소비한 터치의 마우스 에코는 삼킨다 */
    if (e.type == SDL_FINGERDOWN || e.type == SDL_FINGERUP || e.type == SDL_FINGERMOTION) { int ww0 = 640, wh0 = 400; SDL_GetWindowSize(gApp.win, &ww0, &wh0); ph = e.type == SDL_FINGERDOWN ? 0 : e.type == SDL_FINGERUP ? 1 : 2; mx = (int)(e.tfinger.x * (float)ww0); my = (int)(e.tfinger.y * (float)wh0); fin = true; }
    else if ((e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEBUTTONUP) && e.button.which == SDL_TOUCH_MOUSEID && fown) { if (e.type == SDL_MOUSEBUTTONUP) fown = false; return true; }
    else if (e.type == SDL_MOUSEMOTION && e.motion.which == SDL_TOUCH_MOUSEID && fown) return true;
    else if (e.type == SDL_MOUSEBUTTONDOWN) { ph = 0; mx = e.button.x; my = e.button.y; }
    else if (e.type == SDL_MOUSEBUTTONUP) { ph = 1; mx = e.button.x; my = e.button.y; }
    else if (e.type == SDL_MOUSEMOTION) { ph = 2; mx = e.motion.x; my = e.motion.y; }
    else return false;
    kbov::wake();   /* t52f: 마우스가 움직이거나 터치가 있으면 버튼 줄을 몇 초 진하게 */
    if (!kbov::active()) return false;
    if (!fin && gApp.relmouse && !kbov::g_vis && !kbov::any_owned()) return false;   /* 마우스 가둠 중(키보드 숨김)에는 창 좌표를 믿을 수 없다 → 버튼 사용 불가, Alt+K·메뉴로 켠다 */
    int vx = -1000, vy = -1000; if (!gh_kb_win2virt(mx, my, vx, vy) && !kbov::any_owned()) return false;
    if (e.type == SDL_MOUSEBUTTONDOWN && e.button.which == SDL_TOUCH_MOUSEID && kbov::in_ui(vx, vy) && !(ctlzone::key_at(vx, vy) >= 0 && ctlzone::show())) return true;   /* K-422: a finger comes as a mouse press first and as a finger right after. Taking both pressed the key twice and let it go once, so it stayed down */
    int btn = (e.type == SDL_MOUSEMOTION || fin) ? SDL_BUTTON_LEFT : e.button.button;
    if (btn != SDL_BUTTON_LEFT) { bool in = kbov::in_ui(vx, vy); if (in && ph != 2) { gApp.kb_cons++; return true; } return false; }
    { int bk_ = ctlzone::key_at(vx, vy); if (ph == 0 && bk_ >= 0 && ctlzone::show()) { if (kbov::in_ui(vx, vy)) gh_log("TAPOWNER 겹침 x=%d y=%d -> 터치 바 키 %d (오버레이 건너뜀)", vx, vy, bk_); return false; } }   /* t860 #2085: 바가 맨 위에 그려지므로 겹친 자리는 바가 받는다(한 번의 터치 = 한 곳) */
    bool c = kbov::pointer(0, ph, vx, vy);
    if (fin) { if (ph == 0) fown = c; static int fl = 0; if (ph == 0 && fl < 40) { fl++; gh_log("KHA ov finger x=%d y=%d v=(%d,%d) relmouse=%d -> %s (%d/40)", mx, my, vx, vy, (int)gApp.relmouse, c ? "overlay" : "passthrough", fl); } if (ph == 1) fown = fown && c; }
    if (ph != 2) { if (c) gApp.kb_cons++; else gApp.kb_pass++; }
    return c;
}
/* ---- virtual pad glue (window-space side bands): same actions as a real pad via the shared bindings */
static void gh_vpad_fire(int b, bool d) {
    static const KBD_KEYS K[4] = { KBD_up, KBD_down, KBD_left, KBD_right };
    static const char * W[vpad::NB] = { "VPAD UP", "VPAD DOWN", "VPAD LEFT", "VPAD RIGHT", "VPAD O", "VPAD X", "VPAD SELECT", "VPAD START" };
    gh_log("VPAD %s %s", W[b], d ? "down" : "up");
    if (b < 4) kh_key(K[b], d, W[b]);
    else kh_bind_fire(b == vpad::B_O ? PB_EAST : b == vpad::B_X ? PB_SOUTH : b == vpad::B_SEL ? PB_BACK : PB_START, d, W[b]);
}
static bool g_vpad_inited = (vpad::g_fire = gh_vpad_fire, true);
static bool gh_ov_padconn(void) { return !kh_pads.empty(); }   /* t848: 패드 연결 시 오버레이 숨김 */
static bool g_ovpad_inited = (kbov::g_pad_fn = gh_ov_padconn, true);
static bool g_hwkey_seen = false;   /* v076c #3851: 물리 키보드 키 이벤트가 한 번이라도 왔는가(화면 키보드는 SDL 키 이벤트를 만들지 않음) */
static bool gh_hwin(void) {   /* K-420: a keyboard or a phone's sensor key can pass for a pad; one with neither an X button nor a stick is not one */
    if (g_hwkey_seen) return true; for (auto & p : kh_pads) if (p.second && (SDL_GameControllerHasButton(p.second, SDL_CONTROLLER_BUTTON_X) || SDL_GameControllerHasAxis(p.second, SDL_CONTROLLER_AXIS_LEFTX))) return true; return false; }
static bool g_hwin_inited = (kbov::g_hwin_fn = gh_hwin, true);
static bool gh_vpad_update(vpad::Geo & g, int & ww, int & wh, int & dw, int & dh) {   /* decides whether the pad is shown and active */
    bool ok = !(gApp.headless || !gApp.win || !gApp.use_gl || !gApp.boot_tick || gApp.menu_open || (gApp.loading && !gApp.noload));
    if (ok && gApp.ui_.g.touchui == 0) ok = false;   /* K-420 */
    if (ok && !kbov::topctl_on()) ok = false;   /* v076c #3851: 위 화면 조작 표시 */
    if (ok && vpad::g_mode == 0) ok = false;
    if (ok && vpad::g_mode == 2 && (!kh_pads.empty() || SDL_GetNumTouchDevices() <= 0)) ok = false;   /* auto: touch screen and no real pad */
    int rx = 0, ry = 0, rw = 0, rh = 0;
    if (ok) ok = gh_kb_geom(ww, wh, dw, dh, rx, ry, rw, rh);
    if (ok) { vpad::layout(dw, dh, rx, rw, g); ok = g.on; }
    vpad::g_show = ok ? 1 : 0;
    static int lastk = -1; int gk = ok ? (dw * 7 + dh * 13 + rx * 17 + rw * 19 + 1) : 0;   // log only when geometry or visibility changes
    if (gk != lastk) {
        lastk = gk;
        if (ok) gh_log("VPAD geo dw=%d dh=%d fx=%d fw=%d START=(%d,%d) O=(%d,%d)", dw, dh, rx, rw,
                       g.r[vpad::B_START].x + g.r[vpad::B_START].w / 2, g.r[vpad::B_START].y + g.r[vpad::B_START].h / 2,
                       g.r[vpad::B_O].x + g.r[vpad::B_O].w / 2, g.r[vpad::B_O].y + g.r[vpad::B_O].h / 2);
        else gh_log("VPAD hidden");
    }
    if (!ok) vpad::release_all();
    return ok;
}
/* ---- t862a: 터치 배치 엔진 연결(창 좌표, 키보드 모드). 키 전송은 gh_ctl_fire(kh_touch[]) 를 나중에 tlay::g_fire 로 잇는다 */
static void gh_tlay_paths(void) {   /* t862c: 배치 저장 파일(설정 폴더) · 공유 파일(안드로이드 /sdcard/Kyuhachi, 윈도 exe 폴더) */
    std::string cp = std::string(gApp.cfgpath); size_t k = cp.find_last_of("/\\"); std::string dir = k == std::string::npos ? std::string("") : cp.substr(0, k + 1);
    snprintf(tlay::g_path, sizeof tlay::g_path, "%stouchlay.ini", dir.c_str());
    snprintf(tlay::g_expath2, sizeof tlay::g_expath2, "%stouchlay_share.ini", dir.c_str());
#if defined(__ANDROID__)
    snprintf(tlay::g_expath, sizeof tlay::g_expath, "/sdcard/Kyuhachi/touchlay_share.ini");
#else
    snprintf(tlay::g_expath, sizeof tlay::g_expath, "%s\\touchlay_share.ini", std::string(gApp.exedir).c_str());
#endif
}
#include "tsimple_host.h"
static bool gh_tlay_update(tlay::Geo & g, int & ww, int & wh, int & dw, int & dh) {
    bool ok = !(gApp.headless || !gApp.win || !gApp.use_gl || !gApp.boot_tick || gApp.menu_open || (gApp.loading && !gApp.noload));
    if (ok && !kbov::topctl_on()) ok = false;   /* v076c #3851: 위 화면 조작 표시 */
    if (ok && gh_ts_on()) ok = false;   /* K-420 */
    if (ok && gApp.ui_.g.touchbar == 0) ok = false;
    if (ok && vpad::g_show) ok = false;   /* 기존 가상 패드(옆 띠)가 켜져 있으면 양보 */
    if (ok && SDL_GetNumTouchDevices() <= 0) ok = false;
    int rx = 0, ry = 0, rw = 0, rh = 0;
    if (ok) ok = gh_kb_geom(ww, wh, dw, dh, rx, ry, rw, rh);
    if (ok) { if (!tlay::g_path[0]) gh_tlay_paths(); tlay::g_curmode = TLAY_MODE(); if (dw != tlay::g_curw || dh != tlay::g_curh) tlay::load_layout(dw, dh); tlay::layout(dw, dh, TLAY_MODE(), TLAY_DIR(), g); ok = g.on; }
    tlay::g_show = ok ? 1 : 0;
    static int lastk = -1; int gk = ok ? (dw * 7 + dh * 13 + (TLAY_MODE() * 2 + TLAY_DIR()) * 29 + 1) : 0;
    if (gk != lastk) { lastk = gk; if (ok) gh_log("TLAY geo dw=%d dh=%d dir=%d UP=(%d,%d) SPC=(%d,%d)", dw, dh, gApp.ui_.g.touchdir, g.r[tlay::T_UP].x, g.r[tlay::T_UP].y, g.r[tlay::T_SPACE].x, g.r[tlay::T_SPACE].y); else gh_log("TLAY hidden"); }
    if (!ok) { tlay::release_all(); tlay::g_edit = 0; tlay::g_pick = 0; }
    return ok;
}
static void gh_tlay_tick(void) { tlay::tick(SDL_GetTicks());
    { static int la_ = -1; const int na_ = kbov::idle_a() * 256 / 110; if (na_ != la_) { la_ = na_; tlay::g_aa = na_; tlay::g_ver++; } }   /* t863: 오버레이 진하기 설정과 같이 */ tlay::Geo g; int a = 0, b = 0, c = 0, d = 0; const bool ok_ = gh_tlay_update(g, a, b, c, d);
    tlay::g_stk_mouse = (ok_ && TLAY_MODE() == 1 && TLAY_DIR() == 1 && gApp.ui_.g.tstick) ? 1 : 0;   /* t862f: 스틱 = 마우스 */
    static unsigned lt_ = 0; const unsigned nw_ = SDL_GetTicks(); unsigned dt_ = lt_ ? nw_ - lt_ : 16u; lt_ = nw_; if (dt_ > 50u) dt_ = 50u;
    if (tlay::g_stk_mouse && tlay::g_stk_on) { float fx = tlay::g_stk_fx, fy = tlay::g_stk_fy; const float dz = 0.15f;
        auto cv_ = [dz](float v) { float m = fabsf(v); if (m < dz) return 0.0f; m = (m - dz) / (1.0f - dz); m = m * m; return v < 0 ? -m : m; };   /* 데드존 + 제곱 곡선(작게 기울이면 정밀) */
        const float sp = 520.0f * (gApp.ui_.g.tsens == 0 ? 0.6f : gApp.ui_.g.tsens == 2 ? 1.5f : 1.0f);   /* 최대 속도(가상 640 폭 픽셀/초) */
        kh_vmouse_move_rel(cv_(fx) * sp * (float)dt_ / 1000.0f, cv_(fy) * sp * (float)dt_ / 1000.0f); } }
static bool gh_tlay_event(const SDL_Event & e) {
    tlay::Geo g; int ww = 0, wh = 0, dw = 0, dh = 0;
    if (!gh_tlay_update(g, ww, wh, dw, dh)) return false;
    long long id = -1; int ph = 0, x = 0, y = 0; bool echo = false;
    if (e.type == SDL_FINGERDOWN || e.type == SDL_FINGERUP || e.type == SDL_FINGERMOTION) {
        id = (long long)e.tfinger.fingerId; ph = e.type == SDL_FINGERDOWN ? 0 : e.type == SDL_FINGERUP ? 1 : 2;
        x = (int)(e.tfinger.x * dw); y = (int)(e.tfinger.y * dh);
    } else if (e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEBUTTONUP) {
        if (e.button.button != SDL_BUTTON_LEFT) return false;
        ph = e.type == SDL_MOUSEBUTTONDOWN ? 0 : 1; x = e.button.x * dw / ww; y = e.button.y * dh / wh; echo = e.button.which == SDL_TOUCH_MOUSEID;
    } else if (e.type == SDL_MOUSEMOTION) {
        ph = 2; x = e.motion.x * dw / ww; y = e.motion.y * dh / wh; echo = e.motion.which == SDL_TOUCH_MOUSEID;
    } else return false;
    if (echo) return tlay::hit(g, x, y) >= 0 || tlay::owned() || tlay::g_edit;   /* 손가락이 이미 처리한 터치의 마우스 에코는 삼킨다 */
    bool wall = false;   /* 보이지 않는 벽: 오버레이 줄·옆 탭 위에서 시작한 터치는 오버레이가 받는다 */
    if (ph == 0) { int vx = -1000, vy = -1000; if (gh_kb_win2virt(x * ww / dw, y * wh / dh, vx, vy) && kbov::in_ui(vx, vy)) wall = true; }
    if (tlay::g_edit && tlay::g_pick == 2) {   /* t863: 화면 키보드로 키 고르는 중 — 키보드 위에서 시작한 터치는 키보드가 받는다 */
        static long long own[4] = { -2, -2, -2, -2 }; int vx = -1000, vy = -1000;
        for (int i = 0; i < 4; i++) if (own[i] == id) { if (ph == 1) own[i] = -2; return false; }
        if (ph == 0 && gh_kb_win2virt(x * ww / dw, y * wh / dh, vx, vy) && kbov::in_panel(vx, vy)) { for (int i = 0; i < 4; i++) if (own[i] == -2) { own[i] = id; break; } return false; }
    }
    return tlay::pointer(g, TLAY_MODE(), TLAY_DIR(), dw, dh, id, ph, x, y, wall);
}
static void gh_vpad_tick(void) { vpad::Geo g; int a = 0, b = 0, c = 0, d = 0; gh_vpad_update(g, a, b, c, d); gh_tlay_tick(); gh_ts_tick(); }
static bool gh_vpad_testpos(const char * nm, int & wx, int & wy) {   /* test only: window position of a pad button */
    static const char * N[vpad::NB] = { "UP", "DOWN", "LEFT", "RIGHT", "O", "X", "SEL", "START" };
    vpad::Geo g; int ww = 0, wh = 0, dw = 0, dh = 0; if (!gh_vpad_update(g, ww, wh, dw, dh)) return false;
    for (int b = 0; b < vpad::NB; b++) if (!strcmp(nm, N[b])) {
        wx = (g.r[b].x + g.r[b].w / 2) * ww / dw; wy = (g.r[b].y + g.r[b].h / 2) * wh / dh; return true;
    }
    return false;
}
static bool gh_vpad_event(const SDL_Event & e) {
    if (gh_ts_event(e)) return true;   /* K-420 */
    if (gh_tlay_event(e)) return true;   /* t862a: 새 배치 엔진 먼저 */
    vpad::Geo g; int ww = 0, wh = 0, dw = 0, dh = 0;
    if (!gh_vpad_update(g, ww, wh, dw, dh)) return false;
    long long id = -1; int ph = 0, x = 0, y = 0; bool echo = false;
    if (e.type == SDL_FINGERDOWN || e.type == SDL_FINGERUP || e.type == SDL_FINGERMOTION) {
        id = (long long)e.tfinger.fingerId; ph = e.type == SDL_FINGERDOWN ? 0 : e.type == SDL_FINGERUP ? 1 : 2;
        x = (int)(e.tfinger.x * dw); y = (int)(e.tfinger.y * dh);
    } else if (e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEBUTTONUP) {
        if (e.button.button != SDL_BUTTON_LEFT) return false;
        ph = e.type == SDL_MOUSEBUTTONDOWN ? 0 : 1; x = e.button.x * dw / ww; y = e.button.y * dh / wh; echo = e.button.which == SDL_TOUCH_MOUSEID;
    } else if (e.type == SDL_MOUSEMOTION) {
        ph = 2; x = e.motion.x * dw / ww; y = e.motion.y * dh / wh; echo = e.motion.which == SDL_TOUCH_MOUSEID;
    } else return false;
    if (echo) return vpad::hit(g, x, y) >= 0 || vpad::owned();   /* finger events drive the pad; swallow their mouse echo */
    return vpad::pointer(g, id, ph, x, y);
}
/* 시험 전용(--kbshow/--kbhide/--kbclick/--kbbtn): SDL 마우스 이벤트를 창 좌표로 밀어 넣어 hit-test·표시 사각형 변환까지 통과시킨다(키 함수를 직접 부르지 않음) */
static void gh_parse_kbclick(const char * a) {   /* "<시작초>:라벨,라벨,..." - 라벨은 키 표의 label, 같은 이름이 여럿이면 라벨#n(0부터), BTN = 토글 버튼, OUT = 영역 밖 */
    gApp.kbt_click_ms = (unsigned)(atof(a) * 1000.0); const char * p = strchr(a, ':'); if (!p) return; p++;
    std::string cur; for (const char * q = p;; q++) { if (*q == ',' || !*q) { if (!cur.empty()) gApp.kbt_seq.push_back(cur); cur.clear(); if (!*q) break; } else cur += *q; }
}
static void gh_kbtest_tick(unsigned since) {
    static bool shown = false, hidden = false; static size_t ci = 0; static unsigned nextat = 0; static int phase = 0;
    if (gApp.kbt_show_ms && !shown && since >= gApp.kbt_show_ms) { shown = true; kbov::set_visible(true); gh_kb_cursor(); }
    if (gApp.kbt_hide_ms && !hidden && since >= gApp.kbt_hide_ms) { hidden = true; kbov::set_visible(false); gh_kb_cursor(); }
    if (ci >= gApp.kbt_seq.size()) return;
    if (nextat == 0) nextat = gApp.kbt_click_ms ? gApp.kbt_click_ms : 1;
    if (since < nextat) return;
    std::string lb = gApp.kbt_seq[ci]; bool hold = false; if (!lb.empty() && lb[lb.size() - 1] == '!') { hold = true; lb.erase(lb.size() - 1); } int vx = 320, vy = 100;   /* 라벨 끝 ! = 누른 채로 둠(뗌 없음) */
    int wx = 0, wy = 0; bool padl = false;
    if (lb == "WINSHOT") { gh_winshot(false); gh_log("KBTEST WINSHOT at %u ms", since); ci++; nextat = since + 300; return; }   // test: full window capture
    bool lng = false; int ovs = -1; if (lb.size() >= 3 && lb[0] == 'O' && lb[1] == 'V' && lb[2] >= '1' && lb[2] <= '5') { ovs = lb[2] - '0'; lng = lb.size() > 3 && lb[3] == 'L'; }   /* t52f: OV1 메뉴 · OV2 저장 · OV3 불러오기 · OV4 배속, 끝 L = 0.9초 누름 */
    if (ovs >= 0) { vx = kbov::sx(ovs) + kbov::BW / 2; vy = kbov::BY + kbov::BH / 2; }
    else if (lb == "BTN") { vx = kbov::BX + kbov::BW / 2; vy = kbov::BY + kbov::BH / 2; }
    else if (lb.compare(0, 4, "PAD_") == 0) {
        padl = gh_vpad_testpos(lb.c_str() + 4, wx, wy);
        if (!padl) { gh_log("KBTEST pad button not available: %s", lb.c_str()); ci++; return; }
    }
    else if (lb != "OUT") { std::string nm = lb; int nth = 0; size_t h = nm.find('#'); if (h != std::string::npos) { nth = atoi(nm.c_str() + h + 1); nm = nm.substr(0, h); }
        int ix = kbov::find_label(nm.c_str(), nth); if (ix < 0 || !kbov::key_center(ix, vx, vy)) { gh_log("KBTEST 라벨 없음: %s", lb.c_str()); ci++; return; } }
    if (!padl && !gh_kb_virt2win(vx, vy, wx, wy)) { gh_log("KBTEST 창 좌표 변환 실패(%s)", lb.c_str()); ci++; return; }
    SDL_Event se; memset(&se, 0, sizeof se);
    se.type = phase == 0 ? SDL_MOUSEBUTTONDOWN : SDL_MOUSEBUTTONUP; se.button.windowID = SDL_GetWindowID(gApp.win); se.button.button = SDL_BUTTON_LEFT; se.button.state = phase == 0 ? SDL_PRESSED : SDL_RELEASED; se.button.clicks = 1; se.button.x = wx; se.button.y = wy;
    SDL_PushEvent(&se);
    gh_log("KBTEST %s %s at %u ms win=(%d,%d) virt=(%d,%d) 소비=%u 통과=%u", lb.c_str(), phase == 0 ? "누름" : "뗌", since, wx, wy, vx, vy, gApp.kb_cons, gApp.kb_pass);
    if (phase == 0) { if (hold) { ci++; nextat = since + 300; } else { phase = 1; nextat = since + (lng ? 900 : 80); } } else { phase = 0; ci++; nextat = since + 300; }
}
/* ---- E(t858): kbm 오버레이 글루. 키 줄(L/R 버튼+핵심 키)은 여기서, 그 밖은 기존 gh_tpad_finger(트랙패드)로. */
/* ---- E2(t858): 12번째 칸 K_TAB 전송 추가 · 눌림 미러(그리기 반전용) · 그리기 가시 훅. */
static int gh_ctl_own[8]; static bool gh_ctl_own_init = false;   /* finger slot -> ctlzone KeyId+1 (0 = 빈칸) */
static void gh_ctl_fire(int kid, bool down) {
    if (kid >= 0 && kid < ctlzone::NKEYS) { ctlzone::g_down[kid] = down ? 1 : 0; kbov::g_dirty = true; }   /* E2: 눌림 반전용 미러(그리기 파일이 읽음) */
    if (kid == ctlzone::BTN_L) { kh_vmouse_button(0, down); gh_log("CTL %s L", down ? "down" : "up"); return; }
    if (kid == ctlzone::BTN_R) { kh_vmouse_button(1, down); gh_log("CTL %s R", down ? "down" : "up"); return; }
    if (kid == ctlzone::K_MENU) { if (down) { gApp.menu_req = true;
#if defined(__ANDROID__)
        ov::g_helpdev = 2; ov::g_curvis = false;   /* t862e: 터치 MENU 키도 같은 규칙 */
#endif
        gh_log("CTL menu -> g_menu_req"); } return; }
    if (kid == ctlzone::K_KBD) { if (down) gh_kb_toggle(); return; }
    /* t859-K: kid 0..7 = 터치 8칸. 배정표 kh_touch[] 조회(기본값 = 구 고정표 left/right/up/down/enter/esc/space/tab). */
    if (kid >= 0 && kid < 8) { KBD_KEYS kk = kh_touch[kid]; if (kk == KBD_NONE) { gh_log("CTL key %d none, skip", kid); return; } gh_kb_addkey(kk, down); gh_log("CTL key %d (%d) %s", kid, (int)kk, down ? "down" : "up"); }
}
/* E2: 그리기 시점 가시 조건. E-6(메뉴 열림時は 안 그림) + want_kbm 과 같은 조건의 읽기 전용 쌍둥이(손가락 이벤트를 소비하지 않음). */
static void gh_tlay_fire(int k, bool d) { gh_ctl_fire(k < 8 ? k : (k == tlay::T_L ? ctlzone::BTN_L : ctlzone::BTN_R), d); }   /* t862b: 8 L 9 R */
static bool g_tlay_inited = (tlay::g_fire = gh_tlay_fire, true);
static const char * g_tlay_labv[160];
static bool gh_tlay_initlab(void) { for (int i = 0; i < kbt::g_nkeys && i < 160; i++) g_tlay_labv[i] = kbt::g_keys[i].label; return true; }
static void gh_tlay_firex(int idx, bool d) { if (idx >= 0 && idx < kbt::g_nkeys) { const int kv = kbov::kbd_of(idx); gh_log("TLAY extra key idx=%d %s %s", idx, kbt::g_keys[idx].label, d ? "down" : "up"); if (kv >= 0) gh_kb_addkey((KBD_KEYS)kv, d); } }   /* t863: 추가 키 = 화면 키보드 표의 키 */
static void gh_tlay_kbshow(bool v) { kbov::set_visible(v); gh_kb_cursor(); }
static bool gh_tlay_pickfn(int k) { return tlay::pick_key(k); }
static bool g_tlay_inited2 = (gh_tlay_initlab(), tlay::g_lab = g_tlay_labv, tlay::g_nlab = kbt::g_nkeys, tlay::g_firex = gh_tlay_firex, tlay::g_kbshow = gh_tlay_kbshow, kbov::g_pickfn = gh_tlay_pickfn, true);
   /* t862a: 새 엔진 키 전송 = 기존 gh_ctl_fire(kh_touch[]) */
static bool gh_ctl_visible(void) {
    kbov::sync_ky();   /* t860 */
    if (gApp.menu_open) return false;   /* 메뉴가 열려 있으면 안 그림(지시서 ①) */
    if (!kbov::topctl_on()) return false;   /* v076c #3851 */
    int dw = 0, dh = 0; if (gApp.win) SDL_GL_GetDrawableSize(gApp.win, &dw, &dh);
    return ctlzone::want_kbm(gApp.mouse_game, gApp.boot_tick != 0, gApp.menu_open, true /* t862b: 옛 하단 바 폐기 — tlay 가 대체 */, dw, dh);
}
static bool g_ctl_show_init = (ctlzone::g_show_fn = gh_ctl_visible, true);
/* true = 소비. 메뉴 열림時は 손대지 않고 false(호출 쪽이 메뉴 경로로 흘려보냄 — E-6). */
static bool gh_ctl_event(const SDL_Event & e) {
    if (!gh_ctl_own_init) { for (int i = 0; i < 8; i++) gh_ctl_own[i] = 0; gh_ctl_own_init = true; }
    if (gApp.menu_open) return false;   /* E-6 메뉴 우선 */
    if (e.type == SDL_FINGERDOWN) kbov::g_topctl_flash = SDL_GetTicks() + 3000u;   /* v076c #3851: 숨김 중 화면을 만지면 잠깐 다시 보임 */
    kbov::sync_ky();   /* t860 */
    int dw = 0, dh = 0; if (gApp.win) SDL_GL_GetDrawableSize(gApp.win, &dw, &dh);
    if (!ctlzone::want_kbm(gApp.mouse_game, gApp.boot_tick != 0, gApp.menu_open, true /* t862b: 옛 하단 바 폐기 — tlay 가 대체 */, dw, dh)) {
        for (int i = 0; i < 8; i++) if (gh_ctl_own[i]) { gh_ctl_fire(gh_ctl_own[i] - 1, false); gh_ctl_own[i] = 0; }
        return false;
    }
    long long fid = -1; int ph = -1;
    if (e.type == SDL_FINGERDOWN) { ph = 0; fid = (long long)e.tfinger.fingerId; }
    else if (e.type == SDL_FINGERUP) { ph = 1; fid = (long long)e.tfinger.fingerId; }
    else if (e.type == SDL_FINGERMOTION) { ph = 2; fid = (long long)e.tfinger.fingerId; }
    else return false;
    /* fingerId↔slot 대응은 아래 정적 표로 (SDL_FingerID 64비트 그대로 보관) */
    static long long s_id[8]; static bool s_has[8]; static bool s_init = false;
    if (!s_init) { for (int i = 0; i < 8; i++) { s_id[i] = 0; s_has[i] = false; } s_init = true; }
    int si = -1; for (int i = 0; i < 8; i++) if (s_has[i] && s_id[i] == fid) si = i;
    if (ph == 0) {
        int ww = 640, wh = 400; if (gApp.win) SDL_GetWindowSize(gApp.win, &ww, &wh);
        int mx = (int)(e.tfinger.x * (float)ww), my = (int)(e.tfinger.y * (float)wh), vx = -1, vy = -1;
        if (!gh_kb_win2virt(mx, my, vx, vy)) return false;
        int k = ctlzone::key_at(vx, vy);
        if (ctlzone::route(gApp.menu_open, true, k) != ctlzone::R_KEY) return false;   /* E-5 키 밖 = 터치패드(호출 쪽 gh_tpad_finger 로) */
        if (si < 0) for (int i = 0; i < 8; i++) if (!s_has[i]) { si = i; break; }
        if (si < 0) return true;
        s_has[si] = true; s_id[si] = fid; gh_ctl_own[si] = k + 1; gh_ctl_fire(k, true); return true;
    }
    if (si < 0) return false;
    if (ph == 2) {
        int k = gh_ctl_own[si] - 1;
        if (ctlzone::is_mouse_btn(k)) {   /* E-4/E-8①: 버튼 누른 채 끌기 = 그 버튼 드래그 */
            int ww = 640, wh = 400; if (gApp.win) SDL_GetWindowSize(gApp.win, &ww, &wh);
            float px = e.tfinger.dx * (float)ww * ctlzone::PAD_GAIN, py = e.tfinger.dy * (float)wh * ctlzone::PAD_GAIN;
            kh_vmouse_move_rel(px, py);
        }
        return true;
    }
    { int k = gh_ctl_own[si] - 1; gh_ctl_fire(k, false); gh_ctl_own[si] = 0; s_has[si] = false; return true; }
}
/* 게임 중 이벤트(메뉴가 닫혀 있을 때). true = 소비 */
static void gh_tp_btn(int btn, bool down) { SDL_Event e; SDL_zero(e); e.type = down ? SDL_MOUSEBUTTONDOWN : SDL_MOUSEBUTTONUP; e.button.button = (Uint8)btn; e.button.state = down ? SDL_PRESSED : SDL_RELEASED; e.button.x = -1; e.button.y = -1; SDL_PushEvent(&e); }
static Uint32 SDLCALL gh_tp_tim(Uint32, void * p) { gh_tp_btn((int)(intptr_t)p, false); return 0; }
static void gh_tp_click(int btn) { gh_tp_btn(btn, true); SDL_AddTimer(60, gh_tp_tim, (void *)(intptr_t)btn); }
static bool gh_tpad_finger(const SDL_Event & e) {   /* kx-touch+E: 게임 마우스 트랙패드. 끌기=커서 이동 · 탭=왼쪽 · 0.2초 누르고 끌기=드래그 · 두 손가락 이상 탭=무시(E: 우클릭은 R 버튼) */
    struct F { bool on; SDL_FingerID id; float x, y; };
    static F fs[4]; static int maxn = 0; static unsigned t0 = 0; static float mv = 0; static bool drag = false; static bool lpm = false; static unsigned lmt = 0;   /* t862f: 길게 누름 방식 · 이전 이동 시각(가속) */
    int ww = 640, wh = 400; if (gApp.win) SDL_GetWindowSize(gApp.win, &ww, &wh); if (ww <= 0) ww = 640; if (wh <= 0) wh = 400;
    const unsigned now = SDL_GetTicks(); int n = 0; for (int i = 0; i < 4; i++) if (fs[i].on) n++;
    int si = -1; for (int i = 0; i < 4; i++) if (fs[i].on && fs[i].id == e.tfinger.fingerId) si = i;
    if (e.type == SDL_FINGERDOWN) {
        if (si < 0) for (int i = 0; i < 4; i++) if (!fs[i].on) { si = i; break; }
        if (si < 0) return true;
        if (n == 0) { t0 = now; mv = 0; maxn = 0; drag = false; lpm = false; lmt = now; }
        fs[si].on = true; fs[si].id = e.tfinger.fingerId; fs[si].x = e.tfinger.x; fs[si].y = e.tfinger.y; n++; if (n > maxn) maxn = n; return true; }
    if (si < 0) return true;
    if (e.type == SDL_FINGERMOTION) {
        const float px = (e.tfinger.x - fs[si].x) * (float)ww, py = (e.tfinger.y - fs[si].y) * (float)wh; fs[si].x = e.tfinger.x; fs[si].y = e.tfinger.y;
        mv += fabsf(px) + fabsf(py);
        if (n == 1 && maxn == 1) {
            auto & ts_ = gApp.ui_.g; const float ks_ = ts_.tsens == 0 ? 0.7f : ts_.tsens == 2 ? 1.5f : 1.0f;   /* t862f: 감도 3단 */
            float gain_ = 1.0f; { unsigned dtm_ = now - lmt; if (dtm_ < 1u) dtm_ = 1u; const float v_ = sqrtf(px * px + py * py) / (float)dtm_ * (1280.0f / (float)ww);   /* 창 px/ms (1280 폭 기준 환산) */
                if (ts_.taccel > 0) { const float v0 = 0.4f, v1 = ts_.taccel == 2 ? 1.6f : 2.2f, gm = ts_.taccel == 2 ? 3.5f : 2.0f; float t_ = (v_ - v0) / (v1 - v0); if (t_ < 0.0f) t_ = 0.0f; if (t_ > 1.0f) t_ = 1.0f; gain_ = 1.0f + (gm - 1.0f) * t_; } }   /* 느리면 1배, 빠르면 커짐 */
            lmt = now;
            if (ts_.tmmode == 1) {   /* t862f: 길게 누름 방식 — 0.3초 가만히 누르면 이동 모드, 그때부터 끌면 커서 이동 */
                if (!lpm && now - t0 >= padconst::LONGPRESS_MS && mv < padconst::DRAG_MV) { lpm = true; gh_log("TPAD longpress move start"); }
                if (lpm) { const float sc = padconst::PAD_GAIN * 640.0f / (float)ww * ks_ * gain_; kh_vmouse_move_rel(px * sc, py * sc); } }
            else if (!drag && now - t0 >= padconst::HOLD_MS && mv < padconst::DRAG_MV) { drag = true; gh_tp_btn(SDL_BUTTON_LEFT, true); gh_log("TPAD drag start"); }
            if (ts_.tmmode != 1 && (mv >= padconst::DRAG_MV || drag)) { const float sc = padconst::PAD_GAIN * 640.0f / (float)ww * ks_ * gain_; kh_vmouse_move_rel(px * sc, py * sc); } }
        return true; }
    fs[si].on = false; n--;
    if (n == 0) {
        if (lpm) { lpm = false; gh_log("TPAD longpress move end"); }
        else if (drag) { gh_tp_btn(SDL_BUTTON_LEFT, false); drag = false; gh_log("TPAD drag end"); }
        else if (mv < padconst::SLOP_PX && maxn == 1) { const int b = SDL_BUTTON_LEFT; gh_log("TPAD click fingers=%d button=%d dt=%u", maxn, b, now - t0); gh_tp_click(b); }   /* E(§0 슨상 결정): 두 손가락 이상 탭은 1차 우클릭 없음 - R 버튼으로 */
        else if (mv < padconst::SLOP_PX) { if (gApp.ui_.g.trclick && maxn == 2) { gh_log("TPAD two-finger tap -> right click"); gh_tp_click(SDL_BUTTON_RIGHT); } else gh_log("TPAD multitap fingers=%d ignored (R 버튼으로 우클릭)", maxn); } }
    return true; }
/* K-184 #13: 위 화면 탭 = 그 자리로 커서를 옮겨 왼쪽 클릭, 두 손가락 탭 = 오른쪽 클릭 (tmouse=1 절대 위치).
 * 기본 끔(tmouse=0 트랙패드 유지). 게스트 마우스는 상대 좌표(버스마우스 카운터)라 호스트 추정치(kh_vm_est_*)
 * 에서 목표까지의 차이를 보낸다. 추정을 못 믿을 때(부팅·메뉴·전환 직후)는 왼쪽 위 모서리로 먼저 몰아
 * 0,0 에 맞춘 뒤 목표를 보낸다. 모서리 맞춤·이동·클릭은 타이머로 순서대로(펌프가 20ms 마다 보내므로). */
static bool gh_tap_win2game(int mx, int my, int & gx, int & gy) {   /* 창 px → 게스트 640x400 (게임 그림 사각형 기준) */
    int ww, wh, dw, dh, rx, ry, rw, rh; if (!gh_kb_geom(ww, wh, dw, dh, rx, ry, rw, rh)) return false;
    if (!gApp.win) return false; SDL_GetWindowSize(gApp.win, &ww, &wh);
    double u = ((double)mx * dw / ww - rx) / rw, v = ((double)my * dh / wh - ry) / rh;
    if (u < 0) u = 0; if (u > 1) u = 1; if (v < 0) v = 0; if (v > 1) v = 1;
    gx = (int)(u * 640.0); gy = (int)(v * 400.0);
    if (gx < 0) gx = 0; if (gx > 639) gx = 639; if (gy < 0) gy = 0; if (gy > 399) gy = 399;
    return true;
}
static int g_tap_tx = 0, g_tap_ty = 0, g_tap_done = 0; static unsigned g_tap_busy_until = 0;
static Uint32 SDLCALL gh_tap_fire4(Uint32, void *) { gh_tp_btn(SDL_BUTTON_LEFT, false); g_tap_done = 1; return 0; }
static Uint32 SDLCALL gh_tap_fire3(Uint32, void *) { gh_tp_btn(SDL_BUTTON_LEFT, true); SDL_AddTimer(60, gh_tap_fire4, NULL); return 0; }
static Uint32 SDLCALL gh_tap_fire2(Uint32, void * p) {
    int step = (int)(intptr_t)p;
    if (step == 1) {   /* 모서리 맞춤 끝 → 목표까지 이동 → 클릭 예약 */
        kh_vmouse_move_rel((float)(g_tap_tx - (int)kh_vm_est_x), (float)(g_tap_ty - (int)kh_vm_est_y));
        int d = g_tap_tx > (int)kh_vm_est_x ? g_tap_tx - (int)kh_vm_est_x : (int)kh_vm_est_x - g_tap_tx;
        int e2 = g_tap_ty > (int)kh_vm_est_y ? g_tap_ty - (int)kh_vm_est_y : (int)kh_vm_est_y - g_tap_ty;
        if (e2 > d) d = e2;
        SDL_AddTimer((Uint32)(d / 50 * 20 + 120), gh_tap_fire3, NULL);
    }
    return 0;
}
static void gh_tap_apply_done(void) {   /* 이벤트 스레드에서: 클릭이 끝난 뒤 추정을 목표에 맞춤 */
    if (!g_tap_done) return; g_tap_done = 0;
    kh_vm_est_x = (float)g_tap_tx; kh_vm_est_y = (float)g_tap_ty; kh_vm_uncertain = false; g_tap_busy_until = 0;
}
static void gh_tap_schedule(int mx, int my) {   /* 위 화면 탭 한 번(짧은 한 손가락) */
    unsigned now = SDL_GetTicks();
    if (now < g_tap_busy_until) { gh_log("TAPMAP busy, ignore tap %d,%d", mx, my); return; }
    int gx = 0, gy = 0; if (!gh_tap_win2game(mx, my, gx, gy)) { gh_log("TAPMAP win2game fail %d,%d", mx, my); return; }
    float ex = kh_vm_est_x, ey = kh_vm_est_y; bool unc = kh_vm_uncertain;
    g_tap_tx = gx; g_tap_ty = gy;
    if (unc) {   /* K-184: 모서리로 몰아 0,0 확정(약 0.8초) → 목표 이동 → 클릭 */
        kh_vmouse_move_rel(-2000.0f, -2000.0f); kh_vm_est_x = 0; kh_vm_est_y = 0;
        g_tap_busy_until = now + 4000u;
        gh_log("TAPMAP tap win=%d,%d guest=%d,%d est=(%.0f,%.0f,uncertain) -> corner-sync then move+click", mx, my, gx, gy, ex, ey);
        SDL_AddTimer(900, gh_tap_fire2, (void *)(intptr_t)1);
    } else {
        float dx = (float)gx - ex, dy = (float)gy - ey;
        kh_vmouse_move_rel(dx, dy);
        int d = (int)(dx < 0 ? -dx : dx), e2 = (int)(dy < 0 ? -dy : dy); if (e2 > d) d = e2;
        g_tap_busy_until = now + (unsigned)(d / 50 * 20 + 120) + 1500u;
        gh_log("TAPMAP tap win=%d,%d guest=%d,%d est=(%.0f,%.0f) d=(%.0f,%.0f)", mx, my, gx, gy, ex, ey, (double)dx, (double)dy);
        SDL_AddTimer((Uint32)(d / 50 * 20 + 120), gh_tap_fire3, NULL);
    }
}
static bool gh_abs_finger(const SDL_Event & e) {   /* K-184 #13: tmouse=1 손가락 추적. 탭=왼쪽·두손가락 탭=오른쪽·끌기=상대 드래그 */
    struct F { bool on; SDL_FingerID id; float x, y; };
    static F fs[4]; static int maxn = 0; static unsigned t0 = 0; static float mv = 0; static bool drag = false;
    int ww = 640, wh = 400; if (gApp.win) SDL_GetWindowSize(gApp.win, &ww, &wh); if (ww <= 0) ww = 640; if (wh <= 0) wh = 400;
    int si = -1; for (int i = 0; i < 4; i++) if (fs[i].on && fs[i].id == e.tfinger.fingerId) si = i;
    if (e.type == SDL_FINGERDOWN) {
        if (si < 0) for (int i = 0; i < 4; i++) if (!fs[i].on) { si = i; break; }
        if (si < 0) return true;
        int n = 0; for (int i = 0; i < 4; i++) if (fs[i].on) n++;
        if (n == 0) { t0 = SDL_GetTicks(); mv = 0; maxn = 0; drag = false; }
        fs[si].on = true; fs[si].id = e.tfinger.fingerId; fs[si].x = e.tfinger.x; fs[si].y = e.tfinger.y; n++; if (n > maxn) maxn = n; return true; }
    if (si < 0) return true;
    if (e.type == SDL_FINGERMOTION) {
        float px = (e.tfinger.x - fs[si].x) * (float)ww, py = (e.tfinger.y - fs[si].y) * (float)wh; fs[si].x = e.tfinger.x; fs[si].y = e.tfinger.y;
        mv += (px < 0 ? -px : px) + (py < 0 ? -py : py);
        if (!drag && maxn == 1 && mv >= (float)padconst::SLOP_PX) drag = true;
        if (drag && maxn == 1) { const float sc = padconst::PAD_GAIN * 640.0f / (float)ww; kh_vmouse_move_rel(px * sc, py * sc); }
        return true; }
    fs[si].on = false;
    int n = 0; for (int i = 0; i < 4; i++) if (fs[i].on) n++;
    if (n == 0) {
        bool wasdrag = drag; drag = false;
        unsigned dt = SDL_GetTicks() - t0;
        if (!wasdrag && mv < (float)padconst::SLOP_PX && dt < 600u) {
            if (maxn == 1) gh_tap_schedule((int)(e.tfinger.x * (float)ww), (int)(e.tfinger.y * (float)wh));
            else if (maxn == 2) { gh_log("TAPMAP two-finger tap -> right click"); gh_tp_click(SDL_BUTTON_RIGHT); }
            else gh_log("TAPMAP multitap fingers=%d ignored", maxn);
        }
    }
    return true;
}
static bool gh_game_event(const SDL_Event & e) {
    if (gApp.menu_open) return false;   /* E-6 메뉴 우선: 메뉴 열림時は 게임 입력이 손대지 않음(호출 쪽 GFX_Events 도 menu_open時は 안 부름) */
    if (e.type == SDL_FINGERDOWN) kbov::g_topctl_flash = SDL_GetTicks() + 3000u;   /* v076c #3851: 숨김 중 화면을 만지면 잠깐 다시 보임 */
    if ((gh_tmouse_eff == 0 || gh_tmouse_eff == 1) && gApp.mouse_game && gApp.boot_tick && !gApp.menu_open) {   /* kx-touch: 손가락은 직접 처리하고 SDL 의 터치→마우스 흉내는 삼킨다 */
        if (gh_tmouse_eff == 1) gh_tap_apply_done();   /* K-184: 클릭이 끝난 타이머 결과를 추정에 반영 */
        if (e.type == SDL_FINGERDOWN || e.type == SDL_FINGERUP || e.type == SDL_FINGERMOTION) {
            if (gh_ctl_event(e)) return true;   /* E: 키 줄·L/R 버튼이 먼저(E-5), 밖은 터치패드(E-2) */
            if (TLAY_MODE() == 1 && gApp.ui_.g.touchbar != 0) {   /* t862b/c: 키보드+마우스 = 마우스 영역은 화면 오른쪽 절반만(왼쪽에서 시작한 손가락은 무시) */
                static SDL_FingerID rid[8]; static bool rok[8]; int ri = -1; for (int i = 0; i < 8; i++) if (rok[i] && rid[i] == e.tfinger.fingerId) ri = i;
                if (e.type == SDL_FINGERDOWN && ri < 0 && e.tfinger.x < 0.5f) { for (int i = 0; i < 8; i++) if (!rok[i]) { rok[i] = true; rid[i] = e.tfinger.fingerId; break; } return true; }
                if (ri >= 0) { if (e.type == SDL_FINGERUP) rok[ri] = false; return true; }
            }
            if (gh_tmouse_eff == 1) return gh_abs_finger(e);   /* K-184 #13: 절대 위치 */
            return gh_tpad_finger(e);
        }
        if ((e.type == SDL_MOUSEMOTION && e.motion.which == SDL_TOUCH_MOUSEID) || ((e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEBUTTONUP) && e.button.which == SDL_TOUCH_MOUSEID)) return true; }
    switch (e.type) {
    case SDL_CONTROLLERBUTTONDOWN: case SDL_CONTROLLERBUTTONUP: {
        bool d = e.type == SDL_CONTROLLERBUTTONDOWN;
        (void)d;   /* 빌드 5a: Y · L3 · 트리거는 이제 입력 층의 배정표(kh_pb)가 처리한다 */

        return false; }
    case SDL_CONTROLLERAXISMOTION: {
        /* r015: 트리거/오른쪽 스틱 축 이벤트를 로그에 남긴다(값이 4096 단위로 바뀔 때만). 배속 R2 임계값: 켜짐 > 16000, 꺼짐 < 8000 (SDL 트리거 범위 0..32767) */
        if (kh_dbg_pad) { static int lastbin[6] = { -99, -99, -99, -99, -99, -99 }; int ax = e.caxis.axis; if (ax >= 2 && ax < 6 && ax != 0) { int bin = e.caxis.value / 4096; if (bin != lastbin[ax]) { lastbin[ax] = bin; GPLOG("AXIS %d(%s) value=%d", ax, SDL_GameControllerGetStringForAxis((SDL_GameControllerAxis)ax), (int)e.caxis.value); } } }
        return false; }   /* 빌드 5a: 트리거(L2·R2)는 입력 층(kh_trigger)이 배정표대로 처리 */
    case SDL_KEYDOWN: case SDL_KEYUP: {
        bool d = e.type == SDL_KEYDOWN; SDL_Keycode k = e.key.keysym.sym;
        if (d && (k == SDLK_AC_BACK || k == SDLK_F12 || k == SDLK_ESCAPE)) gh_log("MENULAT key sym=%d", (int)k);   /* v076ze #4057: 메뉴 열림 지연 측정 시작점 */
        if (d && !g_hwkey_seen && k >= 8 && k < 128) g_hwkey_seen = true;   /* v076c #3851 */
        if (kh_xb_event(e)) return true;
        if (e.key.repeat) return true;
        if (k == SDLK_F12) { if (d && gApp.boot_tick) gApp.menu_req = true; return true; }
        if (k == SDLK_AC_BACK) { if (d && gApp.boot_tick) { gApp.menu_req = true;
#if defined(__ANDROID__)
            ov::g_helpdev = 2; ov::g_curvis = false;
#endif
            gh_log("BACK 물리 뒤로가기 -> 게임 중 메뉴 열기"); } return true; }   /* v076zc #4028: 게임 중 뒤로가기 = 메뉴 열기(닫기는 메뉴 쪽 UK_CANCEL 이 AC_BACK 을 이미 받음). 앱은 안 꺼짐 */
        if (k == SDLK_PRINTSCREEN) { if (d && gApp.boot_tick) gApp.scr_req = true; return true; }
        if (k == SDLK_F11 && gApp.dosgame && !((e.key.keysym.mod | SDL_GetModState()) & KMOD_CTRL)) { }   /* K-409: 도스에서는 Ctrl 을 같이 눌러야 앱 키 */
        else if (k == SDLK_F11) { if ((e.key.keysym.mod & KMOD_ALT) || (SDL_GetModState() & KMOD_ALT)) { if (d) { gApp.boost_tog = !gApp.boost_tog; gh_boost_update(); } return true; }   /* t52d (#129): Alt+F11 = 배속 토글(ScrollLock 없는 키보드용) */
            gApp.boost_hold = d; gh_boost_update(); return true; }
        if (k == SDLK_SCROLLLOCK) { if (d) { gApp.boost_tog = !gApp.boost_tog; gh_boost_update(); } return true; }
        if (k == SDLK_F10 && !gApp.dosgame) return true;   /* K-409: 도스 게임은 F10 을 쓴다 */
        KBD_KEYS kk = gh_sdlkey(k);
        if (kk != KBD_NONE && gApp.boot_tick && !((int)kk < 256 && kh_never[(int)kk])) {
#if defined(__ANDROID__)
            /* t85 (#453-1): adb/touch send KEYDOWN->KEYUP within 3 ms and the game never saw the key (keytrace). Android keeps every key down for at least 100 ms */
            if ((int)kk < 256) {
                unsigned now = SDL_GetTicks();
                if (d) { gh_kbhold_down[(int)kk] = now; gh_kbhold_pend[(int)kk] = false; gh_kb_addkey(kk, true); }
                else if (gh_kbhold_down[(int)kk] != 0 && now - gh_kbhold_down[(int)kk] < 100u) { gh_kbhold_pend[(int)kk] = true; gh_kbhold_due[(int)kk] = gh_kbhold_down[(int)kk] + 100u; }
                else { gh_kbhold_down[(int)kk] = 0; gh_kb_addkey(kk, false); }
                return true;
            }
#endif
            gh_kb_addkey(kk, d);
        }
        return true; }
    case SDL_MOUSEMOTION: {   /* r020 (#249-2): 호스트 마우스 → 코어 PC-98 버스마우스. 창 픽셀 이동량을 640 폭 기준으로 환산 */
        if (!(gApp.mouse_game && gApp.boot_tick && !gApp.menu_open)) { static int sk = 0; if (e.type == SDL_MOUSEMOTION && (sk++ % 200) == 0) gh_log("HOST MOUSEFWD skip mouse_game=%d boot=%d menu=%d x=%d y=%d", (int)gApp.mouse_game, (int)(gApp.boot_tick != 0), (int)gApp.menu_open, e.motion.x, e.motion.y); return false; }   /* t48c (#639 ③) */
        int ww = 640, wh = 400; if (gApp.win) SDL_GetWindowSize(gApp.win, &ww, &wh); float sc = 640.0f / (float)(ww > 0 ? ww : 640);
        { float fdx = (float)e.motion.xrel * sc, fdy = (float)e.motion.yrel * sc; kh_vmouse_move_rel(fdx, fdy);   /* t48c (#639 ③): 코어로 넘긴 이동량을 20번마다(처음 한 번 포함) 한 줄로 */
      static float mfx = 0, mfy = 0; static int mfn = 0; mfx += fdx; mfy += fdy; mfn++;
      if (mfn == 1 || mfn % 20 == 0) { gh_log("HOST MOUSEFWD dx=%.1f dy=%.1f x=%d y=%d btn=%u n=%d", (double)mfx, (double)mfy, e.motion.x, e.motion.y, (unsigned)SDL_GetMouseState(NULL, NULL), mfn); mfx = 0; mfy = 0; } return true; } }
    case SDL_MOUSEBUTTONDOWN: case SDL_MOUSEBUTTONUP: {
        if (!(gApp.mouse_game && gApp.boot_tick && !gApp.menu_open)) { static int sk = 0; if (e.type == SDL_MOUSEMOTION && (sk++ % 200) == 0) gh_log("HOST MOUSEFWD skip mouse_game=%d boot=%d menu=%d x=%d y=%d", (int)gApp.mouse_game, (int)(gApp.boot_tick != 0), (int)gApp.menu_open, e.motion.x, e.motion.y); return false; }   /* t48c (#639 ③) */
        int b = e.button.button == SDL_BUTTON_LEFT ? 0 : e.button.button == SDL_BUTTON_RIGHT ? 1 : e.button.button == SDL_BUTTON_MIDDLE ? 2 : -1;
        if (b >= 0) { kh_vmouse_button(b, e.type == SDL_MOUSEBUTTONDOWN); gh_log("HOST MOUSEFWD dx=0.0 dy=0.0 x=%d y=%d btn=%u button=%d down=%d", e.button.x, e.button.y, (unsigned)SDL_GetMouseState(NULL, NULL), b, e.type == SDL_MOUSEBUTTONDOWN ? 1 : 0); } return true; }
    default: return false;
    }
}
