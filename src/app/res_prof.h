/* app/res_prof.h -- S9b: shared state, resources, fonts, key names, hdd scan, profile load. Moved unchanged from gensei_host.cpp lines 362-633 (as of t54t). Included in place; single translation unit. */
#include "app/kh_datadir.h"  /* K-171b: 게임 폴더 가져오기 대상 root 하위 (1단계 경로 층) */
#include "settings/kh_mimpi.h"   /* K-049: tools\ kind=tool (gh_profile registry) */
/* r011: 믹서 계수(mixer.cpp 사본 패치에서 정의) */
extern unsigned gensei_mix_cb, gensei_mix_under, gensei_mix_drop;
extern int gensei_audio_obt_freq, gensei_audio_obt_samples;
extern const char * gensei_audio_dev;

/* ------------------------------------------------------------------ r017 공유 상태 */
extern int gensei_nosplash;                                   /* bios.cpp 사본: 1 = DOSBox-X BIOS 스플래시 생략 */
extern int gensei_ba_mode, gensei_ba_xq, gensei_ba_gain;      /* mixer.cpp 사본: 배속 소리 (모드 · 배율x100 · 이득/256) */
extern unsigned gensei_ba_calls, gensei_ba_under, gensei_ba_drops; extern double gensei_ba_rho, gensei_ba_sumsq; extern unsigned long long gensei_ba_n;

/* ------------------------------------------------------------------ r012: 공유 상태(OSD·UI·배속) */
extern uint32_t emulator_speed;       /* dosbox.cpp: 시계 배율(%) */
void MENU_mute(bool enabled);         /* mixer.cpp(믹서 사본) */
static void gh_osd(const std::string & s, unsigned int ms = 1500) { gApp.osd = s; if (gApp.dosgame) { const size_t p_ = gApp.osd.find("Alt+M"); if (p_ != std::string::npos) gApp.osd.insert(p_, "Ctrl+"); }   /* K-409: 도스에서는 Alt+M 이 게임 키라 Ctrl 을 같이 */ gApp.osd_until = SDL_GetTicks() + ms; }
static unsigned g_cfg_n = 0, g_cfg_bad = 0;
static void gh_cfg_report(bool ok, const char * path) {   /* #646: every settings save is logged; a failed one shows a line on screen */
    g_cfg_n++; if (!ok) g_cfg_bad++; gh_log("SETTINGS save %s n=%u bad=%u %s", ok ? "OK" : "FAILED", g_cfg_n, g_cfg_bad, path);
    if (!ok) gh_osd(phr_("cfg_savefail"), 6000);
}
static struct CfgHook { CfgHook() { ui::g_cfg_cb = gh_cfg_report; } } g_cfg_hook;
/* r019 (#246-3): 외부 글꼴·셰이더가 없어 내장본을 쓰는 중이면 화면 맨 아래에 경고 한 줄 */
static std::string gh_builtin_warn(void) {
    if (gApp.builtin_res_font && gApp.builtin_res) return phr_("글꼴·셰이더 파일을 찾지 못해 내장본으로 실행 중 (run\\res 폴더 확인)");
    if (gApp.builtin_res_font) return phr_("글꼴 파일을 찾지 못해 내장 글꼴로 실행 중 (run\\res\\fonts 에 kyuhachi_font*.fnt)");
    if (gApp.builtin_res) return phr_("셰이더 파일을 찾지 못해 내장 셰이더로 실행 중 (run\\res\\shaders 폴더)");
    return std::string();
}
/* r019: UI 글꼴 — 외부 파일(exe 옆) 우선, 없으면 내장 글꼴 (빈 화면 금지) */
static bool gh_font_init(const std::string & exedir) {
    bool fl_ = ov::font_load(exedir); gh_log("T52H 일본어 글꼴: 동봉 FONTX2 = %s", ov::g_jp_fx.ok ? ov::g_jp_src.c_str() : "없음");   /* t52h (#134) */
    if (fl_) { gh_log("T52G UI 글꼴 .fnt 읽음: %s", ov::g_font_src.c_str()); return true; }
    gh_log("WARN: UI 글꼴 파일을 %s 에서 찾지 못함 -> 내장 글꼴 사용", exedir.c_str());
    ov::font_load_mem(emb_font_sb, emb_font_sb_n, emb_font_db, emb_font_db_n); gApp.builtin_res_font = true;
    gh_osd(phr_("글꼴 파일 없음 → 내장 글꼴로 실행 (run\\res\\fonts 확인)"), 12000); return ov::g_font_ok;
}
static unsigned long long g_fps_frames = 0;   /* K-411: pictures, counted in RENDER_EndUpdate */
static const char * gh_fps_text(void) {   /* FPS / speed display: frames per second of the host + emulated-time / wall-time ratio, refreshed once a second */
    static Uint32 t0 = 0; static unsigned long long f0 = 0; static unsigned p0 = 0; static char buf[48] = "FPS --";
    Uint32 now = SDL_GetTicks(); unsigned long long f = g_fps_frames; unsigned p = (unsigned)PIC_Ticks;
    if (t0 == 0 || now - t0 >= 1000u) { if (t0 != 0 && p >= p0 && f >= f0) {   /* K-420: a load sets the clock back; no reading for that second */ double dt = (double)(now - t0); snprintf(buf, sizeof buf, "FPS %.1f | SPEED %d%%", (double)(f - f0) * 1000.0 / dt, (int)((double)(p - p0) * 100.0 / dt + 0.5)); } t0 = now; f0 = f; p0 = p; }
    return buf;
}
static bool g_osd_low = false;   /* K-422: the touch menu button is on the screen (gh_ts_update). A note of several lines goes below it, it covered the first letters. The FPS line starts to the right of it */
static void gh_fps_draw(ov::Canvas & oc) { ov::osd_draw(oc, std::string(g_osd_low ? "     " : "") + gh_fps_text(), false, 8); }
static void gh_fps_toggle(void) {
    int v = gApp.fps_on ? 0 : 1; gApp.fps_on = v != 0;
    if (gApp.cur_game >= 0 && gApp.cur_game < (int)ui::Ui::MAXG && (gApp.ui_.ovm[gApp.cur_game] & (1u << 16))) gApp.ui_.t[gApp.cur_game].fpsd = v; else gApp.ui_.g.fpsd = v;   /* #587: 이 작품에 개별 FPS 값이 있으면 그것을, 없으면 전역을 */
    gApp.ui_.dirty = true; gh_osd(v ? "FPS ON" : "FPS OFF");
}
static bool g_fps_cover = false;   /* K-420: open touch tiles lie where the FPS line is */
static void gh_boost_osd_draw(ov::Canvas & oc, const std::string & other_osd, bool other_on) {   /* 오른쪽 위: 배속 중 계속 표시 + 그 밑에 다른 안내 */
    int y = 8; if (gApp.boost_on && gApp.bosd_on) { ov::osd_draw(oc, "▶▶ x" + std::to_string(gApp.boost_xv), true, 8); y = 38; }
    if (other_on && y == 8 && gApp.fps_on && ov::tw(other_osd) + 32 + ov::tw("FPS 999.9 | SPEED 999%") + 24 > oc.w) y = 38;   /* K-341: 긴 안내가 왼쪽 위 FPS 상자와 겹치면 한 줄 아래로 */
    if (other_on && g_osd_low && y < 78 && other_osd.find('\n') != std::string::npos) y = 78;
    if (other_on) { ov::osd_draw(oc, other_osd, true, y); y += 30; } if (!gApp.bk_osd.empty()) ov::osd_draw(oc, gApp.bk_osd, true, y); if (gApp.fps_on && !g_fps_cover) gh_fps_draw(oc);   /* t47a: 자동 입력 단계 줄 */
}
/* ---- t46x: 화면 키보드 오버레이 (경로 B) — 키 표(플랫폼 무관) + 상태·그리기. SDL 입력층은 gh_kbd_event 한 함수(아래 글루). */
#include "input/kh_kbtable.h"
#include "input/kh_kbov.h"
#include "ui/kh_kbov_draw.h"   /* S6: kbov drawing half */
#include "input/kh_tsimple.h"   /* K-420 */
#include "ui/kh_tsimple_draw.h"
#include "input/kh_vpad.h"
#include "ui/kh_vpad_draw.h"
#include "input/kh_tlay.h"   /* t862a */
#include "ui/kh_tlay_draw.h"
#include "ui/kh_touchfx.h"   /* kx-touch */
/* ------------------------------------------------------------------ r020 (#247정정·#248): 공용 자원 run\res\fonts · run\res\rhythm */
static bool gh_exists(const std::string & p) { return plat::exists(p.c_str()); }
static std::string gh_res_font_path(const std::string & name) {   /* 글꼴 이름 → 파일 (res\fonts 우선, 옛 exe 옆도 허용). 없으면 res 쪽 경로를 돌려준다 */
    { std::string k = kha_font_lookup(name); if (!k.empty()) return k; }   /* t137 */
    std::string a = gApp.exedir + "\\res\\fonts\\" + name + ".bmp", b = gApp.exedir + "\\" + name + ".bmp";
    if (gh_exists(a)) return a; if (gh_exists(b)) return b; return a;
}
/* t52b (#127): anex86 형식 글꼴 BMP(524,350 B)가 하나도 없으면 PC-98 글꼴 로딩 뒤 널 읽기(c0000005)로 죽었다.
 * → 작품을 시작하기 전에 막고 안내한다. 일부만 있으면 있는 것으로 대신한다(글자 모양은 달라도 죽지 않음). */
