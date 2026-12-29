#pragma once
#include <sys/system_properties.h>
#include "app/kh_datadir.h"  /* K-171b: root 하위 우선 (1단계 경로 층) */
/* android_ext.h -- t137 (지시 #490, 공지 482~486): 안드로이드 전용.
 * 라이브러리 기본 폴더 = 내부 저장소/Kyuhachi (games\ fonts\), 등록 폴더 목록, 패드 라벨 방식, 소리 버퍼, 앱 생명주기·장치 로그, 상태 불러오기 진단.
 * 설정은 <앱 폴더>\android.ini (padlayout_android= auto|retro|xbox · sndbuf= 0..3 · cpucore_android= 0|1 · lib= 경로 여러 줄). settings.ini 키는 건드리지 않는다. (K-001) */
#include <string>
#include <vector>
#include <map>
#include <string>
#include <algorithm>   /* E3R: SD 후보 정렬 */
#include <dirent.h>   /* E3R: /storage 열거 */
static const char * const KHA_BASE = "/storage/emulated/0/Kyuhachi";   /* 사용자에게는 「내부 저장소/Kyuhachi」 로만 보인다 */
static std::vector<std::string> g_kha_libs;
static volatile bool g_kha_fg = false;
static std::string kha_cfgpath(void) { return gApp.exedir + "\\android.ini"; }
static bool kha_pad_is_retro(SDL_JoystickID id) {   /* t147 (공지522): 패드 이름에 xbox/ps 가 없으면 닌텐도 배치(retro) */
    if (ov::g_lblcfg == 1) return true; if (ov::g_lblcfg == 2) return false;
    SDL_GameController * gc = SDL_GameControllerFromInstanceID(id); const char * nm = gc ? SDL_GameControllerName(gc) : NULL;
    return gensei_padkind_of(nm) == 0;
}
/* K-133: retro pads get a swapped SDL mapping (a<->b, x<->y) once, instead of rewriting button numbers event by event.
   The per-event rewrite let a press and its release arrive as different buttons on the device (A/B randomly reversed). */
static std::map<std::string, std::string> g_kha_orig;   /* guid -> mapping as SDL had it */
static std::map<std::string, int> g_kha_swapped;        /* guid -> 1 swapped mapping is active */
static std::string kha_swap_mapping(const std::string & m) {
    std::vector<std::string> f; std::string cur;
    for (char c : m) { if (c == ',') { f.push_back(cur); cur.clear(); } else cur += c; }
    if (!cur.empty()) f.push_back(cur);
    std::string out;
    for (size_t i = 0; i < f.size(); i++) {
        std::string t = f[i];
        if (t.size() > 2 && t[1] == ':') {
            if (t[0] == 'a') t[0] = 'b'; else if (t[0] == 'b') t[0] = 'a'; else if (t[0] == 'x') t[0] = 'y'; else if (t[0] == 'y') t[0] = 'x';
        }
        out += t; out += ',';
    }
    return out;
}
/* K-406: L2 · R2 가 세기 없이 눌림만 보내는 패드(SDL 의 b15 · b16)는 SDL 표에 자리가 없어 L2 · R2 줄이 안 먹었다. 표에 넣어 준다.
   그 버튼을 이미 추가 버튼으로 등록해 쓰는 분은 두 키가 같이 나가지 않게 그대로 둔다 */
