#include <algorithm>
/* app/uitest.h -- S9b: menu shot, ui main loop, ui test. Moved unchanged from gensei_host.cpp lines 1514-1794 (as of t54t). Included in place; single translation unit. */
#ifdef KH_USE_FLUIDSYNTH
#include "midi/kh_midi_fluid.h"   /* K-049: miditest feeder (test-only) */
#include "midi/kh_midi_testcap.h"   /* K-066: SMF -> wav capture (test-only) */
#ifdef KH_USE_MT32
#include "midi/kh_midi.h"   /* K-066: dispatcher (test-only) */
#endif
#if defined(_WIN32) && defined(KH_USE_FLUIDSYNTH)
#include "midi/kh_midi.h"   /* K-173: ext tokens (win-only) */
#endif
#endif
#include "menu_sq.h"   /* K-103: mst 판별 캡처(밴드/직행 합성)용 */
#include "midi/kh_smf.h"   /* K-088: player SMF parser (product + test) */
#include "midi/kh_mplay.h"   /* K-088: player engine (product + test) */
#include "app/kh_datadir.h"  /* K-171b: root\music 목록 추가 (1단계 경로 층) */
#include "app/kh_migrate.h"  /* K-171b-3: 이전 토큰·headless 갈고리 (플랫폼 중립 본체) */
#include "settings/kh_mimpi.h"  /* K-171b: mim::music_dir (user music) */
/* K-088: player song scan (defined below, used by the menu loop). */
static void gh_mplay_scan(void);
static void gh_font_badsize_note(const std::string & p);   /* K-372: 정의는 main_core.h */
/* ---- r012: 작품을 고르기 전 UI 루프. true = 게임 시작(out_id), false = 끝내기 */
static bool gh_shot_to(const std::string & path) {
    snprintf(gApp.shot_path, sizeof gApp.shot_path, "%s", path.c_str()); gApp.shot_w = gApp.shot_h = 0; gApp.shot_crop = 0; gApp.shot_req = 1;
    for (int t = 0; t < 600 && gApp.shot_req; t++) SDL_Delay(5);
    bool done = !gApp.shot_req; gApp.shot_req = 0; gh_log("MENUSHOT %s %s %dx%d fit=%d", done ? "OK" : "FAIL", path.c_str(), gApp.shot_w, gApp.shot_h, (int)gApp.fit); return done;
}
static bool gh_menushot_tick(ui::Ui & U) {   /* true = 시험 끝(메뉴를 닫는다) */
    static unsigned t0 = 0; if (!t0) t0 = SDL_GetTicks(); unsigned t = SDL_GetTicks() - t0; static int st = 0;
    std::string dir = gApp.outdir.empty() ? gApp.exedir : gApp.outdir;
    if (st == 0 && t >= 2500) { st = 1; gh_log("T52F menu main scr=%d cur=%d game_ratio=%d fit=%d menu43=%d menu_ar=%d sq=%d", (int)U.scr, U.cur, U.effective(U.cur).ratio, (int)gApp.fit, (int)gApp.menu43, (int)U.g.menu_ar, (int)gh_menu_sq()); gh_shot_to(dir + "\\menu_main.png"); }
    else if (st == 1 && t >= 3500) { st = 2; U.mainsel = 1; U.key(ui::UK_OK); }
    else if (st == 2 && t >= 5000) { st = 3; gh_log("T52F menu list scr=%d cur=%d game_ratio=%d fit=%d menu43=%d menu_ar=%d sq=%d", (int)U.scr, U.cur, U.effective(U.cur).ratio, (int)gApp.fit, (int)gApp.menu43, (int)U.g.menu_ar, (int)gh_menu_sq()); gh_shot_to(dir + "\\menu_list.png"); }
    else if (st == 3 && t >= 6000) return true;
    return false;
}
/* t858-D: 슬롯 스캔 워커 — UI·GL·gh_log 금지. 결과는 w->outs[i]에만 쓴다(메인 스레드가 join 후 반영). */
struct SlotWorker { std::string savedir; std::vector<std::string> ids; std::vector<SlotScanOut> outs; bool ok; };
static int gh_slot_thread(void * p) {
    SlotWorker * w = (SlotWorker *)p;
    w->ok = false;
    try {
        for (size_t i = 0; i < w->ids.size(); i++) gh_scan_slots_snapshot(w->savedir, w->ids[i], w->outs[i]);
        w->ok = true;
    } catch (...) { w->ok = false; }
    SDL_AtomicSet(&g_slots_done, 1);
    return 0;
}
static std::string gh_xtest_base(void) { const std::string cp_ = gApp.cfgpath; const size_t sl_ = cp_.find_last_of("\\/"); return sl_ == std::string::npos ? std::string(".") : cp_.substr(0, sl_); }   /* v076v: 시험 파일 폴더 = settings.ini 가 있는 폴더(files) */
/* v076v: 시험 전용 갈고리 — files/xtest.txt 가 있으면(없으면 거의 비용 0) 일시정지·설정 허브·끝내기 확인창을 고정 시각(ts=0)으로 그려 files/xtest_*.png 로 남기고 파일을 지운다 */
static void gh_xtest_poll(ui::Ui & U) {
    static unsigned nx_ = 0; if ((nx_++ & 31u) != 0) return;
    const std::string trg = gh_xtest_base() + "/xtest.txt"; if (!plat::exists(trg)) return;
    plat::remove_file(trg.c_str());
    if (U.cur < 0 || U.cur >= (int)U.games.size()) { gh_log("XTEST 건너뜀: 작품 없음 cur=%d", U.cur); return; }
    const ui::Scr sv_scr = U.scr, sv_back = U.back; const int sv_sel = U.sel, sv_grp = U.conf_grp, sv_scope = U.scope, sv_lock = U.scope_lock, sv_slotsel = U.slotsel; const bool sv_ig = U.in_game, sv_tm = U.tmini;
    gApp.cur_game = U.cur; gh_refresh_game_slots(gApp.cur_game); U.slotsel = U.games[gApp.cur_game].lastslot >= 0 ? U.games[gApp.cur_game].lastslot : 0;
    static uint32_t xbuf_[640 * 400]; ov::Canvas c = { xbuf_, 640, 400 };
    static const char * const nm_[3] = { "game", "set", "quit" };
    for (int k = 0; k < 3; k++) {
        U.yn_lock_frames = 0; U.tmini = false; U.in_game = true; U.ts_ms = 0; U.now_s = 0; U.sel = 0; kh_lk_fill(U.ln_name, U.ln_pct);
        if (k == 0) { U.scr = ui::S_GAME; } else if (k == 1) { U.conf_grp = 0; U.scope = 1; U.scope_lock = 0; U.enter_conf_cfg(); U.go(ui::S_SET, 0); } else { U.go(ui::S_QUIT, 0); }
        memset(xbuf_, 0, sizeof xbuf_); U.draw(c);
        const std::string pth = gh_xtest_base() + "/xtest_id_" + nm_[k] + ".png"; gh_png(pth.c_str(), xbuf_, 640, 400); gh_log("XTEST id %s", pth.c_str());
        { static std::vector<uint32_t> xb_; xb_.assign((size_t)1240 * 1080, 0u); ov::Canvas xc = { xb_.data(), 640, 400 }; xc.pw = 1240; xc.ph = 1080; xc.k = 1.9375f; xc.n = 2; xc.ox = 0; xc.oy = (1080 - (int)(400 * 1.9375f)) / 2;
          { ov::XfScope xs_(xc); U.draw(xc); } const std::string px_ = gh_xtest_base() + "/xtest_xf_" + nm_[k] + ".png"; gh_png(px_.c_str(), xb_.data(), 1240, 1080); gh_log("XTEST xf %s", px_.c_str()); }
        { static const int PS_[3][2] = { { 1240, 1080 }, { 1920, 1080 }, { 1080, 1240 } }; static std::vector<uint32_t> pb_;   /* v076w: 아래 화면 메뉴 3 크기 x (화살표 표시) + 1240x1080 설정 화살표 숨김 1장 */
          for (int s_ = 0; s_ < 3; s_++) for (int a_ = 0; a_ < 2; a_++) { if (a_ == 1 && !(s_ == 0 && k == 1)) continue;
            ov::g_khd_nobk = true; const ov::PanelXf X_ = U.draw_panel_xf(pb_, PS_[s_][0], PS_[s_][1], a_ == 0 && U.back_arrow_on(), std::string(), std::string());   /* K-097 추가3: 시험 강제 표시도 중앙 판정을 지난다 */
            char nb_[96]; snprintf(nb_, sizeof nb_, "/xtest_p%dx%d%s_%s.png", PS_[s_][0], PS_[s_][1], a_ ? "_noarrow" : "", nm_[k]);
            const std::string pq_ = gh_xtest_base() + nb_; gh_png(pq_.c_str(), pb_.data(), PS_[s_][0], PS_[s_][1]); gh_log("XTEST p %s k=%.4f n=%d ox=%d oy=%d", pq_.c_str(), X_.k, X_.n, X_.ox, X_.oy); ov::g_khd_nobk = false; } }
    }
    U.scr = sv_scr; U.back = sv_back; U.sel = sv_sel; U.conf_grp = sv_grp; U.scope = sv_scope; U.scope_lock = sv_lock; U.slotsel = sv_slotsel; U.in_game = sv_ig; U.tmini = sv_tm;
    gh_log("XTEST 끝");
}
/* K-104: 런처 idle 무력화 방지 — 무변화 때 쉬게. 안드 가속도계(SENSOR_DELAY_GAME,
 * SDLSurface.java onSensorChanged→onNativeAccel→JOYAXISMOTION 약 50Hz) 같은
 * 스트림성 이벤트가 매번 g_idle_f 를 0 으로 되돌리면 2fps idle(K-102, 아래 루프)이
 * 발동하지 않고 메뉴가 상시 full-rate draw+publish → GL 스레드도 스킵
 * (video_sink.h:308) 없이 돌아 첫 화면 CPU 약 26% (토르 K102a 실측).
 * false 를 돌려주는 이벤트도 계속 처리하되 idle 계수만 건드리지 않는다(입력 깨움
 * 100ms 유지: WaitEventTimeout 100ms + 실제 입력은 항상 true). 드래그
 * (FINGERMOTION)는 gh_touch_feed 가 합성 키 이벤트를 큐에 넣어 깨우므로 제외해도
 * 조작 유지. 게임 실행 중 경로·소리 재생 경로 불변(런처 메뉴 루프만). */
/* K-106: 쉬는 중에도 별은 원래 속도로 — 무변화면 그리기 주기를 별 때문에만
 * 20fps(50ms)로 올린다. 값은 이 상수 한 곳에만 둔다. 실기 CPU 가 20% 를 넘으면
 * 15fps(66~67ms)로 바꿀 것. 「별 끄기」(Settings bgfx==0, src/settings/kh_settings.h:38)
 * 상태는 지금처럼 2fps(500ms) 유지 — 새로 만들지 않는다. */
static const unsigned KH_MENU_IDLE_BG_MS = 50u;   /* K-106: idle draw interval when bgfx>0 */
static bool gh_menu_ev_wakes(const SDL_Event & e) {
    switch (e.type) {
    case SDL_MOUSEMOTION: case SDL_FINGERMOTION:
    case SDL_JOYAXISMOTION: case SDL_JOYHATMOTION: case SDL_JOYBALLMOTION:
    case SDL_CONTROLLERAXISMOTION:
    case SDL_SYSWMEVENT:
#if SDL_VERSION_ATLEAST(2, 0, 4)
    case SDL_AUDIODEVICEADDED: case SDL_AUDIODEVICEREMOVED:
#endif
#ifdef SDL_SENSORUPDATE
    case SDL_SENSORUPDATE:
#endif
        return false;
    default: return true;
    }
}
#if !defined(__ANDROID__)
static std::string kha_test_appdir(void) {   /* K-171b 2단계 PC 진단: KH_TEST_APPDIR(ASCII 하위폴더) else exe 폴더 */
    std::string sub = khd::test_sub("KH_TEST_APPDIR");
    return sub.empty() ? gApp.exedir : khd::join_appdir(gApp.exedir, sub);
}
static bool kha_datadir_pick(void) {   /* K-171b 2단계 PC 진단: KH_TEST_PICK(경로·CANCEL·없음) */
    if (!khd::android_branch()) return false;
    std::string p = khd::test_sub("KH_TEST_PICK");
    if (p.empty()) { gh_log("K171B2 pick skip (no KH_TEST_PICK)"); return false; }
    if (p == "CANCEL") { gh_log("K171B2 pick cancel"); return false; }
    std::string d = khd::join_appdir(gApp.exedir, p);
    while (d.size() > 1 && (d.back() == '/' || d.back() == '\\')) d.pop_back();
    const std::string ap = kha_test_appdir();
    if (!plat::exists(d)) { gh_log("K171B2 pick missing %s", d.c_str()); return false; }
    const std::string old_root = khd::root_for(ap);   /* K-171b-3: 이전 원본(바꾸기 전 root) */
    if (khd::save_datadir_ini(ap, d) != 0) { gh_log("K171B2 pick save fail %s", ap.c_str()); return false; }
    khd::set_session_root(std::string());
    kha_datadir_refresh(ap);
    if (khd::follow_gamefolder(gApp.ui_.gamefolder, d, !khd::test_perm_denied())) gh_log("K171B2 pick follow gamefolder");   /* K-353 */
    kha_datadir_pin(ap, gApp.savedir, gApp.ui_.gamefolder + "/saves");   /* K-171b-fix */
    kha_datadir_migrate_run(ap, gApp.ui_.gamefolder, old_root, std::string(), !khd::test_perm_denied());   /* K-171b-3: 새 폴더에 없는 것만 복사 */
    gApp.note = std::string(phr_("데이터 폴더")) + ": " + d; gApp.note_until = SDL_GetTicks() + 6000u;
    gh_log("K171B2 pick ok root=%s appdir=%s", d.c_str(), ap.c_str());
    return true;
}
static void kha_datadir_first_no(void) {   /* K-171b-fix3 ④ PC 진단: 첫 묻기 No 기록(기본 폴더 저장) */
    const std::string ap = kha_test_appdir();
    const std::string d = khd::default_root();
    if (khd::save_datadir_ini(ap, d) != 0) { gh_log("K171B2 first no save fail %s", ap.c_str()); return; }
    khd::set_session_root(std::string());
    kha_datadir_refresh(ap);
    gApp.note = std::string(phr_("데이터 폴더")) + ": " + d; gApp.note_until = SDL_GetTicks() + 6000u;
    gh_log("K171B2 first no -> default saved %s appdir=%s", d.c_str(), ap.c_str());
}
static void kha_datadir_startup(ui::Ui & U) {
    kha_datadir_startup_core(U, kha_test_appdir(), !khd::test_perm_denied(), kha_run_kind());
}
#endif
static bool gh_ui_main_(std::string & out_id) {
    static unsigned g_k37_menu_t0_ = 0;   /* K-037: 메뉴 루프 진입 시각 — 첫 그림에서 T37 로그 */
    ui::Ui & U = gApp.ui_;
    /* t858-D: 슬롯 스캔을 별도 스레드로 돌리고 부팅 연출을 바로 시작한다. 결과 반영은 join 뒤(메뉴 진입 전). */
    SlotWorker sw; sw.savedir = gApp.savedir; sw.ok = false;
    for (size_t i = 0; i < U.games.size(); i++) sw.ids.push_back(U.games[i].id);
    sw.outs.resize(sw.ids.size());
    SDL_AtomicSet(&g_slots_done, sw.ids.empty() ? 1 : 0);
    SDL_Thread * slot_thr = (!sw.ids.empty() && !gApp.headless) ? SDL_CreateThread(gh_slot_thread, "kh_slots", &sw) : NULL;
    if (!slot_thr) { for (size_t i = 0; i < U.games.size(); i++) gh_refresh_game_slots((int)i); SDL_AtomicSet(&g_slots_done, 1); }   /* t858-D: 스레드 실패 시 기존 동작 */
    U.in_game = false; U.scr = ui::S_MAIN; SDL_StartTextInput(); U.now_s = (long long)time(NULL);
    {   /* t39: 설치 실행 뒤 처음 열린 목록에서 「설치를 마쳤습니까?」 */
        std::string pf = gApp.exedir + "\\install_pending.tsv"; FILE * f = fopen(pf.c_str(), "rb");
        if (f) { char ln[512]; std::string line; if (fgets(ln, sizeof ln, f)) line = ln; fclose(f); plat::remove_file(pf.c_str());
            while (!line.empty() && (line.back() == '\n' || line.back() == '\r')) line.pop_back(); size_t tb = line.find('\t');
            if (tb != std::string::npos) { std::string gid = line.substr(0, tb), en = line.substr(tb + 1); for (size_t i = 0; i < U.games.size(); i++) if (U.games[i].id == gid) { U.ask_install_done((int)i, en); break; } } }
    }
    if (U.cur < 0 || U.cur >= (int)U.games.size()) U.cur = 0;
    U.pick = U.cur; gApp.cur_game = U.cur;
    kha_datadir_startup(U);   /* K-171b 2단계: 첫 실행·분실 폴더 묻기(창이 뜬 뒤, 메뉴 있을 때만) */
    gh_apply_settings(U.effective(U.cur), false);
    if (!gApp.noboot && U.g.boot == 0) { if (gh_boot_seq(true) && gApp.quit) { if (slot_thr) SDL_WaitThread(slot_thr, NULL); return false; } }
    if (slot_thr) {
        SDL_WaitThread(slot_thr, NULL);   /* t858-D: 메뉴 진입 전 join - 결과는 여기서 반영한다(스레드 안에서는 GL·UI 호출 금지) */
        bool ids_ok = (U.games.size() == sw.ids.size());
        for (size_t i = 0; ids_ok && i < U.games.size(); i++) if (U.games[i].id != sw.ids[i]) ids_ok = false;
        if (sw.ok && ids_ok) {
            unsigned th = 0, tm = 0;
            for (size_t i = 0; i < U.games.size() && i < sw.outs.size(); i++) {
                ui::UiGame & G = U.games[i];
                for (int s = 0; s < 10; s++) G.slot[s] = sw.outs[i].slot[s];
                G.lastslot = sw.outs[i].lastslot;
                if (G.lastslot >= 0) { G.thmb = G.slot[G.lastslot].th; G.tw_ = G.slot[G.lastslot].tw_; G.th_ = G.slot[G.lastslot].th_; } else G.thmb.clear();
                th += sw.outs[i].nhit; tm += sw.outs[i].nmiss;
            }
            gh_log("SLOTS parallel join games=%d hit=%u miss=%u", (int)sw.ids.size(), th, tm);
        } else { for (size_t i = 0; i < U.games.size(); i++) gh_refresh_game_slots((int)i); }   /* t858-D: 워커 실패·목록 변경 시 기존 동작 */
    }
    static uint32_t buf[640 * 400]; ov::Canvas c = { buf, 640, 400 };
#if defined(__ANDROID__)
    if (U.games.empty() && U.gamefolder.empty() && !gApp.headless) gh_add_action(2);   /* t55b: first run, no works registered -> pick the game folder */
#endif
    gh_diag_enter(0);
    g_k37_menu_t0_ = SDL_GetTicks();   /* K-037: 메뉴 루프 진입 시각(첫 그림 ms) */
    for (;;) {
        gh_inj_poll_menu();   /* t49a: 하니스 inject 를 메뉴 루프에서도 */
        gh_pad_rep();   /* v076zu 4102-46: 런처 메뉴도 방향키·십자 누르고 있기 반복 */
        { static unsigned wt0 = SDL_GetTicks(); static bool wshot = false; if (!wshot && gApp.kbt_click_ms && !gApp.kbt_seq.empty() && gApp.kbt_seq[0] == "WINSHOT" && SDL_GetTicks() - wt0 >= gApp.kbt_click_ms) { wshot = true; gh_winshot(false); } }   /* t852: 시험 - 메뉴 루프에서 --kbclick "초:WINSHOT" 을 직접 처리(키 시험 틱은 메뉴 루프에서 안 돈다) */
        SDL_Event e;
        static unsigned g_idle_f = 0;   /* v076zv #4799: 입력이 없는 프레임 수 — 가만히 있으면 30fps 로 내려 CPU·합성 부담을 줄인다 */
        while (SDL_PollEvent(&e)) { if (gh_menu_ev_wakes(e)) g_idle_f = 0;   /* K-104: 스트림성(축·모션·센서·오디오·SYSWM) 이벤트는 idle 계수 유지(처리는 그대로) */
            if (gh_evpre(e, 0)) continue;
            if (kh_burn_sdl_activity(e)) continue;   /* K-367: 어둡게 한 위 화면을 깨운 그 입력은 메뉴로 안 넘긴다 (Ui::key 쪽에서도 한 번 더 막는다) */
            if (e.type == SDL_QUIT) return false;
            if (e.type == SDL_TEXTINPUT) { U.text_in(e.text.text); continue; }
            if (e.type == SDL_TEXTEDITING) { U.ime_edit(e.edit.text); continue; }   /* t48a: IME 조합 중 글자 */
            if (e.type == SDL_MOUSEBUTTONDOWN && e.button.button == SDL_BUTTON_LEFT && U.scr == ui::S_OSK && U.osk_hg) {   /* t48b: 마우스·터치(터치는 SDL 이 마우스로 바꿔 준다) */
                int vx = 0, vy = 0; bool ok = gh_menu_win2virt(e.button.x, e.button.y, vx, vy); bool hit = ok && U.pointer(vx, vy); gh_log("HGPTR win=%d,%d virt=%d,%d hit=%d", e.button.x, e.button.y, vx, vy, hit ? 1 : 0); continue; }
            if ((e.type == SDL_CONTROLLERBUTTONDOWN || e.type == SDL_CONTROLLERBUTTONUP) && e.cbutton.button == (kh_western ? SDL_CONTROLLER_BUTTON_A : SDL_CONTROLLER_BUTTON_B) && U.scr == ui::S_OSK && U.osk_hg) {   /* t48b (#629 2): ○ 는 뗄 때 입력, 0.5초 넘게 누르면 SHIFT(어깨 버튼이 없는 패드용) */
                if (e.type == SDL_CONTROLLERBUTTONDOWN) { gApp.ob_held = true; gApp.ob_long = false; gApp.ob_t0 = SDL_GetTicks(); }
                else { if (gApp.ob_held && !gApp.ob_long) U.key(ui::UK_OK); gApp.ob_held = false; }
                continue; }
            if (gh_wm_hotkey(e)) continue;
#if defined(__ANDROID__)
            if (e.type == SDL_FINGERDOWN || e.type == SDL_FINGERMOTION || e.type == SDL_FINGERUP) { if (e.type == SDL_FINGERDOWN) gh_vibe_menu(); gh_touch_feed(e); continue; }   /* t55a: menu touch */
#endif
            ui::UKey k = gh_ev2uk(e, NULL); if (e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEBUTTONUP) gh_log("DIAG btn -> ev2uk=%d none=%d", (int)k, k == ui::UK_NONE ? 1 : 0); if (k == ui::UK_NONE) continue;
            if (e.type != SDL_KEYUP && e.type != SDL_CONTROLLERBUTTONUP && e.type != SDL_JOYBUTTONUP && e.type != SDL_MOUSEBUTTONUP) gh_vibe_menu();   /* t791: 런처 메뉴도 미세 진동 */
            ui::Act a = U.key(k);
            pwr::mclk::key(k);   /* E1R: main-menu click */
            switch (a.t) {
            case ui::A_START: if (U.games[a.game].id.empty()) break; if (!gh_k187_start_gate(U, U.games[a.game].id)) break; if (!gh_font_guard()) break; if (!gh_disk_guard(U.games[a.game].id)) break; if (!gh_special_gate(U, a)) break; gh_launch_note(U, a); U.cur = a.game; gApp.cur_game = a.game; gApp.resume_slot = a.resume && U.games[a.game].lastslot >= 0 ? U.games[a.game].lastslot + 1 : 0; gh_chain_start(U, a.game); out_id = U.games[a.game].id; ui::settings_save(U, gApp.cfgpath); return true;
            case ui::A_LOAD: if (U.games[a.game].id.empty() || !U.blk_id(U.games[a.game].id).empty()) break; if (!gh_k187_start_gate(U, U.games[a.game].id)) break; if (!gh_font_guard()) break; if (!gh_disk_guard(U.games[a.game].id)) break; if (!gh_special_gate(U, a)) break; gh_launch_note(U, a); U.cur = gApp.cur_game = a.game; gApp.resume_slot = a.slot + 1; out_id = U.games[a.game].id; ui::settings_save(U, gApp.cfgpath); return true;
            case ui::A_DELSLOT: gh_delete_slot(a.game, a.slot); break;
            case ui::A_APPLY: if (U.save_now) { ui::settings_save(U, gApp.cfgpath); U.save_now = false; U.dirty = false; } gh_apply_settings(U.scr == ui::S_SCREEN ? U.eff() : U.effective(U.cur), false); { const bool nw_ = (U.scr == ui::S_PAD || U.scr == ui::S_PADKEY ? U.eff() : U.effective(U.cur)).pad == 1; if (nw_ != kh_western) gh_log("K113 western %d->%d at=gh_ui_main(A_APPLY)", kh_western ? 1 : 0, nw_ ? 1 : 0); kh_western = nw_; } break;   /* t48e: 시작 메뉴의 결정/취소 버튼도 방식을 따른다 (K-113: 계측 1줄, 동작 불변) */
            case ui::A_WINMULT: gh_win_apply(a.arg, false); break;
            case ui::A_FULLSCR: gh_fs_toggle(); break;
            case ui::A_ADD: gh_add_action(a.arg); break;
            case ui::A_SETLANG: gh_setlang(a.game, a.arg); break;
            case ui::A_STEMPICK: gh_stempick(a.game, a.arg); break;   /* #L6 */
            case ui::A_TIDY: gh_tidy_do(a.arg, a.slot); break;   /* kx-clean: 목록 정리 */
            case ui::A_SETTITLE: gh_settitle(a.game, a.entry); break;
            case ui::A_TEST: gh_spawn_test(U.games[a.game].id, a.entry, a.arg); break;
            case ui::A_EXTRA:
                if (a.arg == 1 && !gh_k187_start_gate(U, U.games[a.game].id)) break;
                if (a.arg == 1 && (!gh_font_guard() || !gh_disk_guard(U.games[a.game].id))) break;
                if (a.arg == 1 && !gh_special_gate(U, a)) break;   /* K-342 */
                if (a.arg == 1) gh_launch_note(U, a);
                if (a.arg == 1) { gApp.noB = true; gApp.resume_slot = 0; U.cur = gApp.cur_game = a.game; out_id = U.games[a.game].id; ui::settings_save(U, gApp.cfgpath); return true; }
                if (a.arg == 2) { gh_boot_seq(true); }
                if (a.arg == 6) { std::string rid = U.games[a.game].id, miss; if (!gh_orig_present(rid, miss)) { gApp.note = std::string(phr_("원본 이미지가 없습니다: ")) + aw::acp_to_u8(miss); gApp.note_until = SDL_GetTicks() + 6000u; break; }   /* t601: 원본이 없으면 초기화 막음(사본 보존) */
                    int nn = gh_reset_disks(rid); if (ui::Ui::gm_mach(U.games[a.game]) == 3) { gApp.note = phr_(nn > 0 ? "dos_reset_done" : "dos_reset_none"); gApp.note_until = SDL_GetTicks() + 3000u; break; }
                    gApp.note = nn > 0 ? phr_("원본 디스크로 초기화했습니다 (사본 ") + std::to_string(nn) + phr_("개 삭제)") : phr_("초기화할 디스크 사본이 없습니다 (원본 그대로)"); gApp.note_until = SDL_GetTicks() + 3000u; }
                break;
            case ui::A_QUIT: if (a.arg) ui::settings_save(U, gApp.cfgpath); return false;
            default: break; }
        }
        if (!(U.scr == ui::S_OSK && U.osk_hg)) gApp.ob_held = false;
        if (gApp.ob_held && !gApp.ob_long && SDL_GetTicks() - gApp.ob_t0 >= 500) { gApp.ob_long = true; U.key(ui::UK_L); gh_log("HGSHIFT ○ 길게 → SHIFT"); }   /* t48b */
        { static int prev_scr = -1; if (prev_scr == (int)ui::S_OSK && (int)U.scr != (int)ui::S_OSK) gh_log("KBSENT total=%u in_text=%u (이 메뉴 프로세스의 kbov 가 코어로 보낸 키 수 / 그중 텍스트 입력 중)", gApp.kbsent_total, gApp.kbsent_text); prev_scr = (int)U.scr; }
        gh_wm_poll(); gh_set_flush(U);   /* K-348 */
        if (U.scr != ui::S_SCREEN) gh_apply_settings(U.effective(U.cur), false);
        gApp.cur_game = U.cur;
        if (U.scr == ui::S_MPLAY && !U.mp_done) {   /* K-088: 입장 1회 — 목록 주사 + 장치·신스 */
            U.mp_done = true;
            gh_mplay_scan();
            U.mplay_scan();
            /* K-093c: 안드 SDL2는 오디오 장치를 한 번에 하나만 연다(gh_audio.h).
             * 메뉴 효과음 공유 장치(gau)가 열려 있으면 플레이어 장치가 안 열린다
             * (윈도는 동시 개방이라 재현 안 됨). 게임 믹서 진입(t742)과 같이
             * 먼저 닫는다(다음 효과음에 lazy 재개). */
            gau::close_all();
            { std::string er; if (!khmp::enter(er)) gh_log("uikeys: MPLAY enter fail %s", er.c_str()); }
        }
        khmp::poll(SDL_GetTicks());   /* K-088: 재생 중이면 due 이벤트 먹임(정지 상태면 no-op) */
        if (U.lang_chg) gh_lang_apply_now(U);   /* K-037: 문구만 갈아끼움(DB·목록 재로딩 없음) · t52g (#133) 후속 */
        if (gApp.menushot && !gApp.headless && gApp.win && gh_menushot_tick(U)) return false;   /* t52f 시험 */
        khd_pump();   /* K-368: 첫 화면·목록·설정에서도 아래 화면 터치 처리(꺼진 아래 화면 깨우기) */
        kha_dbedit_poll();   /* K-369: DB 편집기에서 저장하고 돌아오면 목록 갱신 */
        gh_xtest_poll(U); { const bool busy0_ = (gApp.note_until && SDL_GetTicks() < gApp.note_until) || U.scr != ui::S_MAIN && U.scr != ui::S_PICK; const bool testm_ = gApp.headless || gApp.menushot; static unsigned lastpub_ = 0; static unsigned p_n_ = 0; static Uint64 p_t0_ = 0, p_dsum_ = 0, p_psum_ = 0; static unsigned p_dmax_ = 0, p_pmax_ = 0; static double p_msum_ = 0, p_hsum_ = 0; static unsigned p_mn_ = 0, p_hn_ = 0; const unsigned now0_ = SDL_GetTicks(); const int fxe0_ = U.bgfx_pv() >= 0 ? U.bgfx_pv() : U.g.bgfx; const bool star0_ = fxe0_ > 0; const unsigned idle_ms_ = (star0_ ? KH_MENU_IDLE_BG_MS : 500u); const bool want_ = busy0_ || testm_ || g_idle_f <= 10u || now0_ - lastpub_ >= idle_ms_ - 2u; if (!want_) { const unsigned el0_ = now0_ - lastpub_; unsigned rem_ = idle_ms_ > el0_ ? idle_ms_ - el0_ : 0u; unsigned wait_ = rem_ > 100u ? 100u : rem_; if (star0_ && wait_ > 10u) wait_ = 10u; if (wait_ == 0u) wait_ = 1u; SDL_Event we0_; if (SDL_WaitEventTimeout(&we0_, wait_)) SDL_PushEvent(&we0_); } else { lastpub_ = now0_; U.fs_now = gh_fs_now(); U.ts_ms = (int)SDL_GetTicks(); U.now_s = (long long)time(NULL); const unsigned m0_ = U.k108_miss; const Uint64 d0_ = SDL_GetPerformanceCounter(); U.draw(c); const Uint64 d1_ = SDL_GetPerformanceCounter(); const double fq_ = (double)SDL_GetPerformanceFrequency(); const unsigned dms_ = (unsigned)((double)(d1_ - d0_) * 1000.0 / fq_); if (dms_ > p_dmax_) p_dmax_ = dms_; p_dsum_ += dms_; if (U.k108_miss != m0_) { p_msum_ += dms_; p_mn_++; } else { p_hsum_ += dms_; p_hn_++; }
        if (g_k37_menu_t0_) { gh_log("T37 menu first frame %ums", SDL_GetTicks() - g_k37_menu_t0_); g_k37_menu_t0_ = 0; }
        if (gApp.note_until && SDL_GetTicks() < gApp.note_until)
            ov::note_draw(c, gApp.note, 336);
        pwr::menu_fade_apply(buf, 640, 400);
        const Uint64 pb0_ = SDL_GetPerformanceCounter(); gh_publish(buf, 640, 400); const Uint64 pb1_ = SDL_GetPerformanceCounter(); const unsigned pms_ = (unsigned)((double)(pb1_ - pb0_) * 1000.0 / fq_); if (pms_ > p_pmax_) p_pmax_ = pms_; p_psum_ += pms_; p_n_++; if (p_t0_ == 0) p_t0_ = pb1_; if ((double)(pb1_ - p_t0_) / fq_ >= 5.0) { const double dt_ = (double)(pb1_ - p_t0_) / fq_; gh_log("K108 perf fps=%.1f draws=%u draw_avg=%.2fms draw_max=%ums full_avg=%.2fms(n=%u) comp_avg=%.2fms(n=%u) pub_avg=%.2fms pub_max=%ums bgfx=%d cache_hits=%u cache_miss=%u", (double)p_n_ / dt_, p_n_, (double)p_dsum_ / (double)(p_n_ ? p_n_ : 1u), p_dmax_, p_mn_ ? p_msum_ / (double)p_mn_ : 0.0, p_mn_, p_hn_ ? p_hsum_ / (double)p_hn_ : 0.0, p_hn_, (double)p_psum_ / (double)(p_n_ ? p_n_ : 1u), p_pmax_, (int)U.g.bgfx, U.k108_hits, U.k108_miss); p_n_ = 0; p_dsum_ = 0; p_psum_ = 0; p_dmax_ = 0; p_pmax_ = 0; p_msum_ = 0; p_hsum_ = 0; p_mn_ = 0; p_hn_ = 0; p_t0_ = pb1_; } if (busy0_ || testm_) SDL_Delay(16); else if (g_idle_f <= 10u) SDL_Delay(16); else SDL_Delay(star0_ ? 0 : 100); } if (!busy0_ && g_idle_f < 1000000u) g_idle_f++; }   /* K-102: idle menu draw+publish + 100ms event wait (input wake<=100ms). busy/test 16ms unchanged. K-106: bgfx>0이면 20fps(KH_MENU_IDLE_BG_MS), bgfx==0이면 2fps heartbeat 그대로. K-108: 별 켜짐 idle 은 50ms 간격 합성 + 대기 잔여시간(별 켜짐 최대 10ms)으로 20fps, 그린 뒤 0ms(기존 100ms가 ≤9fps로 낮췄음). 타이머 허용 2ms. full_avg=캐시 재구축(기존 전체 그리기 상당), comp_avg=캐시 합성. 별 끄기 2fps·K-104 센서·게임 타이밍 불변. */
        if (g_zn_pend) { g_zn_pend = false; gh_zn_clean("첫 화면 뒤"); }   /* v076zr #4102-34: 첫 화면을 그린 직후 시작 정리 한 번(게임 중엔 다시 안 돎) */
        if (g_k187_deferred_nk) { g_k187_deferred_nk = false; const unsigned nkd0_ = SDL_GetTicks(); gh_nk_load_once(); libmeta::load(gApp.exedir + "/library_meta.tsv"); gh_log("K187 deferred nk+meta %ums", SDL_GetTicks() - nkd0_); }   /* K-187: 첫 화면 뒤 적재 */
    }
}

