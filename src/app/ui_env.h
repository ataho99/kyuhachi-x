/* app/ui_env.h -- S9b: UI environment, game list, titlebar, add-works, help, key map. Moved unchanged from gensei_host.cpp lines 841-1313 (as of t54t). Included in place; single translation unit. */
#include <list>
#include "settings/kh_mimpi.h"   /* K-049: tools\ ensure + scan */
#include "app/kh_datadir.h"  /* K-171b: E.list_dir 병합·가져오기 대상 (1단계 경로 층) */
#include "app/kh_migrate.h"  /* K-171b-3: 기존 설치본 이전(복사·검증, 플랫폼 중립) */
/* ---- 슬롯 정보·THMB */
static bool gh_png_decode(const std::vector<uint8_t> & png, std::vector<uint32_t> & out, int & w, int & h) {
    png_image im; memset(&im, 0, sizeof im); im.version = PNG_IMAGE_VERSION;
    if (!png_image_begin_read_from_memory(&im, png.data(), png.size())) return false;
    im.format = PNG_FORMAT_BGRA; w = (int)im.width; h = (int)im.height; out.assign((size_t)w * h, 0);
    bool ok = png_image_finish_read(&im, NULL, out.data(), 0, NULL) != 0; png_image_free(&im); return ok;
}
/* K-409: 표지. 읽기만 한다. 이름 = 게임 파일 이름(확장자 빼고, 도스는 폴더 이름).png, 여러 장짜리는 끝의 「 (Disk A)」 를 뺀 이름도. 찾는 자리(게임 파일이 든 폴더 = D):
 * D\\covers\\ , 그리고 D 의 두 단계 위까지의 downloaded_media\\<D 의 이름>\\covers\\ (ES 꼴: roms\\pc98 <-> downloaded_media\\pc98\\covers). 게임마다 폴더를 따로 둔 때를 위해 D 의 윗 폴더로도 한 번 더 본다. */
struct GCover { std::string key; std::vector<uint32_t> px; int w, h; unsigned used, made; };
static std::list<GCover> g_covers_;
static std::string gh_cover_find(int gi) {
    std::vector<std::string> st; auto & g = gApp.ui_.games[gi]; std::string D = gApp.ui_.imgdir_of(gi); std::map<std::string, std::string> kv;
    for (const char * fn : { "\\user.ini", "\\game.ini" }) if (FILE * fp = fopen((g.dir + fn).c_str(), "rb")) {   /* 등록 파일에서 이름만. 프로필 판정(DB 읽기)은 부르지 않는다 - 메뉴를 그리는 길이라 무겁고 스택도 깊다 */
        std::vector<char> b(8192); while (fgets(b.data(), (int)b.size(), fp)) { std::string l = b.data(); while (!l.empty() && (l.back() == '\n' || l.back() == '\r' || l.back() == ' ')) l.pop_back(); const size_t q = l.find('='); if (q == std::string::npos || !q) continue; const std::string k = l.substr(0, q); if (!kv.count(k)) kv[k] = l.substr(q + 1); } fclose(fp); }
    auto add = [&](std::string n) { n = aw::base_of(n); if (n.empty() || n == "-") return; const size_t d = n.find_last_of('.'); if (d != std::string::npos && n.size() - d <= 5) n = n.substr(0, d); st.push_back(n); const size_t q = n.rfind(" (Disk "); if (q != std::string::npos && q > 0 && n.back() == ')') st.push_back(n.substr(0, q)); };
    if (g.machine == "dos") { const std::string dd = aw::sys_from_ini(kv["dosdir"]); if (dd.empty()) return std::string(); st.push_back(aw::base_of(dd)); D = aw::dir_of(dd); }
    else { for (const char * k : { "disk_c", "cd", "disk_a", "disk_b" }) { const std::string p = aw::sys_from_ini(kv[k]); if (p.empty()) continue; if (p.find_first_of("\\/") != std::string::npos && st.empty()) { const bool ab = p[0] == '/' || p[0] == '\\' || (p.size() > 1 && p[1] == ':'); D = aw::dir_of(ab ? p : aw::join(D, p)); } add(p); }
        if (st.empty()) for (auto & n : g.fds) add(aw::sys_from_ini(n));
        if (st.empty() && !g.istool && !D.empty()) { std::vector<std::string> fs, ds; aw::list_dir(D, fs, &ds); std::sort(fs.begin(), fs.end()); for (auto & n : fs) if (aw::img_ext(n)) add(n); } }   /* 0.8.3: a folder that was only put into games has no game.ini */
    if (D.empty()) return std::string();
    for (int up = 0; up < 2; up++) {
        const std::string S = aw::base_of(D), P = aw::dir_of(D), PP = aw::dir_of(P);
        for (const std::string & dir : { aw::join(D, "covers"), aw::join(aw::join(aw::join(PP, "downloaded_media"), S), "covers"), aw::join(aw::join(aw::join(P, "downloaded_media"), S), "covers") }) {
            if (!aw::dir_exists(dir)) continue;
            for (auto & n : st) { const std::string f = aw::join(dir, n + ".png"); uint64_t sz = 0, mt = 0; if (aw::file_stat(f, sz, mt) && sz > 0 && sz <= (16u << 20)) return f; } }
        D = P; }
    return std::string();
}
static const uint32_t * gh_cover(int gi, int bw, int bh, int & w, int & h) {   /* 칸 크기로 줄인 그림을 스물넷까지 들고 있는다. 없는 것도 기억(15초 뒤 다시 봄) */
    static unsigned tick = 0; if (gi < 0 || gi >= (int)gApp.ui_.games.size() || bw < 8 || bh < 8) return NULL; const std::string id = gApp.ui_.games[gi].id; if (id.empty()) return NULL;
    const std::string key = id + "|" + std::to_string(bw) + "x" + std::to_string(bh); const unsigned now = SDL_GetTicks();
    for (auto it = g_covers_.begin(); it != g_covers_.end(); ++it) if (it->key == key) { if (it->px.empty() && now - it->made > 15000u) { g_covers_.erase(it); break; } it->used = ++tick; w = it->w; h = it->h; return it->px.empty() ? NULL : it->px.data(); }
    GCover c; c.key = key; c.w = c.h = 0; c.used = ++tick; c.made = now; const std::string f = gh_cover_find(gi);
    if (!f.empty()) { std::vector<uint8_t> b; if (FILE * fp = fopen(f.c_str(), "rb")) { std::vector<uint8_t> t(65536); size_t n; while ((n = fread(t.data(), 1, t.size(), fp)) > 0) b.insert(b.end(), t.begin(), t.begin() + n); fclose(fp); }
        std::vector<uint32_t> s; int sw = 0, sh = 0; bool ok = false;
        { png_image im; memset(&im, 0, sizeof im); im.version = PNG_IMAGE_VERSION; if (b.size() > 32 && png_image_begin_read_from_memory(&im, b.data(), b.size())) { const bool big = im.width > 4096 || im.height > 4096 || !im.width || !im.height; png_image_free(&im); if (!big) ok = gh_png_decode(b, s, sw, sh); } }
        if (ok) { int fw = bw, fh = (int)((long long)sh * bw / sw); if (fh > bh) { fh = bh; fw = (int)((long long)sw * bh / sh); } if (fw < 1) fw = 1; if (fh < 1) fh = 1;
            c.w = fw; c.h = fh; c.px.resize((size_t)fw * fh);
            for (int y = 0; y < fh; y++) { int y0 = (int)((long long)y * sh / fh), y1 = (int)((long long)(y + 1) * sh / fh); if (y1 <= y0) y1 = y0 + 1; for (int x = 0; x < fw; x++) { int x0 = (int)((long long)x * sw / fw), x1 = (int)((long long)(x + 1) * sw / fw); if (x1 <= x0) x1 = x0 + 1;
                uint64_t r = 0, g = 0, bl = 0; uint32_t n = 0; for (int j = y0; j < y1; j++) for (int i = x0; i < x1; i++) { const uint32_t p = s[(size_t)j * sw + i], a = p >> 24; r += ((p >> 16) & 255) * a / 255; g += ((p >> 8) & 255) * a / 255; bl += (p & 255) * a / 255; n++; }
                c.px[(size_t)y * fw + x] = ((uint32_t)(r / n) << 16) | ((uint32_t)(g / n) << 8) | (uint32_t)(bl / n); } } }
        gh_log("COVER %s %s %dx%d -> %dx%d %ums", id.c_str(), ok ? "OK" : "FAIL", sw, sh, c.w, c.h, SDL_GetTicks() - now); }
    if (g_covers_.size() >= 24) { auto o = g_covers_.begin(); for (auto it = g_covers_.begin(); it != g_covers_.end(); ++it) if (it->used < o->used) o = it; g_covers_.erase(o); }
    g_covers_.push_back(c); w = c.w; h = c.h; return g_covers_.back().px.empty() ? NULL : g_covers_.back().px.data();
}
/* t858-D: 슬롯 스캔 캐시를 워커 스레드와 공유 — g_slot_lock 안에서만 접근. 파일 I/O·PNG 해독은 잠금 밖에서. */
struct SlotCache { unsigned long long mt, sz, dsz; ui::SlotInfo info; };
static std::map<std::string, SlotCache> g_slot_cache;
static plat::Lock g_slot_lock;
static SDL_atomic_t g_slots_done;   /* t858-D: 슬롯 워커 완료 신호 - spawn 전 0, 워커 종료 시 1. menu_boot 뒤 대기 단축이 읽는다 */
struct SlotScanOut { ui::SlotInfo slot[10]; int lastslot; unsigned nhit, nmiss; };
/* t858-D: 워커 스레드 안전 스캔 1작품분. UI(gApp.ui_)·GL·gh_log 를 건드리지 않는다.
   savedir·gid 는 호출 전에 복사한 스냅샷(스캔 중 목록이 바뀌어도 흔들리지 않음). 실패해도 부분 결과를 돌려준다. */
static void gh_scan_slots_snapshot(const std::string & savedir, const std::string & gid, SlotScanOut & o) {
    for (int i = 0; i < 10; i++) o.slot[i] = ui::SlotInfo();
    o.lastslot = -1; o.nhit = 0; o.nmiss = 0;
    unsigned long long best = 0;
    if (gid.compare(0, 7, "direct-") != 0 && !aw::dir_exists(savedir + "\\" + gid)) return;   /* 0.8.3: no folder, no saves. Looking for ten slots and their unfinished parts one by one took 20 seconds with 290 games on Android */
    for (int i = 0; i < 10; i++) {
        std::string p = savedir + "\\" + gid + "\\" + gh_slot_file(i); plat::FileInfo fa; gh_pair_finish(p, false); p = gh_slot_read(savedir, gid, i);   /* K-409: 저장하다 꺼진 것을 마저 놓는다 */
        if (!plat::stat_file(p, fa)) { g_slot_lock.lock(); g_slot_cache.erase(p); g_slot_lock.unlock(); continue; }
        plat::FileInfo fd_; const bool hasd_ = plat::stat_file(p + ".dsk", fd_);
        const unsigned long long dsz_ = hasd_ ? (unsigned long long)fd_.size_lo : 0ull;
        const unsigned long long t = fa.mtime_ft, sz_ = (unsigned long long)fa.size_lo;
        bool hit = false;
        g_slot_lock.lock();
        auto ci = g_slot_cache.find(p);
        if (ci != g_slot_cache.end() && ci->second.mt == t && ci->second.sz == sz_ && ci->second.dsz == dsz_) { o.slot[i] = ci->second.info; hit = true; }
        g_slot_lock.unlock();
        if (hit) { o.nhit++; }
        else {
            o.nmiss++;
            ui::SlotInfo s;
            s.used = true; s.bytes = (int)fa.size_lo; if (hasd_) s.bytes += (int)fd_.size_lo;   /* 1b: 디스크 압축본 포함 */
            plat::LocalTime st = plat::local_from_filetime(fa.mtime_ft);
            char tb[32]; snprintf(tb, sizeof tb, "%02d-%02d %02d:%02d", st.month, st.day, st.hour, st.minute); s.stamp = tb;
            std::vector<uint8_t> png; std::string err;
            if (PC98_SaveState_ReadThumb(p.c_str(), png, err) && !png.empty()) gh_png_decode(png, s.th, s.tw_, s.th_);
            gh_dsk_names(p, s.da, s.db);   /* t799: 슬롯 정보란 디스크 이름 */
            o.slot[i] = s;
            g_slot_lock.lock();
            SlotCache sc; sc.mt = t; sc.sz = sz_; sc.dsz = dsz_; sc.info = s; g_slot_cache[p] = sc;
            g_slot_lock.unlock();
        }
        if (t >= best && i != 5 && i != 6) { best = t; o.lastslot = i; }   /* K-413: 「불러오기 전」 is never what 「이어하기」 opens */
    }
}
static void gh_refresh_game_slots(int gi) {
    /* t831: 슬롯 정보 캐시 — 파일이 그대로면(경로·수정시각·크기 같음) 썸네일 읽기·PNG 해독·디스크 이름 읽기를 다시 하지 않는다.
       * 게임 중 메뉴를 열 때마다 5슬롯을 통째로 다시 읽던 것이 첫 열기 버벅임의 후보(t831 D). 시작 때 한 번 데워 두면 첫 열기도 캐시 적중.
       * t858-D: 실작업은 gh_scan_slots_snapshot(스레드 안전) — 이 함수는 결과 반영 + 로그만 한다. */
    const unsigned t0_ = SDL_GetTicks();
    SlotScanOut o; gh_scan_slots_snapshot(gApp.savedir, gApp.ui_.games[gi].id, o);
    ui::UiGame & G = gApp.ui_.games[gi]; G.lastslot = -1; G.thmb.clear();
    for (int i = 0; i < 10; i++) G.slot[i] = o.slot[i];
    G.lastslot = o.lastslot;
    if (G.lastslot >= 0) { G.thmb = G.slot[G.lastslot].th; G.tw_ = G.slot[G.lastslot].tw_; G.th_ = G.slot[G.lastslot].th_; }
    gh_log("SLOTS refresh gi=%d hit=%u miss=%u %ums", gi, o.nhit, o.nmiss, SDL_GetTicks() - t0_);
}
/* t48e (#646): 키 이름 → 키. 옛 이름은 gh_keyname 이 먼저 받아 지금과 똑같이 동작하고(rollup/pageup/rolldown/pagedown 포함), 거기에 없는 이름만 kbtable 라벨 표(pn::lookup)로 찾는다 */
static KBD_KEYS gh_keyname_pad(const std::string & n) {
    KBD_KEYS k = gh_keyname(n); if (k != KBD_NONE) return k;
    return pn::lookup(n, gh_kb_ibm());
}
static const char * const GH_PADBTN[PB_N] = { "btn_b", "btn_a", "btn_x", "btn_start", "btn_leftshoulder", "btn_rightshoulder", "btn_back", "btn_y", "btn_dpup", "btn_dpdown", "btn_dpleft", "btn_dpright", "btn_lefttrigger", "btn_righttrigger", "btn_leftstick", "btn_rightstick", "btn_ext0", "btn_ext1", "btn_ext2", "btn_ext3", "btn_ext4", "btn_ext5", "btn_ext6", "btn_ext7" };   /* 빌드 5a: SDL 표준 버튼 이름 + 추가 버튼 배정 */
static const char * const GH_PADFN[FN_N] = { "", "menu", "boost_hold", "boost_toggle", "quick_save", "quick_load", "osk", "screenshot", "next_disk", "fps" };   /* 값 "fn:<이름>" */
static const int GH_PADIDX[PB_N] = { PB_EAST, PB_SOUTH, PB_WEST, PB_START, PB_L1, PB_R1, PB_BACK, PB_NORTH, PB_DUP, PB_DDOWN, PB_DLEFT, PB_DRIGHT, PB_L2, PB_R2, PB_L3, PB_R3, PB_X0, PB_X1, PB_X2, PB_X3, PB_X4, PB_X5, PB_X6, PB_X7 };
/* K-405: 붙어 있는 패드에 C 나 Z 버튼이 있는가(여섯 버튼 기기) - 있으면 「오른쪽 버튼」 같은 자리 말을 안 쓴다. 안드로이드의 InputDevice.hasKeys 에 묻는다 */
static std::string gh_def88[2];   /* K-406: 지금 88 게임의 L1 · R1 처음 값(유저 디스크 불러오기 · 저장), 없으면 빈칸 */
static int gh_pad6_test = -1;
static bool gh_pad_has_cz(void) {
    if (gh_pad6_test >= 0) return gh_pad6_test != 0;
#ifdef __ANDROID__
    static Uint32 t0 = 0; static bool v = false; const Uint32 now = SDL_GetTicks(); if (t0 && now - t0 < 3000u) return v; t0 = now ? now : 1; v = false;
    JNIEnv * env = (JNIEnv *)SDL_AndroidGetJNIEnv(); if (!env) return v;
    jclass c = env->FindClass("android/view/InputDevice"); if (!c) { env->ExceptionClear(); return v; }
    jmethodID ids = env->GetStaticMethodID(c, "getDeviceIds", "()[I"), get = env->GetStaticMethodID(c, "getDevice", "(I)Landroid/view/InputDevice;"), src = env->GetMethodID(c, "getSources", "()I"), has = env->GetMethodID(c, "hasKeys", "([I)[Z"), virt = env->GetMethodID(c, "isVirtual", "()Z");
    if (!ids || !get || !src || !has || !virt) { env->ExceptionClear(); env->DeleteLocalRef(c); return v; }
    jintArray a = (jintArray)env->CallStaticObjectMethod(c, ids);
    if (a) { const jsize n = env->GetArrayLength(a); jint * p = env->GetIntArrayElements(a, NULL);
        for (jsize i = 0; i < n && !v; i++) { jobject d = env->CallStaticObjectMethod(c, get, p[i]); if (!d) continue;
            if (!env->CallBooleanMethod(d, virt) && (env->CallIntMethod(d, src) & 0x401) == 0x401) {   /* SOURCE_GAMEPAD */
                jintArray k = env->NewIntArray(2); const jint kv[2] = { 98, 101 }; env->SetIntArrayRegion(k, 0, 2, kv);   /* KEYCODE_BUTTON_C, _Z */
                jbooleanArray r = (jbooleanArray)env->CallObjectMethod(d, has, k);
                if (r) { jboolean b[2] = { 0, 0 }; env->GetBooleanArrayRegion(r, 0, 2, b); v = b[0] || b[1]; env->DeleteLocalRef(r); } env->DeleteLocalRef(k); }
            env->DeleteLocalRef(d); }
        env->ReleaseIntArrayElements(a, p, JNI_ABORT); env->DeleteLocalRef(a); }
    if (env->ExceptionCheck()) env->ExceptionClear();
    env->DeleteLocalRef(c); return v;
#else
    return false;
#endif
}
static void gh_hot_reload(void) {   /* build 5a-2: hotkey table = defaults + global btn_hot_<fn> (sel+<button> | <button> | none) */
    kh_hot_defaults();
    for (int n = 0; n < 8; n++) {   /* build 5a-2b: registered extra buttons btn_xreg<n> = key|<code>|<name> or joy|<n>|<name> */
        kh_xb[n].kind = 0; kh_xb[n].code = 0;
        auto it = gApp.ui_.gpad.find(std::string("btn_xreg") + std::to_string(n)); if (it == gApp.ui_.gpad.end()) continue;
        const std::string & v = it->second; const size_t a = v.find('|'), b = a == std::string::npos ? a : v.find('|', a + 1); if (b == std::string::npos) continue;
        kh_xb[n].kind = v.compare(0, a, "joy") == 0 ? 2 : v.compare(0, a, "key") == 0 ? 1 : 0; kh_xb[n].code = atoi(v.substr(a + 1, b - a - 1).c_str());
        GPLOG("XBTN%d kind=%d code=%d", n, kh_xb[n].kind, kh_xb[n].code); }
    for (int q = 2; q < FN_N; q++) {
        if (q == FN_BOOST_HOLD) continue;   /* K-405: 배속 켜고 끄기도 핫키로 (처음 값은 빔) */
        auto it = gApp.ui_.gpad.find(std::string("btn_hot_") + GH_PADFN[q]); if (it == gApp.ui_.gpad.end() || it->second.empty()) continue;
        std::string s = it->second; bool sl = false; if (s.compare(0, 4, "sel+") == 0) { sl = true; s = s.substr(4); }
        int b = -1; if (s != "none") for (int i = 0; i < PB_N; i++) if (std::string(GH_PADBTN[i]).compare(4, std::string::npos, s) == 0) b = GH_PADIDX[i];
        if (s != "none" && b < 0) { gh_log("pad: hotkey %s=%s unknown name, ignored", GH_PADFN[q], it->second.c_str()); continue; }
        if (b == PB_START || b == PB_BACK) continue;
        kh_hot[q].btn = b; kh_hot[q].sel = sl; }
    GPLOG("HOTKEYS qs=%d/%d ql=%d/%d osk=%d/%d shot=%d/%d disk=%d/%d fps=%d/%d", kh_hot[FN_QSAVE].btn, (int)kh_hot[FN_QSAVE].sel, kh_hot[FN_QLOAD].btn, (int)kh_hot[FN_QLOAD].sel, kh_hot[FN_OSK].btn, (int)kh_hot[FN_OSK].sel, kh_hot[FN_SHOT].btn, (int)kh_hot[FN_SHOT].sel, kh_hot[FN_NEXTDISK].btn, (int)kh_hot[FN_NEXTDISK].sel, kh_hot[FN_FPS].btn, (int)kh_hot[FN_FPS].sel);
}
static bool gh_pad_parse(const std::string & v, GPadBind & b) {   /* none / mouse_left / mouse_right / 키 이름 */
    std::string s = v; for (auto & c : s) c = (char)tolower((unsigned char)c);
    b.fn = 0;
    if (s == "none") { b.type = PBT_NONE; b.key = KBD_NONE; return true; }
    if (s == "mouse_left") { b.type = PBT_ML; b.key = KBD_NONE; return true; }
    if (s == "mouse_right") { b.type = PBT_MR; b.key = KBD_NONE; return true; }
    if (s.compare(0, 3, "fn:") == 0) { for (int q = 1; q < FN_N; q++) if (s.compare(3, std::string::npos, GH_PADFN[q]) == 0) { b.type = PBT_FN; b.key = KBD_NONE; b.fn = q; return true; } return false; }
    KBD_KEYS k = gh_keyname_pad(s); if (k == KBD_NONE) return false; b.type = PBT_KEY; b.key = k; return true;
}
/* 프로필의 패드 표·never_map 을 입력 층에 적용 (#237: never_map 은 패드·단축키에 절대 배정 금지)
 * t48e: 순서 = 기본값(서양식이면 동·남 맞바꿈) < 전역 settings.ini btn_* < 프로필 옛 o/x/sq < 프로필 btn_* (이 작품 user.ini [pad] 가 가장 늦게 얹혀 이긴다).
 * refresh = true 면 (게임 도중 패드 버튼을 바꿨을 때) 이 작품 user.ini [pad] 의 btn_* 를 파일에서 다시 읽는다 */
static void gh_apply_profile_input(const GProfile & p, bool refresh = false) {
    memset(kh_never, 0, sizeof(kh_never));
    std::vector<std::string> nm_all;   /* t48e3 (#662): never_map 은 ',' 와 '+' 둘 다 구분자 (예: XFER+ROLLUP+ROLLDOWN) */
    for (auto & part : prof::split_list(p.never_map)) for (auto & sub : prof::split_list(part, '+')) nm_all.push_back(sub);
    for (auto & nm : nm_all) { KBD_KEYS k = gh_keyname_pad(nm); if (k != KBD_NONE && (int)k < 256) { kh_never[(int)k] = true; gh_log("never_map: %s -> key %d", nm.c_str(), (int)k); } else gh_log("never_map: %s -> (알 수 없는 이름, 무시)", nm.c_str()); }
    if (!refresh) { const bool nw_ = (gApp.cur_game >= 0 && gApp.cur_game < (int)gApp.ui_.games.size() ? gApp.ui_.effective(gApp.cur_game) : gApp.ui_.g).pad == 1; if (nw_ != kh_western) gh_log("K113 western %d->%d at=gh_apply_profile_input", kh_western ? 1 : 0, nw_ ? 1 : 0); kh_western = nw_; }   /* K-113: 계측만 (동작 불변) */
    kh_pb_defaults();
    std::map<std::string, std::string> pad = p.pad;
    if (refresh && gApp.cur_game >= 0 && gApp.cur_game < (int)gApp.ui_.games.size()) {
        for (auto it = pad.begin(); it != pad.end();) { if (it->first.compare(0, 4, "btn_") == 0) it = pad.erase(it); else ++it; }
        std::map<std::string, std::string> m; prof::get_pad_keys(gApp.ui_.games[gApp.cur_game].dir, m); for (auto & kv : m) pad[kv.first] = kv.second;
    }
    gh_hot_reload();
    /* K-408: 게임 DB 의 btn_* = 이 작품의 처음 값. 아래 전역 · 작품 값이 있으면 그것이 이긴다 */
    for (int i = 0; i < PB_N; i++) { auto it = p.pad_def.find(GH_PADBTN[i]); if (it != p.pad_def.end() && !it->second.empty()) { GPadBind b; if (gh_pad_parse(it->second, b)) { kh_pb[GH_PADIDX[i]] = b; gh_log("pad: DB %s=%s", GH_PADBTN[i], it->second.c_str()); } } }
    /* 1) 전역 btn_* */
    for (int i = 0; i < PB_N; i++) { auto it = gApp.ui_.gpad.find(GH_PADBTN[i]); if (it != gApp.ui_.gpad.end() && !it->second.empty()) { GPadBind b; if (gh_pad_parse(it->second, b)) kh_pb[GH_PADIDX[i]] = b; else gh_log("pad: 전역 %s=%s 알 수 없는 이름, 무시", GH_PADBTN[i], it->second.c_str()); } }
    /* 2) 프로필 옛 이름 o/x/sq — 옛 gh_keyname 으로 지금과 똑같이 */
    auto get = [&](const char * k) -> std::string { auto it = pad.find(k); return it == pad.end() ? std::string() : it->second; };
    std::string o = get("o"), x = get("x"), sq = get("sq");
    /* t48e3 (#662): 옛 o=/x=/sq= 값이 기본값(space/esc/caps)과 같으면 「기본 따름」 — 결정 방식(일본식/서양식)과 전역 btn_* 을 따른다. 기본과 다른 옛 값만 지금처럼 우선 */
    { auto lc = [](std::string s) { for (auto & c : s) c = (char)tolower((unsigned char)c); return s; };
      if (lc(o) == "space") { gh_log("pad: 옛 o=%s = 기본값 → 기본 따름", o.c_str()); o.clear(); }
      if (lc(x) == "esc") { gh_log("pad: 옛 x=%s = 기본값 → 기본 따름", x.c_str()); x.clear(); }
      if (lc(sq) == "caps") { gh_log("pad: 옛 sq=%s = 기본값 → 기본 따름", sq.c_str()); sq.clear(); } }
    if (o == "mouse_left") { kh_padmouse = true; gh_log("pad: mouse mode (o=mouse_left)"); }
    else if (!o.empty()) { KBD_KEYS k = gh_keyname(o); if (k != KBD_NONE) { kh_pb[PB_EAST].type = PBT_KEY; kh_pb[PB_EAST].key = k; } }
    if (!x.empty() && x != "mouse_right") { KBD_KEYS k = gh_keyname(x); if (k != KBD_NONE) { kh_pb[PB_SOUTH].type = PBT_KEY; kh_pb[PB_SOUTH].key = k; } }
    if (!sq.empty()) { KBD_KEYS k = gh_keyname(sq); if (k != KBD_NONE) { kh_pb[PB_WEST].type = PBT_KEY; kh_pb[PB_WEST].key = k; } }
    /* 3) 프로필 btn_* (옛 이름 위에 얹는다) */
    for (int i = 0; i < PB_N; i++) { std::string v = get(GH_PADBTN[i]); if (v.empty()) continue; GPadBind b; if (gh_pad_parse(v, b)) kh_pb[GH_PADIDX[i]] = b; else gh_log("pad: 프로필 %s=%s 알 수 없는 이름, 무시", GH_PADBTN[i], v.c_str()); }
    gh_def88[0].clear(); gh_def88[1].clear();
    if (kh88_pc88_mode()) {	/* K-359: PC-88 기본 패드 (사용자가 따로 정하지 않았을 때만) */
        const bool ba_ = pad.count("btn_a") || gApp.ui_.gpad.count("btn_a");
        const bool bb_ = pad.count("btn_b") || gApp.ui_.gpad.count("btn_b");
        if (!ba_) { kh_pb[PB_SOUTH].type = PBT_KEY; kh_pb[PB_SOUTH].key = KBD_space; }
        if (!bb_) { kh_pb[PB_EAST].type = PBT_KEY; kh_pb[PB_EAST].key = KBD_enter; }
        if (!ba_ || !bb_) gh_log("kh88 pad defaults: A(south)=space(%d) B(east)=return(%d)", !ba_, !bb_);
        { KBD_KEYS sk_ = KBD_NONE, lk_ = KBD_NONE;   /* K-366: 저장=F4(R1)·불러오기=F1(L1) 기본값 (사용자 지정이 먼저) */
          auto itu_ = p.kv.find("userdisk_keys");
          if (itu_ != p.kv.end() && !itu_->second.empty()) { size_t cm_ = itu_->second.find(','); sk_ = kh88_ud_parse_key(itu_->second.substr(0, cm_)); if (cm_ != std::string::npos) lk_ = kh88_ud_parse_key(itu_->second.substr(cm_ + 1)); }
          else kh88_known_for_profile(p, sk_, lk_);
          { auto fk = [](KBD_KEYS k) { return k >= KBD_f1 && k <= KBD_f10 ? "f" + std::to_string((int)k - (int)KBD_f1 + 1) : std::string(); }; gh_def88[0] = fk(lk_); gh_def88[1] = fk(sk_); }   /* K-406 */
          if (lk_ != KBD_NONE && !pad.count("btn_leftshoulder") && !gApp.ui_.gpad.count("btn_leftshoulder")) { kh_pb[PB_L1].type = PBT_KEY; kh_pb[PB_L1].key = lk_; }
          if (sk_ != KBD_NONE && !pad.count("btn_rightshoulder") && !gApp.ui_.gpad.count("btn_rightshoulder")) { kh_pb[PB_R1].type = PBT_KEY; kh_pb[PB_R1].key = sk_; }
          if (sk_ != KBD_NONE || lk_ != KBD_NONE) gh_log("kh88 pad save/load defaults: L1(load)=%d R1(save)=%d", (int)lk_, (int)sk_);
        }
    }
    /* never_map 에 걸린 키는 옛 규칙대로 되돌린다: 동 → Space(없으면 Esc) · 남 → Esc · 서 → 없음. 그 밖의 버튼은 없음 */
    for (int i = 0; i < PB_N; i++) if (kh_pb[i].type == PBT_KEY && (int)kh_pb[i].key < 256 && kh_never[(int)kh_pb[i].key]) {
        if (i == PB_EAST) kh_pb[i].key = KBD_space; else if (i == PB_SOUTH) kh_pb[i].key = KBD_esc; else { kh_pb[i].type = PBT_NONE; kh_pb[i].key = KBD_NONE; } }
    auto nm = [](const GPadBind & b) -> std::string { if (b.type == PBT_NONE) return "none"; if (b.type == PBT_ML) return "mouse_left"; if (b.type == PBT_MR) return "mouse_right"; if (b.type == PBT_FN) return std::string("fn:") + GH_PADFN[b.fn > 0 && b.fn < FN_N ? b.fn : 0]; return std::to_string((int)b.key); };
    gh_log("pad: western=%d east=%s south=%s west=%s start=%s l1=%s r1=%s select=%s%s", kh_western ? 1 : 0, nm(kh_pb[PB_EAST]).c_str(), nm(kh_pb[PB_SOUTH]).c_str(), nm(kh_pb[PB_WEST]).c_str(), nm(kh_pb[PB_START]).c_str(), nm(kh_pb[PB_L1]).c_str(), nm(kh_pb[PB_R1]).c_str(), nm(kh_pb[PB_BACK]).c_str(), refresh ? " (갱신)" : "");
    GPLOG("BINDS2 north=%s dpup=%s dpdown=%s dpleft=%s dpright=%s l2=%s r2=%s l3=%s r3=%s", nm(kh_pb[PB_NORTH]).c_str(), nm(kh_pb[PB_DUP]).c_str(), nm(kh_pb[PB_DDOWN]).c_str(), nm(kh_pb[PB_DLEFT]).c_str(), nm(kh_pb[PB_DRIGHT]).c_str(), nm(kh_pb[PB_L2]).c_str(), nm(kh_pb[PB_R2]).c_str(), nm(kh_pb[PB_L3]).c_str(), nm(kh_pb[PB_R3]).c_str());
    GPLOG("BINDS western=%d east=%s south=%s west=%s start=%s l1=%s r1=%s select=%s", kh_western ? 1 : 0, nm(kh_pb[PB_EAST]).c_str(), nm(kh_pb[PB_SOUTH]).c_str(), nm(kh_pb[PB_WEST]).c_str(), nm(kh_pb[PB_START]).c_str(), nm(kh_pb[PB_L1]).c_str(), nm(kh_pb[PB_R1]).c_str(), nm(kh_pb[PB_BACK]).c_str());
}
/* t859-K: 터치 8칸을 입력 층에 적용. 순서 = 기본값(현 고정표) < 전역 gpad btn_touch_* < 이 작품 user.ini [touch] (DB·game.ini 층 없음).
 * fn:/mouse_* 는 터치 목록에 없으므로 옛 파일 오염 대비 무시 로그. never_map 키는 기본값으로 되돌림(적용 시점 필터). */
static void gh_apply_touch_input(bool refresh = false) {
    static const KBD_KEYS D[8] = { KBD_left, KBD_right, KBD_up, KBD_down, KBD_enter, KBD_esc, KBD_space, KBD_tab };
    for (int i = 0; i < 8; i++) kh_touch[i] = D[i];
    auto put = [&](int i, const std::string & v, const char * wh) {
        if (v.empty()) return;
        if (v == "none") { kh_touch[i] = KBD_NONE; return; }
        if (v == "mouse_left" || v == "mouse_right" || (v.size() > 3 && v.compare(0, 3, "fn:") == 0)) { gh_log("touch: %s %s=%s 무시(fn/mouse 제외)", wh, KH_TOUCHKEY[i], v.c_str()); return; }
        KBD_KEYS k = gh_keyname_pad(v);
        if (k == KBD_NONE) { gh_log("touch: %s %s=%s 알 수 없는 이름, 무시", wh, KH_TOUCHKEY[i], v.c_str()); return; }
        kh_touch[i] = k;
    };
    for (int i = 0; i < 8; i++) { auto it = gApp.ui_.gpad.find(KH_TOUCHKEY[i]); if (it != gApp.ui_.gpad.end()) put(i, it->second, "전역"); }
    if (gApp.cur_game >= 0 && gApp.cur_game < (int)gApp.ui_.games.size()) {
        std::map<std::string, std::string> m; prof::get_touch_keys(gApp.ui_.games[gApp.cur_game].dir, m);
        for (int i = 0; i < 8; i++) { auto it = m.find(KH_TOUCHKEY[i]); if (it != m.end()) put(i, it->second, "작품"); }
    }
    for (int i = 0; i < 8; i++) if (kh_touch[i] != KBD_NONE && (int)kh_touch[i] < 256 && kh_never[(int)kh_touch[i]]) { kh_touch[i] = D[i]; gh_log("touch: never_map %s -> 기본값", KH_TOUCHKEY[i]); }
    auto nm = [](KBD_KEYS k) -> std::string { return k == KBD_NONE ? std::string("none") : std::to_string((int)k); };
    gh_log("touch: l=%s r=%s u=%s d=%s ent=%s esc=%s sp=%s tab=%s%s", nm(kh_touch[0]).c_str(), nm(kh_touch[1]).c_str(), nm(kh_touch[2]).c_str(), nm(kh_touch[3]).c_str(), nm(kh_touch[4]).c_str(), nm(kh_touch[5]).c_str(), nm(kh_touch[6]).c_str(), nm(kh_touch[7]).c_str(), refresh ? " (갱신)" : "");
}

