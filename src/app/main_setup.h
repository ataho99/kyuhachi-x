/* app/main_setup.h -- S9c: main() steps E-I: hooks+input, tests, window, game select, game prep. Bodies moved unchanged from gensei_host.cpp main (as of t54u). Included in place before main; single translation unit. */
#include "app/kh_datadir.h"   /* K-171b-fix: savedir= 핀 읽기 */
#if !defined(__ANDROID__)
static void kha_appsaves_go(void) { }
#endif
#if defined(__ANDROID__)
/* t56a: Android save dir = <chosen game folder>\saves (same sub-layout as <exe>\saves on Windows) */
/* K-171b-fix: savedir= 핀이 있으면(데이터 폴더를 바꿨는데 옛 세이브가 살아 있음) 그곳을 유지한다.
 * 핀을 새로 거는 쪽은 kha_datadir_pick (3단계 이전 임시: 복사 없이 읽기 위치만 고정). */
/* K-412: up to 0.8.2 a run without a game folder (cleared in the menu, or settings.ini could not be read) kept its saves in the app's own folder, and later runs did not look there.
 * Nothing is done by itself: at start they are only counted and told once. Settings > System has a button that copies those whose slot is empty now. Nothing is replaced and the originals stay. */
static int kha_appsaves(bool go, std::string * names) {   /* how many can be brought (go: brings them, returns how many were) */
    const std::string src = khd::app_sub(gApp.exedir, "saves"), dst = gApp.savedir; if (dst.empty() || src == dst || !plat::exists(src) || !plat::exists(dst) || !gh_all_files_ok()) return 0;
    if (khd::read_ini_value(gApp.exedir, "migrated").empty()) return 0;   /* the first move (K-171b) has not been made yet: it takes them all */
    std::vector<std::string> ids; plat::find_a(src + "/*", [&](const plat::DirEnt & e) { if (e.is_dir && e.name != "." && e.name != "..") ids.push_back(e.name); return true; });
    static const char * const st[] = { "auto", "quick", "slot01", "slot02", "slot03", "slot04", "slot05", "slot06" }; static const char * const part[] = { ".dsk", ".kh88", ".dos", ".kx68", "" };   /* the state last: a slot is not seen before its parts are there */
    int n = 0; for (auto & id : ids) { int here = 0; for (const char * q : st) {
        const std::string a = src + "/" + id + "/" + q + ".g98s", b = dst + "/" + id + "/" + q + ".g98s"; if (!plat::exists(a.c_str()) || !plat::absent(b) || !plat::absent(b + ".new.ok")) continue;   /* .new.ok: a save there is still to be put in place */
        if (!go) { here++; continue; }
        uint64_t fr = 0; if (gh_free_bytes(dst, &fr) && fr < (200ull << 20)) { gh_log("APPSAVES no room"); break; }
        plat::mkdir((dst + "/" + id).c_str()); bool ok = true; for (const char * x : part) if (ok && plat::exists((a + x).c_str())) ok = plat::absent(b + x) && gh_copy_keep_time(a + x, b + x);
        gh_log("APPSAVES %s -> %s %s", a.c_str(), b.c_str(), ok ? "OK" : "FAIL"); if (ok) here++; }
        n += here; if (here && names) { std::string t = phr_("appsaves_unk"); for (auto & g : gApp.ui_.games) if (g.id == id && !g.title.empty()) t = g.title; *names += (names->empty() ? "" : ", ") + t; } }
    return n;
}
static std::string kha_appsaves_line(const char * key, int n, const std::string & t) { std::string m = phr_(key); size_t k = m.find("{N}"); if (k != std::string::npos) m.replace(k, 3, std::to_string(n)); k = m.find("{T}"); if (k != std::string::npos) m.replace(k, 3, t); return m; }
static void kha_appsaves_go(void) {
    std::string t; const int want = kha_appsaves(false, NULL), n = kha_appsaves(true, &t); g_appsaves_n = kha_appsaves(false, NULL); for (size_t i = 0; i < gApp.ui_.games.size(); i++) gh_refresh_game_slots((int)i);
    gApp.note = n ? kha_appsaves_line("appsaves_got", n, t) : std::string(); if (n < want) gApp.note += (n ? "\n" : "") + kha_appsaves_line("appsaves_fail", want - n, ""); gApp.note_until = SDL_GetTicks() + 20000u; gApp.ui_.sel = 0;
}
static void gh_android_savedir_(void);
static void gh_android_savedir(void) { gh_android_savedir_(); g_appsaves_n = kha_appsaves(false, NULL); if (g_appsaves_n) { gh_log("APPSAVES left in the app folder: %d", g_appsaves_n);
    if (khd::read_ini_value(gApp.exedir, "appsaves") != "told") { khd::save_ini_value(gApp.exedir, "appsaves", "told"); gApp.note = kha_appsaves_line("appsaves_note", g_appsaves_n, ""); gApp.note_until = SDL_GetTicks() + 20000u; } } }