static bool gh_font_bmp_ok(const std::string & p) { bool ok = false; if (!plat::find_a(p, [&](const plat::DirEnt & e) { ok = !e.is_dir && e.size_hi == 0 && e.size_lo == 524350u; return false; })) return false; return ok; }
static bool gh_any_font_bmp(std::string * which) {
    std::string dir = gApp.exedir + "\\res\\fonts\\"; bool found = false;
    plat::find_a(dir + "*.bmp", [&](const plat::DirEnt & e) { if (!e.is_dir && e.size_hi == 0 && e.size_lo == 524350u) { if (which) *which = dir + e.name; found = true; return false; } return true; });
    if (found) return true;
    { static const char * const nm[4] = { "\\res\\fonts\\kyuhachi_font.bmp", "\\res\\fonts\\pc98player_font.bmp", "\\kyuhachi_font.bmp", "\\pc98player_font.bmp" };   /* t52g: 새 이름 먼저, 옛 이름도 읽는다 · t79: 폴더 목록이 막힌 곳(안드로이드 errno=13)에서도 이름으로 직접 확인 */
      for (int q = 0; q < 4; q++) { std::string b = gApp.exedir + nm[q]; if (gh_font_bmp_ok(b)) { if (which) *which = b; return true; } } }
    return false;
}
/* #500 (빌드 2a): 글꼴 BMP 가 하나도 없어도 게임을 막지 않는다. 글자 칸이 모두 비어 있는(잉크 0) anex86 형식 BMP(2048x2048 1bpp, 524,350 B)를 res\\.nofont.bin 으로 한 번 만들어 대신 쓴다(*.bmp 가 아니라서 진짜 글꼴을 나중에 넣으면 그쪽이 먼저 잡힌다). 글자는 안 보이지만 죽지 않고 시작한다. */
static std::string gh_nofont_path(void) {
    std::string d = gApp.exedir + "\\res", p = d + "\\.nofont.bin";
    if (gh_font_bmp_ok(p)) return p;
    plat::mkdir(d.c_str());
    static const uint8_t hd[62] = { 0x42,0x4d,0x3e,0x00,0x08,0x00, 0,0,0,0, 0x3e,0,0,0, 0x28,0,0,0, 0,0x08,0,0, 0,0x08,0,0, 1,0, 1,0, 0,0,0,0, 0,0,0x08,0, 0xc4,0x0e,0,0, 0xc4,0x0e,0,0, 2,0,0,0, 2,0,0,0, 0,0,0,0, 0xff,0xff,0xff,0 };
    FILE * f = fopen(p.c_str(), "wb"); if (!f) { gh_log("WARN: cannot create blank font file: %s", p.c_str()); return p; }
    std::vector<uint8_t> z(65536, 0xff); bool ok = fwrite(hd, 1, 62, f) == 62; for (int i = 0; i < 8 && ok; i++) ok = fwrite(&z[0], 1, z.size(), f) == z.size();
    if (fclose(f) != 0) ok = false; if (!ok) plat::remove_file(p.c_str()); else gh_log("blank font file created: %s", p.c_str());
    return p;
}
static std::string gh_default_font_path(void) {    /* t855 (#1732): 게임 기본 한글 글꼴 = M갈무리 15 (kr_mg15) */
    std::string p = gh_res_font_path("kyuhachi_font"); if (gh_font_bmp_ok(p)) return p; std::string p0 = gh_res_font_path("pc98player_font"); if (gh_font_bmp_ok(p0)) return p0; std::string f; if (gh_any_font_bmp(&f)) return f; return gh_nofont_path(); }   /* t52g: 새 이름 → 옛 이름 → 아무 글꼴 */