/* ------------------------------------------------------------------ t39: 실행 방법 UI 가 쓰는 환경(파일·저장) */
#define KH_WT_SUFFIX " - " KH_DISPNAME /*E1R*/   /* t49a (#811): 창 제목 접미(항상 전부 남김, 30바이트) */
#define KH_WT_TITLEMAX (113 - (int)(sizeof(KH_WT_SUFFIX) - 1))                /* 제목 쪽 상한 = 옛 합계 113 - 접미 30 */
static std::string gh_window_title(const ui::UiGame & tg, bool legacy) {   /* 작품 제목만 줄임, 한글 3바이트 경계 유지 */
    std::string tt = tg.title;
    if (!legacy && tt.size() > KH_WT_TITLEMAX) { if (!tg.short_t.empty()) tt = tg.short_t; if (tt.size() > KH_WT_TITLEMAX) { size_t k = KH_WT_TITLEMAX - 3; while (k > 0 && ((unsigned char)tt[k] & 0xC0) == 0x80) k--; tt = tt.substr(0, k) + "..."; } }
    return tt + KH_WT_SUFFIX;
}
static bool gh_make_blank_hdi(const std::string & path, int mb) {
    const uint32_t ss = 256, sec = 33, sur = 8; uint64_t cyl = ((uint64_t)(mb < 1 ? 1 : mb) * 1048576ull) / (ss * sec * sur); if (cyl < 1) cyl = 1; if (cyl > 4096) cyl = 4096;
    uint32_t sz = (uint32_t)(ss * sec * sur * cyl);
    FILE * f = fopen(path.c_str(), "wb"); if (!f) return false;
    uint32_t h[8] = { 0, 0, 0x1000, sz, ss, sec, sur, (uint32_t)cyl }; fwrite(h, 1, sizeof h, f);
    static unsigned char z[65536]; size_t pad = 0x1000 - sizeof h; bool ok = fwrite(z, 1, pad, f) == pad;
    for (uint32_t left = sz; ok && left;) { size_t k = left > sizeof z ? sizeof z : left; ok = fwrite(z, 1, k, f) == k; left -= (uint32_t)k; }
    fclose(f); if (!ok) plat::remove_file(path.c_str()); return ok;
}
static void gh_ui_env_setup(void);   /* K-171b: 아래 정의 (E.list_dir 병합·경로 로그) */
#if defined(__ANDROID__)
static bool gh_all_files_ok(void);   /* K-171b 2단계: app/folder_pick.h 뒤에 정의(권한 확인) */
#endif
static const char * kha_run_kind(void) {   /* K-171b 2단계: 묻기 금지 조건(headless·uitest·gamefile) */
    return gApp.headless ? "headless" : (!gApp.uitest_dir.empty() ? "uitest" : (!gApp.gamefile_cli.empty() ? "gamefile" : "menu"));
}
static void khd_report(void) {   /* K-171b 1단계: 종류별 해결 경로 로그 한 줄씩 (안드·PC 시험에서 root 우선 확인용) */
    const std::string & xe = gApp.exedir;
    const bool ku = khd::user_active();
    gh_log("K171B datadir active=%d root=%s app=%s", ku ? 1 : 0, ku ? khd::root_for(xe).c_str() : "(exe)", xe.c_str());
    static const char * kinds[8] = { "games", "saves", "fonts", "soundfonts", "midi_roms", "rhythm", "disk-noises", "music" };
    for (int i = 0; i < 8; i++) {
        std::string u = khd::user_sub(xe, kinds[i]);
        gh_log("K171B dir %s user=%s app=%s", kinds[i], u.empty() ? "-" : u.c_str(), khd::app_sub(xe, kinds[i]).c_str());
    }
    {   /* K-171b 2단계: 시작 묻기 결정(전 모드 공통 기록. 대화상자는 메뉴에서만 연다) */
        const int br = khd::android_branch() ? 1 : 0;
        const char * rk = kha_run_kind();
        bool pm = true;
#if defined(__ANDROID__)
        pm = gh_all_files_ok();
#else
        pm = !khd::test_perm_denied();
#endif
        const std::string cgv = khd::read_datadir_ini(xe);
        const bool cf = !cgv.empty();
        const bool ex = cf ? plat::exists(cgv) : false;
        khd::StartAct sa = khd::decide_startup(cf, ex, pm, std::string(rk) != "menu");
        const char * an = sa == khd::SA_ASK_FIRST ? "ask_first" : sa == khd::SA_ASK_RETRY ? "ask_retry" : sa == khd::SA_USE_CFG ? "use_cfg" : sa == khd::SA_APP_FALLBACK ? "app_fallback" : (std::string(rk) != "menu" ? "suppressed" : "none");
        gh_log("K171B2 startup branch=%d run=%s perm=%d cfg=%d exists=%d act=%s root=%s", br, rk, pm ? 1 : 0, cf ? 1 : 0, ex ? 1 : 0, an, khd::root_for(xe).c_str());
    }
}
static void kha_datadir_refresh(const std::string & appdir) {   /* K-171b 2단계: 설정 줄 표시용 전역 갱신 */
    ov::g_kha_datadir_ui = khd::android_branch();
    ov::g_kha_datadir = khd::display_root(appdir);
    ov::g_kha_datadir_dflt = khd::is_default(appdir);
}
/* K-171b-fix3 ③: 시작 이전 대기 플래그. lib_init(창 전)에서 세우면
 * gh_main_window(창 뒤)에서 실행한다. 상세는 android_ext.h·main_setup.h. */
static bool g_kha_migrate_pending = false;
/* K-171b-fix2: 부팅 때 지정 datadir 이 없었으면(SD 제거·이름 변경) 핀을 걸지 않는다.
 * 그 상태의 savedir(대체 파생값)은 옛 위치가 아니라서 고정하면 SD 세이브를 안 쓰게 된다. */
static bool g_kha_datadir_missing = false;
/* K-171b-fix: 세이브 핀 결정. old(지금 savedir)에 세이브 내용이 있고 새 파생 위치와 다르면
 * old 를 android.ini savedir= 에 고정한다(읽기 위치 유지·두 갈래 방지. 복사는 3단계 몫).
 * old 가 비었거나 같으면 핀을 지운다. */
static bool khd_savedir_has_content(const std::string & sd) {
    if (sd.empty()) return false;
    std::vector<std::string> fs, ds;
    aw::list_dir(sd, fs, &ds);
    return !fs.empty() || !ds.empty();
}
static void kha_datadir_pin(const std::string & appdir, const std::string & old_sd, const std::string & new_sd) {
    std::string o = old_sd, n = new_sd;
    for (size_t i = 0; i < o.size(); i++) if (o[i] == '\\') o[i] = '/';
    for (size_t i = 0; i < n.size(); i++) if (n[i] == '\\') n[i] = '/';
    if (khd_savedir_has_content(old_sd) && o != n) {
        if (khd::save_ini_value(appdir, "savedir", old_sd) == 0)
            gh_log("K171B2 savedir pin %s (saves stay, datadir moved)", old_sd.c_str());
        else gh_log("K171B2 savedir pin save fail %s", old_sd.c_str());
        return;
    }
    if (!khd::read_ini_value(appdir, "savedir").empty()) {
        khd::save_ini_value(appdir, "savedir", std::string());
        gh_log("K171B2 savedir pin cleared");
    } else gh_log("K171B2 savedir pin none (old=%d new=%s)", khd_savedir_has_content(old_sd) ? 1 : 0, new_sd.c_str());
}
/* K-171b-fix4: 큰 세이브 이전 중 진행 화면 한 장 그리기(640x400 버퍼).
 * 「세이브를 옮기는 중 i/n · 파일 이름 · 퍼센트」 + 「끄지 마세요」. present/PNG 저장은 호출부 몫. */
static unsigned gh_mig_draw_frame(uint32_t * pb, const std::string & id, const std::string & rel,
                                  int ii, int nn, uint64_t done, uint64_t total) {
    ov::Canvas pc = { pb, 640, 400 };
    const unsigned pct = total ? (unsigned)(done * 100ull / total) : 100u;
    pc.rect(0, 0, 640, 400, ov::K);
    char t1[200];
    if (nn > 0) snprintf(t1, sizeof t1, "%s %d/%d %u%%", phr_("mig_move"), ii, nn, pct);
    else snprintf(t1, sizeof t1, "%s %u%%", phr_("mig_move"), pct);
    ov::text(pc, 40, 140, t1, ov::WH, ov::K);
    ov::text(pc, 40, 170, ov::fit(id + "/" + rel, 560), ov::YL, ov::K);
    pc.rect(40, 205, 560, 20, ov::GY);
    const int w = (int)(560ull * done / (total ? total : 1ull));
    if (w > 0) pc.rect(42, 207, w > 556 ? 556 : w, 16, ov::GR);
    ov::text(pc, 40, 240, phr_("mig_dontoff"), ov::OR, ov::K);
    return pct;
}
/* K-171b-fix4: 복사 루프(chunk 콜백)에서 부르는 진행 present.
 * 100ms 또는 8MB마다 한 장 + SDL 이벤트 펌프·비움(입력 무시, QUIT만 끝나고 다시 투입).
 * 메뉴 루프 밖(창은 뜬 상태)에서 도는 동안 안드 「응답 없음」이 뜨지 않게 한다. */
static bool g_kha_mig_quit = false;   /* chunk 드레인이 삼킨 QUIT: 이전이 끝나면 다시 넣는다 */
static void gh_mig_show(const std::string & id, const std::string & rel, int ii, int nn,
                        uint64_t done, uint64_t total,
                        unsigned & last_ms, uint64_t & last_by, unsigned & frames) {
    SDL_PumpEvents();
    SDL_Event e; while (SDL_PollEvent(&e)) {
        if (e.type == SDL_QUIT) g_kha_mig_quit = true;
        else gh_wm_hotkey(e);   /* 창 단축키는 살리고 입력은 버린다 */
    }
    if (gApp.headless || !gApp.win) return;
    const unsigned now = SDL_GetTicks();
    if (frames != 0 && done != total && now - last_ms < 100u && (done < last_by + (8ull << 20))) return;
    last_ms = now; last_by = done; frames++;
    static uint32_t pb[640 * 400];
    unsigned pct = gh_mig_draw_frame(pb, id, rel, ii, nn, done, total);
    gh_publish(pb, 640, 400);
    gh_log("K171B4 frame %u id=%s rel=%s %llu/%lluMB %u%%", frames, id.c_str(), rel.c_str(),
           (unsigned long long)(done >> 20), (unsigned long long)(total >> 20), pct);
}
/* K-171b-3: 재지정·시작 공용 이전 실행. old_root=이전 root(시작 때는 빈칸).
 * android_branch 에서만 동작(윈도 제품·PC 회귀는 uitest 토큰으로만).
 * perm_ok=거부면 묻지도 옮기지도 않는다(다음 부팅에 다시). */
static bool kha_datadir_migrate_run(const std::string & appdir, const std::string & gamefolder,
                                    const std::string & old_root, const std::string & kha_base, bool perm_ok) {
    if (!khd::android_branch()) return false;
    if (!perm_ok) { gh_log("K171B3 skip (no permission)"); return false; }
    const std::string root = khd::root_for(appdir);
    if (root.empty()) { gh_log("K171B3 skip (no root)"); return false; }
    if (khd::read_ini_value(appdir, "migrated") == root) { gh_log("K171B3 skip (marked %s)", root.c_str()); return false; }
    std::vector<std::string> ssrc; std::vector<std::pair<std::string, std::string> > jobs;
    khm::collect_default(appdir, root, gamefolder, kha_base, khd::read_ini_value(appdir, "savedir"), old_root, ssrc, jobs);
    khm::Cfg cfg; khm::ProgFn prog = [](int i, int n, const std::string & id) {
        gApp.note = std::string(phr_("데이터 폴더")) + " " + std::to_string(i) + "/" + std::to_string(n) + " " + id;
        gApp.note_until = SDL_GetTicks() + 8000u;
        gh_log("K171B3 prog %d/%d %s", i, n, id.c_str());   /* K-171b-fix3 ③: 창 뒤 실행이라 항목별 진행이 로그·화면에 남음 */
    };
    unsigned mig_last_ms = 0; uint64_t mig_last_by = 0; unsigned mig_frames = 0;   /* K-171b-fix4 */
    g_kha_mig_quit = false;
    khm::ChunkFn chunk = [&](const std::string & id, const std::string & rel, int ii, int nn,
                             uint64_t, uint64_t, uint64_t done, uint64_t total) {
        gh_mig_show(id, rel, ii, nn, done, total, mig_last_ms, mig_last_by, mig_frames);
    };
    khm::Report rep = khm::migrate(appdir, root, ssrc, jobs, cfg, prog, chunk);
    for (size_t i = 0; i < rep.lines.size(); i++) gh_log("K171B3 %s", rep.lines[i].c_str());
    if (g_kha_mig_quit) { SDL_Event q; SDL_zero(q); q.type = SDL_QUIT; SDL_PushEvent(&q); g_kha_mig_quit = false; gh_log("K171B4 quit reposted"); }
    gh_log("K171B4 frames=%u", mig_frames);
    if (rep.rc == 1) {
        if (!rep.new_savedir.empty()) gApp.savedir = rep.new_savedir;   /* gh_android_savedir(pin)보다 먼저 메모리도 새 곳으로 */
        char b[160]; snprintf(b, sizeof b, "saves %d files %d", rep.saves_copied, rep.files_copied);
        gApp.note = std::string(phr_("데이터 폴더")) + ": " + b;
        gApp.note_until = SDL_GetTicks() + 8000u;
        return true;
    }
    if (rep.rc == -2) gh_log("K171B3 simulated crash (kept old)");
    else if (rep.rc < 0) gh_log("K171B3 failed (%s, kept old)", rep.err.c_str());
    return false;
}
static void kha_datadir_startup_core(ui::Ui & U, const std::string & appdir, bool perm_ok, const char * rk) {
    kha_datadir_refresh(appdir);
    if (!khd::android_branch()) return;   /* 윈도 제품: 묻지 않고 표시줄도 숨김 */
    khd::set_user_writable(perm_ok);   /* K-171b-fix: 이후 가져오기·씨앗은 이 값으로 앱/사용자를 가른다 */
    if (std::string(rk) != "menu") { gh_log("K171B2 menu skip (%s)", rk); return; }
    if (!perm_ok) {   /* 권한 거부: 묻지 않고 앱 폴더를 root 로(저장하지 않음) */
        if (khd::session_root() != appdir) {
            khd::set_session_root(appdir);
            gh_log("K171B2 perm denied -> app fallback (not saved)");
        } else gh_log("K171B2 perm denied -> app fallback already");
        kha_datadir_refresh(appdir);
        return;
    }
    const std::string cgv = khd::read_datadir_ini(appdir);
    if (cgv.empty()) {   /* 첫 실행: 창이 뜬 뒤 한 번. 그대로·× = 기본값(저장 안 함) */
        U.yn_open(ui::S_MAIN, ui::Ui::YN_DATADIR_FIRST, phr_("datadir_first1"), phr_("datadir_first2"), phr_("datadir_first3"));
        gh_log("K171B2 ask first");
        return;
    }
    if (!plat::exists(cgv)) {   /* 지정 폴더 없음(SD 제거): 설정을 지우지 않고 다시 시도·이번만 기본 */
        khd::set_session_root(khd::default_root());
        kha_datadir_refresh(appdir);
        U.yn_open(ui::S_MAIN, ui::Ui::YN_DATADIR_RETRY, phr_("datadir_missing1"), phr_("datadir_retry2"), phr_("datadir_retry3"));
        U.ynsel = 0;   /* 기본 선택 = 다시 시도(아무 말 없이 기본 폴더에 새 세이브를 만들지 않는다) */
        gh_log("K171B2 ask retry missing=%s", cgv.c_str());
        return;
    }
    gh_log("K171B2 use cfg root=%s", cgv.c_str());
}
static void gh_ui_env_setup(void) {
    ui::Env & E = gApp.ui_.env; E.sep = '\\';
    E.list_dir = [](const std::string & p) {
        std::vector<ui::FileItem> r;
        std::set<std::string> seen;   /* K-171b: 사용자 폴더 우선 병합(이름 중복은 사용자 것만) */
        { std::string um = khd::map_user_path(gApp.exedir, p);   /* K-171b: soundfonts·midi_roms·rhythm·disk-noises·music·fonts */
          if (!um.empty()) {
            std::vector<std::string> ufs, uds; aw::list_dir(um, ufs, &uds);
            std::sort(uds.begin(), uds.end()); std::sort(ufs.begin(), ufs.end());
            for (auto & d : uds) { ui::FileItem f; f.name = aw::acp_to_u8(d); f.dir = true; r.push_back(f); seen.insert(d); }
            for (auto & n : ufs) { ui::FileItem f; f.name = aw::acp_to_u8(n); uint64_t sz = 0, mt = 0; if (aw::file_stat(aw::join(um, n), sz, mt)) f.size = (long long)sz; r.push_back(f); seen.insert(n); }
          } }
        std::string pa = aw::sys_from_ini(p); std::vector<std::string> fs, ds; aw::list_dir(pa, fs, &ds);
        std::sort(ds.begin(), ds.end()); std::sort(fs.begin(), fs.end());
        for (auto & d : ds) { if (seen.count(d)) continue; ui::FileItem f; f.name = aw::acp_to_u8(d); f.dir = true; r.push_back(f); }
        for (auto & n : fs) { if (seen.count(n)) continue; ui::FileItem f; f.name = aw::acp_to_u8(n); uint64_t sz = 0, mt = 0; if (aw::file_stat(aw::join(pa, n), sz, mt)) f.size = (long long)sz; r.push_back(f); }
        return r; };
    E.roots = []() { return plat::drive_roots(); };
    E.cover = [](int g, int bw, int bh, int & w, int & h) { return gh_cover(g, bw, bh, w, h); };
    E.has_img = [](int g, const std::string & n) {
        if (n.empty() || g < 0 || g >= (int)gApp.ui_.games.size()) return false; std::string pa = aw::sys_from_ini(n);
        bool abs = (pa.size() > 1 && pa[1] == ':') || pa[0] == '\\' || pa[0] == '/'; std::string full = abs ? pa : aw::join(gApp.ui_.imgdir_of(g), pa);
        uint64_t sz = 0, mt = 0; return aw::file_stat(full, sz, mt); };
    E.save = [](int g, const std::string & name, const ent::Kv & kv, const std::string & setdef) { return prof::save_entry(gApp.ui_.games[g].dir, name, kv, setdef); };
    E.sha_of = [](int g, const std::string & n) {
        if (n.empty() || g < 0 || g >= (int)gApp.ui_.games.size()) return std::string();
        const std::string pa = aw::sys_from_ini(n);
        const bool abs = (pa.size() > 1 && pa[1] == ':') || pa[0] == '\\' || pa[0] == '/';
        return gApp.shacache.sha1(abs ? pa : aw::join(gApp.ui_.imgdir_of(g), pa)); };
    E.find_sha = [](int g, const std::string & pfx) {
        auto scan = [&](int gi, bool own) {
            const std::string dir = gApp.ui_.imgdir_of(gi); std::vector<std::string> fs, ds; aw::list_dir(dir, fs, &ds);
            for (auto & f : fs) {
                if (ent::img_kind(f) == 0) continue;
                const std::string h = gApp.shacache.sha1(aw::join(dir, f));
                if (h.size() >= pfx.size() && h.compare(0, pfx.size(), pfx) == 0) return aw::acp_to_u8(own ? f : aw::join(dir, f));
            }
            return std::string(); };
        std::string r = (g >= 0 && g < (int)gApp.ui_.games.size()) ? scan(g, true) : std::string();
        for (int gi = 0; r.empty() && gi < (int)gApp.ui_.games.size(); gi++) if (gi != g) r = scan(gi, false);
        return r; };
    E.clip_get = []() { char * t = SDL_GetClipboardText(); std::string s = t ? t : ""; if (t) SDL_free(t); return s; };
    E.clip_set = [](const std::string & s) { SDL_SetClipboardText(s.c_str()); };
    E.khx_write = [](int g, const std::string & name, const std::string & text) {
        std::string fn = ent::clean_name(name); for (auto & ch : fn) if (strchr("\\/:*?\"<>|", ch)) ch = '_';
        FILE * f = fopen(aw::join(gApp.ui_.games[g].dir, aw::u8_to_acp(fn) + ".khx").c_str(), "wb"); if (!f) return false;
        fwrite(text.data(), 1, text.size(), f); fputc('\n', f); fclose(f); return true; };
    E.khx_list = [](int g) {
        std::vector<std::string> r, fs, ds; aw::list_dir(gApp.ui_.games[g].dir, fs, &ds); std::sort(fs.begin(), fs.end());
        for (auto & f : fs) if (ent::ext_of(f) == "khx") r.push_back(aw::acp_to_u8(f));
        return r; };
    E.khx_read = [](int g, const std::string & n) {
        FILE * f = fopen(aw::join(gApp.ui_.games[g].dir, aw::u8_to_acp(n)).c_str(), "rb"); if (!f) return std::string();
        std::string b(65536, 0); const size_t m = fread(&b[0], 1, b.size(), f); fclose(f); b.resize(m); return b; };
    E.del = [](int g, const std::string & name, bool reset) { return prof::delete_entry(gApp.ui_.games[g].dir, name, reset); };
    E.df_can = gh_df_can; E.df_list = gh_df_list; E.df_get = gh_df_get; E.df_vers = gh_df_vers; E.df_put = gh_df_put;   /* K-415 */
    E.setkey = [](int g, const std::string & k, const std::string & v) { return prof::set_game_key(gApp.ui_.games[g].dir, k, v); };
    E.special = [](int g, std::string * n, bool drop) { return g >= 0 && g < (int)gApp.ui_.games.size() ? gh_special(gApp.ui_.games[g].id, n, drop) : -1; };   /* K-342 */
    E.pad_get = [](int g, std::map<std::string, std::string> & m) { m.clear(); if (g >= 0 && g < (int)gApp.ui_.games.size()) prof::get_pad_keys(gApp.ui_.games[g].dir, m); };   /* t48e (#646): 이 작품 user.ini [pad] btn_* */
    E.pad_set = [](int g, const std::string & k, const std::string & v) { if (g < 0 || g >= (int)gApp.ui_.games.size()) return false; bool ok = prof::set_pad_key(gApp.ui_.games[g].dir, k, v); gh_log("pad_set: %s [pad] %s=%s -> %s", gApp.ui_.games[g].dir.c_str(), k.c_str(), v.c_str(), ok ? "OK" : "FAIL"); return ok; };
    E.indiv_reset = [](int g) {   /* K-393: 설치 항목은 여기서 — 후보 entry를 실제로 풀어(gh_profile+gh_disk_guard, 작업 사본 포함) 켤 수 있을 때만 남긴다 */
        if (g < 0 || g >= (int)gApp.ui_.games.size()) return 0;
        const std::string dir = gApp.ui_.games[g].dir, id = gApp.ui_.games[g].id;
        std::string idl = id; for (auto & ch : idl) ch = (char)tolower((unsigned char)ch);
        std::string keep_entry;
        { prof::Ini gi, ui; std::vector<std::string> uo; const bool hg = prof::ini_load(dir + "/game.ini", gi), hu = prof::ini_load(dir + "/user.ini", ui, &uo);
          if (hu) {
            const std::string cur_entry = (ui.count("game") && ui["game"].count("entry")) ? ui["game"]["entry"] : std::string();
            std::string chosen, chosen_cur;
            for (auto & sct : uo) {
                if (sct.compare(0, 6, "entry:") != 0 || (hg && gi.count(sct))) continue;
                auto it = ui.find(sct); if (it == ui.end()) continue;
                auto & ek = it->second;
                auto get = [&](const char * k) { auto f = ek.find(k); return f == ek.end() ? std::string() : f->second; };
                const bool madeby = get("made_by") == "install";
                if (!madeby) {   /* 옛 항목: 내용으로 판정 */
                    const std::string boot = !get("boot_drive").empty() ? get("boot_drive") : get("boot");
                    if (!(boot == "C" || boot == "c")) continue;
                    if (ek.count("install") || ek.count("disk_a")) continue;
                    if (prof::hdd_app_prefix(get("disk_c")) != idl) continue;
                }
                const std::string nm = sct.substr(6);
                const std::string keepreq = prof::g_entry_req; prof::g_entry_req = nm;
                GProfile p; const bool okp = gh_profile(id, p, true);
                const bool okg = okp && p.bootletter == 'C' && gh_disk_guard(id);
                prof::g_entry_req = keepreq; gApp.note.clear(); gApp.note_until = 0;
                gh_log("indiv_reset cand %s entry=%s profile=%d boot=%c guard=%d", dir.c_str(), nm.c_str(), okp ? 1 : 0, p.bootletter ? p.bootletter : '-', okg ? 1 : 0);
                if (!okg) continue;
                chosen = nm;   /* 맨 나중 것 */
                if (nm == cur_entry) chosen_cur = nm;   /* 지금 고른 것이 후보면 그것 */
            }
            keep_entry = !chosen_cur.empty() ? chosen_cur : chosen;
          } }
        int ok = prof::indiv_reset(dir, keep_entry); gh_log("indiv_reset: %s -> %d keep=%s", dir.c_str(), ok, keep_entry.c_str()); return ok; };   /* K-384 + K-393 */
    E.touch_get = [](int g, std::map<std::string, std::string> & m) { m.clear(); if (g >= 0 && g < (int)gApp.ui_.games.size()) prof::get_touch_keys(gApp.ui_.games[g].dir, m); };   /* t859-K: 이 작품 user.ini [touch] btn_touch_* */
    E.touch_set = [](int g, const std::string & k, const std::string & v) { if (g < 0 || g >= (int)gApp.ui_.games.size()) return false; bool ok = prof::set_touch_key(gApp.ui_.games[g].dir, k, v); gh_log("touch_set: %s [touch] %s=%s -> %s", gApp.ui_.games[g].dir.c_str(), k.c_str(), v.c_str(), ok ? "OK" : "FAIL"); return ok; };
    E.padkind = []() { const int k = gensei_padkind(); if (k == 0 && gensei_pad_retro) return 3;
#ifdef __ANDROID__
        if (k == 0 && ov::g_lblcfg != 2 && gh_pad_has_cz()) return 3;   /* K-405: 이름 모르는 패드는 A 와 B, X 와 Y 를 바꿔 받는다(android_ext.h kha_pad_apply). 그러니 찍힌 A 가 오른쪽 자리로 온다 */
#endif
        return k; };
    E.cheat = gh_cheat_op;   /* kx-cheat */
    khd_report();   /* K-171b 1단계: 종류별 해결 경로 로그 (headless·uitest 포함) */
    E.raw_ctl = [](int m) { kh_raw_on = m != 0; kh_xreg_wait = m == 2; kh_xreg.clear(); kh_raw_exit = false; if (m) { kh_raw_n = 0; for (int i = 0; i < 8; i++) kh_raw_l[i].clear(); kh_raw_t0 = SDL_GetTicks(); } };
    E.raw_line = [](int i) -> std::string { if (i == -2) { std::string r = kh_xreg; kh_xreg.clear(); return r; } if (i < 0) return (kh_raw_exit || (kh_raw_on && SDL_GetTicks() - kh_raw_t0 > 180000u)) ? "EXIT" : ""; return i < 8 ? kh_raw_l[i] : std::string(); };
    E.pad_find = [](int m, int & pb, std::string & x) -> int { if (m == 1) return kh_find_poll(pb, x); kh_find_begin(m == 0); return 0; };   /* K-405 */
    E.pad_def = [](int g, int i) { if (g < 0 || g >= (int)gApp.ui_.games.size()) return std::string(); const auto & m = gh_xdb_paddef(gApp.ui_.games[g].dir); auto it = m.find(ui::Ui::pad_key(i)); return it == m.end() ? std::string() : it->second; };   /* K-408 */
    E.pad_def88 = [](int i) { return i == 4 ? gh_def88[0] : i == 5 ? gh_def88[1] : std::string(); };   /* K-406 */
    E.pad6 = []() { return gh_pad_has_cz(); };
    E.pad_cap = [](int m, int & pb, bool & sel) -> int { if (m == 0) { kh_cap_begin(true); return 0; } if (m == 1) return kh_cap_poll(pb, sel); if (m == 2) { kh_cap_begin(false); return 0; } gh_hot_reload(); return 0; };
    E.padkeys = []() { return pn::picker_names(); };
    E.kbcells = []() { std::vector<ui::KbCell> r; for (auto & e : pn::table()) { const kbt::Key & k = kbt::g_keys[e.idx]; ui::KbCell c; c.label = kbt::dosname(k.label); c.name = e.name; c.x4 = k.x4; c.w4 = k.w4; c.row = k.row; c.rows = k.rows; r.push_back(c); } return r; };
    E.hdd_make = [](int g, int mb, std::string & out) {
        std::string dir = gApp.ui_.imgdir_of(g), id = gApp.ui_.games[g].id; for (auto & ch : id) if (!(isalnum((unsigned char)ch) || ch == '_' || ch == '-')) ch = '_';
        for (int i = 1; i < 100; i++) { std::string nm = id + "_hdd_" + std::to_string(i) + ".hdi"; uint64_t sz, mt; if (aw::file_stat(aw::join(dir, nm), sz, mt)) continue;
            if (!gh_make_blank_hdi(aw::join(dir, nm), mb)) return false; out = nm; gh_log("hdd_make: %s %dMB", nm.c_str(), mb); return true; }
        return false; };
    E.save_test = [](int g, const std::string & name, const ent::Kv & kv) {
        (void)g; std::string td = gApp.exedir + "\\logs\\_test"; plat::mkdir((gApp.exedir + "\\logs").c_str()); plat::mkdir(td.c_str());
        plat::remove_file((td + "\\user.ini").c_str()); return prof::save_entry(td, name, kv, name); };
    E.resolved = [](int g, ent::Kv & out) {
        out.clear(); if (g < 0 || g >= (int)gApp.ui_.games.size()) return false;
        std::string keep = prof::g_entry_req; prof::g_entry_req.clear(); GProfile p; bool ok = gh_profile(gApp.ui_.games[g].id, p); prof::g_entry_req = keep; if (!ok) return false;
        static const char * K[4] = { "disk_a", "disk_b", "disk_c", "disk_d" };
        for (int i = 0; i < 4; i++) if (p.disk[i]) out[K[i]] = aw::acp_to_u8(p.disk[i]);
        out["boot_drive"] = std::string(1, p.bootletter); { auto it = p.kv.find("cd"); if (it != p.kv.end() && !it->second.empty()) out["cd"] = it->second; }   /* K-001 */
        for (const char * k : { "mouse", "font", "font_kind", "font_layout", "bootkeys", "autoexec", "dosexe", "dosargs", "slot_rule", "cmdfile", "srcdir" }) { auto it = p.kv.find(k); if (it != p.kv.end() && !it->second.empty()) out[k] = it->second; }
        return true; };
    E.font_bold = [](int g) {   /* K-399: 이 작품의 한글 기본이 굵은 탕바인지(main_core.h 와 같은 조건) */
        if (g < 0 || g >= (int)gApp.ui_.games.size()) return false;
        std::string keep = prof::g_entry_req; prof::g_entry_req.clear(); GProfile p; bool ok = gh_profile(gApp.ui_.games[g].id, p); prof::g_entry_req = keep; if (!ok) return false;
        auto w = p.kv.find("__x.font_weight"); return w != p.kv.end() && w->second == "bold" && plat::exists_any(gh_res_font_path("kr_tangba_bold")); };
    E.exelist = [](int g, const std::string & dk, const std::string & dir, std::vector<ui::FileItem> & out) {   /* 2b: 이미지 안 파일 목록 */
        out.clear(); if (g < 0 || g >= (int)gApp.ui_.games.size() || dk.empty()) return false;
        std::string keep = prof::g_entry_req; prof::g_entry_req.clear(); GProfile p; bool ok = gh_profile(gApp.ui_.games[g].id, p); prof::g_entry_req = keep; if (!ok) return false;
        std::string full = aw::u8_to_acp(dk); if (!(full.size() > 1 && (full[1] == (char)58 || full[0] == (char)47))) full = p.imgdir + "\\" + full;   /* 이름이면 작품 이미지 폴더 기준 */
        std::vector<prof::DirEnt> v; if (!prof::dos_browse(full, dir, v)) return false;
        for (auto & e : v) { ui::FileItem x; x.name = e.name; x.dir = e.dir; x.size = (long long)e.size; out.push_back(x); } return true; };
    E.dos_list = [](int g, std::vector<ui::FileItem> & out) {   /* K-409 */
        out.clear(); if (g < 0 || g >= (int)gApp.ui_.games.size()) return -1;
        std::string keep = prof::g_entry_req; prof::g_entry_req.clear(); GProfile p; bool ok = gh_profile(gApp.ui_.games[g].id, p); prof::g_entry_req = keep; if (!ok || !gh_is_dosgame(p)) return -1;
        for (auto & x : aw::dos_scan(gh_dos_root(p))) { ui::FileItem f; f.name = aw::acp_to_u8(x.rel); f.dir = x.cls == 2; f.size = (long long)x.size; out.push_back(f); }
        return gh_dos_exe(p).empty() ? 0 : 1; };
    E.reload = [](int g) { ulist::reload_one(gApp.ui_.games, g, &gApp.vlabel); int keep = gApp.ui_.cur; gApp.ui_.rebuild_vis(keep); };
    E.values = [](int g, std::vector<ui::ValRow> & out) {   /* t48a (#614 ③): 키별 최종값·출처·덮인 값(기본 항목 기준) */
        out.clear(); if (g < 0 || g >= (int)gApp.ui_.games.size()) return false;
        std::string keep = prof::g_entry_req; prof::g_entry_req.clear(); GProfile p; bool ok = gh_profile(gApp.ui_.games[g].id, p); prof::g_entry_req = keep; if (!ok) return false;
        static const char * const PRI[] = { "title", "disk_a", "disk_b", "disk_c", "disk_d", "boot_drive", "swap", "cd", "keys", "bootkeys", "autoexec", "cycles", "font", "font_kind", "lang_eff", "game_lang", "mouse", "sound", "joystick", "entry_name" };   /* K-001 */
        std::vector<std::string> ks; for (auto & kv : p.kv) if (kv.first.compare(0, 6, "__val.") == 0) ks.push_back(kv.first.substr(6));
        auto pr = [&](const std::string & k) -> int { for (size_t i = 0; i < sizeof PRI / sizeof PRI[0]; i++) if (k == PRI[i]) return (int)i; return 1000; };
        std::stable_sort(ks.begin(), ks.end(), [&](const std::string & a, const std::string & b) { int x = pr(a), y = pr(b); return x != y ? x < y : a < b; });
        for (auto & k : ks) { ui::ValRow r; r.key = k; r.val = p.kv["__val." + k]; if (k == "jshort" || k == "judge" || k == "auto_note" || k == "block") r.val = kh_jtr(r.val); auto s = p.kv.find("__src." + k); r.src = s == p.kv.end() ? std::string() : s->second; auto c = p.kv.find("__cov." + k); r.cov = c == p.kv.end() ? std::string() : c->second; if (r.val.empty()) r.val = phr_("(비어 있음)"); out.push_back(r); }
        { ui::ValRow r; r.key = phr_("(실행 막힘 사유)"); r.val = gApp.ui_.games[g].block.empty() ? std::string(phr_("없음 (실행 가능)")) : kh_jtr(gApp.ui_.games[g].block); r.src = phr_("계산"); out.push_back(r); }
        return true; };
    E.font_group = [](const std::string & nm) { for (auto & f : gApp.ui_.fonts) if (f.name == nm) return f.group; return std::string(); };
}
static void gh_pair_drop(const std::string & p);   /* state_io.h */
static void gh_delete_slot(int gi, int slot) { bool un_ = false; const std::string del_ = gh_slot_read(gApp.savedir, gApp.ui_.games[gi].id, slot, &un_);
    if (un_) { gh_log("DELSLOT refused, owner unknown: %s", del_.c_str()); gApp.note = phr_("oldsave_nodel"); gApp.note_until = SDL_GetTicks() + 12000u; return; }
    gh_pair_drop(del_); for (const char * x : { "", ".dsk", ".kh88", ".dos", ".kx68" }) plat::remove_file((del_ + x).c_str());   /* K-411: the one that is shown */
    if (slot >= 2) for (int n = 1; n < 100; n++) {   /* K-409: 칸이 다 차서 따로 남겨 둔(auto_keepN) 못 연 저장이 있으면 방금 비운 칸에 넣는다 */
        const std::string au = gh_slot_n(gi, 0), k = au.substr(0, au.size() - 5) + "_keep" + std::to_string(n) + ".g98s", to = gh_slot_n(gi, slot); if (!plat::exists(k.c_str())) { if (n > 9) break; continue; }
        static const char * const ext[] = { ".dsk", ".kh88", ".dos", "" }; for (const char * x : ext) if (plat::exists((k + x).c_str())) plat::move_file(k + x, to + x);
        gh_log("AUTOKEEP %s -> %s (칸이 비어서)", k.c_str(), to.c_str()); gApp.note = phr_("autokeep_moved"); gApp.note_until = SDL_GetTicks() + 8000u; break; }
    gh_refresh_game_slots(gi); }   /* K-376: PC-88 짝(.kh88)도 지운다. 상태 .bak은 지우지 않으므로 그 짝(.dsk.bak·.kh88.bak)도 지우지 않는다 */