static std::string kha_digital_trig(std::string m) {
    static const char * const T[2] = { "lefttrigger:", "righttrigger:" };
    for (int q = 0; q < 2; q++) {
        if (m.find(std::string(",") + T[q]) != std::string::npos) continue;
        const std::string id = "joy|" + std::to_string(15 + q) + "|"; bool reg = false;
        for (int n = 0; n < 8 && !reg; n++) { auto it = gApp.ui_.gpad.find("btn_xreg" + std::to_string(n)); reg = it != gApp.ui_.gpad.end() && it->second.compare(0, id.size(), id) == 0; }
        if (reg) continue;
        if (!m.empty() && m.back() != ',') m += ','; m += std::string(T[q]) + "b" + std::to_string(15 + q) + ","; }
    return m;
}
static void kha_pad_apply(int idx) {   /* device index */
    if (idx < 0 || idx >= SDL_NumJoysticks() || !SDL_IsGameController(idx)) return;
    char guid[40] = { 0 }; SDL_JoystickGetGUIDString(SDL_JoystickGetDeviceGUID(idx), guid, sizeof guid);
    const char * nm = SDL_GameControllerNameForIndex(idx);
    const int want = (ov::g_lblcfg == 1) ? 1 : (ov::g_lblcfg == 2) ? 0 : (gensei_padkind_of(nm) == 0 ? 1 : 0);
    if (g_kha_swapped.count(guid) && g_kha_swapped[guid] == want) return;
    if (!g_kha_orig.count(guid)) { char * m = SDL_GameControllerMappingForDeviceIndex(idx); if (!m) return; g_kha_orig[guid] = m; SDL_free(m); }
    const std::string om = kha_digital_trig(g_kha_orig[guid]);
    if (!want && !g_kha_swapped.count(guid) && om == g_kha_orig[guid]) { g_kha_swapped[guid] = 0; return; }
    const std::string map = want ? kha_swap_mapping(om) : om;
    const int rc = SDL_GameControllerAddMapping(map.c_str());
    g_kha_swapped[guid] = want;
    gh_log("KHA padswap mapping %s rc=%d trig=%s name='%s'", want ? "swapped (A<->B, X<->Y)" : "original", rc, om == g_kha_orig[guid] ? "axis" : "b15/b16", nm ? nm : "?");
}
static int SDLCALL kha_pad_swap_watch(void *, SDL_Event * e) {
    if (e->type == SDL_CONTROLLERDEVICEADDED) kha_pad_apply(e->cdevice.which);
    else if (e->type == SDL_CONTROLLERBUTTONUP) {   /* layout setting may have changed: re-apply between presses only */
        for (int i = 0; i < SDL_NumJoysticks(); i++) if (SDL_JoystickGetDeviceInstanceID(i) == e->cbutton.which) kha_pad_apply(i);
    }
    return 0;
}
static void kha_pad_swap_reg(void) { static bool r = false; if (r || !SDL_WasInit(SDL_INIT_VIDEO)) return; r = true; SDL_AddEventWatch(kha_pad_swap_watch, NULL); for (int i = 0; i < SDL_NumJoysticks(); i++) kha_pad_apply(i); gh_log("KHA padswap watch registered (mapping swap for retro pads)"); }
static bool kha_x86_device(void) { char v[PROP_VALUE_MAX] = ""; __system_property_get("ro.product.cpu.abilist", v); return strncmp(v, "x86", 3) == 0; }   /* its own ABI comes first in the list */
static void kha_cfg_load(void) {
    if (kha_x86_device()) { ov::g_cpucore = 0; gh_log("KHA x86 device (ARM is translated): CPU core starts as normal"); }   /* K-421: the translator of Android emulators gets code made at run time wrong and the app dies. A choice in android.ini comes after this */
    kha_pad_swap_reg();
    ov::g_kha_save = kha_cfg_save;
    g_kha_libs.clear();
    bool got_pl = false, got_cc = false;   /* K-001: 새 이름이 있으면 옛 이름 줄은 무시 */
    FILE * f = fopen(kha_cfgpath().c_str(), "r"); if (!f) { gh_log("KHA cfg: android.ini missing (defaults padlayout_android=auto sndbuf=%d)", ov::g_sndbuf); return; }
    char ln[1100];
    while (fgets(ln, sizeof ln, f)) {
        std::string s = ln; while (!s.empty() && (s.back() == '\n' || s.back() == '\r')) s.pop_back();
        size_t e = s.find('='); if (e == std::string::npos) continue; std::string k = s.substr(0, e), v = s.substr(e + 1);
        if (k == "padlayout_android") { ov::g_lblcfg = (v == "retro") ? 1 : (v == "xbox") ? 2 : 0; got_pl = true; }
        else if (k == "padlayout" && !got_pl) ov::g_lblcfg = (v == "retro") ? 1 : (v == "xbox") ? 2 : 0;   /* K-001: 옛 이름 호환(새 이름이 파일에 있으면 무시) */
        else if (k == "sndbuf") { int n = atoi(v.c_str()); if (n >= 0 && n < 4) ov::g_sndbuf = n; }
        else if (k == "cpucore_android") { ov::g_cpucore = atoi(v.c_str()) ? 1 : 0; got_cc = true; }   /* t733: 줄이 없으면 기본(빠름) (K-001) */
        else if (k == "cpucore" && !got_cc) { ov::g_cpucore = atoi(v.c_str()) ? 1 : 0; }   /* K-001: 옛 이름 호환 */
        /* lib= (extra folders of 0.8.1 and earlier) is not read: there is no screen left to take one out again (K-421) */
        else if (k == "fontdir") ov::g_kha_fontdir = v;   /* E3R */
    }
    fclose(f);
    gh_log("KHA cfg: padlayout_android=%s sndbuf=%d libs=%d", ov::g_lblcfg == 1 ? "retro" : ov::g_lblcfg == 2 ? "xbox" : "auto", ov::g_sndbuf, (int)g_kha_libs.size());
}
static void kha_cfg_save(void) {
    std::string keep_dd = khd::read_datadir_ini(gApp.exedir);   /* K-171b 2단계: datadir= 유지(덮어쓰기 때 지우지 않는다) */
    std::string keep_sd = khd::read_ini_value(gApp.exedir, "savedir");   /* K-171b-fix: savedir= 핀 유지 */
    std::string keep_mg = khd::read_ini_value(gApp.exedir, "migrated"); const std::string keep_as = khd::read_ini_value(gApp.exedir, "appsaves");   /* K-171b-3: 이전 완료 표시 유지 */
    const std::string keep_v1 = khd::read_ini_value(gApp.exedir, "vibe_snd"), keep_v2 = khd::read_ini_value(gApp.exedir, "vibe_sens");   /* written by hand (gfx_events.h) */
    FILE * f = fopen(kha_cfgpath().c_str(), "w"); if (!f) { gh_log("KHA cfg: save failed"); return; }
    fprintf(f, "padlayout_android=%s\nsndbuf=%d\n", ov::g_lblcfg == 1 ? "retro" : ov::g_lblcfg == 2 ? "xbox" : "auto", ov::g_sndbuf);
    fprintf(f, "cpucore_android=%d\n", ov::g_cpucore);   /* t733 (K-001) */
    for (auto & d : g_kha_libs) fprintf(f, "lib=%s\n", d.c_str());
    if (!ov::g_kha_fontdir.empty()) fprintf(f, "fontdir=%s\n", ov::g_kha_fontdir.c_str());   /* E3R */
    if (!keep_dd.empty()) fprintf(f, "datadir=%s\n", keep_dd.c_str());   /* K-171b 2단계 */
    if (!keep_sd.empty()) fprintf(f, "savedir=%s\n", keep_sd.c_str());   /* K-171b-fix */
    if (!keep_as.empty()) fprintf(f, "appsaves=%s\n", keep_as.c_str());   /* K-412 */
    if (!keep_v1.empty()) fprintf(f, "vibe_snd=%s\n", keep_v1.c_str()); if (!keep_v2.empty()) fprintf(f, "vibe_sens=%s\n", keep_v2.c_str());
    if (!keep_mg.empty()) fprintf(f, "migrated=%s\n", keep_mg.c_str());   /* K-171b-3 */
    fclose(f);
}
static void kha_datadir_startup(ui::Ui & U) {   /* K-171b 2단계: 시작 묻기(창이 뜬 뒤, 메뉴 있을 때만) */
    kha_datadir_startup_core(U, gApp.exedir, gh_all_files_ok(), kha_run_kind());
}
static bool kha_dir_empty(const std::string & p);   /* K-353: 정의는 아래 (kha_datadir_pick 보다 먼저 선언) */
static bool kha_datadir_pick(void) {   /* K-171b 2단계: 설정 줄·묻기 공통(고르면 저장) */
    std::string d;
    if (!gh_folder_explorer(phr_("데이터 폴더"), d)) { gh_log("K171B2 pick cancel"); return false; }
    while (d.size() > 1 && (d.back() == '/' || d.back() == '\\')) d.pop_back();
    if (!plat::exists(d)) { gh_log("K171B2 pick missing %s", d.c_str()); return false; }
    {   /* K-194: 게임 폴더(와 그 안)·기본 폴더의 games/saves 는 데이터 폴더로 받지 않는다(세이브 위치가 헷갈림 - 토르 실사용) */
        std::string gf = gApp.ui_.gamefolder; while (gf.size() > 1 && (gf.back() == '/' || gf.back() == '\\')) gf.pop_back();
        const std::string df = khd::default_root();
        auto lc_ = [](std::string v) { for (char & c : v) if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a'); return v; };   /* 대소문자만 다른 Games/Saves 도 같은 폴더(안드 공유 저장소) */
        auto in_ = [&](const std::string & b0) { const std::string a = lc_(d), b = lc_(b0); return !b.empty() && (a == b || (a.size() > b.size() && a.compare(0, b.size(), b) == 0 && (a[b.size()] == '/' || a[b.size()] == '\\'))); };
        if ((lc_(gf) != lc_(df) && in_(gf)) || in_(df + "/games") || in_(df + "/saves")) { gh_log("K194 pick refused (game or save folder) %s", d.c_str()); gh_msgbox(phr_("게임 폴더나 세이브 폴더는 데이터 폴더로 고를 수 없습니다. 그 바깥 폴더를 골라 주세요.")); return false; }
    }
    std::string old_root = khd::root_for(gApp.exedir);   /* K-171b-3: 이전 원본(바꾸기 전 root) */
    if (khd::save_datadir_ini(gApp.exedir, d) != 0) { gh_log("K171B2 pick save fail"); return false; }
    khd::set_session_root(std::string());
    kha_datadir_refresh(gApp.exedir);
    bool follow_ = khd::follow_gamefolder(gApp.ui_.gamefolder, d, gh_all_files_ok(), khd::ujoin(gApp.exedir, "games"), kha_dir_empty(khd::ujoin(gApp.exedir, "games")));   /* K-353 */
    if (!follow_ && !old_root.empty() && gApp.ui_.gamefolder == khd::ujoin(old_root, "games")) { gApp.ui_.gamefolder = khd::ujoin(d, "games"); follow_ = true; }   /* K-197: 데이터 폴더를 따라갔던 게임 폴더는 되돌릴 때도 따라온다(토르: games/games 에 남던 것) */
    if (follow_) { ui::settings_save(gApp.ui_, gApp.cfgpath); gh_log("K171B2 pick follow gamefolder -> %s", gApp.ui_.gamefolder.c_str()); }
    if (g_kha_datadir_missing) {   /* K-171b-fix2 ②: 묻기 전 대체 파생 savedir 은 옛 위치가 아니라 핀 제외 */
        gh_log("K171B2 pin skipped (previous datadir was missing)");
        g_kha_datadir_missing = false;
    } else kha_datadir_pin(gApp.exedir, gApp.savedir, gApp.ui_.gamefolder + "/saves");   /* K-171b-fix */
    kha_datadir_migrate_run(gApp.exedir, gApp.ui_.gamefolder, old_root, KHA_BASE, gh_all_files_ok());   /* K-171b-3: 새 폴더에 없는 것만 복사 */
    gApp.note = std::string(phr_("데이터 폴더")) + ": " + d; gApp.note_until = SDL_GetTicks() + 6000u;
    gh_log("K171B2 pick ok root=%s", d.c_str());
    return true;
}
static void kha_datadir_first_no(void) {   /* K-171b-fix3 ④: 첫 묻기 No/× = 기본 폴더 유지 + 기록(다시 묻지 않음) */
    const std::string d = khd::default_root();
    if (khd::save_datadir_ini(gApp.exedir, d) != 0) { gh_log("K171B2 first no save fail"); return; }
    khd::set_session_root(std::string());
    kha_datadir_refresh(gApp.exedir);
    gApp.note = std::string(phr_("데이터 폴더")) + ": " + d; gApp.note_until = SDL_GetTicks() + 6000u;
    gh_log("K171B2 first no -> default saved %s", d.c_str());
}
static bool kha_dir_empty(const std::string & p) {   /* K-353: 앱 속 기본 폴더가 비었는가 (없으면 빈 것으로) */
    DIR * d = opendir(p.c_str()); if (!d) return true;
    bool empty = true; struct dirent * e; while ((e = readdir(d)) != NULL) { if (e->d_name[0] && strcmp(e->d_name, ".") && strcmp(e->d_name, "..")) { empty = false; break; } }
    closedir(d); return empty;
}
static void kha_lib_init(void) {
    const std::string dd = khd::read_datadir_ini(gApp.exedir);
    g_kha_datadir_missing = (!dd.empty() && !plat::exists(dd));   /* K-171b-fix2 ①: 지정 폴더가 없으면 만들지도 따라가지도 않는다 */
    if (g_kha_datadir_missing) {
        gh_log("K171B2 datadir missing %s (no mkdir/follow/migrate; ask at menu)", dd.c_str());
    } else {
    const bool pok0 = gh_all_files_ok();   /* K-353: 권한 없으면 게임 폴더를 정하지 않는다 */
    if (pok0) {
        std::string b = khd::root_for(gApp.exedir);   /* K-171b: 지정 datadir=, 없으면 KHA_BASE */
        if (b.empty()) b = KHA_BASE;
        plat::mkdir(b); plat::mkdir(khd::ujoin(b, "games")); plat::mkdir(khd::ujoin(b, "fonts"));
        std::string g = khd::ujoin(b, "여기에_넣으세요.txt");
        if (!plat::exists(g)) { FILE * f = fopen(g.c_str(), "w"); if (f) { fputs(phr_("games 폴더 안에 게임 폴더(.fdi .hdi .d88 등)를 넣고 앱에서 「다시 검색」을 누르세요.\nfonts 폴더에는 글꼴 BMP 를 넣으세요.\n"), f); fclose(f); } }
    }
    {   /* K-353: 게임 폴더 결정 - 권한 있을 때만. 앱 속 빈 기본 폴더에 굳어 있으면 자료 폴더 games 로 옮긴다. 직접 지정은 그대로 */
        if (khd::perm_session_clear(pok0, khd::session_root(), gApp.exedir, khd::read_datadir_ini(gApp.exedir).empty() ? khd::default_root() : khd::read_datadir_ini(gApp.exedir), g_kha_datadir_missing)) khd::set_session_root(std::string());   /* K-372: 권한이 생겼으면 낡은 앱 폴백부터 푼다 (세션 없는 루트로 판정 — root_for는 세션을 먼저 돌려줘 늘 거짓이 된다) */
        std::string r0 = khd::root_for(gApp.exedir);
        if (r0.empty()) r0 = KHA_BASE;
        const std::string appgames = khd::ujoin(gApp.exedir, "games");
        if (khd::follow_gamefolder(gApp.ui_.gamefolder, r0, pok0, appgames, kha_dir_empty(appgames))) {
            ui::settings_save(gApp.ui_, gApp.cfgpath);
            gh_log("KHA game folder = %s (perm=%d)", gApp.ui_.gamefolder.c_str(), pok0 ? 1 : 0);
        } else if (!pok0 && gApp.ui_.gamefolder.empty()) {
            gh_log("K355 no permission: gamefolder not set yet (games under data folder stay hidden until permission is granted)");
        }
    }
    }   /* K-171b-fix2 ① 끝 */
    {   /* K-171b-fix: 권한 거부면 파일 층 전체를 앱 폴더로(묻지도 저장도 않고). 메뉴 묻기보다 먼저(창 전) 확정한다 */
        const bool pok = gh_all_files_ok();
        khd::set_user_writable(pok);
        if (khd::perm_session_clear(pok, khd::session_root(), gApp.exedir, khd::read_datadir_ini(gApp.exedir).empty() ? khd::default_root() : khd::read_datadir_ini(gApp.exedir), g_kha_datadir_missing)) {
            khd::set_session_root(std::string());   /* K-372: 권한이 생기면 앱 폴더 폴백을 푼다 */
            gh_log("K355 permission granted: app fallback cleared [lib]");
        } else if (!pok && khd::session_root() != gApp.exedir) {
            khd::set_session_root(gApp.exedir);
            gh_log("K171B2 perm denied -> app fallback (not saved) [lib]");
        }
    }
    if (!g_kha_datadir_missing) {   /* K-171b-fix3 ③: 시작 이전은 창이 뜬 뒤 실행(진행 화면이 보이게). 여기서 세우고 gh_main_window 끝에서 돌린다 */
        g_kha_migrate_pending = true;
        gh_log("K171B3 deferred (runs after window)");
    }
}
static int gh_scan_gamefolder(const char * why);
static void gh_android_savedir(void);
static void kha_perm_ask_once(void) {   /* 창을 만들기 전(시작 초반) 1회: 모든 파일 접근 허용 화면을 열고, 돌아올 때까지 기다린 뒤 정상 시작 (창이 없을 때 쉬어야 복귀 암전이 없다) */
    if (gh_all_files_ok()) return;
    std::string mk = gApp.exedir + "\\perm_asked.txt";
    if (plat::exists(mk)) { gh_log("KHA all-files access missing (settings screen already opened once)"); return; }
    { FILE * f = fopen(mk.c_str(), "w"); if (f) { fputs("1\n", f); fclose(f); } }
    gh_log("KHA opening all-files access screen (once, before window creation)"); gh_all_files_ask();
    unsigned t0 = SDL_GetTicks(); bool fg = false, bg = false;
    for (;;) {
        SDL_Event ev; while (SDL_PollEvent(&ev)) { if (ev.type == SDL_APP_DIDENTERBACKGROUND) bg = true; if (ev.type == SDL_APP_DIDENTERFOREGROUND) fg = true; }
        if (bg && fg) break; if (SDL_GetTicks() - t0 > 20000u && !bg) break; if (SDL_GetTicks() - t0 > 300000u) break; SDL_Delay(100);
    }
    gh_log("KHA access result: %s (bg=%d fg=%d)", gh_all_files_ok() ? "granted" : "denied", (int)bg, (int)fg);
}
static int kha_scan_extra(const char * why) {
    int tot = 0;
    for (auto & d : g_kha_libs) {
        std::string dir = aw::u8_to_acp(d); if (!aw::dir_exists(dir)) { gh_log("KHA registered folder missing: %s", dir.c_str()); continue; }
        std::vector<aw::Work> ws; aw::collect(dir, 3, ws, true, true); aw::Summary S = gh_add_works(ws, why);
        gh_log("KHA registered folder %s: candidates %d, added %d", dir.c_str(), (int)ws.size(), S.added); tot += S.added;
    }
    return tot;
}
static void kha_lib_add(const std::string & d) {
    for (auto & x : g_kha_libs) if (x == d) return;
    g_kha_libs.push_back(d); kha_cfg_save(); gh_log("KHA folder registered: %s (total %d)", d.c_str(), (int)g_kha_libs.size());
}
static void kha_lib_clear(void) { g_kha_libs.clear(); kha_cfg_save(); }
static void kha_font_dirs(std::vector<std::string> & out) {   /* E3R: ①fontdir ②내부 ③SD ④등록 (⑤앱은 호출 쪽) */
    /* K-171b: ② = root\fonts (datadir= 지정값, 없으면 KHA_BASE). SD·등록 후보는 유지. */
    out.clear();
    if (!ov::g_kha_fontdir.empty()) out.push_back(ov::g_kha_fontdir);
    { std::string r0 = khd::root_for(gApp.exedir);
      if (r0.empty()) r0 = KHA_BASE;
      out.push_back(khd::ujoin(r0, "fonts")); }
    if (gh_all_files_ok()) {   /* E3R: 권한 없으면 SD 후보 스킵 */
        std::vector<std::string> ns; fp_cards(ns);   /* K-415: /storage itself cannot be listed by an app */
        for (size_t i = 0; i < ns.size(); i++) out.push_back("/storage/" + ns[i] + "/Kyuhachi/fonts");
    }
    for (size_t i = 0; i < g_kha_libs.size(); i++) out.push_back(g_kha_libs[i] + "/fonts");
    std::vector<std::string> u;   /* E3R: 중복 제거(순서 유지) */
    for (size_t i = 0; i < out.size(); i++) { bool dup = false;
        for (size_t k = 0; k < u.size(); k++) if (u[k] == out[i]) dup = true;
        if (!dup) u.push_back(out[i]); }
    out.swap(u);
}
static std::string kha_font_lookup(const std::string & name) {   /* E3R: ①→②→③→④, 없으면 빈 문자열 */
    std::vector<std::string> ds; kha_font_dirs(ds);
    for (size_t i = 0; i < ds.size(); i++) { std::string p = ds[i] + "/" + name + ".bmp"; if (plat::exists(p)) return p; }
    return std::string();
}
static bool kha_is_sd(const std::string & p) {   /* E3R: /storage/UUID (emulated 제외) */
    if (p.compare(0, 9, "/storage/") != 0) return false;
    return p.compare(9, 9, "emulated/") != 0;
}
static void kha_font_rescan(void) {   /* E3R: 목록 다시 찾기 + 한 줄 안내 */
    gh_font_rebuild();
    int okf = 0; std::string sdn;
    for (size_t i = 0; i < gApp.ui_.fonts.size(); i++) {
        const ui::UiFont & f = gApp.ui_.fonts[i];
        if (!f.ok) continue;
        if (!ov::g_kha_fontdir.empty() && f.path.compare(0, ov::g_kha_fontdir.size(), ov::g_kha_fontdir) == 0) okf++;
        if (sdn.empty() && kha_is_sd(f.path)) sdn = f.name;
    }
    if (!ov::g_kha_fontdir.empty() && okf == 0) {
        gApp.note = T("글꼴 폴더를 못 찾음 - 직접 지정하세요"); gApp.note_until = SDL_GetTicks() + 8000u;
    } else if (!sdn.empty()) {
        gApp.note = std::string(T("SD카드에서 글꼴 찾음: ")) + sdn; gApp.note_until = SDL_GetTicks() + 6000u;
    }
    gh_log("KHA fontrescan: fonts=%d fontdir=%s", (int)gApp.ui_.fonts.size(),
        ov::g_kha_fontdir.empty() ? "(auto)" : ov::g_kha_fontdir.c_str());
}
static void kha_fontdir_set(const std::string & d) {   /* E3R: fontdir 저장 → 다시 찾기 */
    ov::g_kha_fontdir = d; kha_cfg_save(); kha_font_rescan();
}
static bool kha_fontdir_pick(void) {   /* E3R: 폴더 고르기 → fontdir 저장 → 다시 찾기 */
    std::string d;
    if (!gh_folder_explorer(T("글꼴 폴더 고르기"), d)) return false;
    while (d.size() > 1 && (d.back() == '/' || d.back() == '\\')) d.pop_back();
    kha_fontdir_set(d);
    gh_log("KHA fontdir picked: %s", d.c_str());
    return true;
}
static std::string kha_mixer_conf(void) {
    static const int bs[4] = { 512, 1024, 2048, 4096 }, pb[4] = { 20, 40, 60, 100 }; char b[96];
    snprintf(b, sizeof b, "[mixer]\nblocksize=%d\nprebuffer=%d\n", bs[ov::g_sndbuf], pb[ov::g_sndbuf]);
    gh_log("KHA sound buffer level %d: blocksize=%d prebuffer=%d", ov::g_sndbuf, bs[ov::g_sndbuf], pb[ov::g_sndbuf]); return b;
}
/* 상태 불러오기 뒤 검은 화면 진단: 불러온 직후·0.5·1.5·4초 뒤 프레임버퍼 크기와 비검정 화소 수 */
static unsigned g_kha_ld_at = 0; static int g_kha_ld_ph = 0;
static void kha_ld_log(const char * tag, int ph) {
    size_t n = gApp.fb.size(), nz = 0; for (size_t i = 0; i < n; i += 5) if (gApp.fb[i] & 0xFFFFFFu) nz++;
    gh_log("LOADDIAG %s ph=%d fb=%dx%d n=%u nonblack(1/5)=%u gl=%d boot_tick=%d ui_dirty=%d", tag, ph, gApp.fbw, gApp.fbh, (unsigned)n, (unsigned)nz, (int)gApp.use_gl, gApp.boot_tick ? 1 : 0, (int)gApp.ui_.dirty);
}
static void kha_ld_diag(const char * tag) { g_kha_ld_at = SDL_GetTicks(); if (!g_kha_ld_at) g_kha_ld_at = 1; g_kha_ld_ph = 0; kha_ld_log(tag, 0); }
static void kha_ld_tick(unsigned now) {
    if (!g_kha_ld_at) return; static const unsigned T[3] = { 500u, 1500u, 4000u };
    if (g_kha_ld_ph < 3 && now - g_kha_ld_at >= T[g_kha_ld_ph]) { kha_ld_log("after", g_kha_ld_ph + 1); g_kha_ld_ph++; if (g_kha_ld_ph >= 3) g_kha_ld_at = 0; }
}
/* 복귀 암전 수정(2차): SDL 안드로이드는 앱이 돌아올 때 EGL 컨텍스트를 이벤트 펌프(메인) 스레드에 붙인다(이미 다른 스레드가 쥐고 있으면 새로 만들어 버려 셰이더·텍스처가 사라진다).
 * 우리 그리기는 별도 gl 스레드이므로: 내려가기 직전에 gl 스레드를 쉬게(컨텍스트 놓음) -> 복귀 때 메인이 붙인 컨텍스트를 놓고 -> 잠시 뒤 gl 스레드 재개. */
static void kha_glfix(const char * why) {
    if (!gApp.glthr || !gApp.win) return;
    { SDL_GLContext cur = SDL_GL_GetCurrentContext(); gh_log("APPLIFE glfix(%s): current context cur=%p glctx=%p%s", why, (void *)cur, (void *)gApp.glctx, (cur && cur != gApp.glctx) ? " differs (newly created)" : ""); }
    SDL_GL_MakeCurrent(gApp.win, NULL); g_kha_hold = SDL_GetTicks() + 500u; if (!g_kha_hold) g_kha_hold = 1;
    gh_log("APPLIFE glfix(%s): main-thread context released, gl thread resumes in 0.5 s", why);
}
static void kha_ev_watch(const SDL_Event * e) {
    kha_pad_swap_reg();
    switch (e->type) {
    case SDL_APP_WILLENTERBACKGROUND: {
        gh_log("APPLIFE willenterbackground (emulation and sound paused)");
#ifdef KH_USE_FLUIDSYNTH
        kh_midi_pause(true); /* K-077: background -> MIDI silence (same as menu). */
#endif
        gh_log("MENU-PAUSE on (K-077) background");
        if (gApp.glthr) { g_kha_hold = 0xFFFFFFFFu; unsigned t0 = SDL_GetTicks(); while (!g_kha_glidle && SDL_GetTicks() - t0 < 400u) SDL_Delay(5); gh_log("APPLIFE gl thread paused idle=%d (%u ms)", (int)g_kha_glidle, SDL_GetTicks() - t0); }
        gh_autosave_leave("app to background");   /* K-409 */
        break; }
    case SDL_APP_DIDENTERBACKGROUND: gh_log("APPLIFE didenterbackground"); break;
    case SDL_APP_WILLENTERFOREGROUND: gh_log("APPLIFE willenterforeground"); kha_glfix("willfg"); break;
    case SDL_APP_DIDENTERFOREGROUND: g_kha_fg = true; gh_log("APPLIFE didenterforeground (resumed)"); kha_glfix("didfg");
#ifdef KH_USE_FLUIDSYNTH
        kh_midi_pause(false); /* K-077: foreground -> resume MIDI. */
#endif
        gh_log("MENU-PAUSE off (K-077) foreground"); break;
    case SDL_WINDOWEVENT:
        if (g_kha_hold == 0xFFFFFFFFu && (e->window.event == SDL_WINDOWEVENT_RESTORED || e->window.event == SDL_WINDOWEVENT_FOCUS_GAINED || e->window.event == SDL_WINDOWEVENT_EXPOSED)) kha_glfix("win"); { static int wn = 0; int ev = e->window.event; if (wn < 60 && (ev == SDL_WINDOWEVENT_SIZE_CHANGED || ev == SDL_WINDOWEVENT_RESIZED || ev == SDL_WINDOWEVENT_FOCUS_GAINED || ev == SDL_WINDOWEVENT_RESTORED)) { wn++; int dw = 0, dh = 0; if (gApp.win) SDL_GL_GetDrawableSize(gApp.win, &dw, &dh); gh_log("KHA win ev=%d d1=%d d2=%d drawable=%dx%d (%d/60)", ev, e->window.data1, e->window.data2, dw, dh, wn); } }
        break;
    case SDL_FINGERDOWN: case SDL_MOUSEBUTTONDOWN: { static int tn = 0; if (tn < 40) { tn++; gh_log("KHA touch arrived type=0x%x (%d/40)", (unsigned)e->type, tn); } break; }   /* t146: 오버레이 안 눌림 진단 */
    case SDL_RENDER_DEVICE_RESET: gh_log("APPLIFE SDL_RENDER_DEVICE_RESET (context recreated)"); break;
    case SDL_RENDER_TARGETS_RESET: gh_log("APPLIFE SDL_RENDER_TARGETS_RESET"); break;
    case SDL_AUDIODEVICEADDED: gh_log("AUDIODEV added which=%d capture=%d", (int)e->adevice.which, (int)e->adevice.iscapture); break;
    case SDL_AUDIODEVICEREMOVED: gh_log("AUDIODEV removed which=%d capture=%d", (int)e->adevice.which, (int)e->adevice.iscapture); break;
    default: break;
    }
}
/* K-326: 앱에 든 기본 DB(gamedb.ini·gamedb_nk.tsv)는 앱이 새 판이면 교체한다. 지난번에 앱이 푼 내용(basedb_sha.tsv)과 다르면 사용자가 고친 것이므로 .old 로 남긴다(.old 가 있으면 날짜를 붙임).
 * 기록이 없던 첫 번째는 고쳤는지 알 수 없어 늘 남긴다. */
/* K-399: 앞 판들이 풀어 둔 우리 글꼴 다섯(공개판 전부에서 지문이 하나씩)이면 지워서 새 것이 풀리게 한다. 한 점이라도 다르면 받는 분 것이므로 그대로 둔다. */
static void kha_old_font_drop(const std::string & dst, const char * rel) {
    static const char * const O[5][2] = { { "res\\fonts\\kyuhachi_font.bmp", "11fae1b03d2fc92d36b3ebb446c1b2c7a7f7c2da" }, { "res\\fonts\\kyuhachi_font.fnt", "0ca8cd3ea69a838080c8b792ab693fd8e784ccc0" }, { "res\\fonts\\kyuhachi_font_sbcs.fnt", "043f70c7f8d928d30d5c6bfad8bc9e867b8a6b55" },
        { "res\\fonts\\jp_default.bmp", "e00b77cabd5960646abc5dbce5568f121d37ae48" }, { "res\\fonts\\kr_maruminya.bmp", "b83e3e197855bb070f300a0826989ea3732a0f48" } };
    for (auto & o : O) if (!strcmp(rel, o[0]) && plat::exists(dst) && prof::sha1_file(dst) == o[1]) { plat::remove_file(dst.c_str()); gh_log(plat::exists(dst) ? "WARN: K399 old bundled font not removed: %s" : "K399 old bundled font replaced: %s", rel); return; }   /* std::remove 는 안드에서 '\\' 경로를 못 읽는다(감싼 함수는 unlink 뿐) */
}
static void kha_basedb_update(const char * asset, const char * name) {
    const std::string dst = gApp.exedir + "\\" + name, recf = gApp.exedir + "\\basedb_sha.tsv"; if (!plat::exists(dst)) return;
    SDL_RWops * r = SDL_RWFromFile(asset, "rb"); if (!r) return; const Sint64 n = SDL_RWsize(r); if (n <= 0) { SDL_RWclose(r); return; }
    std::string key = std::string(KH_VERSION) + ":" + std::to_string((long long)n); std::vector<char> b;
    if (n < (1 << 20)) {   /* K-347: 작은 파일은 내용까지 본다 — 글자 수가 같은 고침(크기 그대로)을 놓치지 않게. 큰 목록(약 3MB)은 켤 때마다 읽지 않도록 크기만 */
        b.resize((size_t)n); size_t got = 0; while (got < b.size()) { const size_t k = SDL_RWread(r, b.data() + got, 1, b.size() - got); if (!k) break; got += k; } if (got != b.size()) { SDL_RWclose(r); gh_log("base DB %s: asset read short, kept", name); return; }
        key += ":" + aw::hex64(aw::fnv(std::string(b.data(), b.size())));
    }
    std::map<std::string, std::pair<std::string, std::string> > rec;
    if (FILE * f = fopen(recf.c_str(), "rb")) { char ln[512]; while (fgets(ln, sizeof ln, f)) { std::string s = ln; while (!s.empty() && (s.back() == '\n' || s.back() == '\r')) s.pop_back(); const size_t a = s.find('\t'), b = a == std::string::npos ? a : s.find('\t', a + 1); if (b != std::string::npos) rec[s.substr(0, a)] = std::make_pair(s.substr(a + 1, b - a - 1), s.substr(b + 1)); } fclose(f); }
    if (rec[name].first == key) { SDL_RWclose(r); return; }
    if (b.empty()) { b.resize((size_t)n); size_t got = 0; while (got < b.size()) { const size_t k = SDL_RWread(r, b.data() + got, 1, b.size() - got); if (!k) break; got += k; } if (got != b.size()) { SDL_RWclose(r); gh_log("base DB %s: asset read short, kept", name); return; } } SDL_RWclose(r);
    prof::Sha1 h; h.add((const uint8_t *)b.data(), b.size()); const std::string as = h.hex(), cur = prof::sha1_file(dst);
    if (cur != as) {
        if (cur != rec[name].second) {
            std::string o = dst + ".old"; if (plat::exists(o)) { char d[24]; const time_t t = time(NULL); strftime(d, sizeof d, "-%Y%m%d", localtime(&t)); o += d; for (int i = 2; plat::exists(o) && i < 100; i++) o = dst + ".old" + d + "-" + std::to_string(i); }
            if (std::rename(dst.c_str(), o.c_str()) != 0) { gh_log("base DB %s: cannot keep the previous file, not replaced", name); return; }
            gh_log("base DB %s: previous file kept as %s", name, o.c_str());
        }
        const std::string tmp = dst + ".tmp"; FILE * f = fopen(tmp.c_str(), "wb"); const bool ok = f && fwrite(b.data(), 1, b.size(), f) == b.size(); if (f) fclose(f);
        if (!ok) { std::remove(tmp.c_str()); gh_log("base DB %s: write failed", name); return; }
        std::remove(dst.c_str()); if (std::rename(tmp.c_str(), dst.c_str()) != 0) { gh_log("base DB %s: replace failed", name); return; }
        gh_log("base DB %s: replaced with the one in this app version (%s)", name, key.c_str());
    }
    rec[name] = std::make_pair(key, as); if (FILE * f = fopen(recf.c_str(), "wb")) { for (auto & kv : rec) fprintf(f, "%s\t%s\t%s\n", kv.first.c_str(), kv.second.first.c_str(), kv.second.second.c_str()); fclose(f); }
}
/* APK 에 든 기본 자원(글꼴·리듬 소리·셰이더·문구·게임 DB)을 앱 폴더로 한 번 풀어 둔다 — 이미 있는 파일은 건드리지 않는다. 사용자가 내부 저장소/Kyuhachi\fonts 에 넣은 글꼴이 먼저 쓰인다. */
static void kha_seed_assets(void) {
    static const char * const T[][2] = {
        { "kha/fonts/kyuhachi_font.bmp", "res\\fonts\\kyuhachi_font.bmp" }, { "kha/fonts/kyuhachi_font.fnt", "res\\fonts\\kyuhachi_font.fnt" }, { "kha/fonts/kyuhachi_font_sbcs.fnt", "res\\fonts\\kyuhachi_font_sbcs.fnt" },
        { "kha/fonts/shinonome16_jp.fnt", "res\\fonts\\shinonome16_jp.fnt" },
        { "kha/shaders/pc98_sharp.glsl", "res\\shaders\\pc98_sharp.glsl" }, { "kha/shaders/pc98_crt.glsl", "res\\shaders\\pc98_crt.glsl" },
        { "kha/fonts/menu/galmuri14.bmp", "res\\fonts\\menu\\galmuri14.bmp" }, { "kha/fonts/menu/galmuri14b.bmp", "res\\fonts\\menu\\galmuri14b.bmp" }, { "kha/fonts/menu/galmuri11.bmp", "res\\fonts\\menu\\galmuri11.bmp" }, { "kha/fonts/menu/galmuri11bold.bmp", "res\\fonts\\menu\\galmuri11bold.bmp" }, { "kha/fonts/menu/galmurimono11.bmp", "res\\fonts\\menu\\galmurimono11.bmp" }, { "kha/fonts/menu/LICENSE_Galmuri_OFL.md", "res\\fonts\\menu\\LICENSE_Galmuri_OFL.md" },   /* t852: 메뉴 글꼴 4종 + OFL 라이선스 */   /* t858: galmuri14b 합성 Bold 추가 */
        { "kha/fonts/menu/mg10.bmp", "res\\fonts\\menu\\mg10.bmp" }, { "kha/fonts/menu/mg10b.bmp", "res\\fonts\\menu\\mg10b.bmp" }, { "kha/fonts/menu/mg12.bmp", "res\\fonts\\menu\\mg12.bmp" }, { "kha/fonts/menu/mg12b.bmp", "res\\fonts\\menu\\mg12b.bmp" }, { "kha/fonts/menu/mg15.bmp", "res\\fonts\\menu\\mg15.bmp" }, { "kha/fonts/menu/mg15b.bmp", "res\\fonts\\menu\\mg15b.bmp" }, { "kha/fonts/menu/OFL_MGalmuri.txt", "res\\fonts\\menu\\OFL_MGalmuri.txt" }, { "kha/fonts/menu/README_MGalmuri.md", "res\\fonts\\menu\\README_MGalmuri.md" },   /* t855: M갈무리 계열 18종 + OFL */
        { "kha/fonts/kr_mg15.bmp", "res\\fonts\\kr_mg15.bmp" }, { "kha/fonts/kr_tangba_bold.bmp", "res\\fonts\\kr_tangba_bold.bmp" }, { "kha/fonts/kr_maruminya.bmp", "res\\fonts\\kr_maruminya.bmp" }, { "kha/fonts/jp_maruminya.bmp", "res\\fonts\\jp_maruminya.bmp" }, { "kha/fonts/jp_default.bmp", "res\\fonts\\jp_default.bmp" },   /* zz5 4968: 일본어 기본(JIS) 추가 */   /* t852: 게임 기본 글꼴(마루미냐 한글·일본어) */
        { "kha/dsn/fdd_insert.wav", "res\\disk-noises\\fdd_insert.wav" }, { "kha/dsn/fdd_eject.wav", "res\\disk-noises\\fdd_eject.wav" }, { "kha/dsn/fdd_read.wav", "res\\disk-noises\\fdd_read.wav" },
        { "kha/dsn/fdd_spin.wav", "res\\disk-noises\\fdd_spin.wav" },
        { "kha/dsn/hdd_spin.wav", "res\\disk-noises\\hdd_spin.wav" }, { "kha/dsn/hdd_spinup.wav", "res\\disk-noises\\hdd_spinup.wav" }, { "kha/dsn/fdd_seek1.wav", "res\\disk-noises\\fdd_seek1.wav" }, { "kha/dsn/fdd_seek2.wav", "res\\disk-noises\\fdd_seek2.wav" },
        { "kha/dsn/hdd_seek1.wav", "res\\disk-noises\\hdd_seek1.wav" }, { "kha/dsn/hdd_seek2.wav", "res\\disk-noises\\hdd_seek2.wav" },
        { "kha/dsn/CREDITS.txt", "res\\disk-noises\\CREDITS.txt" },
        { "kha/dsn/CREDITS_hdd.txt", "res\\disk-noises\\CREDITS_hdd.txt" },
        { "kha/dsn/boot_click.wav", "res\\disk-noises\\boot_click.wav" },
        { "kha/dsn/boot_spinup.wav", "res\\disk-noises\\boot_spinup.wav" },
        { "kha/dsn/hum_loop.wav", "res\\disk-noises\\hum_loop.wav" },
        { "kha/dsn/boot_noise.wav", "res\\disk-noises\\boot_noise.wav" },
        { "kha/dsn/boot_beep.wav", "res\\disk-noises\\boot_beep.wav" },
        { "kha/dsn/crt_on.wav", "res\\disk-noises\\crt_on.wav" }, { "kha/dsn/crt_off.wav", "res\\disk-noises\\crt_off.wav" },   /* t714: CRT 켜짐/꺼짐 소리 - 풀기 목록에 빠져 노바에서 「CRT sfx 없음」 */
        { "kha/dsn/CREDITS_boot.txt", "res\\disk-noises\\CREDITS_boot.txt" },
        { "kha/music/bach_toccata_fugue.mid", "music\\bach_toccata_fugue.mid" }, { "kha/music/bach_bwv910.mid", "music\\bach_bwv910.mid" }, { "kha/music/grieg_mountain_king.mid", "music\\grieg_mountain_king.mid" },   /* K-109: Mutopia 9곡 (첫 실행 복사, 같은 이름 있으면 스킵) */
        { "kha/music/beethoven_egmont_overture_orch.mid", "music\\beethoven_egmont_overture_orch.mid" }, { "kha/music/beethoven_sym5_1_orch.mid", "music\\beethoven_sym5_1_orch.mid" }, { "kha/music/beethoven_sym7_1_orch.mid", "music\\beethoven_sym7_1_orch.mid" },
        { "kha/music/beethoven_violin_concerto_orch.mid", "music\\beethoven_violin_concerto_orch.mid" }, { "kha/music/beethoven_piano_concerto3_orch.mid", "music\\beethoven_piano_concerto3_orch.mid" }, { "kha/music/beethoven_quartet_op18no4_1.mid", "music\\beethoven_quartet_op18no4_1.mid" },
        { "kha/music/MIDI_출처.txt", "music\\MIDI_출처.txt" },
        { "kha/flags.ini", "res\\flags.ini" }, { "kha/gamecontrollerdb.txt", "res\\gamecontrollerdb.txt" },
        { "kha/strings_ko.txt", "strings_ko.txt" }, { "kha/strings_en.txt", "strings_en.txt" }, { "kha/strings_ja.txt", "strings_ja.txt" },
        { "kha/gamedb.ini", "gamedb.ini" }, { "kha/gamedb_nk.tsv", "gamedb_nk.tsv" }, { "kha/gamedb_ko.ini", "gamedb_ko.ini" }, { "kha/gamedb_nk_boot.tsv", "gamedb_nk_boot.tsv" }, { "kha/gamedb_nk_stem.tsv", "gamedb_nk_stem.tsv" }, { "kha/library_meta.tsv", "library_meta.tsv" }, { "kha/tools/db_editor.html", "res\\tools\\db_editor.html" },   /* K-352 */   /* v076zu #4102-48: 작품 제목·소개 표(앱 안 기본표) */   /* #L5: 기동 상태표(빌드 때 assets/kha 에 복사) */
        { "kha/pc88/N88.ROM", "res\\pc88\\N88.ROM" }, { "kha/pc88/N88N.ROM", "res\\pc88\\N88N.ROM" }, { "kha/pc88/DISK.ROM", "res\\pc88\\DISK.ROM" }, { "kha/pc88/N88_0.ROM", "res\\pc88\\N88_0.ROM" }, { "kha/pc88/N88_1.ROM", "res\\pc88\\N88_1.ROM" }, { "kha/pc88/N88_2.ROM", "res\\pc88\\N88_2.ROM" }, { "kha/pc88/N88_3.ROM", "res\\pc88\\N88_3.ROM" }, { "kha/pc88/known.ini", "res\\pc88\\known.ini" } };   /* K-360: PC-88 흉내 롬 (덮어깔기 때도 새 것으로 — 아래 예외 목록) */
    /* K-171b: 앱 내장 풀기 대상(아래 T 표)은 앱 폴더 그대로 — khd::app_sub 으로만 짓는다 */
    plat::mkdir(gApp.exedir + "\\res"); plat::mkdir(gApp.exedir + "\\res\\tools");   /* K-352 */ plat::mkdir(khd::app_sub(gApp.exedir, "fonts")); plat::mkdir(khd::app_sub(gApp.exedir, "rhythm")); plat::mkdir(gApp.exedir + "\\res\\shaders"); plat::mkdir(khd::app_sub(gApp.exedir, "disk-noises")); plat::mkdir(gApp.exedir + "\\res\\fonts\\menu"); plat::mkdir(khd::app_sub(gApp.exedir, "music")); plat::mkdir(gApp.exedir + "\\res\\pc88");   /* K-109: music 폴더도 미리 만든다 (K-360: pc88 롬 폴더) */
    int made = 0, have = 0, miss = 0;
    for (auto & p : T) {
        if (!strcmp(p[1], "gamedb.ini") || !strcmp(p[1], "gamedb_nk.tsv") || !strcmp(p[1], "gamedb_ko.ini")) kha_basedb_update(p[0], p[1]);   /* K-326 */
        std::string dst = gApp.exedir + "\\" + p[1]; kha_old_font_drop(dst, p[1]);   /* K-399 */
        if (plat::exists(dst) && strncmp(p[1], "strings_", 8) != 0 && strncmp(p[1], "gamedb_nk_boot", 14) != 0 && strncmp(p[1], "gamedb_nk_stem", 14) != 0 && strncmp(p[1], "library_meta", 12) != 0 && strncmp(p[1], "res\\shaders\\pc98_crt", 20) != 0 && strncmp(p[1], "res\\fonts\\menu\\", 15) != 0 && strncmp(p[1], "res\\fonts\\kr_mg15", 17) != 0 && strncmp(p[1], "res\\pc88\\", 9) != 0) { have++; continue; }   /* 4: 문구 파일은 APK 것으로 매번 갱신(사용자 덮어쓰기는 strings.txt) */
        SDL_RWops * r = SDL_RWFromFile(p[0], "rb"); if (!r) { miss++; continue; }
        Sint64 n = SDL_RWsize(r); std::vector<char> b; if (n > 0) { b.resize((size_t)n); size_t got = SDL_RWread(r, b.data(), 1, (size_t)n); b.resize(got); } SDL_RWclose(r);
        FILE * f = fopen(dst.c_str(), "wb"); if (f) { fwrite(b.data(), 1, b.size(), f); fclose(f); made++; } else miss++;
    }
    gh_log("KHA default resources unpacked: new %d, existing %d, failed/missing %d", made, have, miss);
}
/* 소리 버퍼: 공통 믹서 설정 문자열의 blocksize/prebuffer 값을 단계에 맞춰 바꾼다 (별도 ParseConfigString 호출은 쓰지 않는다) */
static std::string kha_mixer_patch(std::string cc) {
    static const int bs[4] = { 512, 1024, 2048, 4096 }, pb[4] = { 20, 40, 60, 100 };
    auto rp = [&](const std::string & a, const std::string & b) { size_t p = cc.find(a); if (p != std::string::npos) cc.replace(p, a.size(), b); };
    rp("blocksize=512", "blocksize=" + std::to_string(bs[ov::g_sndbuf])); rp("prebuffer=20", "prebuffer=" + std::to_string(pb[ov::g_sndbuf]));
    int core_ = ov::g_cpucore; bool own_ = false; { const int cg_ = gApp.cur_game; if (cg_ >= 0 && cg_ < (int)ui::Ui::MAXG && (gApp.ui_.ovm[cg_] & (1u << 31))) { core_ = gApp.ui_.t[cg_].cpucore; own_ = true; } } rp("core=normal", core_ ? "core=dynamic" : "core=normal"); gh_log("KHA cpu core: %s (%s)", core_ ? "dynamic(빠름)" : "normal(호환)", own_ ? "작품별" : "전역");   /* t733 */
    gh_log("KHA sound buffer level %d: blocksize=%d prebuffer=%d", ov::g_sndbuf, bs[ov::g_sndbuf], pb[ov::g_sndbuf]); return cc;
}

/* ---- t145: 안드로이드 프로세스 재시작 (메인 메뉴로 → 창 안 전환 불가일 때의 폴백). 인자를 next_args.txt 에 적고 KhActivity.khRestart() → 별 프로세스 KhPhoenix 가 이 프로세스를 끝내고 앱을 다시 띄운다. */
/* K-050 (K-041R-s1): relaunch가 성공하면 표시를 켠다. gh_finish 의 next_args 삭제가 방금 요청한 재시작까지 지우지 않게 한다. */
static bool g_kha_relaunch_ok = false;
#include <jni.h>
#include <sys/stat.h>
#include <unistd.h>
#include <time.h>
extern "C" bool kha_relaunch_c(const char * cmd) {
    const char * ip = SDL_AndroidGetInternalStoragePath(); if (!ip || !*ip) { gh_log("KHA relaunch: internal storage path missing"); return false; }
    std::string p = std::string(ip) + "/next_args.txt";
    FILE * f = fopen(p.c_str(), "w"); if (!f) { gh_log("KHA relaunch: next_args write failed"); return false; }
    fputs(cmd, f); fputc('\n', f); fclose(f);
    JNIEnv * env = (JNIEnv *)SDL_AndroidGetJNIEnv(); jobject act = (jobject)SDL_AndroidGetActivity(); if (!env || !act) { gh_log("KHA relaunch: JNI unavailable"); return false; }
    jclass c = env->GetObjectClass(act); jmethodID m = c ? env->GetMethodID(c, "khRestart", "()V") : NULL;
    if (!m) { if (env->ExceptionCheck()) env->ExceptionClear(); gh_log("KHA relaunch: khRestart missing"); return false; }
    env->CallVoidMethod(act, m); if (env->ExceptionCheck()) { env->ExceptionClear(); gh_log("KHA relaunch: exception"); return false; }
    g_kha_relaunch_ok = true;   /* K-050: 이 프로세스의 gh_finish 가 next_args 를 지우지 않게 한다 */
    gh_log("KHA relaunch requested: %s", cmd); fflush(NULL); return true;
}
static int gh_k187_refresh_all(const char * why);   /* K-369 fwd (정의는 ui_env.h) */
static void gh_dbedit_poll(void);   /* K-375 fwd */
/* K-369/K-371: DB 편집기 앱 안 WebView 열기 (KhActivity.khOpenDbEditor 호출). 자료 폴더 db·게임 폴더 db 자리를 함께 넘긴다 */
static int kha_open_dbedit_activity(const std::string & path_utf8) {
    JNIEnv * env = (JNIEnv *)SDL_AndroidGetJNIEnv(); jobject act = (jobject)SDL_AndroidGetActivity(); if (!env || !act) { gh_log("KHA dbedit: JNI unavailable"); return -1; }
    std::string root_ = khd::root_for(gApp.exedir); if (root_.empty()) root_ = khd::default_root();
    std::string save_dir_ = khd::ujoin(root_, "db");
    std::string game_dir_ = gApp.ui_.gamefolder.empty() ? std::string() : khd::ujoin(gApp.ui_.gamefolder, "db");
    jclass c = env->GetObjectClass(act); jmethodID m = c ? env->GetMethodID(c, "khOpenDbEditor", "(Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;)V") : NULL;
    if (!m) { if (env->ExceptionCheck()) env->ExceptionClear(); gh_log("KHA dbedit: khOpenDbEditor missing"); return -1; }
    const char * lang_ = gApp.ui_.lang == 1 ? "en" : gApp.ui_.lang == 2 ? "ja" : "ko";   /* K-373: 앱 언어 그대로 */
    jstring js1 = env->NewStringUTF(save_dir_.c_str()), js2 = env->NewStringUTF(game_dir_.c_str()), js3 = env->NewStringUTF(lang_), js4 = env->NewStringUTF(gApp.exedir.c_str());   /* K-377: 앱 폴더 루트도 넘긴다 (flag·games·db 자리) */
    env->CallVoidMethod(act, m, js1, js2, js3, js4); if (env->ExceptionCheck()) { env->ExceptionClear(); gh_log("KHA dbedit: exception"); return -1; }
    gh_log("KHA dbedit activity requested path=%s saveDb=%s gameDb=%s exe=%s", path_utf8.c_str(), save_dir_.c_str(), game_dir_.c_str(), gApp.exedir.c_str()); return 0;
}
/* K-369/K-375: 편집기에서 저장하고 돌아오면 목록을 다시 만든다 (다리가 flag 파일로 알림, 본체는 ui_env.h) */
static void kha_dbedit_poll(void) { gh_dbedit_poll(); }
/* v076c #3852: 앱 아이콘 A/B 전환(KhActivity.khSetIcon) */
extern "C" void kha_set_icon_c(int which) {
    JNIEnv * env = (JNIEnv *)SDL_AndroidGetJNIEnv(); jobject act = (jobject)SDL_AndroidGetActivity(); if (!env || !act) { gh_log("KHA icon: JNI unavailable"); return; }
    jclass c = env->GetObjectClass(act); jmethodID m = c ? env->GetMethodID(c, "khSetIcon", "(I)V") : NULL;
    if (!m) { if (env->ExceptionCheck()) env->ExceptionClear(); gh_log("KHA icon: khSetIcon missing"); return; }
    env->CallVoidMethod(act, m, (jint)which); if (env->ExceptionCheck()) { env->ExceptionClear(); gh_log("KHA icon: exception"); return; }
    gh_log("KHA icon set %d", which);
}
static bool kha_take_nextargs(std::vector<std::string> & out) {
    const char * ip = SDL_AndroidGetInternalStoragePath(); if (!ip || !*ip) return false;
    std::string p = std::string(ip) + "/next_args.txt"; struct stat st; if (stat(p.c_str(), &st) != 0) return false;
    bool fresh = (long)(time(NULL) - st.st_mtime) < 60; std::string line;
    { FILE * f = fopen(p.c_str(), "r"); if (f) { char b[4096]; if (fgets(b, sizeof b, f)) line = b; fclose(f); } }
    unlink(p.c_str()); if (!fresh) return false;
    while (!line.empty() && (line.back() == '\n' || line.back() == '\r')) line.pop_back();
    std::string cur; bool q = false, has = false; std::vector<std::string> t;
    for (char ch : line) { if (ch == '"') { q = !q; has = true; } else if (ch == ' ' && !q) { if (has || !cur.empty()) t.push_back(cur); cur.clear(); has = false; } else cur += ch; }
    if (has || !cur.empty()) t.push_back(cur);
    if (t.size() < 2) return false;
    for (size_t i = 1; i < t.size(); i++) out.push_back(t[i]);
    return true;
}