static void gh_android_savedir_(void) {
    std::string pin = khd::read_ini_value(gApp.exedir, "savedir");
    if (!pin.empty() && plat::exists(pin)) { gApp.savedir = pin; gh_log("SAVEDIR pinned %s (datadir moved, saves stay)", pin.c_str()); return; }
    if (gApp.ui_.gamefolder.empty()) {   /* K-412: no game folder (settings.ini could not be read this time, or the folder was cleared): the saves are where they were. Before, the app's own folder was taken and the saves seemed to be gone */
        const std::string rs = khd::ujoin(khd::root_for(gApp.exedir), "saves"); if (gh_all_files_ok() && plat::exists(rs)) { gApp.savedir = rs; gh_log("SAVEDIR no game folder -> %s", rs.c_str()); } return; }
    std::string sd = gApp.ui_.gamefolder + "/saves";
    if (!plat::exists(sd)) {   /* K-171b-fix2 (b): 고른 곳(root\saves) 우선, 그 다음 외부 게임 폴더 관례(KHA_BASE/saves) */
        std::string rs = khd::ujoin(khd::root_for(gApp.exedir), "saves");
        if (!rs.empty() && plat::exists(rs)) sd = rs;
        else if (gApp.ui_.gamefolder.compare(0, strlen(KHA_BASE), KHA_BASE) != 0) sd = std::string(KHA_BASE) + "/saves";   /* 1b-2: new saves for an external (SD) game folder go to the app folder, not beside the originals; existing saves stay */
    }
    plat::mkdir(sd);
    bool ok = plat::exists(sd);
    gh_log("SAVEDIR folder=%s -> %s (%s)", gApp.ui_.gamefolder.c_str(), sd.c_str(), ok ? "ok" : "mkdir failed, keep app dir");
    if (ok) gApp.savedir = sd;
}
#endif
#if defined(__ANDROID__)
/* t58a: diag - can the app list <exedir>\res\fonts ? (font guard uses a directory listing) */
static void gh_android_fontdiag(void) {
    std::string fd = gApp.exedir + "\\res\\fonts"; DIR * d = opendir(fd.c_str()); int en = errno; int n = 0;
    if (d) { while (readdir(d)) n++; closedir(d); }
    gh_log("FONTDIR opendir=%s errno=%d entries=%d", d ? "ok" : "fail", d ? 0 : en, n);
}
#endif
static void gh_main_gamefile(std::string & id) {   /* p684: ES-DE/Daijisho --gamefile */
    if (!id.empty() && gApp.gamefile_cli.empty()) {   /* K-184 #9: 위치 인자가 단일 이미지 파일이면 gamefile으로 받은 것과 같이 취급 */
        uint64_t dsz = 0, dmt = 0;
        if ((aw::file_stat(id, dsz, dmt) || aw::file_stat(aw::u8_to_acp(id), dsz, dmt))) {
            size_t isl = id.find_last_of("/\\"); std::string ibn = isl == std::string::npos ? id : id.substr(isl + 1);
            if (aw::img_ext(ibn)) { gApp.gamefile_cli = id; id.clear(); gh_log("GAMEFILE positional file -> gamefile '%s'", gApp.gamefile_cli.c_str()); }
            else return;
        } else return;   /* positional id wins */
    }
    if (gApp.gamefile_cli.empty() || !id.empty()) return;   /* positional id wins */
    std::string p = gApp.gamefile_cli;
    for (size_t i = 0; i < p.size(); i++) if (p[i] == '\\') p[i] = '/';
    size_t sl = p.find_last_of('/');
    std::string bn = (sl == std::string::npos) ? p : p.substr(sl + 1);
    size_t dd = bn.find_last_of('.');
    std::string stem = (dd == std::string::npos) ? bn : bn.substr(0, dd);
    for (size_t i = 0; i < stem.size(); i++) stem[i] = (char)tolower((unsigned char)stem[i]);
    std::string par;   /* p689: parent folder name of the file */
    if (sl != std::string::npos && sl > 0) {
        size_t s2 = p.find_last_of('/', sl - 1);
        par = p.substr(s2 == std::string::npos ? 0 : s2 + 1, sl - (s2 == std::string::npos ? 0 : s2 + 1));
        for (size_t i = 0; i < par.size(); i++) par[i] = (char)tolower((unsigned char)par[i]);
    }
    std::string pl = p;
    for (size_t i = 0; i < pl.size(); i++) pl[i] = (char)tolower((unsigned char)pl[i]);
    std::string hit; int mp = 0;
    /* v0.6.7: 3 passes in priority order (id > disk-file > folder name) so one game's weak match cannot beat another game's strong one.
       Generic folder names (disk, disks, game, games, hdd, fd, ...) are never a match key. */
    /* K-184: 위 3순위 매칭을 gh_fe_matchreg 로 공용화 */
    { const unsigned kh_m0 = SDL_GetTicks(); g_k338_prof_ = 0; gh_fe_matchreg(p, pl, stem, par, hit, mp); gh_log("K338 match %ums profiles_read=%d of %d hit='%s' pass=%d", SDL_GetTicks() - kh_m0, g_k338_prof_, (int)gApp.ui_.games.size(), hit.c_str(), mp); }
    if (!hit.empty() && gApp.log) gh_log("GAMEFILE match pass=%d stem='%s' par='%s' -> %s", mp, stem.c_str(), par.c_str(), hit.c_str());
    if (hit.empty()) {
        /* K-184 #9: 매칭 실패 + 있는 이미지 파일이면 등록 없이 직접 부팅. entry(--entry·extra)는 그대로 둔다. */
        uint64_t fsz = 0, fmt_ = 0;
        bool isfile = (aw::file_stat(p, fsz, fmt_) || aw::file_stat(gApp.gamefile_cli, fsz, fmt_)) && aw::img_ext(bn);
        if (isfile && gApp.log) {
            std::string raw = aw::file_stat(p, fsz, fmt_) ? p : gApp.gamefile_cli;
            bool kh_pf = gh_profile(raw, gApp.prof_);
            if (kh_pf && !gApp.prof_.disk[0] && !gApp.prof_.disk[1] && !gApp.prof_.disk[2] && !gApp.prof_.disk[3]) {   /* K-337: 이미지 파일을 직접 열었는데 디스크로 못 읽음(0바이트 등) — DOS 프롬프트로 가지 말고 「못 엶」 알림과 함께 메뉴로 */
                kh_pf = false; gApp.note = std::string(phr_("디스크 파일이 손상됐거나 잘렸을 수 있어 시작하지 못했습니다")) + ": " + aw::acp_to_u8(bn); gApp.note_until = SDL_GetTicks() + 12000u;   /* K-337b: 알림 파일은 메뉴가 이미 읽고 지나간 뒤라 이번 메뉴에 안 떴다(토르 K338c). 같은 프로세스의 메뉴로 가니 알림을 바로 세운다 */
                gh_log("K337 direct file has no usable disk -> note, menu"); }
            if (kh_pf) {
                std::string did = gh_direct_entry(raw);
                for (size_t i = 0; i < gApp.ui_.games.size(); i++) if (gApp.ui_.games[i].id == did) gApp.cur_game = (int)i;
                id = did; gApp.id_given = true;
                { std::string md = gApp.exedir + "\\logs\\menu";
                  if (gApp.outdir == md) { std::string d = gApp.exedir + "\\logs\\" + id; plat::mkdir(d.c_str());
                    FILE * nlg = fopen((d + "\\kyuhachi_log.txt").c_str(), "w");
                    if (nlg) { if (gApp.log) { fflush(gApp.log); fclose(gApp.log); }
                      gApp.outdir = d; gApp.log = nlg; gApp.log_t0 = SDL_GetTicks(); } } }
                gh_log("GAMEFILE direct file '%s' -> id '%s' (direct boot, entry='%s')", raw.c_str(), id.c_str(), prof::g_entry_req.c_str());
                return;
            } else gh_log("GAMEFILE direct file '%s' profile fail -> menu", gApp.gamefile_cli.c_str());
        }
        /* K-184 #9: 폴더 경로 그대로도 직접 부팅(gh_profile이 폴더를 받는다). 등록 게임과 같은 자리는 위 매칭이 먼저 잡는다. */
        bool isdir = aw::dir_exists(p) || aw::dir_exists(gApp.gamefile_cli);
        if (isdir && gApp.log) {
            std::string raw = aw::dir_exists(p) ? p : gApp.gamefile_cli;
            if (gh_profile(raw, gApp.prof_)) { id = raw; gApp.id_given = true;
                gh_log("GAMEFILE folder '%s' -> id '%s' (direct boot, entry='%s')", raw.c_str(), id.c_str(), prof::g_entry_req.c_str()); return; }
            gh_log("GAMEFILE folder '%s' profile fail -> menu", raw.c_str());
        }
        if (gApp.log) {
            gh_log("GAMEFILE no match '%s' par='%s' games=%d -> menu", gApp.gamefile_cli.c_str(), par.c_str(), (int)gApp.ui_.games.size());
            for (size_t gi = 0; gi < gApp.ui_.games.size() && gi < 6; gi++)
                gh_log("GAMEFILE cand id='%s' dir='%s'", gApp.ui_.games[gi].id.c_str(), gApp.ui_.games[gi].dir.c_str());
        }
        return;
    }
    if (!gh_profile(hit, gApp.prof_)) { if (gApp.log) gh_log("GAMEFILE profile missing '%s' -> menu", hit.c_str()); return; }
    id = hit; gApp.id_given = true;
    { std::string md = gApp.exedir + "\\logs\\menu";   /* p684: auto menu log -> game log */
      if (gApp.outdir == md) { std::string d = gApp.exedir + "\\logs\\" + id; plat::mkdir(d.c_str());
        FILE * nlg = fopen((d + "\\kyuhachi_log.txt").c_str(), "w");
        if (nlg) { if (gApp.log) { fflush(gApp.log); fclose(gApp.log); }   /* p684 */
          gApp.outdir = d; gApp.log = nlg; gApp.log_t0 = SDL_GetTicks(); } } }
    if (gApp.log) gh_log("GAMEFILE '%s' -> id '%s' (direct boot)", gApp.gamefile_cli.c_str(), id.c_str());
}
static void gh_main_window(const std::string & exedir);
static bool g_early_win = false;   /* the window is being opened ahead of its place in the start: only the window, not what follows it */
static void gh_window_now(void) {   /* 0.8.3: also after a fresh install, when the games are registered right after access was given */
    if (gApp.headless || gApp.win || !gApp.uitest_dir.empty() || gApp.scanonly) return;
    g_early_win = true; gh_log("EARLY window: before the scan"); gh_main_window(gApp.exedir); g_early_win = false;
}
/* 0.8.3: the first start of a new version reads every game again (about a tenth of a second each on a handheld). That was done before there was a window, so the screen stayed black for half a minute with a few hundred games.
 * Open the window first in that case; gh_list_progress() then shows how far it is. The rest of the start is the same: gh_main_window() finds the window open */
