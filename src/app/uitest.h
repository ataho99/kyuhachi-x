#include <algorithm>
/* app/uitest.h -- S9b: menu shot, ui main loop, ui test. Moved unchanged from gensei_host.cpp lines 1514-1794 (as of t54t). Included in place; single translation unit. */
#ifdef KH_USE_FLUIDSYNTH
#include "midi/kh_midi_fluid.h"   /* K-049: miditest feeder (test-only) */
#include "midi/kh_midi_testcap.h"   /* K-066: SMF -> wav capture (test-only) */
#ifdef KH_USE_MT32
#include "midi/kh_midi.h"   /* K-066: dispatcher (test-only) */
#endif
#endif
/* ---- r012: 작품을 고르기 전 UI 루프. true = 게임 시작(out_id), false = 끝내기 */
static bool gh_shot_to(const std::string & path) {
    snprintf(gApp.shot_path, sizeof gApp.shot_path, "%s", path.c_str()); gApp.shot_w = gApp.shot_h = 0; gApp.shot_crop = 0; gApp.shot_req = 1;
    for (int t = 0; t < 600 && gApp.shot_req; t++) SDL_Delay(5);
    bool done = !gApp.shot_req; gApp.shot_req = 0; gh_log("MENUSHOT %s %s %dx%d fit=%d", done ? "OK" : "FAIL", path.c_str(), gApp.shot_w, gApp.shot_h, (int)gApp.fit); return done;
}
static bool gh_menushot_tick(ui::Ui & U) {   /* true = 시험 끝(메뉴를 닫는다) */
    static unsigned t0 = 0; if (!t0) t0 = SDL_GetTicks(); unsigned t = SDL_GetTicks() - t0; static int st = 0;
    std::string dir = gApp.outdir.empty() ? gApp.exedir : gApp.outdir;
    if (st == 0 && t >= 2500) { st = 1; gh_log("T52F menu main scr=%d cur=%d game_ratio=%d fit=%d menu43=%d", (int)U.scr, U.cur, U.effective(U.cur).ratio, (int)gApp.fit, (int)gApp.menu43); gh_shot_to(dir + "\\menu_main.png"); }
    else if (st == 1 && t >= 3500) { st = 2; U.mainsel = 1; U.key(ui::UK_OK); }
    else if (st == 2 && t >= 5000) { st = 3; gh_log("T52F menu list scr=%d cur=%d game_ratio=%d fit=%d menu43=%d", (int)U.scr, U.cur, U.effective(U.cur).ratio, (int)gApp.fit, (int)gApp.menu43); gh_shot_to(dir + "\\menu_list.png"); }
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
            ov::g_khd_nobk = true; const ov::PanelXf X_ = U.draw_panel_xf(pb_, PS_[s_][0], PS_[s_][1], a_ == 0, std::string(), std::string());
            char nb_[96]; snprintf(nb_, sizeof nb_, "/xtest_p%dx%d%s_%s.png", PS_[s_][0], PS_[s_][1], a_ ? "_noarrow" : "", nm_[k]);
            const std::string pq_ = gh_xtest_base() + nb_; gh_png(pq_.c_str(), pb_.data(), PS_[s_][0], PS_[s_][1]); gh_log("XTEST p %s k=%.4f n=%d ox=%d oy=%d", pq_.c_str(), X_.k, X_.n, X_.ox, X_.oy); ov::g_khd_nobk = false; } }
    }
    U.scr = sv_scr; U.back = sv_back; U.sel = sv_sel; U.conf_grp = sv_grp; U.scope = sv_scope; U.scope_lock = sv_lock; U.slotsel = sv_slotsel; U.in_game = sv_ig; U.tmini = sv_tm;
    gh_log("XTEST 끝");
}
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
                for (int s = 0; s < 5; s++) G.slot[s] = sw.outs[i].slot[s];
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
        while (SDL_PollEvent(&e)) { g_idle_f = 0;
            if (gh_evpre(e, 0)) continue;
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
            case ui::A_START: if (U.games[a.game].id.empty()) break; if (!gh_font_guard()) break; if (!gh_disk_guard(U.games[a.game].id)) break; gh_launch_note(U, a); U.cur = a.game; gApp.cur_game = a.game; gApp.resume_slot = a.resume && U.games[a.game].lastslot >= 0 ? U.games[a.game].lastslot + 1 : 0; gh_chain_start(U, a.game); out_id = U.games[a.game].id; ui::settings_save(U, gApp.cfgpath); return true;
            case ui::A_LOAD: if (U.games[a.game].id.empty() || !U.blk_id(U.games[a.game].id).empty()) break; if (!gh_font_guard()) break; if (!gh_disk_guard(U.games[a.game].id)) break; gh_launch_note(U, a); U.cur = gApp.cur_game = a.game; gApp.resume_slot = a.slot + 1; out_id = U.games[a.game].id; ui::settings_save(U, gApp.cfgpath); return true;
            case ui::A_DELSLOT: gh_delete_slot(a.game, a.slot); break;
            case ui::A_APPLY: if (U.save_now) { ui::settings_save(U, gApp.cfgpath); U.save_now = false; U.dirty = false; } gh_apply_settings(U.scr == ui::S_SCREEN ? U.eff() : U.effective(U.cur), false); kh_western = (U.scr == ui::S_PAD || U.scr == ui::S_PADKEY ? U.eff() : U.effective(U.cur)).pad == 1; break;   /* t48e: 시작 메뉴의 결정/취소 버튼도 방식을 따른다 */
            case ui::A_WINMULT: gh_win_apply(a.arg, false); break;
            case ui::A_FULLSCR: gh_fs_toggle(); break;
            case ui::A_ADD: gh_add_action(a.arg); break;
            case ui::A_SETLANG: gh_setlang(a.game, a.arg); break;
            case ui::A_STEMPICK: gh_stempick(a.game, a.arg); break;   /* #L6 */
            case ui::A_TIDY: gh_tidy_do(a.arg, a.slot); break;   /* kx-clean: 목록 정리 */
            case ui::A_SETTITLE: gh_settitle(a.game, a.entry); break;
            case ui::A_TEST: gh_spawn_test(U.games[a.game].id, a.entry, a.arg); break;
            case ui::A_EXTRA:
                if (a.arg == 1 && (!gh_font_guard() || !gh_disk_guard(U.games[a.game].id))) break;
                if (a.arg == 1) gh_launch_note(U, a);
                if (a.arg == 1) { gApp.noB = true; gApp.resume_slot = 0; U.cur = gApp.cur_game = a.game; out_id = U.games[a.game].id; ui::settings_save(U, gApp.cfgpath); return true; }
                if (a.arg == 2) { gh_boot_seq(true); }
                if (a.arg == 6) { std::string rid = U.games[a.game].id, miss; if (!gh_orig_present(rid, miss)) { gApp.note = std::string(phr_("원본 이미지가 없습니다: ")) + aw::acp_to_u8(miss); gApp.note_until = SDL_GetTicks() + 6000u; break; }   /* t601: 원본이 없으면 초기화 막음(사본 보존) */
                    int nn = gh_reset_disks(rid); gApp.note = nn > 0 ? phr_("원본 디스크로 초기화했습니다 (사본 ") + std::to_string(nn) + phr_("개 삭제)") : phr_("초기화할 디스크 사본이 없습니다 (원본 그대로)"); gApp.note_until = SDL_GetTicks() + 3000u; }
                break;
            case ui::A_QUIT: if (a.arg) ui::settings_save(U, gApp.cfgpath); return false;
            default: break; }
        }
        if (!(U.scr == ui::S_OSK && U.osk_hg)) gApp.ob_held = false;
        if (gApp.ob_held && !gApp.ob_long && SDL_GetTicks() - gApp.ob_t0 >= 500) { gApp.ob_long = true; U.key(ui::UK_L); gh_log("HGSHIFT ○ 길게 → SHIFT"); }   /* t48b */
        { static int prev_scr = -1; if (prev_scr == (int)ui::S_OSK && (int)U.scr != (int)ui::S_OSK) gh_log("KBSENT total=%u in_text=%u (이 메뉴 프로세스의 kbov 가 코어로 보낸 키 수 / 그중 텍스트 입력 중)", gApp.kbsent_total, gApp.kbsent_text); prev_scr = (int)U.scr; }
        gh_wm_poll();
        if (U.scr != ui::S_SCREEN) gh_apply_settings(U.effective(U.cur), false);
        gApp.cur_game = U.cur;
        if (U.lang_chg) gh_lang_apply_now(U);   /* K-037: 문구만 갈아끼움(DB·목록 재로딩 없음) · t52g (#133) 후속 */
        if (gApp.menushot && !gApp.headless && gApp.win && gh_menushot_tick(U)) return false;   /* t52f 시험 */
        gh_xtest_poll(U); U.fs_now = gh_fs_now(); U.ts_ms = (int)SDL_GetTicks(); U.now_s = (long long)time(NULL); U.draw(c);
        if (g_k37_menu_t0_) { gh_log("T37 menu first frame %ums", SDL_GetTicks() - g_k37_menu_t0_); g_k37_menu_t0_ = 0; }   /* K-037 */
        if (gApp.note_until && SDL_GetTicks() < gApp.note_until)
            ov::osd_draw(c, gApp.note, false, 336);
        pwr::menu_fade_apply(buf, 640, 400);   /* C10: 0.3s */
        gh_publish(buf, 640, 400); { const bool busy_ = (gApp.note_until && SDL_GetTicks() < gApp.note_until) || U.scr != ui::S_MAIN && U.scr != ui::S_PICK; if (busy_) g_idle_f = 0; else if (g_idle_f < 1000000u) g_idle_f++; SDL_Delay(g_idle_f > 120u ? 33 : 16); }   /* v076zv #4799: 메인·작품 선택에서 2초(120프레임) 입력 없으면 33ms (비 효과 갱신은 원래 30fps) */
        if (g_zn_pend) { g_zn_pend = false; gh_zn_clean("첫 화면 뒤"); }   /* v076zr #4102-34: 첫 화면을 그린 직후 시작 정리 한 번(게임 중엔 다시 안 돎) */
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
 * Render rate is forced to 48000 on every backend before begin so runs are
 * comparable; event timing uses the same rate. */