static bool gh_font_guard(void) { if (gh_any_font_bmp(NULL)) return true; gh_log("WARN: 글꼴 BMP 없음 -> 막지 않고 빈 글꼴로 시작 (%s\\res\\fonts) [#500]", gApp.exedir.c_str()); gApp.note = phr_("res/fonts 에 anex86 형식 글꼴 BMP 를 넣어 주세요"); gApp.note_until = SDL_GetTicks() + 8000u; return true; }   /* #500: 막는 건 디스크 이미지가 없을 때뿐 */
static std::string gh_sha1_buf(const std::vector<uint8_t> & b) { prof::Sha1 s; if (!b.empty()) s.add(&b[0], b.size()); return s.hex(); }
static bool gh_read_all(const std::string & p, std::vector<uint8_t> & out) {
    FILE * f = plat::fopen_any_rb(p); if (!f) return false; fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET); if (n < 0) { fclose(f); return false; }
    out.resize((size_t)n); size_t r = n ? fread(&out[0], 1, (size_t)n, f) : 0; fclose(f); return r == (size_t)n;
}
static bool gh_write_all(const std::string & p, const std::vector<uint8_t> & b) { FILE * f = plat::fopen_any_wb(p); if (!f) return false; if (!b.empty()) fwrite(&b[0], 1, b.size(), f); fclose(f); return true; }
/* res\fonts\fonts.ini: 이름=sha1 (한 줄에 하나, ; 주석) — 가져올 때 해시가 맞으면 그 이름으로 등록 */
static std::string gh_font_name_for(const std::string & sha) {
    std::vector<uint8_t> b; if (!gh_read_all(gApp.exedir + "\\res\\fonts\\fonts.ini", b)) return std::string();
    std::string s((const char *)(b.empty() ? (const uint8_t *)"" : &b[0]), b.size()); size_t p = 0;
    while (p < s.size()) { size_t e = s.find('\n', p); if (e == std::string::npos) e = s.size(); std::string ln = s.substr(p, e - p); p = e + 1;
        while (!ln.empty() && (ln.back() == '\r' || ln.back() == ' ')) ln.pop_back(); if (ln.empty() || ln[0] == ';' || ln[0] == '#') continue;
        size_t q = ln.find('='); if (q == std::string::npos) continue; if (aw::lower(ln.substr(q + 1)) == sha) return ln.substr(0, q); }
    return std::string();
}
/* 작품 추가 때 한 번: 게임 폴더(또는 그 안 zip)에 font.bmp·anex86.bmp·2608_*.wav 가 보이면 해시를 확인해 res\ 로 복사. 같은 해시가 이미 있으면 건너뜀. 원본은 건드리지 않는다 */
/* K-171b: 안드·시험에서는 root\rhythm·root\fonts 에 쓴다(윈도 제품은 오늘과 동일). K-171b-fix: 권한 없으면 앱 쪽으로. */
static void gh_res_put(const std::string & from, const std::string & bn, const std::vector<uint8_t> & buf) {
    std::string lb = aw::lower(bn);
    const bool ku = khd::user_writable();
    std::string root = ku ? khd::root_for(gApp.exedir) : gApp.exedir + "\\res";
    if (lb.size() > 4 && lb.compare(lb.size() - 4, 4, ".wav") == 0) {
        if (lb.compare(0, 5, "2608_") != 0) return;
        aw::make_dir(root); std::string rd = ku ? khd::ujoin(root, "rhythm") : root + "\\rhythm"; aw::make_dir(rd); std::string dst = khd::ujoin(rd, lb); std::vector<uint8_t> old;
        if (gh_read_all(dst, old) && gh_sha1_buf(old) == gh_sha1_buf(buf)) { gh_log("자원 가져오기: 리듬 %s - 같은 해시가 이미 있음, 건너뜀", lb.c_str()); return; }
        if (gh_exists(dst)) { gh_log("자원 가져오기: 리듬 %s - 다른 파일이 이미 있어 덮어쓰지 않음 (%s)", lb.c_str(), from.c_str()); return; }
        if (gh_write_all(dst, buf)) gh_log("자원 가져오기: 리듬 %s → res\\rhythm\\%s (출처 %s)", lb.c_str(), lb.c_str(), from.c_str());
        return;
    }
    if (lb == "font.bmp" || lb == "anex86.bmp") {
        std::string sha = gh_sha1_buf(buf); aw::make_dir(root); std::string fd = ku ? khd::ujoin(root, "fonts") : root + "\\fonts"; aw::make_dir(fd);
        std::vector<std::string> fl; aw::list_dir(fd, fl, NULL);
        for (auto & f : fl) { std::string l = aw::lower(f); if (l.size() < 5 || l.compare(l.size() - 4, 4, ".bmp") != 0) continue; std::vector<uint8_t> o; if (gh_read_all(khd::ujoin(fd, f), o) && o.size() == buf.size() && gh_sha1_buf(o) == sha) { gh_log("자원 가져오기: 글꼴 %s - 같은 해시가 이미 있음(%s), 건너뜀", lb.c_str(), f.c_str()); return; } }
        std::string nm = gh_font_name_for(sha); if (nm.empty()) nm = "imp_" + sha.substr(0, 8);
        std::string dst = khd::ujoin(fd, nm + ".bmp"); if (gh_exists(dst)) { gh_log("자원 가져오기: 글꼴 %s - 이름 %s 이(가) 이미 다른 파일로 있어 건너뜀", lb.c_str(), nm.c_str()); return; }
        if (gh_write_all(dst, buf)) gh_log("자원 가져오기: 글꼴 %s → res\\fonts\\%s.bmp (sha1 %s, 출처 %s)", lb.c_str(), nm.c_str(), sha.c_str(), from.c_str());
    }
}
static void gh_res_import_dir(const std::string & dir) {
    static std::set<std::string> done; if (dir.empty() || !done.insert(aw::lower(dir)).second || !aw::dir_exists(dir)) return;
    std::vector<std::string> fl; aw::list_dir(dir, fl, NULL);
    for (auto & f : fl) {
        std::string l = aw::lower(f);
        if (l == "font.bmp" || l == "anex86.bmp" || (l.size() > 9 && l.compare(0, 5, "2608_") == 0 && l.compare(l.size() - 4, 4, ".wav") == 0)) { std::vector<uint8_t> b; if (gh_read_all(aw::join(dir, f), b)) gh_res_put(aw::join(dir, f), f, b); continue; }
        if (!aw::is_zip(f)) continue; std::string zp_ = aw::join(dir, f), err; zp::Zip z; if (!zp::open(zp_, z, &err)) continue;
        for (auto & e : z.e) { if (e.isdir || e.usize == 0 || e.usize > 8u * 1024 * 1024) continue; std::string bn = aw::base_of(e.name), lb = aw::lower(bn);
            bool want = lb == "font.bmp" || lb == "anex86.bmp" || (lb.size() > 9 && lb.compare(0, 5, "2608_") == 0 && lb.compare(lb.size() - 4, 4, ".wav") == 0); if (!want) continue;
            std::vector<uint8_t> b; std::string er; if (zp::extract(z, e, b, er)) gh_res_put(zp_ + "!" + e.name, bn, b); }
    }
}
static void gh_res_on_work(const std::string & dir) { gh_res_import_dir(dir); }
/* ------------------------------------------------------------------ 작품 프로필 (#230/#237): game.ini > 게임 DB(sha1) > 자동(원판 파일 구조) */
static KBD_KEYS gh_keyname(std::string n) {
    for (auto & c : n) c = (char)tolower((unsigned char)c);
    if (n.size() == 1) { if (n[0] >= 'a' && n[0] <= 'z') { static const KBD_KEYS L[26] = { KBD_a, KBD_b, KBD_c, KBD_d, KBD_e, KBD_f, KBD_g, KBD_h, KBD_i, KBD_j, KBD_k, KBD_l, KBD_m, KBD_n, KBD_o, KBD_p, KBD_q, KBD_r, KBD_s, KBD_t, KBD_u, KBD_v, KBD_w, KBD_x, KBD_y, KBD_z }; return L[n[0] - 'a']; }
        if (n[0] >= '0' && n[0] <= '9') { static const KBD_KEYS N[10] = { KBD_0, KBD_1, KBD_2, KBD_3, KBD_4, KBD_5, KBD_6, KBD_7, KBD_8, KBD_9 }; return N[n[0] - '0']; } }
    if (n == "enter" || n == "return") return KBD_enter; if (n == "space") return KBD_space; if (n == "esc" || n == "escape") return KBD_esc; if (n == "tab") return KBD_tab;
    if (n == "bs" || n == "backspace") return KBD_backspace; if (n == "del" || n == "delete") return KBD_delete; if (n == "up") return KBD_up; if (n == "down") return KBD_down;
    if (n == "left") return KBD_left; if (n == "right") return KBD_right; if (n == "caps" || n == "capslock") return KBD_capslock; if (n == "ctrl") return KBD_leftctrl;
    if (n == "shift") return KBD_leftshift; if (n == "kana") return KBD_kana; if (n == "pageup" || n == "rollup") return KBD_pageup; if (n == "pagedown" || n == "rolldown") return KBD_pagedown;
    if (n.size() == 2 && n[0] == 'f' && n[1] >= '1' && n[1] <= '9') { static const KBD_KEYS F[9] = { KBD_f1, KBD_f2, KBD_f3, KBD_f4, KBD_f5, KBD_f6, KBD_f7, KBD_f8, KBD_f9 }; return F[n[1] - '1']; }
    if (n == "f10") return KBD_f10;
    if (n.size() == 3 && n[0] == 'k' && n[1] == 'p' && n[2] >= '0' && n[2] <= '9') { static const KBD_KEYS KP[10] = { KBD_kp0, KBD_kp1, KBD_kp2, KBD_kp3, KBD_kp4, KBD_kp5, KBD_kp6, KBD_kp7, KBD_kp8, KBD_kp9 }; return KP[n[2] - '0']; }   /* K-358: tenkey names for bootkeys */
    if (n == "stop") return KBD_stop; if (n == "copy") return KBD_copy; if (n == "help") return KBD_help;
    return KBD_NONE;
}
static bool gh_parse_keys(const std::string & s, std::vector<GKey> & out) {
    for (auto & it : prof::split_list(s)) { size_t c = it.find(':'); if (c == std::string::npos) continue; KBD_KEYS k = gh_keyname(it.substr(c + 1)); if (k == KBD_NONE) continue; GKey g; g.at_ms = (unsigned)atoi(it.substr(0, c).c_str()); g.key = k; out.push_back(g); }
    return !out.empty();
}
/* t36cd: bootkeys=<ms>:<키이름>,<ms>:type=<글자들> — type= 은 글자마다 220ms 간격으로 눌러 쓴다. ~ = Enter, 지원 글자: a-z 0-9 공백 . - / \ (대문자는 소문자로) */
static KBD_KEYS gh_bk_char(char ch, bool & ok) {
    ok = true; char c = (char)tolower((unsigned char)ch);
    if (c >= 'a' && c <= 'z') return gh_keyname(std::string(1, c)); if (c >= '0' && c <= '9') return gh_keyname(std::string(1, c));
    if (c == ' ') return KBD_space; if (c == '~') return KBD_enter; if (c == '.') return KBD_period; if (c == '-') return KBD_minus; if (c == '/') return KBD_slash; if (c == '\\') return KBD_backslash;
    ok = false; return KBD_NONE;
}
static bool gh_parse_bootkeys(const std::string & s, std::vector<GKey> & out) { int stepn = 0; for (auto & it : prof::split_list(s)) { ++stepn;
        size_t c = it.find(':'); if (c == std::string::npos) continue; unsigned at = (unsigned)atoi(it.substr(0, c).c_str()); std::string rest = it.substr(c + 1);
        if (rest.compare(0, 5, "type=") == 0) { std::string tx = rest.substr(5); unsigned t = at; for (char ch : tx) { bool ok; KBD_KEYS k = gh_bk_char(ch, ok); if (!ok) continue; GKey g; g.at_ms = t; g.key = k; g.step = stepn; g.lab = tx; out.push_back(g); t += 220; } continue; }
        KBD_KEYS k = gh_keyname(rest); if (k == KBD_NONE) continue; GKey g; g.at_ms = at; g.key = k; g.step = stepn; g.lab = rest; out.push_back(g);
    }
    std::stable_sort(out.begin(), out.end(), [](const GKey & a, const GKey & b) { return a.at_ms < b.at_ms; });
    return !out.empty();
}
static void gh_list_dir(const std::string & dir, std::vector<std::string> & files, std::vector<std::string> * subdirs) {
    aw::list_dir(dir, files, subdirs);   /* r018: 와이드(UTF-16) API 로 열거 - 한글 폴더·파일 이름 */
}
static void gh_nk_load_once(void);
/* t43c (#330 C1): 설치 대상 호스트 폴더 훑기 — 깊이 2 까지 EXE/COM/BAT 중 설치기·압축 도구 이름을 뺀 것. 반환 = 개수, run/dirp = 하나 고를 때의 파일·폴더(루트면 빈칸) */
static int gh_scan_hdd(const std::string & root, std::string & run, std::string & dirp) {
    struct F { std::string d, n; uint64_t sz; }; std::vector<F> v;
    std::function<void(const std::string &, const std::string &, int)> rec = [&](const std::string & ph, const std::string & rel, int dep) {
        plat::find_a(ph + "\\*", [&](const plat::DirEnt & fd) -> bool {
        std::string n = fd.name; if (n == "." || n == "..") return true;
            if (fd.is_dir) { if (dep < 2) rec(ph + "\\" + n, rel.empty() ? n : rel + "\\" + n, dep + 1); return true; }
            std::string u; for (char c : n) u += (char)toupper((unsigned char)c); size_t d = u.find_last_of('.'); if (d == std::string::npos) return true; std::string x = u.substr(d + 1), st = u.substr(0, d);
            if (x != "EXE" && x != "COM" && x != "BAT") return true; if (prof::inst_rank(n) || prof::is_tool_stem(st) || st == "COMMAND" || st == "LHA" || st == "LHARC" || st == "UNLHA" || st == "LHX" || st == "DELETE" || st == "UNINST") return true;
            v.push_back({ rel, u, ((uint64_t)fd.size_hi << 32) | fd.size_lo }); return true; }); };
    rec(root, "", 0);
    if (v.size() > 1) { std::vector<F> b; for (auto & f : v) if (f.n.size() > 4 && f.n.substr(f.n.size() - 4) == ".BAT") b.push_back(f); if (b.size() == 1) { run = b[0].n; dirp = b[0].d; return 1; } }
    if (v.size() > 1) { std::vector<prof::RunEnt> ents; for (auto & f : v) if (f.d.empty()) { prof::RunEnt e; e.name = f.n; e.size = (uint32_t)f.sz; ents.push_back(e); }   /* t43r: 풀린(설치된) 폴더 루트에 실행 파일이 여럿이면 선택 규칙(dos_pick)으로 하나 고른다 */
        if (ents.size() > 1) { std::string pk = prof::dos_pick(ents, ""); if (!pk.empty()) { run = pk; dirp = ""; return 1; } } }
    if (v.size() >= 1) { run = v[0].n; dirp = v[0].d; } return (int)v.size();
}
/* K-326: 추가 DB 자리 - 게임 폴더\db(팩이 같이 들고 다님) → 앱 폴더\db → 사용자 폴더\db. 뒤가 이긴다. 폴더 안은 이름순(대소문자 무시) */
static std::vector<std::string> gh_xdb_extra_dirs(void);   /* K-330: 아래 정의 */
static std::string gh_xdb_gamefolder(void) {   /* 켤 때는 목록을 설정보다 먼저 만든다 → 아직 비어 있으면 settings.ini 에서 직접 읽는다 */
    if (!gApp.gamefolder_cli.empty()) return gApp.gamefolder_cli; if (!gApp.ui_.gamefolder.empty()) return aw::u8_to_acp(gApp.ui_.gamefolder);
    std::string r; if (FILE * f = fopen(gApp.cfgpath.c_str(), "rb")) { char ln[2048]; while (r.empty() && fgets(ln, sizeof ln, f)) if (strncmp(ln, "gamefolder=", 11) == 0) r = prof::trim(ln + 11); fclose(f); }
#if !defined(__ANDROID__)
    if (r == "games") return gApp.exedir + "\\games";   /* K-411 */
#endif
    return aw::u8_to_acp(r);
}
static std::vector<std::string> gh_xdb_paths(void) {
    std::vector<std::string> ds, out; { const std::string bi = gApp.exedir + "\\gamedb_ko.ini"; if (plat::exists(bi)) out.push_back(bi); }   /* K-347: 앱에 든 한글판 DB. 맨 앞 = 가장 약하다(db 폴더 파일의 빈칸 아닌 칸이 이긴다) */
    const std::string gf = gh_xdb_gamefolder(); if (!gf.empty()) {
        ds.push_back(aw::join(gf, "db"));
        /* K-404: 게임 폴더를 roms 로 잡고 그 안에 pc98 · pc88 이 나뉘어 있을 때 - 한 단계 아래의 db 도 읽는다 */
        std::vector<std::string> fs_, sb_; aw::list_dir(gf, fs_, &sb_); std::sort(sb_.begin(), sb_.end());
        for (auto & s_ : sb_) if (!s_.empty() && s_[0] != '_' && s_[0] != '.' && aw::lower(s_) != "db" && aw::lower(s_) != "saves") ds.push_back(aw::join(aw::join(gf, s_), "db"));
    }
    for (auto & d : gh_xdb_extra_dirs()) ds.push_back(aw::join(d, "db"));   /* K-330 */
    ds.push_back(gApp.exedir + "\\db"); { const std::string u = khd::user_sub(gApp.exedir, "db"); if (!u.empty()) ds.push_back(u); }
    std::set<std::string> seen;
    for (auto & d : ds) { if (!seen.insert(aw::ShaCache::hnorm(d)).second || !aw::dir_exists(d)) continue; std::vector<std::string> fs, sb; aw::list_dir(d, fs, &sb);
        std::sort(fs.begin(), fs.end(), [](const std::string & a, const std::string & b) { const std::string x = aw::lower(a), y = aw::lower(b); return x == y ? a < b : x < y; });
        for (auto & f : fs) if (f.size() > 4 && aw::lower(f.substr(f.size() - 4)) == ".ini") out.push_back(aw::join(d, f)); }
    {   /* K-373: 이름이 my_games.ini(대소문자 무시)인 파일만 전체 맨 끝으로 보낸다 (편집 툴 저장분이 팩보다 이기게). 그들끼리 차례와 나머지 차례는 그대로 */
        std::vector<std::string> head_, tail_;
        for (auto & p : out) (aw::lower(aw::base_of(p)) == "my_games.ini" ? tail_ : head_).push_back(p);
        if (!tail_.empty()) { out.swap(head_); out.insert(out.end(), tail_.begin(), tail_.end()); }
    }
    return out;
}
static std::string gh_xdb_key(void) { std::string k; for (auto & p : gh_xdb_paths()) k += p + "=" + aw::ListCache::fkey(p) + ";"; return k.empty() ? std::string("none") : aw::hex64(aw::fnv(k)); }
static void gh_xdb_load(void) {
    prof::XDb & X = prof::xdb(); X.clear();
    for (auto & p : gh_xdb_paths()) { const int g0 = X.games; const bool ok = X.load(p); if (ok && aw::base_of(p) == "gamedb_ko.ini" && X.bi_files == 0 && X.files == 1) { X.bi_files = 1; X.bi_games = X.games; } gh_log("extra DB: %s - %s, %d games", p.c_str(), ok ? "ok" : "nothing usable (skipped)", X.games - g0); }
    int hn = 0; { const std::string gf = gh_xdb_gamefolder(); if (!gf.empty()) hn = gApp.shacache.load_hint(gf); else gApp.shacache.hint.clear(); for (auto & d : gh_xdb_extra_dirs()) hn = gApp.shacache.load_hint(d, true); }
    gh_log("extra DB total: files=%d games=%d sha1=%d verified=%d unusable=%d, folder sha1 list=%d", X.files, X.games, (int)X.by.size(), X.verified, X.bad, hn);
}
/* 자동 등록이 적은 제목인가(= 폴더·파일 이름 또는 기본 DB 제목 그대로). 아니면 사람이 고친 것이므로 추가 DB 가 덮지 않는다 */
static bool gh_xdb_autotitle(std::map<std::string, std::string> & g, const std::string & dbtitle) {
    const std::string t = aw::lower(prof::trim(g["title"])); if (t.empty()) return true; if (g["auto"] != "1") return false;
    if (!dbtitle.empty() && t == aw::lower(prof::trim(dbtitle))) return true;
    std::vector<std::string> c; { const std::string fl = g["files"]; size_t a = 0; for (;;) { const size_t b = fl.find_first_of(",|", a); c.push_back(fl.substr(a, b == std::string::npos ? b : b - a)); if (b == std::string::npos) break; a = b + 1; } }
    for (const char * k : { "srcdir", "imgdir" }) { std::string s = g[k]; while (!s.empty() && (s.back() == '\\' || s.back() == '/')) s.pop_back(); if (!s.empty()) c.push_back(aw::base_of(s)); }
    for (auto & s : c) { if (s.empty()) continue; const std::string l = aw::lower(s); const size_t dot = l.find_last_of('.');
        if (t == l || (dot != std::string::npos && t == l.substr(0, dot)) || t == aw::lower(aw::stem_of(s)) || t == aw::lower(prof::trim(nk::strip_name(s))) || (dot != std::string::npos && t == aw::lower(aw::stem_of(s.substr(0, dot))))) return true; }
    if (!g["nk_gid"].empty()) for (auto & n : gApp.nk_.g) if (n.gid == g["nk_gid"]) { if (t == aw::lower(prof::trim(n.title))) return true; break; }
    return false;
}
static void gh_db_load_once(void) {
    if (gApp.db_loaded) return; gApp.db_loaded = true; gh_nk_load_once();
    if (prof::db_load(gApp.exedir + "\\gamedb.ini", gApp.db)) gh_log("gamedb.ini: %d games", (int)gApp.db.size()); else gh_log("gamedb.ini: none");
    gh_xdb_load();   /* K-326 */
}
/* id = 작품 폴더 이름(games\<id>) 또는 폴더 경로. 채워지는 것: p(디스크·부팅·자동키·제목·cycles·font·extra·덮어쓰기·패드), g_imgdir */
/* r019 (#247-6): 작품 폴더의 보조 zip(RetroArch.zip 등) 안에서 글꼴·사운드 롬·리듬 WAV 를 찾아 games\_zip\_aux\<키>\ 에 풀어 둔다.
   want = 찾을 파일 이름(대소문자 무시) · 빈칸이면 font.bmp/sound.rom/bios.rom/*.wav 전부. 돌려주는 값 = want 가 들어 있던 풀린 폴더(없으면 빈칸) · got 에 푼 파일 목록 */