static void gh_early_window(const std::string & id, const std::string & exedir) {
    if (gApp.headless || !id.empty() || !gApp.uitest_dir.empty() || gApp.scanonly || !gApp.fetest_raw.empty()) return;
    std::unique_ptr<ui::Ui> t(new ui::Ui()); ui::settings_load(*t, gApp.cfgpath);
    std::vector<std::string> fs, ds; gh_list_dir(exedir + "\\games", fs, &ds); size_t n = plat::exists((exedir + "\\reg_migrated_" + KH_VER_BASE).c_str()) ? 0 : ds.size();
    if (n <= 20 && !t->gamefolder.empty()) { std::vector<std::string> f2, d2; gh_list_dir(aw::u8_to_acp(t->gamefolder), f2, &d2); if (f2.size() + d2.size() > ds.size() + 20) n = f2.size() + d2.size(); }   /* many files that are not registered yet: gh_search_progress() shows that part */
    if (n <= 20) return;
    gApp.ui_.winw = t->winw; gApp.ui_.winh = t->winh; gApp.ui_.wmult = t->wmult; gApp.ui_.lang = t->lang;   /* only what the window and the note need; all settings are read again after the list */
    phr_set_lang(gApp.ui_.lang); gh_log("EARLY window: %d games, %d to look at", (int)ds.size(), (int)n); g_early_win = true; gh_main_window(exedir); g_early_win = false; gh_list_progress(0, (int)n);
}
static void gh_main_input_init(std::string & id) {
    gh_crash_install();
    kh_db_dir = gApp.exedir;   /* t48e (#651 2): <exe>\res\gamecontrollerdb.txt */
    kh_input_init();
    kh_hotplug_hook = gh_hotplug_hook;
    gh_diag_env_install();   /* 정리안: 설정 > 진단 호스트 연결 */
    gh_help_init(); if (gApp.helplog) ov::g_help_logfn = gh_help_logfn; ov::g_helpdev = SDL_NumJoysticks() > 0 ? 0 : 1;   /* t49a (#812): 시작값 = 패드가 연결돼 있으면 패드, 없으면 키보드 */
    gensei_lock = true;
#if defined(__ANDROID__)
    kha_seed_assets();   /* K-326: 기본 DB 교체가 목록보다 먼저 끝나야 한다. 전에는 목록 뒤에서 20번 연달아 불렀다 */
#endif
    gh_early_window(id, gApp.exedir);
    gh_ui_init_games();
#if !defined(__ANDROID__)
    ui::g_app_games = aw::acp_to_u8(gApp.exedir + "\\games");   /* K-411 */
#endif
    ui::settings_load(gApp.ui_, gApp.cfgpath);   { ui::Ui & u_ = gApp.ui_; const int c0_ = u_.cur; u_.cur_to_game(true); if (u_.cur != c0_) { u_.rebuild_vis(u_.cur); gh_log("START tool -> game %d", u_.cur); } }   prof::kh_reads_ko() = gApp.ui_.lang == 0; prof::kh_font_first_jp() = gApp.ui_.font_first_jp && gApp.ui_.lang != 0;   /* K-420: first started in English or Japanese, but reads Korean now */   { FILE * zf_ = fopen(gApp.cfgpath.c_str(), "rb"); int ex_ = zf_ != NULL; if (zf_) fclose(zf_); int cg_ = gApp.cur_game; bool ht_ = cg_ >= 0 && cg_ < (int)ui::Ui::MAXG && gApp.ui_.has_t[cg_]; gh_log("SETDIAG %s path=%s file=%d g[scan=%d mask=%d bleed=%d glow=%d curve=%d ratio=%d] cur_game=%d has_t=%d games=%d", "after-start-load", gApp.cfgpath.c_str(), ex_, gApp.ui_.g.scan, gApp.ui_.g.mask, gApp.ui_.g.bleed, gApp.ui_.g.glow, gApp.ui_.g.curve, gApp.ui_.g.ratio, cg_, (int)ht_, (int)gApp.ui_.games.size()); }
#if defined(__ANDROID__)
    kha_cfg_load(); for (auto & ch_ : gApp.ui_.gamefolder) if (ch_ == '\\') ch_ = '/';   /* K-421: lost in 0.8.2 together with the long line of kha_seed_assets(): the Android settings were neither read nor written */
    gh_android_savedir();
    gh_android_fontdiag();
    {   /* t734: 설정 > 속도(전역) 줄 목록 한 줄 - 「CPU 코어」(28) 행이 목록에 들어가는지 확인용 */
        ui::Ui & U = gApp.ui_; const int sg = U.conf_grp, ss = U.scope; U.conf_grp = 16; U.scope = 0; std::string rr; bool has28 = false;
        for (int id : U.rowids(ui::S_CONF)) { rr += std::to_string(id) + " "; if (id == 28) has28 = true; }
        U.conf_grp = sg; U.scope = ss;
        gh_log("UI 설정>속도 줄 목록(전역) [%s] CPU코어행(28)=%s cpucore=%d", rr.c_str(), has28 ? "있음" : "없음", ov::g_cpucore);
    }
#endif
    if (!gApp.ui_.lang_seen && gApp.cli_lang < 0 && gApp.uitest_dir.empty()) {   /* #627: no lang= key yet (first boot) -> system locale: ko 0, ja 2, other 1, unknown 0; saved at once */
        std::string l0; if (!gApp.cli_sysloc.empty()) l0 = gApp.cli_sysloc; else { SDL_Locale * lc_ = SDL_GetPreferredLocales(); if (lc_ && lc_[0].language) l0 = lc_[0].language; if (lc_) SDL_free(lc_); }
        const int lp_ = l0.empty() ? 0 : (l0.compare(0, 2, "ko") == 0 ? 0 : l0.compare(0, 2, "ja") == 0 ? 2 : 1);
        gApp.ui_.lang = lp_; gApp.ui_.lang_seen = true; gApp.ui_.font_first_jp = (lp_ != 0); prof::kh_font_first_jp() = gApp.ui_.font_first_jp; prof::kh_reads_ko() = lp_ == 0; ui::settings_save(gApp.ui_, gApp.cfgpath);   /* 4890: 첫 실행 글꼴 기본 — 한국어 = 지금 기본(한글), 영어·일본어 = 일본어 원판 글꼴(한글 증거 없는 작품). 이후 실행은 settings.ini font_first= 로 복원 */
        gh_log("T627 first boot UI language: locale='%s' -> lang=%d (saved)", l0.c_str(), lp_);
    }
    if (gApp.cli_lang >= 0 && gApp.cli_lang <= 2) gApp.ui_.lang = gApp.cli_lang;   /* t52g 시험: --lang N */
    khtr::fn() = phr_; phr_set_lang(gApp.ui_.lang); gh_placeholder_retranslate();   /* K-370: 언어 확정한 뒤 자리표시 제목 다시 단다 */ gh_log("T52G lang=%d (0 ko / 1 en / 2 ja) 문구 %d줄 · 게임 시작 -> [%s]", gApp.ui_.lang, phr_loaded_count, phr_("게임 시작"));
    if (g_k187_boot_mode == 1 && phr_lang_cur == g_k187_list_lang_) gh_retitle_pick();   /* K-187: fast + 언어 동일 → 고르기만(NK 적재 안 함) */
    else gh_retitle_all();   /* #4102-47: 목록은 언어를 적용하기 전에 만들어졌으므로 제목을 앱 언어로 다시 고른다 */
    {   /* v076zq #4102-31 ②안: 시작 정리는 첫 화면을 그린 뒤로 미룬다(시작 메뉴일 때). 게임을 바로 켜는 실행(id 있음)은 예전처럼 지금 한다 — 게임 중 처음 메뉴를 열 때 1초 멈추지 않게 */
        if (id.empty() && gApp.uitest_dir.empty() && !gApp.headless) { g_zn_pend = true; g_zn_calls = 0; gh_log("ZN 시작 정리 미룸: 첫 화면을 그린 뒤로(STEM %d건 대기)", (int)g_stemq.size()); }
        else gh_zn_clean("시작");
    }
    kh_western = gApp.ui_.g.pad == 1;   /* t48e: 시작 메뉴용(게임 시작 때 작품별 값으로 다시 정함) */
    if (gApp.uitest_dir.empty()) {   /* r017: 게임 폴더 · 작품 추가(시험용 CLI) */
        /* K-187: NK는 목록·스캔이 필요할 때 각자 적재한다(부팅 때 미리 읽지 않음). gh_aw_ctx·gh_retitle_gather_new 가 호출. */
        if (!gApp.gamefolder_cli.empty()) gApp.ui_.gamefolder = aw::acp_to_u8(gApp.gamefolder_cli);
        if (!gApp.addwork_cli.empty()) gh_cli_addwork();
        if (!gApp.headless || gApp.scanonly) gh_scan_gamefolder(phr_("시작"), false);   /* K-187: 부팅 때는 변화 있을 때만 훑음 · K-353: 게임 폴더가 빈 처음 실행도 기본 폴더를 잡아 훑는다 */
        if (gApp.scanonly || (!gApp.addwork_cli.empty() && gApp.headless && id.empty())) { gApp.shacache.save(); gh_finish(0); }
    }
    gh_main_gamefile(id);   /* p684 */
    if (!gApp.fetest_raw.empty()) {   /* K-184 #9 PC 시험: 프론트엔드 인자 판정만 로그로 남기고 끝낸다(부팅 없음) */
        std::string fo; int fk = gh_fe_resolve(gApp.fetest_raw, fo);
        gh_log("FEJOIN raw='%s' entry='%s' -> kind=%d out='%s' games=%d", gApp.fetest_raw.c_str(), prof::g_entry_req.c_str(), fk, fo.c_str(), (int)gApp.ui_.games.size());
        if (fk == 2) { GProfile dp; bool ok = gh_profile(fo, dp);
            gh_log("FEJOIN direct profile %s title='%s' boot=%c A=%s B=%s entry='%s'", ok ? "ok" : "FAIL", ok ? dp.title.c_str() : "-", ok ? dp.bootletter : '?', ok && dp.disk[0] ? dp.disk[0] : "-", ok && dp.disk[1] ? dp.disk[1] : "-", prof::g_entry_req.c_str()); }
        else if (fk == 3) { GProfile dp; bool ok = gh_profile(fo, dp);
            gh_log("FEJOIN folder profile %s title='%s' A=%s B=%s", ok ? "ok" : "FAIL", ok ? dp.title.c_str() : "-", ok && dp.disk[0] ? dp.disk[0] : "-", ok && dp.disk[1] ? dp.disk[1] : "-"); }
        gh_finish(fk > 0 ? 0 : 1);
    }
}