static void gh_spawn_test(const std::string & id, const std::string & entry, int secs) {
    std::string exe = plat::exe_path(); std::string td = gApp.exedir + "\\logs\\_test";
    std::string cmd = "\"" + exe + "\" \"" + id + "\" --entry \"" + aw::u8_to_acp(entry) + "\" --userini \"" + td + "\\user.ini\" --sec " + std::to_string(secs > 0 ? secs : 20) + " --bkosd 1 --savedir \"" + td + "\\saves\" --windowed --noboot --out \"" + td + "\"";
    unsigned long perr = 0;
    if (plat::spawn(exe, cmd, gApp.exedir, &perr)) { gh_log("test run: %s", cmd.c_str()); }
    else gh_log("test run FAIL err=%lu", (unsigned long)perr);
}
static void gh_launch_note(ui::Ui & U, const ui::Act & a) {   /* 실행 요청의 항목 이름을 프로필 결정에 넘기고 최근 실행 시각을 적는다 */
    prof::g_entry_req = (a.t == ui::A_START) ? a.entry : (a.entry.empty() ? U.sel_entry : a.entry);
    if (a.game >= 0 && a.game < (int)U.games.size()) U.games[a.game].last_run = (long long)time(NULL);
}
/* t726: DB 작품의 디스크 자리는 sha1 로 적혀 있다 — 교체 목록에는 imgdir 에서 그 해시의 실제 이미지 이름을 찾아 보이고, 못 찾으면 「디스크 n」 */
static std::string gh_fd_real(const GProfile & p, const std::string & h, const std::vector<std::string> & order) {
    std::vector<std::string> fl; aw::list_dir(p.imgdir, fl, NULL);
    for (auto & f : fl) { if (!aw::img_ext(f)) continue; const std::string x = gApp.shacache.sha1(aw::join(p.imgdir, f)); if (!x.empty() && aw::lower(x) == aw::lower(h)) { std::string n = f; size_t dd = n.find_last_of('.'); if (dd != std::string::npos && n.size() - dd <= 5) n = n.substr(0, dd); return n; } }
    size_t k = 0; for (; k < order.size(); k++) if (order[k] == h) break;
    return std::string(phr_("디스크")) + " " + std::to_string(k + 1);
}
static void gh_rebuild_fds(const GProfile & p, ui::UiGame & g) {   /* 디스크 교체 후보 = 지금 실행하는 항목의 배치 */
    std::string demo = p.kv.count("demo") ? p.kv.at("demo") : std::string(); std::vector<std::string> files; auto addf = [&](const char * f) { if (!f || !*f) return; for (auto & x : files) if (x == f) return; files.push_back(f); };
    for (int i = 0; i < 2; i++) addf(p.disk[i]); for (auto & s : p.swap) addf(s.c_str()); addf(demo.c_str());
    std::string up_; { auto mi_ = p.kv.find("machine"); if (mi_ != p.kv.end() && mi_->second == "pc88") { up_ = kh88_ensure_user_disk(); if (!up_.empty()) addf(up_.c_str()); } }   /* K-366: 메뉴 교체에 「저장 디스크」 한 줄 (없으면 여기서 만든다) */
    auto flb = [&](const std::string & f) -> std::string { if (!up_.empty() && f == up_) return phr_("저장 디스크"); std::string n = f; if (aw::is_hex40(n)) { std::vector<std::string> ord; for (int q = 0; q < 2; q++) if (p.disk[q] && *p.disk[q]) ord.push_back(p.disk[q]); for (auto & s : p.swap) ord.push_back(s); return gh_fd_real(p, n, ord); } size_t dd = n.find_last_of('.'); if (dd != std::string::npos && n.size() - dd <= 5) n = n.substr(0, dd); return n; };
    g.fds.clear(); g.cur_fd[0].clear(); g.cur_fd[1].clear(); for (auto & f : files) g.fds.push_back(flb(f));
    for (int i = 0; i < 2; i++) if (p.disk[i]) g.cur_fd[i] = flb(p.disk[i]);
    gApp.fdfiles[p.id] = files;
}
static void gh_fontmk_bind(void);   /* t865 */
static std::string gh_font_key_(std::vector<std::string> & listed);   /* K-187: 아래 정의 */
static bool gh_font_cache_load(const std::string & key);   /* K-187: 아래 정의 */
static void gh_font_cache_save(const std::string & key);   /* K-187: 아래 정의 */
static void gh_font_rebuild(void) {
    gh_fontmk_bind();   /* E3R: 글꼴 목록 합집합(①fontdir ②내부 ③SD ④등록 ⑤앱, 이름 중복은 먼저 것만) */
    ui::Ui & U = gApp.ui_;
    /* K-187: 글꼴 스캔 캐시 — 폴더 목록 키가 맞으면 BMP 읽기·분류를 건너뛴다 */
    const unsigned f0_ = SDL_GetTicks();
    std::vector<std::string> fclisted_; std::string fckey_ = gh_font_key_(fclisted_);
    if (gh_font_cache_load(fckey_)) {
        for (auto & x_ : U.fonts) if (x_.ok && x_.name.compare(0, 2, "u_") == 0) fontbake::load_side(x_.name, x_.path);   /* t866: 내 글꼴 표시 이름 */
        for (auto & x_ : U.mfonts) if (x_.ok && x_.name.compare(0, 2, "u_") == 0) fontbake::load_side(x_.name, x_.path);
        U.mbmp_name.clear(); U.menu_font_apply();
        gh_log("K187 font cache HIT fonts=%d mfonts=%d %ums", (int)U.fonts.size(), (int)U.mfonts.size(), SDL_GetTicks() - f0_);
        return;
    }
    std::vector<std::string> ds; kha_font_dirs(ds);
    std::string exd = aw::dir_of(gh_res_font_path("kyuhachi_font"));
    bool have = false;
    for (size_t i = 0; i < ds.size(); i++) if (ds[i] == exd) have = true;
    if (!have) ds.push_back(exd);
    U.fonts.clear(); std::set<std::string> seen;
    for (size_t i = 0; i < ds.size(); i++) {
        std::vector<std::string> ff; aw::list_dir(ds[i], ff, NULL);
        std::vector<fontreg::Info> inf = fontreg::scan(ds[i], ff, "\\");
        for (size_t k = 0; k < inf.size(); k++) {
            if (!seen.insert(inf[k].name).second) continue;
            ui::UiFont u; u.name = inf[k].name; u.group = inf[k].group;
            u.path = inf[k].path; u.why = inf[k].why; u.ok = inf[k].ok;
            U.fonts.push_back(u);
        }
    }
    U.mfonts.clear();   /* t852: 메뉴 글꼴 시트(res\fonts\menu\*.bmp). 게임 글꼴 목록(fonts)에는 섞지 않는다 */
    std::string md_dir_used;   /* t854b: menu 하위 폴더를 찾은 글꼴 폴더 */
    { char msp_ = char(92); std::string md; std::vector<std::string> mf;
      /* t854b: 후보 = ①글꼴 폴더 목록 전부(ds) ②kyuhachi_font 폴더(exd) ③앱 내부 res\fonts. 첫 번째로 menu\*.bmp 가 있는 곳 사용 */
      std::vector<std::string> cd = ds; cd.push_back(exd);
      { const std::string & xe = gApp.exedir; char xs = (xe.find('/') != std::string::npos ? '/' : char(92)); cd.push_back(xe + xs + "res" + xs + "fonts"); }
      for (size_t ci = 0; ci < cd.size(); ci++) {
          const std::string & c = cd[ci]; if (c.empty()) continue;
          char sp = (c.find_last_of("/\\") != std::string::npos ? c[c.find_last_of("/\\")] : char(92));
          std::string m2 = c + sp + "menu"; std::vector<std::string> l2; aw::list_dir(m2, l2, NULL);
          bool anyb = false; for (size_t k = 0; k < l2.size(); k++) { size_t d = l2[k].find_last_of('.'); if (d != std::string::npos && l2[k].substr(d) == ".bmp") { anyb = true; break; } }
          if (anyb) { md = m2; msp_ = sp; mf = l2; md_dir_used = c; break; }
      }
      static const char * const ord[] = { "galmuri14", "galmuri11", "galmuri11bold", "galmurimono11" };
      for (int q = 0; q < 4; q++) for (size_t k = 0; k < mf.size(); k++) { std::string n = mf[k]; size_t d = n.find_last_of('.'); if (d == std::string::npos || n.substr(d) != ".bmp") continue; std::string st = n.substr(0, d); if (st != ord[q]) continue; ui::UiFont u; u.name = st; u.group = "menu"; u.path = md + msp_ + n; u.ok = true; U.mfonts.push_back(u); }
      for (size_t k = 0; k < mf.size(); k++) { std::string n = mf[k]; size_t d = n.find_last_of('.'); if (d == std::string::npos || n.substr(d) != ".bmp") continue; std::string st = n.substr(0, d); bool known = false; for (int q = 0; q < 4; q++) if (st == ord[q]) known = true; if (known) continue; ui::UiFont u; u.name = st; u.group = "menu"; u.path = md + msp_ + n; u.ok = true; U.mfonts.push_back(u); }
    }
    for (auto & x_ : U.fonts) if (x_.ok && x_.name.compare(0, 2, "u_") == 0) fontbake::load_side(x_.name, x_.path);   /* t866: 내 글꼴 표시 이름 */
    for (auto & x_ : U.mfonts) if (x_.ok && x_.name.compare(0, 2, "u_") == 0) fontbake::load_side(x_.name, x_.path);
    U.mbmp_name.clear(); U.menu_font_apply();
    gh_log("MENUFONT found_in=%s exd=%s sep=%c mfonts=%d font_ui=%s ok=%d half=%d cell=%d", md_dir_used.c_str(), exd.c_str(), (exd.find_last_of("/\\") != std::string::npos ? exd[exd.find_last_of("/\\")] : char(92)), (int)U.mfonts.size(), U.font_ui.c_str(), U.mbmp.ok ? 1 : 0, ov::g_menu_half, ov::g_menu_full);   /* t854: 메뉴 글꼴 로드 결과 1줄 */
    { std::vector<std::string> listed; gh_font_cache_save(gh_font_key_(listed)); }   /* K-187: 다음 부팅용 */
}
/* K-187: 부팅 고속화.
 * - 목록 캐시가 있으면(전역키 일치) 작품마다 stat·폴더 통째 읽기(fkey/dirkey)를 부팅 경로에서 뺀다.
 * - 게임 폴더 바로 아래 목록 1회로 새로 생긴/없어진 항목만 등록·제거, 바뀐 디스크는 실행 직전 1작품만 확인.
 * - 캐시 없음·깨짐·앱판 변경·수동 갱신·ini를 고치는 동작 뒤에는 전수. 로그 문자열은 영어만. */
static bool g_k187_force_full = false;          /* 다음 gh_ui_init_games 1회 전수 */
static bool g_migrate_reg_ = false;             /* K-385: 이번 훑기는 등록 마이그레이션 (판 바뀜 뒤 첫 켤 때·목록 갱신) */
static std::set<std::string> g_k187_dirty_;     /* ini를 고친 작품: 다음 빌드 때만 MISS */
static bool g_k187_deferred_nk = false;         /* NK 적재를 첫 화면 뒤로 미룸 */
static int g_k187_boot_mode = 0;                /* 1 fast · 2 full (로그용) */
static int g_k187_list_lang_ = -1;              /* 목록을 만든 때의 phr_lang_cur */
static stem::Table g_stem;   /* #L6: 실행 파일 이름 줄기 점수표(gamedb_nk_stem.tsv, 없으면 로드 안 됨 = 기능 꺼짐) */
struct StemJob { std::string id; std::vector<std::string> paths; bool hd = false; };
static std::deque<StemJob> g_stemq; static bool g_stem_relo = false;   /* #L6: 목록이 뜬 뒤 한 프레임에 한 작품씩 판정(이미지당 2초 상한 - 넘으면 조용히 「미확인」). 결과는 game.ini 에 남겨 다음부터 다시 읽지 않음 */
static int g_stem_skip_gid = 0, g_stem_skip_done = 0; static bool g_stem_qlogged = false;   /* #P3-4: 대기열 진단 - 목록 구성 때 세고, 첫 gh_stem_step 에서 한 줄 */
static void gh_reload_games(void);
static void gh_stem_step(void);
static bool g_zn_pend = false; static int g_zn_calls = 0;   /* v076zq #4102-31 ②안: 시작 정리(STEM 대기열 비우기 + 목록 다시 만들기)를 첫 화면을 그린 뒤로 미룬다 */
static void gh_zn_clean(const char * when) {
    const uint64_t zn0_ = SDL_GetPerformanceCounter(); const int zq_ = (int)g_stemq.size(); while (!g_stemq.empty()) gh_stem_step();
    if (gApp.ui_.lang != 0 || g_stem_relo) { g_stem_relo = false; gh_reload_games(); while (!g_stemq.empty()) gh_stem_step(); if (g_stem_relo) { g_stem_relo = false; gh_reload_games(); } }
    gh_log("ZN 시작 정리(%s): STEM %d건 비움 · 목록 다시 만듦(lang=%d) %.1fms", when, zq_, gApp.ui_.lang, (double)(SDL_GetPerformanceCounter() - zn0_) * 1000.0 / (double)SDL_GetPerformanceFrequency());
}
static void gh_stem_step(void) {
    /* v076zr #4102-34: 정리는 시작 메뉴 루프(uitest.h gh_ui_main_)가 첫 화면을 그린 직후 한 번만 부른다. 게임 중 이 함수는 대기열만 한 건씩 처리(정리를 다시 돌리지 않음). */
    if (!g_stem_qlogged) { g_stem_qlogged = true; gh_log("STEM queue=%d skip=%d(이미 gid 있음) skip2=%d(stem_done·nk_gid·variant_of 있음) table=%d", (int)g_stemq.size(), g_stem_skip_gid, g_stem_skip_done, g_stem.loaded ? 1 : 0); if (gApp.log) fflush(gApp.log); }
    if (g_stemq.empty()) { if (g_stem_relo) { g_stem_relo = false; gh_reload_games(); } return; }
    StemJob j = g_stemq.front(); g_stemq.pop_front(); const std::string gini = gApp.exedir + "\\games\\" + j.id + "\\game.ini"; uint64_t fsz = 0, fmt_ = 0; if (!g_stem.loaded || !aw::file_stat(gini, fsz, fmt_)) { gh_log("STEM %s → none(%s)", j.id.c_str(), !g_stem.loaded ? "표 없음" : "game.ini 없음"); if (gApp.log) fflush(gApp.log); return; }
    std::vector<prof::ImgInfo> ims; for (auto & f : j.paths) ims.push_back(prof::probe(f));
    std::set<std::string> st; stem::work_stems(ims, st, 2000); stem::Verdict v = stem::judge(g_stem, st);
    if (v.autolink && !v.top.empty()) { aw::ini_patch(gini, { { "boot_gid", stem::pick_gid(g_stem.g[v.top[0].g], j.hd), 0 }, { "boot_how", "stem", 0 }, { "stem_done", "1", 3 } }); g_k187_dirty_.insert(j.id); g_stem_relo = true; }   /* K-187: dirty */
    else { std::string cp = v.top.empty() ? std::string() : stem::cand_pack(g_stem, v, j.hd); if (cp.empty()) aw::ini_patch(gini, { { "stem_done", "1", 3 } }); else { aw::ini_patch(gini, { { "stem_cand", cp, 3 }, { "stem_done", "1", 3 } }); for (auto & g : gApp.ui_.games) if (g.id == j.id) g.stemc = cp; } g_k187_dirty_.insert(j.id); }   /* K-187: dirty */
    { const bool au = v.autolink && !v.top.empty(); std::string cp2 = (!au && !v.top.empty()) ? stem::cand_pack(g_stem, v, j.hd) : std::string();
      std::string res = au ? std::string("auto ") + stem::pick_gid(g_stem.g[v.top[0].g], j.hd) : (!cp2.empty() ? std::string("cand ") + std::to_string(std::count(cp2.begin(), cp2.end(), '|') + 1) : std::string("none(") + (st.empty() ? "줄기 0개 - 이미지를 못 읽었거나 실행 파일 없음" : "표에 맞는 작품 없음") + ")");
      gh_log("STEM %s → %s  [이미지 %d개 · 줄기 %d개 · 남은 대기 %d]", j.id.c_str(), res.c_str(), (int)ims.size(), (int)st.size(), (int)g_stemq.size()); if (gApp.log) fflush(gApp.log); }
}
/* 원본 경로(game.ini 의 UTF-8)가 정말 없는지. ANSI 로 못 바꾼 한글 경로(ACP 가 한글이 아닌 PC)는 읽을 수 없으니 「모름」= 없다고 하지 않는다 (t722 결함: 한글 srcdir 작품이 전부 「원본 없음」으로 막혔다) */
static bool gh_path_gone(const std::string & u8, bool isdir) {
    if (u8.empty()) return false;
#if defined(_WIN32)
    /* t723: ANSI 로 못 바꾸는 한글 경로는 u8_to_acp 가 '?' 로 바꿔 돌려줘(57be024 의 「그대로 돌려줌」 가정이 틀렸다) 있는 폴더도 없다고 나왔다 — 유니코드 API 로 직접 본다 */
    std::wstring w; if (!plat::utf8_to_wide(u8, w)) return false;
    const DWORD at = GetFileAttributesW(w.c_str()); if (at == INVALID_FILE_ATTRIBUTES) return true;
    return isdir ? !(at & FILE_ATTRIBUTE_DIRECTORY) : false;
#else
    return isdir ? !aw::dir_exists(u8) : !plat::exists(u8);
#endif
}
#if !defined(_WIN32)
#include <dirent.h>
#endif
/* v076zb A-2: 경로가 놓인 저장소 볼륨(안드 /storage/<볼륨>, emulated 는 /storage/emulated/0, 그 밖의 / 경로는 첫 단계, 윈도는 드라이브)이 지금 붙어 있는지.
 * 폴더가 있는 것만으로는 부족 — 안드는 실제로 열어 안에 뭔가 보이는지까지 본다(SD 를 뺀 뒤 빈 폴더가 남는 기기 대비). 안 붙은 상태는 「원본 없음」으로 숨기지 않는다 */
static bool gh_root_mounted(const std::string & p) {
    std::string r;
    if (p.size() > 1 && p[1] == ':') r = p.substr(0, 3);
    else if (!p.empty() && p[0] == '/') {
        size_t q = p.find('/', 1);
        if (q != std::string::npos && p.compare(0, 9, "/storage/") == 0) { q = p.find('/', 9); if (q != std::string::npos && p.compare(0, q, "/storage/emulated") == 0) q = p.find('/', q + 1); }
        r = (q == std::string::npos) ? p : p.substr(0, q);
    }
    else return false;
    if (gh_path_gone(r, true)) return false;
#if !defined(_WIN32)
    DIR * dd_ = opendir(r.c_str()); if (!dd_) return false;
    bool any_ = false; while (struct dirent * de_ = readdir(dd_)) { if (strcmp(de_->d_name, ".") != 0 && strcmp(de_->d_name, "..") != 0) { any_ = true; break; } }
    closedir(dd_); return any_;
#else
    return true;
#endif
}
static bool gh_tidy_hidden(const std::string & dir) {   /* kx-clean: 목록 정리에서 뺀 작품(user.ini [game] tidy_hidden=1) - 목록에서만 숨긴다 */
    prof::Ini u; return prof::ini_load(dir + "/user.ini", u) && u.count("game") && u["game"].count("tidy_hidden") && u["game"]["tidy_hidden"] == "1";
}
/* K-181 #14: 자동 등록(auto=1) 작품의 원본 소멸 판정. sd/srcdir·idr/imgdir·fls/files= 는 game.ini UTF-8 원문으로 본다(t724).
 * 0 = 원본 있음(또는 모름 — 한글 경로가 깨져 읽을 수 없을 때는 없다고 하지 않음) · 1 = 실제로 없어짐(저장소는 붙어 있음 → 검색·목록에서 뺀다) · 2 = 저장소가 안 보임(SD 빠짐·권한 없음·게임 폴더 자체가 없음 → 등록 유지). 세이브 폴더는 건드리지 않는다. */
static int gh_gone_class(const std::string & sd, const std::string & idr, const std::string & fls) {
    bool fgone = false;   /* t798: 폴더는 남았는데 이미지 파일만 지운 작품 */
    if (!fls.empty() && !idr.empty() && !gh_path_gone(idr, true)) {
        std::vector<std::string> cand; cand.push_back(fls);
        for (char sp_ : { '|', ',' }) { size_t b_ = 0; for (;;) { size_t e_ = fls.find(sp_, b_); std::string t_ = fls.substr(b_, e_ == std::string::npos ? std::string::npos : e_ - b_); while (!t_.empty() && t_[0] == ' ') t_.erase(0, 1); while (!t_.empty() && t_.back() == ' ') t_.pop_back(); if (!t_.empty()) cand.push_back(t_); if (e_ == std::string::npos) break; b_ = e_ + 1; } }
        bool any_ = false; for (auto & cf_ : cand) if (!gh_path_gone(idr + "/" + cf_, false)) { any_ = true; break; }
        fgone = !any_;
    }
    if (!(gh_path_gone(sd, false) || gh_path_gone(idr, true) || fgone)) return 0;
    const std::string rp = !idr.empty() ? idr : sd;
    /* K-182a (팀장 #2618 주의): 작품 폴더의 윗 폴더까지 안 보이면(게임 폴더 이름 변경·이동) 소멸이 아니라 「안 보임」 = 등록 유지 */
    std::string up = !sd.empty() ? sd : idr;
    while (!up.empty() && (up.back() == '/' || up.back() == '\\')) up.pop_back();
    const size_t cut = up.find_last_of("/\\");
    if (cut != std::string::npos && cut > 0 && gh_path_gone(up.substr(0, cut), true)) return 2;
    if (!rp.empty() && gh_root_mounted(rp)) return 1;
    return 2;
}
static void gh_nk_load_once(void);   /* #L5: 목록을 만들 때 기동 상태표를 쓰므로 미리 선언(정의는 아래 r017 절) */
/* v076zu #4102-47: 목록 제목을 앱 언어(phr_lang_cur: 0 한 · 1 EN · 2 일)에 맞춘다. 출처 = library_meta(title_ko/title_en/title_jp) · gamedb_nk 영문 제목 · 게임 폴더 제목.
   사용자가 정한 제목(title_user)은 건드리지 않는다. DB 에서 아무 제목도 못 얻으면 g.title 은 폴더 이름 그대로 - 그 id 는 gh_title_miss 에 모아 로그에 남긴다. */
static std::vector<std::string> gh_title_miss;
static bool gh_has_hangul(const std::string & s) { for (size_t i = 0; i + 2 < s.size(); i++) { const unsigned char c = (unsigned char)s[i]; if (c >= 0xEA && c <= 0xED) return true; } return false; }
static bool gh_all_ascii(const std::string & s) { for (unsigned char c : s) if (c >= 0x80) return false; return true; }
static void gh_nk_load_once(void);
static void gh_retitle_pick(void);   /* K-187: 아래 정의 */
/* K-326: 추가 DB 의 표시용 칸을 목록 한 줄에 얹는다. 사람이 고친 game.ini(__xhand) 는 제목을 그대로 두고 빈칸만 채운다. title_user 는 gh_retitle_pick 이 따로 지킨다 */
static void gh_list_progress(int done, int total);   /* K-329: 아래 정의 */
static void gh_xdb_row(ui::UiGame & g, const std::map<std::string, std::string> & kv) {
    auto v = [&](const char * k) -> std::string { auto it = kv.find(std::string("__x.") + k); return it == kv.end() ? std::string() : it->second; };
    const bool hand = kv.count("__xhand") != 0; auto set = [&](std::string & d, const std::string & s) { if (!s.empty() && (!hand || d.empty())) d = s; };
    if (!hand) { set(g.title_ko, v("title")); set(g.title_en, v("title_en")); set(g.title_jp, v("title_jp")); if (!v("title").empty()) g.short_ko.clear(); }
    { const std::string l = v("lang"); if (l == "ko" || l == "en" || l == "jp" || l == "cn") g.plang = l; }   /* K-331: 추가 DB 가 아는 언어는 파일 이름 짐작보다 앞선다 */   /* K-329: 패치 언어 표시 */
    set(g.company, v("company")); set(g.year, v("year")); set(g.genre, v("genre")); set(g.patch, v("patch")); set(g.patch_by, v("patch_by")); set(g.nk_ko_desc, v("desc"));
    if (!v("desc").empty() && g.nk_ko_desc == v("desc")) for (int q = 0; q < 3; q++) g.intro[q].clear();   /* K-347: 앱의 옛 짧은 소개(library_meta)보다 이 소개가 먼저 */
}
/* 기동 상태표 id → gamedb_nk 행 번호 */
static void gh_retitle_gather_one(ui::UiGame & g, const std::unordered_map<std::string, int> & gix) {
    if (g.title_fb.empty()) {   /* 처음 한 번: 후보 모으기 */
        g.title_fb = g.title_db.empty() ? g.title : g.title_db;
        const libmeta::Row * lr = libmeta::find(g.id);
        if (lr && g.plang.empty() && !lr->lang.empty()) g.plang = lr->lang;   /* 표의 lang 칸: 폴더 표지·한글판 판정이 없을 때만 */
        if (lr) { if (g.title_ko.empty()) g.title_ko = lr->title_ko; if (g.title_en.empty()) g.title_en = lr->title_en; if (g.title_jp.empty()) g.title_jp = lr->title_jp; }
        if (g.title_en.empty() && !g.nkgid.empty()) { auto it = gix.find(g.nkgid); if (it != gix.end()) g.title_en = gApp.nk_.g[(size_t)it->second].title; }
        if (g.title_ko.empty() && gh_has_hangul(g.title_fb)) g.title_ko = g.title_fb;
        if (g.title_ko.empty() && phr_lang_cur == 0 && !g.nk_ko_title.empty()) g.title_ko = g.nk_ko_title;   /* K-023: 한글 칸이 비어 있고 앱 언어 한국어일 때만 DB 한글 제목(없으면 기존대로) */
        if (g.title_en.empty() && g.title_fb != g.id && !g.title_fb.empty() && gh_all_ascii(g.title_fb)) g.title_en = g.title_fb;
        if (g.title_ko.empty() && g.title_en.empty() && g.title_jp.empty()) gh_title_miss.push_back(g.id);
    }
}
static void gh_retitle_all(void) {
    gh_nk_load_once(); std::unordered_map<std::string, int> gix; for (size_t q = 0; q < gApp.nk_.g.size(); q++) gix[gApp.nk_.g[q].gid] = (int)q;
    gh_title_miss.clear();
    for (auto & g : gApp.ui_.games) {
        if (g.id.empty()) continue;
        gh_retitle_gather_one(g, gix);
    }
    gh_retitle_pick();
    gh_log("TITLES lang=%d miss=%d", phr_lang_cur, (int)gh_title_miss.size()); for (auto & m : gh_title_miss) gh_log("TITLE_MISS %s", m.c_str());
}
/* K-187: fast 부팅에서 캐시에 없던(새·dirty) 작품의 제목 후보만 모아 둔다. NK/libmeta는 이때 처음 적재(새 작품이 있을 때만). */
static void gh_retitle_gather_new(void) {
    bool need = false; for (auto & g : gApp.ui_.games) if (!g.id.empty() && !g.istool && g.title_fb.empty()) { need = true; break; }
    if (!need) return;
    gh_nk_load_once(); libmeta::load(gApp.exedir + "/library_meta.tsv");
    std::unordered_map<std::string, int> gix; for (size_t q = 0; q < gApp.nk_.g.size(); q++) gix[gApp.nk_.g[q].gid] = (int)q;
    size_t m0 = gh_title_miss.size();
    for (auto & g : gApp.ui_.games) { if (g.id.empty() || g.istool) continue; gh_retitle_gather_one(g, gix); }
    if (gh_title_miss.size() != m0) gh_log("K187 gather-new miss=%d", (int)gh_title_miss.size() - (int)m0);
}
/* K-187: 언어 고르기만 (후보 title_fb/ko/en/jp/plang는 캐시·MISS에서 이미 채움). NK/libmeta를 건드리지 않는다. */
static void gh_retitle_pick(void) {
    for (auto & g : gApp.ui_.games) {
        if (g.id.empty()) continue;
        if (!g.title_user.empty()) continue;
        const std::string * o[3]; const int L = phr_lang_cur;
        if (L == 1) { o[0] = &g.title_en; o[1] = &g.title_jp; o[2] = &g.title_ko; } else if (L == 2) { o[0] = &g.title_jp; o[1] = &g.title_en; o[2] = &g.title_ko; } else { o[0] = &g.title_ko; o[1] = &g.title_en; o[2] = &g.title_jp; }
        std::string t; for (int i = 0; i < 3 && t.empty(); i++) if (!o[i]->empty()) t = *o[i];
        if (t.empty()) t = g.title_fb.empty() ? g.title_db : g.title_fb;   /* K-187: fast 도구행(후보 없음)은 DB 제목 */
        g.title = t;
        g.short_t = (L == 0 && !g.title_ko.empty() && g.title == g.title_ko) ? g.short_ko : std::string();
    }
}
/* K-370: 빈 목록 자리표시(id="")의 제목·디스크 줄은 언어가 정해진 뒤에 다시 단다 (목록 구축은 설정 로드 전에 돌아 한글로 굳던 것) */
static int g_hidden_gone_n = 0;   /* K-396: 「숨겨짐 N개」 줄의 N (언어 바꿀 때 다시 적는다) */
static void gh_placeholder_retranslate(void) {
    for (auto & g_ : gApp.ui_.games) if (g_.id.empty()) {
        if (g_.nosrc && g_hidden_gone_n > 0) { std::string t_ = phr_("숨겨짐 {N}개"); const size_t p_ = t_.find("{N}"); if (p_ != std::string::npos) t_.replace(p_, 3, std::to_string(g_hidden_gone_n)); g_.title = t_; g_.disk[0] = phr_("원본 없음"); }   /* K-396: 개수 줄은 빈 목록 줄로 덮지 않는다 */
        else { g_.title = phr_("작품이 없습니다"); g_.disk[0] = phr_("games 폴더에 작품 폴더를 넣어 주세요"); }
    }
}
/* K-037: 언어 전환 적용 — 문구만 갈아끼움(DB·목록 재로딩 없음). 메뉴 루프와 uitest langkey 토큰이 같이 쓴다 */
static void gh_lang_apply_now(ui::Ui & U) { prof::kh_reads_ko() = U.lang == 0; prof::kh_font_first_jp() = U.font_first_jp && U.lang != 0;   /* K-420 */
    U.lang_chg = false; const unsigned lt0_ = SDL_GetTicks();
    U.lang_lock_until = (int)lt0_ + 250;   /* 전환 중 입력 막기(한 번 눌러 한 칸과 같은 창) */
    std::string keep_ = (gApp.cur_game >= 0 && gApp.cur_game < (int)U.games.size()) ? U.games[gApp.cur_game].id : std::string();
    gh_placeholder_retranslate();   /* K-370 */
    ui::settings_save(U, gApp.cfgpath); gh_retitle_all();
    int keepi_ = -1; for (size_t qi_ = 0; qi_ < U.games.size(); qi_++) if (U.games[qi_].id == keep_) keepi_ = (int)qi_;
    U.rebuild_vis(keepi_);
    gh_log("T37 lang switch lang=%d %ums (text only, no list reload)", U.lang, SDL_GetTicks() - lt0_);
}
/* K-038a: game.ini·LISTBLK 행 캐시. 1회차에 계산+저장, 2회차부터 키가 맞으면 복원.
 * 키 = game.ini·user.ini 크기·mtime + 게임폴더·imgdir·srcdir 목록 + 전역(DB·플래그·빌드·언어).
 * 전역키·버전 불일치·손상 시 무시하고 전체 재계산. 로그 문자열은 영어만. */