static std::string gh_aux_extract(const std::vector<std::string> & dirs, const std::string & want, std::vector<std::string> * got) {
    std::string wl = aw::lower(aw::base_of(want)), found; std::set<std::string> seen;
    auto wanted = [&](const std::string & bn) { std::string b = aw::lower(bn); if (!wl.empty()) return b == wl; size_t d = b.find_last_of('.'); std::string x = d == std::string::npos ? "" : b.substr(d); return b == "font.bmp" || b == "sound.rom" || b == "bios.rom" || x == ".wav"; };
    for (auto & dir : dirs) {
        if (dir.empty() || !seen.insert(aw::lower(dir)).second || !aw::dir_exists(dir)) continue;
        std::vector<std::string> fl; aw::list_dir(dir, fl, NULL);
        for (auto & f : fl) {
            if (!aw::is_zip(f)) continue; std::string zp_ = aw::join(dir, f), err; zp::Zip z; if (!zp::open(zp_, z, &err)) continue;
            uint64_t zs = 0, zm = 0; aw::file_stat(zp_, zs, zm); std::string out = aw::join(aw::join(aw::join(gApp.exedir, "games"), "_zip"), "_aux"); aw::make_dir(aw::join(gApp.exedir, "games")); aw::make_dir(aw::join(aw::join(gApp.exedir, "games"), "_zip")); aw::make_dir(out);
            out = aw::join(out, aw::hex64(aw::fnv(aw::lower(zp_) + ":" + std::to_string(zs))).substr(0, 12)); bool made = false;
            for (auto & e : z.e) {
                if (e.isdir || !wanted(aw::base_of(e.name))) continue;
                if (!made) { aw::make_dir(out); made = true; }
                std::string bn = aw::sys_from_ini(aw::base_of(e.name)), dst = aw::join(out, bn); uint64_t sz = 0, mt = 0;
                if (!(aw::file_stat(dst, sz, mt) && sz == e.usize)) { std::vector<uint8_t> buf; std::string er; if (!zp::extract(z, e, buf, er)) { gh_log("WARN: 보조 zip %s: %s: %s", zp_.c_str(), e.name.c_str(), er.c_str()); continue; }
                    FILE * fo = fopen(dst.c_str(), "wb"); if (!fo) continue; if (!buf.empty()) fwrite(buf.data(), 1, buf.size(), fo); fclose(fo); }
                if (got) got->push_back(dst); if (!wl.empty() && aw::lower(bn) == wl && found.empty()) found = out;
            }
            if (!found.empty()) return found;
        }
    }
    return found;
}
/* hanacd: 폴더(UTF-8 경로)에 .cmd 가 하나라도 있나 — 편집 화면의 「슬롯 규칙」 항목을 켤지 정할 때 쓴다 */
static bool gh_dir_has_cmd(const std::string & d8) {
    if (d8.empty()) return false;
    std::vector<std::string> fl; gh_list_dir(aw::u8_to_acp(d8), fl, NULL);
    for (auto & f : fl) if (prof::ext_of(f) == ".cmd") return true;
    return false;
}
static const bool g_has_cmd_set = (g_has_cmd_fn = &gh_dir_has_cmd, true);
/* hanacd: 작품 폴더에 .cmd(np2kai "a.hdm" "b.hdi" "c.ccd") 가 있으면 슬롯을 그대로 따른다(game.ini·자동 판정보다 우선).
   * .cmd 가 여럿이면 파일명 정렬 첫 것, 안에 쓸 만한 파일이 하나도 없으면 다음 .cmd. 찾는 폴더 = 이미지 폴더 → 게임 폴더 → srcdir. */