static void gh_main_tests(const std::string & exedir) {
    if (gApp.titletest) {   /* t39 (T11): 작품 제목이 창 제목에서 120바이트를 넘는 수 - 새 방식 vs 옛 방식 */
        int over_new = 0, over_old = 0, nlong = 0;
        for (auto & g : gApp.ui_.games) {
            std::string tt = g.title; size_t old_len = tt.size() + sizeof(KH_WT_SUFFIX) - 1, new_len = old_len;
            { std::string wt = gh_window_title(g, false); if (g.title.size() > KH_WT_TITLEMAX) nlong++; new_len = wt.size(); }
            if (old_len > 120) over_old++; if (new_len > 120) over_new++;
            { std::string wt2 = gh_window_title(g, false); gh_log("TITLE %s old=%d new=%d short=%s wt_bytes=%d wt=[%s]", g.id.c_str(), (int)old_len, (int)new_len, g.short_t.c_str(), (int)wt2.size(), wt2.c_str()); }
        }
        gh_log("TITLETEST games=%d long=%d window_over legacy=%d new=%d", (int)gApp.ui_.games.size(), nlong, over_old, over_new); printf("TITLETEST games=%d long=%d window_over legacy=%d new=%d\n", (int)gApp.ui_.games.size(), nlong, over_old, over_new); gh_finish(0);
    }
    if (!gApp.logoshot.empty()) { gh_font_init(exedir); static uint32_t lb[640 * 400]; ov::Canvas lc = { lb, 640, 400 }; gh_logo_draw(lc); gh_png(gApp.logoshot.c_str(), lb, 640, 400); gh_log("LOGOSHOT %s", gApp.logoshot.c_str()); gh_finish(0); }   /* t52d (#129) */
    if (!gApp.uitest_dir.empty()) { gh_font_init(exedir); gh_uitest(); gh_finish(0); }
}