static aw::ListCache g_lc; static std::string g_lc_exe_; static bool g_lc_ok_ = false;   /* K-187: 캐시 적재 성공(전역키 일치) 여부 */
static void lc_globals_(std::map<std::string, std::string> & g) {
    g["build"] = KH_VERSION;
    g["k187"] = "2";   /* K-187: 표시 필드 추가(NK/libmeta 없이 복원) — 구 캐시는 1회 전수 뒤 갱신 */
    { char b[16]; snprintf(b, sizeof b, "%d", phr_lang_cur); g["lang"] = b; }
    g["gamedb.ini"] = aw::ListCache::fkey(gApp.exedir + "\\gamedb.ini");
    g["xdb"] = gh_xdb_key();   /* K-326: 추가 DB 파일이 바뀌면 목록을 다시 만든다 */
    g["gamedb_nk.tsv"] = aw::ListCache::fkey(gApp.nkdb_path.empty() ? gApp.exedir + "\\gamedb_nk.tsv" : gApp.nkdb_path);
    g["gamedb_nk_boot.tsv"] = aw::ListCache::fkey_nomt(gApp.exedir + "\\gamedb_nk_boot.tsv");   /* K-038d2: 매 부팅 재기록 → mtime 제외 */
    g["gamedb_nk_stem.tsv"] = aw::ListCache::fkey_nomt(gApp.exedir + "\\gamedb_nk_stem.tsv");   /* K-038d2: 매 부팅 재기록 → mtime 제외 */
    g["gamedb_nk_sig.tsv"] = aw::ListCache::fkey(gApp.exedir + "\\gamedb_nk_sig.tsv");
    g["library_meta.tsv"] = aw::ListCache::fkey_nomt(gApp.exedir + "/library_meta.tsv");   /* K-038d2: 매 부팅 재기록 → mtime 제외 */
    g["res\\flags.ini"] = aw::ListCache::fkey(gApp.exedir + "\\res\\flags.ini");
}
/* K-038a: stem 대기열 중복 방지 집합(원래 루프 안 static tried 를 hit/miss 에서 공유) */
static std::set<std::string> lc_stem_tried_;
/* K-038a: 같은 폴더(game.ini 가 가리키는 같은 imgdir)를 매 작품마다 다시 목록·stat 하지 않게 호출 내 메모 */
static std::map<std::string, std::string> lc_dirkey_memo_;
static const std::string & lc_dirkey_m(const std::string & dir) {
    auto it = lc_dirkey_memo_.find(dir);
    if (it != lc_dirkey_memo_.end()) return it->second;
    return lc_dirkey_memo_[dir] = aw::ListCache::dirkey(dir);
}
/* K-187: 글꼴 스캔 캐시. 키 = 글꼴 폴더 목록(dirkey). 적중이면 BMP 읽기·분류를 건너뛰고 행만 복원. */
static std::string gh_font_key_(std::vector<std::string> & listed) {
    std::vector<std::string> ds; kha_font_dirs(ds);
    std::string exd = aw::dir_of(gh_res_font_path("kyuhachi_font"));
    std::string key;
    auto add = [&](const std::string & d) {
        if (d.empty()) return;
        for (auto & l : listed) if (l == d) return;
        listed.push_back(d); if (!key.empty()) key += "|"; key += d; key += "="; key += aw::ListCache::dirkey(d);
    };
    for (auto & d : ds) add(d);
    add(exd);
    { const std::string & xe = gApp.exedir; char xs = (xe.find('/') != std::string::npos ? '/' : char(92)); add(xe + xs + "res" + xs + "fonts"); }
    return key;
}
static bool gh_font_cache_load(const std::string & key) {
    std::string path = gApp.exedir + "\\font_cache.tsv";
    FILE * fp = fopen(path.c_str(), "rb"); if (!fp) return false;
    std::string all; char b[4096]; size_t n; while ((n = fread(b, 1, sizeof b, fp)) > 0) all.append(b, n); fclose(fp);
    size_t p0 = all.find('\n'); if (p0 == std::string::npos) return false;
    std::string first = all.substr(0, p0); if (!first.empty() && first.back() == '\r') first.pop_back();
    if (first != "#KH-FONTCACHE v=1") return false;
    size_t p1 = all.find('\n', p0 + 1); if (p1 == std::string::npos) return false;
    std::string kg = all.substr(p0 + 1, p1 - p0 - 1); if (!kg.empty() && kg.back() == '\r') kg.pop_back();
    if (kg.compare(0, 2, "G\t") != 0 || kg.substr(2) != key) return false;
    ui::Ui & U = gApp.ui_; U.fonts.clear(); U.mfonts.clear();
    size_t pos = p1 + 1; bool any = false;
    while (pos < all.size()) {
        size_t e = all.find('\n', pos); std::string ln = all.substr(pos, e == std::string::npos ? std::string::npos : e - pos); pos = e == std::string::npos ? all.size() : e + 1;
        if (!ln.empty() && ln.back() == '\r') ln.pop_back();
        if (ln.size() < 2 || ln[1] != '\t') return false;
        std::vector<std::string> t; size_t a = 0;
        for (;;) { size_t q = ln.find('\t', a); if (q == std::string::npos) { t.push_back(ln.substr(a)); break; } t.push_back(ln.substr(a, q - a)); a = q + 1; }
        if (t.size() != 6) return false;
        auto unesc = [](const std::string & s) { std::string o; for (size_t i = 0; i < s.size();) { if (s[i] == '\\' && i + 1 < s.size()) { char c = s[i + 1]; if (c == 't') o += '\t'; else if (c == 'n') o += '\n'; else if (c == 'r') o += '\r'; else o += c; i += 2; } else o += s[i++]; } return o; };
        ui::UiFont u; u.name = unesc(t[1]); u.group = unesc(t[2]); u.path = unesc(t[3]); u.why = unesc(t[4]); u.ok = (t[5] == "1");
        if (ln[0] == 'F') U.fonts.push_back(u); else if (ln[0] == 'M') U.mfonts.push_back(u); else return false;
        any = true;
    }
    return any;
}
static void gh_font_cache_save(const std::string & key) {
    std::string path = gApp.exedir + "\\font_cache.tsv", tmp = path + ".tmp";
    FILE * fp = fopen(tmp.c_str(), "wb"); if (!fp) return;
    auto esc = [](const std::string & s) { std::string o; for (unsigned char c : s) { if (c == '\\') o += "\\\\"; else if (c == '\t') o += "\\t"; else if (c == '\n') o += "\\n"; else if (c == '\r') o += "\\r"; else o += (char)c; } return o; };
    { std::string h = "#KH-FONTCACHE v=1\n"; fwrite(h.data(), 1, h.size(), fp); }
    { std::string l = "G\t" + key + "\n"; fwrite(l.data(), 1, l.size(), fp); }
    ui::Ui & U = gApp.ui_;
    for (auto & x : U.fonts) { std::string l = "F\t" + esc(x.name) + "\t" + esc(x.group) + "\t" + esc(x.path) + "\t" + esc(x.why) + "\t" + (x.ok ? "1" : "0") + "\n"; fwrite(l.data(), 1, l.size(), fp); }
    for (auto & x : U.mfonts) { std::string l = "M\t" + esc(x.name) + "\t" + esc(x.group) + "\t" + esc(x.path) + "\t" + esc(x.why) + "\t" + (x.ok ? "1" : "0") + "\n"; fwrite(l.data(), 1, l.size(), fp); }
    fclose(fp); remove(path.c_str()); rename(tmp.c_str(), path.c_str());
}
/* K-394: 앱이 만든 하드로 잘못 등록된 줄인가 — auto=1 · user.ini 없음 · saves\<id> 비어 있음 · files=/disk_c가 전부 다른(등록된) id의 <id>_hdd_N.hdi */
static bool kh393_hdi_wrong_row(const std::string & d, const std::string & /*files_csv*/) {
    if (plat::exists(gApp.exedir + "\\games\\" + d + "\\user.ini")) return false;
    { std::vector<std::string> sf, ss; gh_list_dir(gApp.savedir + "\\" + d, sf, &ss); if (!sf.empty()) return false;
      std::vector<std::string> df, ds; gh_list_dir(gApp.savedir + "\\" + d + "\\disk", df, &ds); if (!df.empty()) return false; }   /* 빈 saves\<id>\disk 폴더는 저장이 아니다 */
    prof::Ini gi; if (!prof::ini_load(gApp.exedir + "\\games\\" + d + "\\game.ini", gi) || !gi.count("game")) return false;
    auto & G = gi["game"];
    if (!(G.count("auto") && G["auto"] == "1")) return false;
    std::string dl = d; for (auto & ch : dl) ch = (char)tolower((unsigned char)ch);
    std::vector<std::string> cand;
    if (G.count("files") && !G["files"].empty()) { size_t p = 0; const std::string & csv = G["files"]; while (p <= csv.size()) { size_t q = csv.find(',', p); if (q == std::string::npos) q = csv.size(); if (q > p) cand.push_back(csv.substr(p, q - p)); p = q + 1; } }
    else if (G.count("disk_c") && !G["disk_c"].empty()) cand.push_back(G["disk_c"]);
    if (cand.empty()) return false;
    std::string pre;
    for (auto & f : cand) { const std::string pf = prof::hdd_app_prefix(f); if (pf.empty() || pf == dl) return false; if (pre.empty()) pre = pf; else if (pre != pf) return false; }
    return !pre.empty() && plat::exists(gApp.exedir + "\\games\\" + pre + "\\game.ini");   /* 앞 이름이 실제로 등록된 게임일 때만 */
}
static bool kh393_diskc_cand(const std::string & dc, const std::string & d) { const std::string pre = prof::hdd_app_prefix(dc); if (pre.empty()) return false; std::string dl = d; for (auto & ch : dl) ch = (char)tolower((unsigned char)ch); return pre != dl; }   /* K-396: 후보는 제목이 아니라 disk_c로만 고른다 */
static void gh_ui_init_games(void) {
    struct ErGuard { std::string k; ErGuard() : k(prof::g_entry_req) { prof::g_entry_req.clear(); } ~ErGuard() { prof::g_entry_req = k; } } er_guard;   /* t48a (#615/#616): 직전 실행의 항목 이름(전역 한 칸)이 모든 작품의 목록 판정에 끼지 않게 한다 */
    const unsigned li0_ = SDL_GetTicks();   /* K-037: game.ini·LISTBLK 단계 ms */
    gApp.ui_.games.clear(); gApp.vlabel.clear(); gh_ui_env_setup();
    gh_font_rebuild();   /* E3R: 합집합 ①fontdir ②내부 ③SD ④등록 ⑤앱 (t39 단일 폴더 대체) */
    struct E { int order; ui::UiGame g; };
    std::vector<E> es; int hidden_gone_ = 0; int hidden_hdd_ = 0;   /* v076za A-2 · K-396: 하드 줄 숨김은 원본 없음 개수에 세지 않는다 */
    std::vector<std::string> files, subs; gh_list_dir(gApp.exedir + "\\games", files, &subs);
    /* 0.8.3: folders for pictures and extra data are not games */
    subs.erase(std::remove_if(subs.begin(), subs.end(), [](const std::string & n) { const std::string l = aw::lower(n); return (l == "covers" || l == "downloaded_media" || l == "db") && !plat::exists_any(gApp.exedir + "\\games\\" + n + "\\game.ini"); }), subs.end());
    std::sort(subs.begin(), subs.end());
    /* K-420: disk names are kept in the system code page; what is drawn is UTF-8. Lists saved by older versions hold the raw bytes */
    auto nmu = [](const std::string & n) -> std::string { return aw::u8_valid(n) ? n : aw::acp_to_u8(n); };
    auto lbl = [&](const GProfile & p, int i) -> std::string {
        static const char L[4] = { 'A', 'B', 'C', 'D' };
        std::string k = std::string("label_") + (char)('a' + i); auto it = p.kv.find(k);
        if (it != p.kv.end()) return std::string(1, L[i]) + ": " + it->second;
        if (!p.disk[i]) return std::string(); std::string n = nmu(p.disk[i]); size_t d = n.find_last_of('.'); if (d != std::string::npos && n.size() - d <= 5) n = n.substr(0, d);
        if (n.size() > 34) {   /* kx-ars: keep the tail (arle-game vs rulue-data) */
            std::string t = n.substr(n.size() - 31); size_t b = 0;
            while (b < t.size() && ((unsigned char)t[b] & 0xC0) == 0x80) b++; t = t.substr(b);
            size_t sp = t.find(' '); if (sp != std::string::npos && sp < 10) t = t.substr(sp + 1);
            n = "..." + t;
        }
        return std::string(1, L[i]) + ": " + n;
    };
    unsigned lc_tkey_ = 0, lc_tprof_ = 0, lc_ttail_ = 0, lc_tsave_ = 0, lc_hit_ = 0, lc_miss_ = 0, lc_pruned_ = 0;   /* K-038a: T38a */   /* K-181 #14: 원본이 없어 목록에서 뺀 수 */
    lc_dirkey_memo_.clear();
    std::set<std::string> lc_seen_, lc_missid_;
    std::map<std::string, std::map<std::string, std::string> > lc_kv_;
    std::map<std::string, std::vector<std::string> > lc_swap_, lc_disk_;
    std::map<std::string, std::string> lc_keys_;
    std::map<std::string, int> lc_ord_;
    if (g_lc_exe_ != gApp.exedir) {   /* K-038a: 캐시 적재(프로세스당 exedir 1회) */
        const unsigned l0_ = SDL_GetTicks();
        std::map<std::string, std::string> wg; lc_globals_(wg);
        g_lc.clear(); std::string lc_why; std::string lc_path = gApp.exedir + "\\list_cache.tsv";
        g_lc_ok_ = g_lc.load(lc_path, wg, &lc_why);
        if (g_lc.r.empty()) { uint64_t lsz = 0, lmt = 0; bool lex = aw::file_stat(lc_path, lsz, lmt); gh_log("T38a listcache reject exist=%d size=%llu why=%s", lex ? 1 : 0, (unsigned long long)lsz, lc_why.c_str()); }   /* K-038d: 1단계 거부 사유 (토르 실측용) */
        if (g_lc.g.empty()) g_lc.g = wg;
        g_lc_exe_ = gApp.exedir;
        gh_log("T38a listcache init load=%ums rows=%d", SDL_GetTicks() - l0_, (int)g_lc.r.size());
    }
    /* K-187: fast 조건 = 수동 전수 아님 + 캐시 적재 성공(전역키 일치). 앱판 변경·캐시 손상 → 전수. */
    bool k187_fast_ = !g_k187_force_full && g_lc_ok_;
    g_k187_force_full = false;
    if (k187_fast_ && subs.empty() && !g_lc.r.empty()) k187_fast_ = false;   /* K-181 #14 호환: 목록이 비어 보이는데 캐시가 있으면 예전대로 */
    g_k187_boot_mode = k187_fast_ ? 1 : 2;
    if (k187_fast_) {
        if (gApp.shacache.path.empty()) { const unsigned sc0_ = SDL_GetTicks(); gApp.shacache.load(gApp.exedir + "\\sha_cache.tsv"); gh_log("K187 sha cache preload %ums hits=%u", SDL_GetTicks() - sc0_, (unsigned)gApp.shacache.m.size()); }   /* MISS(새 작품) 때 바로 쓰게 */
        g_k187_deferred_nk = !gApp.nk_.loaded;
    } else g_k187_deferred_nk = false;
    int k329_i_ = 0;
    for (auto & d : subs) {
        if (!k187_fast_ && subs.size() > 20) gh_list_progress(k329_i_++, (int)subs.size());   /* K-329 */
        if (k187_fast_) {   /* K-187: 키 계산 없이 id만 대조. 새 항목·dirty만 MISS(아래 전수 코드로 그대로), 나머지는 캐시 복원 */
            lc_seen_.insert(d);
            auto frit = g_lc.r.find(d);
            if (frit != g_lc.r.end() && g_k187_dirty_.count(d) == 0) {
                const aw::ListCache::Rec & rc = frit->second;
                auto rgs = [&](const char * k) -> std::string { auto it = rc.s.find(k); return it == rc.s.end() ? std::string() : it->second; };
                auto rgv = [&](const char * k) -> std::vector<std::string> { auto it = rc.v.find(k); return it == rc.v.end() ? std::vector<std::string>() : it->second; };
                auto rgm = [&](const char * k) -> std::map<std::string, std::string> { auto it = rc.m.find(k); return it == rc.m.end() ? std::map<std::string, std::string>() : it->second; };
                E eh; eh.order = atoi(rgs("order").c_str());
                eh.g.id = d; eh.g.title = rgs("title"); eh.g.src = rgs("src"); eh.g.ov = rgm("ov");
                eh.g.title_db = rgs("title_db"); eh.g.title_user = rgs("title_user");
                eh.g.title_fb = rgs("title_fb"); eh.g.title_ko = rgs("title_ko"); eh.g.title_en = rgs("title_en"); eh.g.title_jp = rgs("title_jp"); eh.g.nk_ko_title = rgs("nk_ko_title"); eh.g.nk_ko_desc = rgs("nk_ko_desc");   /* K-326: 두 번째 켤 때부터 게임 소개가 사라지던 것 */
                for (int qi = 0; qi < 3; qi++) { auto it = rc.s.find(qi == 0 ? "c_intro0" : qi == 1 ? "c_intro1" : "c_intro2"); eh.g.intro[qi] = it == rc.s.end() ? std::string() : it->second; }
                eh.g.dir = gApp.exedir + "\\games\\" + d; eh.g.imgdir = rgs("imgdir");
                eh.g.lang = rgs("lang"); eh.g.short_t = rgs("short_t"); eh.g.short_ko = rgs("short_ko");
                eh.g.plang = rgs("plang"); eh.g.lang_exp = rgs("lang_exp"); eh.g.order_n = atoi(rgs("order_n").c_str());
                eh.g.fgroup = rgs("fgroup"); eh.g.gfont = rgs("gfont"); eh.g.variant_of = rgs("variant_of");
                eh.g.need_install = rgs("need_install") == "1";
                eh.g.dosnote = rgs("dosnote"); eh.g.block = rgs("block");
                eh.g.nosrc = rgs("nosrc") == "1"; eh.g.gone_hide = rgs("gone_hide") == "1";
                eh.g.disknote = rgs("disknote"); eh.g.more = rgs("more"); eh.g.boot_note = rgs("boot_note");
                eh.g.disk[0] = nmu(rgs("disk0")); eh.g.disk[1] = nmu(rgs("disk1"));
                eh.g.cur_fd[0] = rgs("curfd0"); eh.g.cur_fd[1] = rgs("curfd1");
                eh.g.fds = rgv("fds"); gApp.fdfiles[d] = rgv("fdfiles");
                std::map<std::string, std::string> ckv = rgm("kv");
                if (!eh.g.title_user.empty()) eh.g.short_t.clear();
                { auto vl = ckv.find("variant_label"); if (vl != ckv.end() && !vl->second.empty()) gApp.vlabel[d] = vl->second; }
                {   /* K-187: NK/libmeta/stem 없이 복원 — 표시값은 캐시(c_*) 그대로 */
                    bool autoreg = ckv.count("auto") && ckv["auto"] == "1"; eh.g.autoreg = autoreg;
                    eh.g.nkgid = rgs("nkgid"); eh.g.bootst = rgs("c_bootst"); eh.g.bootconf = rgs("c_bootconf");
                    eh.g.company = rgs("c_company"); eh.g.year = rgs("c_year"); eh.g.genre = rgs("c_genre"); eh.g.patch = rgs("c_patch"); eh.g.patch_by = rgs("c_patchby"); eh.g.devices = rgs("c_devices");
                    { auto mi_ = ckv.find("machine"); if (mi_ != ckv.end()) eh.g.machine = mi_->second; if (!gh_w98_here() && gh_w98_kv(ckv)) eh.g.machine = "w98"; }   /* K-362 */
                    eh.g.savekeys = rgs("savekeys"); eh.g.loadkeys = rgs("loadkeys");   /* K-366: rc.s 에 저장됨 */
                    if (eh.g.machine == "pc88" && eh.g.savekeys.empty()) { std::string sk_, lk_; auto upt_ = [](std::string s_) { size_t b_ = s_.find_first_not_of(" \\t\\r"), e_ = s_.find_last_not_of(" \\t\\r"); if (b_ == std::string::npos) return std::string(); s_ = s_.substr(b_, e_ - b_ + 1); for (auto & c_ : s_) c_ = (char)toupper((unsigned char)c_); return s_; }; for (auto & f_ : gApp.fdfiles[d]) { if (kh88_known_lookup_str(eh.g.imgdir + "\\\\" + f_, sk_, lk_)) { eh.g.savekeys = upt_(sk_); eh.g.loadkeys = upt_(lk_); break; } } }   /* K-366: 옛 캐시 보정 */
                    eh.g.has_demo = rgs("c_demo") == "1";
                    std::string gr = rgs("c_grade"); eh.g.grade = gr.empty() ? '-' : gr[0];
                    eh.g.judge = rgs("c_judge"); eh.g.jshort = rgs("c_jshort"); eh.g.metasrc = rgs("c_metsrc");
                    eh.g.orig = rgs("c_orig"); eh.g.dbhit = rgs("c_dbhit"); eh.g.stemc = rgs("c_stemc");
                    {   /* K-181 #14: 소멸 판정도 부팅 때 (game.ini 1회 읽기 + stat 몇 번. 폴더 통째 읽기는 안 함) */
                        int gc_ = 0; bool checked = false;
                        if (autoreg) {
                            std::string gsd, gidr, gfls;
                            prof::Ini gi_;
                            if (prof::ini_load(gApp.exedir + "\\games\\" + d + "\\game.ini", gi_) && gi_.count("game")) {
                                auto & Gm = gi_["game"];
                                if (Gm.count("srcdir")) gsd = Gm["srcdir"];
                                if (Gm.count("imgdir")) gidr = Gm["imgdir"];
                                if (Gm.count("files")) gfls = Gm["files"];
                            }
                            gc_ = gh_gone_class(gsd, gidr, gfls); checked = true;
                            if (rgv("disks").size() > 2 && kh393_diskc_cand(rgv("disks")[2], d) && kh393_hdi_wrong_row(d, "")) { hidden_hdd_++; gh_log("LIST hide hdd-row %s", d.c_str()); continue; }   /* K-393 + K-394: files=/disk_c로 판정 */
                        }
                        if (checked && gc_ == 1) {   /* 원본 소멸(저장소 붙어 있음) → 목록에서 뺀다 */
                            if (g_lc.r.erase(d)) g_lc.dirty = true;
                            lc_pruned_++; gh_log("LIST prune gone work %s", d.c_str());
                            continue;
                        }
                        if (checked && gc_ != 0) {   /* 저장소 안 보임 → 등록 유지 + 원본 없음 표시 */
                            eh.g.nosrc = true; eh.g.block = phr_("원본 없음 - 작품 추가 > 목록 정리에서 다시 찾기 / 목록에서 빼기");
                            es.push_back(eh); lc_hit_++; continue;
                        }
                        if (eh.g.nosrc || eh.g.gone_hide) { /* 캐시와 상태가 달라짐 → 아래 전수 코드로 (키가 다르므로 MISS) */ }
                        else { es.push_back(eh); lc_hit_++; continue; }
                    }
                }
            }
            /* 새로 생긴 항목·dirty → 아래 전수 코드로 (이 작품만 키 계산·MISS) */
            g_k187_dirty_.erase(d);
        }
        if (gh_tidy_hidden(gApp.exedir + "\\games\\" + d)) continue;   /* kx-clean */
        unsigned k0_ = SDL_GetTicks();   /* K-038a: 행 키 */
        std::string lc_gi = gApp.exedir + "\\games\\" + d + "\\game.ini";
        prof::Ini lc_gini; bool lc_hg = prof::ini_load(lc_gi, lc_gini);
        std::string lc_dup; /* K-038b: dup_of 무시 — 읽어도 숨기지 않는다 */
        if (!lc_dup.empty()) { if (g_lc.r.erase(d)) g_lc.dirty = true; continue; }   /* K-038b: 항상 거짓(위에서 읽지 않음) */
        std::string gdir_s = gApp.exedir + "\\games\\" + d, idir_s = gdir_s, sdir_s;
        if (lc_hg && lc_gini.count("game")) { auto & Gk = lc_gini["game"];
            auto iti = Gk.find("imgdir"); if (iti != Gk.end() && !iti->second.empty()) { std::string r = aw::sys_from_ini(iti->second); idir_s = (r.size() > 1 && (r[1] == ':' || r[0] == '/')) ? r : gApp.exedir + "\\" + r; }
            auto sti = Gk.find("srcdir"); if (sti != Gk.end() && !sti->second.empty()) sdir_s = aw::sys_from_ini(sti->second); }
        if (aw::path_has_saves(idir_s) || (!sdir_s.empty() && aw::path_has_saves(sdir_s))) { if (g_lc.r.erase(d)) g_lc.dirty = true; gh_log("LIST skip saves entry %s", d.c_str()); continue; }   /* K-038f: saves 하위 세이브용 사본은 목록에 올리지 않는다(game.ini는 그대로, dup_of 재사용 안 함) */
        std::string lc_key = aw::ListCache::fkey(lc_gi) + "\n" + aw::ListCache::fkey(gdir_s + "\\user.ini") + "\n" + lc_dirkey_m(gdir_s) + "\n" + lc_dirkey_m(idir_s) + "\n" + (sdir_s.empty() ? "missing:" : (sdir_s == idir_s || sdir_s == gdir_s ? "same:" : lc_dirkey_m(sdir_s))) + "\n" + lc_dirkey_m(gApp.savedir + "\\" + d);   /* K-393: saves\<id>가 비면 하드 줄 숨김이 풀리도록 키에 넣는다 */
        lc_tkey_ += SDL_GetTicks() - k0_;
        lc_seen_.insert(d);
        const aw::ListCache::Rec * lc_rec = NULL;
        { auto rit = g_lc.r.find(d); if (rit != g_lc.r.end()) { auto kit = rit->second.s.find("key"); if (kit != rit->second.s.end() && kit->second == lc_key) lc_rec = &rit->second; } }
        if (lc_rec != NULL) {   /* K-181 #14: 캐시가 「원본 없음」으로 기억한 자동 등록 작품은 다시 계산한다(옛 gone_hide 행 마이그레이션 + 소멸 확정 시 목록 제외) */
            auto jn = lc_rec->s.find("nosrc"), jg = lc_rec->s.find("gone_hide");
            if ((jn != lc_rec->s.end() && jn->second == "1") || (jg != lc_rec->s.end() && jg->second == "1")) {
                auto kv0 = lc_rec->m.find("kv");
                if (kv0 != lc_rec->m.end()) { auto au = kv0->second.find("auto"); if (au != kv0->second.end() && au->second == "1") lc_rec = NULL; }
            }
        }
        if (lc_rec != NULL) {   /* K-038a HIT */
            const aw::ListCache::Rec & rc = *lc_rec;
            auto rgs = [&](const char * k) -> std::string { auto it = rc.s.find(k); return it == rc.s.end() ? std::string() : it->second; };
            auto rgv = [&](const char * k) -> std::vector<std::string> { auto it = rc.v.find(k); return it == rc.v.end() ? std::vector<std::string>() : it->second; };
            auto rgm = [&](const char * k) -> std::map<std::string, std::string> { auto it = rc.m.find(k); return it == rc.m.end() ? std::map<std::string, std::string>() : it->second; };
            E eh; eh.order = atoi(rgs("order").c_str());
            eh.g.id = d; eh.g.title = rgs("title"); eh.g.src = rgs("src"); eh.g.ov = rgm("ov");
            eh.g.title_db = rgs("title_db"); eh.g.title_user = rgs("title_user");
            std::string title_s = rgs("title_db"), src_s = rgs("src");
            eh.g.dir = gdir_s; eh.g.imgdir = rgs("imgdir"); std::string imgdir_s = eh.g.imgdir;
            eh.g.lang = rgs("lang"); eh.g.short_t = rgs("short_t"); eh.g.short_ko = rgs("short_ko");
            eh.g.plang = rgs("plang"); eh.g.lang_exp = rgs("lang_exp"); eh.g.order_n = atoi(rgs("order_n").c_str());
            eh.g.fgroup = rgs("fgroup"); eh.g.gfont = rgs("gfont"); eh.g.variant_of = rgs("variant_of");
            eh.g.need_install = rgs("need_install") == "1";
            eh.g.dosnote = rgs("dosnote"); eh.g.block = rgs("block");
            eh.g.nosrc = rgs("nosrc") == "1"; eh.g.gone_hide = rgs("gone_hide") == "1";
            eh.g.disknote = rgs("disknote"); eh.g.more = rgs("more"); eh.g.boot_note = rgs("boot_note");
            eh.g.disk[0] = nmu(rgs("disk0")); eh.g.disk[1] = nmu(rgs("disk1"));
            eh.g.cur_fd[0] = rgs("curfd0"); eh.g.cur_fd[1] = rgs("curfd1");
            eh.g.fds = rgv("fds"); gApp.fdfiles[d] = rgv("fdfiles");
            std::map<std::string, std::string> ckv = rgm("kv");
            std::vector<std::string> cswap = rgv("swap"), cdisks = rgv("disks");
            const char * cdr[4] = { NULL, NULL, NULL, NULL };
            for (int qi = 0; qi < 4 && qi < (int)cdisks.size(); qi++) if (!cdisks[qi].empty()) cdr[qi] = cdisks[qi].c_str();
            if (!eh.g.title_user.empty()) eh.g.short_t.clear();
            { auto vl = ckv.find("variant_label"); if (vl != ckv.end() && !vl->second.empty()) gApp.vlabel[d] = vl->second; }
            { auto ckvs = [&](const char * k) -> std::string { auto it = ckv.find(k); return it == ckv.end() ? std::string() : it->second; };
              eh.g.company = ckvs("company"); eh.g.year = ckvs("year"); eh.g.genre = ckvs("genre"); eh.g.patch = ckvs("patch"); eh.g.devices = ckvs("devices");
              eh.g.machine = ckvs("machine"); if (!gh_w98_here() && gh_w98_kv(ckv)) eh.g.machine = "w98";   /* K-362 */
              eh.g.savekeys = rgs("savekeys"); eh.g.loadkeys = rgs("loadkeys");   /* K-366: rc.s */
              if (eh.g.machine == "pc88" && eh.g.savekeys.empty()) { std::string sk_, lk_; auto upt_ = [](std::string s_) { size_t b_ = s_.find_first_not_of(" \t\r"), e_ = s_.find_last_not_of(" \t\r"); if (b_ == std::string::npos) return std::string(); s_ = s_.substr(b_, e_ - b_ + 1); for (auto & c_ : s_) c_ = (char)toupper((unsigned char)c_); return s_; }; for (auto & f_ : gApp.fdfiles[d]) { if (kh88_known_lookup_str(eh.g.imgdir + "\\" + f_, sk_, lk_)) { eh.g.savekeys = upt_(sk_); eh.g.loadkeys = upt_(lk_); break; } } }   /* K-366: 옛 캐시 보정 */
              { libmeta::load(gApp.exedir + "/library_meta.tsv"); const libmeta::Row * lr = libmeta::find(d);   /* v0.6.8: 라이브러리 메타(없으면 건너뜀) */
                if (lr) { eh.g.title_jp = lr->title_jp; for (int q = 0; q < 3; q++) eh.g.intro[q] = lr->intro[q]; if (eh.g.company.empty()) eh.g.company = lr->publisher; if (eh.g.year.empty()) eh.g.year = lr->year; if (eh.g.genre.empty()) eh.g.genre = lr->genre; } }
              if (eh.g.devices.empty()) { std::string dv; auto add = [&](const char * s) { if (!dv.empty()) dv += " · "; dv += s; }; std::string mo = ckvs("mouse"), so = ckvs("sound"), jo = ckvs("joystick");
                  if (so.find("86") != std::string::npos) add(phr_("86 보드")); if (so.find("rhythm") != std::string::npos) add(phr_("리듬 WAV"));
                  if (mo == "required" || mo == "pointer" || mo == "optional") add(phr_("마우스"));   /* t869 */
                  if (jo.find("opn") != std::string::npos) add(phr_("OPN 조이스틱")); eh.g.devices = dv; }
              std::string demo = ckvs("demo"); eh.g.has_demo = !demo.empty();
              {   /* r017: 판정 등급 · 출처 · 실행 불가 사유(복원값과 동일해야 함) */
                  bool autoreg = ckvs("auto") == "1", curated = src_s == "DB" || ckvs("curated") == "1"; eh.g.autoreg = autoreg;
                  std::string gr = ckvs("grade"); eh.g.grade = gr.empty() ? '-' : gr[0]; eh.g.judge = ckvs("judge"); eh.g.jshort = ckvs("jshort"); eh.g.metasrc = ckvs("metasrc");
                  eh.g.orig = ckvs("orig"); eh.g.dbhit = ckvs("dbhit"); eh.g.stemc = ckvs("stem_cand");   /* #L6 */
                  {   /* r017 이전 문구(내부 용어)가 들어 있는 ini 는 쉬운 말로 바꿔 보여 준다 */
                      auto rep = [](std::string & s, const char * a, const char * b) { size_t k; while ((k = s.find(a)) != std::string::npos) s.replace(k, strlen(a), b); };
                      rep(eh.g.jshort, "A 큐레이션 DB 일치", "확인됨 (DB 일치)"); rep(eh.g.judge, "A 큐레이션 DB(해시 일치): ", "원판과 같은 파일 - "); rep(eh.g.judge, "큐레이션 DB", "DB");
                      rep(eh.g.jshort, "B 변형 · ", "추정 · "); rep(eh.g.jshort, "C 후보 · ", "후보 · "); }
                  if (gr.empty() && src_s == "DB") { eh.g.grade = 'A'; eh.g.dbhit = title_s; eh.g.judge = phr_("원판과 같은 파일 - ") + title_s + phr_(" (DB 일치)"); eh.g.jshort = "확인됨 (DB 일치)"; eh.g.metasrc = eh.g.metasrc.empty() ? std::string("DB") : eh.g.metasrc; }
                  else if (gr.empty() && !autoreg) {   /* game.ini 로 직접 정한 작품: DB 일치 여부도 같이 보인다 */
                      if (!eh.g.dbhit.empty()) { eh.g.grade = 'A'; eh.g.jshort = "직접 지정 · DB 일치"; eh.g.judge = phr_("game.ini 로 직접 지정 - 파일은 DB의 '") + eh.g.dbhit + phr_("' 와 일치"); }
                      else { eh.g.jshort = "직접 지정"; eh.g.judge = phr_("game.ini 로 직접 지정 (DB와 일치하는 파일 없음)"); } }
                  {   /* #L5: 기동 상태 */
                      gh_nk_load_once();
                      if (gApp.nk_.loaded && !gApp.nk_.boot.empty()) {
                          std::string gid = ckvs("nk_gid");   /* 1) game.ini 에 적어 둔 gamedb_nk 번호가 있으면 그것 */
                          if (gid.empty()) { const std::string sh = ckvs("sha1s"); size_t pp = 0; while (pp < sh.size() && gid.empty()) { size_t q = sh.find(',', pp); if (q == std::string::npos) q = sh.size(); auto it = gApp.nk_.bysha.find(sh.substr(pp, q - pp)); if (it != gApp.nk_.bysha.end()) gid = gApp.nk_.g[(size_t)it->second.first].gid; pp = q + 1; } }   /* 2) 이미지 sha1 이 gamedb_nk 원판과 같으면(앞 디스크부터) 그 작품 */
                          if (gid.empty()) gid = ckvs("boot_gid");   /* 2.5) 등록 때 원판 이름으로 자동 기입했거나 사람이 적은 boot_gid */
                          if (gid.empty()) {   /* 3) orig= → srcdir 끝 이름(원판 이름)으로 표를 찾아 후보가 정확히 1개일 때만 */
                              for (int w2 = 0; w2 < 2; w2++) { const std::string nm0 = ckvs(w2 ? "srcdir" : "orig"); if (nm0.empty()) continue;
                                  if (!w2 && nk::by_name(gApp.nk_, nm0, gid) == 1) break;   /* K-037 */
                                  const std::string nm = nk::src_base(nm0); if (!nk::src_key_ok(nm)) continue; nk::by_name(gApp.nk_, nm, gid); break; } }
                          if (!gid.empty()) g_stem_skip_gid++; else if (g_stem.loaded && (!ckvs("stem_done").empty() || !ckvs("nk_gid").empty() || !ckvs("variant_of").empty())) g_stem_skip_done++;   /* #P3-4 */
                          if (gid.empty() && g_stem.loaded && ckvs("stem_done").empty() && ckvs("nk_gid").empty() && ckvs("variant_of").empty()) {   /* #L6 */
                              if (lc_stem_tried_.insert(d).second) { StemJob j; j.id = d; j.hd = cdr[2] != NULL || cdr[3] != NULL;
                                  auto addi = [&](const std::string & f) { if (f.empty()) return; bool ab = (f.size() > 1 && f[1] == ':') || f[0] == '\\' || f[0] == '/'; j.paths.push_back(ab ? f : aw::join(imgdir_s, f)); };
                                  for (int i = 0; i < 4; i++) if (cdr[i]) addi(cdr[i]); for (auto & s : cswap) addi(s); g_stemq.push_back(j); } }
                          if (!gid.empty()) { eh.g.nkgid = gid; auto bi = gApp.nk_.boot.find(gid); if (bi != gApp.nk_.boot.end()) { eh.g.bootst = bi->second.st; eh.g.bootconf = bi->second.conf; } }
                          if (!gid.empty() && (eh.g.company.empty() || eh.g.year.empty())) {   /* t851 (C) */
                              static std::unordered_map<std::string, int> gix; if (gix.empty()) for (size_t q = 0; q < gApp.nk_.g.size(); q++) gix[gApp.nk_.g[q].gid] = (int)q;
                              auto gi2 = gix.find(gid); if (gi2 != gix.end()) { const nk::Game & ng = gApp.nk_.g[(size_t)gi2->second];
                                  auto okv = [](const std::string & v) { return !v.empty() && v != "-" && v.find("???") == std::string::npos; };
                                  if (eh.g.company.empty() && okv(ng.maker)) eh.g.company = ng.maker; if (eh.g.year.empty() && okv(ng.year)) eh.g.year = ng.year; } }
                          if (!gid.empty()) {   /* K-023: 한글 제목·소개(없으면 빈칸 → 기존 표시 그대로) */
                              static std::unordered_map<std::string, int> gkx; if (gkx.empty()) for (size_t q = 0; q < gApp.nk_.g.size(); q++) gkx[gApp.nk_.g[q].gid] = (int)q;
                              auto gk2 = gkx.find(gid); if (gk2 != gkx.end()) { const nk::Game & kg = gApp.nk_.g[(size_t)gk2->second];
                                  if (!kg.ko_title.empty()) eh.g.nk_ko_title = kg.ko_title; if (!kg.ko_desc.empty()) eh.g.nk_ko_desc = kg.ko_desc; } }
                      } }
              gh_xdb_row(eh.g, ckv);   /* K-326 */
              if (eh.g.year.empty()) {   /* t851 (B) */
                  for (const char * k2 : { "orig", "files", "srcdir" }) { const std::string v = ckvs(k2); for (size_t q = 0; q + 6 <= v.size() && eh.g.year.empty(); q++) if (v[q] == '(' && v[q + 5] == ')' && (v.compare(q + 1, 2, "19") == 0 || v.compare(q + 1, 2, "20") == 0) && isdigit((unsigned char)v[q + 3]) && isdigit((unsigned char)v[q + 4])) eh.g.year = v.substr(q + 1, 4); if (!eh.g.year.empty()) break; } }
              }   /* r017 */
            }   /* ckvs block */
            { bool autoreg = ckv.count("auto") && ckv["auto"] == "1", curated = src_s == "DB" || (ckv.count("curated") && ckv["curated"] == "1");
              gh_log("LISTBLK id=%s src=%s auto=%d curated=%d mouse=%s entry_req='%s' block='%s' boot_drive=%s/%s", d.c_str(), src_s.c_str(), autoreg ? 1 : 0, curated ? 1 : 0, (ckv.count("mouse") ? ckv["mouse"] : std::string()).c_str(), prof::g_entry_req.c_str(), eh.g.block.c_str(), (ckv.count("__val.boot_drive") ? ckv["__val.boot_drive"] : std::string()).c_str(), (ckv.count("__src.boot_drive") ? ckv["__src.boot_drive"] : std::string()).c_str()); }   /* K-001 */
            if (eh.g.autoreg && cdr[2] && kh393_diskc_cand(cdr[2], d) && kh393_hdi_wrong_row(d, "")) { hidden_hdd_++; gh_log("LIST hide hdd-row %s", d.c_str()); continue; }   /* K-393 + K-394 */
            if (eh.g.gone_hide) { hidden_gone_++; continue; }   /* v076za A-2 */
            es.push_back(eh); lc_hit_++; continue;
        }   /* K-038a HIT 끝 */
        unsigned p0_ = SDL_GetTicks();   /* K-038a */
        GProfile p; if (!gh_profile(d, p)) { if (g_lc.r.erase(d)) g_lc.dirty = true; continue; }
        lc_tprof_ += SDL_GetTicks() - p0_;
        /* K-038b: dup_of 무시 — 목록에서 숨기지 않는다 */
        E e; e.order = 100; auto o = p.kv.find("order"); if (o != p.kv.end()) e.order = atoi(o->second.c_str());
        e.g.id = d; e.g.title = p.title; e.g.src = p.src; e.g.ov = p.ov;
        e.g.title_db = p.title;   /* t49a (#809): 사용자 지정 표시 제목 - user.ini [game] title_user= (비면 DB·game.ini 제목) */
        { prof::Ini u_; std::string ud = gApp.exedir + "\\games\\" + d; if (prof::ini_load(ud + "/user.ini", u_) && u_.count("game") && u_["game"].count("title_user")) e.g.title_user = u_["game"]["title_user"]; if (!e.g.title_user.empty()) e.g.title = e.g.title_user; }
        {   /* t39: 언어·short·변형·글꼴 묶음 */
            ulist::fill(e.g, gApp.exedir + "\\games\\" + d, p.imgdir, p.kv, p.title); e.g.need_install = p.install_required;
            if (!e.g.title_user.empty()) e.g.short_t.clear();   /* t49a: 바꾼 제목은 자동 줄임을 새로 만든다 */
            { auto vl = p.kv.find("variant_label"); if (vl != p.kv.end() && !vl->second.empty()) gApp.vlabel[d] = vl->second; }
            std::string fn = p.font; { size_t sl = fn.find_last_of("\\/"); if (sl != std::string::npos) fn = fn.substr(sl + 1); if (fn.size() > 4 && (fn.compare(fn.size() - 4, 4, ".bmp") == 0 || fn.compare(fn.size() - 4, 4, ".BMP") == 0)) fn.resize(fn.size() - 4); }
            if (fn.empty()) { auto fk = p.kv.find("font_kind"); e.g.fgroup = (fk != p.kv.end() && fk->second == "kr" && !(p.kv.count("font_kind_src") && p.kv["font_kind_src"] == "unknown")) ? "ks2350" : (e.g.lang == "ko" ? "ks2350" : "jis"); }   /* 4967 슨상 「전체적용」: 미분류는 jis, 한글 증거(font_kind=kr·game_lang=ko)만 ks2350 (K-001) */
            else { e.g.fgroup = "custom"; e.g.gfont = fn; for (auto & f : gApp.ui_.fonts) if (f.ok && f.name == fn && p.font.find_first_of("\\/:.") == std::string::npos) e.g.fgroup = f.group; }
        }
        { auto kvs = [&](const char * k) -> std::string { auto it = p.kv.find(k); return it == p.kv.end() ? std::string() : it->second; };
          e.g.company = kvs("company"); e.g.year = kvs("year"); e.g.genre = kvs("genre"); e.g.patch = kvs("patch"); e.g.devices = kvs("devices");
          e.g.machine = kvs("machine"); if (!gh_w98_here() && gh_w98_kv(p.kv)) e.g.machine = "w98";   /* K-362 */
          { libmeta::load(gApp.exedir + "/library_meta.tsv"); const libmeta::Row * lr = libmeta::find(d);   /* v0.6.8: 라이브러리 메타(없으면 건너뜀) */
            if (lr) { e.g.title_jp = lr->title_jp; for (int q = 0; q < 3; q++) e.g.intro[q] = lr->intro[q]; if (e.g.company.empty()) e.g.company = lr->publisher; if (e.g.year.empty()) e.g.year = lr->year; if (e.g.genre.empty()) e.g.genre = lr->genre; } }
          if (e.g.devices.empty()) { std::string dv; auto add = [&](const char * s) { if (!dv.empty()) dv += " · "; dv += s; }; std::string mo = kvs("mouse"), so = kvs("sound"), jo = kvs("joystick");
              if (so.find("86") != std::string::npos) add(phr_("86 보드")); if (so.find("rhythm") != std::string::npos) add(phr_("리듬 WAV"));
              if (mo == "required" || mo == "pointer" || mo == "optional") add(phr_("마우스"));   /* t869: 필수/지원/선택 구별은 동작에 영향이 없어 한 라벨로. flags.ini mouse_support* 는 읽기만 하고 무시 */
              if (jo.find("opn") != std::string::npos) add(phr_("OPN 조이스틱")); e.g.devices = dv; }
          std::string demo = kvs("demo"); e.g.has_demo = !demo.empty();
          {   /* r017: 판정 등급 · 출처 · 실행 불가 사유(목록을 만들 때마다 계산 - 지원이 늘면 다시 등록하지 않아도 풀린다) */
              bool autoreg = kvs("auto") == "1", curated = p.src == "DB" || kvs("curated") == "1"; e.g.autoreg = autoreg;
              std::string gr = kvs("grade"); e.g.grade = gr.empty() ? '-' : gr[0]; e.g.judge = kvs("judge"); e.g.jshort = kvs("jshort"); e.g.metasrc = kvs("metasrc");
              e.g.orig = kvs("orig"); e.g.dbhit = kvs("dbhit"); e.g.stemc = kvs("stem_cand");   /* #L6 */
              {   /* r017 이전 문구(내부 용어)가 들어 있는 ini 는 쉬운 말로 바꿔 보여 준다 */
                  auto rep = [](std::string & s, const char * a, const char * b) { size_t k; while ((k = s.find(a)) != std::string::npos) s.replace(k, strlen(a), b); };
                  rep(e.g.jshort, "A 큐레이션 DB 일치", "확인됨 (DB 일치)"); rep(e.g.judge, "A 큐레이션 DB(해시 일치): ", "원판과 같은 파일 - "); rep(e.g.judge, "큐레이션 DB", "DB");
                  rep(e.g.jshort, "B 변형 · ", "추정 · "); rep(e.g.jshort, "C 후보 · ", "후보 · "); }
              if (gr.empty() && p.src == "DB") { e.g.grade = 'A'; e.g.dbhit = p.title; e.g.judge = phr_("원판과 같은 파일 - ") + p.title + phr_(" (DB 일치)"); e.g.jshort = "확인됨 (DB 일치)"; e.g.metasrc = e.g.metasrc.empty() ? std::string("DB") : e.g.metasrc; }
              else if (gr.empty() && !autoreg) {   /* game.ini 로 직접 정한 작품: DB 일치 여부도 같이 보인다 */
                  if (!e.g.dbhit.empty()) { e.g.grade = 'A'; e.g.jshort = "직접 지정 · DB 일치"; e.g.judge = phr_("game.ini 로 직접 지정 - 파일은 DB의 '") + e.g.dbhit + phr_("' 와 일치"); }
                  else { e.g.jshort = "직접 지정"; e.g.judge = phr_("game.ini 로 직접 지정 (DB와 일치하는 파일 없음)"); } }
              {   /* #L5: 기동 상태 - 제목 키(DB 일치 이름 우선)와 디스크 수가 같은 gamedb_nk 항목이 정확히 하나일 때만 잇는다(못 찾으면 「미확인」). 등록 때 nk_gid 를 적어 두는 안은 이번 빌드에 없음 */
                  gh_nk_load_once();
                  if (gApp.nk_.loaded && !gApp.nk_.boot.empty()) {
                      std::string gid = kvs("nk_gid");   /* 1) game.ini 에 적어 둔 gamedb_nk 번호가 있으면 그것 */
                      if (gid.empty()) { const std::string sh = kvs("sha1s"); size_t pp = 0; while (pp < sh.size() && gid.empty()) { size_t q = sh.find(',', pp); if (q == std::string::npos) q = sh.size(); auto it = gApp.nk_.bysha.find(sh.substr(pp, q - pp)); if (it != gApp.nk_.bysha.end()) gid = gApp.nk_.g[(size_t)it->second.first].gid; pp = q + 1; } }   /* 2) 이미지 sha1 이 gamedb_nk 원판과 같으면(앞 디스크부터) 그 작품 */
                      if (gid.empty()) gid = kvs("boot_gid");   /* 2.5) 등록 때 원판 이름으로 자동 기입했거나 사람이 적은 boot_gid */
                      if (gid.empty()) {   /* 3) orig= → srcdir 끝 이름(원판 이름)으로 표를 찾아 후보가 정확히 1개일 때만. 0개·2개 이상·한글 제목 흐린 찾기는 하지 않음(추측 금지) → 「미확인」 */
                          for (int w2 = 0; w2 < 2; w2++) { const std::string nm0 = kvs(w2 ? "srcdir" : "orig"); if (nm0.empty()) continue;
                              if (!w2 && nk::by_name(gApp.nk_, nm0, gid) == 1) break;   /* K-037: orig 는 DB 제목 그대로(괄호 포함)일 수 있어 src_base 로 깎기 전에 통째로 먼저 대조 */
                              const std::string nm = nk::src_base(nm0); if (!nk::src_key_ok(nm)) continue; nk::by_name(gApp.nk_, nm, gid); break; } }
                      if (!gid.empty()) g_stem_skip_gid++; else if (g_stem.loaded && (!kvs("stem_done").empty() || !kvs("nk_gid").empty() || !kvs("variant_of").empty())) g_stem_skip_done++;   /* #P3-4 */
                      if (gid.empty() && g_stem.loaded && kvs("stem_done").empty() && kvs("nk_gid").empty() && kvs("variant_of").empty()) {   /* #L6: 이미 등록된 작품은 목록이 뜬 뒤 한 작품씩(gh_stem_step) 판정 - 여기서는 대기열에만 넣는다 */
                          static std::set<std::string> & tried = lc_stem_tried_; if (tried.insert(d).second) { StemJob j; j.id = d; j.hd = p.disk[2] || p.disk[3];
                              auto addi = [&](const std::string & f) { if (f.empty()) return; bool ab = (f.size() > 1 && f[1] == ':') || f[0] == '\\' || f[0] == '/'; j.paths.push_back(ab ? f : aw::join(p.imgdir, f)); };
                              for (int i = 0; i < 4; i++) if (p.disk[i]) addi(p.disk[i]); for (auto & s : p.swap) addi(s); g_stemq.push_back(j); } }
                      if (!gid.empty()) { e.g.nkgid = gid; auto bi = gApp.nk_.boot.find(gid); if (bi != gApp.nk_.boot.end()) { e.g.bootst = bi->second.st; e.g.bootconf = bi->second.conf; } }
                      if (!gid.empty() && (e.g.company.empty() || e.g.year.empty())) {   /* t851 (C): DB 번호가 정해졌으면 gamedb_nk 의 발매사·연도를 가져온다(「????」·「-」 는 제외) */
                          static std::unordered_map<std::string, int> gix; if (gix.empty()) for (size_t q = 0; q < gApp.nk_.g.size(); q++) gix[gApp.nk_.g[q].gid] = (int)q;
                          auto gi2 = gix.find(gid); if (gi2 != gix.end()) { const nk::Game & ng = gApp.nk_.g[(size_t)gi2->second];
                              auto okv = [](const std::string & v) { return !v.empty() && v != "-" && v.find("???") == std::string::npos; };
                              if (e.g.company.empty() && okv(ng.maker)) e.g.company = ng.maker; if (e.g.year.empty() && okv(ng.year)) e.g.year = ng.year; } }
                      if (!gid.empty()) {   /* K-023: 한글 제목·소개(없으면 빈칸 → 기존 표시 그대로) */
                          static std::unordered_map<std::string, int> gkx; if (gkx.empty()) for (size_t q = 0; q < gApp.nk_.g.size(); q++) gkx[gApp.nk_.g[q].gid] = (int)q;
                          auto gk2 = gkx.find(gid); if (gk2 != gkx.end()) { const nk::Game & kg = gApp.nk_.g[(size_t)gk2->second];
                              if (!kg.ko_title.empty()) e.g.nk_ko_title = kg.ko_title; if (!kg.ko_desc.empty()) e.g.nk_ko_desc = kg.ko_desc; } }
                  } }
          gh_xdb_row(e.g, p.kv);   /* K-326 */
          if (e.g.year.empty()) {   /* t851 (B): 연도를 못 얻었으면 원판·파일 이름 안의 「(1995)」 꼴에서 */
              for (const char * k2 : { "orig", "files", "srcdir" }) { const std::string v = kvs(k2); for (size_t q = 0; q + 6 <= v.size() && e.g.year.empty(); q++) if (v[q] == '(' && v[q + 5] == ')' && (v.compare(q + 1, 2, "19") == 0 || v.compare(q + 1, 2, "20") == 0) && isdigit((unsigned char)v[q + 3]) && isdigit((unsigned char)v[q + 4])) e.g.year = v.substr(q + 1, 4); if (!e.g.year.empty()) break; } }
              prof::Profile q; q.install_required = p.install_required; q.reason = p.reason; q.disk.assign(4, std::string()); for (int i = 0; i < 4; i++) if (p.disk[i]) q.disk[i] = p.disk[i];
              std::map<std::string, std::string> kv = p.kv; if (curated) kv["curated"] = "1"; kv["__id"] = d; if (!autoreg) kv.erase("mouse");   /* 직접 정한 작품은 마우스 때문에 막지 않는다 */
              e.g.dosnote = aw::dos_note(q, kv); e.g.block = aw::block_reason(q, kv); if (e.g.block.empty() && !kvs("block").empty() && kvs("block").find("마우스 필수") == std::string::npos) e.g.block = kvs("block");   /* t48a (#615): 마우스 필수 문구는 막는 사유가 아님 */
              if (autoreg) { std::string sd, idr, fls; { prof::Ini gi_; if (prof::ini_load(gApp.exedir + "\\games\\" + d + "/game.ini", gi_) && gi_.count("game")) { auto & G_ = gi_["game"]; if (G_.count("srcdir")) sd = G_["srcdir"]; if (G_.count("imgdir")) idr = G_["imgdir"]; if (G_.count("files")) fls = G_["files"]; } }   /* t724: p.kv 값은 ANSI 로 바뀐 것이라 한글 경로가 깨진다 - game.ini 의 UTF-8 원문으로 본다(목록 정리와 같은 읽기) */
                  const int gc_ = gh_gone_class(sd, idr, fls);   /* K-181 #14 */
                  if (gc_ == 1) {   /* 원본이 실제로 없어졌고 저장소는 붙어 있음 → 검색·목록에서 뺀다. game.ini·세이브는 그대로(다시 넣으면 재등록). */
                      if (g_lc.r.erase(d)) g_lc.dirty = true;
                      lc_pruned_++; gh_log("LIST prune gone work %s (src=%s)", d.c_str(), (!idr.empty() ? idr : sd).c_str());
                      lc_ttail_ += SDL_GetTicks() - p0_; continue;
                  }
                  if (gc_ != 0) { e.g.nosrc = true; e.g.block = phr_("원본 없음 - 작품 추가 > 목록 정리에서 다시 찾기 / 목록에서 빼기"); } }   /* #144-2: 원본이 없는 작품은 실행하지 않는다 · gc_==2(저장소 안 보임)는 등록 유지 */
              gh_log("LISTBLK id=%s src=%s auto=%d curated=%d mouse=%s entry_req='%s' block='%s' boot_drive=%s/%s", d.c_str(), p.src.c_str(), autoreg ? 1 : 0, curated ? 1 : 0, kvs("mouse").c_str(), prof::g_entry_req.c_str(), e.g.block.c_str(), kvs("__val.boot_drive").c_str(), kvs("__src.boot_drive").c_str()); }   /* K-001 */
          std::string upath_ = gApp.savedir + "\\" + d + "\\disk\\USER.d88";   /* K-366: 메뉴 「저장 디스크」 줄의 자리 (실제 파일은 실행/교체 때 만든다) */
          auto flb = [&](const std::string & f) -> std::string {
              if (f == upath_) return phr_("저장 디스크");
              if (p.disk[0] && f == p.disk[0] && !kvs("label_a").empty()) return kvs("label_a"); if (p.disk[1] && f == p.disk[1] && !kvs("label_b").empty()) return kvs("label_b");
              if (!demo.empty() && f == demo) return kvs("label_demo").empty() ? std::string(phr_("오프닝(데모) 디스크")) : kvs("label_demo");
              std::string n = f; if (aw::is_hex40(n)) { std::vector<std::string> ord; for (int q = 0; q < 2; q++) if (p.disk[q] && *p.disk[q]) ord.push_back(p.disk[q]); for (auto & s : p.swap) ord.push_back(s); return gh_fd_real(p, n, ord); } size_t dd = n.find_last_of('.'); if (dd != std::string::npos && n.size() - dd <= 5) n = n.substr(0, dd); return n; };
          std::vector<std::string> files; auto addf = [&](const char * f) { if (!f || !*f) return; for (auto & x : files) if (x == f) return; files.push_back(f); };
          for (int i = 0; i < 2; i++) addf(p.disk[i]); for (auto & s : p.swap) addf(s.c_str()); addf(demo.c_str());
          if (kvs("machine") == "pc88") addf(upath_.c_str());   /* K-366 */
          if (kvs("machine") == "pc88") {   /* K-366: 인포 키 표시 (ini userdisk_keys > known.ini) */
              std::string sk_, lk_; std::string uk_ = kvs("userdisk_keys");
              auto uptrim_ = [](std::string s_) { size_t b_ = s_.find_first_not_of(" \t\r"), e_ = s_.find_last_not_of(" \t\r"); if (b_ == std::string::npos) return std::string(); s_ = s_.substr(b_, e_ - b_ + 1); for (auto & c_ : s_) c_ = (char)toupper((unsigned char)c_); return s_; };
              if (!uk_.empty()) { size_t cm_ = uk_.find(','); sk_ = uptrim_(uk_.substr(0, cm_)); if (cm_ != std::string::npos) lk_ = uptrim_(uk_.substr(cm_ + 1)); }
              else { for (auto & f_ : files) { if (kh88_known_lookup_str(p.imgdir + "\\" + f_, sk_, lk_)) { sk_ = uptrim_(sk_); lk_ = uptrim_(lk_); break; } sk_.clear(); lk_.clear(); } }
              e.g.savekeys = sk_; e.g.loadkeys = lk_;
          }
          for (auto & f : files) { e.g.fds.push_back(flb(f)); }
          gApp.fdfiles[d] = files;
          for (int i = 0; i < 2; i++) if (p.disk[i]) e.g.cur_fd[i] = flb(p.disk[i]);
          int nfd = 0; for (auto & f : files) if (f != demo) nfd++; bool hd = p.disk[2] || p.disk[3];
          e.g.disknote = hd ? (nfd ? "HDD + FD " + std::to_string(nfd) + "장" : std::string("HDD")) : (nfd ? "FD " + std::to_string(nfd) + "장" : std::string("-"));
          if (!demo.empty()) e.g.disknote += " + 오프닝";   /* K-410: 담아 둘 때는 한국어로, 그릴 때 disk_tr 이 지금 말로 */
          { std::string mo = kvs("more"); if (!mo.empty()) { e.g.more = mo; size_t k; while ((k = mo.find(" | ")) != std::string::npos) mo.replace(k, 3, " / "); e.g.disknote += "  함께 있는 이미지: " + mo; } } }
        std::vector<std::string> ls; for (int i = 0; i < 4; i++) { std::string l = lbl(p, i); if (!l.empty()) ls.push_back(l); }
        if (ls.size() > 0) e.g.disk[0] = ls[0]; if (ls.size() > 1) e.g.disk[1] = ls[1];
        e.g.boot_note = p.install_required ? std::string(phr_("하드 설치 전용 (설치 단계 필요)")) : std::string("\x01") + std::string(1, p.bootletter);   /* v076zi #4097: 조각 합성(끝 공백 키)이 en/ja 에서 한국어로 남던 것 → 포맷 키 한 개 */
        if (p.install_required && ls.empty()) e.g.disk[0] = phr_("부팅 가능한 디스크 없음");
        if (e.g.autoreg && p.disk[2] && kh393_diskc_cand(p.disk[2], d) && kh393_hdi_wrong_row(d, "")) { hidden_hdd_++; gh_log("LIST hide hdd-row %s", d.c_str()); continue; }   /* K-393 + K-394 */
        if (e.g.gone_hide) { hidden_gone_++; continue; }   /* v076za A-2: 저장소는 붙어 있는데 원본이 없는 작품은 목록에서 숨기고 끝에 개수 줄 */
        es.push_back(e);
        lc_kv_[d] = p.kv; lc_swap_[d].clear(); for (auto & s : p.swap) lc_swap_[d].push_back(s); lc_disk_[d].clear(); for (int qi_ = 0; qi_ < 4; qi_++) lc_disk_[d].push_back(p.disk[qi_] ? p.disk[qi_] : std::string()); lc_keys_[d] = lc_key; lc_ord_[d] = e.order; lc_missid_.insert(d); lc_miss_++;   /* K-038a */
        lc_ttail_ += SDL_GetTicks() - p0_;
    }
    /* K-352: 「게임 DB 편집」 — 기본 브라우저로 res\tools\db_editor.html 을 연다(윈도·안드 공통 SDL_OpenURL). 못 열면 파일 자리를 한 줄로 알린다. */
    auto gh_open_dbedit = []() {
        std::string path = gApp.exedir + "\\res\\tools\\db_editor.html";
        auto fail_note_ = [&]() { std::string tail_ = path.size() > 44 ? ("…" + path.substr(path.size() - 44)) : path; gApp.note = std::string(phr_("브라우저를 못 열었습니다. 이 파일을 직접 여세요: ")) + tail_; gApp.note_until = SDL_GetTicks() + 8000u; };   /* K-369: 한 줄로 들어가 아래 조작 안내를 덮지 않게 (전체 경로는 로그에) */
#if defined(__ANDROID__)
        int rc_ = plat::exists(path.c_str()) ? kha_open_dbedit_activity(path) : -2;
        gh_log("DBEDIT open: KhDbEditActivity (in-app WebView) path=%s rc=%d", path.c_str(), rc_);
        if (rc_ != 0) { gh_log("DBEDIT FAILED path=%s", path.c_str()); fail_note_(); }
        return;
#endif
        if (!plat::exists(path)) { gh_log("DBEDIT cannot open, file missing: %s", path.c_str()); fail_note_(); return; }
        std::string url = "file:///"; for (char c : path) { if (c == '\\') url += '/'; else if (c == ' ') url += "%20"; else url += c; }
        if (gApp.headless) { gh_log("DBEDIT open command (headless, not launched): SDL_OpenURL %s", url.c_str()); return; }
        int rc = SDL_OpenURL(url.c_str());
        gh_log("DBEDIT open: SDL_OpenURL %s rc=%d", url.c_str(), rc);
        if (rc != 0) { gh_log("DBEDIT FAILED path=%s", path.c_str()); fail_note_(); }
    };
    ui::g_dbedit_cb = gh_open_dbedit;
    {   /* K-049: tools\*\[game.ini kind=tool] -> tool-tab-only list (outside games scan and list_cache) */
        /* K-085: MIMPI bundle removed. keep kind=tool scan for K-088. hide
         * tools\mimpi only when its game.ini is our old auto-generated
         * default (user-modified stays visible, never delete on device). */
        mim::EnsureRes mer_ = mim::ensure(gApp.exedir, false);
        gh_log("TOOLS ensure made=%d kept=%d complete=%d", mer_.made, mer_.kept, mer_.complete ? 1 : 0);
        std::vector<std::string> tf_, ts_;
        gh_list_dir(gApp.exedir + "\\tools", tf_, &ts_);
        std::sort(ts_.begin(), ts_.end());
        for (auto & t : ts_) {
            std::string td = gApp.exedir + "\\tools\\" + t, gi = td + "\\game.ini";
            prof::Ini ti;
            if (!prof::ini_load(gi, ti) || !ti.count("game")) continue;
            std::map<std::string, std::string> & tg = ti["game"];
            auto ki = tg.find("kind");
            if (ki == tg.end() || ki->second != "tool") continue;
            if (t == "mimpi" && mim::should_hide_mimpi_tool(gApp.exedir)) { gh_log("TOOL 'mimpi' hidden (default game.ini)"); continue; }
            mim::tool_ids().insert(t);
            E eh;
            eh.order = 200; eh.g.id = t; eh.g.dir = td; eh.g.imgdir = td; eh.g.istool = true;
            auto ti2 = tg.find("title");
            eh.g.title = (ti2 != tg.end() && !ti2->second.empty()) ? ti2->second : t;
            eh.g.title_db = eh.g.title; eh.g.src = "tool";
            es.push_back(eh);
            gh_log("TOOL '%s' kind=tool (%s)", t.c_str(), eh.g.title.c_str());
        }
        {   /* K-088: 내장 MIDI 플레이어 = 도구 탭 합성 항목(폴더·game.ini 없음, 에뮬 시작 대신 내부 화면). MIMPI는 그대로 둔다. */
            E eh;
            eh.order = 199; eh.g.id = "midplay"; eh.g.dir = gApp.exedir + "\\tools\\midplay"; eh.g.imgdir = eh.g.dir; eh.g.istool = true;
            eh.g.title_ko = "MIDI 플레이어"; eh.g.title_en = "MIDI Player"; eh.g.title_jp = "MIDIプレーヤー";
            eh.g.title_db = eh.g.title_ko; eh.g.title_fb = eh.g.title_ko; eh.g.title = eh.g.title_ko; eh.g.src = "tool";
            es.push_back(eh);
            mim::tool_ids().insert("midplay");
            gh_log("TOOL 'midplay' kind=tool (built-in MIDI player)");
        }
        {   /* K-112C: 도구 탭 내장 행 「진단」 = 기존 S_DIAG 화면 진입(폴더·game.ini 없음, 에뮬 시작 없음). 설정 쪽 진입은 유지. 부팅 대상이 아니라 tool_ids에는 넣지 않는다. */
            E eh;
            eh.order = 201; eh.g.id = "diag"; eh.g.dir = gApp.exedir + "\\tools\\diag"; eh.g.imgdir = eh.g.dir; eh.g.istool = true;
            eh.g.title_ko = "진단"; eh.g.title_en = "Diagnostics"; eh.g.title_jp = "診断";
            eh.g.title_db = eh.g.title_ko; eh.g.title_fb = eh.g.title_ko; eh.g.title = eh.g.title_ko; eh.g.src = "tool";
            es.push_back(eh);
            gh_log("TOOL 'diag' kind=tool (built-in diagnostics screen)");
        }
        {   /* K-352: 도구 탭 내장 행 「게임 DB 편집」 = 브라우저 페이지(res\tools\db_editor.html) 열기. 에뮬 시작 없음 */
            E eh;
            eh.order = 202; eh.g.id = "dbedit"; eh.g.dir = gApp.exedir + "\\res\\tools"; eh.g.imgdir = eh.g.dir; eh.g.istool = true;
            eh.g.title_ko = "게임 DB 편집"; eh.g.title_en = "Game DB Editor"; eh.g.title_jp = "ゲームDBエディタ";
            eh.g.title_db = eh.g.title_ko; eh.g.title_fb = eh.g.title_ko; eh.g.title = eh.g.title_ko; eh.g.src = "tool";
            es.push_back(eh);
            gh_log("TOOL 'dbedit' kind=tool (built-in DB editor page)");
        }
    }
    std::stable_sort(es.begin(), es.end(), [](const E & a, const E & b) { return a.order < b.order; });
    for (auto & e : es) { if (!KH_OTHER_MACHINES && !e.g.istool && (e.g.machine == "pc88" || e.g.machine == "dos" || e.g.machine == "w98")) { gh_log("LIST skip %s: machine %s is not in this release", e.g.id.c_str(), e.g.machine.c_str()); continue; } if (e.g.machine == "w98") { gh_log("LIST skip %s: Windows 98 games are not ready on this device", e.g.id.c_str()); continue; } gApp.ui_.games.push_back(e.g); }
    ulist::load_all(gApp.ui_.games, &gApp.vlabel);
    if (k187_fast_) { gh_retitle_gather_new(); gh_retitle_pick(); } else gh_retitle_all();   /* K-187: fast는 후보가 캐시에 있어 고르기만(새 작품만 수집) */
    {   /* K-038a: miss 분만 기록 + 사라진 id 정리 (K-187: retitle 뒤 저장 — 제목·표시값 최종본을 캐시해 다음 부팅 NK 없이 복원) */
        const unsigned s0_ = SDL_GetTicks();
        std::map<std::string, const ui::UiGame *> byid;
        for (auto & gm : gApp.ui_.games) if (!gm.id.empty()) byid[gm.id] = &gm;
        for (auto & id : lc_missid_) {
            auto git = byid.find(id); if (git == byid.end()) { if (g_lc.r.erase(id)) g_lc.dirty = true; continue; }
            auto kit = lc_kv_.find(id); if (kit == lc_kv_.end()) continue;
            const ui::UiGame & G = *git->second;
            aw::ListCache::Rec rc; rc.s["key"] = lc_keys_[id];
            rc.s["order"] = std::to_string(lc_ord_[id]);
            rc.s["title"] = G.title; rc.s["title_db"] = G.title_db; rc.s["title_user"] = G.title_user; rc.s["src"] = G.src;
            rc.s["lang"] = G.lang; rc.s["short_t"] = G.short_t; rc.s["short_ko"] = G.short_ko;
            rc.s["plang"] = G.plang; rc.s["lang_exp"] = G.lang_exp; rc.s["order_n"] = std::to_string(G.order_n);
            rc.s["fgroup"] = G.fgroup; rc.s["gfont"] = G.gfont; rc.s["variant_of"] = kit->second.count("variant_of") ? kit->second["variant_of"] : std::string();
            rc.s["need_install"] = G.need_install ? "1" : "0";
            rc.s["imgdir"] = G.imgdir;
            rc.s["dosnote"] = G.dosnote; rc.s["block"] = G.block;
            rc.s["nosrc"] = G.nosrc ? "1" : "0"; rc.s["gone_hide"] = G.gone_hide ? "1" : "0";
            rc.s["disknote"] = G.disknote; rc.s["more"] = G.more; rc.s["boot_note"] = G.boot_note;
            rc.s["disk0"] = G.disk[0]; rc.s["disk1"] = G.disk[1];
            rc.s["savekeys"] = G.savekeys; rc.s["loadkeys"] = G.loadkeys;   /* K-366 */
            rc.s["curfd0"] = G.cur_fd[0]; rc.s["curfd1"] = G.cur_fd[1];
            rc.v["fds"] = G.fds;
            { auto fit = gApp.fdfiles.find(id); rc.v["fdfiles"] = fit == gApp.fdfiles.end() ? std::vector<std::string>() : fit->second; }
            rc.v["disks"] = lc_disk_[id]; rc.v["swap"] = lc_swap_[id];
            rc.m["kv"] = kit->second; rc.m["ov"] = G.ov;
            {   /* K-187: NK/libmeta 없이 복원할 표시값 최종본 */
                rc.s["nkgid"] = G.nkgid; rc.s["c_bootst"] = G.bootst; rc.s["c_bootconf"] = G.bootconf;
                rc.s["c_company"] = G.company; rc.s["c_year"] = G.year; rc.s["c_genre"] = G.genre; rc.s["c_patch"] = G.patch; rc.s["c_patchby"] = G.patch_by; rc.s["c_devices"] = G.devices;
                rc.s["c_demo"] = G.has_demo ? "1" : "0";
                rc.s["c_grade"] = G.grade ? std::string(1, G.grade) : std::string();
                rc.s["c_judge"] = G.judge; rc.s["c_jshort"] = G.jshort; rc.s["c_metsrc"] = G.metasrc;
                rc.s["c_orig"] = G.orig; rc.s["c_dbhit"] = G.dbhit; rc.s["c_stemc"] = G.stemc;
                rc.s["title_fb"] = G.title_fb; rc.s["title_ko"] = G.title_ko; rc.s["title_en"] = G.title_en; rc.s["title_jp"] = G.title_jp; rc.s["nk_ko_title"] = G.nk_ko_title; rc.s["nk_ko_desc"] = G.nk_ko_desc;
                rc.s["c_intro0"] = G.intro[0]; rc.s["c_intro1"] = G.intro[1]; rc.s["c_intro2"] = G.intro[2];
            }
            g_lc.r[id] = rc; g_lc.dirty = true;
        }
        for (auto it = g_lc.r.begin(); it != g_lc.r.end();) { if (lc_seen_.count(it->first)) ++it; else { g_lc.r.erase(it++); g_lc.dirty = true; } }
        if (g_lc.dirty) g_lc.save(gApp.exedir + "\\list_cache.tsv");
        lc_tsave_ = SDL_GetTicks() - s0_;
    }
    if (hidden_gone_ > 0) { g_hidden_gone_n = hidden_gone_; ui::UiGame hg; hg.id = ""; { std::string t_ = phr_("숨겨짐 {N}개"); const size_t p_ = t_.find("{N}"); if (p_ != std::string::npos) t_.replace(p_, 3, std::to_string(hidden_gone_)); hg.title = t_; } hg.disk[0] = phr_("원본 없음"); hg.nosrc = true; gApp.ui_.games.push_back(hg); gh_log("LIST 원본 없는 작품 %d개 숨김(저장소는 붙어 있음) + 개수 줄", hidden_gone_); }   /* v076za A-2 */
    {   /* 빌드 3 (#547): 분류 집계 로그 + 업그레이드 뒤 첫 실행 한 번 안내(파일 이동 없음) */
        int nko = 0, njp = 0, nun = 0; for (auto & g_ : gApp.ui_.games) { if (!g_.variant_of.empty() || g_.id.empty() || g_.istool) continue; if (g_.lang == "ko") nko++; else if (g_.lang == "jp") njp++; else nun++; }
        gh_log("CLASS ko=%d jp=%d un=%d", nko, njp, nun);
        /* K-412: the line "moved to the Unclassified tab" is gone: there is no such tab any more */
    }
    {   /* K-332b: 지난번 시작이 디스크를 못 열어 끝났으면 그 까닭을 한 번 보여 준다 */
        const std::string be_ = gApp.exedir + "\\boot_error.txt";
        if (FILE * bf_ = fopen(be_.c_str(), "rb")) { char ln_[512] = { 0 }; if (!fgets(ln_, sizeof ln_, bf_)) ln_[0] = 0; fclose(bf_); plat::remove_file(be_);   /* K-332d: remove() 는 토르에서 역슬래시 경로를 못 지워 알림이 켤 때마다 다시 떴다 */
            std::string nm_ = prof::trim(ln_);
            bool hex40_ = nm_.size() == 40; for (size_t hi_ = 0; hex40_ && hi_ < nm_.size(); hi_++) if (!isxdigit((unsigned char)nm_[hi_])) hex40_ = false;   /* K-332c: 내장 설정의 디스크를 폴더에서 못 찾은 경우 — 이름 자리에 해시가 남아 있다 */
            std::string kind_; if (!nm_.empty() && nm_[0] == '!') { size_t cp_ = nm_.find(':'); if (cp_ != std::string::npos) { kind_ = nm_.substr(1, cp_ - 1); nm_ = nm_.substr(cp_ + 1); hex40_ = false; } }   /* K-337: 「!종류:이름」 */
            if (kind_ == "bad") gApp.note = std::string(phr_("디스크 파일이 손상됐거나 잘렸을 수 있어 시작하지 못했습니다")) + (nm_.empty() ? std::string() : ": " + aw::acp_to_u8(nm_));
            else if (kind_ == "empty") gApp.note = std::string(phr_("첫 디스크에 부팅 정보가 없어 시작하지 못했습니다 (부팅 디스크가 아닐 수 있습니다)")) + (nm_.empty() ? std::string() : ": " + aw::acp_to_u8(nm_));
            else if (kind_ == "none") gApp.note = std::string(phr_("부팅할 디스크가 연결되어 있지 않아 시작하지 못했습니다"));
            else gApp.note = hex40_ ? std::string(phr_("이 게임의 시작 디스크를 폴더에서 찾지 못해 시작하지 못했습니다")) : std::string(phr_("디스크 파일을 열 수 없어 시작하지 못했습니다")) + ": " + aw::acp_to_u8(nm_); gApp.note_until = SDL_GetTicks() + 12000u; gh_log("BOOTERR note: %s", nm_.c_str()); }
    }
    {   /* K-181 #10: 게임이 하나도 없으면 도구를 게임처럼 잡지 않는다. 자리 표시(안내) 행을 맨 앞에 두고 cur를 그리로. 도구 탭의 도구는 그대로. */
        int nreal_ = 0; for (auto & gm_ : gApp.ui_.games) if (!gm_.istool && !gm_.id.empty()) nreal_++;
        if (nreal_ == 0) {
            ui::UiGame g; g.id = ""; g.title = phr_("작품이 없습니다"); g.disk[0] = phr_("games 폴더에 작품 폴더를 넣어 주세요"); g.boot_note = "";
            gApp.ui_.games.insert(gApp.ui_.games.begin(), g);
            gApp.ui_.cur = 0; gApp.ui_.pick = 0; gApp.ui_.sel_entry.clear();
            gh_log("LIST no games: placeholder row, tools stay in tool tab only");
        }
    }
    if (gApp.ui_.games.empty()) {
        ui::UiGame g; g.id = ""; g.title = phr_("작품이 없습니다"); g.disk[0] = phr_("games 폴더에 작품 폴더를 넣어 주세요"); g.boot_note = ""; gApp.ui_.games.push_back(g);
        if (!gApp.uitest_dir.empty()) {   /* 캡처 시험용 표본 */
            gApp.ui_.games.clear(); const char * T[4][2] = { { "hukyou", phr_("환세풍광전") }, { "kaitou", phr_("환세쾌도전") }, { "kitan", phr_("환세희담") }, { "torimono", phr_("환세포물장") } };
            for (int i = 0; i < 4; i++) { ui::UiGame x; x.id = T[i][0]; x.title = T[i][1]; x.disk[0] = std::string("A: ") + T[i][1] + phr_(" 디스크"); x.boot_note = phr_("부팅  A 드라이브"); gApp.ui_.games.push_back(x); }
        }
    }
    gApp.ui_.build = std::string(KH_VER_DISP);   /* E1R: menu shows tag-free */
    gh_log("version: %s", KH_VERSION_DISP);   /* E1R: full tag stays in log · K-367: 굽기 태그가 있으면 함께 */   /* t52a (#53): 내부 빌드명은 로그에만 */
    gh_log("games: %d", (int)gApp.ui_.games.size());
    gh_log("T38a listcache key=%ums prof=%ums tail=%ums save=%ums hit=%u miss=%u pruned=%u", lc_tkey_, lc_tprof_, lc_ttail_, lc_tsave_, lc_hit_, lc_miss_, lc_pruned_);   /* K-038a: 2회차부터 key+복원만 */   /* K-181 #14 */
    gh_log("T37 list build games=%d %ums (game.ini·LISTBLK·retitle)", (int)gApp.ui_.games.size(), SDL_GetTicks() - li0_);
    gh_log("K187 boot mode=%s sha=%s rows=%d seen=%d dirty_left=%d", k187_fast_ ? "fast" : "full", prof::Sha1::use_hw_name(), (int)g_lc.r.size(), (int)lc_seen_.size(), (int)g_k187_dirty_.size());
    g_k187_list_lang_ = phr_lang_cur;
}
/* ------------------------------------------------------------------ r017: 작품 추가 · 게임 폴더 자동 등록 */
#include "platform/plat_dialog.h"   /* S9e-N 3: OS headers and dialogs live in platform */
static void gh_nk_load_once(void) {
    static bool done = false; if (done) return; done = true;
    std::string p = gApp.nkdb_path.empty() ? gApp.exedir + "\\gamedb_nk.tsv" : gApp.nkdb_path;
    if (nk::load(p, gApp.nk_)) { nk::load_sig(gApp.exedir + "\\gamedb_nk_sig.tsv", gApp.nk_); gh_log("gamedb_nk: %d games, %d sha1 (nk=%s tosec=%s)", (int)gApp.nk_.g.size(), (int)gApp.nk_.bysha.size(), gApp.nk_.ver_nk.c_str(), gApp.nk_.ver_tosec.c_str()); }
    else gh_log("gamedb_nk: none (%s)", p.c_str());
    { int nb = nk::load_boot(gApp.exedir + "\\gamedb_nk_boot.tsv", gApp.nk_); gh_log("gamedb_nk_boot: %d rows", nb); }   /* #L5 */
    { bool ok = stem::load(gApp.exedir + "\\gamedb_nk_stem.tsv", g_stem); gh_log("gamedb_nk_stem: %s (%d games, %d stems)", ok ? "ok" : "none", (int)g_stem.g.size(), (int)g_stem.stems.size()); }   /* #L6 */
    prof::orig_sha() = [](const std::string & h) { return gApp.nk_.bysha.count(h) != 0; };   /* K-415 */
    gApp.shacache.load(gApp.exedir + "\\sha_cache.tsv");
}
static plat::native_win gh_hwnd(void) { return gApp.win ? plat::window_native(gApp.win) : NULL; }