/* t831 hanacd: .cue 보정 — BOM 제거 + FILE 이름을 폴더 안 실제 이름(대소문자 무시·하위 폴더 포함)으로 맞춘 사본을 saves 쪽에 만든다. 원본 폴더는 건드리지 않는다. */
static bool gh_cue_fix(const std::string & cue, const std::string & id, std::string & outp, std::string & note) {
    size_t sp = cue.find_last_of("\\/"); std::string dir = sp == std::string::npos ? std::string(".") : cue.substr(0, sp);
    std::vector<uint8_t> raw; if (!gh_read_all(cue, raw) || raw.empty()) { note = T("읽기 실패"); return false; }
    std::string txt((const char *)&raw[0], raw.size()); int nfix = 0, nmiss = 0;
    if (txt.size() >= 3 && (uint8_t)txt[0] == 0xEF && (uint8_t)txt[1] == 0xBB && (uint8_t)txt[2] == 0xBF) { txt.erase(0, 3); nfix++; }
    std::string out; size_t i = 0;
    while (i < txt.size()) {
        size_t e = txt.find('\n', i); std::string ln = e == std::string::npos ? txt.substr(i) : txt.substr(i, e - i); i = e == std::string::npos ? txt.size() : e + 1;
        while (!ln.empty() && (ln.back() == '\r')) ln.pop_back();
        size_t a = 0; while (a < ln.size() && (ln[a] == ' ' || ln[a] == '\t')) a++;
        if (ln.size() >= a + 5 && prof::lower_s(ln.substr(a, 4)) == "file" && (ln[a + 4] == ' ' || ln[a + 4] == '\t')) {
            size_t b = a + 4; while (b < ln.size() && (ln[b] == ' ' || ln[b] == '\t')) b++;
            std::string nm, rest;
            if (b < ln.size() && ln[b] == '"') { size_t q = ln.find('"', b + 1); if (q == std::string::npos) q = ln.size(); nm = ln.substr(b + 1, q - b - 1); rest = q < ln.size() ? ln.substr(q + 1) : std::string(); }
            else { size_t q = b; while (q < ln.size() && ln[q] != ' ' && ln[q] != '\t') q++; nm = ln.substr(b, q - b); rest = ln.substr(q); }
            std::vector<std::string> comp; { std::string c; for (char ch : nm) { if (ch == '\\' || ch == '/') { if (!c.empty()) comp.push_back(c); c.clear(); } else c += ch; } if (!c.empty()) comp.push_back(c); }
            std::string cur = dir; bool okp = !comp.empty();
            for (size_t k = 0; k < comp.size() && okp; k++) {
                std::vector<std::string> fl, sd; gh_list_dir(cur, fl, &sd); const std::vector<std::string> & L = (k + 1 < comp.size()) ? sd : fl; const std::string * h = NULL;
                for (auto & f : L) if (prof::lower_s(f) == prof::lower_s(comp[k])) { h = &f; break; }
                if (!h) okp = false; else cur += "\\" + *h;
            }
            if (okp) { out += ln.substr(0, a) + "FILE \"" + cur + "\"" + rest + "\n"; nfix++; continue; }
            nmiss++;
        }
        out += ln + "\n";
    }
    std::string d2 = gApp.savedir + "\\" + id; plat::mkdir(gApp.savedir.c_str()); plat::mkdir(d2.c_str()); outp = d2 + "\\cue_fixed.cue";
    std::vector<uint8_t> ob(out.begin(), out.end()); if (!gh_write_all(outp, ob)) { note = T("사본 쓰기 실패"); return false; }
    char nb[96]; snprintf(nb, sizeof nb, T("고친 줄 %d · 못 찾은 FILE %d"), nfix, nmiss); note = nb; return true;
}
/* K-330: 폴더 목록을 2초 기억 - 목록을 만들 때 한 폴더에 든 작품 수백 개가 같은 폴더를 저마다 다시 읽지 않게 */
static void gh_list_dir_c(const std::string & dir, std::vector<std::string> & files) {
    static std::string cd_; static unsigned ct_ = 0; static std::vector<std::string> cf_;
    if (cd_ != dir || SDL_GetTicks() - ct_ > 2000u) { cf_.clear(); gh_list_dir(dir, cf_, NULL); cd_ = dir; }
    ct_ = SDL_GetTicks(); files = cf_;
}
/* K-330: 「폴더 고르기」 로 넣은 폴더(db 폴더나 _sha1.tsv 가 있는 것)를 적어 둔다 → 게임 폴더와 똑같이 추가 DB 를 읽는다 */
static std::vector<std::string> gh_xdb_extra_dirs(void) {
    std::vector<std::string> r; char ln[2048];
    if (FILE * f = fopen((gApp.exedir + "\\xdb_dirs.txt").c_str(), "rb")) { while (fgets(ln, sizeof ln, f)) { std::string s = prof::trim(ln); if (!s.empty()) r.push_back(aw::u8_to_acp(s)); } fclose(f); }
    if (FILE * a = fopen((gApp.exedir + "\\android.ini").c_str(), "rb")) {   /* K-331: 안드로이드에서 예전에 「폴더 고르기」 로 넣어 둔 폴더(lib=)도 - 옛 판에서 올려 깐 사용자 */
        while (fgets(ln, sizeof ln, a)) if (strncmp(ln, "lib=", 4) == 0) { const std::string s = aw::u8_to_acp(prof::trim(ln + 4)); bool have = false; for (auto & x : r) if (aw::ShaCache::hnorm(x) == aw::ShaCache::hnorm(s)) have = true; if (!s.empty() && !have) r.push_back(s); }
        fclose(a); }
    return r;
}
static void gh_xdb_remember(const std::string & dir_sys) {
    if (dir_sys.empty() || (!aw::dir_exists(aw::join(dir_sys, "db")) && !plat::exists(aw::join(dir_sys, "_sha1.tsv")))) return;
    const std::string u = aw::acp_to_u8(dir_sys); for (auto & d : gh_xdb_extra_dirs()) if (aw::ShaCache::hnorm(aw::acp_to_u8(d)) == aw::ShaCache::hnorm(u)) return;
    FILE * f = fopen((gApp.exedir + "\\xdb_dirs.txt").c_str(), "ab"); if (f) { fprintf(f, "%s\n", u.c_str()); fclose(f); }
}
/* K-329: own = 이 작품의 파일(자동 등록의 files=). 주어지면 그 파일을 하나라도 가리키는 .cmd 만 이 작품 것으로 본다(한 폴더에 작품이 여럿일 때 남의 .cmd 가 걸리지 않게) */
static bool gh_apply_cmd(prof::Profile & q, const std::vector<std::string> & dirs, const std::string & imgdir, const std::vector<std::string> * own = NULL) {
    std::set<std::string> seen_;
    for (auto & d : dirs) {
        if (d.empty() || !seen_.insert(prof::lower_s(d)).second) continue;
        std::vector<std::string> fl, cm; gh_list_dir_c(d, fl);
        for (auto & f : fl) if (prof::ext_of(f) == ".cmd") cm.push_back(f);
        std::sort(cm.begin(), cm.end(), [](const std::string & a, const std::string & b) { return prof::lower_s(a) < prof::lower_s(b); });
        struct CC { std::string name; prof::CmdSlots cs; };
        std::vector<CC> all;
        for (auto & c : cm) {
            std::string txt; FILE * f = fopen((d + "\\" + c).c_str(), "rb"); if (!f) continue;
            char b[4096]; size_t n; while ((n = fread(b, 1, sizeof b, f)) > 0 && txt.size() < 65536) txt.append(b, n);
            fclose(f);
            if (txt.size() >= 3 && (uint8_t)txt[0] == 0xEF && (uint8_t)txt[1] == 0xBB && (uint8_t)txt[2] == 0xBF) txt.erase(0, 3);   /* t831: BOM */
            prof::CmdSlots cs = prof::cmd_parse(txt, fl);
            if (own) { auto in_ = [&](const std::vector<std::string> & v) { for (auto & x : v) { const std::string xl = prof::lower_s(aw::base_of(x)); for (auto & o : *own) if (prof::lower_s(o) == xl) return true; } return false; };
                if (!in_(cs.fd) && !in_(cs.hd) && !in_(cs.cd)) continue; }
            for (auto & dr : cs.dropped) gh_log(T(".cmd 토큰 무시: %s  [%s]"), dr.c_str(), c.c_str());   /* t831 */
            if (cs.fd.empty() && cs.hd.empty() && cs.cd.empty()) { gh_log(T(".cmd 무시(쓸 파일 없음): %s\\%s"), d.c_str(), c.c_str()); continue; }
            all.push_back({ c, cs });
        }
        /* K-181 5a: 가리키는 파일이 다 있는 .cmd 를 우선(이름순 중 첫 것). 그런 게 없으면 기존 대로(이름순 첫 것). */
        const CC * best = NULL;
        for (auto & cc : all) if (cc.cs.missing == 0) { best = &cc; break; }
        if (!best && !all.empty()) best = &all[0];
        if (all.size() > 1 && best) gh_log(T(".cmd 후보 %d개 중 '%s' 선택 (빠진 파일 %d개)"), (int)all.size(), best->name.c_str(), (int)best->cs.missing);
        if (!best) continue;
        {
            const std::string & c = best->name; const prof::CmdSlots & cs = best->cs;
            q.kv["cmdfile"] = c;   /* 메뉴가 「.cmd 있음」을 알 수 있게 - 쓰든 안 쓰든 기록 */
            if (q.kv.count("slot_rule") && q.kv["slot_rule"] == "ini") {   /* 사용자가 game.ini 규칙을 골랐다 */
                q.kv["slot_rule_eff"] = "ini"; gh_log(T("슬롯 규칙: ini (.cmd %s 가 있으나 사용자가 ini 규칙을 골라 건너뜀)"), c.c_str()); return false; }
            q.kv["slot_rule_eff"] = "cmd";
            for (auto & x : q.disk) x.clear(); q.swap.clear(); q.kv.erase("cd"); q.kv.erase("keys");
            for (size_t i = 0; i < cs.fd.size(); i++) { if (i < 2) q.disk[i] = cs.fd[i]; else q.swap.push_back(cs.fd[i]); }
            for (size_t i = 0; i < cs.hd.size() && i < 2; i++) q.disk[2 + i] = cs.hd[i];
            if (!cs.cd.empty()) q.kv["cd"] = cs.cd[0];
            q.bootletter = !cs.fd.empty() ? 'A' : (!cs.hd.empty() ? 'C' : q.bootletter);
            if (d != imgdir) q.kv["srcdir"] = d;
            q.reason += " + .cmd " + c;
            gh_log(T("슬롯 규칙: cmd - .cmd 적용: %s\\%s -> FD %d · HDD %d · CD %d"), d.c_str(), c.c_str(), (int)cs.fd.size(), (int)cs.hd.size(), (int)cs.cd.size());
            return true;
        }
    }
    return false;
}
/* K-408: 이 작품의 추가 DB btn_* 줄. 메뉴의 버튼 화면이 처음 값을 보이는 데만 쓴다(폴더마다 한 번 찾아 둔다) */
static const std::map<std::string, std::string> & gh_xdb_paddef(const std::string & dir) {
    static std::map<std::string, std::map<std::string, std::string> > memo; auto im = memo.find(dir); if (im != memo.end()) return im->second;
    std::map<std::string, std::string> & r = memo[dir]; gh_db_load_once(); if (prof::xdb().by.empty()) return r;
    std::vector<std::string> hs; prof::Ini gi; if (prof::ini_load(dir + "\\game.ini", gi) && gi.count("game") && gi["game"].count("sha1s")) hs = prof::split_list(gi["game"]["sha1s"]);
    if (hs.empty()) { std::vector<std::string> fs; gh_list_dir(dir, fs, NULL); for (auto & f : fs) if (aw::img_ext(f)) { const std::string fp = aw::join(dir, f); uint64_t sz = 0, mt = 0; if (aw::file_stat(fp, sz, mt) && sz && sz < (96ull << 20)) hs.push_back(gApp.shacache.sha1(fp)); } }
    if (!prof::orig_set(hs)) for (auto & h : hs) if (const prof::XDb::Ent * x = prof::xdb().find(h)) { for (auto & kv : x->pad) if (kv.first.compare(0, 4, "btn_") == 0) r[kv.first] = kv.second; break; }
    return r;
}
/* Windows 98 games: Windows only for now. On Android they are left out of the list and do not start (KH_NOW98=1 tries that on Windows). */
static bool gh_w98_here(void) {
    if (!KH_OTHER_MACHINES) return false;   /* K-421 */
#if defined(__ANDROID__)
    return false;
#else
    static const bool no = getenv("KH_NOW98") != NULL; return !no;
#endif
}
static bool gh_w98_kv(const std::map<std::string, std::string> & kv) { if (!KH_OTHER_MACHINES) return false;   /* K-421 */ auto it = kv.find("w98"); return it != kv.end() && it->second == "1"; }
/* K-420: a file started directly keeps its disk copy in saves\\<file name>. Another folder can hold another game's file of the same name (disk1.hdi): then the copy there is not ours.
 * origin.ini says which file a copy was made from. Not ours = that file is still there, is not this one, and has other contents. Then <file name>-<mark of this folder> is used, and from then on always.
 * Moved or renamed folders, copies without a record and the same disk in two places keep the plain name, as before. */