#ifdef _WIN32
/* build 11 (rename): first start in a renamed folder without saves -> copy the sibling "Kyuhachi\saves" tree (never overwrite, never delete) */
static int kh_copy_tree(const std::wstring & a, const std::wstring & b) {
    int n = 0; CreateDirectoryW(b.c_str(), NULL); WIN32_FIND_DATAW fd;
    HANDLE hf = FindFirstFileW((a + L"\\*").c_str(), &fd); if (hf == INVALID_HANDLE_VALUE) return 0;
    do { const std::wstring nm = fd.cFileName; if (nm == L"." || nm == L"..") continue;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) n += kh_copy_tree(a + L"\\" + nm, b + L"\\" + nm);
        else if (CopyFileW((a + L"\\" + nm).c_str(), (b + L"\\" + nm).c_str(), TRUE)) n++;
    } while (FindNextFileW(hf, &fd));
    FindClose(hf); return n;
}
static void kh_migrate_saves(const std::string & exedir) {
    wchar_t full[1024]; const DWORD fl = GetModuleFileNameW(NULL, full, 1024); if (fl == 0 || fl >= 1024) { gh_log("MIGRATE skip: module path fail exedir=%s", exedir.c_str()); return; }
    std::wstring w(full, fl); const size_t q = w.find_last_of(L"\\/"); if (q == std::wstring::npos) return; w.resize(q);
    while (!w.empty() && (w.back() == L'\\' || w.back() == L'/')) w.pop_back();
    const size_t p = w.find_last_of(L"\\/"); if (p == std::wstring::npos) { gh_log("MIGRATE skip: no parent exedir=%s", exedir.c_str()); return; }
    if (w.substr(p + 1) == L"Kyuhachi") return;
    const std::wstring dst = w + L"\\saves", src = w.substr(0, p) + L"\\Kyuhachi\\saves", mark = dst + L"\\.migrated";
    if (GetFileAttributesW(mark.c_str()) != INVALID_FILE_ATTRIBUTES) return;
    if (GetFileAttributesW(src.c_str()) == INVALID_FILE_ATTRIBUTES) {
        const DWORD ec = GetLastError(); char u8[1200]; u8[0] = 0; WideCharToMultiByte(CP_UTF8, 0, src.c_str(), -1, u8, (int)sizeof(u8) - 1, NULL, NULL);
        gh_log("MIGRATE skip: no old saves err=%lu src=%s", (unsigned long)ec, u8); return; }
    const int n = kh_copy_tree(src, dst); gh_log("MIGRATE saves: %d files copied from the old Kyuhachi folder (old kept)", n);
    { HANDLE hm = CreateFileW(mark.c_str(), GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL); if (hm != INVALID_HANDLE_VALUE) CloseHandle(hm); }
}
#else
static void kh_migrate_saves(const std::string &) {}
#endif
static void gh_main_window(const std::string & exedir) {
    kh_migrate_saves(exedir);
    if (!gApp.headless && !gApp.win) {   /* 0.8.3: it can be open already (gh_early_window) */
        if (gApp.shaderdir.empty()) gApp.shaderdir = gh_exists(exedir + "\\res\\shaders") ? exedir + "\\res\\shaders" : exedir + "\\shaders";
        gh_font_init(exedir);
        if (!gApp.winsize_user) {   /* r017: 저장된 배율/사용자 지정 크기를 복원. 처음이면 4:3 정수배(데스크톱의 90% 안에 들어가는 최대 배) */
            gh_wm_refresh(); SDL_Rect ub; ub.x = ub.y = 0; ub.w = 1920; ub.h = 1080; SDL_GetDisplayUsableBounds(0, &ub);
            if (gApp.ui_.wmult > 0) { int m = gApp.ui_.wmult > gApp.ui_.wmax ? gApp.ui_.wmax : gApp.ui_.wmult; gApp.winw = 640 * m; gApp.winh = 480 * m; gApp.ui_.wmult = m; }
            else if (gApp.ui_.winw >= 160 && gApp.ui_.winh >= 120) { gApp.winw = gApp.ui_.winw > ub.w ? ub.w : gApp.ui_.winw; gApp.winh = gApp.ui_.winh > ub.h ? ub.h : gApp.ui_.winh; gApp.ui_.wmult = 0; }
            else { SDL_DisplayMode dm; int k = 2; if (SDL_GetDesktopDisplayMode(0, &dm) == 0) { k = (int)std::min(dm.w * 0.9 / 640.0, dm.h * 0.9 / 480.0); if (k < 1) k = 1; if (k > 4) k = 4; } if (k > gApp.ui_.wmax) k = gApp.ui_.wmax; gApp.winw = 640 * k; gApp.winh = 480 * k; gApp.ui_.wmult = k; }
            if (gApp.ui_.wmult == 0 && gApp.ui_.winw < 160) { gApp.ui_.winw = gApp.winw; gApp.ui_.winh = gApp.winh; }
        }
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2); SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1);
#if defined(__ANDROID__)
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);   /* t57a: GLES2 context */
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2); SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
#endif
        SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1); SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 0);
        const int wd_ = gApp.win_disp > 0 && gApp.win_disp < SDL_GetNumVideoDisplays() ? gApp.win_disp : 0; int wx_ = SDL_WINDOWPOS_CENTERED_DISPLAY(wd_), wy_ = wx_;   /* K-422: the same place as the window before, if it is still on a screen */
        if (gApp.win_at && gApp.windowed) for (int d_ = 0; d_ < SDL_GetNumVideoDisplays(); d_++) { SDL_Rect r_; const int mx_ = gApp.win_x + gApp.winw / 2, my_ = gApp.win_y + 10; if (SDL_GetDisplayUsableBounds(d_, &r_) == 0 && mx_ >= r_.x && mx_ < r_.x + r_.w && my_ >= r_.y && my_ < r_.y + r_.h) { wx_ = gApp.win_x; wy_ = gApp.win_y; } }
        Uint32 wf = SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | (gApp.windowed && gApp.win_maxi ? SDL_WINDOW_MAXIMIZED : 0) | (gApp.windowed ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP) | (gApp.hidewin ? SDL_WINDOW_HIDDEN : 0);
        gApp.win = SDL_CreateWindow(KH_DISPNAME, wx_, wy_, gApp.winw, gApp.winh, wf); /*E1R*/
        if (const char * tk = getenv("KH_TESTKEYS")) {   /* K-420 test-only: "ms:Key,ms:Key" pressed by timer, so the launcher can be driven in a hidden window */
            for (std::string s = tk; !s.empty();) { const size_t c = s.find(','); const std::string e = s.substr(0, c); s = c == std::string::npos ? std::string() : s.substr(c + 1); const size_t q = e.find(':'); if (q == std::string::npos) continue; const SDL_Keycode k = SDL_GetKeyFromName(e.c_str() + q + 1); if (k == SDLK_UNKNOWN) continue;
                struct T { static Uint32 SDLCALL go(Uint32, void * p) { for (int d = 1; d >= 0; d--) { SDL_Event v; SDL_zero(v); v.type = d ? SDL_KEYDOWN : SDL_KEYUP; v.key.keysym.sym = (SDL_Keycode)(intptr_t)p; v.key.keysym.scancode = SDL_GetScancodeFromKey(v.key.keysym.sym); v.key.state = d ? SDL_PRESSED : SDL_RELEASED; SDL_PushEvent(&v); } return 0; } }; SDL_AddTimer((Uint32)atoi(e.c_str()), T::go, (void *)(intptr_t)k); } }
        if (gApp.win) {
            gApp.glctx = SDL_GL_CreateContext(gApp.win);
            if (gApp.glctx) {
                gApp.fb_mtx = SDL_CreateMutex();
                gApp.use_gl = gl_init_all();
                if (gApp.use_gl) {
                    gApp.vsync = SDL_GL_SetSwapInterval(1) == 0;
                    SDL_GL_MakeCurrent(gApp.win, NULL);
                    gApp.glthr = SDL_CreateThread(gl_thread, "gensei_gl", NULL);
                    if (!gApp.glthr) { gh_log("GL: thread create FAIL"); gApp.use_gl = false; SDL_GL_MakeCurrent(gApp.win, gApp.glctx); }
                }
                if (!gApp.use_gl) { SDL_GL_DeleteContext(gApp.glctx); gApp.glctx = NULL; }
            } else gh_log("GL: context create FAIL: %s", SDL_GetError());
            if (!gApp.use_gl) {   /* 폴백: 소프트웨어 렌더러(nearest, 비율 유지 논리 크기) */
                SDL_DestroyWindow(gApp.win);
                gApp.win = SDL_CreateWindow(KH_DISPNAME, wx_, wy_, gApp.winw, gApp.winh, SDL_WINDOW_RESIZABLE | (gApp.windowed ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP) | (gApp.hidewin ? SDL_WINDOW_HIDDEN : 0)); /*E1R*/
                SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
                if (gApp.win) { gApp.ren = SDL_CreateRenderer(gApp.win, -1, 0); }
            }
        }
        if (!gApp.win || (!gApp.use_gl && !gApp.ren)) { gh_log("ERROR: no window/renderer: %s", SDL_GetError()); gh_msgbox(phr_("화면(창)을 만들 수 없습니다.\n그래픽 드라이버를 확인해 주세요. (로그: logs 폴더)")); gh_finish(5); }