/* ---- t52a (#54/#55): 제목표시줄이 윈도우 앱 테마를 따른다 ---------------------------------------------
 * HKCU\Software\Microsoft\Windows\CurrentVersion\Themes\Personalize\AppsUseLightTheme == 1 이면 밝게, 그 밖(값 없음·0·읽기 실패)은 어둡게.
 * DwmSetWindowAttribute 20(DWMWA_USE_IMMERSIVE_DARK_MODE) 을 먼저, 실패하면 19(구 Win10 1809~1903 값). 둘 다 실패하거나 DWM 이 없으면(Win7/8, Win10 1809 미만)
 * 아무것도 하지 않아 기본 제목표시줄이 그대로 남는다. 실행 중 앱 테마가 바뀌면(WM_SETTINGCHANGE "ImmersiveColorSet") 다시 적용.
 * dwmapi.dll 은 LoadLibrary 로 부르므로 링크 목록은 늘지 않는다. */
static bool gh_apps_light(void) {
    return plat::apps_use_light_theme();
}
static void gh_titlebar_apply(const char * why, bool force) {
    try {
        plat::native_win hw = gh_hwnd(); if (!hw) return;
        if (gApp.tb_last == -3 && !force) return;
        int want = gh_apps_light() ? 0 : 1;
        if (!force && want == gApp.tb_last) return;
        unsigned at = 0; long r = 0; int dr = plat::dwm_dark_titlebar(hw, want != 0, &at, &r);
        if (dr == 1) { if (gApp.tb_last != -3) gh_log("TITLEBAR %s: DwmSetWindowAttribute 없음 -> 기본 제목표시줄 유지", why); gApp.tb_last = -3; return; }
        if (dr == 2) { if (gApp.tb_last != -3) gh_log("TITLEBAR %s: 실패 hr=0x%08lX -> 기본 제목표시줄 유지 (apps_light=%d)", why, (unsigned long)r, 1 - want); gApp.tb_last = -3; return; }
        bool changed = (want != gApp.tb_last); gApp.tb_last = want;
        if (changed) {
            gh_log("TITLEBAR %s: apps_light=%d -> %s 제목표시줄 (attr=%u)", why, 1 - want, want ? "어두운" : "밝은", (unsigned)at);
            if (gApp.win && !(SDL_GetWindowFlags(gApp.win) & SDL_WINDOW_FULLSCREEN_DESKTOP)) plat::redraw_frame(hw);   /* 바로 다시 그리게 */
        }
    } catch (...) { }
}
static void gh_titlebar_event(const SDL_Event * e) {
    try {
        if (plat::is_theme_change_event(e)) {
            gh_titlebar_apply("settingchange", true);
        } else if (e->type == SDL_WINDOWEVENT && gApp.win && (e->window.event == SDL_WINDOWEVENT_SIZE_CHANGED || e->window.event == SDL_WINDOWEVENT_RESTORED || e->window.event == SDL_WINDOWEVENT_SHOWN)) {
            unsigned now = SDL_GetTicks(); if (now - gApp.tb_tick > 400u) { gApp.tb_tick = now; gh_titlebar_apply("window", true); }   /* 전체화면 <-> 창 전환 뒤에도 유지 */
        }
    } catch (...) { }
}