static std::string gh_direct_home(const std::string & bn, const std::string & imgdir, const std::vector<std::string> & disks) {
    std::string par = imgdir; for (auto & c : par) if (c == '\\') c = '/'; while (!par.empty() && par.back() == '/') par.pop_back();
    char h[16]; snprintf(h, sizeof h, "%06llx", (unsigned long long)(aw::fnv(par) & 0xffffffull)); const std::string own = bn + "-" + h; if (aw::dir_exists(gApp.savedir + "\\" + own)) return own;
    std::vector<std::string> names(1, bn); for (auto & d : disks) if (!d.empty()) names.push_back(aw::base_of(d));
    FILE * f = fopen((gApp.savedir + "\\" + bn + "\\disk\\origin.ini").c_str(), "rb"); if (!f) return bn; bool other = false; std::vector<char> b(4096);
    while (!other && fgets(b.data(), (int)b.size(), f)) { std::string l = b.data(); const size_t q = l.find('\t'), e = q == std::string::npos ? q : l.find('\t', q + 1); if (e == std::string::npos) continue; const std::string nm = l.substr(0, q), was = l.substr(q + 1, e - q - 1); bool mine = false; for (auto & n : names) if (n == nm) mine = true; if (!mine) continue;
        std::string x = was, y = aw::join(imgdir, nm); for (auto & c : x) if (c == '\\') c = '/'; for (auto & c : y) if (c == '\\') c = '/'; if (x == y) { other = false; break; }   /* made from this very file */
        uint64_t s1 = 0, m1 = 0, s2 = 0, m2 = 0; if (!aw::file_stat(was, s1, m1) || !aw::file_stat(aw::join(imgdir, nm), s2, m2)) continue; other = s1 != s2 || gApp.shacache.sha1(was) != gApp.shacache.sha1(aw::join(imgdir, nm)); }
    fclose(f); if (other) gh_log("direct start: saves\\%s belongs to a file of the same name in another folder, using %s", bn.c_str(), own.c_str()); return other ? own : bn;
}
static bool gh_profile(const std::string & id, GProfile & p, bool quick = false) {
    p = GProfile();
    gh_db_load_once();
    bool path = id.find('\\') != std::string::npos || id.find('/') != std::string::npos || id.find(':') != std::string::npos;
    std::string dir = path ? id : (mim::is_tool_id(id) ? gApp.exedir + "\\tools\\" + id : gApp.exedir + "\\games\\" + id);   /* K-049: tools\ kind=tool */
    std::vector<std::string> files, subs; gh_list_dir(dir, files, &subs);
    /* K-184 #9: 위치 인자가 단일 이미지 파일이면 그 파일 한 장으로 (폴더 취급 → 실패 → 메뉴이던 것).
     * imgdir = 부모 폴더, files = 그 파일. game.ini 해석·등록 매칭은 부모 폴더 기준으로 그대로. */
    if (path && files.empty() && !aw::dir_exists(dir)) { size_t sl = dir.find_last_of("\\/"); std::string bn = sl == std::string::npos ? dir : dir.substr(sl + 1);
        uint64_t fsz = 0, fmt_ = 0; (void)fmt_;
        if (aw::file_stat(dir, fsz, fmt_) && aw::img_ext(bn)) { dir = (sl == std::string::npos) ? "." : dir.substr(0, sl); files.clear(); files.push_back(bn); subs.clear(); } }
    prof::Ini gi; bool have_ini = prof::ini_load(dir + "\\game.ini", gi) && gi.count("game");
    std::string imgdir = dir;
    if (have_ini && gi["game"].count("imgdir")) { std::string r = aw::sys_from_ini(gi["game"]["imgdir"]); imgdir =(r.size() > 1 && (r[1] == ':' || r[0] == '/')) ? r : gApp.exedir + "\\" + r; files.clear(); gh_list_dir_c(imgdir, files); }
    if (!have_ini && files.empty()) { gh_log("profile '%s': 폴더 없음/비어 있음 (%s)", id.c_str(), dir.c_str()); return false; }
    std::vector<std::string> own_;
    if (have_ini && gi["game"].count("auto") && gi["game"]["auto"] == "1" && gi["game"].count("files")) {   /* K-154: 자동 등록 작품은 files= 의 파일만 본다 (한 폴더에 작품이 많을 때 작품마다 전부 읽던 것) */
        const std::string fl = gi["game"]["files"]; std::vector<std::string> want; size_t b = 0; bool ok = true;
        for (;;) { const size_t e = fl.find_first_of("|,", b); const std::string t = aw::sys_from_ini(fl.substr(b, e == std::string::npos ? std::string::npos : e - b)); if (!t.empty()) { bool have = false; for (auto & f : files) if (f == t) { have = true; break; } if (!have) { ok = false; break; } want.push_back(t); } if (e == std::string::npos) break; b = e + 1; }
        if (ok && !want.empty()) { files.swap(want); own_ = files; }   /* K-329: 폴더에 .cmd 가 있어도 좁힌다 - .cmd 는 gh_apply_cmd 가 자기 파일을 가리킬 때만 쓴다 */
    }
    std::vector<prof::ImgInfo> imgs;
    for (auto & f : files) {
        std::string lf = f; for (auto & c : lf) c = (char)tolower((unsigned char)c);
        if (lf == "game.ini" || (lf.size() > 4 && (lf.substr(lf.size() - 4) == ".bmp" || lf.substr(lf.size() - 4) == ".txt" || lf.substr(lf.size() - 4) == ".png"))) continue;
        prof::ImgInfo i = prof::probe(aw::join(imgdir, f));   /* K-154: 등록 때와 같은 경로 표기 - 안드에서 같은 이미지를 두 번 해시하던 것 */
        if (i.fmt == prof::F_UNKNOWN || i.fmt == prof::F_NOTIMG) continue;
        if (!quick && i.size < (96ull << 20)) i.sha1 = gApp.shacache.sha1(i.path);
        prof::probe_boot(i); imgs.push_back(i);
    }
    prof::Profile q = prof::resolve(dir, imgs, gApp.db, id);
    if (have_ini && !prof::xdb().by.empty()) {   /* K-326 */
        auto & G = gi["game"]; bool hit = false; for (auto & kv : q.kv) if (kv.first.compare(0, 4, "__x.") == 0) { hit = true; break; }
        if (!hit) { bool big = false; for (auto & i : imgs) if (i.sha1.empty()) big = true;   /* 96MB 넘는 이미지는 여기서 해시하지 않는다 - 등록 때 적어 둔 sha1s 로 */
            if (big && !q.kv.count("__orig") && !prof::orig_set(prof::split_list(G["sha1s"]))) for (auto & h : prof::split_list(G["sha1s"])) if (const prof::XDb::Ent * x = prof::xdb().find(h)) { prof::xdb_meta(q, *x); hit = true; for (auto & kv : x->run) if (kv.first.compare(0, 8, "special_") == 0 && !q.kv.count(kv.first)) q.kv[kv.first] = kv.second; prof::special_apply(q, false); } }
        if (hit) { std::string bt; for (auto & i : imgs) { if (i.sha1.empty() || !bt.empty()) continue; for (auto & d : gApp.db) for (auto & m : d.media) if (m.second.find(i.sha1) != std::string::npos && d.g.count("title")) bt = d.g.find("title")->second; }
            if (!gh_xdb_autotitle(G, bt)) q.kv["__xhand"] = "1"; } }
    { std::vector<std::string> cd_; cd_.push_back(imgdir); if (dir != imgdir) cd_.push_back(dir);
      if (q.kv.count("srcdir") && !q.kv["srcdir"].empty()) cd_.push_back(aw::sys_from_ini(q.kv["srcdir"]));
      gh_apply_cmd(q, cd_, imgdir, own_.empty() ? NULL : &own_); }   /* hanacd: .cmd 가 있으면 최우선 */
    for (auto & dk : q.disk) dk = aw::sys_from_ini(dk);          /* game.ini 는 UTF-8 - 시스템 문자열로 */
    for (auto & sw : q.swap) sw = aw::sys_from_ini(sw);
    if (q.kv.count("srcdir")) q.kv["srcdir"] = aw::sys_from_ini(q.kv["srcdir"]);
    if (!q.dbhit_title.empty() && !q.kv.count("dbhit")) q.kv["dbhit"] = q.dbhit_title;
    gApp.pst_id = path ? id.substr(id.find_last_of("\\/") + 1) : id; if (!q.id.empty() && have_ini) gApp.pst_id = q.id; if (path && gApp.pst_id.find_first_of("\\/:") != std::string::npos) gApp.pst_id = gApp.pst_id.substr(gApp.pst_id.find_last_of("\\/:") + 1); if (path && gApp.pst_id == id.substr(id.find_last_of("\\/") + 1) && !quick) gApp.pst_id = gh_direct_home(gApp.pst_id, imgdir, q.disk);   /* K-420: resolve() was given the whole path as the id; it names folders under saves */
    if (!q.id.empty() && !have_ini && q.src == "DB") gApp.pst_id = path ? gApp.pst_id : id;   /* 슬롯·로그 폴더 이름은 폴더 이름을 유지(저장 호환) */
    gApp.pst_pool.push_back(gApp.pst_id); p.id = gApp.pst_pool.back().c_str(); p.title = q.title.empty() ? gApp.pst_id : q.title; p.engine = q.engine; p.src = q.src; p.reason = q.reason;
    for (int i = 0; i < 4; i++) { if (q.disk[i].empty()) { p.disk[i] = NULL; } else { gApp.pst_pool.push_back(q.disk[i]); p.disk[i] = gApp.pst_pool.back().c_str(); } }
    p.bootletter = q.bootletter; p.swap = q.swap; p.install_required = q.install_required; p.imgdir = imgdir;
    p.ov = q.ov; p.pad = q.pad; p.kv = q.kv; p.pad_def = q.pad_def;
    if (q.kv.count("cycles")) p.cycles = q.kv["cycles"]; if (q.kv.count("font")) p.font = aw::sys_from_ini(q.kv["font"]); if (q.kv.count("extra")) p.extra = q.kv["extra"];   /* K-018j2: disk/swap/srcdir/cd와 같이 UTF-8→시스템 문자열 (kv font= 한글 절대경로가 변환 없이 fopen에 못 읽히던 것을 고침. K-029c 코드 확정) */
    if (q.kv.count("never_map")) p.never_map = q.kv["never_map"];
    if (q.kv.count("keys")) gh_parse_keys(q.kv["keys"], p.keys);
    if (q.kv.count("bootkeys")) gh_parse_bootkeys(q.kv["bootkeys"], p.bootkeys);
    /* K-131: a folder outside games\ (Android: public games folder) may carry its own game.ini; the auto entry in games\<id> has no cd= for HDD+CD sets */
    if (!q.kv.count("cd") && imgdir != dir) { prof::Ini ui; if (prof::ini_load(imgdir + "\\game.ini", ui) && ui.count("game") && ui["game"].count("cd") && ui["game"]["cd"] != "-") {
        q.kv["cd"] = ui["game"]["cd"]; gh_log("profile '%s': cd= from the image folder game.ini: %s", id.c_str(), q.kv["cd"].c_str()); } }
    {   /* K-181 5b 증거: 이 게임에만 들어간 per-game cpu 설정 */
        auto xi = q.kv.find("extra"); if (xi != q.kv.end()) { std::string xl = xi->second; for (auto & ch : xl) ch = (char)tolower((unsigned char)ch);
            if (xl.find("segment") != std::string::npos) gh_log("profile '%s': per-game extra (this game only, global default unchanged): %s", id.c_str(), xi->second.c_str()); }
    }
    if (q.kv.count("cd")) { p.cd = aw::sys_from_ini(q.kv["cd"]); if (!p.cd.empty() && !(p.cd.size() > 1 && p.cd[1] == ':') && p.cd[0] != '\\' && p.cd[0] != '/') p.cd = imgdir + "\\" + p.cd;
      if (q.kv.count("srcdir") && !plat::exists(p.cd)) { std::string alt = q.kv["srcdir"] + "\\" + p.cd.substr(p.cd.find_last_of("\\/") + 1); if (plat::exists(alt)) p.cd = alt; } }   /* hanacd: .cmd 가 다른 폴더에 있을 때 */
    if (q.kv.count("autoexec")) p.autoexec = aw::sys_from_ini(q.kv["autoexec"]);
    if (!quick) gh_log("profile '%s' [%s] 제목='%s' 부팅=%c A=%s B=%s C=%s D=%s swap=%d keys=%d cycles=%s font=%s cd=%s bootkeys=%d | %s", id.c_str(), p.src.c_str(), p.title.c_str(), p.bootletter, p.disk[0] ? p.disk[0] : "-", p.disk[1] ? p.disk[1] : "-", p.disk[2] ? p.disk[2] : "-", p.disk[3] ? p.disk[3] : "-", (int)p.swap.size(), (int)p.keys.size(), p.cycles.c_str(), p.font.c_str(), p.cd.empty() ? "-" : p.cd.c_str(), (int)p.bootkeys.size(), p.reason.c_str());
    return true;
}