#if defined(__ANDROID__)
        SDL_StopTextInput();   /* SDL2 starts text input by default, which raises the Android IME */
#endif
        if (gApp.win) { SDL_AddEventWatch(gh_ev_watch, NULL); gApp.wm_ew = gApp.winw; gApp.wm_eh = gApp.winh; gApp.wm_expect_until = SDL_GetTicks() + 2000u; gh_wm_refresh(); SDL_EventState(SDL_SYSWMEVENT, SDL_ENABLE); gh_titlebar_apply("create", true); }
        gh_log("window=%p gl=%d vsync=%d renderer=%p fullscreen=%d size=%dx%d fit=%d shader=%d curve=%.3f shaderdir=%s", (void *)gApp.win, (int)gApp.use_gl, (int)gApp.vsync, (void *)gApp.ren, gApp.windowed ? 0 : 1, gApp.winw, gApp.winh, (int)gApp.fit, (int)gApp.shader, (double)gApp.curve, gApp.shaderdir.c_str());
    }
#if defined(__ANDROID__)
    /* K-171b-fix3 ③: 시작 이전은 창이 뜬 뒤 실행(진행 화면이 보이게). headless는 창이 없으니 예전처럼 여기서. */
    if (g_kha_migrate_pending && !g_early_win) {
        g_kha_migrate_pending = false;
        if (!g_kha_datadir_missing && gh_all_files_ok())
            kha_datadir_migrate_run(gApp.exedir, gApp.ui_.gamefolder, std::string(), KHA_BASE, true);
        else gh_log("K171B3 deferred skip (missing or no permission)");
    }
