bool kh_ide_cd_busy(void);   /* ide_K118.cpp */
static bool gh_test_cdbusy(void) { static const bool on = getenv("KH_SAVE_CDBUSY") != NULL; return on; }   /* K-420 test only: --ovact waits for a moment when the game is reading the CD */
#if !defined(KH_ZZDIAG) && defined(__ANDROID__)   /* zz15w: 윈도(MSVC)에서는 진단 블록(asm 라벨·clock_gettime) 제외 — 안드는 그대로 */
#define KH_ZZDIAG 1
#endif
/* M15c: W5에서 빠진 KH_ZZDIAG 복원 (CHRMS 대조 + REGHIT 틱에 필요) */
#include "kh_chmix.h"   /* M15c */
extern "C" void kh_probe_set(int); /* zz6: probe2 (iohandler.cpp) */
#include <time.h>   /* v076zz #4878 clock_gettime */
#include <atomic>   /* K-011: kh_mpu401_seen */
static void gh_finish(int rc);   /* t139: 전방 선언 */
/* app/gfx_events.h -- S9b: GFX_Events. Moved unchanged from gensei_host.cpp lines 1795-1992 (as of t54t). Included in place; single translation unit. */
/* t789: 효과음 감지 진동(안드로이드) — 믹서 출력 에너지(gensei_out_sumsq/n 누적값)의 짧은 구간 RMS 가 느린 평균보다 갑자기 크면 짧게 울린다.
   android.ini: vibe_snd=0 off (default on) - vibe_sens=20..500 sensitivity (default 100, higher = stronger response). No vibration in menus or while paused. */