/* K-342: 특별 설정 상태. -1 없는 게임 · 0 안 씀 · 1 씀 · 2 아직 안 고름(씀으로 돈다). note = 지금 언어의 설명. 프로필을 다시 읽으므로 한 번 읽은 값은 외워 두고, drop=true 면 잊는다. */
static int gh_special(const std::string & id, std::string * note, bool drop = false) {
    struct S { int st; std::string n[3]; }; static std::map<std::string, S> memo_;
    if (drop) { memo_.erase(id); return -1; } if (id.empty() || (id.size() > 7 && id.compare(0, 7, "direct-") == 0)) return -1;
    auto it = memo_.find(id);
    if (it == memo_.end()) { S s; s.st = -1; const std::string keep_ = gApp.pst_id; GProfile p;   /* 게임 중에도 부르므로 저장 폴더 이름은 되돌려 둔다 */
        if (gh_profile(id, p) && p.kv.count("__sp")) { s.st = p.kv.count("__sp.ask") ? 2 : p.kv["__sp.on"] == "1" ? 1 : 0; s.n[0] = p.kv["__sp.note"]; s.n[1] = p.kv["__sp.note_en"]; s.n[2] = p.kv["__sp.note_jp"]; }
        gApp.pst_id = keep_; it = memo_.insert(std::make_pair(id, s)).first; gh_log("K342 special '%s' state=%d", id.c_str(), s.st); }
    if (note) { const int l = gApp.ui_.lang; *note = l == 1 && !it->second.n[1].empty() ? it->second.n[1] : l == 2 && !it->second.n[2].empty() ? it->second.n[2] : std::string(phr_(it->second.n[0].c_str())); }
    return it->second.st;
}
/* K-342: 시작 문턱 — 특별 설정이 있는데 아직 안 고른 게임이면 묻는 창을 띄우고 false. 고르면 같은 시작 요청이 다시 온다. */
static bool gh_special_gate(ui::Ui & U, const ui::Act & a) {
    if (a.game < 0 || a.game >= (int)U.games.size()) return true;
    std::string n; if (gh_special(U.games[a.game].id, &n) != 2) return true;
    U.special_open(a, n); return false;
}