#endif
}

static void gh_main_select(std::string & id, const bool & ui_mode, const bool & outdir_auto, const std::string & exedir) {
    if (ui_mode && id.empty()) {   /* p689: --gamefile hit fills id -> direct boot */
        std::string chosen; if (!gh_ui_main(chosen)) { gh_log("ui: quit"); gh_finish(0); }
        id = chosen;
        if (!gh_profile(id, gApp.prof_)) { gh_log("ERROR: unknown profile '%s'", id.c_str()); gh_msgbox(phr_("알 수 없는 작품입니다.")); gh_finish(1); }
        if (gApp.cur_game >= 0 && gApp.cur_game < (int)gApp.ui_.games.size()) gh_rebuild_fds(gApp.prof_, gApp.ui_.games[gApp.cur_game]);
        { auto in = gApp.prof_.kv.find("install"); auto en = gApp.prof_.kv.find("entry_name"); if (in != gApp.prof_.kv.end() && !in->second.empty() && en != gApp.prof_.kv.end()) { FILE * pf = fopen((exedir + "\\install_pending.tsv").c_str(), "wb"); if (pf) { fprintf(pf, "%s\t%s\n", id.c_str(), en->second.c_str()); fclose(pf); } } }
        if (outdir_auto) {   /* UI 단계 로그는 logs\menu, 게임 로그는 logs\<작품> */
            { std::string d = exedir + "\\logs\\" + id; plat::mkdir(d.c_str()); FILE * nlg = fopen((d + "\\kyuhachi_log.txt").c_str(), "w");   /* t146: 게임 로그 dir 이 안 열리면 공용(menu) 로그에 계속 기록 */
              if (nlg) { if (gApp.log) { fflush(gApp.log); fclose(gApp.log); } gApp.outdir = d; gApp.log = nlg; gApp.log_t0 = SDL_GetTicks(); }
              else gh_log("LOGFALLBACK: cannot open game log folder, continuing in the shared (menu) log: %s (errno=%d)", d.c_str(), errno); }
            gApp.note.clear(); gApp.note_until = 0;   /* K-409: 메뉴에서 뜬 안내는 게임에 안 가져간다 */
            gh_log("gensei_host " GENSEI_BUILD_ID " game start from UI: '%s' resume_slot=%d noB=%d", id.c_str(), gApp.resume_slot, (int)gApp.noB);
            gh_input_flush_entry("menu-game-entry");   /* K-041R-s1: 메뉴→게임 진입 입력 큐 비우기 */
        }
    } else {
        {   /* K-187: 직접·gamefile 실행도 직전 1작품 확인. 파일이 없으면 부팅하지 않는다 */
            int pv_ = gh_k187_preexec(id);
            if (pv_ == 1) { gh_log("K187 preexec %s missing -> no boot", id.c_str()); gh_msgbox(gApp.note.empty() ? phr_("파일이 바뀌었습니다") : gApp.note.c_str()); gh_finish(1); }
            if (pv_ == 0) { GProfile np_; if (gh_profile(id, np_)) gApp.prof_ = np_; }
        }
        for (size_t i = 0; i < gApp.ui_.games.size(); i++) if (gApp.ui_.games[i].id == id) gApp.cur_game = (int)i;
        if (gApp.cur_game >= 0 && gApp.cur_game < (int)gApp.ui_.games.size()) gh_rebuild_fds(gApp.prof_, gApp.ui_.games[gApp.cur_game]);
        if (!gApp.headless) { gh_refresh_game_slots(gApp.cur_game); }
    }
}