extern double gensei_out_sumsq; extern unsigned long long gensei_out_n;
#ifdef KH_USE_FLUIDSYNTH   /* K-011 */
extern std::atomic<unsigned> kh_mpu401_seen;
#endif
#ifdef KH_ZZDIAG   /* M7 CHRMS: 코어 pc98_mix_CallBack이 누적(오디오 경로) — 읽기만 */
extern double kh_chrms_sq[]; extern unsigned long long kh_chrms_n[];
extern double kh_chrms_ssgv_sq; extern unsigned long long kh_chrms_ssgv_n;   /* M20 */
extern double kh_chrms_ssgv_sq; extern unsigned long long kh_chrms_ssgv_n;   /* M20 */
#endif
static void gh_vibe(int ms, int amp);
static void gh_vibe_audio_tick(unsigned now) {
#ifdef __ANDROID__
    static double ps = 0; static unsigned long long pn = 0; static float avg = -1.0f; static unsigned lastv = 0, lastt = 0; static int on = -1; static float sens = 1.0f; static int logn = 0;
    if (on < 0) { on = 1; sens = 1.0f; FILE * f = fopen((gApp.exedir + "\\android.ini").c_str(), "r");
        if (f) { char ln[300]; while (fgets(ln, sizeof ln, f)) { if (!strncmp(ln, "vibe_snd=", 9)) on = atoi(ln + 9) ? 1 : 0; else if (!strncmp(ln, "vibe_sens=", 10)) { int v = atoi(ln + 10); if (v < 20) v = 20; if (v > 500) v = 500; sens = (float)v / 100.0f; } } fclose(f); }
        gh_log("vibe_snd: %s sens=%.2f", on ? "on" : "off", (double)sens); }
    if (!on || gApp.menu_open || gApp.headless) { pn = gensei_out_n; ps = gensei_out_sumsq; return; }
    if (now - lastt < 24u) return;
    const unsigned long long n = gensei_out_n; const double sq = gensei_out_sumsq;
    if (n < pn || sq < ps) { pn = n; ps = sq; lastt = now; return; }   /* 다른 쪽(RMS 창 시작 등)이 누적값을 0 으로 되돌림 */
    const unsigned long long dn = n - pn; if (dn < 800ull) return;
    const float rms = (float)sqrt((sq - ps) / (double)dn); pn = n; ps = sq; lastt = now;
    if (avg < 0.0f) avg = rms;
    const float thr = avg * (1.0f + 0.9f / sens) + 350.0f / sens;
    if (rms > thr && now - lastv >= 110u) {
        const float d = rms - avg; int amp = 70 + (int)(d / 40.0f); if (amp > 255) amp = 255; int ms = 14 + (int)(d / 400.0f); if (ms > 40) ms = 40;
        lastv = now; gh_vibe(ms, amp); if (logn < 24) { logn++; gh_log("vibe_snd #%d rms=%.0f avg=%.0f -> %dms amp=%d", logn, (double)rms, (double)avg, ms, amp); }
    }
    avg += (rms - avg) * 0.04f;
#else
    (void)now;
#endif
}
void GFX_Events(void) {
    kh_burn_maybe_selftest();   /* K-367: KH_BURN_SELFTEST 환경변수가 있을 때만 1회 */
    {   /* K-184 #9: 실행 중 프론트엔드 전환 요청(fe_switch.txt: 1행 raw·2행 entry).
         * 자바(뜬 앱에 온 인텐트)·외부 런처가 적는다. 정상 종료 경로(창 안 전환 kind 3 →
         * gh_play_commit+리셋, 불가하면 재실행 폴백)를 탄다. 메뉴 열림·미부팅 때는 다음 틱에. */
        static unsigned fe_last_ = 0;
        unsigned fe_now_ = SDL_GetTicks();
        if (gApp.boot_tick && !gApp.menu_open && !gApp.quit && !gApp.inwin_req && fe_now_ - fe_last_ >= 500u) {
            fe_last_ = fe_now_;
            std::string pp_ = gh_fe_pending_path();
            if (!pp_.empty()) {
                FILE * ff_ = fopen(pp_.c_str(), "rb");
                if (ff_) {
                    std::string all_; { char b_[2048]; size_t n_ = fread(b_, 1, sizeof b_ - 1, ff_); if (n_ > 0) { b_[n_] = 0; all_ = b_; } }
                    fclose(ff_); remove(pp_.c_str());
                    while (!all_.empty() && (all_.back() == '\n' || all_.back() == '\r')) all_.pop_back();
                    if (!all_.empty()) {
                        std::string raw_ = all_, entry_;
                        size_t nl_ = all_.find('\n'); if (nl_ != std::string::npos) { raw_ = all_.substr(0, nl_); entry_ = all_.substr(nl_ + 1); while (!entry_.empty() && (entry_.back() == '\r' || entry_.back() == '\n')) entry_.pop_back(); }
                        std::string out_; int k_ = raw_.empty() ? 0 : gh_fe_resolve(raw_, out_);
                        gh_log("FE poll raw='%s' entry='%s' -> kind=%d out='%s'", raw_.c_str(), entry_.c_str(), k_, out_.c_str());
                        if ((k_ == 1 && out_ == gApp.pid) || (k_ >= 2 && gApp.cur_game >= 0 && gApp.cur_game < (int)gApp.ui_.games.size() && out_ == gh_direct_path(gApp.ui_.games[gApp.cur_game].id))) gh_log("FE poll same game, ignore");
                        else if (k_ > 0) {
                            gApp.inw_sel_id.clear(); gApp.fe_direct.clear();
                            if (k_ == 1) gApp.inw_sel_id = out_; else gApp.fe_direct = out_;
                            gApp.inwin_target = entry_; prof::g_entry_req = entry_;
                            gApp.inwin_req = 3; GH_QUITSET();
                        }
                    }
                }
            }
        }
    }
    static unsigned int last_ev = 0;
    unsigned int now = SDL_GetTicks();
    pdg::HkT pd_ge(0); static unsigned pd_ec = 0; const bool pd_run = pdg::run_hooks(pd_ec);   /* #P4: 구간 재기 + evdiv(기본 1 = 매번 = 지금 동작 그대로) */
    { pdg::HkT h(1); if (pd_run) kh_input_tick(); }
    kh_stk_mouse_ok = gApp.mouse_game && gApp.boot_tick && !gApp.menu_open && !kbov::g_vis;   /* #624 */
    { pdg::HkT h(2); if (pd_run) kh_stk_tick(); }
    { pdg::HkT h(3); if (pd_run) kha_ld_tick(now); }
    if (now != last_ev) {
        last_ev = now;
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (gh_evpre(e, -1)) continue;
            if (kh_burn_sdl_activity(e)) continue;   /* K-367: 어둡게 한 위 화면을 깨운 그 입력은 넘기지 않는다 */
            pwr::shorten(e);   /* C1R4: input passes, fade shortens */
            if (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_FOCUS_LOST) kbov::release_all();   /* t46x: 창 포커스를 잃으면 잠긴 키 포함 전부 해제 */
            if (e.type == SDL_KEYDOWN && (e.key.keysym.mod & KMOD_ALT) && !gApp.headless && gApp.win && (!gApp.dosgame || (e.key.keysym.mod & KMOD_CTRL) || e.key.keysym.sym == SDLK_RETURN)) {   /* r010 화면 단축키(Alt+…): PC-98 에는 Alt 가 없어 게임 키와 겹치지 않음. K-409: 도스에서는 Ctrl+Alt+… (전체 화면 Alt+Enter 만 그대로) */
                SDL_Keycode k = e.key.keysym.sym; bool hit = true;
                if (k == SDLK_RETURN) { bool fs = (SDL_GetWindowFlags(gApp.win) & SDL_WINDOW_FULLSCREEN_DESKTOP) == SDL_WINDOW_FULLSCREEN_DESKTOP; SDL_SetWindowFullscreen(gApp.win, fs ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP); SDL_ShowCursor(fs ? SDL_ENABLE : SDL_DISABLE); gh_log("SCREEN fullscreen=%d", fs ? 0 : 1); gh_osd(fs ? phr_("창 모드") : phr_("전체화면")); }
                else if (k == SDLK_1) { gApp.fit = FIT_43; gh_log("SCREEN fit=4:3"); gh_osd(phr_("화면 4:3")); }
                else if (k == SDLK_2) { gApp.fit = FIT_1610; gh_log("SCREEN fit=16:10"); gh_osd(phr_("화면 16:10")); }
                else if (k == SDLK_3) { gApp.fit = FIT_INT; gh_log("SCREEN fit=integer"); gh_osd(phr_("화면 정수배")); }
                else if (k == SDLK_m) { gApp.mouse_free = !gApp.mouse_free; gh_log("HOTKEY 마우스 가둠 %s", gApp.mouse_free ? "해제" : "복귀"); gh_osd(gApp.mouse_free ? phr_("마우스 가둠 해제 (Alt+M 으로 다시 가둠)") : phr_("마우스 가둠 복귀")); }   /* t43m: 가둠 해제키 */
                else if (k == SDLK_s) { gApp.shader = (gApp.shader + 1) % SH_N; gh_log("SCREEN shader=%d", (int)gApp.shader); static const char * const sn[SH_N] = { "nearest", "sharp", "crt" }; gh_osd(std::string(phr_("셰이더 ")) + sn[gApp.shader % SH_N]); }
                else if (k == SDLK_UP) { float c = gApp.curve + 0.01f; gApp.curve = c > 0.10f ? 0.10f : c; gh_log("SCREEN curve=%.2f", (double)gApp.curve); { char b[32]; snprintf(b, sizeof b, "곡면 %.2f", (double)gApp.curve); gh_osd(b); } }
                else if (k == SDLK_DOWN) { float c = gApp.curve - 0.01f; gApp.curve = c < 0.0f ? 0.0f : c; gh_log("SCREEN curve=%.2f", (double)gApp.curve); { char b[32]; snprintf(b, sizeof b, "곡면 %.2f", (double)gApp.curve); gh_osd(b); } }
                else if (k == SDLK_F5) { if (gApp.boot_tick) { std::string p = gh_slot_path(); bool ok = gh_do_save(p, false); gh_log("HOTKEY save quick %s", ok ? "OK" : "FAIL"); gh_osd(ok ? phr_("퀵 슬롯에 저장했습니다") : phr_("저장에 실패했습니다"), 2000); } }
                else if (k == SDLK_F9) { if (gApp.boot_tick) { std::string p = gh_slot_path(true); bool ok = gh_do_load(p); gh_log("HOTKEY load quick %s", ok ? "OK" : "FAIL"); gh_osd(ok ? std::string(phr_("퀵 슬롯을 불러왔습니다")) : gh_load_fail_msg(phr_("불러오기에 실패했습니다")), ok || g_load_why_.empty() ? 2000 : 9000); } }
                else if (k == SDLK_k) { if (!gApp.headless && gApp.use_gl && gApp.boot_tick) gh_kb_toggle(); }   /* t46x: Alt+K = 화면 키보드 켜고 끄기 */
                else if (k == SDLK_p) { if (gApp.boot_tick) gh_bk_pause_set(!gApp.bk_paused, "Alt+P"); }   /* t47a: Alt+P = 자동 입력 일시정지/재개 */
                else if (k == SDLK_LEFTBRACKET || k == SDLK_RIGHTBRACKET) gh_wm_hotkey(e);
                else hit = false;
                if (hit) continue;
            }
            if (gh_vpad_event(e)) continue;   // virtual pad (side bands)
            if (gh_kbd_event(e)) continue;   /* t46x: 화면 키보드·토글 버튼(메뉴 > 키보드 > 게임 순서) */
            if (!gApp.menu_open && gh_game_event(e)) continue;
            if (gensei_input_event(e)) continue;
            if (e.type == SDL_QUIT) { gh_log("SDL_QUIT"); gh_autosave_leave("window closed"); GH_QUITSET(); }
        }
        if (!gApp.headless) gh_wm_poll();
        { extern bool user_cursor_locked; bool lk = gApp.mouse_game && gApp.boot_tick && !gApp.menu_open; if (lk != user_cursor_locked) { user_cursor_locked = lk; gh_log("mouse: 코어 user_cursor_locked=%d (PC-98 버스마우스는 이 값이 참이어야 이동량을 받는다)", (int)lk); } }   /* r021: 코어 Mouse_CursorMoved 는 user_cursor_locked 일 때만 pc98_mouse_movement_apply 를 부른다 (r020 에서 커서가 안 움직인 원인) */
        if (!gApp.headless && gApp.win) { bool want = gApp.mouse_game && gApp.boot_tick && !gApp.menu_open && !gApp.mouse_free && !kbov::g_vis && !kh88_pc88_mode(); if (want != gApp.relmouse) { gApp.relmouse = want; SDL_SetRelativeMouseMode(want ? SDL_TRUE : SDL_FALSE); gh_log("mouse: SDL 상대 마우스 모드 %s", want ? "켬" : "끔");
#ifndef __ANDROID__
            static bool told_ = false; if (want && !told_) { told_ = true; gh_osd(phr_("마우스를 창에 가뒀습니다 (Alt+M 으로 풀기)"), 4000); gh_log("mouse: 가둠 안내"); }   /* K-397 (이슈 22): 처음 가둘 때 한 번. 88 엔진은 마우스를 안 받아 가두지 않음 */
#endif
        } }
        khd_pump();   /* v076b: 아래 화면 터치 대기열 */
        if (gApp.menu_req) { gApp.menu_req = false; kh_vm_est_reset(); gh_menu_run(); }   /* K-184: 메뉴를 열면 커서 추정 리셋 */
        if (gApp.boot_tick) {
            unsigned int since = now - gApp.boot_tick;
            if (!gApp.bk_started) { gApp.bk_started = true; gApp.bk_last = now; gApp.bk_t = since; }   /* t47a: 자동 입력 시계 - 일시정지·메뉴 시간은 빼고 흐른다 */
            { int dd = (int)(now - gApp.bk_last); if (dd > 0) { if (!gApp.bk_paused) gApp.bk_t += (unsigned)dd; gApp.bk_last = now; } }
            if (gApp.bkp_to && !gApp.bkp_a && since >= gApp.bkp_from) { gApp.bkp_a = true; gh_bk_pause_set(true, "CLI"); }
            if (gApp.bkp_to && !gApp.bkp_b && since >= gApp.bkp_to) { gApp.bkp_b = true; gh_bk_pause_set(false, "CLI"); }
            for (size_t oi_ = 0; oi_ < gh_ovact_cli.size(); oi_++) if (gh_ovact_cli[oi_].second > 0 && since >= gh_ovact_cli[oi_].first && (!gh_test_cdbusy() || kh_ide_cd_busy())) { const int oa_ = gh_ovact_cli[oi_].second; gh_ovact_cli[oi_].second = 0; gh_ov_act(oa_); }   /* K-241 시험용 */
            if (gApp.menupause_to && !gApp.menupause_a && since >= gApp.menupause_from) { gApp.menupause_a = true; gApp.menupause_on = true;
#ifdef KH_USE_FLUIDSYNTH
                kh_midi_pause(true);
#endif
                { unsigned long long mfn = 0; std::map<std::string, khwd::Ch>::iterator mfi = khwd::chs.find("MIXFINAL"); if (mfi != khwd::chs.end()) mfn = mfi->second.n; gh_log("MENU-PAUSE on (K-077 menupause %u) since=%u wavframes=%llu", gApp.menupause_from, since, mfn); } }
            if (gApp.menupause_to && !gApp.menupause_b && since >= gApp.menupause_to) { gApp.menupause_b = true; gApp.menupause_on = false;
#ifdef KH_USE_FLUIDSYNTH
                kh_midi_pause(false);
#endif
                { unsigned long long mfn = 0; std::map<std::string, khwd::Ch>::iterator mfi = khwd::chs.find("MIXFINAL"); if (mfi != khwd::chs.end()) mfn = mfi->second.n; gh_log("MENU-PAUSE off (K-077 menupause %u) since=%u wavframes=%llu", gApp.menupause_to, since, mfn); } }

            if (gApp.play_last && !gApp.menu_open) gApp.play_ms += now - gApp.play_last; gApp.play_last = now;
            while (gApp.next_mouse < gApp.amouse.size() && since >= gApp.amouse[gApp.next_mouse].at_ms) {   /* r020: 시험용 자동 마우스 - SDL 이벤트로 밀어 넣어 실제 입력 경로(gh_game_event)를 지나게 한다 */
                const GMouse & m = gApp.amouse[gApp.next_mouse]; SDL_Event se; memset(&se, 0, sizeof se);
                if (m.act == 0 || m.dx != 0 || m.dy != 0) { se.type = SDL_MOUSEMOTION; se.motion.xrel = (int)m.dx; se.motion.yrel = (int)m.dy; SDL_PushEvent(&se); memset(&se, 0, sizeof se); }
                if (m.act) { se.type = (m.act == 1 || m.act == 3) ? SDL_MOUSEBUTTONDOWN : SDL_MOUSEBUTTONUP; se.button.button = (m.act <= 2) ? SDL_BUTTON_LEFT : SDL_BUTTON_RIGHT; se.button.state = (m.act == 1 || m.act == 3) ? SDL_PRESSED : SDL_RELEASED; SDL_PushEvent(&se); }
                gh_log("automouse #%u at %u ms dx=%.0f dy=%.0f act=%d", (unsigned)gApp.next_mouse, since, (double)m.dx, (double)m.dy, m.act); gApp.next_mouse++;
            }
            while (gApp.next_inj < gApp.inj.size() && since + gApp.inj_base >= gApp.inj[gApp.next_inj].at) { gh_inj_run(gApp.inj[gApp.next_inj], since + gApp.inj_base); gApp.next_inj++; }   /* t48e (#648): --inject · t51a: 창 안 전환을 건너도 시험 시계가 이어지게 g_inj_base 를 더한다 */
            kbov::tick(); gh_vpad_tick(); gh_vibe_audio_tick(now);   /* t52f: 빠른 불러오기 길게 누름(0.6초) 판정 */
            if (!gApp.headless && gApp.win && gApp.use_gl) gh_kbtest_tick(since);   /* t46x 시험 전용(옵션이 없으면 아무 일도 안 함) */
            kh_vmouse_pump();   /* t34: 호스트 마우스 이동량을 20ms 마다 ±100 이하로 코어에 */
#if defined(__ANDROID__)
            gh_kbhold_tick();   /* t85: deferred release of short key presses */
#endif
            if (gApp.key_down != KBD_NONE && now >= gApp.key_release_at) { gh_kb_addkey(gApp.key_down, false); gApp.key_down = KBD_NONE; }
            if (!gApp.bk_paused && gApp.next_bk < gApp.prof_.bootkeys.size() && gApp.bk_t >= gApp.prof_.bootkeys[gApp.next_bk].at_ms && gApp.key_down == KBD_NONE) {   /* t36cd: bootkeys - 실행 항목이 정한 부팅 후 키·명령 */
                gApp.key_down = gApp.prof_.bootkeys[gApp.next_bk].key; gApp.key_release_at = now + gApp.keyhold;
                gh_kb_addkey(gApp.key_down, true);
                gh_log("bootkey #%u at %u ms", (unsigned)gApp.next_bk, gApp.bk_t); gApp.next_bk++; }
            { size_t nst = 0; for (const GKey & kk : gApp.prof_.bootkeys) if ((size_t)kk.step > nst) nst = (size_t)kk.step;   /* t47a: 단계 OSD 줄(번호 = 편집 화면 단계 번호, 아직 안 나간 첫 키의 단계) */
              std::string bs;
              if (nst && (gApp.bk_osd_on || gApp.bk_paused)) {
                  if (gApp.next_bk < gApp.prof_.bootkeys.size()) { const GKey & kk = gApp.prof_.bootkeys[gApp.next_bk]; int rem = (int)kk.at_ms - (int)gApp.bk_t; if (rem < 0) rem = 0; char bb[96]; snprintf(bb, sizeof bb, phr_("자동입력 %d/%u · 다음 %d.%d초 "), kk.step, (unsigned)nst, rem / 1000, (rem % 1000) / 100); bs = std::string(bb) + kk.lab; }
                  else if (gApp.bk_osd_on) { if (!gApp.bk_done_at) gApp.bk_done_at = now ? now : 1; if (now - gApp.bk_done_at < 3000) bs = phr_("자동입력 완료 ") + std::to_string(nst) + "/" + std::to_string(nst); }
                  if (gApp.bk_paused && !bs.empty()) bs = phr_("[일시정지] ") + bs;
              }
              gApp.bk_osd = bs; }

            if (gApp.autokeys && gApp.next_key < gApp.prof_.keys.size() && since >= gApp.prof_.keys[gApp.next_key].at_ms && gApp.key_down == KBD_NONE) {
                gApp.key_down = gApp.prof_.keys[gApp.next_key].key; gApp.key_release_at = now + gApp.keyhold;
                gh_kb_addkey(gApp.key_down, true);
                gh_log("autokey #%u at %u ms", gApp.next_key, since);
                gApp.next_key++;
            }
            if (gApp.save_ms && !gApp.save_done && since >= gApp.save_ms) {
                gApp.save_done = true;
                gh_dump_named("pre_save", since);
                gh_do_save(gApp.state_path.empty() ? gh_slot_path() : gApp.state_path, true);
                gApp.ev_tick = now ? now : 1;
            }
            gh_w98_tick(now);
            if (gApp.load_ms && !gApp.load_done && since >= gApp.load_ms) {
                gApp.load_done = true;
                gh_dump_named("pre_load", since);
                gh_do_load(gApp.state_path.empty() ? gh_slot_path(true) : gApp.state_path);
                gApp.ev_tick = now ? now : 1;
            }
            {   /* K-409: 게임이 디스크에 쓴 마지막 조각은 C 라이브러리 버퍼에 남아, 게임이 디스크를 다시 건드려야 파일로 간다. 저장하고 가만히 있는 게임에서 앱이 강제로 꺼지면(폰이 앱을 치울 때 등) 그 조각이 사라졌다(0.8.2 에서 재현: 여덟 가운데 마지막 하나). 0.2초마다 내보낸다 */
                static unsigned fl_ = 0; const unsigned fn_ = SDL_GetTicks(); if (fn_ - fl_ >= 200u) { fl_ = fn_; for (int i = 0; i < 4; i++) if (gApp.disk_fh[i] && !gApp.disk_wp[i].empty()) fflush(gApp.disk_fh[i]); } }
            { static bool told_ = false; if (!told_ && kh_cda_stuck(5000)) { told_ = true; gh_log("old state: the game keeps asking for the CD music position"); gh_osd(phr_("cd_old_state"), 15000u); } }   /* K-409 */
            if (gApp.note_until && gApp.note == phr_("바뀐 파일을 반영했습니다")) gApp.note_until = 0;   /* 메뉴에서만 뜻이 있는 말이라 게임 화면에는 안 띄운다 */
            if (gApp.note_until && !gApp.quit && !gApp.resume_slot && since >= 300) {   /* K-409: 켜는 동안 정한 안내(원본이 바뀜 · 자리 부족 · 도스 폴더)는 메뉴로 돌아가야만 보였다. 게임 화면에도 띄운다. 다른 안내가 떠 있으면 그것이 끝난 뒤 */
                const unsigned tn_ = SDL_GetTicks(); static unsigned bt_ = 0; if (bt_ != gApp.boot_tick) { bt_ = gApp.boot_tick; if (tn_ > gApp.note_until) gApp.note_until = tn_ + 1u; }   /* 켜는 데 오래 걸려 벌써 지난 것도 한 번은 */
                if (tn_ > gApp.note_until && !(gApp.osd_until && tn_ < gApp.osd_until)) gApp.note_until = 0;
                else if (!(gApp.osd_until && tn_ < gApp.osd_until)) { const unsigned left_ = gApp.note_until > tn_ ? gApp.note_until - tn_ : 0; if (gApp.note.find('\n') == std::string::npos) gApp.note += "\n"; gh_osd(gApp.note, left_ > 7000u ? left_ : 7000u); gh_log("NOTE shown in game: %s", gApp.note.c_str()); gApp.note_until = 0; }
            }
            if (gApp.resume_slot && since >= 300 && (!gApp.dosgame || gh_dos_resume_ready(since))) {   /* r012: UI 에서 「이어하기」로 시작 (t798: 2000→300 ms - 2초 안에 메뉴를 열면 로드가 안 불리던 문제) */
                int sl = gApp.resume_slot - 1; gApp.resume_slot = 0;
                bool ok = gh_do_load(gh_slot_r(gApp.cur_game, sl)); gh_log("RESUME slot %d %s", sl + 1, ok ? "OK" : "FAIL"); gh_osd(ok ? phr_("슬롯 ") + ui::Ui::slot_lbl(sl) + phr_(" 에서 이어합니다") : gh_load_fail_msg(phr_("이어하기에 실패했습니다")), ok || g_load_why_.empty() ? 2000 : 12000);
            }
            if (gApp.bt_x) {   /* 시험: 배속 비율 실측 (--boosttest 시작초,길이초,배율) */
                static unsigned w0 = 0, p0 = 0; static int ph = 0; static unsigned lastlog = 0;
                if (ph == 0 && since >= gApp.bt_at) { ph = 1; w0 = now; p0 = (unsigned)PIC_Ticks; for (int i = 0; i < 5; i++) if (ui::Settings().boost_x() >= 0 && (i == 0 ? 2 : i == 1 ? 3 : i == 2 ? 4 : i == 3 ? 6 : 8) == gApp.bt_x) gApp.ui_.g.bmult = i; gApp.ui_.g.bmode = 2; gApp.boost_hold = true; gh_boost_update(); gh_log("BOOSTTEST start wall=%u game=%u x=%d", since, p0, gApp.bt_x); }
                if (ph == 1 && now - lastlog >= 500) { lastlog = now; gh_log("BOOSTTEST wall+%u game+%u", now - w0, (unsigned)PIC_Ticks - p0); }
                if (ph == 1 && now - w0 >= gApp.bt_len) { ph = 2; unsigned dw = now - w0, dg = (unsigned)PIC_Ticks - p0; gApp.boost_hold = false; gh_boost_update(); gh_log("BOOSTTEST done wall=%u game=%u ratio=%.3f", dw, dg, dw ? (double)dg / dw : 0.0); }
            }
            if (gApp.swap_ms && !gApp.swap_done && since >= gApp.swap_ms) {   /* 시험: 실행 중 디스크 교체 */
                gApp.swap_done = true; auto fi = gApp.fdfiles.find(gApp.prof_.id); bool ok = false;
                if (fi != gApp.fdfiles.end() && gApp.swap_idx >= 0 && gApp.swap_idx < (int)fi->second.size()) ok = gh_attach(gApp.swap_drv, fi->second[gApp.swap_idx].c_str(), true);
                gh_log("SWAPTEST drive=%d idx=%d %s", gApp.swap_drv, gApp.swap_idx, ok ? "OK" : "FAIL");
            }
            if (gApp.axistest) {   /* 시험: R2 축 이벤트를 밀어 넣어 배속 on/off 와 로그를 확인 */
                static int ph = 0; SDL_Event ev; SDL_zero(ev); ev.type = SDL_CONTROLLERAXISMOTION; ev.caxis.axis = SDL_CONTROLLER_AXIS_TRIGGERRIGHT;
                if (ph == 0 && since >= 2000) { ph = 1; ev.caxis.value = 30000; SDL_PushEvent(&ev); gh_log("AXISTEST push 30000"); }
                if (ph == 1 && since >= 3500) { ph = 2; ev.caxis.value = 0; SDL_PushEvent(&ev); gh_log("AXISTEST push 0"); }
            }
            if (gApp.caps_len) {   /* 시험: CAPS(빨리 넘김) 누름 (--capstest 시작초,길이초) */
                static int ph = 0;
                if (ph == 0 && since >= gApp.caps_at) { ph = 1; gh_kb_addkey(KBD_capslock, true); gh_log("CAPSTEST down at %u game=%u", since, (unsigned)(PIC_Ticks - gApp.pic0)); }
                if (ph == 1 && since >= gApp.caps_at + gApp.caps_len) { ph = 2; gh_kb_addkey(KBD_capslock, false); gh_log("CAPSTEST up at %u game=%u", since, (unsigned)(PIC_Ticks - gApp.pic0)); }
            }
            if (gApp.ev_tick) {
                static const unsigned offs[3] = { 100, 1000, 3000 };
                static unsigned next_post = 0;
                if (next_post < 3 && now - gApp.ev_tick >= offs[next_post]) { gh_dump_named(gApp.save_done && !gApp.load_done ? "post_save" : "post_load", offs[next_post]); next_post++; }
            }
            if (gApp.glmx_ms && !gApp.glmx_done && gApp.use_gl && since >= gApp.glmx_ms) {   /* r010 시험: 화면 설정 조합별 렌더 결과를 GL 에서 읽어 PNG 로 */
                gApp.glmx_done = true;
                struct C { int fit, sh; float cv; const char * tag; };
                static const C cs[] = { {FIT_43, SH_SHARP, 0.f, "fit43_sharp"}, {FIT_43, SH_CRT, 0.f, "fit43_crt_flat"}, {FIT_43, SH_CRT, 0.04f, "fit43_crt_curve004"},
                                        {FIT_43, SH_NEAREST, 0.f, "fit43_nearest"}, {FIT_1610, SH_SHARP, 0.f, "fit1610_sharp"}, {FIT_INT, SH_NEAREST, 0.f, "int_nearest"} };
                int w = 0, h = 0; SDL_GL_GetDrawableSize(gApp.win, &w, &h);
                gh_log("GLMATRIX start drawable=%dx%d frame=%dx%d vsync=%d", w, h, gApp.fbw, gApp.fbh, (int)gApp.vsync);
                for (unsigned i = 0; i < sizeof(cs) / sizeof(cs[0]); i++) {
                    gApp.fit = cs[i].fit; gApp.shader = cs[i].sh; gApp.curve = cs[i].cv; SDL_Delay(250);
                    snprintf(gApp.shot_path, sizeof(gApp.shot_path), "%s\\gl_%s_%s.png", gApp.outdir.c_str(), gApp.prof_.id, cs[i].tag);
                    gApp.shot_req = 1; for (int t = 0; t < 400 && gApp.shot_req; t++) SDL_Delay(5);
                    gh_log("GLMATRIX %s done=%d", cs[i].tag, gApp.shot_req ? 0 : 1);
                }
                gApp.fit = FIT_43; gApp.shader = SH_SHARP; gApp.curve = 0;
            }
            static unsigned int next_scr = 0;
            if (next_scr < gApp.scrshots_ms.size() && since >= gApp.scrshots_ms[next_scr]) { gApp.scr_req = true; next_scr++; }
            if (gApp.setvol_b >= 0 && gApp.boot_tick && !gApp.vol_forced && since >= 3000) { gApp.vol_forced = true; ui::Settings sv = gApp.ui_.effective(gApp.cur_game); sv.bgm = gApp.setvol_b; sv.se = gApp.setvol_s; sv.vo = gApp.setvol_s; gh_apply_volume(sv); }
            { static bool dsn_once = false; if (!dsn_once && gApp.boot_tick && since >= 1500) { dsn_once = true; gh_apply_settings(gApp.ui_.effective(gApp.cur_game), false); } }   /* 641: first apply after boot */
            { static unsigned lastc = 0; if (gApp.boot_tick && since - lastc >= 500) { lastc = since; MixerChannel * cdc = MIXER_FindChannel("CDAUDIO"); if (cdc) cdc->SetVolume(gh_cda_gain, gh_cda_gain); } }   /* t831: CD-DA 채널은 첫 재생 때 생기므로 주기적으로 BGM 배율을 건다 */
            kh_wavdump_tick(since);   /* t832: 파형 덤프 시작 시각 확인 */
            KHLK_HOOK(since); kh_linediag_tick(since);   /* t836: 줄 진단 */
            if (gApp.ui_.g.zzdiag && gApp.rms_from && !gApp.rms_started && since >= gApp.rms_from) { gApp.rms_started = true; gensei_out_sumsq = 0; gensei_out_n = 0; gh_log("RMS window start @%u ms", since); }   /* v076zz14-5257: OUTRMS 시작줄도 진단 로그 — 끔이면 리셋·로그 없음 */
            static unsigned int next_shot = 0;
            if (next_shot < gApp.shots_ms.size() && since >= gApp.shots_ms[next_shot]) { gh_dump_shot(gApp.shots_ms[next_shot]); next_shot++; }
            { static bool n88 = false; if (!n88 && (unsigned)SegValue(cs) == 0xE800u && (reg_eip & 0xffffu) < 0x10u) { n88 = true;   /* t43k (#334 A2): N88-BASIC ROM 진입 = PC 판 미지원 - 안내 후 정상 종료 */
                gh_log("N88: reached E800:%04x (t=%u) - this title needs N88-BASIC: not supported", (unsigned)(reg_eip & 0xffffu), since); if (!gApp.headless) { plat::msgbox_utf8(phr_("이 작품은 N88-BASIC 이 있어야 해서\n아직 켤 수 없습니다."), 0, 256); } GH_QUITSET(); } }
            if (gApp.ui_.g.zzdiag)   /* v076zz14-5260: GGPOLL도 진단 로그 — 끔이면 출력·계산 0 */
            { static unsigned gg_n = 0, gg_last = 0;   /* v076zx #4825: 가오가오 1235:0a5f~0a62 폴링 루프 진단 — 읽기만(동작 불변), 최대 60줄, 300ms 간격 */
              if (gg_n < 60 && (unsigned)SegValue(cs) == 0x1235u && (reg_eip & 0xffffu) >= 0x0a50u && (reg_eip & 0xffffu) <= 0x0a70u && since - gg_last >= 300) { gg_last = since; gg_n++;
                PhysPt gb_ = SegPhys(cs) + (reg_eip & 0xffffu); char gh_[160]; int gn_ = 0;
                for (int i = -12; i < 12; i++) gn_ += snprintf(gh_ + gn_, sizeof gh_ - gn_, "%02x%s", (unsigned)mem_readb(gb_ + i), i == -1 ? "|" : " ");
                gh_log("GGPOLL #%u t=%u CS:IP=%04x:%04x AX=%04x BX=%04x CX=%04x DX=%04x FL=%04x bytes(-12..+11)=%s", gg_n, since, (unsigned)SegValue(cs), (unsigned)(reg_eip & 0xffffu), (unsigned)(reg_eax & 0xffffu), (unsigned)(reg_ebx & 0xffffu), (unsigned)(reg_ecx & 0xffffu), (unsigned)(reg_edx & 0xffffu), (unsigned)(reg_flags & 0xffffu), gh_); } }
#ifdef KH_ZZDIAG   /* 4892: 진단 — 정식 판은 -DKH_ZZDIAG 없이(core board86.c 와 같은 스위치) */
            if (gApp.ui_.g.zzdiag)   /* v076zz14: 설정>진단>진단 로그 켬일 때만. 끔이면 이 한 분기로 끝나 비용 0 */
            { static unsigned zz_n = 0, zz_last = 0;   /* v076zz #4878: YM2608 확장(opn.extend)·reg 0x29 진단 — 읽기만(동작 불변), 3초 간격 최대 40줄 */
              if (zz_n < 40 && since - zz_last >= 3000) { zz_last = since; zz_n++;
                extern unsigned char khzz_opn[] asm("opn"); extern unsigned khzz_ring[] asm("kh_zz_ring");
                struct timespec zts_; clock_gettime(CLOCK_MONOTONIC, &zts_); unsigned znow_ = (unsigned)(zts_.tv_sec * 1000u + zts_.tv_nsec / 1000000u);
                char zr_[320]; int zn_ = 0; unsigned zc_ = khzz_ring[0];
                for (unsigned zk_ = (zc_ > 12 ? zc_ - 12 : 0); zk_ < zc_; zk_++) { unsigned ze0_ = khzz_ring[2 + (zk_ & 31) * 2], ze1_ = khzz_ring[3 + (zk_ & 31) * 2]; zn_ += snprintf(zr_ + zn_, sizeof zr_ - zn_, "%c%02x@-%ums ", (char)(ze0_ >> 8), (unsigned)(ze0_ & 0xffu), znow_ - ze1_); }
                char zx_[160]; int zm_ = 0; for (int zi_ = 0; zi_ < 32; zi_++) zm_ += snprintf(zx_ + zm_, sizeof zx_ - zm_, "%02x%s", (unsigned)khzz_opn[16 + 0x100 + zi_], (zi_ & 15) == 15 ? " " : "");
                gh_log("ZZDIAG #%u t=%u CS:IP=%04x:%04x opn.extend=%u ch=%u adpcmmask=%02x addr=%03x data=%02x reg29=%02x reg27=%02x reg2d-2f=%02x%02x%02x ext100-11f=%s| ring n=%u: %s", zz_n, since, (unsigned)SegValue(cs), (unsigned)(reg_eip & 0xffffu), (unsigned)khzz_opn[14], (unsigned)khzz_opn[13], (unsigned)khzz_opn[12], (unsigned)(*(const unsigned *)khzz_opn), (unsigned)khzz_opn[8], (unsigned)khzz_opn[16 + 0x29], (unsigned)khzz_opn[16 + 0x27], (unsigned)khzz_opn[16 + 0x2d], (unsigned)khzz_opn[16 + 0x2e], (unsigned)khzz_opn[16 + 0x2f], zx_, zc_, zr_); } }
#endif
            static unsigned int last_stat = 0;
            if (gApp.dumpcode && since / 2000 != last_stat && since > 12000) {
                PhysPt base = SegPhys(cs) + (reg_eip & (cpu.code.big ? 0xffffffffu : 0xffffu)); char hx[256]; int n = 0;
                for (int i = -16; i < 32; i++) n += snprintf(hx + n, sizeof hx - n, "%02x%s", (unsigned)mem_readb(base + i), i == -1 ? "|" : " ");
                gh_log("dumpcode: CS=%04x EIP=%08x base=%08x pmode=%d big=%d IF=%d | AX=%08x BX=%08x CX=%08x DX=%08x SI=%08x DI=%08x BP=%08x SP=%08x DS=%04x ES=%04x SS=%04x | PICm=%02x PICs=%02x", (unsigned)SegValue(cs), (unsigned)reg_eip, (unsigned)base, (int)cpu.pmode, (int)cpu.code.big, (int)GETFLAG(IF), (unsigned)reg_eax, (unsigned)reg_ebx, (unsigned)reg_ecx, (unsigned)reg_edx, (unsigned)reg_esi, (unsigned)reg_edi, (unsigned)reg_ebp, (unsigned)reg_esp, (unsigned)SegValue(ds), (unsigned)SegValue(es), (unsigned)SegValue(ss), (unsigned)IO_ReadB(0x02), (unsigned)IO_ReadB(0x0a));
                gh_log("dumpcode bytes (-16..+31, '|' = CS:IP 직전): %s", hx);
                { char st[256]; int m = 0; PhysPt sp0 = SegPhys(ss) + (reg_esp & 0xffffu);
                  for (int i = 0; i < 12; i++) m += snprintf(st + m, sizeof st - m, "%04x ", (unsigned)mem_readw(sp0 + i * 2));
                  char iv[400]; int k = 0; static const int vs[] = {0x08,0x09,0x0a,0x0b,0x0c,0x0d,0x12,0x13,0x14,0x1b};
                  for (unsigned i = 0; i < sizeof(vs) / sizeof(vs[0]); i++) k += snprintf(iv + k, sizeof iv - k, "%02x=%04x:%04x ", vs[i], (unsigned)mem_readw((PhysPt)(vs[i] * 4 + 2)), (unsigned)mem_readw((PhysPt)(vs[i] * 4)));
                  unsigned tnz = 0; for (unsigned i = 0; i < 80 * 25; i++) if (mem_readw((PhysPt)(0xA0000 + i * 2)) != 0) tnz++;
                  gh_log("dumpcode2: stack[ss:sp]=%s | ivt %s| textVRAM nonzero=%u gdc0.disp=%d gdc1.disp=%d [0827]@DS=%02x", st, iv, tnz, (int)pc98_gdc[0].display_enable, (int)pc98_gdc[1].display_enable, (unsigned)mem_readb(SegPhys(ds) + 0x827)); { extern uint8_t MOUSE_IRQ, p7fd8_8255_mouse_int_enable; extern unsigned int pc98_mouse_rate_hz; gh_log("dumpcode3: MOUSE_IRQ=%d mouse_int_enable=%d rate=%uHz", (int)MOUSE_IRQ, (int)p7fd8_8255_mouse_int_enable, pc98_mouse_rate_hz); } }
            }
            if (gApp.trace21 && since > 3000) {   /* r021 진단: 프레임마다 변화만 로그 (각 종류 상한) */
                extern int8_t p7fd9_8255_mouse_x, p7fd9_8255_mouse_y, p7fd9_8255_mouse_x_latch, p7fd9_8255_mouse_y_latch; extern uint8_t p7fd9_8255_mouse_sel, p7fd9_8255_mouse_latch;
                static unsigned nm = 0, np = 0, nw = 0; static int ls = -1, ll = -1, llx = 999, lly = 999, lpm = -1, lps = -1, lw = -1; static bool d1 = false, d2 = false, d3 = false;
                if (nm < 600 && ((int)p7fd9_8255_mouse_sel != ls || (int)p7fd9_8255_mouse_latch != ll || (int)p7fd9_8255_mouse_x_latch != llx || (int)p7fd9_8255_mouse_y_latch != lly)) {
                    ls = p7fd9_8255_mouse_sel; ll = p7fd9_8255_mouse_latch; llx = p7fd9_8255_mouse_x_latch; lly = p7fd9_8255_mouse_y_latch; nm++;
                    gh_log("tr21 mouse: t=%u sel=%d latch=%d latchx=%d latchy=%d x=%d y=%d CS:IP=%04x:%04x", since, ls, ll, llx, lly, (int)p7fd9_8255_mouse_x, (int)p7fd9_8255_mouse_y, (unsigned)SegValue(cs), (unsigned)reg_eip); }
                { int pm = (int)IO_ReadB(0x02), ps = (int)IO_ReadB(0x0a);
                  if (np < 300 && (pm != lpm || ps != lps)) { lpm = pm; lps = ps; np++; gh_log("tr21 pic: t=%u mask m=%02x s=%02x CS:IP=%04x:%04x", since, pm, ps, (unsigned)SegValue(cs), (unsigned)reg_eip); } }
                if (gApp.watch_off >= 0) { PhysPt wp = SegPhys(ds) + (PhysPt)gApp.watch_off; int wv = (int)mem_readb(wp);
                  if (nw < 300 && wv != lw) { nw++; gh_log("tr21 watch: t=%u DS:%04x=%02x (전 %d) DS=%04x phys=%08x CS:IP=%04x:%04x", since, gApp.watch_off, wv, lw, (unsigned)SegValue(ds), (unsigned)wp, (unsigned)SegValue(cs), (unsigned)reg_eip); lw = wv; } }
                if (!d1 && since > 14000) { d1 = true; gh_tr21_dump_vectors("14s"); }
                if (!d2 && since > 24000) { d2 = true; gh_tr21_dump_vectors("24s"); }
                if (!d3 && since > 40000) { d3 = true; gh_tr21_dump_vectors("40s"); }
            }
            if (gApp.int18trace && since >= 5000) { static bool i18 = false; if (!i18) { i18 = true; gh_install_int18trace(); } }
            if (gApp.segdump_ms && since >= gApp.segdump_ms) {   /* t30 (#267): 대기 루프를 역어셈블하려고 현재 세그먼트 4개를 통째로 저장 */
                static bool sd = false; if (!sd) { sd = true;
                    struct SG { const char * n; PhysPt b; uint16_t sel; } sgs[4] = { { "cs", SegPhys(cs), (uint16_t)SegValue(cs) }, { "ds", SegPhys(ds), (uint16_t)SegValue(ds) }, { "es", SegPhys(es), (uint16_t)SegValue(es) }, { "ss", SegPhys(ss), (uint16_t)SegValue(ss) } };
                    gh_log("segdump: t=%u pmode=%d big=%d CS:EIP=%04x:%08x DS=%04x ES=%04x SS=%04x ESP=%08x", since, (int)cpu.pmode, (int)cpu.code.big, (unsigned)SegValue(cs), (unsigned)reg_eip, (unsigned)SegValue(ds), (unsigned)SegValue(es), (unsigned)SegValue(ss), (unsigned)reg_esp);
                    for (auto & s : sgs) { std::string fn = gApp.outdir + "\\segdump_" + s.n + ".bin"; FILE * f = fopen(fn.c_str(), "wb"); if (!f) continue; std::vector<uint8_t> buf(0x10000); for (unsigned i = 0; i < 0x10000; i++) buf[i] = mem_readb((PhysPt)(s.b + i)); fwrite(buf.data(), 1, buf.size(), f); fclose(f); gh_log("segdump: %s sel=%04x base=%08x -> %s", s.n, (unsigned)s.sel, (unsigned)s.b, fn.c_str()); }
                    { std::string fn = gApp.outdir + "\\segdump_low1m.bin"; FILE * f = fopen(fn.c_str(), "wb"); if (f) { std::vector<uint8_t> buf(0x100000); for (unsigned i = 0; i < 0x100000; i++) buf[i] = mem_readb((PhysPt)i); fwrite(buf.data(), 1, buf.size(), f); fclose(f); gh_log("segdump: low 1MB -> %s", fn.c_str()); } } } }
            if (gApp.hist_to && since >= gApp.hist_from) {   /* t30: 이름 입력 화면에서 CPU 가 어디를 도는가 */
                static std::map<uint64_t, unsigned> hh; static bool hp = false; static unsigned hn = 0;
                if (since <= gApp.hist_to) { hh[((uint64_t)(unsigned)SegValue(cs) << 32) | (uint64_t)reg_eip]++; hn++; }
                else if (!hp) { hp = true; std::vector<std::pair<unsigned, uint64_t>> v; for (auto & kv2 : hh) v.push_back({ kv2.second, kv2.first }); std::sort(v.begin(), v.end(), [](const std::pair<unsigned, uint64_t> & a, const std::pair<unsigned, uint64_t> & b) { return a.first > b.first; });
                    gh_log("hist: 표본 %u개, 서로 다른 CS:EIP %u개 (구간 %u~%u ms)", hn, (unsigned)hh.size(), gApp.hist_from, gApp.hist_to);
                    for (size_t i = 0; i < v.size() && i < 60; i++) gh_log("hist #%02u %5u회 %04x:%08x", (unsigned)i, v[i].first, (unsigned)(v[i].second >> 32), (unsigned)(v[i].second & 0xffffffffu)); } }
            if (gApp.keytrace) {   /* t29 (#266): 게임이 키를 읽는가 - BDA 키 버퍼/포인터/키 상태(0x502~0x541) 변화와 PIC 마스크(2초마다) */
                static uint8_t kprev[0x40]; static bool kinit = false; static unsigned knl = 0, kst = 0; uint8_t kc[0x40]; for (int i = 0; i < 0x40; i++) kc[i] = mem_readb((PhysPt)(0x502 + i));
                if (!kinit || memcmp(kprev, kc, sizeof kc) != 0) { if (knl < 400) { knl++; char b[160]; int k = 0; for (int i = 0x22; i < 0x28; i++) k += snprintf(b + k, sizeof b - k, "%02x ", kc[i]); char b2[160]; int k2 = 0; for (int i = 0x28; i < 0x3a; i++) k2 += snprintf(b2 + k2, sizeof b2 - k2, "%02x", kc[i]);
                        gh_log("keytrace: t=%u head/tail/cnt[524..529]=%s buf[502..]=%02x%02x%02x%02x%02x%02x%02x%02x state[52a..]=%s CS:IP=%04x:%04x", since, b, kc[0], kc[1], kc[2], kc[3], kc[4], kc[5], kc[6], kc[7], b2, (unsigned)SegValue(cs), (unsigned)reg_eip); } memcpy(kprev, kc, sizeof kc); kinit = true; }
                if (since / 2000 != kst) { kst = since / 2000; gh_log("keytrace pic: t=%u master mask=%02x slave mask=%02x (IRQ1=키보드: 마스크 비트1)", since, (unsigned)IO_ReadB(0x02), (unsigned)IO_ReadB(0x0a)); } }
            if (gApp.mouse_game && since / 2000 != last_stat) { extern int8_t p7fd9_8255_mouse_x, p7fd9_8255_mouse_y, p7fd9_8255_mouse_x_latch, p7fd9_8255_mouse_y_latch; extern uint8_t p7fd9_8255_mouse_sel, p7fd9_8255_mouse_latch; gh_log("mousereg: x=%d y=%d latchx=%d latchy=%d sel=%u latch=%u", (int)p7fd9_8255_mouse_x, (int)p7fd9_8255_mouse_y, (int)p7fd9_8255_mouse_x_latch, (int)p7fd9_8255_mouse_y_latch, (unsigned)p7fd9_8255_mouse_sel, (unsigned)p7fd9_8255_mouse_latch); }   /* r021 진단: 게임이 버스마우스 레지스터를 읽어 가는가 */
            if (since / 2000 != last_stat) { last_stat = since / 2000; if (gApp.ui_.g.zzdiag) { gh_log("stat: wall=%u ms game=%u ms (ratio %.3f) frames=%llu starts=%llu aborts=%llu cycles=%d auto=%d pmode=%d pct=%d CS:IP=%04x:%04x", since, (unsigned)(PIC_Ticks - gApp.pic0), since ? (double)(PIC_Ticks - gApp.pic0) / (double)since : 0.0, gApp.frames, gApp.starts, gApp.aborts, (int)CPU_CycleMax, (int)CPU_CycleAutoAdjust, (int)cpu.pmode, (int)CPU_CyclePercUsed, SegValue(cs), (unsigned)reg_ip);   /* v076zz14-5257: 이 2초 블록 전체가 진단 측정 로그 — 끔이면 출력·계산 0(last_stat 갱신만 밖에서) */
                { static unsigned pw0 = 0, pg0 = 0; static bool pnote = false; const unsigned pg1 = (unsigned)(PIC_Ticks - gApp.pic0); const pdg::Snap ps = pdg::take();   /* #P2: 느린 기기 진단 한 줄(로그 전용) */
                  gh_log("perf: emu간격 n=%u avg=%.2f max=%.2f ms | EndUpdate avg=%.2f max=%.2f ms | GL올림 n=%u avg=%.2f max=%.2f ms | 구간 game/wall=%.3f (누적 %.3f) | audio underrun=%u drop=%u | slowcpu=%d gl=%d", ps.en, ps.gap_avg, ps.gap_max, ps.eu_avg, ps.eu_max, ps.gn, ps.gl_avg, ps.gl_max, since > pw0 ? (double)(pg1 - pg0) / (double)(since - pw0) : 0.0, since ? (double)pg1 / (double)since : 0.0, gensei_mix_under, gensei_mix_drop, pdg::g_slow.load(), pdg::g_glres.load());
                  gh_log("%s", pdg::take_hk(since > pw0 ? since - pw0 : 0).c_str());   /* #P4 */
                  if (!pnote && !pdg::g_note.empty()) { pnote = true; gh_log("%s", pdg::g_note.c_str()); } pw0 = since; pg0 = pg1; }
                gh_log("audio: dev='%s' freq=%d blk=%d cb=%u underrun=%u drop=%u", gensei_audio_dev ? gensei_audio_dev : "(default)", gensei_audio_obt_freq, gensei_audio_obt_samples, gensei_mix_cb, gensei_mix_under, gensei_mix_drop); gh_log("OUTRMS samples=%llu rms=%.2f (창 시작 %u ms)", gensei_out_n, gensei_out_n ? sqrt(gensei_out_sumsq / (double)gensei_out_n) : 0.0, gApp.rms_from); if (dsn::S.inited) gh_log("DSN mode=%d vol=%d ev=%u,%u,%u,%u,%u,%u started=%u,%u,%u,%u,%u merged=%u dropped=%u poll=%u chg=%u", dsn::S.mode, dsn::S.vol, dsn::S.ev[1], dsn::S.ev[2], dsn::S.ev[3], dsn::S.ev[4], dsn::S.ev[5], dsn::S.ev[6], dsn::S.started[0], dsn::S.started[1], dsn::S.started[2], dsn::S.started[3], dsn::S.started[4], dsn::S.merged, dsn::S.dropped, dsn::S.polled, dsn::S.chg);
                if (dsn::S.inited) { unsigned dpk; double drms; dsn::lvl_take(dpk, drms); gh_log("DSN out pk=%u rms=%.1f all=%u files=%u,%u,%u,%u,%u,%u,%u have=%d%d%d%d%d", dpk, drms, dsn::S.pk_all, dsn::S.lpk[0], dsn::S.lpk[1], dsn::S.lpk[2], dsn::S.lpk[3], dsn::S.lpk[4], dsn::S.lpk[5], dsn::S.lpk[6], (int)dsn::S.have[0], (int)dsn::S.have[1], (int)dsn::S.have[2], (int)dsn::S.have[3], (int)dsn::S.have[4]); } } }   /* v076zz14-5257 닫기: stat/perf/audio/OUTRMS/DSN */
#ifdef KH_ZZDIAG   /* M7 CHRMS: 1초마다 통로별 RMS — OUTRMS 바로 옆, 같은 gh_log/HOST. 누적은 코어 오디오 경로(읽기만), 여기는 델타 RMS 계산만 */
            if (gApp.ui_.g.zzdiag)   /* v076zz14-5257: 끔이면 출력·계산 0 */
            { static unsigned kh_ch_last = 0; static double kh_ch_ps[6] = {0.0,0.0,0.0,0.0,0.0,0.0}; static unsigned long long kh_ch_pn[6] = {0ULL,0ULL,0ULL,0ULL,0ULL,0ULL};
              if (since - kh_ch_last >= 1000) { kh_ch_last = since; double kh_ch_r[6];
                for (int kh_c = 0; kh_c < 6; kh_c++) { double kh_ds = kh_chrms_sq[kh_c] - kh_ch_ps[kh_c]; unsigned long long kh_dn = kh_chrms_n[kh_c] - kh_ch_pn[kh_c]; kh_ch_r[kh_c] = (kh_dn > 0) ? sqrt(kh_ds / (double)kh_dn) : 0.0; kh_ch_ps[kh_c] = kh_chrms_sq[kh_c]; kh_ch_pn[kh_c] = kh_chrms_n[kh_c]; }
                { static double kh_sv_ps = 0.0; static unsigned long long kh_sv_pn = 0; double kh_sv_ds = kh_chrms_ssgv_sq - kh_sv_ps; unsigned long long kh_sv_dn = kh_chrms_ssgv_n - kh_sv_pn; double kh_sv_r = (kh_sv_dn > 0) ? sqrt(kh_sv_ds / (double)kh_sv_dn) : 0.0; kh_sv_ps = kh_chrms_ssgv_sq; kh_sv_pn = kh_chrms_ssgv_n; int kh_sv_pk = kh_ch_peak_get(2); gh_log("CHRMS fm=%.2f ssg=%.2f rhy=%.2f adp=%.2f p86=%.2f cdda=%.2f ssgv=%.2f ssgvpk=%d", kh_ch_r[0], kh_ch_r[1], kh_ch_r[2], kh_ch_r[3], kh_ch_r[4], kh_ch_r[5], kh_sv_r, kh_sv_pk); } } }
#endif
            {   /* M15c (#4998): 부팅 1회 코어 상태 해제 + 입구 게인 적용 (보드 리셋/복원 쓰기의 오걸림 제거) */
              static unsigned ch_boot_ = 0;
              if (gApp.boot_tick != ch_boot_) { ch_boot_ = gApp.boot_tick; kh_ch_reset();
                const ui::Settings es0_ = gApp.ui_.effective(gApp.cur_game); gh_apply_volume(es0_);
                kh_probe_set(1); gh_log("CHSEEN reset+apply (boot=%u)", gApp.boot_tick); } }
            {   /* M15c: 걸림 수집·저장 (1초마다, 새 비트가 생길 때만 user.ini 저장) + REGHIT */
              static unsigned ch_last_ = 0;
              if (gApp.cur_game >= 0 && gApp.cur_game < (int)gApp.ui_.games.size() && gApp.cur_game < ui::Ui::MAXG && since - ch_last_ >= 1000) {
                ch_last_ = since; unsigned nb_ = 0;
                for (int cc_ = 0; cc_ < KH_CHN; cc_++) if (kh_ch_hit(cc_)) nb_ |= (1u << cc_);
#ifdef KH_USE_FLUIDSYNTH   /* K-011: MPU-401 통로 열림 → ch_seen bit7 (K-009 자리, 저장은 아래 기존 흐름) */
                if (kh_mpu401_seen.exchange(0)) nb_ |= (1u << 7);
#endif
                if (nb_) { ui::Ui &U_ = gApp.ui_; const int gi_ = gApp.cur_game;
                  const unsigned cur_ = U_.t[gi_].ch_seen, add_ = nb_ & ~cur_;
                  if (add_) { U_.t[gi_].ch_seen = cur_ | nb_; U_.ov_set(gi_, U_.ovm[gi_] | (1ull << KH_CHSEEN_BIT)); U_.sync_t(gi_);
                    ui::settings_save(U_, gApp.cfgpath);
                    gh_log("CHSEEN game=%s add=0x%x seen=0x%x", U_.games[gi_].id.c_str(), add_, U_.t[gi_].ch_seen); } }
#ifdef KH_ZZDIAG
                if (gApp.ui_.g.zzdiag)   /* v076zz14-5257: 끔이면 출력·계산 0 */
                { unsigned rh_[5] = { 0, 0, 0, 0, 0 }; kh_reghit_get(rh_);
                  { unsigned vg_[2] = { 0, 0 }; kh_ssgv_vg_get(vg_); gh_log("REGHIT ssgvol=%u fmkey=%u adpcm=%u p86fifo=%u beep=%u ssgvV=%u ssgvG=%u", rh_[0], rh_[1], rh_[2], rh_[3], rh_[4], vg_[0], vg_[1]); kh_ssgcls_dump(); kh_adpreg_dump(); } }
#endif
              } }
            {   /* K-078: MT-32 선택 확인용 주기 틱(메인 스레드). 오디오 스레드에서 파일 로그를
                 * 쓰지 않고 여기서 읽어 찍는다: MT-32 첫 noteon 1줄 + 10초마다 변화 있을 때 1줄. */
#ifdef KH_USE_FLUIDSYNTH
              if (gApp.boot_tick) {
                static int k78_cur = -1, k78_first = 0;
                static unsigned long k78_b = 0, k78_n = 0;
                static unsigned k78_t = 0;
                int cur = kh_midi_current();
                int want78 = kh_midi_want(); /* K-083: 열린 엔진은 MT32, 요청값으로 MT32/CM32L 구분 */
                const char *be78 = (cur == KH_SYNTH_EXT) ? "EXT" : (cur != KH_SYNTH_MT32) ? "GM" : (want78 == KH_SYNTH_CM32L ? "CM32L" : "MT32");   /* K-173: EXT 표시 추가 */
                unsigned long b = 0, n = 0;
                kh_midi_count_sel(&b, &n);
                if (cur == KH_SYNTH_MT32 && n > 0 && !k78_first) {
                  k78_first = 1;
                  gh_log("K078 first-noteon be=%s bytes=%lu noteon=%lu", be78, b, n); }
                if (cur != KH_SYNTH_MT32) k78_first = 0;
                if (since - k78_t >= 10000) { k78_t = since;
                  if (cur != k78_cur || b != k78_b || n != k78_n) {
                    k78_cur = cur; k78_b = b; k78_n = n;
                    gh_log("K078 stat be=%s bytes=%lu noteon=%lu", be78, b, n); } } }
#endif
            }
            if (gApp.run_ms && since + 100 >= gApp.run_ms) { static bool dsn_fl = false; if (!dsn_fl) { dsn_fl = true; dsn::flush(); } }   /* 641: write the audio log / dump just before quit */
            if (gApp.run_ms && since >= gApp.run_ms) { khm_headless_tick(); gh_log("run time reached"); kh_wavdump_close(); GH_QUITSET(); }
        }
        if (gApp.inwin_wait) {   /* t51a: 창 안 전환 뒤 부팅 도달 신호(g_boot_tick) 대기 - 8초 안에 없으면 실패로 보고 나간다(폴백은 gh_inwin_cycle) */
            if (gApp.boot_tick) { gApp.inwin_wait = false; }
            else if (SDL_GetTicks() - gApp.inwin_t0 > 8000u) { gApp.inwin_wait = false; gApp.inwin_timeout = true; GH_QUITSET(); }
        }
        if (gApp.quit) throw (int)0;
    }
}