static void gh_k66cap(const std::string &spec) {
    size_t p1 = spec.find('|');
    if (p1 == std::string::npos) { gh_log("uikeys: K66CAP bad spec %s", spec.c_str()); return; }
    std::string be = spec.substr(0, p1), rest = spec.substr(p1 + 1), smf, rom, wav;
    size_t p2 = rest.find('|');
    if (be == "mt32") {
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
    } else if (be == "dsp" || be == "mt32") {
        kh_midi_vol_set(100);
        kh_midi_set_rate(rate);
        kh_mpu401_begin_arg ba;
        ba.resolved = 1; ba.sf_name = ""; ba.sf_dir = ""; ba.rate = 0;
        int want = (be == "mt32") ? KH_SYNTH_MT32 : KH_SYNTH_GM;
        kh_midi_begin_sel(want, &ba, rom.empty() ? NULL : rom.c_str());
        if (kh_midi_ready_sel() != 0) { gh_log("uikeys: K66CAP %s open fail", be.c_str()); kh_midi_end_sel(); return; }
        ok = kh_tc_render(song, rate,
                          [](const unsigned char *m, unsigned long n) { return kh_midi_data_sel(m, n); },
                          [](int16_t *o, int n) { return kh_midi_render_add_stereo(o, n); },
                          pcm, st);
        if (be == "mt32" && kh_midi_current() != KH_SYNTH_MT32) fellback = " fallback=GM";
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
static void gh_uitest(void) {
    const unsigned ut0_ = SDL_GetTicks();   /* K-037: 헤드리스 메뉴 진입 단계 ms */
    ui::Ui & U = gApp.ui_; static uint32_t buf[640 * 400]; ov::Canvas c = { buf, 640, 400 }; int n = 0;
    plat::mkdir(gApp.uitest_dir.c_str());
    for (size_t i = 0; i < U.games.size(); i++) gh_refresh_game_slots((int)i);
    gh_log("T37 uitest slots %ums (games=%d)", SDL_GetTicks() - ut0_, (int)U.games.size());
    U.cur = U.pick = 2; gApp.cur_game = 2;
    auto shot = [&](const char * nm) { ov::g_ovf_n = 0; ov::g_ovf_first.clear(); U.draw(c); { static bool f1_ = true; if (f1_) { f1_ = false; gh_log("T37 uitest first draw %ums", SDL_GetTicks() - ut0_); } } if (ov::g_ovf_on) gh_log("uikeys: OVFL %s scr=%d n=%d %s", ov::g_ovf_n ? "FAIL" : "ok", (int)U.scr, ov::g_ovf_n, ov::g_ovf_first.c_str()); { std::string bw = gh_builtin_warn(); if (!bw.empty()) ov::osd_draw(c, bw, false, 336); } char p[700]; if (!gApp.uikeys_file.empty()) snprintf(p, sizeof p, "%s\\ui_%02d_%s_s%02dt%dc%d.png", gApp.uitest_dir.c_str(), ++n, nm, (int)U.scr, (int)U.tab, U.sel); else snprintf(p, sizeof p, "%s\\ui_%02d_%s.png", gApp.uitest_dir.c_str(), ++n, nm);   /* t39ui4: 스크립트 캡처 이름에 화면 번호·탭·선택 줄을 붙인다 */ gh_png(p, buf, 640, 400); };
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
            if (tk.compare(0, 6, "crton:") == 0 || tk.compare(0, 7, "crtoff:") == 0) {   /* v0.6.8 시험: CRT 켜짐/꺼짐 한 프레임 (p = 0..1) */
                const bool on = tk.compare(0, 6, "crton:") == 0; std::string pv = tk.substr(tk.find(':') + 1); int clv = -1; { size_t c2 = pv.find(':'); if (c2 != std::string::npos) { clv = atoi(pv.c_str() + c2 + 1); pv.resize(c2); } } static uint32_t snap_[640 * 400]; if (!on) { U.draw(c); memcpy(snap_, buf, sizeof snap_); }
                gh_crt_frame(buf, on, (float)atof(pv.c_str()), snap_, clv); char pp[700]; snprintf(pp, sizeof pp, "%s\\ui_%02d_%s_%s.png", gApp.uitest_dir.c_str(), ++n, on ? "crton" : "crtoff", pv.c_str()); gh_png(pp, buf, 640, 400); continue; }
            if (tk.compare(0, 5, "text:") == 0) { U.text_in(tk.substr(5)); continue; }
            if (tk.compare(0, 4, "dev:") == 0) { ov::g_helpdev = (tk.substr(4) == "kbd") ? 1 : 0; continue; }   /* t49a 시험 전용: 조작 설명 표기 장치 지정 (pad / kbd) */
            if (tk.compare(0, 11, "stagelabel:") == 0) { std::string sl = tk.substr(11); for (auto & ch3 : sl) if (ch3 == '_') ch3 = ' '; U.stage_next_label = sl; continue; }   /* t49a 시험 전용: 일시정지 메뉴의 「다음 단계」 줄 켜기 (_ = 공백) */
            if (tk.compare(0, 3, "hk:") == 0) { U.hk_script(tk.substr(3)); continue; }   /* t48b 시험 전용: 한글 키보드 키 누르기 열 */
            if (tk.compare(0, 4, "tap:") == 0) { int vx = 0, vy = 0; sscanf(tk.c_str() + 4, "%d,%d", &vx, &vy); bool hit = U.pointer(vx, vy); gh_log("uikeys: tap %d,%d hit=%d", vx, vy, hit ? 1 : 0); continue; }
            if (tk == "hkdump") { gh_log("uikeys: HKDUMP buf='%s' cur='%s' han=%d shift=%d sel=%d,%d osk_hg=%d scr=%d", U.osk_buf.c_str(), hg::cur_text(U.hc.cur).c_str(), U.hc.han ? 1 : 0, U.osk_shift ? 1 : 0, U.osk_r, U.osk_c, U.osk_hg ? 1 : 0, (int)U.scr); continue; }
            if (tk.compare(0, 8, "newname:") == 0) { std::string gid = tk.substr(8); for (size_t i = 0; i < U.games.size(); i++) if (U.games[i].id == gid) { ent::Kv kv; for (auto & ee : U.games[i].ents) if (!ee.pseudo && ee.vgi < 0) { kv = ee.kv; break; } U.cur = (int)i; U.entg = (int)i; U.begin_new_from_kv((int)i, kv, "새 방법"); break; } continue; }   /* t48b 시험 전용: 새 실행 방법 편집 화면으로 */
            if (tk.compare(0, 8, "entdump:") == 0) { std::string gid = tk.substr(8); for (size_t i = 0; i < U.games.size(); i++) if (U.games[i].id == gid) { for (auto & ee : U.games[i].ents) { std::string hx; for (unsigned char ch2 : ee.name) { char b2[4]; snprintf(b2, sizeof b2, "%02X", ch2); hx += b2; } gh_log("uikeys: ENTS %s name='%s' pseudo=%d hex=%s", gid.c_str(), ee.name.c_str(), ee.pseudo ? 1 : 0, hx.c_str()); } } continue; }
            if (tk == "kbsent") { gh_log("uikeys: KBSENT total=%u in_text=%u", gApp.kbsent_total, gApp.kbsent_text); continue; }
            if (tk.compare(0, 11, "launchnote:") == 0) {   /* t48a 시험 전용: 실행 요청이 항목 이름(전역)을 남기는 것을 흉내 */
                std::string r = tk.substr(11); size_t c2 = r.find(':'); std::string gid = r.substr(0, c2), en = c2 == std::string::npos ? std::string() : r.substr(c2 + 1);
                prof::g_entry_req = en; for (size_t i = 0; i < U.games.size(); i++) if (U.games[i].id == gid) { U.cur = (int)i; gApp.cur_game = (int)i; }
                gh_log("uikeys: 실행 요청 흉내 id=%s entry=%s", gid.c_str(), en.c_str()); continue; }
            if (tk == "reload") { gh_reload_games(); gh_log("uikeys: 목록 다시 만듦 (entry_req='%s')", prof::g_entry_req.c_str()); continue; }
            if (tk == "blkdump") { if (U.pick >= 0 && U.pick < (int)U.vis.size()) { int gi = U.vis[U.pick]; gh_log("uikeys: BLKDUMP row=%s row_old_games_gi_block='%s' row_by_id_block='%s' cur=%s cur_by_id_block='%s' cur_games_cur_block='%s' sel_entry='%s' scr=%d", U.games[gi].id.c_str(), U.games[gi].block.c_str(), U.blk_row(gi).c_str(), U.game() ? U.game()->id.c_str() : "", U.blk_cur().c_str(), U.game() ? U.game()->block.c_str() : "", U.sel_entry.c_str(), (int)U.scr); } continue; }
if (tk == "blocks") { for (auto & gg : U.games) gh_log("uikeys: BLOCKS %s block='%s'", gg.id.c_str(), gg.block.c_str()); continue; }
            if (tk.compare(0, 5, "main:") == 0) { const std::string mn = tk.substr(5); U.in_game = false; U.scr = ui::S_MAIN; U.mainsel = mn == "start" ? 0 : mn == "pick" ? 1 : mn == "set" ? 2 : mn == "quit" ? 3 : 0; continue; }   /* 5b-3: main row by name */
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
            if (tk.compare(0, 4, "tab:") == 0) { std::string t = tk.substr(4); int want = t == "fav" ? 1 : t == "rec" ? 2 : (t == "pat" || t == "ko") ? 3 : t == "tool" ? 4 : 0; for (int gg = 0; gg < 5 && (int)U.tab != want; gg++) U.key(ui::UK_R); continue; }   /* t39ui4: 탭 맞추기 */   /* K-049: tool */
            if (tk.compare(0, 3, "go:") == 0) { for (size_t i = 0; i < U.games.size(); i++) if (U.games[i].id == tk.substr(3)) { int b = U.base_of((int)i); if (!U.row_in_tab(b)) U.tab = ui::Ui::TAB_ALL; U.rebuild_vis((int)i); } continue; }
            if (tk.compare(0, 4, "sel:") == 0) { U.sel = atoi(tk.c_str() + 4); continue; }   /* t44c: 시험 전용 - 선택 행 직접 지정 */
            if (tk == "entlang") { U.sel = (int)std::max<size_t>(U.vents(U.entg).size(), 1) + 1; continue; }   /* t44c: S_ENT 의 「언어」 행 */
            if (tk.compare(0, 7, "addnew:") == 0) { U.add_new.push_back(tk.substr(7)); U.add_new_why.push_back("시험: 자동 판정 근거 줄"); continue; }   /* t44c: 방금 추가한 작품 목록 */
            if (tk == "addscr") { U.scr = ui::S_ADD; U.sel = 0; continue; }
            if (tk.compare(0, 4, "cur:") == 0) { for (size_t i = 0; i < U.games.size(); i++) if (U.games[i].id == tk.substr(4)) { U.cur = (int)i; U.entg = (int)i; gApp.cur_game = (int)i; } continue; }   /* t48e2 시험 전용: 현재 작품 지정 */
            if (tk == "scrcfg") { U.scr_from = ui::S_MAIN; U.enter_screen_cfg(); U.go(ui::S_SCREEN, 0); continue; }
            if (tk.compare(0, 5, "bgms:") == 0) { U.ts_ms = atoi(tk.c_str() + 5); continue; }
            if (tk == "bgpg") { U.scr_from = ui::S_MAIN; U.enter_screen_cfg(); U.go(ui::S_SCREEN, 0); U.bgfx_pg = true; U.sel = 0; continue; }
            if (tk == "phospg") { U.scr_from = ui::S_MAIN; U.enter_screen_cfg(); U.go(ui::S_SCREEN, 0); U.phos_pg = true; U.sel = 0; continue; }   /* t662 (#635) test only: open the phosphor page */
            if (tk.compare(0, 9, "phosdump:") == 0) { const int ci = U.cur; const bool ok = ci >= 0 && ci < (int)ui::Ui::MAXG;
                gh_log("uikeys: PHOSDUMP %s scr=%d pg=%d sel=%d scope=%d g=%d eff=%d t=%d ovm=%x", tk.c_str() + 9, (int)U.scr, U.phos_pg ? 1 : 0, U.sel, U.scope, U.g.phos, U.eff().phos, ok ? U.t[ci].phos : -1, ok ? U.ovm[ci] : 0u); continue; }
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
                gh_log("uikeys: SCRSTATE scr=%d sel=%d grp=%d sm=%d ig=%d n=%d rows[%s]", (int)U.scr, U.sel, U.conf_grp, U.save_mode ? 1 : 0, U.in_game ? 1 : 0, U.nitems(), rr.c_str()); continue; }
            if (tk.compare(0, 10, "synthdump:") == 0) {   /* K-066b 시험 전용: MIDI 음원 실효값 + 출처 (gamedb 기본값 · 사용자 덮개 증명용) */
                const int ci = U.cur; const bool ok = ci >= 0 && ci < (int)U.games.size();
                const ui::Settings ef = ok ? U.effective(ci) : U.g;
                std::string ov = "-"; if (ok) { auto it = U.games[ci].ov.find("midi_synth"); if (it != U.games[ci].ov.end()) ov = it->second; }
                gh_log("uikeys: SYNTHDUMP %s id=%s eff=%d(%s) ov[midi_synth]=%s ovm52=%d has_rom=%d", tk.c_str() + 10, ok ? U.games[ci].id.c_str() : "-", ef.midi_synth, ef.midi_synth ? "MT-32" : "GM", ov.c_str(), (ok && (U.ovm[ci] & (1ull << 52))) ? 1 : 0, ui::midi_has_rom("midi_roms") ? 1 : 0); continue; }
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
            if (tk == "xbstate") { std::string xs, xr; for (int xi = 0; xi < 8; xi++) if (!U.xb_get(xi).empty()) xs += std::to_string(xi) + ":" + U.xb_get(xi) + "=" + U.pad_val(ui::Ui::PAD_N + xi) + " "; for (int xi = 0; xi < 8; xi++) xr += std::to_string(xi) + ":" + std::to_string(kh_xb[xi].kind) + "/" + std::to_string(kh_xb[xi].code) + " "; gh_log("uikeys: XBSTATE scr=%d sel=%d cnt=%d rows[%s] xb[%s]", (int)U.scr, U.sel, U.xb_cnt(), xs.c_str(), xr.c_str()); continue; }
            if (tk == "hotstate") {
                std::string gp, tb, rw; for (auto & kv : U.gpad) if (kv.first.compare(0, 8, "btn_hot_") == 0) gp += kv.first + "=" + kv.second + " ";
                for (int q = 1; q < FN_N; q++) tb += std::to_string(q) + ":" + std::to_string(kh_hot[q].btn) + (kh_hot[q].sel ? "s" : "") + " ";
                for (int k2 = 0; k2 < ui::Ui::HOT_N; k2++) { const int q = ui::Ui::hot_fn(k2); rw += std::string(ui::Ui::pad_fn_name(q)) + "=" + U.hot_text(U.hot_val(q)) + (U.hot_overlap(q) ? "(OVERLAP)" : "") + " "; }
                gh_log("uikeys: HOTSTATE scr=%d sel=%d cap=%d gpad[%s] table[%s] rows[%s]", (int)U.scr, U.sel, U.hot_cap ? 1 : 0, gp.c_str(), tb.c_str(), rw.c_str()); continue; }   /* t48e 시험 전용: 조작 설정 화면으로 */
            if (tk.compare(0, 4, "scr:") == 0) { U.scr = (ui::Scr)atoi(tk.c_str() + 4); U.sel = 0; continue; }   /* t50a 시험 전용 (#877): 화면 번호로 직접 이동 - 안 닿던 화면의 도움말 폭 실측용 */
            if (tk == "lang") { std::vector<std::string> ids, why; for (auto & gg : U.games) ids.push_back(gg.id); U.open_lang(ids, why, ui::S_MAIN); continue; }   /* t50a 시험 전용: 언어 화면 */
            if (tk.compare(0, 7, "padkey:") == 0) { U.open_padkey(atoi(tk.c_str() + 7)); continue; }   /* t50a 시험 전용: 패드 키 고르기 화면 */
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
            if (tk.compare(0, 11, "resetdisks:") == 0) { std::string gid = tk.substr(11); int nn = gh_reset_disks(gid); gh_log("uikeys: RESETDISKS %s deleted=%d", gid.c_str(), nn); continue; }   /* S3 retro-test token */
            if (tk.compare(0, 10, "spawntest:") == 0) { gh_spawn_test(tk.substr(10), "", 4); continue; }   /* S3 retro-test token */
            if (tk.compare(0, 6, "guard:") == 0) { gApp.note.clear(); gApp.note_until = 0; bool gok = gh_disk_guard(tk.substr(6)); gh_log("uikeys: GUARD id=%s ok=%d note='%s'", tk.substr(6).c_str(), gok ? 1 : 0, gApp.note.c_str()); continue; }   /* #451 test-only: disk preflight result */
            int rep = 1; size_t st = tk.find('*'); if (st != std::string::npos) { rep = atoi(tk.c_str() + st + 1); tk = tk.substr(0, st); }
            auto it = KM.find(tk); if (it == KM.end()) { gh_log("uikeys: 알 수 없는 토큰 %s", tk.c_str()); continue; }
            for (int i = 0; i < rep; i++) { ui::Act a = U.key(it->second); if (a.t != ui::A_NONE) { nact++; gh_log("uikeys: act=%d game=%d arg=%d entry=%s", (int)a.t, a.game, a.arg, a.entry.c_str()); if (a.t == ui::A_SETLANG) gh_setlang(a.game, a.arg); if (a.t == ui::A_SETTITLE) gh_settitle(a.game, a.entry); if (a.t == ui::A_TIDY) gh_tidy_do(a.arg, a.slot); } }   /* t44c: A_SETLANG 는 호스트 처리기를 그대로 실행 */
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