/* t52f (#132 2항): 시작 메뉴를 도는 동안은 작품별 화면비와 상관없이 4:3. 메뉴를 나가면(작품 시작) 고른 작품의 화면비를 적용한다 */
static bool gh_ui_main(std::string & out_id) {
    gApp.menu43 = true; gh_log("T52F menu43 on (시작 메뉴 화면비 4:3 고정)");
    bool r = gh_ui_main_(out_id);
    gApp.menu43 = false; if (!gApp.headless) gh_apply_settings(gApp.ui_.effective(gApp.cur_game), false);
    gh_log("T52F menu43 off -> fit=%d (고른 작품 %s, 작품 화면비 %d)", (int)gApp.fit, out_id.c_str(), (gApp.cur_game >= 0 && gApp.cur_game < (int)gApp.ui_.games.size()) ? gApp.ui_.effective(gApp.cur_game).ratio : -1);
    return r;
}

/* ---- r012: 창 없이 UI 를 호스트 코드 그대로 그려 PNG 로 (--uitest 폴더). 화면별 캡처 + 부팅 장면 + 설정 저장/읽기 왕복 */
#ifdef KH_USE_FLUIDSYNTH
/* K-049: SMF -> MPU-401 UART feed + FluidSynth render (measurement-chain control, test only).
 * The bytes enter through kh_mpu401_data, the same counting entry the MPU-401
 * port uses, and render through the same synth. No product sound path added. */
static void gh_miditest_feed(const std::string & path) {
    FILE * f = fopen(path.c_str(), "rb");
    if (!f) { gh_log("uikeys: MIDITEST open fail %s", path.c_str()); return; }
    std::vector<unsigned char> d;
    { char b[4096]; size_t n; while ((n = fread(b, 1, sizeof b, f)) > 0) d.insert(d.end(), b, b + n); }
    fclose(f);
    auto u16 = [&](size_t p) -> unsigned { return ((unsigned)d[p] << 8) | d[p + 1]; };
    auto u32 = [&](size_t p) -> unsigned long { return ((unsigned long)u16(p) << 16) | u16(p + 2); };
    if (d.size() < 14 || memcmp(&d[0], "MThd", 4) != 0 || u32(4) != 6) { gh_log("uikeys: MIDITEST bad header %s", path.c_str()); return; }
    unsigned ntrk = u16(10), div = u16(12);
    if (div & 0x8000) { gh_log("uikeys: MIDITEST smpte timebase unsupported"); return; }
    struct Ev { unsigned long tick; unsigned char m[3]; int n; };
    std::vector<Ev> evs;
    unsigned long tempo = 500000;
    struct TC { unsigned long tick; unsigned long us; };
    std::vector<TC> tmap;
    tmap.push_back(TC{ 0, 500000 });
    size_t p = 14;
    for (unsigned t = 0; t < ntrk; t++) {
        if (p + 8 > d.size() || memcmp(&d[p], "MTrk", 4) != 0) break;
        size_t len = (size_t)u32(p + 4), q = p + 8, end = q + len;
        if (end > d.size()) break;
        unsigned long tick = 0;
        unsigned char rs = 0;
        while (q < end) {
            unsigned long dt = 0;
            for (;;) { if (q >= end) break; unsigned char c = d[q++]; dt = (dt << 7) | (c & 0x7F); if (!(c & 0x80)) break; }
            tick += dt;
            if (q >= end) break;
            unsigned char s = d[q];
            if (s < 0x80) s = rs; else { q++; rs = (s < 0xF0) ? s : 0; }
            if (s == 0xFF) {
                if (q + 1 >= end) break;
                unsigned char ty = d[q++];
                unsigned long L = 0;
                for (;;) { if (q >= end) break; unsigned char c = d[q++]; L = (L << 7) | (c & 0x7F); if (!(c & 0x80)) break; }
                if (ty == 0x51 && L == 3 && q + 3 <= end)
                    tmap.push_back(TC{ tick, ((unsigned long)d[q] << 16) | ((unsigned long)d[q + 1] << 8) | d[q + 2] });
                if (q + (size_t)L > end) break;
                q += (size_t)L;
            } else if (s == 0xF0 || s == 0xF7) {
                unsigned long L = 0;
                for (;;) { if (q >= end) break; unsigned char c = d[q++]; L = (L << 7) | (c & 0x7F); if (!(c & 0x80)) break; }
                if (q + (size_t)L > end) break;
                q += (size_t)L; rs = 0;
            } else if (s >= 0x80) {
                unsigned char hi = s & 0xF0;
                int nd = (hi == 0xC0 || hi == 0xD0) ? 1 : 2;
                if (q + (size_t)nd > end) break;
                Ev e; e.tick = tick; e.n = nd + 1; e.m[0] = s; e.m[1] = d[q]; e.m[2] = nd > 1 ? d[q + 1] : 0;
                q += (size_t)nd;
                if (hi >= 0x80 && hi <= 0xE0) evs.push_back(e);
            } else break;
        }
        p = end;
    }
    if (evs.empty()) { gh_log("uikeys: MIDITEST no voice events %s", path.c_str()); return; }
    std::stable_sort(evs.begin(), evs.end(), [](const Ev & a, const Ev & b) { return a.tick < b.tick; });
    std::stable_sort(tmap.begin(), tmap.end(), [](const TC & a, const TC & b) { return a.tick < b.tick; });
    kh_mpu401_begin_arg ba;
    ba.resolved = 1; ba.sf_name = ""; ba.sf_dir = ""; ba.rate = 0;
    if (kh_mpu401_begin(&ba) != 0 || kh_fluid_ready() != 0) { gh_log("uikeys: MIDITEST synth open fail"); return; }
    double sec = 0.0, sum = 0.0, sumsq = 0.0;
    long long nsamp = 0;
    unsigned long cur_tp = 0, cur_us = 500000;
    size_t tmi = 0;
    static int16_t rb[4096];
    long noteon = 0, fed = 0;
    for (size_t i = 0; i < evs.size(); i++) {
        while (tmi + 1 < tmap.size() && tmap[tmi + 1].tick <= evs[i].tick) { tmi++; cur_us = tmap[tmi].us; }
        double t = (double)evs[i].tick * (double)cur_us / 1e6 / (double)div;
        double dt = t - sec;
        if (dt < 0) dt = 0;
        long frames = (long)(dt * 44100.0);
        if (frames > 44100 * 120) frames = 44100 * 120;
        while (frames > 0) { long n = frames > 4096 ? 4096 : frames; for (int k = 0; k < n; k++) rb[k] = 0; kh_fluid_render_add(rb, (int)n); for (long k = 0; k < n; k++) { double v = (double)rb[k]; sum += v; sumsq += v * v; } nsamp += n; frames -= n; }
        sec = t;
        Ev & e = evs[i];
        if (kh_mpu401_data(e.m, (unsigned long)e.n) >= 0) {
            fed++;
            if ((e.m[0] & 0xF0) == 0x90 && e.m[2]) noteon++;
        }
    }
    { long tail = 44100 * 2; while (tail > 0) { long n = tail > 4096 ? 4096 : tail; for (int k = 0; k < n; k++) rb[k] = 0; kh_fluid_render_add(rb, (int)n); for (long k = 0; k < n; k++) { double v = (double)rb[k]; sum += v; sumsq += v * v; } nsamp += n; tail -= n; } }
    double rms = nsamp ? sqrt(sumsq / (double)nsamp) : 0.0;
    kh_midi_log_count();
    gh_log("uikeys: MIDITEST file=%s events=%d fed=%d noteon=%d rendered=%lldsamp rms=%.1f", path.c_str(), (int)evs.size(), fed, (int)noteon, nsamp, rms);
    (void)cur_tp;
    kh_mpu401_end();
}
/* K-066: SMF -> backend render -> .wav (test only). spec:
 *   gm|<smf>|<wav>              GM(fluid) backend
 *   dsp|<smf>|<wav>             dispatcher with GM selected (MT32 build only)
 *   mt32|<smf>|<romdir>|<wav>   dispatcher MT-32 (falls back to GM, MT32 build only)
 *   cm32l|<smf>|<romdir>|<wav>  dispatcher CM-32L (K-083, missing -> GM, no silent swap)
 * Render rate is forced to 48000 on every backend before begin so runs are
 * comparable; event timing uses the same rate. */
static void gh_k66cap(const std::string &spec) {
    size_t p1 = spec.find('|');
    if (p1 == std::string::npos) { gh_log("uikeys: K66CAP bad spec %s", spec.c_str()); return; }
    std::string be = spec.substr(0, p1), rest = spec.substr(p1 + 1), smf, rom, wav;
    size_t p2 = rest.find('|');
    if (be == "mt32" || be == "cm32l") {
        size_t p3 = (p2 == std::string::npos) ? std::string::npos : rest.find('|', p2 + 1);
        if (p2 == std::string::npos || p3 == std::string::npos) { gh_log("uikeys: K66CAP bad spec %s", spec.c_str()); return; }
        smf = rest.substr(0, p2); rom = rest.substr(p2 + 1, p3 - p2 - 1); wav = rest.substr(p3 + 1);
    } else {
        if (p2 == std::string::npos) { gh_log("uikeys: K66CAP bad spec %s", spec.c_str()); return; }
        smf = rest.substr(0, p2); wav = rest.substr(p2 + 1);
    }
    kh_tc_song song;
    if (!kh_tc_parse(smf, song)) { gh_log("uikeys: K66CAP parse fail %s", smf.c_str()); return; }
    const unsigned rate = 48000;
    std::vector<int16_t> pcm;
    kh_tc_stats st = {};
    bool ok = false;
    const char *fellback = "";
    if (be == "gm") {
        kh_fluid_vol_midi_set(100);
        kh_fluid_set_rate(rate);
        kh_mpu401_begin_arg ba;
        ba.resolved = 1; ba.sf_name = ""; ba.sf_dir = ""; ba.rate = 0;
        if (kh_mpu401_begin(&ba) != 0 || kh_fluid_ready() != 0) { gh_log("uikeys: K66CAP gm open fail"); return; }
        ok = kh_tc_render(song, rate,
                          [](const unsigned char *m, unsigned long n) { return kh_mpu401_data(m, n); },
                          [](int16_t *o, int n) { return kh_fluid_render_add_stereo(o, n); },
                          pcm, st);
        kh_mpu401_end();
#ifdef KH_USE_MT32
    } else if (be == "dsp" || be == "mt32" || be == "cm32l") {
        kh_midi_vol_set(100);
        kh_midi_set_rate(rate);
        kh_mpu401_begin_arg ba;
        ba.resolved = 1; ba.sf_name = ""; ba.sf_dir = ""; ba.rate = 0;
        int want = (be == "mt32") ? KH_SYNTH_MT32 : (be == "cm32l") ? KH_SYNTH_CM32L : KH_SYNTH_GM;
        kh_midi_begin_sel(want, &ba, rom.empty() ? NULL : rom.c_str());
        if (kh_midi_ready_sel() != 0) { gh_log("uikeys: K66CAP %s open fail", be.c_str()); kh_midi_end_sel(); return; }
        ok = kh_tc_render(song, rate,
                          [](const unsigned char *m, unsigned long n) { return kh_midi_data_sel(m, n); },
                          [](int16_t *o, int n) { return kh_midi_render_add_stereo(o, n); },
                          pcm, st);
        if ((be == "mt32" || be == "cm32l") && kh_midi_current() != KH_SYNTH_MT32) fellback = " fallback=GM";
        if ((be == "mt32" || be == "cm32l") && kh_midi_current() != KH_SYNTH_MT32) fellback = " fallback=GM";
        const char *nn = kh_midi_no_rom_note();
        if (nn) kh_midi_log_count_sel();
        kh_midi_end_sel();
#endif
    } else { gh_log("uikeys: K66CAP bad backend %s", be.c_str()); return; }
    if (!ok) { gh_log("uikeys: K66CAP %s render fail", be.c_str()); return; }
    bool wok = kh_tc_wav_write(wav, pcm, rate);
    kh_midi_log_count();
    gh_log("uikeys: K66CAP be=%s%s events=%d fed=%d noteon=%d rate=%u frames=%lld rms=%.1f rmsL=%.1f rmsR=%.1f peak=%d wav=%s %s",
           be.c_str(), fellback, (int)song.evs.size(), st.fed, st.noteon, rate, st.frames,
           st.rms, st.rmsL, st.rmsR, st.peak, wav.c_str(), wok ? "WROTE" : "WRITEFAIL");
}
#endif
/* K-089: 플레이어 폴더 주사. 루트(mp_root: mp_musdir 있으면 그곳만,
 * 아니면 settings.ini 폴더\music + exe 옆\music 중 목록이 나오는 첫 곳) + 상대(mp_rel).
 * U.mplay_rescan()이 실제 목록을 채운다. U.mp_n에 곡 수. */
static void gh_mplay_scan(void) {
    ui::Ui & U = gApp.ui_;
    if (U.mp_root.empty()) {
        std::vector<std::string> ds;
        if (!U.mp_musdir.empty()) ds.push_back(U.mp_musdir);
        else {
            { std::string um_ = khd::user_sub(gApp.exedir, "music");   /* K-171b: root\music 맨 앞(읽기 순서 데이터→앱). 윈도 제품은 빈칸이라 오늘과 동일 */
              if (!um_.empty()) ds.push_back(um_); }
            ds.push_back(gh_xtest_base() + "/music");
            ds.push_back(mim::music_dir(gApp.exedir));
        }
        U.mp_root = ds[0];
        for (size_t di = 0; di < ds.size(); di++) {
            if (!U.env.list_dir) break;
            std::vector<ui::FileItem> fs = U.env.list_dir(ds[di]);
            if (!fs.empty()) { U.mp_root = ds[di]; break; }
        }
    }
    U.mplay_rescan();
    U.mp_n = khmp::song_count();
    int bad = 0;
    for (int i = 0; i < U.mp_n; i++) if (!khmp::g.songs[(size_t)i].ok) bad++;
    gh_log("uikeys: MPLAYSCAN root=%s rel=%s dirs=%d songs=%d bad=%d", U.mp_root.c_str(), U.mp_rel.c_str(), khmp::dir_count(), U.mp_n, bad);
    for (int i = 0; i < khmp::dir_count(); i++)
        gh_log("uikeys: MPLAYSCAN dir [%s]", khmp::dir_name(i).c_str());
    for (int i = 0; i < U.mp_n; i++)
        gh_log("uikeys: MPLAYSCAN [%d] %s %s conv=[%s] err=[%s]", i, khmp::g.songs[(size_t)i].ok ? "ok" : "BROKEN",
               khmp::g.songs[(size_t)i].name.c_str(), khmp::g.songs[(size_t)i].conv.c_str(),
               khmp::g.songs[(size_t)i].ok ? "" : khmp::g.songs[(size_t)i].err.c_str());
}
/* K-171b-3 시험 전용: headless 부팅 상태에서 저장/불러오기 한 줄씩(배포 동작 불변).
 * KH_TEST_MIGSAVE=<id>면 gApp.savedir\<id>\quick.g98s 에 저장, KH_TEST_MIGLOAD=<id>면 불러오기.
 * gfx_events.h run_ms 종료 갈고리에서 1회 호출. */