#if defined(__ANDROID__)
static bool gh_file_explorer(const char * title_u8, std::vector<std::string> & files);   /* app/folder_pick.h (#B2 파일 모드) */
static bool gh_font_explorer(const char * title_u8, std::vector<std::string> & files);   /* app/folder_pick.h (fontpick 글꼴 모드) */
#endif
static bool gh_pick_files(std::vector<std::string> & out) {   /* 시스템(ANSI) 경로로 돌려준다 */
#if defined(__ANDROID__)
    return gh_file_explorer(phr_("추가할 디스크 이미지를 고르세요 (여러 개 가능)"), out);   /* #B2: 앱 안 탐색기 파일 모드 (안드로이드는 시스템 파일 창 없음) */
#endif
    std::string t = aw::u8_to_acp(phr_("추가할 디스크 이미지를 고르세요 (여러 개 가능)"));
    std::string f1 = aw::u8_to_acp(phr_("디스크 이미지")), f2 = aw::u8_to_acp(phr_("모든 파일"));
    std::string flt = f1 + std::string(1, '\0') + "*.fdi;*.hdi;*.nhd;*.d88;*.d77;*.88d;*.98d;*.nfd;*.hdm;*.dup;*.xdf;*.dsk;*.fim;*.flp;*.img;*.ima;*.thd;*.hdd;*.hdn;*.dim;*.tfd;*.fdd;*.bin;*.zip" + std::string(1, '\0') + f2 + std::string(1, '\0') + "*.*" + std::string(2, '\0');
    std::vector<std::string> parts; if (!plat::pick_files_a(gh_hwnd(), t, flt, parts)) return false;
    if (parts.size() == 1) out.push_back(parts[0]); else { for (size_t i = 1; i < parts.size(); i++) out.push_back(aw::join(parts[0], parts[i])); }
    return !out.empty();
}
#if defined(__ANDROID__)
static bool gh_folder_explorer(const char * title_u8, std::string & out);   /* app/folder_pick.h */
static void gh_all_files_ask(void);   /* K-370 app/folder_pick.h */
#endif
static void gh_fontmk_bind(void) {   /* t865: 내 글꼴 가져오기 — 파일 고르기·저장 폴더·목록 다시 읽기 */
    ui::Env & E = gApp.ui_.env;
    E.fontmk_pick = [](std::string & out) -> bool {
#if defined(__ANDROID__)
        std::vector<std::string> fs; if (!gh_font_explorer(phr_("글꼴 파일을 고르세요 (TTF · OTF)"), fs) || fs.empty()) return false;
        out = fs[0]; return true;   /* fontpick: 앱내 탐색기(글꼴 모드). 단일 선택 — 첫 파일만 쓴다 */
#else
        std::string t = aw::u8_to_acp(phr_("글꼴 파일을 고르세요 (TTF · OTF)")); std::string f1 = aw::u8_to_acp(phr_("글꼴 파일")), f2 = aw::u8_to_acp(phr_("모든 파일"));
        std::string flt = f1 + std::string(1, '\0') + "*.ttf;*.otf;*.ttc" + std::string(1, '\0') + f2 + std::string(1, '\0') + "*.*" + std::string(2, '\0');
        std::vector<std::string> parts; if (!plat::pick_files_a(gh_hwnd(), t, flt, parts) || parts.empty()) return false;
        out = parts.size() == 1 ? parts[0] : aw::join(parts[0], parts[1]); return true;
#endif
    };
    E.fontmk_dirs = [](std::string & gd, std::string & md) -> bool {
        std::string exd = aw::dir_of(gh_res_font_path("kyuhachi_font")); if (exd.empty()) return false;
        gd = exd; md = exd + std::string(1, '\\') + "menu"; plat::make_dir(md); return true;
    };
    E.acp_u8 = [](const std::string & s) -> std::string { return aw::acp_to_u8(s); };
    E.fontmk_rescan = []() { gh_font_rebuild(); };
}
static bool gh_pick_folder(const char * title_u8, std::string & out) {
#if defined(__ANDROID__)
    return gh_folder_explorer(title_u8, out);
#else
    std::string t = aw::u8_to_acp(title_u8);
    return plat::pick_folder_a(gh_hwnd(), t, out);
#endif
}
static aw::Ctx gh_aw_ctx(void) {
    const unsigned db0_ = SDL_GetTicks(); gh_db_load_once(); const unsigned db1_ = SDL_GetTicks(); gh_nk_load_once(); const unsigned nk1_ = SDL_GetTicks();
    gh_log("T37 db load db=%ums nk=%ums", db1_ - db0_, nk1_ - db1_);
    aw::Ctx c; c.games_dir = gApp.exedir + "\\games"; c.on_dir = gh_res_on_work; c.db = &gApp.db; c.nk = gApp.nk_.loaded ? &gApp.nk_ : NULL; c.stab = g_stem.loaded ? &g_stem : NULL; c.cache = &gApp.shacache; c.migrate = g_migrate_reg_;   /* K-385 */
    { const unsigned m0_ = SDL_GetTicks(); std::vector<std::string> ml; int mv = aw::merge_dups(c, &ml); for (auto & l : ml) gh_log("%s", l.c_str()); if (mv) gh_log("중복 합침 %d건", mv); gh_log("T37 merge_dups %ums (합침%d)", SDL_GetTicks() - m0_, mv); }
    { const unsigned i0_ = SDL_GetTicks(); aw::index_registered(c); gh_log("T37 index_registered %ums", SDL_GetTicks() - i0_); }
    return c;
}
static void gh_reload_games(void) {   /* 목록을 다시 만들고 보던 작품을 id 로 되찾는다 */
    std::string keep = (gApp.cur_game >= 0 && gApp.cur_game < (int)gApp.ui_.games.size()) ? gApp.ui_.games[gApp.cur_game].id : std::string();
    const int lang_keep_ = gApp.ui_.lang;   /* #638 */
    ui::settings_save(gApp.ui_, gApp.cfgpath);
    gApp.fdfiles.clear();
    gh_ui_init_games(); ui::settings_load(gApp.ui_, gApp.cfgpath); gApp.ui_.lang = lang_keep_;   { FILE * zf_ = fopen(gApp.cfgpath.c_str(), "rb"); int ex_ = zf_ != NULL; if (zf_) fclose(zf_); int cg_ = gApp.cur_game; bool ht_ = cg_ >= 0 && cg_ < (int)ui::Ui::MAXG && gApp.ui_.has_t[cg_]; gh_log("SETDIAG %s path=%s file=%d g[scan=%d mask=%d bleed=%d glow=%d curve=%d ratio=%d] cur_game=%d has_t=%d games=%d", "after-list-reload", gApp.cfgpath.c_str(), ex_, gApp.ui_.g.scan, gApp.ui_.g.mask, gApp.ui_.g.bleed, gApp.ui_.g.glow, gApp.ui_.g.curve, gApp.ui_.g.ratio, cg_, (int)ht_, (int)gApp.ui_.games.size()); }
    for (size_t i = 0; i < gApp.ui_.games.size(); i++) if (gApp.ui_.games[i].id == keep) { gApp.cur_game = (int)i; gApp.ui_.cur = (int)i; gApp.ui_.pick = (int)i; }
    if (!keep.empty()) {   /* K-181 #14: 지운 작품의 id 를 들고 있으면 엉뚱한 판(옛 index)으로 실행되던 것 — 못 찾으면 맨 앞(안내 행)으로 */
        bool found_ = false; for (auto & gm_ : gApp.ui_.games) if (gm_.id == keep) { found_ = true; break; }
        if (!found_) { gApp.cur_game = 0; gApp.ui_.cur = 0; gApp.ui_.pick = 0; gApp.ui_.sel_entry.clear(); gh_log("RELOAD keep '%s' gone -> cur=0", keep.c_str()); }
    }
    { const int c0_ = gApp.ui_.cur; gApp.ui_.cur_to_game(); if (gApp.ui_.cur != c0_) { gApp.cur_game = gApp.ui_.cur; gh_log("RELOAD tool -> game %d", gApp.ui_.cur); } }
    if (!gApp.headless) for (size_t i = 0; i < gApp.ui_.games.size(); i++) gh_refresh_game_slots((int)i);
}
/* K-329: 목록을 처음부터 만드는 동안(수백 작품이면 몇 초) 몇 번째인지 보여 준다. 창이 뜨기 전(켤 때)에는 그리지 않는다 */
static void gh_list_progress(int done, int total) {
    static unsigned last = 0; const unsigned now = SDL_GetTicks();
    if (gApp.headless || !gApp.use_gl || !gApp.win || (done != 0 && now - last < 120u && done + 1 < total)) return;
    last = now; SDL_PumpEvents();
    static uint32_t pb[640 * 400]; ov::Canvas pc = { pb, 640, 400 }; pc.rect(0, 0, 640, 400, ov::K);
    const std::string fm_ = phr_("목록 만드는 중 %d/%d"); char h[160]; snprintf(h, sizeof h, fm_.c_str(), done + 1, total);
    ov::osd_draw(pc, std::string(h), false, 185);
    gh_publish(pb, 640, 400);
}
/* K-154: 검색 중 화면 - 몇 번째 작품인지 보여 주고 이벤트를 돌려 「멈춘 것」처럼 보이지 않게 한다 */
static void gh_search_progress(int done, int total, const std::string & name) {
    static unsigned last = 0; const unsigned now = SDL_GetTicks(); SDL_PumpEvents();
    if (gApp.headless || (done != 0 && now - last < 100u && done + 1 < total)) return;
    last = now;
    static uint32_t pb[640 * 400]; ov::Canvas pc = { pb, 640, 400 }; pc.rect(0, 0, 640, 400, ov::K);
    const std::string fm_ = phr_("검색 중 %d/%d"); char h[160]; snprintf(h, sizeof h, fm_.c_str(), done + 1, total);
    ov::osd_draw(pc, std::string(h), false, 170); ov::osd_draw(pc, name, false, 200);
    gh_publish(pb, 640, 400);
}
static aw::Summary gh_add_works(const std::vector<aw::Work> & ws, const char * what, bool user = false) {
    const unsigned aw0_ = SDL_GetTicks();
    aw::Ctx c = gh_aw_ctx(); c.user_add = user; c.on_progress = gh_search_progress; aw::Summary S; aw::run_works(c, ws, S); gApp.shacache.save();
    SDL_FlushEvents(SDL_CONTROLLERBUTTONDOWN, SDL_CONTROLLERBUTTONUP); SDL_FlushEvents(SDL_KEYDOWN, SDL_KEYUP);   /* K-154: 검색 중에 누른 버튼은 버린다 */
    if (c.unhid > 0) { gh_log("ADDWORK unhid %d (목록에서 뺐던 작품을 다시 추가)", c.unhid); g_k187_force_full = true; gh_reload_games(); }   /* 사용자가 같은 원본을 다시 추가하면 숨김을 푼다 */
    char h[200]; snprintf(h, sizeof h, "%s: 추가%d 있음%d 건너뜀%d 불가%d", what, S.added, S.exists, S.skipped, S.blocked);
    gApp.ui_.add_log.clear(); gApp.ui_.add_log.push_back(what); { char sb[200]; snprintf(sb, sizeof sb, phr_("추가%d 있음%d 건너뜀%d 불가%d"), S.added, S.exists, S.skipped, S.blocked); gApp.ui_.add_log.push_back(sb); }   /* #B4: 낱말 앞 공백을 키로 쓰면 문구표 읽기에서 잘려 글자가 붙었다 → 공백이 안쪽에 있는 한 줄 틀 */ for (auto & l : S.lines) gApp.ui_.add_log.push_back(l);
    gh_log("ADDWORK %s", h); for (auto & l : S.lines) gh_log("ADDWORK   %s", l.c_str());
    gh_log("ADDWORK sha1 cache hits=%u miss=%u", gApp.shacache.hits, gApp.shacache.miss);
    gh_log("T37 addwork %ums (후보%d 추가%d)", SDL_GetTicks() - aw0_, (int)ws.size(), S.added);
    return S;
}
/* K-409: exe\games 바로 아래의 폴더는 등록하지 않아도 그 폴더 이름으로 목록에 뜬다(0.8.2 부터 그대로). 기본 게임 폴더가 exe\games 가 된 뒤로 같은 것을 또 등록해
 * game.ini 가 든 꾸러미가 두 줄이 되고(저장 자리도 둘), 파일 이름만 바꾼 게임은 옛 등록이 남아 목록에서 사라졌다. 한 폴더에 작품이 여럿이라 갈라야 할 때와 도스, 더 깊은 폴더는 그대로 등록한다. */
static void gh_drop_direct_rows(const std::string & dir, std::vector<aw::Work> & ws) {
    const std::string gd = aw::norm_path(gApp.exedir + "\\games"); if (aw::norm_path(dir) != gd) return;
    std::map<std::string, int> n; for (auto & w : ws) if (w.zip.empty()) n[aw::norm_path(w.dir)]++;
    size_t k = 0; int drop = 0; for (size_t i = 0; i < ws.size(); i++) {
        const std::string wd = aw::norm_path(ws[i].dir); const bool direct = ws[i].zip.empty() && !ws[i].dos && n[wd] == 1 && aw::norm_path(aw::dir_of(ws[i].dir)) == gd;
        if (direct) { drop++; continue; } if (k != i) ws[k] = ws[i]; k++; }
    ws.resize(k); if (drop) gh_log("GAMEFOLDER direct rows kept as they are: %d", drop);
}
static void gh_window_now(void);   /* main_setup.h */
/* 게임 폴더: 켤 때마다 훑어 새 작품만 자동 등록 */
static int gh_scan_gamefolder(const char * why, bool force = true) {
    {   /* K-385: 판이 바뀐 뒤 처음 켤 때 한 번 등록 마이그레이션 (표시 파일이 없으면 폴더 변화가 없어도 강제 훑기) */
        const std::string migmark = gApp.exedir + "\\reg_migrated_" + KH_VER_BASE;
        if (!g_migrate_reg_ && !force && !plat::exists(migmark.c_str())) { force = true; g_migrate_reg_ = true; gh_log("K385 reg migration (first run of this version)"); }
    }
#if defined(__ANDROID__)
    if (khd::perm_gate_needed(khd::android_branch(), gh_all_files_ok(), force)) {   /* K-370: 권한 설정 화면을 열고 기다린다. 폴더 고르기는 띄우지 않으며, 앱 속 폴더로는 정해지지 않는다 (아래 kha_lib_init의 follow가 자료 폴더로 정한다) */
        gh_all_files_ask();
        gh_log("K370 opening all-files access settings (refresh gate, why=%s)", why);
        unsigned t0_ = SDL_GetTicks(); bool bg_ = false, fg_ = false;
        while (!gh_all_files_ok() && !gApp.quit) {
            SDL_Event ev; while (SDL_PollEvent(&ev)) { if (ev.type == SDL_APP_DIDENTERBACKGROUND) bg_ = true; else if (ev.type == SDL_APP_DIDENTERFOREGROUND && bg_) fg_ = true; else if (ev.type == SDL_QUIT) gApp.quit = true; }
            if (fg_) break;
            if (SDL_GetTicks() - t0_ > 300000u) break;
            SDL_Delay(100);
        }
        if (!gh_all_files_ok()) { gh_log("K370 refresh blocked: permission not granted (why=%s)", why); g_migrate_reg_ = false; return 0; }
        gh_log("K370 permission granted after ask: scan datadir games (why=%s)", why);
    }
#endif
    kha_lib_init();   /* t137 */
    if (force) { gh_db_load_once(); gh_xdb_load(); { const std::string k = gh_xdb_key(); if (g_lc.g["xdb"] != k) { g_lc.r.clear(); g_lc.g["xdb"] = k; g_lc.dirty = true; } } }   /* K-330: 손으로 부른 훑기(지정·다시 검색·갱신)는 추가 DB 부터 다시 읽는다 */
    if (gApp.ui_.gamefolder.empty()) {
#if !defined(__ANDROID__)
        /* K-353: 처음 받은 분 - exe\games 를 기본 폴더로 잡아 훑는다 (해제한 분은 gamefolder_seen.txt 가 있어 시작 훑기에서 되살리지 않는다) */
        const std::string seen_ = gApp.exedir + "\\gamefolder_seen.txt";
        if (!force && plat::exists(seen_.c_str())) return 0;
        {   const std::string def_ = gApp.exedir + "\\games"; plat::mkdir(def_.c_str());
            gApp.ui_.gamefolder = aw::acp_to_u8(def_);
            ui::settings_save(gApp.ui_, gApp.cfgpath);
            gh_log("GAMEFOLDER %s: default game folder = %s", why, gApp.ui_.gamefolder.c_str()); }
#else
        return 0;   /* 안드: kha_lib_init 이 권한을 보고 정한다 (K-353) */
#endif
    }
    std::string dir = aw::u8_to_acp(gApp.ui_.gamefolder); if (!aw::dir_exists(dir)) { gh_log("GAMEFOLDER %s: 폴더 없음 (%s)", why, dir.c_str()); if (!gApp.ui_.add_log.empty()) gApp.ui_.add_log.clear(); gApp.ui_.add_log.push_back(phr_("게임 폴더를 찾을 수 없습니다")); g_migrate_reg_ = false; return 0; }
    std::string k187_cur, k187_kpath;   /* K-187: 부팅 때 1회 목록으로 변화 감지 */
    if (!force) {
        std::vector<std::string> gf_f, gf_s; gh_list_dir(dir, gf_f, &gf_s);
        std::sort(gf_f.begin(), gf_f.end()); std::sort(gf_s.begin(), gf_s.end());
        k187_cur = aw::acp_to_u8(dir) + "\n";
        for (auto & f : gf_f) k187_cur += "F:" + aw::acp_to_u8(f) + "\n";
        for (auto & s : gf_s) k187_cur += "D:" + aw::acp_to_u8(s) + "\n";
        k187_kpath = gApp.exedir + "\\gamefolder_seen.txt";
        std::string old;
        { FILE * kf = fopen(k187_kpath.c_str(), "rb"); if (kf) { char b[4096]; size_t n; while ((n = fread(b, 1, sizeof b, kf)) > 0) old.append(b, n); fclose(kf); } }
        if (!old.empty() && old == k187_cur) { gh_log("K187 gamefolder skip (no change, top=%d+%d)", (int)gf_f.size(), (int)gf_s.size()); return 0; }
    }
    std::vector<aw::Work> ws; const unsigned cl0_ = SDL_GetTicks(); aw::collect(dir, 3, ws, true, true); gh_drop_direct_rows(dir, ws); const unsigned cl1_ = SDL_GetTicks(); if (ws.size() > 20) gh_window_now(); aw::Summary S = gh_add_works(ws, why);
    gh_log("GAMEFOLDER %s: %d 후보, 추가 %d", why, (int)ws.size(), S.added);
    gh_log("T37 gamefolder scan collect=%ums (후보%d)", cl1_ - cl0_, (int)ws.size());
    if (!force && !k187_cur.empty() && !k187_kpath.empty()) { FILE * kf = fopen(k187_kpath.c_str(), "wb"); if (kf) { fwrite(k187_cur.data(), 1, k187_cur.size(), kf); fclose(kf); } }   /* K-187: 훑기 끝난 뒤 키 갱신 */
    S.added += kha_scan_extra(why);   /* t137: 등록 폴더 */
    if (g_migrate_reg_) { const std::string migmark = gApp.exedir + "\\reg_migrated_" + KH_VER_BASE; FILE * mf = fopen(migmark.c_str(), "wb"); if (mf) { fputs(KH_VERSION, mf); fclose(mf); } }   /* K-385: 마이그레이션 완료 표시 */
    g_migrate_reg_ = false;   /* K-385: 이번 훑기의 마이그레이션 끝 */
    if (S.added > 0) { g_k187_force_full = true; gh_reload_games(); } return S.added;   /* K-187: 추가분 반영은 전수로 */
}
/* K-187: 「목록 갱신」 — 게임 폴더 재검색 + 목록 전수 재구성. 진행 N/M 표시, 끝나면 바뀐 수 안내. */
static int gh_k187_refresh_all(const char * why) {
    g_k187_force_full = true;
    g_migrate_reg_ = true;   /* K-385: 목록 갱신 때도 마이그레이션 */
    const unsigned r0_ = SDL_GetTicks();
    gh_db_load_once(); gh_xdb_load();   /* K-326: 추가 DB 폴더를 다시 읽는다. 바뀌었으면 목록 캐시의 옛 줄을 버린다 */
    { const std::string k = gh_xdb_key(); if (g_lc.g["xdb"] != k) { g_lc.r.clear(); g_lc.g["xdb"] = k; g_lc.dirty = true; } }
    int added = gh_scan_gamefolder(why, true);
    gh_reload_games();   /* 전수 (위에서 강제) */
    int n = 0; for (auto & g : gApp.ui_.games) if (!g.istool && !g.id.empty()) n++;
    char b[200]; snprintf(b, sizeof b, phr_("목록 갱신: 전체 %d작품 · 새로 %d"), n, added);
    gApp.ui_.add_log.clear(); gApp.ui_.add_log.push_back(why); gApp.ui_.add_log.push_back(b);
    snprintf(b, sizeof b, phr_("추가 DB: 파일 %d개 · %d작품"), prof::xdb().files - prof::xdb().bi_files, prof::xdb().games - prof::xdb().bi_games); gApp.ui_.add_log.push_back(b);   /* K-326 · K-347: 앱에 든 것은 빼고 센다 */
    if (prof::xdb().bad) { snprintf(b, sizeof b, phr_("읽지 못한 추가 DB: %d개"), prof::xdb().bad); gApp.ui_.add_log.push_back(b); }
    gh_log("K187 refresh-all %ums: games=%d added=%d", SDL_GetTicks() - r0_, n, added);
    return added;
}
/* K-375: 편집기 저장 표시가 있으면 지우고 곧바로 목록 갱신 (열쇠 비교 없음 — 저장 뒤 재는 열쇠는 이미 새 값이라 늘 같았다). 표시가 없으면 아무것도 안 한다. 게임이 도는 중에는 메뉴 루프 밖이라 불리지 않는다 */
static void gh_dbedit_poll(void) {
    std::string p = gApp.exedir + "\\dbedit_saved.flag";
    if (!plat::exists(p.c_str())) return;
    plat::remove_file(p.c_str());
    gh_log("K375 dbedit saved flag: refresh list");
    gh_k187_refresh_all(phr_("목록 갱신"));
}
/* K-330: 폴더 고르기의 실제 일 - 넣는 폴더의 추가 DB·_sha1.tsv 를 등록 전에 읽고(적어 둠) 등록한다. 시험 명령 addfolder: 도 같은 길 */
/* K-330: 이미지 파일 고르기의 실제 일(시험 명령 addfiles: 도 같은 길) - 고른 파일이 든 폴더의 추가 DB 를 등록 전에 읽는다 */
static aw::Summary gh_add_files_do(const std::vector<std::string> & fs) {
    if (!fs.empty()) { gh_xdb_remember(aw::dir_of(fs[0])); gh_db_load_once(); gh_xdb_load(); { const std::string k = gh_xdb_key(); if (g_lc.g["xdb"] != k) { g_lc.r.clear(); g_lc.g["xdb"] = k; g_lc.dirty = true; } } }
    std::vector<aw::Work> ws; aw::from_files(fs, ws); return gh_add_works(ws, phr_("파일 추가"), true);
}
static aw::Summary gh_add_folder_do(const std::string & d) {
    kha_lib_add(d); gh_xdb_remember(d); gh_db_load_once(); gh_xdb_load();
    { const std::string k = gh_xdb_key(); if (g_lc.g["xdb"] != k) { g_lc.r.clear(); g_lc.g["xdb"] = k; g_lc.dirty = true; } }
    std::vector<aw::Work> ws; aw::collect(d, 3, ws, true, true); return gh_add_works(ws, phr_("폴더 추가"), true);
}
/* K-187: 「이 게임 갱신」 — 기록된 srcdir를 다시 모아 등록한다(이름이 바뀌었어도 같은 폴더면 따라감). 성공하면 목록을 전수(해당 1작품만 MISS)로. */
static int gh_k187_refresh_one(const std::string & id) {
    if (id.empty() || (id.size() > 7 && id.compare(0, 7, "direct-") == 0)) return 0;
    prof::Ini gi; if (!prof::ini_load(gApp.exedir + "\\games\\" + id + "\\game.ini", gi) || !gi.count("game")) return 0;
    std::string sd; { auto it = gi["game"].find("srcdir"); if (it != gi["game"].end()) sd = it->second; }
    if (sd.empty()) return 0;
    std::vector<aw::Work> ws;
    if (aw::dir_exists(aw::sys_from_ini(sd))) aw::collect(aw::sys_from_ini(sd), 3, ws, true, true);
    else { std::vector<std::string> v; v.push_back(aw::sys_from_ini(sd)); aw::from_files(v, ws); }
    if (ws.empty()) return 0;
    aw::Summary S = gh_add_works(ws, phr_("이 게임 갱신"), true);
    if (S.added > 0 || S.exists > 0) { g_k187_dirty_.insert(id); g_k187_force_full = false; gh_reload_games(); return 1; }
    return 0;
}
/* K-187: 실행 직전 확인. 0 = 그대로 실행 · 1 = 파일 없음·바뀜(실행 금지, 호출자가 대화창) · -1 = 모름(기존 경로).
 * 바뀐 것이 있고 실행할 파일이 다 있으면 그 작품만 조용히 갱신하고 한 줄 안내 뒤 실행.
 * 바뀐 것이 없고 실행할 파일이 없거나 이름이 바뀌었으면 실행하지 않고 대화창([이 게임 갱신]·[전체 목록 갱신]·[취소]). */
static int gh_k187_preexec(const std::string & id);
static void gh_tidy_do(int arg, int slot);   /* 정의는 아래 app/tidy_host.h */
static bool gh_k187_start_gate(ui::Ui & U, const std::string & id) {
    if (id.empty()) return true;
    int pv_ = gh_k187_preexec(id);
    if (pv_ == 1) { ui::Act na_; U.open_tidy_for(na_, id); U.tidy_msg = phr_("파일이 바뀌었습니다 - △ 메뉴: 이 게임 갱신 / 전체 목록 갱신"); gh_tidy_do(0, 0); return false; }   /* 실행하지 않고 창을 띄운다 */
    return true;
}
static int gh_k187_preexec(const std::string & id) {
    if (id.empty()) return 0;
    if (id.size() > 7 && id.compare(0, 7, "direct-") == 0) return 0;   /* K-184 #9: 미등록 직접 부팅 — 기존 실시간 프로필 경로 */
    int gi = -1; for (size_t i = 0; i < gApp.ui_.games.size(); i++) if (gApp.ui_.games[i].id == id) { gi = (int)i; break; }
    if (gi < 0) return -1;
    if (gApp.ui_.games[(size_t)gi].istool) return 0;   /* 도구 행(합성 항목): 건너뜀 */
    std::string gdir_s = gApp.exedir + "\\games\\" + id;
    std::string lc_gi = gdir_s + "\\game.ini";
    prof::Ini gini; bool hg = prof::ini_load(lc_gi, gini);
    std::string idir_s = gdir_s, sdir_s;
    if (hg && gini.count("game")) { auto & Gk = gini["game"];
        auto iti = Gk.find("imgdir"); if (iti != Gk.end() && !iti->second.empty()) { std::string r = aw::sys_from_ini(iti->second); idir_s = (r.size() > 1 && (r[1] == ':' || r[0] == '/')) ? r : gApp.exedir + "\\" + r; }
        auto sti = Gk.find("srcdir"); if (sti != Gk.end() && !sti->second.empty()) sdir_s = aw::sys_from_ini(sti->second); }
    std::string key = aw::ListCache::fkey(lc_gi) + "\n" + aw::ListCache::fkey(gdir_s + "\\user.ini") + "\n" + aw::ListCache::dirkey(gdir_s) + "\n" + aw::ListCache::dirkey(idir_s) + "\n" + (sdir_s.empty() ? "missing:" : (sdir_s == idir_s || sdir_s == gdir_s ? "same:" : aw::ListCache::dirkey(sdir_s)));
    auto rit = g_lc.r.find(id);
    bool same = rit != g_lc.r.end();
    if (same) { auto kit = rit->second.s.find("key"); same = kit != rit->second.s.end() && kit->second == key; }
    if (same) return 0;
    const unsigned r0_ = SDL_GetTicks();
    g_k187_dirty_.insert(id);
    gh_reload_games();
    gh_log("K187 preexec %s changed, reloaded %ums", id.c_str(), SDL_GetTicks() - r0_);
    if (!gh_disk_guard(id)) return 1;   /* 실행할 파일이 없음·바뀜 — guard가 사유를 note에 남김 */
    if (!gApp.note_until || gApp.note.empty()) { gApp.note = phr_("바뀐 파일을 반영했습니다"); gApp.note_until = SDL_GetTicks() + 4000u; }
    return 0;
}
/* K-184 #9: 프론트엔드 실행 요청(raw) → 등록 게임 매칭(기존 --gamefile 3순위와 같은 규칙).
 * pl = 소문자·'/' 구분 경로, stem = 파일 줄기, par = 부모 폴더명. out_mp = 통과 번호(1 id·2 디스크·3 폴더). */