/* #451 step 1: pre-flight. Every disk / CD image the chosen work needs must open; otherwise stay in the menu and say why (same slot as gh_font_guard). */
/* screen phrase via the phrase table (key = original Korean text); thin wrapper so the T11 literal check sees keyed phrases */
/* T() 는 text/kh_phrase.h 로 옮김 (t831) */
static bool gh_disk_guard(const std::string & id) {
    GProfile p; if (id.empty() || !gh_profile(id, p, true)) return true;   /* unknown profile: the normal path reports it */
    std::string dir = gApp.imgdir_given ? gApp.imgdir : (p.imgdir.empty() ? gApp.imgdir : p.imgdir);
    std::vector<std::string> need;
    for (int i = 0; i < 4; i++) if (p.disk[i]) need.push_back(p.disk[i][0] && p.disk[i][1] == ':' ? std::string(p.disk[i]) : dir + "\\" + p.disk[i]);
    for (auto & sw : p.swap) need.push_back(dir + "\\" + sw);
    if (!p.cd.empty()) need.push_back(p.cd);
    for (auto & path : need) {
        size_t b0 = path.find_last_of("\\/"); std::string nm0 = b0 == std::string::npos ? path : path.substr(b0 + 1);
        { FILE * wf = fopen((gApp.savedir + "\\" + id + "\\disk\\" + nm0).c_str(), "rb"); if (wf) { fclose(wf); continue; } }   /* t601: 작업 사본이 있으면 원본이 없어도 시작(사본 우선) */
        FILE * f = fopen(path.c_str(), "rb"); if (f) { fclose(f); continue; }
        int e = errno; std::string nm = nm0;
        std::string why = e == ENOENT ? T("파일이 없습니다") : (e == EACCES ? T("열 권한이 없습니다") : T("열지 못했습니다"));
        gh_log("ERROR: disk preflight failed -> start blocked: %s (errno=%d)", path.c_str(), e);
        std::string msg = e == ENOENT ? std::string(T("원본 이미지가 없습니다: ")) + aw::acp_to_u8(path) : std::string(T("디스크를 열 수 없습니다: ")) + aw::acp_to_u8(nm) + " (" + why + ")";
        gApp.note = msg; gApp.note_until = SDL_GetTicks() + 8000u; gh_osd(msg, 8000); return false;
    }
    return true;
}
/* t601 (#544): 「원본 디스크로 초기화」는 원본이 있어야 한다 — 없으면 사본을 건드리지 않고 없는 경로를 돌려준다 */
static bool gh_orig_present(const std::string & id, std::string & missing) {
    GProfile p; if (id.empty() || !gh_profile(id, p, true)) return true;
    std::string dir = gApp.imgdir_given ? gApp.imgdir : (p.imgdir.empty() ? gApp.imgdir : p.imgdir);
    std::vector<std::string> need;
    for (int i = 0; i < 4; i++) if (p.disk[i]) need.push_back(p.disk[i][0] && p.disk[i][1] == ':' ? std::string(p.disk[i]) : dir + "\\" + p.disk[i]);
    for (auto & sw : p.swap) need.push_back(dir + "\\" + sw);
    for (auto & path : need) { FILE * f = fopen(path.c_str(), "rb"); if (f) { fclose(f); continue; } missing = path; return false; }
    return true;
}

/* t51a (#878 묶음 2): 창 안 전환 — 일시정지 메뉴 「다음 단계」·「메인 메뉴로」 가 창·프로세스를 닫지 않고 같은 창에서 디스크를 바꿔 리셋한다. 실패하면 현행 재실행 경로(폴백, 설계_창안전환_874.md §9) */
static void gh_apply_settings(const ui::Settings & s, bool vol);