static void khm_headless_tick(void) {
    std::string sv = khd::test_sub("KH_TEST_MIGSAVE");
    if (!sv.empty()) {
        khm::mkdirs(gApp.savedir + "\\" + sv);
        std::string p = gApp.savedir + "\\" + sv + "\\quick.g98s";
        bool ok = gh_do_save(p, false);
        plat::FileInfo fi; unsigned long sb = (ok && plat::stat_file(p, fi)) ? (unsigned long)fi.size_lo : 0ul;
        gh_log("K171B3 migsave id=%s -> %s %s bytes=%lu", sv.c_str(), p.c_str(), ok ? "OK" : "FAIL", sb);
    }
    std::string ld = khd::test_sub("KH_TEST_MIGLOAD");
    if (!ld.empty()) {
        std::string p = gApp.savedir + "\\" + ld + "\\quick.g98s";
        bool ok = gh_do_load(p);
        gh_log("K171B3 migload id=%s <- %s %s", ld.c_str(), p.c_str(), ok ? "OK" : "FAIL");
    }
}
static void gh_uitest(void) {
    const unsigned ut0_ = SDL_GetTicks();   /* K-037: 헤드리스 메뉴 진입 단계 ms */
    ui::Ui & U = gApp.ui_; static uint32_t buf[640 * 400]; ov::Canvas c = { buf, 640, 400 }; int n = 0;
    plat::mkdir(gApp.uitest_dir.c_str());
    for (size_t i = 0; i < U.games.size(); i++) gh_refresh_game_slots((int)i);
    gh_log("T37 uitest slots %ums (games=%d)", SDL_GetTicks() - ut0_, (int)U.games.size());
    U.cur = U.pick = 2; gApp.cur_game = 2;
    auto shot = [&](const char * nm) { ov::g_ovf_n = 0; ov::g_ovf_first.clear(); U.draw(c); { static bool f1_ = true; if (f1_) { f1_ = false; gh_log("T37 uitest first draw %ums", SDL_GetTicks() - ut0_); } } if (ov::g_ovf_on) gh_log("uikeys: OVFL %s scr=%d n=%d %s", ov::g_ovf_n ? "FAIL" : "ok", (int)U.scr, ov::g_ovf_n, ov::g_ovf_first.c_str()); if (gApp.note_until && SDL_GetTicks() < gApp.note_until) ov::note_draw(c, gApp.note, 336);   /* K-337 시험: 메뉴 루프(259행)와 같은 알림 상자를 시험 샷에도 — 창 없는 판으로 알림 화면을 받으려는 것 */ { std::string bw = gh_builtin_warn(); if (!bw.empty()) ov::osd_draw(c, bw, false, 336); } char p[700]; if (!gApp.uikeys_file.empty()) snprintf(p, sizeof p, "%s\\ui_%02d_%s_s%02dt%dc%d.png", gApp.uitest_dir.c_str(), ++n, nm, (int)U.scr, (int)U.tab, U.sel); else snprintf(p, sizeof p, "%s\\ui_%02d_%s.png", gApp.uitest_dir.c_str(), ++n, nm);   /* t39ui4: 스크립트 캡처 이름에 화면 번호·탭·선택 줄을 붙인다 */ gh_png(p, buf, 640, 400); };
    auto boot = [&](const char * nm, int stage, bool cells) {
        c.rect(0, 0, 640, 400, ov::K);
        if (stage >= 1) ov::text(c, 40, 112, std::string(KH_DISPNAME), ov::WH, ov::K); /*E1R*/
        if (stage >= 2) ov::text(c, 40, 144, std::string("Now Loading") + std::string((size_t)(stage - 1 > 3 ? 3 : stage - 1), '.'), ov::WH, ov::K);
        if (cells) ov::fncells_boot(c);   /* t52a (#49) */
        char p[700]; snprintf(p, sizeof p, "%s\\ui_%02d_%s.png", gApp.uitest_dir.c_str(), ++n, nm); gh_png(p, buf, 640, 400);
    };
    if (!gApp.uikeys_file.empty()) {   /* t39: 키 입력 스크립트 시험 - 공백 구분 토큰, # 줄은 주석. shot:이름 text:글자 go:작품id 키(U D L R O C T S E LB RB)*반복 */
        std::string sc; { FILE * kf = fopen(gApp.uikeys_file.c_str(), "rb"); if (kf) { char ln[1024]; while (fgets(ln, sizeof ln, kf)) { if (ln[0] != '#') sc += ln; } fclose(kf); } else gh_log("uikeys: 파일을 열 수 없음 %s", gApp.uikeys_file.c_str()); }
        static const std::map<std::string, ui::UKey> KM = { { "U", ui::UK_UP }, { "D", ui::UK_DOWN }, { "L", ui::UK_LEFT }, { "R", ui::UK_RIGHT }, { "O", ui::UK_OK }, { "C", ui::UK_CANCEL }, { "T", ui::UK_TRI }, { "S", ui::UK_SQ }, { "E", ui::UK_SELECT }, { "LB", ui::UK_L }, { "RB", ui::UK_R }, { "P", ui::UK_PROF } };
        U.yn_lock_frames = 0; U.in_game = false; U.scr = ui::S_MAIN; U.ts_ms = 0; U.now_s = (long long)time(NULL); if (U.cur < 0 || U.cur >= (int)U.games.size()) U.cur = 0; U.pick = U.cur; gApp.cur_game = U.cur;
        std::istringstream in(sc); std::string tk; int nact = 0;
        while (in >> tk) {
            if (tk == "ovf") { ov::g_ovf_on = true; continue; }   /* t851: 넘침 검사 켜기 - 이후 shot: 마다 「OVFL ok|FAIL scr n 첫 글」 한 줄 (FAIL = 클립 없이 상자·화면 밖으로 나간 글자가 있음) */
            if (tk == "asciichk") {   /* t855 (#1729·#1730) ASCII 전수 시험: 0x21~0x7E 글리프가 시트에 있고(먹 > 0) 칸 폭(advance)보다 넓어 잘리지 않는지. 「버림 0」 = 누락 0 + 잘림 0 */
                int miss_ = 0, clip_ = 0; std::string lm_, lc_;
                if (ov::g_menu_bmp && ov::g_menu_bmp->ok) for (int cp_ = 0x21; cp_ <= 0x7E; cp_++) {
                    int mx_ = -1, ink_ = 0; for (int j_ = 0; j_ < 16; j_++) for (int i_ = 0; i_ < 16; i_++) if (ov::g_menu_bmp->ink(i_, cp_ * 16 + j_)) { ink_++; if (i_ > mx_) mx_ = i_; }
                    const int adv_ = (ov::g_menu_advp) ? ov::g_menu_advp[cp_] : ov::g_menu_half;
                    if (!ink_) { miss_++; lm_ += (char)cp_; } else if (mx_ + 1 > adv_) { clip_++; lc_ += (char)cp_; }
                } else { miss_ = 95; lm_ = "(시트 없음)"; }
                gh_log("uikeys: ASCII %s font=%s 누락=%d[%s] 잘림=%d[%s] 반각=%d", (miss_ || clip_) ? "FAIL" : "ok", U.font_ui.c_str(), miss_, lm_.c_str(), clip_, lc_.c_str(), ov::g_menu_half); continue;
            }
            if (tk == "framechk") {   /* t855 (#1728) 틀 고정 시험: 작품 전부 × (메인 · 작품 선택) 에서 상자·인포 라벨 좌표가 첫 작품과 같은지 + 고정 좌표표(라벨 x 268/448 · y 205+21r)와 같은지. 언어·글꼴은 호출하는 쪽이 바꿔 가며 부른다 */
                const bool ovs_ = ov::g_ovf_on; ov::g_ovf_on = true; ov::g_pos_on = true;
                int bad_ = 0, nsc_ = 0, miss_ = 0; std::string fb_; std::vector<std::string> ref_[2]; const int nv_ = (int)U.vis.size();
                for (int sc_ = 0; sc_ < 2; sc_++) for (int vi_ = 0; vi_ < nv_; vi_++) {
                    U.in_game = false; U.scr = sc_ ? ui::S_PICK : ui::S_MAIN; U.mainsel = 0; U.pick = vi_; U.cur = U.vis[vi_]; gApp.cur_game = U.cur;
                    ov::g_pos.clear(); U.draw(c); std::vector<std::string> v_ = ov::g_pos; std::sort(v_.begin(), v_.end()); nsc_++;
                    if (vi_ == 0) ref_[sc_] = v_; else if (v_ != ref_[sc_]) { bad_++; if (fb_.empty()) { fb_ = std::string(sc_ ? "pick" : "main") + " row" + std::to_string(vi_); for (size_t q_ = 0; q_ < v_.size() && q_ < ref_[sc_].size(); q_++) if (v_[q_] != ref_[sc_][q_]) { fb_ += " [" + v_[q_] + "] vs [" + ref_[sc_][q_] + "]"; break; } } }
                }
                for (int sc_ = 0; sc_ < 2; sc_++) for (int r_ = 0; r_ < 4; r_++) for (int xx_ = 0; xx_ < 2; xx_++) { char b_[64]; snprintf(b_, sizeof b_, "L %d %d", xx_ ? 448 : 268, 205 + r_ * 21); if (std::find(ref_[sc_].begin(), ref_[sc_].end(), std::string(b_)) == ref_[sc_].end()) miss_++; }
                gh_log("uikeys: FRAME %s font=%s lang=%d 작품=%d 화면=%d 불일치=%d 표누락=%d %s", (bad_ || miss_) ? "FAIL" : "ok", U.font_ui.c_str(), U.lang, nv_, nsc_, bad_, miss_, fb_.c_str());
                ov::g_pos_on = false; ov::g_ovf_on = ovs_; U.scr = ui::S_MAIN; U.pick = U.cur; continue;
            }
            if (tk.compare(0, 6, "ulang:") == 0) { U.lang = atoi(tk.c_str() + 6) % 3; phr_set_lang(U.lang); gh_log("uikeys: ULANG %d", U.lang); continue; }   /* t851 시험 전용: UI 언어 0 ko 1 en 2 ja */
            if (tk.compare(0, 8, "langkey:") == 0) { U.ts_ms = (int)SDL_GetTicks(); U.lang_step(atoi(tk.c_str() + 8)); if (U.lang_chg) gh_lang_apply_now(U); gh_log("uikeys: LANGKEY lang=%d", U.lang); continue; }   /* K-037 시험 전용: 실제 언어 키 경로(lang_step→전환 적용) + T37 ms 로그 */
            if (tk.compare(0, 6, "goscr:") == 0) { U.entg = U.cur; U.go((ui::Scr)atoi(tk.c_str() + 6), 0); continue; }   /* t851 시험 전용: 화면 번호로 바로 */
            if (tk.compare(0, 5, "shot:") == 0) { shot(tk.substr(5).c_str()); continue; }
            if (tk.compare(0, 8, "tmouse:") == 0 || tk.compare(0, 7, "tmouse:") == 0) { gh_tmouse_eff = atoi(tk.c_str() + 7); kbov::g_dirty = true; gh_log("uikeys: tmouse_eff=%d", gh_tmouse_eff); continue; }   /* K-241 시험: 터치 방식 켜짐 표시 */
            if (tk.compare(0, 5, "ov16:") == 0) {   /* t848 시험: 16:10 창(800x600)에서 그림 위치(0 가운데 1 위 2 아래)와 오버레이 4:3 틀을 GL 과 같은 식(gl_rect·gl_ovrect·kbov::draw)으로 합성해 PNG. ov16:<위치>:<이름> (GL 창 캡처는 오버레이를 건너뛰므로 시험 전용) */
                const int vp = atoi(tk.c_str() + 5); std::string nm = "x"; { size_t c2 = tk.find(':', 5); if (c2 != std::string::npos) nm = tk.substr(c2 + 1); }
                const int W = 800, Hh = 600; std::vector<uint32_t> win((size_t)W * Hh, 0xFF000000u), pic(640 * 400);
                ov::sample_picture(c, 0, 0, 640, 400); memcpy(pic.data(), buf, sizeof(uint32_t) * 640 * 400);
                gApp.vpos = vp; gApp.menu_open = false;
                int px, py, pw, ph; gl_rect(W, Hh, 640, 400, FIT_1610, px, py, pw, ph);
                for (int y = 0; y < ph; y++) for (int x = 0; x < pw; x++) win[(size_t)(py + y) * W + px + x] = pic[(size_t)(y * 400 / ph) * 640 + x * 640 / pw] | 0xFF000000u;
                int ox, oy, ow, oh; gl_ovrect(W, Hh, FIT_1610, px, py, pw, ph, ox, oy, ow, oh);
                const ui::Settings & gs = U.g; kbov::g_ov_on = true; kbov::g_force_strong = true; kbov::g_vis = false; kbov::apply_pos(gs.ovpos_mode, gs.ovpos_edge, gs.ovpos_align, gs.ovpos_free);
                kbov::g_ov_size = gs.ovsize; kbov::g_ov_alpha = gs.ovalpha; kbov::g_ov_auto = false; kbov::g_dirty = true;
                if (ow > 0 && oh > 0) { std::vector<uint32_t> sub((size_t)ow * oh); for (int y = 0; y < oh; y++) memcpy(&sub[(size_t)y * ow], &win[(size_t)(oy + y) * W + ox], sizeof(uint32_t) * ow);
                    kbov::draw(sub.data(), ow, oh);
                    for (int y = 0; y < oh; y++) memcpy(&win[(size_t)(oy + y) * W + ox], &sub[(size_t)y * ow], sizeof(uint32_t) * ow); }
                kbov::g_force_strong = false;
                char pp[700]; snprintf(pp, sizeof pp, "%s\\ui_%02d_%s.png", gApp.uitest_dir.c_str(), ++n, nm.c_str()); gh_png(pp, win.data(), W, Hh);
                gh_log("uikeys: ov16 vpos=%d pic=%d,%d,%dx%d ov=%d,%d,%dx%d", vp, px, py, pw, ph, ox, oy, ow, oh); continue; }
            if (tk.compare(0, 5, "ovsq:") == 0) {   /* K-245 시험: 720x720 정사각 화면에서 4:3(43)/16:10(1610) 그림 위치와 오버레이를 GL 과 같은 식으로 합성해 PNG. ovsq:<43|1610>:<위치 0 가운데 1 위 2 아래>:<이름> */
                const size_t c1 = tk.find(':', 5), c2 = tk.find(':', c1 == std::string::npos ? 5 : c1 + 1);
                const int fit_ = (c1 != std::string::npos && atoi(tk.c_str() + 5) == 1610) ? FIT_1610 : FIT_43;
                const int vp = (c1 != std::string::npos) ? atoi(tk.c_str() + c1 + 1) : 0; std::string nm = "x"; if (c2 != std::string::npos) nm = tk.substr(c2 + 1);
                const int W = 720, Hh = 720; std::vector<uint32_t> win((size_t)W * Hh, 0xFF000000u), pic(640 * 400);
                ov::sample_picture(c, 0, 0, 640, 400); memcpy(pic.data(), buf, sizeof(uint32_t) * 640 * 400);
                gApp.vpos = vp; gApp.menu_open = false;
                int px, py, pw, ph; gl_rect(W, Hh, 640, 400, fit_, px, py, pw, ph);
                for (int y = 0; y < ph; y++) for (int x = 0; x < pw; x++) win[(size_t)(py + y) * W + px + x] = pic[(size_t)(y * 400 / ph) * 640 + x * 640 / pw] | 0xFF000000u;
                int ox, oy, ow, oh; gl_ovrect(W, Hh, fit_, px, py, pw, ph, ox, oy, ow, oh);
                const ui::Settings & gs = U.g; kbov::g_ov_on = true; kbov::g_force_strong = true; kbov::g_vis = false; kbov::apply_pos(gs.ovpos_mode, gs.ovpos_edge, gs.ovpos_align, gs.ovpos_free);
                kbov::g_ov_size = gs.ovsize; kbov::g_ov_alpha = gs.ovalpha; kbov::g_ov_auto = false; kbov::g_dirty = true;
                if (ow > 0 && oh > 0) { std::vector<uint32_t> sub((size_t)ow * oh); for (int y = 0; y < oh; y++) memcpy(&sub[(size_t)y * ow], &win[(size_t)(oy + y) * W + ox], sizeof(uint32_t) * ow);
                    kbov::draw(sub.data(), ow, oh);
                    for (int y = 0; y < oh; y++) memcpy(&win[(size_t)(oy + y) * W + ox], &sub[(size_t)y * ow], sizeof(uint32_t) * ow); }
                kbov::g_force_strong = false;
                char pp[700]; snprintf(pp, sizeof pp, "%s\\ui_%02d_%s.png", gApp.uitest_dir.c_str(), ++n, nm.c_str()); gh_png(pp, win.data(), W, Hh);
                gh_log("uikeys: ovsq fit=%d vpos=%d pic=%d,%d,%dx%d ov=%d,%d,%dx%d", (int)fit_, vp, px, py, pw, ph, ox, oy, ow, oh); continue; }
            if (tk == "k181panel") {   /* K-181 3·4: 배치별 하단 화면 렌더 + 방향키 좌표 로그 (PC headless, 창 없음) */
                const int PW = 1240, PH = 1080; const float DD = 2.625f;
                const int sv_pm = kbov::g_padmode, sv_sw = kbov::g_kbswap, sv_kset = kbov::g_kset;
                const int sv_s0 = kbov::g_kswap[0], sv_s1 = kbov::g_kswap[1], sv_pl = kbov::g_padlayout;
                const int up_i = kbov::find_label("UP"), lt_i = kbov::find_label("LT"), dn_i = kbov::find_label("DN"), rt_i = kbov::find_label("RT");
                for (int pm = 0; pm <= 3; pm++) for (int sw = 0; sw <= 1; sw++) {
                    if (pm == 2 && sw == 1) continue;   /* 배치3은 kbswap 없음 */
                    if (pm == 1 && sw == 0) continue;   /* padmode1+kbswap0 = 구 배치2(이번 지시 대상 아님) */
                    kbov::g_padmode = pm; kbov::g_kbswap = sw; kbov::g_kset = 0; kbov::g_kswap[0] = sv_s0; kbov::g_kswap[1] = sv_s1; kbov::g_padlayout = 0;
                    for (int bsw = 0; bsw <= (pm == 1 ? 1 : 0); bsw++) {   /* B 뒤집기 변형도 */
                        if (bsw) { kbov::g_kset = 1; kbov::g_kswap[1] = 1; }
                        kd::Lay L; kd::calc_layout(L, PW, PH, DD);
                        auto rectof = [&](int idx) { kd::Rect r; for (int j = 0; j < L.nk0; j++) if (L.k0i[j] == idx) r = L.k0r[j]; if (r.w <= 0) for (int j = 0; j < L.nbig; j++) if (L.bigi[j] == idx) r = L.bigk[j]; return r; };
                        kd::Rect ru = rectof(up_i), rl = rectof(lt_i), rd = rectof(dn_i), rr = rectof(rt_i);
                        const int ucx = ru.x + ru.w / 2, ucy = ru.y + ru.h / 2, lcx = rl.x + rl.w / 2, dcx = rd.x + rd.w / 2, dcy = rd.y + rd.h / 2, rcx = rr.x + rr.w / 2;
                        const bool revT = ru.w > 0 && rd.w > 0 && ucy < dcy && lcx < dcx && dcx < rcx;   /* ▲ 위, ◀▼▶ 아래 */
                        const bool sameX = dcx >= 792;   /* 오른쪽 아래 같은 자리(x792~1232, 1240 기준) */
                        std::vector<uint32_t> px((size_t)PW * PH); kd::panel_no_menu(px, L);
                        char pp[700]; snprintf(pp, sizeof pp, "%s\\k181_panel_pm%d_sw%d_bsw%d.png", gApp.uitest_dir.c_str(), pm, sw, bsw); gh_png(pp, px.data(), PW, PH);
                        gh_log("uikeys: K181PANEL pm=%d sw=%d bsw=%d revT=%d sameX=%d UP=(%d,%d %dx%d) LT=(%d,%d %dx%d) DN=(%d,%d %dx%d) RT=(%d,%d %dx%d) %s", pm, sw, bsw, revT ? 1 : 0, sameX ? 1 : 0, ru.x, ru.y, ru.w, ru.h, rl.x, rl.y, rl.w, rl.h, rd.x, rd.y, rd.w, rd.h, rr.x, rr.y, rr.w, rr.h, pp);
                    }
                }
                kbov::g_padmode = sv_pm; kbov::g_kbswap = sv_sw; kbov::g_kset = sv_kset; kbov::g_kswap[0] = sv_s0; kbov::g_kswap[1] = sv_s1; kbov::g_padlayout = sv_pl; continue; }
            if (tk == "tapcfg") {   /* K-184 #13: 지금 있는 터치·마우스 설정 소스 확인용 */
                const ui::Settings & gs = U.g;
                gh_log("uikeys: K184TAPCFG touchmode=%d touchdir=%d touchdir2=%d tstick=%d tmmode=%d taccel=%d tsens=%d trclick=%d tmouse=%d touchbar=%d padlayout=%d", gs.touchmode, gs.touchdir, gs.touchdir2, gs.tstick, gs.tmmode, gs.taccel, gs.tsens, gs.trclick, gs.tmouse, gs.touchbar, gs.padlayout); continue; }
            if (tk.compare(0, 7, "tapmap:") == 0) {   /* K-184 #13: 창→게스트 좌표 계산 로그(창 없음, 순수 계산). tapmap:ww,wh,dw,dh,fbw,fbh,fit,mx,my[,ex,ey] */
                int ww = 0, wh = 0, dw = 0, dh = 0, fw = 0, fh = 0, fit = 0, mx = 0, my = 0, ex = 320, ey = 200;
                sscanf(tk.c_str() + 7, "%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d", &ww, &wh, &dw, &dh, &fw, &fh, &fit, &mx, &my, &ex, &ey);
                int rx = 0, ry = 0, rw = 0, rh = 0; gl_rect(dw, dh, fw, fh, fit, rx, ry, rw, rh);
                double u = (rw > 0 && ww > 0 && dw > 0) ? ((double)mx * dw / ww - rx) / rw : -1;
                double v = (rh > 0 && wh > 0 && dh > 0) ? ((double)my * dh / wh - ry) / rh : -1;
                double cu = u < 0 ? 0 : u > 1 ? 1 : u, cv = v < 0 ? 0 : v > 1 ? 1 : v;
                int gx = (int)(cu * 640.0), gy = (int)(cv * 400.0);
                gh_log("uikeys: K184TAPMAP win=%dx%d draw=%dx%d fb=%dx%d fit=%d rect=%d,%d,%dx%d tap=%d,%d uv=%.3f,%.3f guest=%d,%d est=%d,%d delta=%d,%d", ww, wh, dw, dh, fw, fh, fit, rx, ry, rw, rh, mx, my, u, v, gx, gy, ex, ey, gx - ex, gy - ey); continue; }
            if (tk.compare(0, 6, "feres:") == 0) {   /* K-184 #9: 실행 요청 판정 시험. feres:raw[|entry] */
                std::string rr = tk.substr(6), en;
                size_t pp = rr.find('|'); if (pp != std::string::npos) { en = rr.substr(pp + 1); rr = rr.substr(0, pp); }
                std::string fo; int fk = gh_fe_resolve(rr, fo);
                gh_log("uikeys: K184FE raw='%s' entry='%s' -> kind=%d out='%s' games=%d", rr.c_str(), en.c_str(), fk, fo.c_str(), (int)U.games.size()); continue; }
            if (tk.compare(0, 9, "addfiles:") == 0) { std::vector<std::string> fs; { const std::string a = aw::u8_to_acp(tk.substr(9)); size_t b = 0; for (;;) { const size_t e = a.find('|', b); fs.push_back(a.substr(b, e == std::string::npos ? e : e - b)); if (e == std::string::npos) break; b = e + 1; } }
                aw::Summary S = gh_add_files_do(fs); if (S.added) { g_k187_force_full = true; gh_reload_games(); } gh_log("uikeys: ADDFILES n=%d added=%d", (int)fs.size(), S.added); continue; }   /* K-330: 이미지 파일 고르기와 같은 길 */
            if (tk == "gfrescan") { int ad = gh_scan_gamefolder(phr_("다시 검색")); gh_log("uikeys: GFRESCAN added=%d", ad); continue; }   /* K-330: 게임 폴더 다시 검색과 같은 길 */
            if (tk.compare(0, 10, "addfolder:") == 0) { aw::Summary S = gh_add_folder_do(aw::u8_to_acp(tk.substr(10))); if (S.added) { g_k187_force_full = true; gh_reload_games(); } gh_log("uikeys: ADDFOLDER added=%d exists=%d", S.added, S.exists); continue; }   /* K-330: 폴더 고르기와 같은 길 */
            if (tk.compare(0, 7, "fecoll:") == 0) {   /* K-184 #15: 폴더 후보 나누기 시험(등록 없음, 후보만). fecoll:<폴더> */
                std::string dp = tk.substr(7);
                std::vector<aw::Work> ws; aw::collect(dp, 3, ws, true, true);
                gh_log("uikeys: K184COLL dir='%s' works=%d", dp.c_str(), (int)ws.size());
                for (size_t wi = 0; wi < ws.size(); wi++) { std::string fl; for (size_t fi = 0; fi < ws[wi].files.size(); fi++) { if (fi) fl += ","; fl += ws[wi].files[fi]; } gh_log("uikeys: K184COLL work%d name='%s' files=[%s]", (int)wi, ws[wi].name.c_str(), fl.c_str()); } continue; }
            if (tk.compare(0, 6, "crton:") == 0 || tk.compare(0, 7, "crtoff:") == 0) {   /* v0.6.8 시험: CRT 켜짐/꺼짐 한 프레임 (p = 0..1) */
                const bool on = tk.compare(0, 6, "crton:") == 0; std::string pv = tk.substr(tk.find(':') + 1); int clv = -1; { size_t c2 = pv.find(':'); if (c2 != std::string::npos) { clv = atoi(pv.c_str() + c2 + 1); pv.resize(c2); } } static uint32_t snap_[640 * 400]; if (!on) { U.draw(c); memcpy(snap_, buf, sizeof snap_); }
                gh_crt_frame(buf, on, (float)atof(pv.c_str()), snap_, clv); char pp[700]; snprintf(pp, sizeof pp, "%s\\ui_%02d_%s_%s.png", gApp.uitest_dir.c_str(), ++n, on ? "crton" : "crtoff", pv.c_str()); gh_png(pp, buf, 640, 400); continue; }
            if (tk.compare(0, 5, "text:") == 0) { U.text_in(tk.substr(5)); continue; }
            if (tk.compare(0, 4, "dev:") == 0) { ov::g_helpdev = (tk.substr(4) == "touch") ? 2 : ((tk.substr(4) == "kbd") ? 1 : 0); gh_log("uikeys: DEV %s helpdev=%d", tk.substr(4).c_str(), ov::g_helpdev); continue; }   /* t49a 시험 전용: 조작 설명 표기 장치 지정 (pad / kbd) · K-097 추가3: touch=2(손가락 입력 상태와 동일) */
            if (tk.compare(0, 11, "stagelabel:") == 0) { std::string sl = tk.substr(11); for (auto & ch3 : sl) if (ch3 == '_') ch3 = ' '; U.stage_next_label = sl; continue; }   /* t49a 시험 전용: 일시정지 메뉴의 「다음 단계」 줄 켜기 (_ = 공백) */
            if (tk.compare(0, 3, "hk:") == 0) { U.hk_script(tk.substr(3)); continue; }   /* t48b 시험 전용: 한글 키보드 키 누르기 열 */
            if (tk.compare(0, 4, "tap:") == 0) { int vx = 0, vy = 0; sscanf(tk.c_str() + 4, "%d,%d", &vx, &vy); bool hit = U.pointer(vx, vy); gh_log("uikeys: tap %d,%d hit=%d", vx, vy, hit ? 1 : 0); continue; }
            if (tk == "panelon") { kd::g_nw = (void *)1; ui::g_ui_panel_fn = []() -> bool { return true; }; gh_log("uikeys: panelon (pb_on 참 흉내)"); continue; }   /* K-387 시험 전용: 아래 화면이 떠 있는 상태 흉내 (윈도우 스텁은 항상 거짓) */
            if (tk.compare(0, 5, "ptap:") == 0) { int vx = 0, vy = 0; int pw3 = 1240, ph3 = 1080; const char * pp3 = tk.c_str() + 5;   /* ptap:x,y 또는 ptap:WxH:x,y */ ov::g_helpdev = 2;   /* K-392: 실기기 gh_touch_feed는 손가락 탭 때 터치로 표시한다 — 뒤로 화살표 판정용 */
                { const std::string sp3 = tk.substr(5); const size_t cc3 = sp3.find(':'); if (cc3 != std::string::npos && sp3.find('x') < cc3) { pw3 = atoi(sp3.c_str()); ph3 = atoi(sp3.c_str() + sp3.find('x') + 1); pp3 = tk.c_str() + 5 + cc3 + 1; } }
                sscanf(pp3, "%d,%d", &vx, &vy); bool done = false;   /* K-387 시험 전용: ui_env gh_touch_feed 의 -2000/-2010 판정을 그대로 태운다 (윈도엔 그 함수가 없음) */
                { static std::vector<uint32_t> pb3_; ov::g_khd_nobk = true; U.draw_panel_xf(pb3_, pw3, ph3, false, std::string(), std::string()); ov::g_khd_nobk = false; }   /* 판을 먼저 그려 hit 를 채운다 */
                { int bx0 = 0, by0 = 0; if (U.back_arrow_panel_on() && U.back_xy(bx0, by0) && vx >= bx0 && vx < bx0 + 48 && vy >= by0 && vy < by0 + 48) { U.key(ui::UK_CANCEL); gh_log("uikeys: ptap back arrow -> cancel scr=%d sel=%d", (int)U.scr, U.sel); done = true; } }   /* K-389: 아래 화면 ← 탭 흉내 (실기기 khd nav[0] 길) */
                for (int h = (int)U.hits.size() - 1; h >= 0 && !done; h--) { const ui::Ui::Hit & t = U.hits[h];
                    if (vx < t.x || vx >= t.x + t.w || vy < t.y || vy >= t.y + t.h) continue;
                    if (t.i == -2000 || t.i == -2001) { const int tp = t.i == -2001 ? U.pg_fwd_top : U.pg_back_top; const int ts = t.i == -2001 ? U.pg_fwd_sel : U.pg_back_sel; if (tp >= 0) { U.lst_top = tp; U.lst_pg_top = tp; U.sel = ts; } gh_log("uikeys: ptap page hit i=%d x=%d y=%d w=%d h=%d top=%d sel=%d", t.i, t.x, t.y, t.w, t.h, tp, ts); done = true; }   /* K-389: ui_env 배선과 같은 직접 이동 */
                    else if (t.i == -2010 || t.i == -2011) { ui::g_rdpg += (t.i == -2011 ? 1 : -1); if (ui::g_rdpg < 0) ui::g_rdpg = 0; gh_log("uikeys: ptap readpage hit i=%d x=%d y=%d w=%d h=%d -> %d", t.i, t.x, t.y, t.w, t.h, ui::g_rdpg); done = true; }
                    else if (t.i == -330) { U.kb_open(); gh_log("uikeys: ptap kbpick open scr=%d", (int)U.scr); done = true; }   /* K-390: ui_env 배선 흉내 */
                    else if (t.i == -340 || t.i == -341) { U.key(t.i == -340 ? ui::UK_LEFT : ui::UK_RIGHT); gh_log("uikeys: ptap diag answer %d wait=%d ans=%s", t.i, U.diag_wait, U.diag_ans.c_str()); done = true; }
                    else if (U.scr == ui::S_KBPICK) { U.kb_sel = t.i; U.key(ui::UK_OK); gh_log("uikeys: ptap kbpick cell %d -> ok scr=%d", t.i, (int)U.scr); done = true; }
                    else if (U.scr == ui::S_FILE && t.i <= -300) { if (t.i == -320) { U.fl_sort_kind = !U.fl_sort_kind; U.fl_goto(U.fl_dir); } else if (t.i == -321) { U.key(ui::UK_SQ); } else { const int ri = -300 - t.i; if (ri >= 0 && ri < (int)U.fl_roots.size()) { U.fl_ri = ri; U.fl_goto(U.fl_roots[ri].second); } } gh_log("uikeys: ptap file btn %d", t.i); done = true; }
                    else if (U.scr == ui::S_FILE && t.i >= 0) { U.sel = t.i; U.key(ui::UK_OK); gh_log("uikeys: ptap file item %d -> ok dir=%s", t.i, U.fl_dir.c_str()); done = true; }   /* K-390: 폴더 들어가기 흉내 */
                    else if ((U.scr == ui::S_SET || U.scr == ui::S_CONF || U.scr == ui::S_SCREEN) && t.i >= 0) { U.sel = t.i; U.key(ui::UK_OK); gh_log("uikeys: ptap row %d -> ok scr=%d sel=%d grp=%d fx=%d osd=%d", t.i, (int)U.scr, U.sel, U.conf_grp, U.scr_fx_pg ? 1 : 0, U.scr_osd_pg ? 1 : 0); done = true; }   /* K-392 시험 전용: ui_env gh_touch_feed의 행 탭(번호 지정+○) 흉내 — 폴더·허브 행용 */
                    else gh_log("uikeys: ptap hit i=%d (page codes 아님)", t.i); }
                if (!done) gh_log("uikeys: ptap %d,%d no page hit", vx, vy); continue; }
            if (tk.compare(0, 5, "vtap:") == 0) {   /* K-420 test only: a tap at menu coordinates (640x400) through the real gh_touch_feed */
                int vx = 0, vy = 0; sscanf(tk.c_str() + 5, "%d,%d", &vx, &vy); ov::g_helpdev = 2; ov::g_curvis = false; SDL_Event e; while (SDL_PollEvent(&e)) {}
                for (int q = 0; q < 2; q++) { SDL_zero(e); e.type = q ? SDL_FINGERUP : SDL_FINGERDOWN; e.tfinger.fingerId = 9001; e.tfinger.x = (float)((vx + 0.5) / 640.0 + 10.0); e.tfinger.y = (float)((vy + 0.5) / 400.0 + 10.0); gh_touch_feed(e); }
                int nk = 0; const int s0 = (int)U.scr, c0 = U.curSel(); ui::Act la; while (SDL_PollEvent(&e)) { if (e.type != SDL_KEYDOWN || e.key.windowID != 7777) continue; const ui::UKey k = gh_ev2uk(e, NULL); if (k != ui::UK_NONE) { la = U.key(k); nk++; } }
                gh_log("uikeys: VTAP %d,%d keys=%d scr %d->%d sel %d->%d act=%d", vx, vy, nk, s0, (int)U.scr, c0, U.curSel(), (int)la.t); continue; }
            if (tk == "hitdump") { for (const ov::HBtn & b : ov::g_hbtn) gh_log("uikeys: HBTN %c x=%d y=%d w=%d h=%d", b.k, b.x, b.y, b.w, b.h); for (size_t hi = 0; hi < U.hits.size(); hi++) { const ui::Ui::Hit & h = U.hits[hi]; gh_log("uikeys: HIT x=%d y=%d w=%d h=%d i=%d sel=%d", h.x, h.y, h.w, h.h, h.i, h.sel); } for (size_t ci = 0; ci < ov::g_chit.size(); ci++) { const ov::ChHit & ch = ov::g_chit[ci]; gh_log("uikeys: CHIT x=%d y=%d w=%d h=%d idx=%d cur=%d", ch.x, ch.y, ch.w, ch.h, ch.idx, ch.cur); } gh_log("uikeys: HITDUMP n=%d c=%d scr=%d sel=%d", (int)U.hits.size(), (int)ov::g_chit.size(), (int)U.scr, U.sel); continue; }
            if (tk.compare(0, 6, "mflat:") == 0) { int v = atoi(tk.c_str() + 6); if (v < 0) v = 0; if (v > 2) v = 2; U.g.menuflat = v; U.dirty = true; gh_log("uikeys: MFLAT %d", v); continue; }   /* K-092c 시험 전용: 모양 직접 지정 */
            if (tk.compare(0, 4, "mar:") == 0) { int v = atoi(tk.c_str() + 4) ? 1 : 0; U.g.menu_ar = v; U.dirty = true; gh_log("uikeys: K103 MAR %d (0=1610 direct 1=43 band)", v); continue; }   /* K-103 판별 캡처 토큰: 메뉴 화면비 직접 지정 */
            if (tk.compare(0, 6, "toast:") == 0) { std::string tn_ = tk.substr(6); for (size_t qq_ = 0; qq_ < tn_.size(); qq_++) if (tn_[qq_] == '_') tn_[qq_] = ' '; U.save_note = tn_; U.save_note_until = U.ts_ms + 250000; U.save_note_pend = 0; gh_log("uikeys: TOAST on"); continue; }   /* K-092c 시험 전용: 저장 알림 강제 표시 */
            if (tk == "elldump") { gh_log("uikeys: CENTER_ELLIPSIS n=%d", ov::g_center_ellipsis); continue; }   /* K-092c: 가운데 잘림(…) 카운터 */
            if (tk == "ellreset") { ov::g_center_ellipsis = 0; continue; }   /* K-092b: 가운데 hit 시험용 (그리기와 같은 좌표인지 로그로 확인) */
            if (tk == "hkdump") { gh_log("uikeys: HKDUMP buf='%s' cur='%s' han=%d shift=%d sel=%d,%d osk_hg=%d scr=%d", U.osk_buf.c_str(), hg::cur_text(U.hc.cur).c_str(), U.hc.han ? 1 : 0, U.osk_shift ? 1 : 0, U.osk_r, U.osk_c, U.osk_hg ? 1 : 0, (int)U.scr); continue; }
            if (tk.compare(0, 8, "newname:") == 0) { std::string gid = tk.substr(8); for (size_t i = 0; i < U.games.size(); i++) if (U.games[i].id == gid) { ent::Kv kv; for (auto & ee : U.games[i].ents) if (!ee.pseudo && ee.vgi < 0) { kv = ee.kv; break; } U.cur = (int)i; U.entg = (int)i; U.begin_new_from_kv((int)i, kv, "새 방법"); break; } continue; }   /* t48b 시험 전용: 새 실행 방법 편집 화면으로 */
            if (tk.compare(0, 8, "entdump:") == 0) { std::string gid = tk.substr(8); for (size_t i = 0; i < U.games.size(); i++) if (U.games[i].id == gid) { for (auto & ee : U.games[i].ents) { std::string hx; for (unsigned char ch2 : ee.name) { char b2[4]; snprintf(b2, sizeof b2, "%02X", ch2); hx += b2; } gh_log("uikeys: ENTS %s name='%s' pseudo=%d hex=%s", gid.c_str(), ee.name.c_str(), ee.pseudo ? 1 : 0, hx.c_str()); } } continue; }
            if (tk == "kbsent") { gh_log("uikeys: KBSENT total=%u in_text=%u", gApp.kbsent_total, gApp.kbsent_text); continue; }
            if (tk.compare(0, 11, "launchnote:") == 0) {   /* t48a 시험 전용: 실행 요청이 항목 이름(전역)을 남기는 것을 흉내 */
                std::string r = tk.substr(11); size_t c2 = r.find(':'); std::string gid = r.substr(0, c2), en = c2 == std::string::npos ? std::string() : r.substr(c2 + 1);
                prof::g_entry_req = en; for (size_t i = 0; i < U.games.size(); i++) if (U.games[i].id == gid) { U.cur = (int)i; gApp.cur_game = (int)i; }
                gh_log("uikeys: 실행 요청 흉내 id=%s entry=%s", gid.c_str(), en.c_str()); continue; }
            if (tk == "reload") { gh_reload_games(); gh_log("uikeys: 목록 다시 만듦 (entry_req='%s')", prof::g_entry_req.c_str()); continue; }
            if (tk == "fullreload") { g_k187_force_full = true; gh_reload_games(); gh_log("uikeys: 목록 전수 다시 만듦"); continue; }   /* K-187 */
            if (tk == "k187sha") { gh_log("uikeys: K187SHA mode=%d(%s) feat_x86=%d feat_arm=%d", prof::Sha1::use_hw(), prof::Sha1::use_hw_name(), prof::sha1_x86_feat(), prof::sha1_arm_feat()); continue; }   /* K-187 */
            if (tk.compare(0, 13, "k187shabench:") == 0) {   /* K-187: 폴더 안 파일 전수 sha1 + MB/s (HW·scalar 대조용) */
                std::string dd = aw::u8_to_acp(tk.substr(13)); std::vector<std::string> fl; aw::list_dir(dd, fl, NULL); std::sort(fl.begin(), fl.end());
                { uint64_t dsz = 0, dmt = 0; gh_log("uikeys: K187SHABENCH dbg dir='%s' listed=%d stat=%d", dd.c_str(), (int)fl.size(), aw::file_stat(dd, dsz, dmt) ? 1 : 0); }
                uint64_t tot = 0; const unsigned b0_ = SDL_GetTicks(); int n = 0;
                for (auto & f : fl) { std::string p = aw::join(dd, f); uint64_t sz = 0, mt = 0; if (!aw::file_stat(p, sz, mt) || !aw::img_ext(f) || sz == 0) continue;
                    std::string h = prof::sha1_file(p); tot += sz; n++;
                    gh_log("uikeys: K187SHABENCH %s %llu %s", f.c_str(), (unsigned long long)sz, h.c_str()); }
                unsigned ms = SDL_GetTicks() - b0_; if (!ms) ms = 1;
                gh_log("uikeys: K187SHABENCH total files=%d bytes=%llu %ums %.1fMB/s mode=%s", n, (unsigned long long)tot, ms, (double)(tot >> 20) / ((double)ms / 1000.0), prof::Sha1::use_hw_name());
                continue;
            }
            if (tk.compare(0, 11, "k187verify:") == 0) { std::string vid = tk.substr(11); int pv = gh_k187_preexec(vid); gh_log("uikeys: K187VERIFY id=%s preexec=%d note='%s'", vid.c_str(), pv, gApp.note.c_str()); gApp.note.clear(); gApp.note_until = 0; continue; }   /* K-187: 0 실행 · 1 대화창 · -1 모름 */
            if (tk == "xdump") { for (auto & g : U.games) if (!g.id.empty() && !g.istool) gh_log("uikeys: XDUMP id=%s title='%s' ko='%s' en='%s' company='%s' year=%s genre='%s' desc=%d src=%s plang=%s", g.id.c_str(), g.title.c_str(), g.title_ko.c_str(), g.title_en.c_str(), g.company.c_str(), g.year.c_str(), g.genre.c_str(), (int)g.nk_ko_desc.size(), g.src.c_str(), g.plang.c_str()); gh_log("uikeys: XDUMP end sha hits=%u miss=%u hint=%u", gApp.shacache.hits, gApp.shacache.miss, gApp.shacache.hint_hits); continue; }   /* K-326 */
            if (tk == "k187refresh") { int ad = gh_k187_refresh_all("uikeys"); gh_log("uikeys: K187REFRESH added=%d", ad); continue; }   /* K-187 */
            if (tk == "k187mode") { gh_log("uikeys: K187MODE boot=%d rows=%d dirty=%d deferred=%d", g_k187_boot_mode, (int)g_lc.r.size(), (int)g_k187_dirty_.size(), g_k187_deferred_nk ? 1 : 0); continue; }   /* K-187 */
            if (tk.compare(0, 8, "spstart:") == 0) {   /* K-342: 시작 문턱(특별 설정 묻기)만 */
                std::string sid = tk.substr(8); ui::Act sa_; sa_.t = ui::A_START; sa_.game = -1; for (size_t i = 0; i < U.games.size(); i++) if (U.games[i].id == sid) sa_.game = (int)i;
                const bool go_ = gh_special_gate(U, sa_); GProfile sp_; gh_profile(sid, sp_); gh_log("uikeys: SPSTART id=%s game=%d go=%d state=%d cycles=%s extra='%s' reason='%s'", sid.c_str(), sa_.game, go_ ? 1 : 0, gh_special(sid, NULL), sp_.kv.count("cycles") ? sp_.kv["cycles"].c_str() : "-", sp_.kv.count("extra") ? sp_.kv["extra"].c_str() : "", sp_.reason.c_str()); continue; }
            if (tk.compare(0, 10, "k187start:") == 0) {   /* K-187: A_START와 같은 실행 게이트 (0 실행 · 대화창이면 scr=정리) */
                std::string sid = tk.substr(10); bool run = gh_k187_start_gate(U, sid);
                gh_log("uikeys: K187START id=%s run=%d scr=%d msg='%s' note='%s'", sid.c_str(), run ? 1 : 0, (int)U.scr, U.tidy_msg.c_str(), gApp.note.c_str());
                gApp.note.clear(); gApp.note_until = 0; continue;
            }
            if (tk.compare(0, 10, "k187touch:") == 0) {   /* K-187 시험 전용: 작품의 앞 디스크 끝에 표시 바이트를 붙였다 뗐다(내용 변경 흉내) */
                std::string sid = tk.substr(10); std::string res = "unknown";
                std::string tdir_;
                for (auto & g : U.games) if (g.id == sid) { tdir_ = g.imgdir; break; }
                if (tdir_.empty() && !gApp.ui_.gamefolder.empty()) { std::string c = aw::join(aw::u8_to_acp(gApp.ui_.gamefolder), aw::u8_to_acp(sid)); if (aw::dir_exists(c)) tdir_ = c; }
                if (!tdir_.empty()) {
                    res = "no-fd";
                    std::vector<std::string> bfl_; gh_list_dir(tdir_, bfl_, NULL);
                    std::string bn_;
                    for (auto & f : bfl_) if (aw::img_ext(f)) { bn_ = f; break; }
                    if (!bn_.empty()) { std::string p = aw::join(tdir_, bn_);
                        FILE * rf = fopen(p.c_str(), "rb"); if (!rf) res = "open-fail";
                        else { std::vector<uint8_t> all; char bb[65536]; size_t nn;
                            while ((nn = fread(bb, 1, sizeof bb, rf)) > 0) all.insert(all.end(), bb, bb + nn);
                            fclose(rf);
                            bool marked = all.size() >= 16 && !memcmp(&all[all.size() - 16], "K187TOUCHMARK!!!", 16);
                            if (marked) all.resize(all.size() - 16);
                            else { static const char mk[16] = { 'K','1','8','7','T','O','U','C','H','M','A','R','K','!','!','!' }; all.insert(all.end(), mk, mk + 16); }
                            FILE * wf = fopen(p.c_str(), "wb");
                            if (!wf || fwrite(all.data(), 1, all.size(), wf) != all.size()) res = marked ? "unmark-fail" : "mark-fail";
                            else res = marked ? "unmarked" : "marked";
                            if (wf) fclose(wf); } }
                }
                gh_log("uikeys: K187TOUCH id=%s %s", sid.c_str(), res.c_str()); continue;
            }
            if (tk.compare(0, 10, "k187break:") == 0) {   /* K-187 시험 전용: 작품의 앞 디스크를 .bak 로 치우거나 되돌린다 */
                std::string sid = tk.substr(10); std::string res = "unknown";
                std::string bdir_;
                for (auto & g : U.games) if (g.id == sid) { bdir_ = g.imgdir; break; }
                if (bdir_.empty() && !gApp.ui_.gamefolder.empty()) { std::string c = aw::join(aw::u8_to_acp(gApp.ui_.gamefolder), aw::u8_to_acp(sid)); if (aw::dir_exists(c)) bdir_ = c; }
                if (!bdir_.empty()) {
                    res = "no-fd";
                    std::vector<std::string> bfl_; gh_list_dir(bdir_, bfl_, NULL);
                    std::string bn_, bbak_;
                    for (auto & f : bfl_) if (aw::img_ext(f)) { bn_ = f; break; }
                    for (auto & f : bfl_) if (f.size() > 4 && f.compare(f.size() - 4, 4, ".bak") == 0) { bbak_ = f; break; }
                    if (!bn_.empty()) { std::string p = aw::join(bdir_, bn_), q = p + ".bak";
                        if (plat::exists(q)) { res = plat::move_file(q, p) ? "restored" : "restore-fail"; }
                        else if (plat::exists(p)) { res = plat::move_file(p, q) ? "broken" : "break-fail"; }
                        else res = "missing"; }
                    else if (!bbak_.empty()) { std::string q = aw::join(bdir_, bbak_); std::string p = q.substr(0, q.size() - 4);
                        res = plat::move_file(q, p) ? "restored" : "restore-fail"; }
                }
                gh_log("uikeys: K187BREAK id=%s %s", sid.c_str(), res.c_str()); continue;
            }
            if (tk == "blkdump") { if (U.pick >= 0 && U.pick < (int)U.vis.size()) { int gi = U.vis[U.pick]; gh_log("uikeys: BLKDUMP row=%s row_old_games_gi_block='%s' row_by_id_block='%s' cur=%s cur_by_id_block='%s' cur_games_cur_block='%s' sel_entry='%s' scr=%d", U.games[gi].id.c_str(), U.games[gi].block.c_str(), U.blk_row(gi).c_str(), U.game() ? U.game()->id.c_str() : "", U.blk_cur().c_str(), U.game() ? U.game()->block.c_str() : "", U.sel_entry.c_str(), (int)U.scr); } continue; }
if (tk == "blocks") { for (auto & gg : U.games) gh_log("uikeys: BLOCKS %s block='%s'", gg.id.c_str(), gg.block.c_str()); continue; }
            if (tk.compare(0, 5, "main:") == 0) { const std::string mn = tk.substr(5); U.in_game = false; U.scr = ui::S_MAIN; U.mainsel = mn == "start" ? 0 : mn == "pick" ? 1 : mn == "pc98" ? ui::Ui::mrow(1) : mn == "pc88" ? ui::Ui::mrow(2) : mn == "dos" ? ui::Ui::mrow(3) : mn == "tool" ? ui::Ui::mbase() - 3 : mn == "set" ? ui::Ui::mbase() - 2 : mn == "quit" ? ui::Ui::mbase() - 1 : 0; continue; }   /* 5b-3: main row by name (K-098: tool=2) */
            if (tk == "extraopen") { U.go(ui::S_EXTRA, 0); continue; }
            if (tk == "extrastate") { std::string rs2; for (int id2 : U.extra_ids()) rs2 += std::to_string(id2) + " "; const int fb = U.base_of(U.cur); const int fav2 = (fb >= 0 && fb < (int)U.games.size()) ? (U.games[fb].fav ? 1 : 0) : -1;
                gh_log("uikeys: EXTRASTATE scr=%d sub=%d sel=%d n=%d fav=%d ids[%s]", (int)U.scr, U.extra_sub, U.sel, U.nitems(), fav2, rs2.c_str()); continue; }
            if (tk == "pickstate") { std::string vs; for (size_t q = 0; q < U.vis.size() && q < 8; q++) vs += std::to_string(U.vis[q]) + " "; const int cb = (U.cur >= 0 && U.cur < (int)U.games.size()) ? U.cur : -1;
                gh_log("uikeys: PICKSTATE scr=%d sel=%d tab=%d pick=%d nvis=%d vis[%s] cur=%d entg=%d games=%d lang_gid=%d sub=%d cur_id=%s cur_lang=%s cur_exp=%s gcur=%d", (int)U.scr, U.sel, U.tab, U.pick, (int)U.vis.size(), vs.c_str(), U.cur, U.entg, (int)U.games.size(), (int)U.lang_gid.size(), U.extra_sub, cb >= 0 ? U.games[cb].id.c_str() : "-", cb >= 0 ? U.games[cb].lang.c_str() : "-", cb >= 0 ? U.games[cb].lang_exp.c_str() : "-", gApp.cur_game); continue; }
            if (tk.compare(0, 4, "tab:") == 0) { U.tab = atoi(tk.c_str() + 4); U.rebuild_vis(U.cur); continue; }
            if (tk == "addlang") { gh_reload_games(); U.add_new.clear(); U.add_new_why.clear(); for (auto & gg : U.games) { U.add_new.push_back(gg.id); U.add_new_why.push_back("test"); } U.scr = ui::S_ADD; U.sel = 0; U.open_lang(U.add_new, U.add_new_why, ui::S_ADD); continue; }   /* #625 test only: act like the end of "add work" */
            if (tk == "fontnow") { gh_log("uikeys: FONTNOW cur=%d line=[%s]", U.cur, U.font_now().c_str()); continue; }
            if (tk == "home") { U.in_game = false; U.scr = ui::S_MAIN; U.mainsel = 0; U.sel = 0; continue; }   /* t52i 시험 전용: 메인메뉴로 돌아가 맨 위 */
            if (tk == "startpick") { U.start_ret = ui::S_PICK; U.startsel = 1; U.scr = ui::S_START; U.sel = 1; continue; }   /* t52i 시험 전용: 작품 목록에서 연 시작 팝업 */
            if (tk == "valdump") { gh_log("uikeys: T52I VALDUMP bgm=%d se=%d bmult=%d bmode=%d dirty=%d scr=%d", U.g.bgm, U.g.se, U.g.bmult, U.g.bmode, U.dirty ? 1 : 0, (int)U.scr); continue; }   /* t52i 시험 전용: 동작 환경 값 기록 */
            if (tk.compare(0, 8, "fpsdump:") == 0) {   /* FPS test only: value per scope */
                const int ci = U.cur; const bool ok = ci >= 0 && ci < (int)ui::Ui::MAXG;
                gh_log("uikeys: FPSDUMP %s scr=%d scope=%d sel=%d g=%d t=%d has_t=%d nofollow=%d eff=%d effective=%d all_global=%d", tk.c_str() + 8, (int)U.scr, U.scope, U.sel, U.g.fpsd, ok ? U.t[ci].fpsd : -1, ok && U.has_t[ci] ? 1 : 0, ok && U.nofollow[ci] ? 1 : 0, U.eff().fpsd, U.effective(ci).fpsd, U.all_global ? 1 : 0); continue; }
            if (tk.compare(0, 7, "saveas:") == 0) { std::string sp = gApp.uitest_dir + "\\" + tk.substr(7); ui::settings_save(U, sp); gh_log("uikeys: saved %s", sp.c_str()); continue; }
            if (tk.compare(0, 7, "loadas:") == 0) {   /* clear like a fresh start, then read that file */
                std::string sp = gApp.uitest_dir + "\\" + tk.substr(7); U.g = ui::Settings(); U.all_global = false; for (int gg = 0; gg < (int)ui::Ui::MAXG; gg++) { U.has_t[gg] = false; U.nofollow[gg] = false; }
                ui::settings_load(U, sp); gh_log("uikeys: loaded %s", sp.c_str()); continue; }
            if (tk.compare(0, 8, "cfgdump:") == 0) {   /* test only: individual-line mask, global vs effective */
                const int ci = U.cur; const bool ok = ci >= 0 && ci < (int)ui::Ui::MAXG; const ui::Settings ef = U.effective(ci);
                gh_log("uikeys: CFGDUMP %s scr=%d scope=%d ovm=%x g[ratio=%d scan=%d bgm=%d se=%d bmult=%d fps=%d] eff[ratio=%d scan=%d bgm=%d se=%d bmult=%d fps=%d]", tk.c_str() + 8, (int)U.scr, U.scope, ok ? U.ovm[ci] : 0u, U.g.ratio, U.g.scan, U.g.bgm, U.g.se, U.g.bmult, U.g.fpsd, ef.ratio, ef.scan, ef.bgm, ef.se, ef.bmult, ef.fpsd); continue; }
            if (tk.compare(0, 8, "predump:") == 0) {   /* 빌드 6 test only: presets + effective 7 values */
                const ui::Settings pe = U.eff(); const int pci = U.cur; std::string pl; for (size_t q = 0; q < U.presets.size(); q++) { const ui::Settings & ps = U.presets[q].st; char pb[160]; snprintf(pb, sizeof pb, "|%d,%d,%d,%d,%d,%d,%d", ps.ratio, ps.shader, ps.curve, ps.bleed, ps.glow, ps.scan, ps.mask); pl += "[" + U.presets[q].name + pb + "]"; }
                gh_log("uikeys: PREDUMP %s scr=%d scope=%d np=%d pre_i=%d pos=%d ovm=%x eff[%d,%d,%d,%d,%d,%d,%d] presets=%s", tk.c_str() + 8, (int)U.scr, U.scope, (int)U.presets.size(), U.pre_i, U.pre_pos(), (pci >= 0 && pci < (int)ui::Ui::MAXG) ? U.ovm[pci] : 0u, pe.ratio, pe.shader, pe.curve, pe.bleed, pe.glow, pe.scan, pe.mask, pl.c_str()); continue; }
            if (tk == "save") { std::string sp = gApp.uitest_dir + "\\settings_uikeys.ini"; ui::settings_save(U, sp); gh_log("uikeys: 설정 저장 %s (bleed=%d)", sp.c_str(), U.g.bleed); continue; }   /* t42: 저장 시험 */
            if (tk == "ingame") { U.in_game = true; U.scr = ui::S_GAME; U.sel = 0; continue; }   /* t39ui4: 게임 중 메뉴로 진입 */
            if (tk.compare(0, 4, "mst:") == 0) { std::string nm = tk.substr(4); static uint32_t dm_[640 * 400]; { ov::Canvas dc = { dm_, 640, 400 }; ov::sample_picture(dc, 0, 0, 640, 400); } static uint32_t mo_[640 * 400]; if (U.g.menu_ar == 1) msq::compose(U, mo_, dm_, false); else msq::compose_1610(U, mo_, dm_, false); char pp[700]; snprintf(pp, sizeof pp, "%s\\ui_%02d_%s.png", gApp.uitest_dir.c_str(), ++n, nm.c_str()); gh_png(pp, mo_, 640, 400); gh_log("uikeys: MST %s mar=%d (band/direct composed 640x400)", nm.c_str(), U.g.menu_ar); continue; }   /* K-103: 게임 중 메뉴 합성 판별 캡처(뒤 그림=표본, 앞=지금 화면). 4:3판=가운데 띠, 16:10판=직행 */
            if (tk.compare(0, 4, "tab:") == 0) { std::string t = tk.substr(4); int want = t == "fav" ? 1 : t == "rec" ? 2 : (t == "pat" || t == "ko") ? 3 : t == "tool" ? 4 : 0; if (want == 4) { U.tab = 4; U.rebuild_vis(U.cur); continue; } for (int gg = 0; gg < 5 && (int)U.tab != want; gg++) U.key(ui::UK_R); continue; }   /* t39ui4: 탭 맞추기 (K-098: tool은 직접 지정, 4탭 순환) */   /* K-049: tool */
            if (tk.compare(0, 3, "go:") == 0) { for (size_t i = 0; i < U.games.size(); i++) if (U.games[i].id == tk.substr(3)) { int b = U.base_of((int)i); if (!U.row_in_tab(b)) U.tab = ui::Ui::TAB_ALL; U.rebuild_vis((int)i); } continue; }
            if (tk.compare(0, 4, "sel:") == 0) { U.sel = atoi(tk.c_str() + 4); continue; }   /* t44c: 시험 전용 - 선택 행 직접 지정 */
            if (tk == "entlang") { U.sel = (int)std::max<size_t>(U.vents(U.entg).size(), 1) + 1; continue; }   /* t44c: S_ENT 의 「언어」 행 */
            if (tk.compare(0, 7, "addnew:") == 0) { U.add_new.push_back(tk.substr(7)); U.add_new_why.push_back("시험: 자동 판정 근거 줄"); continue; }   /* t44c: 방금 추가한 작품 목록 */
            if (tk == "addscr") { U.scr = ui::S_ADD; U.sel = 0; continue; }
            if (tk.compare(0, 4, "cur:") == 0) { for (size_t i = 0; i < U.games.size(); i++) if (U.games[i].id == tk.substr(4)) { U.cur = (int)i; U.entg = (int)i; gApp.cur_game = (int)i; } continue; }   /* t48e2 시험 전용: 현재 작품 지정 */
            if (tk.compare(0, 8, "grpkeys:") == 0) { FILE * kf = fopen(tk.c_str() + 8, "rb"), * ko = fopen((tk.substr(8) + ".out").c_str(), "wb"); if (kf && ko) { char ln[1024]; while (fgets(ln, sizeof ln, kf)) { std::string v = ln; while (!v.empty() && (v.back() == '\n' || v.back() == '\r')) v.pop_back(); fprintf(ko, "%s\t%s\n", v.c_str(), aw::grp_key_u8(v).c_str()); } } if (kf) fclose(kf); if (ko) fclose(ko); continue; }   /* K-412 test: names -> group keys */
            if (tk == "scrcfg") { U.scr_from = ui::S_MAIN; U.enter_screen_cfg(); U.go(ui::S_SCREEN, 0); continue; }
            if (tk.compare(0, 5, "bgms:") == 0) { U.ts_ms = atoi(tk.c_str() + 5); continue; }
            if (tk.compare(0, 9, "k108idle:") == 0) {   /* K-108 측량 전용: 별 켠 쉬는 상태의 실제 갱신 주기를 메뉴 루프와 같은 간격으로 잰다. k108idle:<ms>[:태그]. U.draw 캐시 경로 + gh_publish 로 gate 간격마다 돌리고 K108 perf 한 줄. */
                int ims = atoi(tk.c_str() + 9); if (ims < 1000) ims = 1000; if (ims > 60000) ims = 60000;
                std::string itag = "idle"; { size_t cc = tk.find(':', 9); if (cc != std::string::npos && cc + 1 < tk.size()) itag = tk.substr(cc + 1); }
                const int ifxe = U.bgfx_pv() >= 0 ? U.bgfx_pv() : U.g.bgfx;
                const unsigned gate = ifxe > 0 ? KH_MENU_IDLE_BG_MS : 500u;
                const double ifq = (double)SDL_GetPerformanceFrequency();
                unsigned ilast = SDL_GetTicks(); const unsigned it0 = ilast; const Uint64 ipt0 = SDL_GetPerformanceCounter();
                unsigned in_ = 0; double idsum = 0; unsigned idmax = 0; const unsigned ih0 = U.k108_hits, im0 = U.k108_miss;
                for (;;) { const unsigned now = SDL_GetTicks(); if (now - it0 >= (unsigned)ims) break;
                    if (now - ilast >= gate - 2u) { U.ts_ms = (int)now; U.now_s = (long long)time(NULL); const Uint64 a = SDL_GetPerformanceCounter(); U.draw(c); const Uint64 b = SDL_GetPerformanceCounter(); gh_publish(buf, 640, 400); ilast = now; in_++; const unsigned dm = (unsigned)((double)(b - a) * 1000.0 / ifq); idsum += dm; if (dm > idmax) idmax = dm; }
                    else { SDL_Event e; SDL_WaitEventTimeout(&e, 1); } }
                const double idt = (double)(SDL_GetPerformanceCounter() - ipt0) / ifq;
                gh_log("K108 perf tag=%s fps=%.1f draws=%u draw_avg=%.2fms draw_max=%ums bgfx=%d gate=%ums cache_hits=%u cache_miss=%u", itag.c_str(), (double)in_ / idt, in_, in_ ? idsum / (double)in_ : 0.0, idmax, (int)U.g.bgfx, gate, U.k108_hits - ih0, U.k108_miss - im0);
                continue; }
            if (tk == "bgpg") { U.scr_from = ui::S_MAIN; U.enter_screen_cfg(); U.go(ui::S_SCREEN, 0); U.bgfx_pg = true; U.sel = 0; continue; }
            if (tk.compare(0, 7, "midifx:") == 0) {   /* K-109 시험 전용: 리버브·코러스 단계 저장+열린 신스 즉시 적용. midifx:<rev>:<cho> (0..3, 기본 2,2). */
#ifdef KH_USE_FLUIDSYNTH
                { int rv = 2, cv = 2; size_t c1 = tk.find(':', 6); if (c1 != std::string::npos) { rv = atoi(tk.c_str() + c1 + 1); size_t c2 = tk.find(':', c1 + 1); if (c2 != std::string::npos) cv = atoi(tk.c_str() + c2 + 1); } kh_midi_fx_set(rv, cv); gh_log("uikeys: MIDIFX rev=%d cho=%d", rv < 0 ? 0 : rv > 3 ? 3 : rv, cv < 0 ? 0 : cv > 3 ? 3 : cv); }
#else
                gh_log("uikeys: MIDIFX no-fluid");
#endif
                continue; }
            if (tk == "phospg") { U.scr_from = ui::S_MAIN; U.enter_screen_cfg(); U.go(ui::S_SCREEN, 0); U.phos_pg = true; U.sel = 0; continue; }   /* t662 (#635) test only: open the phosphor page */
            if (tk.compare(0, 9, "phosdump:") == 0) { const int ci = U.cur; const bool ok = ci >= 0 && ci < (int)ui::Ui::MAXG;
                gh_log("uikeys: PHOSDUMP %s scr=%d pg=%d sel=%d scope=%d g=%d eff=%d t=%d ovm=%x", tk.c_str() + 9, (int)U.scr, U.phos_pg ? 1 : 0, U.sel, U.scope, U.g.phos, U.eff().phos, ok ? U.t[ci].phos : -1, ok ? U.ovm[ci] : 0u); continue; }
            if (tk.compare(0, 5, "six6:") == 0) { gh_pad6_test = atoi(tk.c_str() + 5); continue; }   /* K-405 시험 */
            if (tk.compare(0, 8, "findgot:") == 0) { const std::string v = tk.substr(8); if (v.find('|') == std::string::npos) kh_find_pb = atoi(v.c_str()); else kh_find_x = v; continue; }
            if (tk == "padscr") { U.scr = ui::S_PAD; U.sel = 0; continue; }
            if (tk.compare(0, 6, "lines:") == 0) { U.ln_name.clear(); U.ln_pct.clear(); std::string ls = tk.substr(6); size_t p = 0; while (p <= ls.size()) { size_t q = ls.find(',', p); if (q == std::string::npos) q = ls.size(); if (q > p) { U.ln_name.push_back(ls.substr(p, q - p)); U.ln_pct.push_back(100); } p = q + 1; } continue; }   /* t844 시험 전용: 줄 이름 채우기 */
            if (tk == "linesscr") { U.scr = ui::S_LINES; U.sel = 0; continue; }   /* t844 시험 전용 */
            if (tk == "confsnd") { U.in_game = true; U.conf_grp = 1; U.go(ui::S_CONF, 0); continue; }   /* t844 시험 전용 */
            if (tk.compare(0, 7, "confpg:") == 0) { U.conf_grp = atoi(tk.c_str() + 7); U.enter_conf_cfg(); U.go(ui::S_CONF, 0); continue; }   /* #1478 시험 전용: 설정 페이지(conf_grp 1..10) 바로 열기 */
            if (tk == "hubopen") { U.in_game = false; U.conf_grp = 0; U.scope = 0; U.scope_lock = 1; U.enter_conf_cfg(); U.go(ui::S_SET, 0); continue; }
            if (tk == "hubwk") { U.in_game = false; U.conf_grp = 0; U.scope = 1; U.scope_lock = 1; U.enter_conf_cfg(); U.go(ui::S_SET, 0); continue; }
            if (tk == "pickend") { U.in_game = false; U.scr = ui::S_PICK; U.pick = (int)U.vis.size() + 1; continue; }
            if (tk == "startmenu") { U.in_game = false; U.start_ret = ui::S_MAIN; U.startsel = 3; U.scr = ui::S_START; U.sel = 3; continue; }
            if (tk == "pgrows") { const int ssv = U.scope, sg = U.conf_grp; for (int sc2 = 0; sc2 < 2; sc2++) { U.scope = sc2; for (int gp = 1; gp <= 10; gp++) { U.conf_grp = gp; std::string rr; for (int id : U.rowids(ui::S_CONF)) rr += std::to_string(id) + " "; gh_log("uikeys: PGROWS scope=%d grp=%d rows[%s]", sc2, gp, rr.c_str()); } } U.scope = ssv; U.conf_grp = sg; continue; }
            if (tk == "rowdump") { const int ssv = U.scope, sg = U.conf_grp; const bool sig = U.in_game; const unsigned svch = U.g.ch_seen; const bool svfx = U.scr_fx_pg, svosd = U.scr_osd_pg; const std::vector<std::string> svln = U.ln_name; if (U.ln_name.empty()) U.ln_name.push_back("음성"); static const int grps[] = { 1, 2, 3, 5, 6, 8, 11, 12, 13, 14, 15, 16, 17 };   /* K-392 시험 전용: 실제 그리기(rowids)가 쓰는 줄 전수 — 범위 둘 × 게임 중/밖, 채널 전부 열린 꼴로도 */
                for (int ig2 = 0; ig2 < 2; ig2++) { U.in_game = ig2 != 0; for (int ch2 = 0; ch2 < 2; ch2++) { U.g.ch_seen = ch2 ? 0xFFu : svch; for (int sc2 = 0; sc2 < 2; sc2++) { U.scope = sc2; U.scope_lock = 0; { std::string rr; for (int id : U.hub_items()) rr += std::to_string(id) + " "; gh_log("uikeys: ROWDUMP ig=%d ch=%d scope=%d page=hub rows[%s]", ig2, ch2, sc2, rr.c_str()); }
                        for (size_t gi2 = 0; gi2 < sizeof(grps) / sizeof(grps[0]); gi2++) { U.conf_grp = grps[gi2]; std::string rr; for (int id : U.rowids(ui::S_CONF)) rr += std::to_string(id) + " "; gh_log("uikeys: ROWDUMP ig=%d ch=%d scope=%d page=conf%d rows[%s]", ig2, ch2, sc2, grps[gi2], rr.c_str()); }
                        U.scr_fx_pg = false; U.scr_osd_pg = false; { std::string rr; for (int id : U.rowids(ui::S_SCREEN)) rr += std::to_string(id) + " "; gh_log("uikeys: ROWDUMP ig=%d ch=%d scope=%d page=screen rows[%s]", ig2, ch2, sc2, rr.c_str()); }
                        U.scr_fx_pg = true; { std::string rr; for (int id : U.rowids(ui::S_SCREEN)) rr += std::to_string(id) + " "; gh_log("uikeys: ROWDUMP ig=%d ch=%d scope=%d page=fx rows[%s]", ig2, ch2, sc2, rr.c_str()); }
                        U.scr_fx_pg = false; U.scr_osd_pg = true; { std::string rr; for (int id : U.rowids(ui::S_SCREEN)) rr += std::to_string(id) + " "; gh_log("uikeys: ROWDUMP ig=%d ch=%d scope=%d page=osd rows[%s]", ig2, ch2, sc2, rr.c_str()); } U.scr_osd_pg = false; } } }
                U.scope = ssv; U.conf_grp = sg; U.in_game = sig; U.g.ch_seen = svch; U.scr_fx_pg = svfx; U.scr_osd_pg = svosd; U.ln_name = svln; continue; }
            if (tk == "lkinit") { khlk_init(std::string(), std::string(), gApp.exedir + "\\games\\" + U.games[U.cur].id + "\\linekey.tsv"); kh_lk_fill(U.ln_name, U.ln_pct); gh_log("uikeys: LKINIT on=%d lines=%d", kh_linekey_on, (int)U.ln_name.size()); continue; }
            if (tk.compare(0, 6, "lgset:") == 0) { std::string a6 = tk.substr(6); size_t c6 = a6.rfind(':'); if (c6 != std::string::npos) kh_lk_set(a6.substr(0, c6), atoi(a6.c_str() + c6 + 1), U.cur); continue; }   /* t844 시험 전용 */
            if (tk == "lineskeys") { std::string ls2; for (size_t i = 0; i < U.ln_name.size(); i++) ls2 += U.ln_name[i] + "=" + std::to_string(U.ln_pct[i]) + " "; gh_log("uikeys: LINES %s act=%d", ls2.c_str(), nact); continue; }
            if (tk == "hotscr") { U.scr = ui::S_HOT; U.sel = 0; continue; }   /* build 5a-2 test only: hotkey tab */
            if (tk.compare(0, 5, "kind:") == 0) { gensei_padkind_v = atoi(tk.c_str() + 5); continue; }   /* test only: pad kind (3 = Retroid) */
            if (tk.compare(0, 7, "hotcap:") == 0) { if (kh_cap_on) { kh_cap_pb = atoi(tk.c_str() + 7) & 31; kh_cap_sel = tk.back() == 's'; } else gh_log("uikeys: HOTCAP not waiting"); continue; }
            if (tk.compare(0, 6, "kbscr:") == 0) { U.open_padkey(atoi(tk.c_str() + 6)); U.kb_open(); continue; }   /* test only: key picker on the layout */
            if (tk.compare(0, 8, "padjump:") == 0) { U.pad_jump(atoi(tk.c_str() + 8)); continue; }   /* test only: pad press jump */
            if (tk == "kbstate") { std::string us; for (auto & kc : U.kb_cells) if (U.kb_used(kc.name)) us += kc.name + " "; const std::string nm = U.kb_sel >= 0 && U.kb_sel < (int)U.kb_cells.size() ? U.kb_cells[U.kb_sel].name : std::string("-");
                gh_log("uikeys: KBSTATE scr=%d sel=%d name=%s n=%d row=%d used[%s]", (int)U.scr, U.kb_sel, nm.c_str(), (int)U.kb_cells.size(), U.pk_row, us.c_str()); continue; }
            if (tk == "shtest") {
                std::map<std::string, std::string> fk = { { "a.hdm", std::string(40, 'a') }, { "b.hdm", std::string(40, 'b') }, { "c.hdm", std::string(40, 'c') } };
                ent::Kv kv; kv["label"] = "T"; kv["tpl"] = "T4"; kv["boot_drive"] = "A"; kv["disk_a"] = "a.hdm"; kv["disk_b"] = "b.hdm"; kv["swap"] = "a.hdm,b.hdm,c.hdm";   /* K-001 */
                kv["autoexec"] = "d:|"; kv["bootkeys"] = "3000:enter,5000:type=hi"; kv["font_kind"] = "jp"; kv["dosexe"] = "GAME.EXE";
                const std::string ttl = "\xEB\x82\x98\xEB\x94\x94 X";
                auto sha = [&](const std::string & n) { auto q = fk.find(n); return q == fk.end() ? std::string() : q->second; };
                const std::string code = share::encode(ttl, kv, sha);
                std::map<std::string, std::string> inv; for (auto & q : fk) inv[q.second.substr(0, 12)] = q.first;
                auto find = [&](const std::string & s) { auto q = inv.find(s); return q == inv.end() ? std::string() : q->second; };
                share::Decoded d = share::decode(code); std::vector<std::string> ms; const int fnd = share::resolve(d, find, ms);
                const bool syn = d.status == 0 && d.title == ttl && d.kv == kv && fnd == 5 && ms.empty();
                std::string bad = code; bad[6] = bad[6] == 'A' ? 'B' : 'A';
                const int s_crc = share::decode(bad).status, s_tr = share::decode(code.substr(0, code.size() / 2)).status, s_ver = share::decode("KHX9-" + code.substr(5)).status;
                auto find2 = [&](const std::string & s) { return s == std::string(12, 'b') ? std::string() : find(s); };
                share::Decoded d2 = share::decode(code); std::vector<std::string> ms2; share::resolve(d2, find2, ms2);
                gh_log("uikeys: SHTEST syn=%s crc=%d trunc=%d ver=%d len=%d miss=%d swap=%s", syn ? "PASS" : "FAIL", s_crc, s_tr, s_ver, (int)code.size(), (int)ms2.size(), d2.kv["swap"].c_str());
                continue; }
            if (tk == "shmake") { U.shr_open_make(U.cur, 0); continue; }
            if (tk == "shprev") { U.shr_preview(U.sh_code); continue; }
            if (tk == "tplscr") { U.entg = U.cur; U.scr = ui::S_TPL; U.sel = 9; continue; }
            if (tk == "shimscr") { U.scr = ui::S_SHIM; U.sel = 0; continue; }
            if (tk == "shimstate") {
                gh_log("uikeys: SHIMSTATE scr=%d sel=%d m=%d a=%d s=%d g=%d c=%d", (int)U.scr, U.sel, U.g.shim, U.g.shim_amp, U.g.shim_spd,
                       U.g.shim_glow, U.g.shim_col); continue; }
            if (tk == "shstate") {
                gh_log("uikeys: SHSTATE scr=%d code=%d found=%d total=%d miss=%d nents=%d nreal=%d", (int)U.scr, (int)U.sh_code.size(), U.sh_found, U.sh_total,
                       (int)U.sh_missing.size(), U.entg >= 0 ? (int)U.games[U.entg].ents.size() : -1,
                       [&]{ int n = 0; if (U.entg >= 0) for (auto & e9 : U.games[U.entg].ents) if (!e9.pseudo) n++; return n; }()); continue; }
            if (tk.compare(0, 7, "ynlock:") == 0) { U.yn_lock_frames = atoi(tk.c_str() + 7); continue; }   /* t854 시험 전용 */
            if (tk == "ynstate") { gh_log("uikeys: YNSTATE scr=%d ynsel=%d lock=%d fr=%d", (int)U.scr, U.ynsel, U.yn_lock_frames, U.yn_frames); continue; }
            if (tk == "scrstate") { std::string rr; if (U.scr == ui::S_CONF) for (int id : U.rowids(ui::S_CONF)) rr += std::to_string(id) + " ";
                gh_log("uikeys: SCRSTATE scr=%d sel=%d grp=%d sm=%d ig=%d n=%d fx=%d osd=%d bgfx=%d rows[%s]", (int)U.scr, U.sel, U.conf_grp, U.save_mode ? 1 : 0, U.in_game ? 1 : 0, U.nitems(), U.scr_fx_pg ? 1 : 0, U.scr_osd_pg ? 1 : 0, U.bgfx_pg ? 1 : 0, rr.c_str()); continue; }   /* K-394: fx/osd/bgfx 표시 추가 */
            if (tk.compare(0, 10, "synthdump:") == 0) {   /* K-066b 시험 전용: MIDI 음원 실효값 + 출처 (gamedb 기본값 · 사용자 덮개 증명용) */
                const int ci = U.cur; const bool ok = ci >= 0 && ci < (int)U.games.size();
                const ui::Settings ef = ok ? U.effective(ci) : U.g;
                std::string ov = "-"; if (ok) { auto it = U.games[ci].ov.find("midi_synth"); if (it != U.games[ci].ov.end()) ov = it->second; }
                gh_log("uikeys: SYNTHDUMP %s id=%s eff=%d(%s) ov[midi_synth]=%s ovm52=%d has_rom=%d", tk.c_str() + 10, ok ? U.games[ci].id.c_str() : "-", ef.midi_synth, ef.midi_synth == 3 ? "EXT" : ef.midi_synth == 2 ? "CM-32L" : ef.midi_synth == 1 ? "MT-32" : "GM", ov.c_str(), (ok && (U.ovm[ci] & (1ull << 52))) ? 1 : 0, ui::midi_has_rom("midi_roms") ? 1 : 0); continue; }   /* K-173: EXT 표시 추가 */
            #if defined(_WIN32) && defined(KH_USE_FLUIDSYNTH)
            if (tk == "extlist") {   /* K-173 시험 전용: winmm 출력 장치 목록 */
                std::vector<std::string> ec_, er_;
                kh_midi_ext_lists(ec_, er_);
                for (size_t ei = 0; ei < ec_.size(); ei++)
                    gh_log("uikeys: EXTLIST %d conf=[%s] name=[%s]", (int)ei, ec_[ei].c_str(), er_[ei].c_str());
                gh_log("uikeys: EXTLIST n=%d", (int)ec_.size());
                continue; }
            if (tk.compare(0, 8, "exttest:") == 0) {   /* K-173 시험 전용: exttest:<devconf>|<dumppath> */
                std::string sp = tk.substr(8), dev, dump;
                size_t pp = sp.find('|');
                if (pp == std::string::npos) { dev = sp; dump = "ext_midi_dump.bin"; }
                else { dev = sp.substr(0, pp); dump = sp.substr(pp + 1); }
                long off0 = 0, off1 = 0;
                int rc = kh_midi_ext_test(dev.c_str(), dump.c_str(), &off0, &off1);
                const char *nn = kh_midi_ext_note();
                gh_log("uikeys: EXTTEST rc=%d dev=[%s] dump=[%s] off0=%ld off1=%ld note=[%s]", rc, dev.c_str(), dump.c_str(), off0, off1, nn ? nn : "-");
                continue; }
#endif
if (tk == "extscr") { U.scr = ui::S_EXT; U.sel = 0; U.ext_wait = false; continue; }   /* test only: extra-buttons tab */
            if (tk.compare(0, 6, "xbadd:") == 0) { int fs = -1; for (int xi = 0; xi < 8 && fs < 0; xi++) if (U.xb_get(xi).empty()) fs = xi; if (fs >= 0) U.gpad[std::string("btn_xreg") + std::to_string(fs)] = tk.substr(6); if (U.env.pad_cap) { int z = 0; bool zb = false; U.env.pad_cap(3, z, zb); } continue; }   /* test only: register an extra button */
            if (tk.compare(0, 9, "miditest:") == 0) {   /* K-049: SMF control feed (test only) */
#ifdef KH_USE_FLUIDSYNTH
                gh_miditest_feed(tk.substr(9));
#else
                gh_log("uikeys: MIDITEST skipped (fluid off)");
#endif
                continue; }
            if (tk.compare(0, 7, "k66cap:") == 0) {   /* K-066: SMF -> backend -> wav (test only) */
#ifdef KH_USE_FLUIDSYNTH
                gh_k66cap(tk.substr(7));
#else
                gh_log("uikeys: K66CAP skipped (fluid off)");
#endif
                continue; }
            if (tk == "smftest") {   /* K-088: SMF 파서 단위 시험(메모리 내장곡) */
                std::string r = kh_smf_selftest();
                size_t p = 0;
                while (p <= r.size()) {
                    size_t e = r.find('\n', p);
                    if (e == std::string::npos) e = r.size();
                    if (e > p) gh_log("uikeys: SMFTEST %s", r.substr(p, e - p).c_str());
                    p = e + 1;
                }
                continue; }
            if (tk.compare(0, 8, "mplaymk:") == 0) {   /* K-088: 시험곡 3개 + 깨진 파일 1개를 폴더에 씀 */
                std::string dd = tk.substr(8);
                plat::mkdir(dd.c_str());
                static const char *fn[4] = { "t_fmt0.mid", "t_fmt1.mid", "t_run.mid", "t_broken.mid" };
                int wok = 0;
                for (int fi = 0; fi < 4; fi++) {
                    std::string fp = dd + "/" + fn[fi];
                    FILE *f = fopen(fp.c_str(), "wb");
                    if (!f) { gh_log("uikeys: MPLAYMK open fail %s", fp.c_str()); continue; }
                    if (fi < 3) {
                        std::vector<unsigned char> d;
                        kh_smf_testfile(fi, d);
                        wok += (fwrite(&d[0], 1, d.size(), f) == d.size()) ? 1 : 0;
                    } else {
                        static const unsigned char b[] = { 'M','T','h','d', 0,0,0,6, 0,0, 0,1, 0,96, 'M','T','r','k', 0 };
                        wok += (fwrite(b, 1, sizeof b, f) == sizeof b) ? 1 : 0;
                    }
                    fclose(f);
                }
                gh_log("uikeys: MPLAYMK dir=%s wrote=%d/4", dd.c_str(), wok);
                continue; }
            if (tk.compare(0, 9, "mplaymus:") == 0) {   /* K-088: 시험용 music 폴더 지정 */
                U.mp_musdir = tk.substr(9); U.mp_done = false;
                U.mp_root.clear(); U.mp_rel.clear(); U.mp_stop = 0; U.mp_ftop = 0;   /* K-089: 루트 다시 고름 */
                gh_log("uikeys: MPLAYMUS dir=%s", U.mp_musdir.c_str());
                continue; }
            if (tk == "mplayscan") {   /* K-088: 곡 목록 주사(기본 music 폴더 또는 mplaymus) */
                gh_mplay_scan(); U.mplay_scan();
                continue; }
            if (tk == "sndimport") {   /* K-171b-fix 시험 전용: 음원 가져오기(KH_SNDIMPORT_DIR) */
                gh_import_sounds_pick();
                continue; }
            if (tk == "muslist") {   /* K-171b-fix 시험 전용: music_dir + 병합 목록(app+user) */                std::string md = mim::music_dir(gApp.exedir);
                std::string ns;
                if (U.env.list_dir) { auto fs = U.env.list_dir("music"); for (size_t fi = 0; fi < fs.size(); fi++) if (!fs[fi].dir) { if (!ns.empty()) ns += ","; ns += fs[fi].name; } }
                gh_log("uikeys: MUSLIST dir=%s merged=[%s]", md.c_str(), ns.c_str());
                continue; }
            if (tk == "datadump") {   /* K-171b 1단계 시험 전용: 사용자층 병합 확인 (headless·uitest) */
                gh_log("uikeys: DATADUMP root=%s active=%d", khd::user_active() ? khd::root_for(gApp.exedir).c_str() : "(exe)", khd::user_active() ? 1 : 0);
                gh_log("uikeys: DATADUMP musicdir=%s sfdir=%s", mim::music_dir(gApp.exedir).c_str(), mim::soundfonts_dir(gApp.exedir).c_str());
                { static const char * const ds[3] = { "soundfonts", "midi_roms/mt32", "midi_roms/cm32l" };
                  for (int di = 0; di < 3; di++) {
                      std::string ns;
                      if (U.env.list_dir) { auto fs = U.env.list_dir(ds[di]); for (size_t fi = 0; fi < fs.size(); fi++) if (!fs[fi].dir) { if (!ns.empty()) ns += ","; ns += fs[fi].name; } }
                      gh_log("uikeys: DATADUMP list %s = [%s]", ds[di], ns.c_str());
                  } }
                gh_log("uikeys: DATADUMP pick dsn=%s", khd::pick(gApp.exedir, "disk-noises", "fdd_seek1.wav").c_str());
                continue; }
            if (tk.compare(0, 9, "datadir2:") == 0) {   /* K-171b 2단계 시험 전용(PC 진단): startup|conf3|rows|set:<dir>|pick */
                std::string a2 = tk.substr(9);
#if !defined(__ANDROID__)
                if (a2 == "startup" || a2 == "startup:menu") { const char * rk = a2 == "startup:menu" ? "menu" : kha_run_kind(); kha_datadir_startup_core(U, kha_test_appdir(), !khd::test_perm_denied(), rk); gh_log("uikeys: DATADIR2 startup scr=%d ynsel=%d ui=%d disp=%s", (int)U.scr, U.ynsel, ov::g_kha_datadir_ui ? 1 : 0, ov::g_kha_datadir.c_str()); }
                else if (a2 == "conf3") { U.in_game = false; U.scope = 0; U.conf_grp = 3; U.go(ui::S_CONF, 0); gh_log("uikeys: DATADIR2 conf3 sel=%d", U.sel); }
                else if (a2 == "rows") { const int sg2 = U.conf_grp, ss2 = U.scope; U.conf_grp = 3; U.scope = 0; std::string rr; for (int id : U.rowids(ui::S_CONF)) rr += std::to_string(id) + " "; U.conf_grp = sg2; U.scope = ss2; gh_log("uikeys: DATADIR2 rows[%s] has15=%d disp=%s dflt=%d", rr.c_str(), rr.find("15 ") != std::string::npos ? 1 : 0, ov::g_kha_datadir.c_str(), ov::g_kha_datadir_dflt ? 1 : 0); }
                else if (a2.compare(0, 4, "set:") == 0) { std::string dd = khd::join_appdir(kha_test_appdir(), a2.substr(4)); int rc = khd::save_datadir_ini(kha_test_appdir(), dd); gh_log("uikeys: DATADIR2 set rc=%d readback=%s", rc, khd::read_datadir_ini(kha_test_appdir()).c_str()); }
                else if (a2 == "pick") { bool ok = kha_datadir_pick(); gh_log("uikeys: DATADIR2 pick=%d disp=%s", ok ? 1 : 0, ov::g_kha_datadir.c_str()); }
                else if (a2 == "firstno") { kha_datadir_first_no(); gh_log("uikeys: DATADIR2 firstno readback=%s", khd::read_datadir_ini(kha_test_appdir()).c_str()); }
                else if (a2.compare(0, 9, "pincheck:") == 0) { std::string nw = khd::join_appdir(kha_test_appdir(), a2.substr(9)); kha_datadir_pin(kha_test_appdir(), gApp.savedir, nw); gh_log("uikeys: DATADIR2 pincheck old=%s new=%s pin=%s", gApp.savedir.c_str(), nw.c_str(), khd::read_ini_value(kha_test_appdir(), "savedir").c_str()); }
                else if (a2 == "unlock") { U.yn_lock_frames = 0; gh_log("uikeys: DATADIR2 unlock"); }
                else gh_log("uikeys: DATADIR2 bad arg %s", a2.c_str());
#else
                gh_log("uikeys: DATADIR2 not on device (%s)", a2.c_str());
#endif
                continue; }
            if (tk.compare(0, 8, "migrate:") == 0) {   /* K-171b-3 시험 전용(PC 진단): run | status | clearmark */
                std::string m2 = tk.substr(8);
#if !defined(__ANDROID__)
                std::string ap = kha_test_appdir();
                std::string root = khd::root_for(ap);
                if (m2 == "run" || m2.compare(0, 4, "run:") == 0) {
                    /* migrate:run:<saves_csv>;<bases_csv> (exedir 상대, ASCII. 빈칸 가능) */
                    std::string args = (m2.size() > 4) ? m2.substr(4) : "";
                    size_t sc = args.find(';');
                    std::string ssc = (sc == std::string::npos) ? args : args.substr(0, sc);
                    std::string bsc = (sc == std::string::npos) ? "" : args.substr(sc + 1);
                    std::vector<std::string> ssrc; std::vector<std::pair<std::string, std::string> > jobs;
                    { size_t p = 0; while (p <= ssc.size()) { size_t q = ssc.find(',', p); if (q == std::string::npos) q = ssc.size();
                        if (q > p) ssrc.push_back(khd::join_appdir(gApp.exedir, ssc.substr(p, q - p))); p = q + 1; } }
                    int ns = 0; const char * const * subs = khm::res_subs(ns);
                    for (int i = 0; i < ns; i++) jobs.push_back(std::make_pair(khd::app_sub(ap, subs[i]), khd::ujoin(root, subs[i])));
                    for (int i = 0; i < ns; i++) jobs.push_back(std::make_pair(khd::app_sub(gApp.exedir, subs[i]), khd::ujoin(root, subs[i])));   /* K-171b-fix2 보강: 기존 앱 music 사용자 곡도 이전(씨앗 10개뿐) — 실제 앱 자원 항상 포함 */
                    { size_t p = 0; while (p <= bsc.size()) { size_t q = bsc.find(',', p); if (q == std::string::npos) q = bsc.size();
                        if (q > p) { std::string b = khd::join_appdir(gApp.exedir, bsc.substr(p, q - p));
                            for (int i = 0; i < ns; i++) jobs.push_back(std::make_pair(khd::ujoin(b, subs[i]), khd::ujoin(root, subs[i]))); }
                        p = q + 1; } }
                    { std::string kb = khd::test_sub("KH_TEST_KHABASE");   /* 가짜 KHA_BASE(루트식 배치) */
                      if (!kb.empty()) for (int i = 0; i < ns; i++) jobs.push_back(std::make_pair(khd::ujoin(kb, subs[i]), khd::ujoin(root, subs[i]))); }
                    khm::Cfg cfg; khm::ProgFn tkprog = [](int i, int n, const std::string & id) {
                        gh_log("uikeys: MIGRATE prog %d/%d %s", i, n, id.c_str());   /* K-171b-fix3 ③: 창 뒤 진행 콜백 배선 확인용 */
                    };
                    unsigned mig_frames = 0; uint64_t mig_last_by = 0;   /* K-171b-fix4: 진행 프레임 캡처(8MB마다 1장) */
                    khm::ChunkFn tkchunk = [&](const std::string & cid, const std::string & crel, int cii, int cnn,
                                               uint64_t, uint64_t, uint64_t cdone, uint64_t ctotal) {
                        SDL_PumpEvents();
                        SDL_Event qe; while (SDL_PollEvent(&qe)) { if (qe.type == SDL_QUIT) { SDL_PushEvent(&qe); break; } }   /* 입력 무시, QUIT는 살림 */
                        if (mig_frames != 0 && cdone != ctotal && (cdone < mig_last_by + (8ull << 20))) return;
                        mig_last_by = cdone; mig_frames++;
                        static uint32_t mb[640 * 400];
                        unsigned cpct = gh_mig_draw_frame(mb, cid, crel, cii, cnn, cdone, ctotal);
                        char pp[700]; snprintf(pp, sizeof pp, "%s\\mig_frame_%02u.png", gApp.uitest_dir.c_str(), mig_frames);
                        gh_png(pp, mb, 640, 400);
                        gh_log("uikeys: MIGRATE frame %u id=%s rel=%s %llu/%lluMB %u%%", mig_frames, cid.c_str(), crel.c_str(),
                               (unsigned long long)(cdone >> 20), (unsigned long long)(ctotal >> 20), cpct);
                    };
                    khm::Report rep = khm::migrate(ap, root, ssrc, jobs, cfg, tkprog, tkchunk);
                    gh_log("uikeys: MIGRATE frames=%u", mig_frames);
                    for (size_t i = 0; i < rep.lines.size(); i++) gh_log("uikeys: MIGRATE %s", rep.lines[i].c_str());
                    gh_log("uikeys: MIGRATE rc=%d err=%s saves=%d+%d files=%d+%d builtin=%d bytes=%llu new=%s", rep.rc,
                           rep.err.c_str(), rep.saves_copied, rep.saves_skipped, rep.files_copied, rep.files_skipped,
                           rep.files_builtin, (unsigned long long)rep.bytes_copied, rep.new_savedir.c_str());
                    if (rep.rc == 1 && !rep.new_savedir.empty()) { gApp.savedir = rep.new_savedir; gh_refresh_game_slots(gApp.cur_game); }
                } else if (m2 == "status") {
                    gh_log("uikeys: MIGRATE status root=%s migrated=%s pin=%s savedir=%s",
                           root.c_str(), khd::read_ini_value(ap, "migrated").c_str(),
                           khd::read_ini_value(ap, "savedir").c_str(), gApp.savedir.c_str());
                    std::string ds = khd::ujoin(root, "saves");
                    std::vector<std::string> fs, dsv; plat::list_dir_acp(ds, fs, &dsv);
                    std::string ns2; for (size_t i = 0; i < dsv.size(); i++) { if (!ns2.empty()) ns2 += ","; ns2 += dsv[i]; }
                    gh_log("uikeys: MIGRATE dst saves=[%s]", ns2.c_str());
                } else if (m2 == "clearmark") {
                    khd::save_ini_value(ap, "migrated", std::string());
                    gh_log("uikeys: MIGRATE clearmark migrated=%s", khd::read_ini_value(ap, "migrated").c_str());
                } else gh_log("uikeys: MIGRATE bad arg %s", m2.c_str());
#else
                gh_log("uikeys: MIGRATE not on device (%s)", m2.c_str());
#endif
                continue; }
            if (tk == "mplayenter") {   /* K-088: 플레이어 화면 진입(도구 탭과 같은 경로) */
                U.mp_top = 0; U.sel = 0;
                U.go(ui::S_MPLAY, 0);
                U.mp_done = true;
                gh_mplay_scan(); U.mplay_scan();
                gau::close_all();   /* K-093c: 제품 진입과 같은 순서(단일 장치) */
                { std::string er; if (!khmp::enter(er)) gh_log("uikeys: MPLAYENTER enter fail %s", er.c_str()); }
                gh_log("uikeys: MPLAYENTER scr=%d songs=%d", (int)U.scr, khmp::song_count());
                continue; }
            if (tk.compare(0, 10, "mplaywait:") == 0) {   /* K-088: ms — poll 구동(재생 진행) */
                long ms = atol(tk.c_str() + 10);
                if (ms < 0) ms = 0; if (ms > 30000) ms = 30000;
                for (long t = 0; t < ms; t += 20) { SDL_Delay(20); khmp::poll(SDL_GetTicks()); }
                gh_log("uikeys: MPLAYWAIT ms=%ld pos=%.2f fed=%lu noteon=%lu play=%d",
                       ms, khmp::g.pos, (unsigned long)khmp::g.fed,
                       (unsigned long)khmp::g.noteon, khmp::g.playing ? 1 : 0);
                continue; }
            if (tk == "mplaywave") {   /* K-089: 파형 탭 값(재생 중 0 아님·정지 0) + noteon · K-094: +스펙트럼 최대(재생 중≠0·끝=0) */
                float spmx = 0.0f; for (int qi = 0; qi < 64; qi++) if (khmp::g.spec_mag[qi] > spmx) spmx = khmp::g.spec_mag[qi];
                gh_log("uikeys: MPLAYWAVE peak=%d specmax=%.4f noteon=%lu pos=%.2f play=%d",
                       khmp::wav_peak(), spmx, (unsigned long)khmp::g.noteon, khmp::g.pos, khmp::g.playing ? 1 : 0);
                continue; }
            if (tk.compare(0, 11, "mplaypause:") == 0) {   /* K-093: 메뉴 열림/닫힘과 같은 MIDI pause (K-077 kh_midi_pause 직접, 게임 부팅 없이 헤드리스 검증) */
                int v = atoi(tk.c_str() + 11) != 0 ? 1 : 0;
                kh_midi_pause(v != 0);
                gh_log("uikeys: MPLAYPAUSE %d paused=%d", v, kh_midi_paused() ? 1 : 0);
                continue; }
            if (tk.compare(0, 8, "mplayxf:") == 0) {   /* K-089: 지금 화면 1920x1080 캡처 */
                std::string nm = tk.substr(8);
                static std::vector<uint32_t> xb_; xb_.assign((size_t)1920 * 1080, 0u);
                ov::Canvas xc = { xb_.data(), 640, 400 }; xc.pw = 1920; xc.ph = 1080; xc.k = 2.7f; xc.n = 3; xc.ox = (1920 - (int)(640 * 2.7f)) / 2; xc.oy = 0;
                { ov::XfScope xs_(xc); U.draw(xc); }
                std::string px_ = gApp.uitest_dir + "\\" + nm + ".png";
                gh_png(px_.c_str(), xb_.data(), 1920, 1080);
                gh_log("uikeys: MPLAYXF %s", px_.c_str());
                continue; }
            if (tk.compare(0, 11, "mplaypanel:") == 0) {   /* K-089: 아래 화면 패널 크기 캡처 WxH:name */
                std::string sp = tk.substr(11), nm = "panel";
                int pw = 1240, ph = 1080;
                size_t cc = sp.find(':');
                { size_t xx = sp.find('x'); if (xx != std::string::npos) { pw = atoi(sp.c_str()); ph = atoi(sp.c_str() + xx + 1); } }
                if (cc != std::string::npos) nm = sp.substr(cc + 1);
                if (pw < 320) pw = 320; if (ph < 200) ph = 200; if (pw > 1920) pw = 1920; if (ph > 1920) ph = 1920;
                static std::vector<uint32_t> pb_;
                ov::g_khd_nobk = true;
                const ov::PanelXf X_ = U.draw_panel_xf(pb_, pw, ph, false, std::string(), std::string());
                ov::g_khd_nobk = false;
                char nb_[128]; snprintf(nb_, sizeof nb_, "\\%s.png", nm.c_str());
                std::string pq_ = gApp.uitest_dir + nb_;
                gh_png(pq_.c_str(), pb_.data(), pw, ph);
                gh_log("uikeys: MPLAYPANEL %s k=%.4f n=%d ox=%d oy=%d", pq_.c_str(), X_.k, X_.n, X_.ox, X_.oy);
                continue; }
            if (tk.compare(0, 11, "panelarrow:") == 0) {   /* K-097 추가3: 아래 화면 실경로(중앙 판정 back_arrow_panel_on)로 캡처 WxH:name */
                std::string sp = tk.substr(11), nm = "panelarrow";
                int pw = 1240, ph = 1080;
                size_t cc = sp.find(':');
                { size_t xx = sp.find('x'); if (xx != std::string::npos) { pw = atoi(sp.c_str()); ph = atoi(sp.c_str() + xx + 1); } }
                if (cc != std::string::npos) nm = sp.substr(cc + 1);
                if (pw < 320) pw = 320; if (ph < 200) ph = 200; if (pw > 1920) pw = 1920; if (ph > 1920) ph = 1920;
                static std::vector<uint32_t> pb2_;
                const ov::PanelXf X_ = U.draw_panel_xf(pb2_, pw, ph, U.back_arrow_panel_on(), std::string(), std::string());   /* K-389: 아래 화면 화살표 판정 */
                char nb2_[128]; snprintf(nb2_, sizeof nb2_, "\\%s.png", nm.c_str());
                std::string pq2_ = gApp.uitest_dir + nb2_;
                gh_png(pq2_.c_str(), pb2_.data(), pw, ph);
                gh_log("uikeys: PANELARROW %s arrow=%d k=%.4f", pq2_.c_str(), U.back_arrow_panel_on() ? 1 : 0, X_.k);
                continue; }
            if (tk.compare(0, 12, "mplaytaptest") == 0) {   /* K-093: 하단판 hit 전수 시험[:저장명] */
                std::string nm = tk.size() > 12 && tk[12] == ':' ? tk.substr(13) : std::string();
                int fails = 0;
                auto chk = [&](bool ok, const char * fmt, ...) {
                    char b[256]; va_list ap; va_start(ap, fmt); vsnprintf(b, sizeof b, fmt, ap); va_end(ap);
                    gh_log("uikeys: MPLAYTAP %s %s", ok ? "ok" : "FAIL", b);
                    if (!ok) fails++;
                };
                if (U.scr != ui::S_MPLAY) { chk(false, "scr=%d not MPLAY", (int)U.scr); continue; }
                static std::vector<uint32_t> lb_;
                ov::g_khd_nobk = true;
                U.draw_panel_xf(lb_, 640, 400, false, std::string(), std::string());
                ov::g_khd_nobk = false;
                if (!nm.empty()) { std::string pq_ = gApp.uitest_dir + "\\" + nm + ".png"; gh_png(pq_.c_str(), lb_.data(), 640, 400); }
                int ns = khmp::song_count();
                chk(ns > 0, "songs=%d", ns);
                /* 버튼 hit 존재 + 그린 좌표 일치(검사식 독립 상수) */
                int found[6] = { 0, 0, 0, 0, 0, 0 };
                for (size_t hi = 0; hi < U.hits.size(); hi++) {
                    const ui::Ui::Hit & h = U.hits[hi];
                    if (h.i < 1000 || h.i >= 1006) continue;
                    int bi = h.i - 1000; found[bi]++;
                    int ex = 8 + bi * (97 + 8), ey = 292, ew = 97, eh = 52;
                    chk(h.x == ex && h.y == ey && h.w == ew && h.h == eh,
                        "btn%d hit x=%d y=%d w=%d h=%d (draw %d %d %d %d)", bi, h.x, h.y, h.w, h.h, ex, ey, ew, eh);
                }
                for (int i = 0; i < 6; i++) chk(found[i] == 1, "btn%d hits=%d", i, found[i]);
                /* 중심+4모서리 안쪽은 그 버튼, 바깥 인접 4점은 그 버튼 아님 */
                for (int i = 0; i < 6; i++) {
                    int ex = 8 + i * (97 + 8), ey = 292, ew = 97, eh = 52;
                    int pts[5][2] = { { ex + ew / 2, ey + eh / 2 }, { ex + 1, ey + 1 }, { ex + ew - 2, ey + 1 }, { ex + 1, ey + eh - 2 }, { ex + ew - 2, ey + eh - 2 } };
                    for (int q = 0; q < 5; q++) chk(U.mplay_hit_at(pts[q][0], pts[q][1]) == i, "btn%d in(%d,%d)->%d", i, pts[q][0], pts[q][1], U.mplay_hit_at(pts[q][0], pts[q][1]));
                    int outs[4][2] = { { ex - 1, ey + eh / 2 }, { ex + ew, ey + eh / 2 }, { ex + ew / 2, ey - 1 }, { ex + ew / 2, ey + eh } };
                    for (int q = 0; q < 4; q++) {
                        int ox = outs[q][0], oy = outs[q][1];
                        if (ox < 0 || ox >= 640 || oy < 0 || oy >= 400) continue;
                        chk(U.mplay_hit_at(ox, oy) != i, "btn%d out(%d,%d)->%d", i, ox, oy, U.mplay_hit_at(ox, oy));
                    }
                }
                /* 동작: b0 토글·b1/b2 곡 이동·b3 반복·b4 음원 (b5는 지오메트리만, 실행은 맨 끝) */
                if (ns > 0) {
                    bool p0 = khmp::g.playing;
                    U.mplay_tap(8 + 0 * 105 + 48, 292 + 26);
                    chk(khmp::g.playing != p0, "b0 play %d->%d", (int)p0, (int)khmp::g.playing);
                    U.mplay_tap(8 + 0 * 105 + 48, 292 + 26);
                    chk(khmp::g.playing == p0, "b0 retap play=%d want=%d", (int)khmp::g.playing, (int)p0);
                    int c0 = khmp::song_cur();
                    U.mplay_tap(8 + 2 * 105 + 48, 292 + 26);
                    int c2 = khmp::song_cur();
                    chk(c2 == (c0 + 1) % (ns > 0 ? ns : 1), "b2 cur %d->%d", c0, c2);
                    U.mplay_tap(8 + 1 * 105 + 48, 292 + 26);
                    int c1 = khmp::song_cur();
                    chk(c1 == c0, "b1 cur %d->%d (back)", c2, c1);
                    int r0 = khmp::g.repeat;
                    U.mplay_tap(8 + 3 * 105 + 48, 292 + 26);
                    chk(khmp::g.repeat == (r0 + 1) % 3, "b3 rep %d->%d", r0, khmp::g.repeat);
                    int s0 = khmp::g.synth;
                    U.mplay_tap(8 + 4 * 105 + 48, 292 + 26);
                    chk(khmp::g.synth == (s0 + 1) % 3, "b4 synth %d->%d", s0, khmp::g.synth);
                }
                /* b5 뒤로: 실행하면 S_PICK으로 나갔다가 재진입 */
                U.mplay_tap(8 + 5 * 105 + 48, 292 + 26);
                chk(U.scr == ui::S_PICK, "b5 back scr=%d", (int)U.scr);
                U.mp_top = 0; U.sel = 0;
                U.go(ui::S_MPLAY, 0);
                U.mp_done = true;
                gh_mplay_scan(); U.mplay_scan();
                gau::close_all();   /* K-093c: 제품 진입과 같은 순서(단일 장치) */
                { std::string er; if (!khmp::enter(er)) gh_log("uikeys: MPLAYTAP reenter fail %s", er.c_str()); }
                chk(U.scr == ui::S_MPLAY, "reenter scr=%d songs=%d", (int)U.scr, khmp::song_count());
                gh_log("uikeys: MPLAYTAP done fails=%d", fails);
                continue; }
            if (tk.compare(0, 9, "mplaycap:") == 0) {   /* K-088: be|smf|wav[|romdir] — 새 파서+엔진 오프라인 렌더 */
#ifdef KH_USE_FLUIDSYNTH
                std::string sp = tk.substr(9), be = "gm", smf, wav, rom;
                size_t p1 = sp.find('|');
                if (p1 != std::string::npos) {
                    be = sp.substr(0, p1);
                    size_t p2 = sp.find('|', p1 + 1);
                    if (p2 != std::string::npos) {
                        smf = sp.substr(p1 + 1, p2 - p1 - 1);
                        size_t p3 = sp.find('|', p2 + 1);
                        if (p3 != std::string::npos) { wav = sp.substr(p2 + 1, p3 - p2 - 1); rom = sp.substr(p3 + 1); }
                        else wav = sp.substr(p2 + 1);
                    }
                }
                if (wav.find('\\') == std::string::npos && wav.find('/') == std::string::npos)
                    wav = gApp.uitest_dir + "\\" + wav;
                int bi = (be == "mt32") ? 1 : (be == "cm32l") ? 2 : 0;
                khmp::offstat st; std::string er;
                bool ok = khmp::render_offline(bi, smf.c_str(), wav.c_str(), rom.empty() ? NULL : rom.c_str(), st, er);
                gh_log("uikeys: MPLAYCAP be=%s %s fed=%ld noteon=%ld frames=%ld rms=%.1f peak=%d wav=%s %s",
                       be.c_str(), ok ? "ok" : "FAIL", st.fed, st.noteon, st.frames,
                       st.rms, st.peak, wav.c_str(), ok ? "WROTE" : er.c_str());
#else
                gh_log("uikeys: MPLAYCAP skipped (fluid off)");
#endif
                continue; }
            if (tk.compare(0, 10, "mplaylive:") == 0) {   /* K-088: smf|ms — 실시간 콜백 경로(장치+dummpy) */
                std::string sp = tk.substr(10), smf;
                long ms = 3000;
                size_t p1 = sp.find('|');
                if (p1 != std::string::npos) { smf = sp.substr(0, p1); ms = atol(sp.c_str() + p1 + 1); }
                else smf = sp;
                if (ms < 500) ms = 500; if (ms > 30000) ms = 30000;
                std::vector<std::string> pa, na;
                pa.push_back(smf);
                { size_t s = smf.find_last_of("\\/"); na.push_back(s == std::string::npos ? smf : smf.substr(s + 1)); }
                khmp::set_list(pa, na);
                gau::close_all();   /* K-093c: 제품 진입과 같은 순서(단일 장치) */
                std::string er;
                bool ok = khmp::enter(er);
                unsigned f0 = (unsigned)SDL_AtomicGet(&khmp::g.cb_frames);
                unsigned long n0 = 0, b0 = 0;
#ifdef KH_USE_FLUIDSYNTH
                kh_midi_count_sel(&b0, &n0);
#endif
                if (ok && khmp::song_count() > 0) khmp::play_at(0);
                for (long t = 0; t < ms; t += 50) { SDL_Delay(50); khmp::poll(SDL_GetTicks()); }
                unsigned f1 = (unsigned)SDL_AtomicGet(&khmp::g.cb_frames);
                unsigned long n1 = 0, b1 = 0;
#ifdef KH_USE_FLUIDSYNTH
                kh_midi_count_sel(&b1, &n1);
#endif
                gh_log("uikeys: MPLAYLIVE %s enter=%d play=%d cbframes=%u(+%u) beaconnoteon=%lu(+%lu) engfed=%lu engnoteon=%lu",
                       smf.c_str(), ok ? 1 : 0, khmp::g.playing ? 1 : 0, f1, f1 - f0,
                       b1, b1 - n0, (unsigned long)khmp::g.fed, (unsigned long)khmp::g.noteon);
                khmp::exit();
                continue; }
            if (tk.compare(0, 11, "mplaycbwav:") == 0) {   /* K-093c: be|smf|ms|wav[|romdir] — 실시간 콜백(장치) 출력을 wav로 떠서 RMS. offline(mplaycap)이 놓친 무음을 잡는다. */
#ifdef KH_USE_FLUIDSYNTH
                std::string sp = tk.substr(11), be = "gm", smf, wav, rom;
                long ms = 3000;
                size_t p1 = sp.find('|');
                size_t p2 = p1 == std::string::npos ? std::string::npos : sp.find('|', p1 + 1);
                size_t p3 = p2 == std::string::npos ? std::string::npos : sp.find('|', p2 + 1);
                size_t p4 = p3 == std::string::npos ? std::string::npos : sp.find('|', p3 + 1);
                if (p1 == std::string::npos || p2 == std::string::npos || p3 == std::string::npos) {
                    gh_log("uikeys: MPLAYCBWAV bad spec %s", sp.c_str());
                    continue;
                }
                be = sp.substr(0, p1);
                smf = sp.substr(p1 + 1, p2 - p1 - 1);
                ms = atol(sp.substr(p2 + 1, p3 - p2 - 1).c_str());
                wav = sp.substr(p3 + 1, p4 == std::string::npos ? std::string::npos : p4 - p3 - 1);
                if (p4 != std::string::npos) rom = sp.substr(p4 + 1);
                if (ms < 500) ms = 500; if (ms > 30000) ms = 30000;
                if (wav.find('\\') == std::string::npos && wav.find('/') == std::string::npos)
                    wav = gApp.uitest_dir + "\\" + wav;
                /* MT-32 계열은 기본 midi_roms 탐색(실행 폴더 옆 midi_roms 정션 — 읽기만). */
                int bi = (be == "mt32") ? 1 : (be == "cm32l") ? 2 : 0;
                {
                    std::vector<std::string> pa, na;
                    pa.push_back(smf);
                    size_t s = smf.find_last_of("\\/");
                    na.push_back(s == std::string::npos ? smf : smf.substr(s + 1));
                    khmp::set_list(pa, na);
                }
                khmp::g.synth = bi; khmp::g.begun = false;
                khmp::set_romdir(rom.empty() ? NULL : rom.c_str());
                gau::close_all();   /* K-093c: 제품 진입과 같은 순서(단일 장치) */
                std::string er;
                bool ok = khmp::enter(er);
                unsigned f0 = (unsigned)SDL_AtomicGet(&khmp::g.cb_frames);
                if (ok && khmp::song_count() > 0) { khmp::play_at(0); khmp::cap_start(); }
                for (long t = 0; t < ms; t += 50) { SDL_Delay(50); khmp::poll(SDL_GetTicks()); }
                khmp::cap_stop();
                khmp::set_romdir(NULL);   /* K-093c: 덮개 해제(다음 시험 오염 방지) */
                unsigned f1 = (unsigned)SDL_AtomicGet(&khmp::g.cb_frames);
                double rms = 0.0; int peak = 0;
                bool wok = khmp::cap_wav_write(wav.c_str(), rms, peak);
                gh_log("uikeys: MPLAYCBWAV be=%s %s enter=%d play=%d cbframes=%u(+%u) fed=%lu noteon=%lu caprms=%.1f cappeak=%d wav=%s %s",
                       be.c_str(), ok ? "ok" : "FAIL", ok ? 1 : 0, khmp::g.playing ? 1 : 0, f1, f1 - f0,
                       (unsigned long)khmp::g.fed, (unsigned long)khmp::g.noteon,
                       rms, peak, wav.c_str(), wok ? "WROTE" : "WRITEFAIL");
#ifdef KH_USE_MT32
                if (ok) {
                    const char *nn = kh_midi_no_rom_note();
                    gh_log("uikeys: MPLAYCBWAV be=%s cur=%d want=%d norom=[%s]",
                           be.c_str(), kh_midi_current(), kh_midi_want(), nn ? nn : "");
                }
#endif
                khmp::exit();
#else
                gh_log("uikeys: MPLAYCBWAV skipped (fluid off)");
#endif
                continue; }
            if (tk.compare(0, 11, "mplayprobe:") == 0) {   /* K-088: smf[|rom] — 즉시 먹인 뒤 파트 이름·1초 렌더 피크 */
#ifdef KH_USE_FLUIDSYNTH
                std::string sp = tk.substr(11), smf = sp, rom;
                size_t pp = sp.find('|');
                if (pp != std::string::npos) { smf = sp.substr(0, pp); rom = sp.substr(pp + 1); }
                kh_smf_song sg;
                bool ok = kh_smf_parse_file(smf.c_str(), sg);
                if (ok) {
                    kh_smf_time(sg);
                    kh_midi_set_rate(44100);
                    struct kh_mpu401_begin_arg ba;
                    ba.resolved = 1; ba.sf_name = ""; ba.sf_dir = ""; ba.rate = 44100;
                    int w = 1;
                    int rc = kh_midi_begin_sel(w, &ba, rom.empty() ? NULL : rom.c_str());
                    gh_log("uikeys: MPLAYPROBE begin rc=%d cur=%d ready=%d", rc, kh_midi_current(), kh_midi_ready_sel());
                    long fed = 0;
                    for (size_t i = 0; i < sg.evs.size(); i++)
                        if (kh_midi_data_sel(sg.evs[i].m, (unsigned long)sg.evs[i].n) >= 0) fed++;
                    for (size_t i = 0; i < sg.sxs.size(); i++)
                        kh_midi_data_sel(&sg.sxs[i].blob[0], (unsigned long)sg.sxs[i].blob.size());
                    std::string pn;
                    for (int p = 0; p < 9; p++) {
                        const char *n = kh_midi_part_patch_name(p);
                        if (n && n[0]) { char b[96]; snprintf(b, sizeof b, " P%d:%s", p + 1, n); pn += b; }
                    }
                    static int16_t rb2[44100 * 2];
                    for (int i = 0; i < 44100 * 2; i++) rb2[i] = 0;
                    int rrc = kh_midi_render_add_stereo(rb2, 44100);
                    int peak = 0;
                    for (int i = 0; i < 44100 * 2; i++) { int a = rb2[i] < 0 ? -rb2[i] : rb2[i]; if (a > peak) peak = a; }
                    unsigned long cb = 0, cn = 0;
                    kh_midi_count_sel(&cb, &cn);
                    gh_log("uikeys: MPLAYPROBE fed=%ld parts[%s ] render=%d peak=%d becbytes=%lu becnoteon=%lu",
                           fed, pn.c_str(), rrc, peak, cb, cn);
                    kh_midi_end_sel();
                } else gh_log("uikeys: MPLAYPROBE parse fail %s", sg.err.c_str());
#else
                gh_log("uikeys: MPLAYPROBE skipped (fluid off)");
#endif
                continue; }
            if (tk.compare(0, 9, "mplaylcd:") == 0) {   /* K-089: smf[|rom] — MT-32로 열고 LCD 문구·1초 렌더 피크 */
#ifdef KH_USE_FLUIDSYNTH
                std::string sp = tk.substr(9), smf = sp, rom;
                size_t pp = sp.find('|');
                if (pp != std::string::npos) { smf = sp.substr(0, pp); rom = sp.substr(pp + 1); }
                kh_smf_song sg;
                bool ok = kh_smf_parse_file(smf.c_str(), sg);
                if (ok) {
                    kh_smf_time(sg);
                    kh_midi_set_rate(44100);
                    struct kh_mpu401_begin_arg ba;
                    ba.resolved = 1; ba.sf_name = ""; ba.sf_dir = ""; ba.rate = 44100;
                    int rc = kh_midi_begin_sel(1, &ba, rom.empty() ? NULL : rom.c_str());
                    long fed = 0;
                    for (size_t i = 0; i < sg.evs.size(); i++)
                        if (kh_midi_data_sel(sg.evs[i].m, (unsigned long)sg.evs[i].n) >= 0) fed++;
                    for (size_t i = 0; i < sg.sxs.size(); i++)
                        if (!sg.sxs[i].blob.empty())
                            kh_midi_data_sel(&sg.sxs[i].blob[0], (unsigned long)sg.sxs[i].blob.size());
                    char lcd[24]; lcd[0] = '\0';
                    int lrc = kh_midi_lcd_text(lcd, sizeof lcd);
                    static int16_t rb3[44100 * 2];
                    for (int i = 0; i < 44100 * 2; i++) rb3[i] = 0;
                    int rrc = kh_midi_render_add_stereo(rb3, 44100);
                    int peak = 0;
                    for (int i = 0; i < 44100 * 2; i++) { int a = rb3[i] < 0 ? -rb3[i] : rb3[i]; if (a > peak) peak = a; }
                    gh_log("uikeys: MPLAYLCD begin=%d lcdrc=%d lcd=[%s] fed=%ld render=%d peak=%d", rc, lrc, lcd, fed, rrc, peak);
                    kh_midi_end_sel();
                } else gh_log("uikeys: MPLAYLCD parse fail %s", sg.err.c_str());
#else
                gh_log("uikeys: MPLAYLCD skipped (fluid off)");
#endif
                continue; }
            if (tk.compare(0, 12, "mplaystress:") == 0) {   /* K-088: N — 진입·전환·이탈 반복(오디오 없이) */
                int N = atoi(tk.c_str() + 12);
                if (N < 1) N = 1; if (N > 60) N = 60;
                std::string sdir = gApp.uitest_dir + "\\mplaytmp";
                plat::mkdir(sdir.c_str());
                { std::vector<unsigned char> d; kh_smf_testfile(1, d);
                  FILE *f = fopen((sdir + "\\s.mid").c_str(), "wb");
                  if (f) { fwrite(&d[0], 1, d.size(), f); fclose(f); } }
                std::vector<std::string> pa, na;
                pa.push_back(sdir + "\\s.mid"); na.push_back("s.mid");
                khmp::set_list(pa, na);
                int fail = 0;
                for (int i = 0; i < N; i++) {
                    khmp::switch_synth(i % 3);
                    if (!khmp::play_at(0)) fail++;
                    for (int k = 0; k < 3; k++) { SDL_Delay(30); khmp::poll(SDL_GetTicks()); }
                    khmp::next_song(1);
                    khmp::stop();
                }
                khmp::exit();
                gh_log("uikeys: MPLAYSTRESS iters=%d fail=%d (crash 0 = PASS)", N, fail);
                continue; }
            if (tk == "xbstate") { std::string xs, xr; for (int xi = 0; xi < 8; xi++) if (!U.xb_get(xi).empty()) xs += std::to_string(xi) + ":" + U.xb_get(xi) + "=" + U.pad_val(ui::Ui::PAD_N + xi) + " "; for (int xi = 0; xi < 8; xi++) xr += std::to_string(xi) + ":" + std::to_string(kh_xb[xi].kind) + "/" + std::to_string(kh_xb[xi].code) + " "; gh_log("uikeys: XBSTATE scr=%d sel=%d cnt=%d rows[%s] xb[%s]", (int)U.scr, U.sel, U.xb_cnt(), xs.c_str(), xr.c_str()); continue; }
            if (tk == "hotstate") {
                std::string gp, tb, rw; for (auto & kv : U.gpad) if (kv.first.compare(0, 8, "btn_hot_") == 0) gp += kv.first + "=" + kv.second + " ";
                for (int q = 1; q < FN_N; q++) tb += std::to_string(q) + ":" + std::to_string(kh_hot[q].btn) + (kh_hot[q].sel ? "s" : "") + " ";
                for (int k2 = 0; k2 < ui::Ui::HOT_N; k2++) { const int q = ui::Ui::hot_fn(k2); rw += std::string(ui::Ui::pad_fn_name(q)) + "=" + U.hot_text(U.hot_val(q)) + (U.hot_overlap(q) ? "(OVERLAP)" : "") + " "; }
                gh_log("uikeys: HOTSTATE scr=%d sel=%d cap=%d gpad[%s] table[%s] rows[%s]", (int)U.scr, U.sel, U.hot_cap ? 1 : 0, gp.c_str(), tb.c_str(), rw.c_str()); continue; }   /* t48e 시험 전용: 패드 버튼 화면으로 */
            if (tk.compare(0, 4, "scr:") == 0) { U.scr = (ui::Scr)atoi(tk.c_str() + 4); U.sel = 0; continue; }   /* t50a 시험 전용 (#877): 화면 번호로 직접 이동 - 안 닿던 화면의 도움말 폭 실측용 */
            if (tk == "lang") { std::vector<std::string> ids, why; for (auto & gg : U.games) ids.push_back(gg.id); U.open_lang(ids, why, ui::S_MAIN); continue; }   /* t50a 시험 전용: 언어 화면 */
            if (tk.compare(0, 7, "padkey:") == 0) { U.open_padkey(atoi(tk.c_str() + 7)); continue; }   /* t50a 시험 전용: 패드 키 고르기 화면 */
            if (tk.compare(0, 8, "fontscr:") == 0) { U.open_font(atoi(tk.c_str() + 8), ui::S_CONF); continue; }   /* K-387 시험 전용: 글꼴 화면(mode) */
            if (tk.compare(0, 7, "mkopen:") == 0) { U.mk_open(atoi(tk.c_str() + 7)); U.scr = ui::S_FONT; continue; }   /* K-387 시험 전용: 내 글꼴 가져오기 열기 */
            if (tk == "fileopen") { if (U.cur >= 0) U.eg = U.cur; U.fl_open("disk_a", -1); continue; }   /* K-390 시험 전용: 파일 고르기 열기(fl_roots 채움) */
            if (tk.compare(0, 4, "osk:") == 0) { U.osk_open(atoi(tk.c_str() + 4), "", ui::S_MAIN, false); continue; }   /* t50a 시험 전용: 화면 키보드 (0=이름 · 그 밖=DOS 명령) */
            if (tk.compare(0, 6, "scope:") == 0) { U.scope = atoi(tk.c_str() + 6); if (U.scope == 1 && U.cur >= 0 && U.cur < (int)U.games.size() && !U.has_t[U.cur]) { U.t[U.cur] = U.effective(U.cur); U.has_t[U.cur] = true; } continue; }
            if (tk.compare(0, 8, "stkdump:") == 0) {   /* #619/#620 test only: stick values, global vs effective */
                const int ci = U.cur; const bool ok = ci >= 0 && ci < (int)ui::Ui::MAXG; const ui::Settings ef = U.effective(ci);
                gh_log("uikeys: STKDUMP %s scr=%d sel=%d scope=%d ovm=%x g[%d %d %d %d %d] eff[%d %d %d %d %d]", tk.c_str() + 8, (int)U.scr, U.sel,
                       U.scope, ok ? U.ovm[ci] : 0u, U.g.stk_l, U.g.stk_r, U.g.dz_l, U.g.dz_r, U.g.stk_sp, ef.stk_l, ef.stk_r, ef.dz_l, ef.dz_r, ef.stk_sp); continue; }
            if (tk == "padstate") {
                std::string gp; for (auto & kv : U.gpad) gp += kv.first + "=" + kv.second + " "; std::string wp; if (U.cur >= 0 && U.cur < (int)U.games.size()) { std::map<std::string, std::string> m; prof::get_pad_keys(U.games[U.cur].dir, m); for (auto & kv : m) wp += kv.first + "=" + kv.second + " "; }
                gh_log("uikeys: PADSTATE scr=%d sel=%d scope=%d g.pad=%d eff.pad=%d global[%s] work[%s]", (int)U.scr, U.sel, U.scope, U.g.pad, U.eff().pad, gp.c_str(), wp.c_str());
                if (U.cur >= 0 && U.cur < (int)U.games.size()) { for (int pi = 0; pi < ui::Ui::PAD_N; pi++) { bool fw = false, df = false; std::string v = U.pad_val(pi, &fw, &df); gh_log("uikeys: PADROW %d %s -> %s%s", pi, U.pad_row_name(pi).c_str(), v.c_str(), fw ? " (작품)" : df ? " (기본)" : " (전역)"); } }
                continue; }
            if (tk.compare(0, 8, "delslot:") == 0) {   /* S3 retro-test token */
                std::string r = tk.substr(8); size_t cp = r.find(':'); std::string gid = r.substr(0, cp); int sl = cp == std::string::npos ? 0 : atoi(r.c_str() + cp + 1); int gi = -1;
                for (size_t i = 0; i < U.games.size(); i++) if (U.games[i].id == gid) gi = (int)i;
                if (gi < 0 || sl < 0 || sl > 7) { gh_log("uikeys: DELSLOT bad arg %s", r.c_str()); continue; }
                bool before = plat::exists(gh_slot_n(gi, sl)); gh_delete_slot(gi, sl); gh_log("uikeys: DELSLOT %s slot%02d before=%d after=%d listed_used=%d", gid.c_str(), sl + 1, before ? 1 : 0, plat::exists(gh_slot_n(gi, sl)) ? 1 : 0, U.games[gi].slot[sl].used ? 1 : 0); continue; }
            if (tk.compare(0, 9, "burnwait:") == 0) { SDL_Delay(atoi(tk.c_str() + 9)); continue; }   /* K-367 test-only: 이만큼 기다린다 (GL 스레드는 계속 돈다) */
            if (tk == "burntest") { kh_burn_selftest(); continue; }   /* K-367 test-only */
            if (tk == "followtest") { int fl_ = 0; int ps_ = khd::follow_selftest_counts(&fl_); gh_log("K355 follow selftest pass=%d fail=%d", ps_, fl_); continue; }   /* K-353 test-only */
            if (tk == "k350ext") { static const char * const GOOD[] = { "a.hdi", "B.HDM", "x.d88", "y.cue", "z.iso", "w.bin", "v.xdf", "u.NHD", NULL }; static const char * const BAD[] = { "a.txt", "b.mp3", "noext", "a.hdi.txt", "dir/file", "c.zip", NULL }; int ps_ = 0, fl_ = 0; for (int i_ = 0; GOOD[i_]; i_++) { if (aw::img_ext(GOOD[i_])) ps_++; else fl_++; } for (int i_ = 0; BAD[i_]; i_++) { if (!aw::img_ext(BAD[i_])) ps_++; else fl_++; } gh_log("K350 ext selftest pass=%d fail=%d", ps_, fl_); continue; }   /* K-350 test-only: 확장자 가리기 (aw::img_ext = 매니페스트·자바 게이트와 같은 목록) */
            if (tk == "k368perm") { int fl_ = 0; int ps_ = khd::perm_selftest_counts(&fl_); gh_log("K368 perm selftest pass=%d fail=%d", ps_, fl_); continue; }   /* K-368 test-only */
            if (tk == "k370perm") { int fl_ = 0; int ps_ = khd::perm_gate_outcome_selftest(&fl_); gh_log("K370 permflow selftest pass=%d fail=%d", ps_, fl_); continue; }   /* K-370 test-only */
            if (tk == "k372fontnote") { gh_font_badsize_note("Ys (Disk A).bmp"); continue; }   /* K-372 test-only */
            if (tk == "k375poll") {   /* K-375 test-only: kha_dbedit_poll 그대로 — db/my_games.ini를 갈아쓰고 flag를 세운 뒤 poll → 목록 제목이 바뀌어야 한다 */
                int ps_ = 0, fl_ = 0;
                const std::string dbd_ = gApp.exedir + "\\db"; plat::mkdir(dbd_.c_str());
                const std::string mg_ = dbd_ + "\\my_games.ini";
                std::string sha_, tid_, before_; int tgi_ = -1;
                for (size_t gi_ = 0; gi_ < U.games.size() && tgi_ < 0; gi_++) { if (U.games[gi_].id.empty() || U.games[gi_].fds.empty()) continue; if (U.games[gi_].title.find("ZZZ") != std::string::npos) tgi_ = (int)gi_; }
                if (tgi_ < 0) for (size_t gi_ = 0; gi_ < U.games.size() && tgi_ < 0; gi_++) { if (!U.games[gi_].id.empty() && !U.games[gi_].fds.empty()) tgi_ = (int)gi_; }
                if (tgi_ < 0) { gh_log("K375 poll SKIP no game cur=%d", U.cur); continue; }
                tid_ = U.games[tgi_].id; before_ = U.games[tgi_].title;
                { std::string dir_ = U.imgdir_of(tgi_); std::vector<std::string> fl_, sb_; aw::list_dir(dir_, fl_, &sb_);
                  FILE * f_ = fopen(mg_.c_str(), "wb");
                  for (auto & fn_ : fl_) { if (!aw::img_ext(fn_)) continue; FILE * im_ = plat::fopen_any_rb(aw::join(dir_, fn_)); if (!im_) continue; prof::Sha1 hs_; static uint8_t bb_[65536]; size_t nn_;   /* K-375: 스택 배열은 uitest 프레임+갱신 사슬에서 오버플로 — static 으로 둔다 */ while ((nn_ = fread(bb_, 1, sizeof bb_, im_)) > 0) hs_.add(bb_, nn_); fclose(im_); std::string s_ = hs_.hex(); if (s_.size() == 40) { if (!sha_.empty()) sha_ += ","; sha_ += s_; if (f_) fprintf(f_, "[game:x_%s]\ntitle=PollChangedTitle\nmedia_img=%s\n", s_.substr(0, 12).c_str(), s_.c_str()); } }
                  if (f_) fclose(f_); }
                if (sha_.empty()) { gh_log("K375 poll SKIP no sha id=%s", tid_.c_str()); continue; }
                auto title_now_ = [&]() { for (auto & g_ : U.games) if (g_.id == tid_) return g_.title; return std::string(); };
                { FILE * f_ = fopen((gApp.exedir + "\\dbedit_saved.flag").c_str(), "wb"); if (f_) { fputc('1', f_); fclose(f_); } }
                unsigned long long t0_ = SDL_GetTicks();
                kha_dbedit_poll();
                unsigned long long dt_ = SDL_GetTicks() - t0_;
                std::string now_ = title_now_();
                if (now_ == "PollChangedTitle") ps_++; else { fl_++; gh_log("K375 poll FAIL title='%s' want PollChangedTitle (ms=%llu)", now_.c_str(), dt_); }
                gh_log("K375 poll selftest pass=%d fail=%d refresh_ms=%llu", ps_, fl_, dt_);
                { FILE * rf_ = fopen((gApp.uitest_dir + "\\k375poll.txt").c_str(), "wb"); if (rf_) { fprintf(rf_, "pass=%d fail=%d refresh_ms=%llu before=%s title=%s id=%s sha=%s games=%d\n", ps_, fl_, dt_, before_.c_str(), now_.c_str(), tid_.c_str(), sha_.c_str(), (int)U.games.size()); fclose(rf_); } }
                continue; }
            if (tk == "k384yn0" || tk == "k384yn1") { U.indiv_yn_open(ui::S_SCREEN, tk == "k384yn1"); continue; }   /* K-384 test-only: 개별 초기화 확인창 */
            if (tk == "k384reset") {   /* K-384 test-only: 화면 설정 진입 백업 → 개별 초기화(yn_do 그대로) → B(취소) 복원 흉내(screen.h·conf_restore와 같은 줄) */
                int gi_ = 0; for (size_t i_ = 0; i_ < U.games.size() && gi_ == 0; i_++) if (U.games[i_].dir.find("testgame-2") != std::string::npos) gi_ = (int)i_; if (gi_ == 0) for (size_t i_ = 0; i_ < U.games.size(); i_++) if (U.games[i_].dir.find("testgame") != std::string::npos) { gi_ = (int)i_; break; } U.cur = gi_; U.scope = 1;
                U.enter_screen_cfg(); U.enter_conf_cfg();
                U.yn_act = ui::Ui::YN_INDIVRESET; U.yn_ret = ui::S_SCREEN;
                ui::Act a_ = U.yn_do();
                if (U.backup_has) { U.eff() = U.backup; if (U.bk_cur >= 0 && U.bk_cur < ui::Ui::MAXG) { U.ov_set(U.bk_cur, U.bk_ovm); U.sync_t(U.bk_cur); } U.backup_has = false; }
                U.conf_restore();
                gh_log("K384RESET ov=%llu eff_ratio=%d g_ratio=%d msg=%s", (unsigned long long)U.ovm[gi_], U.effective(gi_).ratio, U.g.ratio, U.msg.c_str());
                continue; }
            if (tk == "k387rent") {   /* K-387 시험 전용: 옛 실행 선택(rent)을 잡고 초기화 → 정보 칸 실행 줄이 새 기본값으로 바뀌는지 */
                int gi_ = 0; for (size_t i_ = 0; i_ < U.games.size() && gi_ == 0; i_++) if (U.games[i_].dir.find("testgame-2") != std::string::npos) gi_ = (int)i_; if (gi_ == 0) for (size_t i_ = 0; i_ < U.games.size(); i_++) if (U.games[i_].dir.find("testgame") != std::string::npos) { gi_ = (int)i_; break; }
                if ((int)U.rent.size() <= gi_) U.rent.resize(gi_ + 1, -1);
                int ei0 = U.row_ent(gi_); if (ei0 >= 0) U.rent[gi_] = ei0;
                const std::string before_ = ei0 >= 0 ? U.games[gi_].ents[ei0].label : std::string("-");
                U.cur = gi_; U.scope = 1; U.yn_act = ui::Ui::YN_INDIVRESET; U.yn_ret = ui::S_SCREEN;
                ui::Act a_ = U.yn_do(); (void)a_;
                int ei1 = U.row_ent(gi_); const std::string after_ = ei1 >= 0 ? U.games[gi_].ents[ei1].label : std::string("-");
                gh_log("K387RENT before=%s after=%s rent=%d msg=%s", before_.c_str(), after_.c_str(), gi_ < (int)U.rent.size() ? U.rent[gi_] : -99, U.msg.c_str());
                continue; }
            if (tk == "k384check") {   /* K-384 test-only: 다시 켠 뒤 상태 출력 */
                int gi_ = 0; for (size_t i_ = 0; i_ < U.games.size() && gi_ == 0; i_++) if (U.games[i_].dir.find("testgame-2") != std::string::npos) gi_ = (int)i_; if (gi_ == 0) for (size_t i_ = 0; i_ < U.games.size(); i_++) if (U.games[i_].dir.find("testgame") != std::string::npos) { gi_ = (int)i_; break; } prof::Ini ui_;
                prof::ini_load(U.games[gi_].dir + "/user.ini", ui_);
                gh_log("K384CHECK ov=%llu lang=%s title_user=%s eff_ratio=%d", (unsigned long long)U.ovm[gi_], prof::ini_get(ui_, "game", "game_lang").c_str(), prof::ini_get(ui_, "game", "title_user").c_str(), U.effective(gi_).ratio);
                continue; }
            if (tk == "k372permseq") {   /* K-372 test-only: kha_lib_init 차례 흉내 — 권한 없이 켬(폴백) → 권한 생김 → 다시 판정. KH_TEST_ANDROID=1 필요 */
                int ps_ = 0, fl_ = 0;
                const std::string ddini_ = gApp.exedir + "\\android.ini";   /* kha_cfgpath와 같은 파일 */
                std::string dd_saved_; { FILE * f_ = fopen(ddini_.c_str(), "rb"); if (f_) { char b_[2048]; size_t n_ = fread(b_, 1, sizeof b_ - 1, f_); b_[n_] = 0; fclose(f_); dd_saved_ = b_; } }
                auto seq_ = [&](bool perm_after, bool datadir_missing, const std::string & want) {
                    khd::set_session_root(std::string());
                    khd::set_session_root(gApp.exedir);   /* 켤 때 폴백이 걸린 상태 흉내 (권한 없이 켬) */
                    bool pok = perm_after;
                    std::string rr_ = khd::read_datadir_ini(gApp.exedir); if (rr_.empty()) rr_ = khd::default_root();
                    bool cleared = khd::perm_session_clear(pok, khd::session_root(), gApp.exedir, rr_, datadir_missing);
                    if (cleared) khd::set_session_root(std::string());
                    std::string gf;
                    std::string r0 = khd::root_for(gApp.exedir);   /* 실제 길: session이 이기면 앱 폴더가 root가 된다 */
                    khd::follow_gamefolder(gf, r0, pok, khd::ujoin(gApp.exedir, "games"), true);
                    if (gf == want) ps_++; else { fl_++; gh_log("K372 permseq FAIL gf=%s want=%s perm=%d missing=%d", gf.c_str(), want.c_str(), perm_after ? 1 : 0, datadir_missing ? 1 : 0); }
                };
                { FILE * f_ = fopen(ddini_.c_str(), "wb"); if (f_) fclose(f_); std::remove(ddini_.c_str()); }
                khd::reset();
                seq_(true, false, khd::ujoin(khd::default_root(), "games"));   /* 권한 받음 → 자료 폴더 games */
                seq_(false, false, "");                                        /* 취소 → 정해지지 않음 */
                { FILE * f_ = fopen(ddini_.c_str(), "wb"); if (f_) { fprintf(f_, "datadir=/nonexistent_372\n"); fclose(f_); } khd::reset();   /* 자료 폴더가 없어진 경우 */
                  seq_(true, true, khd::ujoin(gApp.exedir, "games")); }
                { FILE * f_ = fopen(ddini_.c_str(), "wb"); if (f_) { fprintf(f_, "datadir=%s\n", gApp.exedir.c_str()); fclose(f_); } khd::reset();   /* 사용자가 앱 속을 고른 경우 */
                  seq_(true, false, khd::ujoin(gApp.exedir, "games")); }
                { FILE * f_ = fopen(ddini_.c_str(), "wb"); if (f_) { if (!dd_saved_.empty()) fwrite(dd_saved_.data(), 1, dd_saved_.size(), f_); fclose(f_); } }
                khd::reset(); khd::set_session_root(std::string());
                gh_log("K372 permseq selftest pass=%d fail=%d", ps_, fl_);
                continue; }
            if (tk == "k368permoff") { khd::set_user_writable(false); gh_log("K368 permoff forced (android_branch=%d writable=%d)", khd::android_branch() ? 1 : 0, khd::user_writable_flag() ? 1 : 0); continue; }   /* K-368 test-only: 권한 없음 흉내 (KH_TEST_ANDROID=1 과 함께) */
            if (tk == "k368nogame") { U.cur = -1; U.pick = 0; gh_log("K368 nogame forced cur=%d", U.cur); continue; }   /* K-368 test-only: 선택 작품 없음 상태 */
            if (tk == "k368pump") { int ps_ = 0, fl_ = 0;   /* K-368 test-only: 꺼진 아래 화면을 터치가 깨우고 큐가 비는지 */
                kh_burn_init(SDL_GetTicks()); g_burn.lower_off = true;
#if defined(__ANDROID__)
                { std::lock_guard<std::mutex> lk(kd::g_mx); kd::g_q.push_back(kd::Touch{ 0, 77, 100.0f, 100.0f, 800, 600 }); }
                khd_pump();
                if (!g_burn.lower_off) ps_++; else fl_++;
                { std::lock_guard<std::mutex> lk(kd::g_mx); if (kd::g_q.empty()) ps_++; else fl_++; }
                khd_pump(); if (!g_burn.lower_off) ps_++; else fl_++;
#else
                kh_burn_lower_activity(KB_LOWER_TOUCH, SDL_GetTicks());   /* 윈도 빌드는 pump 본체가 스텁 — 깨우기 판정 자체만 본다 */
                if (!g_burn.lower_off) ps_++; else fl_++;
                khd_pump(); if (!g_burn.lower_off) ps_++; else fl_++;
                gh_log("K368 pump selftest (win stub) pass=%d fail=%d", ps_, fl_); continue;
#endif
                gh_log("K368 pump selftest pass=%d fail=%d", ps_, fl_); continue; }
            if (tk == "k368bad") { int ps_ = 0, fl_ = 0; std::string fo_;   /* K-368 test-only: 못 여는 파일은 kind 0 (게임으로 안 감) */
                { FILE * tf_ = fopen((gApp.uitest_dir + "\\k368badtest.hdi").c_str(), "wb"); if (tf_) fclose(tf_); }
                auto tryk_ = [&](const std::string & raw, int want) { std::string o_; int k_ = gh_fe_resolve(raw, o_); if (k_ == want) ps_++; else { fl_++; gh_log("K368 badcase raw='%s' kind=%d want=%d", raw.c_str(), k_, want); } };
                tryk_("/nonexistent_368/foo.txt", 0);
                tryk_("/nonexistent_368/foo.hdi", 0);
                tryk_(gApp.uitest_dir + "\\k368badtest.hdi", 2);
                tryk_(gApp.uitest_dir, 3);
                gh_log("K368 badfile selftest pass=%d fail=%d", ps_, fl_); continue; }
            if (tk.compare(0, 7, "glshot:") == 0) { gh_shot_to(gApp.uitest_dir + "\\" + tk.substr(7) + ".png"); continue; }   /* K-367 test-only: GL 화면 그대로 */
            if (tk.compare(0, 6, "glsim:") == 0) {   /* K-367 test-only: GL 스레드 합성 흉내 (gl_rect·gl_ovrect·어둡기 판정 그대로, 800x600 창) */
                kh_burn_upper_eval(SDL_GetTicks());
                const int W = 800, Hh = 600; std::vector<uint32_t> winv((size_t)W * Hh, 0xFF000000u);
                ov::Canvas wc = { winv.data(), W, Hh };   /* buf = 마지막으로 그린 UI 그림 (shot: 뒤에 오면 그 그림) */
                int px, py, pw, ph; gl_rect(W, Hh, 640, 400, FIT_1610, px, py, pw, ph);
                const int bm_ = gl_bezel_m(W, Hh); int ux, uy, urw, urh; gl_rect_raw(W - 2 * bm_, Hh - 2 * bm_, 640, 400, FIT_1610, ux, uy, urw, urh); ux += bm_; uy += bm_;
                ov::blit_scaled(wc, buf, 640, 400, px, py, pw, ph);
                const bool dim_ = g_burn.upper_dim;
                if (dim_) for (size_t i_ = 0; i_ < winv.size(); i_++) { uint32_t v_ = winv[i_]; uint32_t r_ = ((v_ >> 16) & 255) / 5, g_ = ((v_ >> 8) & 255) / 5, b_ = (v_ & 255) / 5; winv[i_] = 0xFF000000u | (r_ << 16) | (g_ << 8) | b_; }
                gh_log("GLSIM %s shift x=%d y=%d rect=%d,%d %dx%d dim=%d", tk.c_str(), px - ux, py - uy, px, py, pw, ph, dim_ ? 1 : 0);
                char pp[700]; snprintf(pp, sizeof pp, "%s\\%s.png", gApp.uitest_dir.c_str(), tk.substr(6).c_str()); gh_png(pp, winv.data(), W, Hh); continue;
            }
            if (tk.compare(0, 11, "resetdisks:") == 0) { std::string gid = tk.substr(11); int nn = gh_reset_disks(gid); gh_log("uikeys: RESETDISKS %s deleted=%d", gid.c_str(), nn); continue; }   /* S3 retro-test token */
            if (tk.compare(0, 10, "spawntest:") == 0) { gh_spawn_test(tk.substr(10), "", 4); continue; }   /* S3 retro-test token */
            if (tk.compare(0, 6, "guard:") == 0) { gApp.note.clear(); gApp.note_until = 0; bool gok = gh_disk_guard(tk.substr(6)); gh_log("uikeys: GUARD id=%s ok=%d note='%s'", tk.substr(6).c_str(), gok ? 1 : 0, gApp.note.c_str()); continue; }   /* #451 test-only: disk preflight result */
            if (tk == "k113test") {   /* K-113: 헤드리스 재현 — 같은 물리 버튼이 항상 같은 UK 로 가는지 (kh_western 0/1), 이름→retro 판정 헬퍼 검증 */
                const bool sw_ = kh_western;
                gh_log("uikeys: K113T retro_helper null=%d xbox=%d ps=%d odin=%d", k113_retro_of(NULL), k113_retro_of("Xbox 360 Controller"), k113_retro_of("DUALSHOCK 4"), k113_retro_of("Odin Controller"));
                for (int w = 0; w < 2; w++) { kh_western = (w == 1);
                        SDL_Event e; SDL_zero(e);
                        e.type = SDL_CONTROLLERBUTTONDOWN; e.cbutton.which = 0; e.cbutton.state = SDL_PRESSED;
                        e.cbutton.button = SDL_CONTROLLER_BUTTON_A; ui::UKey ka = gh_ev2uk(e, NULL);
                        e.cbutton.button = SDL_CONTROLLER_BUTTON_B; ui::UKey kb = gh_ev2uk(e, NULL);
                        e.cbutton.button = SDL_CONTROLLER_BUTTON_DPAD_UP; ui::UKey kd = gh_ev2uk(e, NULL);
                        SDL_Event k; SDL_zero(k); k.type = SDL_KEYDOWN; k.key.windowID = 0; k.key.state = SDL_PRESSED;
                        k.key.keysym.sym = SDLK_RETURN; ui::UKey kr = gh_ev2uk(k, NULL);
                        k.key.keysym.sym = SDLK_ESCAPE; ui::UKey ke = gh_ev2uk(k, NULL);
                        k.key.keysym.sym = SDLK_UP; ui::UKey ku = gh_ev2uk(k, NULL);
                        k.key.windowID = 7777; k.key.keysym.sym = SDLK_RETURN; ui::UKey kt = gh_ev2uk(k, NULL);
                        SDL_Event m; SDL_zero(m); m.type = SDL_MOUSEBUTTONDOWN; m.button.button = SDL_BUTTON_LEFT; m.button.state = SDL_PRESSED; ui::UKey km = gh_ev2uk(m, NULL);
                        gh_log("uikeys: K113T west=%d btnA->%s btnB->%s dpadU->%s keyRet->%s keyEsc->%s keyUp->%s touchRet->%s mouseL->%s", w, k113_ukname(ka), k113_ukname(kb), k113_ukname(kd), k113_ukname(kr), k113_ukname(ke), k113_ukname(ku), k113_ukname(kt), k113_ukname(km));
                    }
                kh_western = sw_; g_rep_k = ui::UK_NONE; continue; }
            if (tk == "k113cap") { k113_in_n = 1999; SDL_Event e; SDL_zero(e); e.type = SDL_KEYDOWN; e.key.windowID = 0; e.key.state = SDL_PRESSED; e.key.keysym.sym = SDLK_RETURN; gh_ev2uk(e, NULL); gh_ev2uk(e, NULL); gh_ev2uk(e, NULL); gh_log("uikeys: K113CAP n=%u warned=%d", k113_in_n, k113_in_warned ? 1 : 0); continue; }   /* K-113: 상한(2000줄) 동작 확인 */
            int rep = 1; size_t st = tk.find('*'); if (st != std::string::npos) { rep = atoi(tk.c_str() + st + 1); tk = tk.substr(0, st); }
            auto it = KM.find(tk); if (it == KM.end()) { gh_log("uikeys: 알 수 없는 토큰 %s", tk.c_str()); continue; }
            for (int i = 0; i < rep; i++) { ui::Act a = U.key(it->second); if (a.t != ui::A_NONE) { nact++; gh_log("uikeys: act=%d game=%d arg=%d entry=%s", (int)a.t, a.game, a.arg, a.entry.c_str()); if (a.t == ui::A_ADD) gh_add_action(a.arg); if (a.t == ui::A_SETLANG) gh_setlang(a.game, a.arg); if (a.t == ui::A_SETTITLE) gh_settitle(a.game, a.entry); if (a.t == ui::A_TIDY) gh_tidy_do(a.arg, a.slot); } }   /* t44c: A_SETLANG 는 호스트 처리기를 그대로 실행 */   /* K-187: A_ADD(목록 갱신 등)도 메뉴 루프와 같이 실행 */
        }
        gh_log("uikeys: done acts=%d shots=%d", nact, n); return;
    }
    boot("boot1", 1, false); boot("boot3", 3, false); boot("boot5", 4, true);
    if (U.games.size() >= 3) {   /* 캡처용 표본 정보(시험 전용 값) */
        ui::UiGame & k = U.games[2]; k.company = "컴파일"; k.year = "표본"; k.genre = "RPG"; k.patch = "한글 패치"; k.disknote = "FD 2장 + 오프닝"; k.devices = "86 보드 · 마우스 선택"; k.play_s = 5 * 3600 + 20 * 60; k.has_demo = true;
        k.fds = { "환세희담 시스템 디스크", "환세희담 데이터 디스크", "환세희담 오프닝 디스크" }; k.cur_fd[0] = k.fds[0]; k.cur_fd[1] = k.fds[1]; k.ov["shader"] = "1"; k.ov["boost"] = "3";
    }
    auto shotg = [&](const char * nm) { ov::sample_picture(c, 0, 0, 640, 400); shot(nm); };
    shot("main"); U.mainsel = 0; U.key(ui::UK_OK); shot("start"); U.key(ui::UK_CANCEL);
    U.mainsel = 1; U.key(ui::UK_OK); shot("pick"); U.key(ui::UK_DOWN); U.key(ui::UK_OK); shot("main_after_pick"); U.cur = U.pick = 2; gApp.cur_game = 2;
    U.scr_from = ui::S_MAIN; U.enter_screen_cfg(); U.go(ui::S_SCREEN, 0); shot("screen_sharp"); U.key(ui::UK_DOWN); U.key(ui::UK_DOWN); U.key(ui::UK_RIGHT); shot("screen_crt"); U.key(ui::UK_DOWN); U.key(ui::UK_RIGHT); shot("screen_crt_curve"); U.key(ui::UK_CANCEL);
    U.mainsel = ui::Ui::mi(ui::S_SET); U.key(ui::UK_OK); U.conf_grp = 0; U.go(ui::S_CONF, 0); U.key(ui::UK_DOWN); U.key(ui::UK_LEFT); shot("conf"); for (int i = 0; i < 7; i++) U.key(ui::UK_DOWN); shot("conf_bosd"); U.key(ui::UK_OK);
    U.mainsel = 0; U.key(ui::UK_OK); U.startsel = 3; U.key(ui::UK_OK); shot("save"); U.key(ui::UK_CANCEL); U.key(ui::UK_CANCEL);   /* #1478: 세이브 관리 = 시작 팝업 4번째 줄 */
    U.back = ui::S_MAIN; U.go(ui::S_EXTRA, 0); shot("extra");   /* #1478: 이 작품 = 작품 선택 맨 아래 줄 */ U.sel = ui::Ui::extra_row(4); U.key(ui::UK_OK); shot("about"); U.key(ui::UK_CANCEL); U.sel = ui::Ui::extra_row(3); U.key(ui::UK_OK); shot("help"); U.key(ui::UK_CANCEL); U.key(ui::UK_CANCEL);
    U.mainsel = ui::Ui::mi(ui::S_QUIT); U.key(ui::UK_OK); shot("quit"); U.key(ui::UK_CANCEL);
    U.in_game = true; U.scr = ui::S_GAME; U.sel = 1; shotg("ingame"); U.scr = ui::S_KEYS; U.sel = 0; shotg("keys");
    U.scr = ui::S_SWAP; U.swapdrv = 0; shotg("swap"); U.scr = ui::S_SWAPI; U.swapsel = 2; shotg("swap_pick"); U.scr = ui::S_QUIT; U.quitsel = 0; shotg("ingame_quit");
    /* t52f (#132): 동작 환경 설정의 새 행 「오버레이 버튼 표시」 */
    { U.in_game = false; U.scr = ui::S_MAIN; U.scope = 0; U.mainsel = ui::Ui::mi(ui::S_SET); U.key(ui::UK_OK); U.conf_grp = 0; U.go(ui::S_CONF, 0); U.sel = 10; int o0 = U.g.ovbtn; U.key(ui::UK_LEFT); int o1 = U.g.ovbtn; shotg("conf_ovbtn_off"); U.key(ui::UK_RIGHT); int o2 = U.g.ovbtn; U.sel = 12; shotg("conf_row_jpfont"); ui::Act ra = U.key(ui::UK_CANCEL); int o3 = U.g.ovbtn; gh_log("T52F conf ovbtn start=%d left=%d right=%d after_cancel=%d rows=%d -> %s", o0, o1, o2, o3, 13, (o0 == 1 && o1 == 0 && o2 == 1 && o3 == 1) ? "PASS" : "FAIL"); (void)ra; U.scr = ui::S_MAIN; U.in_game = false; }
    /* t52g (#133): UI 언어 3종 — 언어마다 주요 화면을 찍고, 설정의 언어 행(←→ 순환)·문구 칸 즉시 교체·settings 저장/읽기를 검사 */
    { static const char * const lnm[3] = { "ko", "en", "ja" }; static const char * const want[3] = { "게임 시작", "Start game", "ゲーム スタート" };
      U.in_game = false; U.scope = 0; U.lang = 0; U.lang_chg = false; phr_set_lang(0); int bad = 0; char nm[48];
      for (int L = 0; L < 3; L++) {
          const char * g0 = phr_("게임 시작"); if (strcmp(g0, want[L]) != 0) { bad++; gh_log("T52G lang %d 게임 시작='%s' want='%s' FAIL", L, g0, want[L]); }
          U.scr = ui::S_MAIN; U.mainsel = 0; snprintf(nm, sizeof nm, "t52g_main_%s", lnm[L]); shotg(nm); gh_log("T52H 글꼴 lang=%d 사용자BMP=%d 동봉FONTX2=%d 일본어켜짐=%d", L, (int)(ov::g_jp_bmpd != NULL), (int)ov::g_jp_fx.ok, (int)ov::g_jp_on);   /* t52h */
          U.scr = ui::S_CONF; U.sel = 13; snprintf(nm, sizeof nm, "t52g_conf_%s", lnm[L]); shotg(nm);
          U.scr = ui::S_SCREEN; U.sel = 0; snprintf(nm, sizeof nm, "t52g_screen_%s", lnm[L]); shotg(nm);
          U.scr = ui::S_SAVE; U.sel = 0; snprintf(nm, sizeof nm, "t52g_save_%s", lnm[L]); shotg(nm);
          U.scr = ui::S_EXTRA; U.sel = 0; snprintf(nm, sizeof nm, "t52g_extra_%s", lnm[L]); shotg(nm);
          U.scr = ui::S_ADD; U.sel = 0; snprintf(nm, sizeof nm, "t52g_add_%s", lnm[L]); shotg(nm);
          U.scr = ui::S_PICK; U.sel = 0; snprintf(nm, sizeof nm, "t52g_pick_%s", lnm[L]); shotg(nm);
          U.scr = ui::S_CONF; U.sel = 13; int l0 = U.lang; U.key(ui::UK_RIGHT); if (U.lang != (l0 + 1) % 3) { bad++; gh_log("T52G 언어 행 → 키: lang %d -> %d FAIL", l0, U.lang); }
      }
      bool flag_ok = U.lang_chg; U.lang_chg = false;
      std::string ip = gApp.uitest_dir + "\\settings_t52g.ini"; U.lang = 2; ui::settings_save(U, ip); ui::Ui B; B.games = U.games; ui::settings_load(B, ip); bool rt = B.lang == 2;
      U.lang = 0; phr_set_lang(0);
      gh_log("T52G lang cycle bad=%d flag=%d roundtrip=%d (phrases ko=%d) -> %s", bad, (int)flag_ok, (int)rt, phr_loaded_count, (bad == 0 && flag_ok && rt) ? "PASS" : "FAIL"); }
    /* t52e (#131): 확인창 3종 + 동작 환경 설정 × 복원 검사 */
    if (U.games.size() >= 3) { U.cur = U.pick = 2; gApp.cur_game = 2; } for (auto & gg0 : U.games) { gg0.slot[0].used = true; gg0.slot[0].stamp = "2026-11-02 07:00"; gg0.lastslot = 0; }
    U.in_game = true; U.scr = ui::S_GAME; U.sel = 8; U.key(ui::UK_OK); shotg("yn_mainmenu"); U.key(ui::UK_CANCEL); gh_log("T52E yn_mainmenu back scr=%d (S_GAME=%d)", (int)U.scr, (int)ui::S_GAME);   /* K-060b #15: GAME 행 +1 (치트 7→8) */
    U.in_game = false; U.scr = ui::S_SAVE; U.slotsel = 0; gh_log("T52E delslot pre cur=%d used=%d", U.cur, U.game() ? (int)U.game()->slot[0].used : -1); U.key(ui::UK_TRI); gh_log("T52E delslot after TRI scr=%d (S_YN=%d)", (int)U.scr, (int)ui::S_YN); shotg("yn_delslot"); U.key(ui::UK_CANCEL); gh_log("T52E yn_delslot back scr=%d (S_SAVE=%d)", (int)U.scr, (int)ui::S_SAVE);
    U.scr = ui::S_EXTRA; U.sel = ui::Ui::extra_row(6); U.key(ui::UK_OK); shotg("yn_diskreset"); U.key(ui::UK_CANCEL); gh_log("T52E yn_diskreset back scr=%d (S_EXTRA=%d)", (int)U.scr, (int)ui::S_EXTRA);
    { U.scr = ui::S_MAIN; U.scope = 0; U.mainsel = ui::Ui::mi(ui::S_SET); U.key(ui::UK_OK); U.conf_grp = 0; U.go(ui::S_CONF, 0); U.key(ui::UK_DOWN); int b0 = U.g.bgm; U.key(b0 < 8 ? ui::UK_RIGHT : ui::UK_LEFT); int b1 = U.g.bgm; ui::Act ra = U.key(ui::UK_CANCEL); int b2 = U.g.bgm; gh_log("T52E conf_restore before=%d changed=%d after=%d act=%d -> %s", b0, b1, b2, (int)ra.t, (b0 != b1 && b0 == b2) ? "PASS" : "FAIL"); U.scr = ui::S_MAIN; U.in_game = false; }
    U.in_game = false; U.scr = ui::S_MAIN;
    { /* r017 화면: 회색 목록 · 판정 · 작품 추가 · 창 배율 · 배속 중 소리 */
        if (U.games.size() >= 4) {
            ui::UiGame & a = U.games[1]; a.grade = 'A'; a.jshort = "확인됨 (DB 일치)"; a.judge = "원판과 같은 파일 - " + a.title + " (DB 일치)"; a.metasrc = "DB"; a.company = "컴파일"; a.year = "1995";
            ui::UiGame & b = U.games[3]; b.grade = 'C'; b.block = "마우스 필수 (아직 미지원)"; b.jshort = "후보 · 동급생2"; b.orig = "동급생2"; b.judge = "원판 후보 동급생2 [HD] (확실하지 않음) - 크기 1/1 · 제목 유사 60%"; b.metasrc = "롬셋 폴더"; b.autoreg = true; b.company = "엘프";
            ui::UiGame L = U.games[1]; L.id = "daimado95"; L.title = "대마도전략물어'95 (디스크 스테이션 Vol.8)"; L.grade = 'B'; L.jshort = "추정 (원판 대마도전략물어'95의 변형)"; L.orig = "대마도전략물어'95"; L.autoreg = true;
            L.judge = "원판 대마도전략물어'95 [FD]의 변형(패치판 추정) - 디스크 구성 일치, 크기 다름"; L.metasrc = "TOSEC+롬셋 폴더"; L.company = "디스크 스테이션 편집부 (긴 제작사 이름 시험)"; L.year = "1995"; L.block.clear(); L.thmb.clear();
            ui::UiGame N = U.games[1]; N.id = "nadia"; N.title = "후지의 바다의 나디아"; N.grade = 'A'; N.jshort = "확인됨 (DB 일치)"; N.judge = "원판과 같은 파일 - 후지의 바다의 나디아 [FD] (DB 일치)"; N.metasrc = "롬셋 폴더"; N.company = "Gainax"; N.year = "1991"; N.block = "CD 작품 (CD 미지원)"; N.autoreg = true; N.thmb.clear();
            ui::UiGame D2 = U.games[1]; D2.id = "direct"; D2.title = "환세풍광전"; D2.grade = 'A'; D2.jshort = "직접 지정 · DB 일치"; D2.judge = "game.ini 로 직접 지정 - 파일은 DB의 '환세풍광전' 과 일치"; D2.metasrc.clear(); D2.company.clear(); D2.year.clear(); D2.autoreg = false; D2.block.clear(); D2.thmb.clear();
            U.games.push_back(L); U.games.push_back(N); U.games.push_back(D2);
        }
        U.wmax = 3; U.wmult = 2; U.in_game = false; U.scr = ui::S_PICK; U.pick = 1; shot("r18_pick_judged");
        if (U.games.size() >= 7) {
            U.pick = (int)U.games.size() - 3; U.ts_ms = 0; shot("r18_pick_longtitle_t0"); U.ts_ms = 1000; shot("r18_pick_longtitle_marq_a"); U.ts_ms = 4000; shot("r18_pick_longtitle_marq_b"); U.ts_ms = 0;
            U.pick = (int)U.games.size() - 2; shot("r18_pick_nadia_greybar"); U.pick = (int)U.games.size() - 1; shot("r18_pick_direct_dbmatch"); U.pick = 3; shot("r18_pick_blocked_grey");
            {   /* r019: 마르키 여백 · 차단작(제목 흰색 · 사유만 주황) · 함께 있는 이미지 */
                int lt = (int)U.games.size() - 3; U.pick = lt; U.ts_ms = 2500; shot("r19_pick_longtitle_marq_c"); U.ts_ms = 6000; shot("r19_pick_longtitle_marq_d"); U.ts_ms = 0;
                ui::UiGame P = U.games[1]; P.id = "nadia_h"; P.title = "신비한 바다의 나디아 파란물의 비밀"; P.block.clear(); P.company = "Gainax"; P.year = "1991"; P.metasrc = "DB+롬셋 폴더"; P.autoreg = true;
                P.more = "나디아 Disk A (FD 1장) | 나디아 Option Disk (FD 1장)"; P.disknote = "HDD  함께 있는 이미지: 나디아 Disk A (FD 1장) / 나디아 Option Disk (FD 1장)";
                U.games.push_back(P); U.pick = (int)U.games.size() - 1; shot("r19_pick_companions");
                U.games.back().block = "마우스 필수 (아직 미지원)"; shot("r19_pick_blocked_white_title"); U.games.pop_back();
            }
        }
        U.pick = (int)U.games.size(); shot("r18_pick_add_row");
        U.key(ui::UK_OK); U.add_log = { "폴더 추가: 추가 2 · 이미 있음 1 · 건너뜀 0 (실행 불가 1)", "+ 동급생2  B 변형 추정 · 동급생2 등록함", "+ 샘플 CD 작품  - 등록함 (실행 불가: CD 작품 (CD 미지원))", "이미 있음은 목록에 표시하지 않습니다." }; U.gamefolder = "D:\\PC98\\게임 폴더"; U.sel = 2; shot("r17_add_dialog");
        U.key(ui::UK_CANCEL);
        U.scr = ui::S_SCREEN; U.sel = 6; U.wmult = 2; U.wmax = 3; shot("r17_screen_x2_of_3_grey45");
        ui::Act a1 = U.key(ui::UK_RIGHT); bool okR = a1.t == ui::A_WINMULT && a1.arg == 3 && U.wmult == 3; shot("r17_screen_x3");
        ui::Act a2 = U.key(ui::UK_RIGHT); bool okR2 = a2.t == ui::A_NONE && U.wmult == 3;
        U.wmult = 0; U.winw = 1000; U.winh = 700; shot("r17_screen_custom");
        int up = U.wm_next(1), dn = U.wm_next(-1);
        U.scr = ui::S_CONF; U.sel = 7; U.in_game = false; shot("r17_conf_boost_sound");
        U.scr = ui::S_MAIN; U.sel = 0;
        gh_log("UITEST wm_next: x3->right %s, x3->right-again(no x4: grey) %s, custom1000x700 -> up=x%d down=x%d %s", okR ? "OK" : "FAIL", okR2 ? "OK" : "FAIL", up, dn, (up == 2 && dn == 1) ? "OK" : "FAIL");
        /* 창 크기 이벤트 판정(순수): 우리가 정한 크기가 되돌아오면 무시 · 전체화면/최대화는 무시 · 그 외는 사용자가 끈 것 */
        Uint32 W = 0; unsigned now = 10000, until = 11500;
        bool u1 = gh_win_userresize(1280, 960, W, 1280, 960, now, until) == false, u2 = gh_win_userresize(1000, 700, W, 1280, 960, now, until) == true,
             u3 = gh_win_userresize(1000, 700, SDL_WINDOW_MAXIMIZED, 0, 0, now, until) == false, u4 = gh_win_userresize(1280, 960, W, 1280, 960, now + 2000, until) == true,
             u5 = gh_win_userresize(100, 80, W, 0, 0, now, until) == false, u6 = gh_win_userresize(1000, 700, SDL_WINDOW_FULLSCREEN_DESKTOP, 0, 0, now, until) == false;
        gh_log("UITEST userresize: ours-ignored %s, drag %s, maximized-ignored %s, after-expect-window %s, tiny-ignored %s, fullscreen-ignored %s", u1 ? "OK" : "FAIL", u2 ? "OK" : "FAIL", u3 ? "OK" : "FAIL", u4 ? "OK" : "FAIL", u5 ? "OK" : "FAIL", u6 ? "OK" : "FAIL");
        /* 설정 왕복(창 배율·사용자 지정·게임 폴더·배속 소리) */
        ui::Ui A2; A2.games = U.games; A2.wmult = 0; A2.winw = 1000; A2.winh = 700; A2.gamefolder = "D:\\한글 폴더"; A2.g.bsound = 1; A2.g.bgm = 4;
        std::string ip2 = gApp.uitest_dir + "\\settings_r17.ini"; ui::settings_save(A2, ip2); ui::Ui B2; B2.games = U.games; ui::settings_load(B2, ip2);
        bool r1 = B2.wmult == 0 && B2.winw == 1000 && B2.winh == 700 && B2.gamefolder == "D:\\한글 폴더" && B2.g.bsound == 1 && B2.g.bgm == 4;
        A2.wmult = 3; ui::settings_save(A2, ip2); ui::Ui B3; B3.games = U.games; ui::settings_load(B3, ip2);
        gh_log("UITEST r017 settings roundtrip: custom %s, mult3 %s (wmult=%d)", r1 ? "OK" : "FAIL", B3.wmult == 3 ? "OK" : "FAIL", B3.wmult);
        {   /* 실행 불가 사유(회색) 판정 표 */
            prof::Profile q; q.disk.assign(4, std::string()); q.disk[0] = "a.fdi"; std::map<std::string, std::string> kv; kv["mouse"] = "required"; std::string b1 = aw::block_reason(q, kv);
            kv.clear(); std::string b2 = aw::block_reason(q, kv);
            prof::Profile q2; q2.disk.assign(4, std::string()); q2.install_required = true; std::string b3 = aw::block_reason(q2, kv);
            prof::Profile q3; q3.disk.assign(4, std::string()); kv["nk_media"] = "CD"; std::string b4 = aw::block_reason(q3, kv);
            kv.clear(); kv["nk_flags"] = "inst"; std::string b5 = aw::block_reason(q, kv); kv["curated"] = "1"; std::string b6 = aw::block_reason(q, kv);
            gh_log("UITEST block_reason: mouse-required=[%s] normal=[%s] install-only=[%s] cd=[%s] hdd-install-flag=[%s] curated-ignores-flag=[%s] %s", b1.c_str(), b2.c_str(), b3.c_str(), b4.c_str(), b5.c_str(), b6.c_str(),
                   (!b1.empty() && b2.empty() && !b3.empty() && !b4.empty() && !b5.empty() && b6.empty()) ? "OK" : "FAIL");
        }
        ui::Settings dflt; gh_log("UITEST default bsound=%d (2 = 음높이 유지) %s", dflt.bsound, dflt.bsound == 2 ? "OK" : "FAIL");
#if defined(__ANDROID__)
        gh_log("UITEST default ovbtn=%d (and=1) %s", dflt.ovbtn, dflt.ovbtn == 1 ? "OK" : "FAIL");
#else
        gh_log("UITEST default ovbtn=%d (win=0) %s", dflt.ovbtn, dflt.ovbtn == 0 ? "OK" : "FAIL");
#endif
        gh_log("UITEST default shim=%d (2=dot) %s", dflt.shim, dflt.shim == 2 ? "OK" : "FAIL");
    }
    { /* 배속 OSD: 게임 화면 + 오른쪽 위 ▶▶ x3 (+ 다른 안내가 겹칠 때) */
        ov::sample_picture(c, 0, 0, 640, 400); gApp.boost_on = true; gApp.bosd_on = true; gApp.boost_xv = 3; gh_boost_osd_draw(c, "화면 정수배", true);
        char p[700]; snprintf(p, sizeof p, "%s\\ui_%02d_boost_osd.png", gApp.uitest_dir.c_str(), ++n); gh_png(p, buf, 640, 400); gApp.boost_on = false; }
    { gh_logo_draw(c); char p[700]; snprintf(p, sizeof p, "%s\\ui_%02d_boot_logo.png", gApp.uitest_dir.c_str(), ++n); gh_png(p, buf, 640, 400); }   /* t52d (#129) */
    /* 설정 왕복: 전역 + 작품별 */
    ui::Ui A; A.games = U.games; A.g.shader = 2; A.g.curve = 7; A.g.bgm = 3; A.g.bmult = 2; A.ov_set(2, (1u << 8) | (1u << 5)); A.t[2] = A.g; A.t[2].se = 5; A.t[2].scan = 9; A.cur = 2;
    std::string ip = gApp.uitest_dir + "\\settings_test.ini"; ui::settings_save(A, ip);
    ui::Ui B; B.games = U.games; ui::settings_load(B, ip);
    bool ok = B.g.shader == 2 && B.g.curve == 7 && B.g.bgm == 3 && B.g.bmult == 2 && B.has_t[2] && B.t[2].se == 5 && B.t[2].scan == 9 && !B.has_t[0] && B.effective(2).se == 5 && B.effective(0).se == 8 && B.cur == 2;
    gh_log("UITEST settings roundtrip %s (effective(2).se=%d effective(0).se=%d)", ok ? "OK" : "FAIL", B.effective(2).se, B.effective(0).se);
    gh_log("UITEST done: %d images in %s", n, gApp.uitest_dir.c_str());
}