static int g_k338_prof_ = 0;   /* K-338: 맞대느라 프로필을 읽은 등록 수(로그용) */
static std::vector<std::string> gh_path_forms(const std::string & p) {   /* K-413: one path in the spellings it can have here (\\ or /, UTF-8 or the system code page), lower case */
    std::vector<std::string> v; const std::string f[3] = { p, aw::acp_to_u8(p), aw::u8_to_acp(p) };
    for (const std::string & x : f) { std::string t = x; for (auto & c : t) { if (c == '\\') c = '/'; else if (c >= 'A' && c <= 'Z') c = (char)(c + 32); } bool have = false; for (auto & o : v) if (o == t) have = true; if (!have && !t.empty()) v.push_back(t); }
    return v;
}
static bool gh_same_form(const std::vector<std::string> & a, const std::vector<std::string> & b) { for (auto & x : a) for (auto & y : b) if (x == y) return true; return false; }
static bool gh_same_head(const std::string & a, const std::string & b) {   /* the first 4 MB are the same (sizes are compared by the caller) */
    FILE * fa = fopen(a.c_str(), "rb"), * fb = fopen(b.c_str(), "rb"); bool same = fa && fb; std::vector<char> x(1u << 16), y(1u << 16);
    for (int n = 0; same && n < 64; n++) { const size_t ra = fread(&x[0], 1, x.size(), fa), rb = fread(&y[0], 1, y.size(), fb); if (ra != rb || memcmp(&x[0], &y[0], ra) != 0) same = false; if (ra < x.size()) break; }
    if (fa) fclose(fa); if (fb) fclose(fb); return same;
}
/* K-413: the registered game this image belongs to. 1 = the same path (or the same folder and name with another ending, .hdi / .cue), 2 = same name and same parent folder name, 3 = same name; 2 and 3 only when the contents are the same, or for 2 when the registered file is gone (moved drive) */
static std::string gh_fe_match_image(const std::string & rp, uint64_t rsize, const std::string & stem, int & out_mp) {
    auto dir_of = [](const std::string & p) { const size_t q = p.find_last_of("\\/"); return q == std::string::npos ? std::string() : p.substr(0, q); };
    auto base_ = [](const std::string & p) { const size_t q = p.find_last_of("\\/"); return q == std::string::npos ? p : p.substr(q + 1); };
    auto stem_ = [&](const std::string & p) { const std::string b = base_(p); const size_t q = b.find_last_of('.'); return q == std::string::npos ? b : b.substr(0, q); };
    const auto Pf = gh_path_forms(rp), Pd = gh_path_forms(dir_of(rp)), Pb = gh_path_forms(base_(rp)), Ps = gh_path_forms(stem_(rp)), Pp = gh_path_forms(base_(dir_of(rp)));
    std::string best; int bmp = 9;
    for (size_t gi = 0; gi < gApp.ui_.games.size() && bmp > 1; gi++) {
        const ui::UiGame & g = gApp.ui_.games[gi]; if (g.id.empty() || g.src == "direct") continue;
        std::vector<std::string> cand; std::string base = g.imgdir.empty() ? g.dir : g.imgdir; bool listed = false, maybe = true;
        { auto ff = gApp.fdfiles.find(g.id); if (ff != gApp.fdfiles.end()) cand = ff->second; }
        { prof::Ini gi_; if (prof::ini_load(gApp.exedir + "\\games\\" + g.id + "\\game.ini", gi_) && gi_.count("game") && gi_["game"].count("files")) {   /* the profile is read only when the list of files has this name (many games: seconds) */
            listed = true; maybe = false; const std::string fl = gi_["game"]["files"];
            for (size_t b = 0;;) { const size_t e = fl.find_first_of("|,", b); const std::string t = aw::sys_from_ini(fl.substr(b, e == std::string::npos ? std::string::npos : e - b)); if (!t.empty()) { cand.push_back(t); if (gh_same_form(gh_path_forms(stem_(t)), Ps)) maybe = true; } if (e == std::string::npos) break; b = e + 1; } } }
        for (auto & c : cand) if (gh_same_form(gh_path_forms(stem_(c)), Ps)) maybe = true;
        if (!maybe) continue;
        g_k338_prof_++; { decltype(gApp.prof_) pq; if (gh_profile(g.id, pq, true)) { if (!pq.imgdir.empty()) base = pq.imgdir; for (int di = 0; di < 4; di++) if (pq.disk[di] && pq.disk[di][0]) cand.push_back(std::string(pq.disk[di])); } }
        if (!listed) { std::vector<std::string> fl; aw::list_dir(base, fl, NULL); for (auto & f : fl) if (aw::img_ext(f)) cand.push_back(f); }   /* no list: every image of its folder is this game */
        for (auto & c0 : cand) {
            const std::string c = (c0.size() > 1 && (c0[1] == ':' || c0[0] == '/' || c0[0] == '\\')) ? c0 : aw::join(base, c0);
            if (!gh_same_form(gh_path_forms(stem_(c)), Ps)) continue;
            if (gh_same_form(gh_path_forms(c), Pf) || gh_same_form(gh_path_forms(dir_of(c)), Pd)) { best = g.id; bmp = 1; break; }
            if (bmp <= 2 || !gh_same_form(gh_path_forms(base_(c)), Pb)) continue;
            uint64_t cs = 0, cm = 0; const bool there = aw::file_stat(c, cs, cm), par = gh_same_form(gh_path_forms(base_(dir_of(c))), Pp);
            if (there ? (cs == rsize && gh_same_head(c, rp)) : par) { const int m = par ? 2 : 3; if (m < bmp) { best = g.id; bmp = m; } } } }
    (void)stem; if (!best.empty()) out_mp = bmp;
    return best;
}
static bool gh_fe_matchreg(const std::string & raw, const std::string & pl, const std::string & stem, const std::string & par, std::string & out_id, int & out_mp) {
    out_id.clear(); out_mp = 0; if (gApp.ui_.games.empty()) return false;
    auto lc = [](std::string t) { for (size_t i = 0; i < t.size(); i++) t[i] = (char)tolower((unsigned char)t[i]); return t; };
    auto generic = [](const std::string & n) { static const char * const G[] = { "disk", "disks", "game", "games", "hdd", "hd", "fd", "fdd", "floppy", "roms", "rom", "pc98", "pc-98", "pc88", "pc-88", "dos", "win98", "x68000", "x68k", "fmtowns", "towns", "saves", "data", "image", "images" }; for (const char * x : G) if (n == x) return true; return false; };
    /* K-413: a disk image that can be opened is looked up by its path, then by name + contents. Its folder and its name alone say nothing: people keep many games in one folder, or a "disk1" in every folder.
     * When nothing fits, the pressed file itself is started. The older, looser rounds below stay for what cannot be started by itself: a folder, .m3u, an archive, a path that does not open here */
    { std::string rp = raw; uint64_t rs = 0, rm = 0; bool open_ = aw::file_stat(rp, rs, rm); if (!open_) { rp = aw::u8_to_acp(raw); open_ = aw::file_stat(rp, rs, rm); }
      if (open_ && aw::img_ext(raw)) { out_id = gh_fe_match_image(rp, rs, stem, out_mp); return !out_id.empty(); } }
    const bool by_dir = !aw::is_zip(pl);
    for (size_t gi = 0; gi < gApp.ui_.games.size() && out_id.empty(); gi++) {
        const ui::UiGame & g = gApp.ui_.games[gi]; if (g.id.empty() || g.src == "direct") continue;   /* K-413: a file started directly before in this run is not a registered game: every other file of its folder was taken for it */
        std::string t = lc(g.id);
        if (t == stem || (by_dir && !par.empty() && !generic(par) && t == par)) { out_id = g.id; out_mp = 1; } }
    for (size_t gi = 0; gi < gApp.ui_.games.size() && out_id.empty(); gi++) {
        const ui::UiGame & g = gApp.ui_.games[gi]; if (g.id.empty() || g.src == "direct") continue;   /* K-413: a file started directly before in this run is not a registered game: every other file of its folder was taken for it */
        std::vector<std::string> cand;
        { auto ff = gApp.fdfiles.find(g.id); if (ff != gApp.fdfiles.end()) cand = ff->second; }
        bool kh_maybe = true;   /* K-338: 등록마다 프로필을 다 읽지 않는다(토르 264개에 8.6초~19초). game.ini 글에 files= 줄이 있고 거기에 이 파일 이름이 없으면 그 등록은 건너뜀 — 목록에 없는 파일이면 한 건도 안 읽음 */
        { std::string kh_gi = gApp.exedir + "\\games\\" + g.id + "\\game.ini"; if (FILE * kh_f = fopen(kh_gi.c_str(), "rb")) { std::string kh_tx; char kh_b[4096]; size_t kh_n; while ((kh_n = fread(kh_b, 1, sizeof kh_b, kh_f)) > 0) kh_tx.append(kh_b, kh_n); fclose(kh_f);
            kh_tx = lc(kh_tx); if (kh_tx.find("\nfiles=") != std::string::npos && !stem.empty()) kh_maybe = kh_tx.find(stem) != std::string::npos || kh_tx.find(lc(aw::acp_to_u8(stem))) != std::string::npos || kh_tx.find(lc(aw::u8_to_acp(stem))) != std::string::npos; } }
        if (kh_maybe) { g_k338_prof_++; decltype(gApp.prof_) pq; if (gh_profile(g.id, pq, true)) for (int di = 0; di < 4; di++) if (pq.disk[di] && pq.disk[di][0]) cand.push_back(std::string(pq.disk[di])); }
        for (size_t fi = 0; fi < cand.size(); fi++) {
            std::string f = cand[fi]; size_t fs = f.find_last_of("\\/");
            std::string fb = (fs == std::string::npos) ? f : f.substr(fs + 1); size_t fd = fb.find_last_of('.');
            std::string dn = lc((fd == std::string::npos) ? fb : fb.substr(0, fd));
            std::string fl = lc(f); for (size_t i = 0; i < fl.size(); i++) if (fl[i] == '\\') fl[i] = '/';
            if (dn == stem || fl == pl) { out_id = g.id; out_mp = 2; break; } } }
    for (size_t gi = 0; gi < gApp.ui_.games.size() && out_id.empty(); gi++) {
        const ui::UiGame & g = gApp.ui_.games[gi]; if (g.id.empty() || g.src == "direct") continue;   /* K-413: a file started directly before in this run is not a registered game: every other file of its folder was taken for it */
        size_t ds = g.dir.find_last_of("\\/"); std::string db = lc((ds == std::string::npos) ? g.dir : g.dir.substr(ds + 1));
        if (!db.empty() && !generic(db) && (db == stem || (by_dir && !par.empty() && db == par))) { out_id = g.id; out_mp = 3; } }
    return !out_id.empty();
}
/* K-184 #9: 실행 요청 한 줄(raw: 등록 id·이미지 파일·폴더·인텐트 extra 문자열) 판정.
 * 반환 1 = 등록 id(out=id) · 2 = 직접 부팅 파일(out=경로) · 3 = 폴더(out=경로) · 0 = 실패.
 * entry는 전역 g_entry_req(--entry·인텐트 extra entry=)를 그대로 쓴다. */
static int gh_fe_resolve(const std::string & raw, std::string & out) {
    out.clear(); if (raw.empty()) return 0;
    std::string t = raw; while (!t.empty() && (t.back() == ' ' || t.back() == '\t' || t.back() == '\r' || t.back() == '\n' || t.back() == '"')) t.pop_back();
    size_t a = 0; while (a < t.size() && (t[a] == ' ' || t[a] == '\t' || t[a] == '"')) a++; t = t.substr(a);
    if (t.empty()) return 0;
    for (size_t i = 0; i < t.size(); i++) if (t[i] == '\\') t[i] = '/';
    for (auto & g : gApp.ui_.games) if (!g.id.empty() && g.id == t) { out = g.id; return 1; }
    { std::string tl = t; for (auto & c : tl) c = (char)tolower((unsigned char)c);
      for (auto & g : gApp.ui_.games) if (!g.id.empty()) { std::string gi = g.id; for (auto & c : gi) c = (char)tolower((unsigned char)c); if (gi == tl) { out = g.id; return 1; } } }
    std::string pl = t; for (size_t i = 0; i < pl.size(); i++) pl[i] = (char)tolower((unsigned char)pl[i]);
    size_t sl = t.find_last_of('/');
    std::string bn = (sl == std::string::npos) ? t : t.substr(sl + 1);
    size_t dd = bn.find_last_of('.');
    std::string stem = (dd == std::string::npos) ? bn : bn.substr(0, dd);
    for (size_t i = 0; i < stem.size(); i++) stem[i] = (char)tolower((unsigned char)stem[i]);
    std::string par;
    if (sl != std::string::npos && sl > 0) {
        size_t s2 = t.find_last_of('/', sl - 1);
        par = t.substr(s2 == std::string::npos ? 0 : s2 + 1, sl - (s2 == std::string::npos ? 0 : s2 + 1));
        for (size_t i = 0; i < par.size(); i++) par[i] = (char)tolower((unsigned char)par[i]); }
    { std::string hit; int mp = 0; if (gh_fe_matchreg(t, pl, stem, par, hit, mp)) { out = hit; return 1; } }
    uint64_t sz = 0, mt = 0;
    if ((aw::file_stat(t, sz, mt) || aw::file_stat(aw::u8_to_acp(t), sz, mt)) && aw::img_ext(bn)) { out = t; return 2; }
    if (aw::dir_exists(t) || aw::dir_exists(aw::u8_to_acp(t))) { out = t; return 3; }
    return 0;
}
/* K-184 #9: 미등록 단일 파일 직접 부팅용 임시 목록 항목. 세이브·슬롯 폴더 이름(savedir\<id>)이
 * 실행마다 같게(파일 줄기+부모 폴더 해시) 정한다. 목록에 저장되지 않아 다음 실행 목록에는 없다. */
static std::string gh_direct_entry(const std::string & path) {
    std::string p = path; for (size_t i = 0; i < p.size(); i++) if (p[i] == '\\') p[i] = '/';
    bool isdir = aw::dir_exists(p) || aw::dir_exists(path);
    if (isdir) { size_t e = p.size(); while (e > 0 && p[e - 1] == '/') e--; p.resize(e); }   /* 폴더 직접 부팅: 폴더 자체가 작품 자리 */
    size_t sl = p.find_last_of('/'); std::string par = (sl == std::string::npos) ? "" : p.substr(0, sl);
    std::string bn = (sl == std::string::npos) ? p : p.substr(sl + 1);
    if (isdir) { par = p; }   /* 폴더 자체를 imgdir로 */
    size_t dd = bn.find_last_of('.'); std::string stem = (dd == std::string::npos) ? bn : bn.substr(0, dd);
    std::string sg; for (char c : stem) { if (isalnum((unsigned char)c)) sg += (char)tolower((unsigned char)c); else if (!sg.empty() && sg.back() != '-') sg += '-'; }
    while (!sg.empty() && sg.back() == '-') sg.pop_back(); if (sg.empty()) sg = "game"; if (sg.size() > 24) sg.resize(24);
    char hb[16]; snprintf(hb, sizeof hb, "%06llx", (unsigned long long)(aw::fnv(par) & 0xffffffull));
    std::string did = "direct-" + sg + "-" + hb; const std::string old_ = did;
    if (!isdir) { std::string sl_ = stem; for (auto & c : sl_) if (c >= 'A' && c <= 'Z') c = (char)(c + 32);   /* K-411: when the name was changed to make the id, two files of one folder could get the same id and save over each other: add a mark of the whole file name */
        if (sl_ != sg) { snprintf(hb, sizeof hb, "%06llx", (unsigned long long)(aw::fnv(bn) & 0xffffffull)); did += std::string("-") + hb; }
        gh_old_place(did, old_, bn); gh_old_hidden_note(gApp.savedir, did); }
    for (auto & g : gApp.ui_.games) if (g.id == did) return did;
    ui::UiGame tg; tg.id = did; tg.title = stem; tg.dir = par; tg.imgdir = par; tg.src = "direct";
    gApp.ui_.games.push_back(tg); if (!isdir) gApp.fdfiles[did] = std::vector<std::string>(1, bn);
    gh_log("FEDIRECT entry id='%s' title='%s' dir='%s'", did.c_str(), stem.c_str(), par.c_str());
    return did;
}
static std::string gh_direct_path(const std::string & id) {   /* K-413: the file (or folder) of an entry made by gh_direct_entry */
    for (auto & g : gApp.ui_.games) if (g.id == id && g.src == "direct") { auto f = gApp.fdfiles.find(id); std::string p = g.imgdir; if (f != gApp.fdfiles.end() && !f->second.empty()) p += "/" + f->second[0]; return p; }
    return std::string();
}
/* K-184 #9: 실행 중 전환 요청 파일. 안드=내부 저장소(자바 next_args와 같은 자리), 윈도=exedir. */
#ifdef __ANDROID__
extern "C" const char * SDL_AndroidGetInternalStoragePath(void);
#endif
static std::string gh_fe_pending_path(void) {
#ifdef __ANDROID__
    const char * ip = SDL_AndroidGetInternalStoragePath(); if (!ip || !*ip) return std::string();
    return std::string(ip) + "/fe_switch.txt";
#else
    if (gApp.exedir.empty()) return std::string();
    return gApp.exedir + "\\fe_switch.txt";
#endif
}
#if defined(__ANDROID__)
static const char * fpt(int i);
static void gh_android_savedir(void);
#endif
/* K-156: 음원 파일 가져오기 - 고른 폴더(3단까지)에서 사운드폰트·MT-32/CM-32L ROM·리듬 wav 를 찾아 앱 폴더의 제자리에 복사한다.
 * 안드 15 에서 Android/data 를 직접 건드리기 어려워서. ROM 은 크기와 이름으로 알아본다. */
static bool gh_copy_file_k156(const std::string & from, const std::string & to) {
    FILE * in = fopen(from.c_str(), "rb"); if (!in) return false;
    const std::string tmp = to + ".tmp"; FILE * o = fopen(tmp.c_str(), "wb"); if (!o) { fclose(in); return false; }
    std::vector<uint8_t> b(1 << 20); size_t n; bool ok = true;
    while ((n = fread(&b[0], 1, b.size(), in)) > 0) { if (fwrite(&b[0], 1, n, o) != n) { ok = false; break; } SDL_PumpEvents(); }
    if (ferror(in)) ok = false; fclose(in); if (fclose(o) != 0) ok = false;
    if (ok) ok = plat::replace_file(tmp, to);   /* K-400: 고르신 음원도 한 번에 덮는다 */
    if (!ok) plat::remove_file(tmp.c_str());
    return ok;
}
#ifdef KH_USE_MT32
extern "C" int kh_mt32_identify(const char *path, char *ctrl, char *pcm, int n);
#endif
/* K-160: ROM 네 자리(MT-32 컨트롤·PCM, CM-32L 컨트롤·PCM)마다 가장 좋은 것 하나. 반쪽 ROM(_a _b _l _h)은 쓰지 않는다. */
struct K160Rom { std::string src; int rank; };
static int gh_rom_slot_k160(const std::string & path, int & rank) {
#ifdef KH_USE_MT32
    uint64_t sz = 0, mt = 0; if (!aw::file_stat(path, sz, mt) || sz < 32768 || sz > 1048576) return -1;
    char c[64], p[64]; if (!kh_mt32_identify(path.c_str(), c, p, 64)) return -1;
    const bool is_ctrl = c[0] != 0; const std::string id = is_ctrl ? c : p; if (id.empty()) return -1;
    if (id.size() > 2 && id[id.size() - 2] == '_' && std::string("ablh").find(id[id.size() - 1]) != std::string::npos) return -1;
    const bool cm = id.find("cm32") != std::string::npos;
    if (!is_ctrl) { rank = 1; return cm ? 3 : 1; }
    static const char * const order[] = { "1_07", "1_06", "1_05", "1_04", "bluer", "2_07", "2_06", "2_04", "2_03" };
    rank = 1;
    if (cm) { if (id.find("1_02") != std::string::npos) rank = 3; else if (id.find("cm32ln") == std::string::npos) rank = 2; return 2; }
    for (int k = 0; k < 9; k++) if (id.find(order[k]) != std::string::npos) { rank = 20 - k; break; }
    return 0;
#else
    (void)path; (void)rank; return -1;
#endif
}
static const char * const k160_sub[4] = { "mt32/MT32_CONTROL.ROM", "mt32/MT32_PCM.ROM", "cm32l/CM32L_CONTROL.ROM", "cm32l/CM32L_PCM.ROM" };   /* K-171b: 안드·시험(join 구분자). 윈도는 아래 w 그대로 */
static const char * const k160_sub_w[4] = { "mt32\\MT32_CONTROL.ROM", "mt32\\MT32_PCM.ROM", "cm32l\\CM32L_CONTROL.ROM", "cm32l\\CM32L_PCM.ROM" };
static void gh_import_sounds(const std::string & sfbase, const std::string & rhybase, int (&cnt)[5], const std::string & dir, int depth, K160Rom (&rom)[4]) {
    std::vector<std::string> files, subs; gh_list_dir(dir, files, &subs);
    for (auto & f : files) {
        const std::string src = aw::join(dir, f), l = aw::lower(f); const std::string ext = l.size() > 4 ? l.substr(l.size() - 4) : std::string();
        std::string dst; int kind = -1;
        if (ext == ".sf2" || ext == ".sf3") { dst = khd::ujoin(sfbase, f); kind = 0; }   /* K-171b: 안드·시험 = root 하위 */
        else if (ext == ".wav" && l.compare(0, 5, "2608_") == 0) { dst = khd::ujoin(rhybase, l); kind = 3; }   /* K-171b: root\rhythm (res 아님) */
        else if (ext == ".rom" || ext == ".bin") {
            SDL_PumpEvents(); int rank = 0; const int slot = gh_rom_slot_k160(src, rank);
            if (slot >= 0 && rank > rom[slot].rank) { rom[slot].src = src; rom[slot].rank = rank; }
            continue;
        } else continue;
        if (aw::lower(aw::norm_path(src)) == aw::lower(aw::norm_path(dst))) continue;
        gh_search_progress(0, 1, f);
        const bool ok = gh_copy_file_k156(src, dst); gh_log("SNDIMPORT %s -> %s ok=%d", f.c_str(), dst.c_str(), ok ? 1 : 0); cnt[ok ? kind : 4]++;
    }
    if (depth > 0) for (auto & d : subs) if (!d.empty() && d[0] != '.') gh_import_sounds(sfbase, rhybase, cnt, aw::join(dir, d), depth - 1, rom);
}
static void gh_import_roms_k160(const std::string & rombase, bool ku, int (&cnt)[5], K160Rom (&rom)[4]) {
    for (int s = 0; s < 4; s++) {
        if (rom[s].src.empty()) continue;
        const std::string dst = ku ? khd::ujoin(rombase, k160_sub[s]) : rombase + "\\" + k160_sub_w[s];   /* K-171b: 윈도 제품은 오늘과 같은 바이트 */
        int have = 0; if (gh_rom_slot_k160(dst, have) == s && have > rom[s].rank) continue;   /* 이미 더 좋은 판이 있으면 둔다 */
        if (aw::lower(aw::norm_path(rom[s].src)) == aw::lower(aw::norm_path(dst))) continue;
        gh_search_progress(0, 1, aw::base_of(rom[s].src));
        const bool ok = gh_copy_file_k156(rom[s].src, dst); gh_log("SNDIMPORT %s -> %s ok=%d", rom[s].src.c_str(), dst.c_str(), ok ? 1 : 0); cnt[ok ? (s < 2 ? 1 : 2) : 4]++;
    }
}
static void gh_import_sounds_pick(void) {
    std::string d; const char * td_ = getenv("KH_SNDIMPORT_DIR"); if (td_ && *td_) d = td_; /* 시험용: 폴더 고르기 건너뜀 */ else if (!gh_pick_folder(phr_("음원 파일이 든 폴더를 고르세요"), d)) return;
    const bool ku = khd::user_writable();   /* K-171b-fix: 권한 없으면 앱 폴더로(외부 root에 쓰다 실패하지 않게) */
    const std::string root = ku ? khd::root_for(gApp.exedir) : gApp.exedir;
    const std::string sfbase = ku ? khd::user_sub(gApp.exedir, "soundfonts") : khd::app_sub(gApp.exedir, "soundfonts");
    const std::string rhybase = ku ? khd::user_sub(gApp.exedir, "rhythm") : khd::app_sub(gApp.exedir, "rhythm");
    const std::string rombase = ku ? khd::user_sub(gApp.exedir, "midi_roms") : khd::app_sub(gApp.exedir, "midi_roms");
    if (ku) {
        for (int qi = 0; qi < 5; qi++) { static const char * const ss[5] = { "soundfonts", "midi_roms", "midi_roms/mt32", "midi_roms/cm32l", "rhythm" }; plat::mkdir(khd::ujoin(root, ss[qi])); }
    } else {
        for (const char * s : { "\\soundfonts", "\\midi_roms", "\\midi_roms\\mt32", "\\midi_roms\\cm32l", "\\res", "\\res\\rhythm" }) plat::mkdir(root + s);
    }
    int cnt[5] = { 0, 0, 0, 0, 0 }; K160Rom rom[4] = { { std::string(), 0 }, { std::string(), 0 }, { std::string(), 0 }, { std::string(), 0 } };
    gh_import_sounds(sfbase, rhybase, cnt, d, 3, rom); gh_import_roms_k160(rombase, ku, cnt, rom);
    SDL_FlushEvents(SDL_CONTROLLERBUTTONDOWN, SDL_CONTROLLERBUTTONUP); SDL_FlushEvents(SDL_KEYDOWN, SDL_KEYUP);
    ui::Ui & U = gApp.ui_; U.add_log.clear(); U.add_log.push_back(phr_("음원 파일 가져오기"));
    char b[200]; const std::string f1 = phr_("SoundFont %d"), f2 = phr_("MT-32 ROM %d"), f3 = phr_("CM-32L ROM %d"), f4 = phr_("리듬 wav %d");
    snprintf(b, sizeof b, f1.c_str(), cnt[0]); U.add_log.push_back(b); snprintf(b, sizeof b, f2.c_str(), cnt[1]); U.add_log.push_back(b);
    snprintf(b, sizeof b, f3.c_str(), cnt[2]); U.add_log.push_back(b); snprintf(b, sizeof b, f4.c_str(), cnt[3]); U.add_log.push_back(b);
    if (cnt[4]) { const std::string f5 = phr_("복사 실패 %d"); snprintf(b, sizeof b, f5.c_str(), cnt[4]); U.add_log.push_back(b); }
    if (!cnt[0] && !cnt[1] && !cnt[2] && !cnt[3] && !cnt[4]) U.add_log.push_back((!rom[0].src.empty() || !rom[2].src.empty() || !rom[1].src.empty() || !rom[3].src.empty()) ? phr_("이미 같거나 더 좋은 ROM 이 있습니다.") : phr_("가져올 음원 파일이 없습니다."));
    gh_log("SNDIMPORT done sf=%d mt32=%d cm32l=%d rhythm=%d fail=%d", cnt[0], cnt[1], cnt[2], cnt[3], cnt[4]);
}
static void gh_add_action(int arg) {
    ui::Ui & U = gApp.ui_;
    if (arg == 8) { gh_import_sounds_pick(); return; }   /* K-156 */
    if (arg == 5) { U.scr = ui::S_ADD; U.sel = 0; gh_k187_refresh_all(phr_("목록 갱신")); return; }   /* K-187: 목록 갱신(첫 줄) */
    if (arg == 0) { std::vector<std::string> fs; if (!gh_pick_files(fs)) return; aw::Summary S = gh_add_files_do(fs); if (S.added) { g_k187_force_full = true; gh_reload_games(); U.add_new = S.added_ids; U.add_new_why = S.added_why; U.open_lang(U.add_new, U.add_new_why, ui::S_ADD); } }
    else if (arg == 1) { std::string d; if (!gh_pick_folder(phr_("추가할 작품 폴더를 고르세요"), d)) return; aw::Summary S = gh_add_folder_do(d); if (S.added) { g_k187_force_full = true; gh_reload_games(); U.add_new = S.added_ids; U.add_new_why = S.added_why; U.open_lang(U.add_new, U.add_new_why, ui::S_ADD); } }
    else if (arg == 2) { std::string d; if (!gh_pick_folder(phr_("「게임 폴더」를 고르세요 - 켤 때마다 새 작품을 찾아 등록합니다"), d)) return; U.gamefolder = aw::acp_to_u8(d); ui::settings_save(U, gApp.cfgpath);
        gh_db_load_once(); gh_xdb_load(); { const std::string k = gh_xdb_key(); if (g_lc.g["xdb"] != k) { g_lc.r.clear(); g_lc.g["xdb"] = k; g_lc.dirty = true; } }   /* K-329: 새 게임 폴더의 추가 DB·_sha1.tsv 를 훑기 전에 읽는다 */
        gh_scan_gamefolder(phr_("게임 폴더 지정"));
#if defined(__ANDROID__)
    gh_android_savedir();
    if (U.games.size() == 1 && U.games[0].id.empty()) { U.add_log = { fpt(14), fpt(15) }; U.scr = ui::S_ADD; }   /* t55e: empty folder notice */
#endif
    }
    else if (arg == 3) { gh_scan_gamefolder(phr_("다시 검색")); if (!U.add_log.empty() && U.gamefolder.empty()) U.add_log.clear(); }
    else if (arg == 4) { kha_lib_clear(); U.gamefolder.clear(); ui::settings_save(U, gApp.cfgpath); U.add_log.clear(); U.add_log.push_back(phr_("게임 폴더를 해제했습니다 (등록된 작품은 그대로입니다)")); }
}
/* t44a (#494): 사용자 「언어」 지정 — user.ini [game] game_lang=ko|jp (옛 lang= 호환, 자동 = 키 삭제). 저장 후 목록을 다시 만들고 보던 작품·항목 화면 대상을 id 로 되찾는다 (K-001) */
/* #L6: 원판 후보 고르기 — 고른 후보의 번호를 game.ini 대신 user.ini [game] boot_gid= 로 저장(사람이 정한 값: 자동 판정보다 우선). 판 구분(한글판·원판)은 건드리지 않는다. */
static void gh_stempick(int gi, int cand) {
    ui::Ui & U = gApp.ui_; if (gi < 0 || gi >= (int)U.games.size()) return;
    std::vector<ui::StemC> cs = ui::stem_cands_of(U.games[gi].stemc); if (cand < 0 || cand >= (int)cs.size() || cs[cand].gid.empty()) return;
    std::string id = U.games[gi].id, eid = (U.entg >= 0 && U.entg < (int)U.games.size()) ? U.games[U.entg].id : std::string();
    bool ok = prof::set_game_key(U.games[gi].dir, "boot_gid", cs[cand].gid); if (ok) prof::set_game_key(U.games[gi].dir, "boot_how", "pick");
    gh_log("STEMPICK %s boot_gid=%s ok=%d", id.c_str(), cs[cand].gid.c_str(), ok ? 1 : 0);
    if (!id.empty()) g_k187_dirty_.insert(id);   /* K-187: 다음 빌드는 이 작품만 MISS */
    gh_reload_games();
    if (!eid.empty()) for (size_t i = 0; i < U.games.size(); i++) if (U.games[i].id == eid) U.entg = (int)i;
    if (!ok) U.msg = phr_("원판을 저장하지 못했습니다.");
}
#include "app/tidy_host.h"   /* kx-clean: 목록 정리(S_TIDY) host 쪽 */
static void gh_setlang(int gi, int mode) {
    ui::Ui & U = gApp.ui_; if (gi < 0 || gi >= (int)U.games.size()) return;
    std::string id = U.games[gi].id, eid = (U.entg >= 0 && U.entg < (int)U.games.size()) ? U.games[U.entg].id : std::string();
    const char * v = mode == 1 ? "ko" : mode == 2 ? "jp" : "";
    bool ok = prof::set_game_key(U.games[gi].dir, "game_lang", v);   /* K-001 */
    gh_log("SETLANG %s game_lang=%s ok=%d", id.c_str(), *v ? v : "(auto)", ok ? 1 : 0);
    if (!id.empty()) g_k187_dirty_.insert(id);   /* K-187: 다음 빌드는 이 작품만 MISS */
    gh_reload_games();
    if (!eid.empty()) for (size_t i = 0; i < U.games.size(); i++) if (U.games[i].id == eid) U.entg = (int)i;
    if (!ok) U.msg = phr_("언어를 저장하지 못했습니다.");
}
/* t49a (#809): 표시 제목 저장 — user.ini [game] title_user= (빈 값 = 키 삭제 = DB 제목 복귀). 원본 DB·game.ini 무변경 */
static void gh_settitle(int gi, const std::string & t) {
    ui::Ui & U = gApp.ui_; if (gi < 0 || gi >= (int)U.games.size()) return;
    std::string id = U.games[gi].id, eid = (U.entg >= 0 && U.entg < (int)U.games.size()) ? U.games[U.entg].id : std::string();
    bool ok = prof::set_game_key(U.games[gi].dir, "title_user", t);
    gh_log("SETTITLE %s title_user=%s ok=%d", id.c_str(), t.empty() ? "(없음)" : t.c_str(), ok ? 1 : 0);
    if (!id.empty()) g_k187_dirty_.insert(id);   /* K-187: 다음 빌드는 이 작품만 MISS */
    gh_reload_games();
    if (!eid.empty()) for (size_t i = 0; i < U.games.size(); i++) if (U.games[i].id == eid) U.entg = (int)i;
    if (!ok) U.msg = phr_("표시 제목을 저장하지 못했습니다.");
    else if (!t.empty()) U.msg = phr_("표시 제목을 바꿨습니다. 원본 DB는 그대로입니다.");
}
/* --addwork PATH [--dry] [--report DIR] : 파일/폴더를 등록(또는 시험 판정)하고 판정표(match_table.tsv)를 남긴다 — 헤드리스 시험용 */
static void gh_cli_addwork(void) {
    std::vector<aw::Work> ws; std::string p = gApp.addwork_cli;
    if (aw::dir_exists(p)) aw::collect(p, 3, ws, true, true); else { std::vector<std::string> v; v.push_back(p); aw::from_files(v, ws); }
    aw::Ctx c = gh_aw_ctx(); aw::Summary S; std::string tsv = phr_("작업\t파일(크기)\t등급\t판정(짧게)\t판정(전체)\tid\t제목\t제작사\t연도\t출처\t실행불가\t비고\n");
    for (auto & w : ws) {
        aw::Result r = aw::register_work(c, w, gApp.aw_dry);
        if (r.st == aw::Result::ADDED) { S.added++; if (!r.block.empty()) S.blocked++; } else if (r.st == aw::Result::EXISTS) S.exists++; else S.skipped++;
        std::string fl; for (auto & f : w.files) { uint64_t sz = 0, mt = 0; aw::file_stat(aw::join(w.dir, f), sz, mt); if (!fl.empty()) fl += " | "; fl += aw::acp_to_u8(f) + " (" + std::to_string((unsigned long long)sz) + ")"; }
        auto cl = [](std::string s) { for (auto & ch : s) if (ch == '\t' || ch == '\n' || ch == '\r') ch = ' '; return s; };
        tsv += cl(aw::pretty(w.name)) + "\t" + cl(fl) + "\t" + (r.grade.empty() ? std::string("-") : r.grade) + "\t" + cl(r.jshort) + "\t" + cl(r.judge) + "\t" + r.id + "\t" + cl(r.title) + "\t" + cl(r.maker) + "\t" + r.year + "\t" + cl(r.metasrc) + "\t" + cl(r.block) + "\t" + cl(r.note) + "\n";
        gh_log("ADDWORK%s %s | %s | %s | %s", gApp.aw_dry ? "(dry)" : "", aw::pretty(w.name).c_str(), r.grade.c_str(), r.judge.c_str(), r.note.c_str());
    }
    gh_log("ADDWORK summary: works=%d added=%d exists=%d skipped=%d blocked=%d dry=%d", (int)ws.size(), S.added, S.exists, S.skipped, S.blocked, (int)gApp.aw_dry);
    if (!gApp.report_dir.empty()) { plat::mkdir(gApp.report_dir.c_str()); FILE * f = fopen((gApp.report_dir + "\\match_table.tsv").c_str(), "wb"); if (f) { fwrite(tsv.data(), 1, tsv.size(), f); fclose(f); } }
    gApp.shacache.save(); if (!gApp.aw_dry && S.added) { g_k187_force_full = true; gh_reload_games(); }
}
/* --batest : 「배속 중 소리」 DSP 단독 시험(소리 장치 없음). 440 Hz 사인을 x 배 속도로 먹이고 출력의 음높이·크기·끊김을 잰다.
 * 기대: 빠르게(1) → 440*x Hz · 음높이 유지(2) → 440 Hz */