static void gh_main_prep(std::string & id, const std::string & exedir) {
    if (gApp.uitest_dir.empty() && !gh_any_font_bmp(NULL)) {   /* #500 (t52b #127 대체): 글꼴 BMP 0개여도 막지 않는다 - gh_default_font_path 가 빈 글꼴(res\.nofont.bin)을 건네고 화면 안내만 한다 */
        gh_log("WARN: 글꼴 BMP(anex86 형식 524,350 B) 없음: %s\\res\\fonts -> 빈 글꼴로 시작", exedir.c_str());
#if defined(__ANDROID__)
        gh_log("KHA fontdiag: fontdir=%s (E3R)", ov::g_kha_fontdir.empty() ? "(auto)" : ov::g_kha_fontdir.c_str());
#endif
        gApp.osd = phr_("글꼴 없음: 앱 기본 글꼴로 실행합니다 (글자가 다르게 보일 수 있음)"); gApp.osd_until = SDL_GetTicks() + 8000u;
    }
    gApp.pid = id;   /* t51a: 창 안 전환이 프로필을 다시 읽을 때 쓰는 작품 id */
    if (gApp.uitest_dir.empty()) {
        if (!gApp.imgdir_given && !gApp.prof_.imgdir.empty()) gApp.imgdir = gApp.prof_.imgdir;
        { auto mk = gApp.prof_.kv.find("mouse"); gApp.mouse_game = (mk != gApp.prof_.kv.end() && !mk->second.empty() && mk->second != "none") || !gApp.amouse.empty() || (gApp.prof_.disk[0] == NULL && gApp.prof_.disk[1] == NULL && gApp.prof_.disk[2] == NULL && gApp.prof_.disk[3] == NULL && !gApp.prof_.cd.empty()); /* t38cd: 내장 DOS(CD 슬롯)는 마우스를 기본 연결 */ gh_log("mouse: 이 작품의 마우스 = %s (호스트 마우스 입력 %s)", mk == gApp.prof_.kv.end() ? "(미지정)" : mk->second.c_str(), gApp.mouse_game ? "연결" : "연결 안 함"); }
        kh_vm_est_reset();   /* K-184 #13: 부팅 때 커서 추정 리셋(첫 탭은 모서리 맞춤) */
        gh_apply_profile_input(gApp.prof_);
        gh_apply_touch_input(false);   /* t859-K: 부팅 때 저장된 터치 배치 로드(기본값이면 t858과 동일) */
        /* t36cd: 디스크는 없고 CD 슬롯만 있으면 내장 DOS(셸)로 부팅해 D: 에 CD 를 올린다. 디스크도 CD 도 있으면 CD 는 이 시험 빌드에서 무시(게스트 IDE 연결은 범위 밖) */
        gApp.dosfd = gApp.prof_.kv.count("dosfd") && gApp.prof_.kv["dosfd"] == "1" && (gApp.prof_.disk[0] != NULL || gApp.prof_.disk[1] != NULL) && gApp.prof_.disk[2] == NULL && gApp.prof_.disk[3] == NULL;
        { /* 2d (#580): 시작을 막지 않는다 - 디스크 없음(B3)·부팅 드라이브에 디스크 없음(B4)·부트 섹터가 빈 데이터 디스크(B6)는 내장 DOS 프롬프트로 열고 화면 위에 이유 한 줄 */
            bool nod_ = gApp.prof_.disk[0] == NULL && gApp.prof_.disk[1] == NULL && gApp.prof_.disk[2] == NULL && gApp.prof_.disk[3] == NULL; int bi_ = gApp.prof_.bootletter - 'A'; const char * why_ = NULL;
            gApp.dosgame = gh_is_dosgame(gApp.prof_); kbt::g_dos = gApp.dosgame;   /* K-409 */
            if (gApp.dosgame) { }
            else if (nod_ && gApp.prof_.cd.empty()) why_ = phr_("dos_why_nodisk");
            else if (!nod_ && !gApp.dosfd && bi_ >= 0 && bi_ < 4 && gApp.prof_.disk[bi_] == NULL) why_ = phr_("dos_why_noboot");
            else if (!nod_ && !gApp.dosfd && bi_ >= 0 && bi_ < 2 && gApp.prof_.disk[bi_] != NULL) { prof::ImgInfo ii_ = prof::probe(gApp.prof_.disk[bi_]); prof::probe_boot(ii_); if (prof::fmt_supported(ii_.fmt) && !ii_.boot_ok) why_ = phr_("dos_why_data"); }
            gApp.dosmode = gApp.dosgame || gApp.dosfd || (nod_ && !gApp.prof_.cd.empty()) || why_ != NULL;
            if (why_) { gApp.osd = why_; gApp.osd_until = SDL_GetTicks() + 12000u; gh_log("DOS prompt open: %s", why_); } }
        gApp.cdguest = !gApp.prof_.cd.empty() && !gApp.dosmode;   /* hanacd: 디스크+CD 공존 → 게스트 CD 장치로 장착(main_core.h) */
        if (gApp.cdguest) gh_log(T("hanacd: 디스크와 cd 가 함께 있음 - cd 를 게스트 IDE CD 장치로 장착: %s"), gApp.prof_.cd.c_str());
        if (!gApp.dosmode && !gApp.prof_.disk[0] && !gApp.prof_.disk[1] && !gApp.prof_.disk[2] && !gApp.prof_.disk[3]) { gh_log("ERROR: 부팅 가능한 디스크 없음 (%s)", gApp.prof_.reason.c_str()); gh_msgbox(phr_("이 작품은 바로 부팅할 수 있는 디스크가 없습니다.\n(하드 설치 전용이거나 지원하지 않는 형식입니다)")); gh_finish(1); }
    }
    if (!gApp.headless) {
        gApp.ui_.cur = gApp.cur_game;
        { FILE * zf_ = fopen(gApp.cfgpath.c_str(), "rb"); int ex_ = zf_ != NULL; if (zf_) fclose(zf_); int cg_ = gApp.cur_game; bool ht_ = cg_ >= 0 && cg_ < (int)ui::Ui::MAXG && gApp.ui_.has_t[cg_]; gh_log("SETDIAG %s path=%s file=%d g[scan=%d mask=%d bleed=%d glow=%d curve=%d ratio=%d] cur_game=%d has_t=%d games=%d", "before-first-apply", gApp.cfgpath.c_str(), ex_, gApp.ui_.g.scan, gApp.ui_.g.mask, gApp.ui_.g.bleed, gApp.ui_.g.glow, gApp.ui_.g.curve, gApp.ui_.g.ratio, cg_, (int)ht_, (int)gApp.ui_.games.size()); } gh_apply_settings(gApp.ui_.effective(gApp.cur_game), false);
        if (gApp.win) {   /* t39 (T11): 창 제목은 120바이트 이내 - 길면 short= 또는 자동 줄임 */
            SDL_SetWindowTitle(gApp.win, gh_window_title(gApp.ui_.games[gApp.cur_game], gApp.titlelegacy).c_str()); }
        if (!gApp.noboot && gApp.ui_.effective(gApp.cur_game).boot == 0) gh_boot_seq(false);   /* 짧은 헤더 + Now Loading (≤0.5초), 건너뛰기 가능 */
    }
}