static void gh_batest(void) {
    const double SR = 44100.0; const int NEED = 441, CALLS = 700; int xs[5] = { 2, 3, 4, 6, 8 }; int bad = 0;
    for (int xi = 0; xi < 5; xi++) for (int mode = 1; mode <= 2; mode++) {
        int x = xs[xi]; ba::Eng * e = new ba::Eng; static int32_t l[8192], r[8192]; std::vector<float> out; out.reserve((size_t)NEED * CALLS); long long n = 0; int under = 0;
        for (int c = 0; c < CALLS; c++) {
            int fed = NEED * x; for (int i = 0; i < fed; i++, n++) { int32_t s = (int32_t)(8000.0 * sin(2.0 * 3.14159265358979323846 * 440.0 * (double)n / SR)); e->feed1(s, s); }
            e->note(fed, NEED, (double)x); int made = e->render(mode, (double)x, NEED, l, r); if (made < NEED) under++;
            for (int i = 0; i < made; i++) out.push_back((float)l[i]);
            for (int i = made; i < NEED; i++) out.push_back(out.empty() ? 0.0f : out.back());
        }
        size_t a = (size_t)SR; size_t cnt = 0; double ss = 0; for (size_t i = a + 1; i < out.size(); i++) { if (out[i - 1] <= 0 && out[i] > 0) cnt++; ss += (double)out[i] * out[i]; }
        double secs = (double)(out.size() - a) / SR, hz = cnt / secs, rms = sqrt(ss / (double)(out.size() - a)); double want = mode == 1 ? 440.0 * x : 440.0;
        bool ok = fabs(hz - want) / want < 0.04 && under <= CALLS / 50 && rms > 1500;
        if (!ok) bad++;
        gh_log("BATEST x=%d mode=%d(%s) freq=%.1fHz expect=%.0fHz rms=%.0f under=%d/%d drops=%u %s", x, mode, mode == 1 ? "빠르게" : "음높이 유지", hz, want, rms, under, CALLS, e->drops, ok ? "OK" : "FAIL");
        delete e;
    }
    gh_log("BATEST done: %s", bad ? "FAIL" : "ALL OK");
}
/* ---- 입력 → UI 키 */
/* t49a (#812): 메뉴 키 매핑 표 — gh_ev2uk 가 읽고 조작 설명(helpline) 번역도 같은 표에서 이름을 만든다(키 이름 한 곳). 설정 노출 없음 */
struct GhKeyRow { ui::UKey uk; const char * sym; const char * name; int n; SDL_Keycode k[4]; };
static const GhKeyRow GH_KEYTAB[] = {
    { ui::UK_UP, "↑", "↑", 1, { SDLK_UP } }, { ui::UK_DOWN, "↓", "↓", 1, { SDLK_DOWN } }, { ui::UK_LEFT, "←", "←", 1, { SDLK_LEFT } }, { ui::UK_RIGHT, "→", "→", 1, { SDLK_RIGHT } },
    { ui::UK_OK, "○", "Enter", 3, { SDLK_RETURN, SDLK_KP_ENTER, SDLK_SPACE } },
    { ui::UK_CANCEL, "×", "Esc", 4, { SDLK_ESCAPE, SDLK_BACKSPACE, SDLK_F12, SDLK_AC_BACK } },
    { ui::UK_SQ, "□", "S", 1, { SDLK_s } }, { ui::UK_TRI, "△", "D", 1, { SDLK_d } }, { ui::UK_SELECT, "SEL", "Tab", 1, { SDLK_TAB } },
    { ui::UK_L, "L", "Q", 1, { SDLK_q } }, { ui::UK_R, "R", "E", 1, { SDLK_e } }, { ui::UK_PROF, "R3", "P", 1, { SDLK_p } },   /* v0.6.8: 작품 선택 화면 실행 방법 바꾸기 */
};
static ui::UKey gh_keytab_lookup(SDL_Keycode sym) { for (auto & r : GH_KEYTAB) for (int i = 0; i < r.n; i++) if (r.k[i] == sym) return r.uk; return ui::UK_NONE; }
static void gh_help_init(void) {   /* 같은 표에서 helpline 번역표를 만든다(첫 키 이름만; 방향키는 그대로) */
    ov::g_helpkeys.clear(); std::string ln, rn;
    for (auto & r : GH_KEYTAB) { if (r.uk == ui::UK_UP || r.uk == ui::UK_DOWN || r.uk == ui::UK_LEFT || r.uk == ui::UK_RIGHT) continue; if (r.uk == ui::UK_L) { ln = r.name; continue; } if (r.uk == ui::UK_R) { rn = r.name; continue; } ov::HelpKey hk; hk.sym = r.sym; hk.name = r.name; ov::g_helpkeys.push_back(hk); if (r.uk == ui::UK_SELECT) { ov::HelpKey h2; h2.sym = "SELECT"; h2.name = r.name; ov::g_helpkeys.push_back(h2); } }
    ov::HelpKey a; a.sym = "L R"; a.name = ln + " " + rn; ov::g_helpkeys.push_back(a); ov::HelpKey b; b.sym = "L/R"; b.name = ln + "/" + rn; ov::g_helpkeys.push_back(b);
}
/* t55a: 메뉴 터치 최소판. SDL 손가락 이벤트를 키 이벤트로 바꿔 밀어 넣어 기존 메뉴 루프(게임 중·시작 메뉴 둘 다)가 그대로 처리하게 한다.
 * 탭 = 그 줄로 이동 + 결정(Enter) · 4:3 틀 바깥 탭 = 취소(Esc) · 세로 끌기 = 위/아래 한 칸씩. 좌표는 gh_publish 의 소프트웨어 경로(논리 640x480 레터박스; 16:10 이면 400줄 가운데, 4:3 이면 세로 늘림)와 같은 식. */
static void gh_touch_key(SDL_Keycode k) { SDL_Event ke; SDL_zero(ke); ke.key.windowID = 7777;   /* t862d2: 손가락이 만든 키 = 입력 장치 표시를 키보드로 바꾸지 않음 */
    ke.type = SDL_KEYDOWN; ke.key.keysym.sym = k; ke.key.state = SDL_PRESSED; SDL_PushEvent(&ke); ke.type = SDL_KEYUP; ke.key.state = SDL_RELEASED; SDL_PushEvent(&ke); }
static int gh_touch_fl(double v) { int i = (int)v; return (v < (double)i) ? i - 1 : i; }
static void gh_kb_warp(double & u, double & v);   /* kbd_event.h */
static bool gh_touch_pos(float fx, float fy, int & vx, int & vy) {   /* finger (window 0..1) to menu canvas (640x400); outside the frame gives out-of-range values */
    if (fx >= 5.0f && fy >= 5.0f) { vx = gh_touch_fl(((double)fx - 10.0) * 640.0); vy = gh_touch_fl(((double)fy - 10.0) * 400.0); return true; }   /* v076p: 아래 화면 메뉴 터치 = 가상 좌표 직접(+10 표식) */
    if (gApp.use_gl && gApp.win) {   /* t57a: GL output -- same rectangle the render thread draws into (gl_rect) */
        int dw = 0, dh = 0, x = 0, y = 0, rw = 0, rh = 0; SDL_GL_GetDrawableSize(gApp.win, &dw, &dh); if (dw <= 0 || dh <= 0) return false;
        gl_rect(dw, dh, gApp.pub_w > 0 ? gApp.pub_w : 640, gApp.pub_h > 0 ? gApp.pub_h : 400, gh_fit_eff(), x, y, rw, rh); if (rw <= 0 || rh <= 0) return false;
        double fu = ((double)fx * dw - x) / rw, fv = ((double)fy * dh - y) / rh;   /* kx-touch: 곡면이면 마우스 경로와 같은 warp */
        if ((int)gApp.shader == (int)SH_CRT && (int)gApp.fit != (int)FIT_INT && gApp.curve > 0.0f) gh_kb_warp(fu, fv);
        vx = gh_touch_fl(fu * 640.0); vy = gh_touch_fl(fv * 400.0); if (gh_menu_sq()) vx = gh_menu_ux(vx); return true;
    }
    int ow = 0, oh = 0; if (!gApp.ren || SDL_GetRendererOutputSize(gApp.ren, &ow, &oh) != 0 || ow <= 0 || oh <= 0) return false;
    double sx = ow / 640.0, sy = oh / 480.0, sc = sx < sy ? sx : sy, ox = (ow - 640.0 * sc) / 2.0, oy = (oh - 480.0 * sc) / 2.0;
    double lx = ((double)fx * ow - ox) / sc, ly = ((double)fy * oh - oy) / sc;
    vx = gh_touch_fl(lx); vy = (gh_fit_eff() == FIT_1610) ? gh_touch_fl(ly - 40.0) : gh_touch_fl(ly * 400.0 / 480.0); if (gh_menu_sq()) vx = gh_menu_ux(vx); return true;
}
static void gh_touch_feed(const SDL_Event & e) {
    pwr::mclk::note_touch(); ov::g_curvis = false; ov::g_helpdev = 2;   /* v076zs C: 터치 = 화살표 보임 */   /* E1R: touch input stays silent · v076zn: 터치하면 커서 칠함을 끈다 */
    static bool dn = false, mv = false, hz = false; static SDL_FingerID fid = 0; static float x0 = 0, y0 = 0; static int ay = 0, ax = 0;
    const int STEP = 22, SLOP = 14;
    if (e.type == SDL_FINGERDOWN) { if (dn && fid == e.tfinger.fingerId) return; int vx, vy; if (!gh_touch_pos(e.tfinger.x, e.tfinger.y, vx, vy)) return; dn = true; mv = false; fid = e.tfinger.fingerId; x0 = e.tfinger.x; y0 = e.tfinger.y; ay = vy; return; }
    if (!dn || e.tfinger.fingerId != fid) return;
    int vx, vy; if (!gh_touch_pos(e.tfinger.x, e.tfinger.y, vx, vy)) { if (e.type == SDL_FINGERUP) dn = false; return; }
    if (e.type == SDL_FINGERMOTION) {
        if (!mv) { int sx, sy; gh_touch_pos(x0, y0, sx, sy); if (abs(vy - sy) < SLOP && abs(vx - sx) < SLOP) return; mv = true; ay = sy; ax = sx; hz = abs(vx - sx) > abs(vy - sy); }   /* kx-touch: 가로 끌기 = 왼쪽/오른쪽 */
        if (hz) { while (vx - ax >= STEP) { gh_touch_key(SDLK_RIGHT); ax += STEP; } while (ax - vx >= STEP) { gh_touch_key(SDLK_LEFT); ax -= STEP; } return; }
        while (vy - ay >= STEP) { gh_touch_key(SDLK_UP); ay += STEP; }
        while (ay - vy >= STEP) { gh_touch_key(SDLK_DOWN); ay -= STEP; }
        return; }
    if (e.type == SDL_FINGERUP) {
        dn = false; if (mv) { gh_log("TOUCH swipe end v=(%d,%d)", vx, vy); return; }
        const bool ba = gApp.ui_.scr != ui::S_MAIN;   /* kx-touch: ← 가 그려지는 화면 */
        for (const ov::HBtn & b : ov::g_hbtn) {   /* K-420: buttons of the help line (what only a key did) */
            if (vx < b.x - 3 || vx >= b.x + b.w + 3 || vy < b.y - 8 || vy >= b.y + b.h + 40) continue;
            const unsigned nw = SDL_GetTicks(); const int sc = (int)gApp.ui_.scr;
            if (gApp.ui_.hb_ask(b.k) && !(ov::g_hb_arm == b.k && ov::g_hb_scr == sc && nw - ov::g_hb_ms <= 4000u)) { ov::g_hb_arm = b.k; ov::g_hb_scr = sc; ov::g_hb_ms = nw; gh_log("TOUCH help button %c -> asked", b.k); return; }
            ov::g_hb_arm = 0; gh_log("TOUCH help button %c", b.k); gh_touch_key(b.k == 's' ? SDLK_s : b.k == 'd' ? SDLK_d : b.k == 't' ? SDLK_TAB : b.k == 'p' ? SDLK_p : b.k == 'q' ? SDLK_q : SDLK_e); return; }
        ov::g_hb_arm = 0;
        if (gApp.ui_.scr == ui::S_OSK && gApp.ui_.osk_hg) { if (e.tfinger.x >= 5.0f) { const bool h_ = gApp.ui_.pointer(vx, vy); gh_log("TOUCH hangul key %d,%d hit=%d", vx, vy, h_ ? 1 : 0); if (h_) return; } else return; }   /* upper screen: SDL also sends this finger as a mouse */
        if (vx < 0 || vx >= 640 || vy < 0 || vy >= 400) { if (ba) { gh_log("TOUCH tap v=(%d,%d) outside -> ignored", vx, vy); return; } gh_log("TOUCH tap v=(%d,%d) outside -> cancel", vx, vy); gh_touch_key(SDLK_ESCAPE); return; }
        int bx0 = 0, by0 = 0;
        if (ba && gApp.ui_.back_arrow_on() && !ov::g_khd_nobk && gApp.ui_.back_xy(bx0, by0) && vx >= bx0 && vx < bx0 + 48 && vy >= by0 && vy < by0 + 32) { gh_log("TOUCH tap v=(%d,%d) back arrow -> cancel", vx, vy); gh_touch_key(SDLK_ESCAPE); return; }
        ui::Ui & U = gApp.ui_;
        if (U.scr == ui::S_PICK && U.prof_w > 0 && vx >= U.prof_x && vx < U.prof_x + U.prof_w && vy >= U.prof_y && vy < U.prof_y + U.prof_h) { gh_log("TOUCH tap v=(%d,%d) 실행 줄 -> 다음 방법", vx, vy); gh_touch_key(SDLK_p); return; }   /* v0.6.8 */
        if ((U.scr == ui::S_START || U.scr == ui::S_QUIT || U.scr == ui::S_YN || U.scr == ui::S_SORT || U.scr == ui::S_ENTMENU) && U.cbw > 0
            && (vx < U.cbx || vx >= U.cbx + U.cbw || vy < U.cby || vy >= U.cby + U.cbh)) {   /* kx-touch: 가벼운 팝업 바깥 탭 = 취소 */
            gh_log("TOUCH tap v=(%d,%d) outside popup -> cancel", vx, vy); gh_touch_key(SDLK_ESCAPE); return; }
        if (U.scr == ui::S_CONF || U.scr == ui::S_SCREEN) {   /* #638: tap on an option of a choice line = select that option (move to its row, then left/right) */
            for (const ov::ChHit & ch : ov::g_chit) {
                if (vx < ch.x || vx >= ch.x + ch.w || vy < ch.y || vy >= ch.y + ch.h) continue;
                const int cyc = ch.y + ch.h / 2; const ui::Ui::Hit * rh = NULL;
                for (const ui::Ui::Hit & t : U.hits) if (t.x + t.w <= 320 && cyc >= t.y && cyc < t.y + t.h) rh = &t;
                if (!rh) break;
                int d = rh->i - rh->sel, dv = ch.idx - ch.cur;
                gh_log("TOUCH tap v=(%d,%d) option %d/%d (cur %d) on row %d (sel %d) -> select", vx, vy, ch.idx, ch.n, ch.cur, rh->i, rh->sel);
                for (; d > 0; d--) gh_touch_key(SDLK_DOWN); for (; d < 0; d++) gh_touch_key(SDLK_UP);
                for (; dv > 0; dv--) gh_touch_key(SDLK_RIGHT); for (; dv < 0; dv++) gh_touch_key(SDLK_LEFT);
                return; } }
        for (int h = (int)U.hits.size() - 1; h >= 0; h--) {   /* rows drawn later (on top) first */
            const ui::Ui::Hit & t = U.hits[h];
            if (vx >= t.x && vx < t.x + t.w && vy >= t.y && vy < t.y + t.h) {
                if (t.i == -2000 || t.i == -2001) { const int tp = t.i == -2001 ? U.pg_fwd_top : U.pg_back_top; const int ts = t.i == -2001 ? U.pg_fwd_sel : U.pg_back_sel; if (tp >= 0) { U.lst_top = tp; U.lst_pg_top = tp; U.sel = ts; gh_log("TOUCH page -> top %d sel %d", tp, ts); } return; }   /* K-389: 보이는 첫 줄을 한 쪽만큼 옮기고 고르는 자리를 그 쪽 첫 줄로 */
                if (t.i == -2010 || t.i == -2011) { ui::g_rdpg += (t.i == -2011 ? 1 : -1); if (ui::g_rdpg < 0) ui::g_rdpg = 0; gh_log("TOUCH readpage -> %d", ui::g_rdpg); return; }   /* K-387 */
                if (U.scr == ui::S_MPLAY && t.i >= 1000 && t.i < 1006) { gh_log("TOUCH tap v=(%d,%d) mplaybtn %d -> act", vx, vy, t.i - 1000); U.mplay_lower_act(t.i - 1000); return; }   /* K-093: 하단판 버튼(줄 이동 없이 직접 동작) */
                if (U.scr == ui::S_PICK && t.i <= -100) { const int nt_ = -100 - t.i; gh_log("TOUCH tap v=(%d,%d) tab %d -> switch", vx, vy, nt_); if (nt_ >= 0 && nt_ < 4) { int keep_ = U.cur; U.tab = nt_; U.rebuild_vis(keep_); U.dirty = true; } return; }   /* v076zv #4795: 작품 선택 탭 터치 */
                int d = t.i - t.sel; gh_log("TOUCH tap v=(%d,%d) row %d (sel %d, move %d) -> ok", vx, vy, t.i, t.sel, d);
                if (t.i == -330) { U.kb_open(); gh_log("TOUCH kbpick open"); return; }   /* K-390: 키 고르기 첫 단추 = 자판에서 고르기 */
                if (t.i == -340 || t.i == -341) { gh_touch_key(t.i == -340 ? SDLK_LEFT : SDLK_RIGHT); gh_log("TOUCH diag answer %d", t.i); return; }   /* K-390: 진단 응답 단추 */
                if (t.i <= -300 && U.scr == ui::S_FILE) {   /* K-389: 파일 고르기 단추 (위치 -300-t · 정렬 -320 · 비우기 -321) */
                    if (t.i == -320) { U.fl_sort_kind = !U.fl_sort_kind; U.fl_goto(U.fl_dir); }
                    else if (t.i == -321) { U.key(ui::UK_SQ); }
                    else { const int ri = -300 - t.i; if (ri >= 0 && ri < (int)U.fl_roots.size()) { U.fl_ri = ri; U.fl_goto(U.fl_roots[ri].second); } }
                    gh_log("TOUCH file btn %d", t.i); return; }
                if (U.scr == ui::S_SAVE && U.in_game && U.save_mode && t.i == 0) return;   /* the automatic slot is the app's own */
                if (U.scr == ui::S_CHEAT && U.ch_lvl == 1) { U.ch_pad = t.i; gh_touch_key(SDLK_RETURN); return; }   /* K-420: a grid, not a list */
                if (U.scr == ui::S_OSK) { U.osk_r = t.i / 10; U.osk_c = t.i % 10; gh_touch_key(SDLK_RETURN); return; }
                if (d != 0 && U.tap2()) { for (; d > 0; d--) gh_touch_key(SDLK_DOWN); for (; d < 0; d++) gh_touch_key(SDLK_UP); gh_log("TOUCH select only"); return; }
                if (U.scr == ui::S_KBPICK) { U.kb_sel = t.i; d = 0; }   /* K-389: 자판 칸 직접 선택 */
                else if (U.scr == ui::S_GAME) { U.sel = t.i; d = 0; }
                else if (U.scr == ui::S_SHIM && ov::g_pause_full) { U.sel = t.i; d = 0; }   /* v076zu 4102-46: 메뉴 꾸밈 새 틀 = 줄 번호 직접 지정 */
                else if ((U.scr == ui::S_CONF || U.scr == ui::S_SCREEN) && ov::g_pause_full && !(U.scr == ui::S_SCREEN && (U.phos_pg || U.bgfx_pg))) { U.sel = t.i; d = 0; }   /* v076zt ⓐ: 아래 화면 설정 = 줄 번호는 목록 전체 기준(top 포함) — 키를 세지 않고 직접 지정 */   /* v076zs D: 아래 화면 일시정지 메뉴는 ↓ 이 격자 한 줄씩 움직여 평면 번호 차이와 안 맞는다 — 번호를 직접 지정 */
                for (; d > 0; d--) gh_touch_key(SDLK_DOWN); for (; d < 0; d++) gh_touch_key(SDLK_UP);
                if (t.ra1 > 0) {   /* K-340: 화살표가 그려진 줄 — 화살표 둘레 = 진짜 ◀▶ 키, 그 밖(이름 쪽) = 줄만 고르고 ○ 기능이 따로 있는 줄만 ○ */
                    const int az_ = (vx >= t.la0 && vx < t.la1) ? -1 : (vx >= t.ra0 && vx < t.ra1) ? 1 : 0;
                    ov::g_tap_half = 0; gh_log("TOUCH row %d zone %d (L %d-%d R %d-%d)", t.i, az_, t.la0, t.la1, t.ra0, t.ra1);
                    if (az_) { gh_touch_key(az_ > 0 ? SDLK_RIGHT : SDLK_LEFT); return; }
                    if (U.scr == ui::S_SHIM) { U.dirty = true; return; }
                    if (U.scr == ui::S_CONF || U.scr == ui::S_SCREEN) { ov::g_tap_half = 2; ov::g_tap_ms = ov::tap_now_ms(); }
                    gh_touch_key(SDLK_RETURN); return; }
                ov::g_tap_half = (U.scr == ui::S_CONF || U.scr == ui::S_SCREEN) ? ((vx >= t.x + t.w / 2) ? 1 : -1) : 0; ov::g_tap_ms = ov::tap_now_ms();   /* kx-touch: 값 줄 절반 탭 */
                gh_touch_key((U.scr == ui::S_SHIM && ov::g_pause_full) ? ((vx >= t.x + t.w / 2) ? SDLK_RIGHT : SDLK_LEFT) : SDLK_RETURN); return; } }   /* v076zu: 메뉴 꾸밈 값 줄은 탭 절반으로 ◀▶ */
        gh_log("TOUCH tap v=(%d,%d) no row (ignored)", vx, vy);
    }
}
/* v0.6.8: 패드 십자·왼스틱 누르고 있기 반복 (첫 반복 400ms 뒤, 이후 80ms). 메뉴 입력 루프가 gh_pad_rep() 을 매 바퀴 부른다 */
static ui::UKey g_rep_k = ui::UK_NONE; static uint32_t g_rep_next = 0; static bool g_rep_kb = false; static SDL_Keycode g_rep_sym = 0;   /* v076zu 4102-46: 키보드 방향키도 같은 반복(첫 400ms 뒤 80ms) */
static void gh_rep_set(ui::UKey k) { g_rep_k = k; g_rep_kb = false; g_rep_next = SDL_GetTicks() + 400u; }
static void gh_rep_set_kb(ui::UKey k, SDL_Keycode sym) { g_rep_k = k; g_rep_kb = true; g_rep_sym = sym; g_rep_next = SDL_GetTicks() + 400u; }
static void gh_pad_rep(void) { if (g_rep_k == ui::UK_NONE) return; if (g_rep_kb && !SDL_GetKeyboardState(NULL)[SDL_GetScancodeFromKey(g_rep_sym)]) { g_rep_k = ui::UK_NONE; g_rep_kb = false; return; } uint32_t n = SDL_GetTicks(); if (n < g_rep_next) return; g_rep_next = (n > g_rep_next + 160u ? n : g_rep_next) + 80u; SDL_Event ke; SDL_zero(ke); ke.type = SDL_KEYDOWN; ke.key.keysym.sym = g_rep_k == ui::UK_UP ? SDLK_UP : g_rep_k == ui::UK_DOWN ? SDLK_DOWN : g_rep_k == ui::UK_LEFT ? SDLK_LEFT : SDLK_RIGHT; ke.key.state = SDL_PRESSED; ke.key.repeat = 1; SDL_PushEvent(&ke); }   /* 키보드 반복과 같은 길로 흘려 보낸다(repeat=1 → 입력 장치 표시는 안 바뀜) */
/* K-113: 메뉴 입력 번역 계측 (원인 미확정 — 계측만, 입력 처리·속도·타이밍 불변).
 * src: ctrl=패드 버튼, key=키보드, touch=손가락 합성키(windowID 7777), mouse=마우스.
 * raw: SDL 버튼/키 이름·번호(:up=뗌 :rep=OS 반복). mapped: 번역된 UK_*. west: kh_western.
 * swap: retro 판정·패드 이름(교환 걸림 여부, 컨트롤러 경로만). 세션당 2000줄 상한, 초과 시 1줄 경고. 새 설정 없음, 상시 켬. */
static unsigned k113_in_n = 0;
static bool k113_in_warned = false;
static int k113_last_west = -1;
static const char *k113_ukname(ui::UKey k) {
    switch (k) {
    case ui::UK_NONE: return "UK_NONE"; case ui::UK_UP: return "UK_UP"; case ui::UK_DOWN: return "UK_DOWN";
    case ui::UK_LEFT: return "UK_LEFT"; case ui::UK_RIGHT: return "UK_RIGHT"; case ui::UK_OK: return "UK_OK";
    case ui::UK_CANCEL: return "UK_CANCEL"; case ui::UK_TRI: return "UK_TRI"; case ui::UK_SQ: return "UK_SQ";
    case ui::UK_SELECT: return "UK_SELECT"; case ui::UK_L: return "UK_L"; case ui::UK_R: return "UK_R";
    case ui::UK_PROF: return "UK_PROF"; case ui::UK_ANY: return "UK_ANY"; default: return "UK_?";
    }
}
static int k113_retro_of(const char *nm) {   /* kha_pad_is_retro 와 같은 판정. 윈도(헤드리스 시험)에서도 컴파일되게 g_lblcfg 참조는 안드로이드로 한정 */
#if defined(__ANDROID__)
    if (ov::g_lblcfg == 1) return 1;
    if (ov::g_lblcfg == 2) return 0;
#endif
    return (gensei_padkind_of(nm) == 0) ? 1 : 0;
}
static void k113_log_ev(const SDL_Event & e, ui::UKey mapped) {
    const char *src = NULL; char raw[128]; raw[0] = 0;
    if (e.type == SDL_KEYDOWN || e.type == SDL_KEYUP) {
        src = (e.key.windowID == 7777) ? "touch" : "key";
        const char *kn = SDL_GetKeyName(e.key.keysym.sym);
        snprintf(raw, sizeof raw, "%s(%d)%s", kn && *kn ? kn : "?", (int)e.key.keysym.sym, e.type == SDL_KEYUP ? ":up" : e.key.repeat ? ":rep" : "");
    } else if (e.type == SDL_CONTROLLERBUTTONDOWN || e.type == SDL_CONTROLLERBUTTONUP) {
        src = "ctrl";
        const char *bn = SDL_GameControllerGetStringForButton((SDL_GameControllerButton)e.cbutton.button);
        snprintf(raw, sizeof raw, "%s(%d)%s", bn && *bn ? bn : "?", (int)e.cbutton.button, e.type == SDL_CONTROLLERBUTTONUP ? ":up" : "");
    } else if (e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEBUTTONUP) {
        src = "mouse";
        snprintf(raw, sizeof raw, "btn%d%s", (int)e.button.button, e.type == SDL_MOUSEBUTTONUP ? ":up" : "");
    } else if (e.type == SDL_CONTROLLERAXISMOTION) {
        if (mapped == ui::UK_NONE) return;
        src = "ctrl";
        const char *an = SDL_GameControllerGetStringForAxis((SDL_GameControllerAxis)e.caxis.axis);
        snprintf(raw, sizeof raw, "axis%s(%d)=%d", an && *an ? an : "?", (int)e.caxis.axis, (int)e.caxis.value);
    } else return;
    if (k113_in_n >= 2000) { if (!k113_in_warned) { k113_in_warned = true; gh_log("K113 in rate-limit reached (2000), further suppressed"); } return; }
    k113_in_n++;
    const int w = kh_western ? 1 : 0;
    if (k113_last_west < 0) k113_last_west = w;
    else if (w != k113_last_west) { gh_log("K113 western %d->%d at=gh_ev2uk", k113_last_west, w); k113_last_west = w; }
    char swap[160]; swap[0] = 0;
    if (src[0] == 'c') {
        SDL_JoystickID wid = (e.type == SDL_CONTROLLERAXISMOTION) ? e.caxis.which : e.cbutton.which;
        SDL_GameController *gc = SDL_GameControllerFromInstanceID(wid);
        const char *nm = gc ? SDL_GameControllerName(gc) : NULL;
        const int retro = k113_retro_of(nm);
        snprintf(swap, sizeof swap, "retro=%d name='%s'", retro, nm ? nm : "?");
    } else snprintf(swap, sizeof swap, "-");
    gh_log("K113 in src=%s raw=%s mapped=%s west=%d swap=%s t=%u", src, raw, k113_ukname(mapped), w, swap, SDL_GetTicks());
}
static ui::UKey gh_ev2uk_raw(const SDL_Event & e, bool * anykey) {
    if (e.type == SDL_KEYUP && g_rep_kb && e.key.keysym.sym == g_rep_sym) { g_rep_k = ui::UK_NONE; g_rep_kb = false; }   /* v076zu: 방향키 뗌 = 반복 끝 */
    if (e.type == SDL_CONTROLLERBUTTONUP) { int b = e.cbutton.button; if (b == SDL_CONTROLLER_BUTTON_DPAD_UP || b == SDL_CONTROLLER_BUTTON_DPAD_DOWN || b == SDL_CONTROLLER_BUTTON_DPAD_LEFT || b == SDL_CONTROLLER_BUTTON_DPAD_RIGHT) g_rep_k = ui::UK_NONE; }
    if (kh_find_event(e)) return ui::UK_NONE;   /* K-405: 눌러서 찾기 */
    if (kh_raw_event(e)) return ui::UK_NONE;   /* extra-buttons tab */
    if (kh_cap_event(e)) return ui::UK_NONE;   /* hotkey tab waiting for a combo */
    if (gApp.ui_.scr == ui::S_PAD) {   /* pad tab: pressing L3 R3 L2 R2 jumps the cursor to that button (L1 R1 stay tab keys) */
        int jb = -1;
        if (e.type == SDL_CONTROLLERBUTTONDOWN) { if (e.cbutton.button == SDL_CONTROLLER_BUTTON_LEFTSTICK) jb = PB_L3; else if (e.cbutton.button == SDL_CONTROLLER_BUTTON_RIGHTSTICK) jb = PB_R3; }
        else if (e.type == SDL_CONTROLLERAXISMOTION && (e.caxis.axis == SDL_CONTROLLER_AXIS_TRIGGERLEFT || e.caxis.axis == SDL_CONTROLLER_AXIS_TRIGGERRIGHT)) {
            static bool jon[2]; const int q = e.caxis.axis == SDL_CONTROLLER_AXIS_TRIGGERRIGHT ? 1 : 0;
            if (!jon[q] && e.caxis.value > 16000) { jon[q] = true; jb = q ? PB_R2 : PB_L2; } else if (jon[q] && e.caxis.value < 8000) jon[q] = false; }
        if (jb >= 0) { gApp.ui_.pad_jump(jb); return ui::UK_NONE; } }
    using namespace ui;
    if (anykey) *anykey = (e.type == SDL_KEYDOWN && !e.key.repeat) || e.type == SDL_CONTROLLERBUTTONDOWN || e.type == SDL_MOUSEBUTTONDOWN;
    if ((e.type == SDL_KEYDOWN && e.key.windowID != 7777) || e.type == SDL_CONTROLLERBUTTONDOWN || (e.type == SDL_CONTROLLERAXISMOTION && (e.caxis.value > 16000 || e.caxis.value < -16000))) ov::g_curvis = true;   /* v076zn: 키·패드·스틱 입력 = 커서 보임(손가락이 만든 키 windowID 7777 은 제외) */
    { int nd = -1; if (e.type == SDL_KEYDOWN && !e.key.repeat) nd = (e.key.windowID == 7777 || (e.key.keysym.sym == SDLK_AC_BACK && ov::g_helpdev == 2)) ? -1 : 1; /* K-348: 손으로 쓰는 중의 시스템 뒤로 = 입력 장치 그대로 */ if (nd == 1) { /* v076zd #4047-27: 안드로이드에 패드가 붙어 있으면 안내줄은 항상 패드 이름(adb·블루투스 키 입력으로 바뀌지 않음) */
#ifdef __ANDROID__
          if (SDL_NumJoysticks() > 0) nd = 0;   /* v076zs C: 패드가 붙어 있으면 키 입력도 「패드 조작」 — 터치(=2) 뒤 패드로 돌아오면 ← 화살표가 꺼지게 */
#endif
      } else if (e.type == SDL_CONTROLLERBUTTONDOWN) nd = 0; else if (e.type == SDL_CONTROLLERAXISMOTION && (e.caxis.value > 16000 || e.caxis.value < -16000)) nd = 0;   /* t49a (#812): 마지막 입력 장치(마우스 제외) */
      if (nd >= 0 && ov::g_helpdev != nd) { ov::g_helpdev = nd; if (gApp.helplog) gh_log("HELPDEV 입력 장치 -> %s (clock=game)", nd ? "키보드" : "패드"); } }
    if (e.type == SDL_KEYDOWN) {
        if (e.key.keysym.mod & KMOD_ALT) return UK_NONE;
        if (gApp.ui_.scr == ui::S_OSK && e.key.keysym.sym >= 0x20 && e.key.keysym.sym < 0x7f && (e.key.keysym.sym != SDLK_SPACE || gApp.ui_.osk_hg)) return UK_NONE;   /* t39: 글자 입력 화면에서는 글자 키가 패드 키로 겹치지 않게 (t48b: 한글 키보드에서는 공백도 글자 이벤트로만) */
        if (gApp.ui_.scr == ui::S_OSK && e.key.keysym.sym == SDLK_BACKSPACE) return UK_SQ;   /* t48b: 글자 입력 화면의 백스페이스 = 지움(예전에는 취소로 나가 버렸다) */
        if (gApp.ui_.scr == ui::S_OSK && gApp.ui_.osk_hg && (e.key.keysym.sym == SDLK_RETURN || e.key.keysym.sym == SDLK_KP_ENTER)) return UK_SELECT;   /* t48b: 한글 키보드에서 엔터 = 완료 */
        { const UKey uk_ = gh_keytab_lookup(e.key.keysym.sym); const bool ar_ = uk_ == UK_UP || uk_ == UK_DOWN || uk_ == UK_LEFT || uk_ == UK_RIGHT;   /* v076zu 4102-46: 방향키 반복은 앱 한 길(gh_pad_rep) — OS 반복 키는 버리고 처음 누름(손가락 7777·합성 0 제외)에서 반복 시작 */
          if (ar_ && e.key.repeat && e.key.windowID != 0 && e.key.windowID != 7777) return UK_NONE;
          if (ar_ && !e.key.repeat && e.key.windowID != 0 && e.key.windowID != 7777) gh_rep_set_kb(uk_, e.key.keysym.sym);
          return uk_; }   /* t49a: 표 한 곳(GH_KEYTAB) */
    }
    if (e.type == SDL_CONTROLLERBUTTONDOWN) {
        switch (e.cbutton.button) {
        case SDL_CONTROLLER_BUTTON_START: return UK_OK;
        case SDL_CONTROLLER_BUTTON_B: return kh_western ? UK_CANCEL : UK_OK;   /* t48e (#651 4): 일본식 = 동쪽(B/○) 결정 · 서양식 = 남쪽(A/×) 결정 */
        case SDL_CONTROLLER_BUTTON_A: return kh_western ? UK_OK : UK_CANCEL;
        case SDL_CONTROLLER_BUTTON_X: return UK_SQ; case SDL_CONTROLLER_BUTTON_Y: return UK_TRI; case SDL_CONTROLLER_BUTTON_BACK: return UK_SELECT;
        case SDL_CONTROLLER_BUTTON_RIGHTSTICK: return UK_PROF; case SDL_CONTROLLER_BUTTON_LEFTSHOULDER: return UK_L; case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: return UK_R;
        case SDL_CONTROLLER_BUTTON_DPAD_UP: gh_rep_set(UK_UP); return UK_UP; case SDL_CONTROLLER_BUTTON_DPAD_DOWN: gh_rep_set(UK_DOWN); return UK_DOWN; case SDL_CONTROLLER_BUTTON_DPAD_LEFT: gh_rep_set(UK_LEFT); return UK_LEFT; case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: gh_rep_set(UK_RIGHT); return UK_RIGHT;
        default: return UK_NONE; }
    }
    if (e.type == SDL_CONTROLLERAXISMOTION && (e.caxis.axis == SDL_CONTROLLER_AXIS_LEFTX || e.caxis.axis == SDL_CONTROLLER_AXIS_LEFTY)) {
        static bool st[4] = { false, false, false, false };   /* L R U D */
        int ax = e.caxis.axis == SDL_CONTROLLER_AXIS_LEFTX ? 0 : 2; int v = e.caxis.value;
        bool & neg = st[ax], & pos = st[ax + 1];
        if (!neg && v < -16000) { neg = true; gh_rep_set(ax == 0 ? UK_LEFT : UK_UP); return ax == 0 ? UK_LEFT : UK_UP; } if (neg && v > -8000) { neg = false; g_rep_k = UK_NONE; }
        if (!pos && v > 16000) { pos = true; gh_rep_set(ax == 0 ? UK_RIGHT : UK_DOWN); return ax == 0 ? UK_RIGHT : UK_DOWN; } if (pos && v < 8000) { pos = false; g_rep_k = UK_NONE; }
    }
    return UK_NONE;
}
/* K-113: 메뉴 입력 번역 계측 래퍼 (원 함수 동작 불변 — 호출부는 그대로 gh_ev2uk) */
static ui::UKey gh_ev2uk(const SDL_Event & e, bool * anykey) {
    ui::UKey k = gh_ev2uk_raw(e, anykey);
    k113_log_ev(e, k);
    return k;
}
