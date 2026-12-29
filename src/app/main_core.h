extern "C" void kh_avs_config(int hle, int vol);   /* K-129: pc98_fm_K127.cpp */
/* app/main_core.h -- S9c: main() steps J-L: config, device init, run loop. Bodies moved unchanged from gensei_host.cpp main (as of t54u). Included in place before main; single translation unit. */
#include "settings/kh_mimpi.h"   /* K-049: tool C:/D: mounts */
#include "app/kh_datadir.h"  /* K-171b: rhythm/user 폴더 선택 (1단계 경로 층) */
#include "app/kh_g01_overlay_c.h"   /* K-029c: G01/G05 폰트 오버레이 (원본 읽기만, 캐시 사본을 font=에) */
#include "app/kh_g02_overlay_c.h"   /* K-041R-s4: G02 12게임 별도 묶음 (K030i 2068칸). G01 DB에 섞지 않음 */
#include "app/kh_font_src_c.h"   /* K-068: 글꼴 출처 판정 한 벌 (시작 토스트 + 「이 작품」 공용) */
static void khf_toast(const char *key) {   /* K-068: 글꼴 출처 토스트 (기존 OSD 방식 재사용, 8초). 다른 안내가 이미 있으면 로그만 남긴다 */
    if (!key || !*key) return;
    gh_log("K068 font toast: %s", key);
    if (gApp.osd.empty()) gh_osd(T(key), 8000);
}
static std::string khf_work_line(const std::string &id, const std::string &dir, const std::vector<std::string> &fds) {   /* K-068: 「이 작품」 한 줄. 부팅과 같은 판정(실제 프로필 disk[0..3]+swap 의 이름표 + 짝bmp 탐색, 공용 khfsrc). 조용함이면 빈 문자열. 1500ms 캐시 */
    static std::string lk_; static unsigned lt_ = 0; static khfsrc::Kind lk2_ = khfsrc::SILENT; static bool have_ = false;
    unsigned now_ = SDL_GetTicks();
    if (have_ && id == lk_ && now_ - lt_ < 1500u) return lk2_ == khfsrc::SILENT ? std::string() : T(khfsrc::toast_key_of(lk2_));
    khfsrc::Kind k = khfsrc::SILENT;
    GProfile pr_;
    if (!id.empty() && gh_profile(id, pr_, true)) {
        std::vector<std::string> nm; nm.push_back(id); nm.push_back(dir);
        for (size_t i = 0; i < fds.size(); i++) nm.push_back(fds[i]);
        for (int di = 0; di < 4; di++) if (pr_.disk[di] && *pr_.disk[di]) nm.push_back(pr_.disk[di]);
        std::vector<std::string> bb(nm);
        for (size_t i = 0; i < pr_.swap.size(); i++) bb.push_back(pr_.swap[i]);
        std::string gid = (pr_.id && *pr_.id) ? (gApp.exedir + "\\games\\" + std::string(pr_.id)) : std::string();
        khfsrc::Sidecar sc = khfsrc::find_sidecar(bb, pr_.imgdir, gid);
        k = khfsrc::kind_of(khfsrc::fam_g01(nm), khfsrc::fam_g02(nm), !sc.path.empty());
    }
    lk_ = id; lt_ = now_; lk2_ = k; have_ = true;
    if (k == khfsrc::SILENT) return std::string();
    return T(khfsrc::toast_key_of(k));
}
static void gh_font_badsize_note(const std::string & p) {   /* K-372: 이름은 맞는데 크기만 틀린 옆 글꼴 알림 */
    gh_log("K372 sidecar font wrong size, not used: %s", p.c_str());
    gApp.note = phr_("옆의 글꼴 파일은 크기가 달라 쓰지 못했습니다 (524,350바이트여야 함)");
    gApp.note_until = SDL_GetTicks() + 12000u;
}
/* K-420: which font this game gets, as a config string. One place for the start, for a switch inside the window and for the check after a load. */
static std::string g_font_path;   /* the font file the core has now */
static std::string gh_font_path_of(const std::string & c) { const char * k = "anex86 font="; size_t p = c.find(k); if (p == std::string::npos) return std::string(); p += strlen(k); const size_t e = c.find('\n', p); return c.substr(p, e == std::string::npos ? e : e - p); }
static std::string gh_font_conf() {
            std::string c;
            { auto kv_ = [&](const char * k) { auto it = gApp.prof_.kv.find(k); return it == gApp.prof_.kv.end() ? std::string("-") : it->second; }; gh_log("FONTKIND kind=%s from=%s lang_eff=%s orig=%s/%s src=%s dbid=%s reads_ko=%d", kv_("font_kind").c_str(), kv_("font_kind_src").c_str(), kv_("lang_eff").c_str(), kv_("__orig").c_str(), kv_("__origall").c_str(), gApp.prof_.src.c_str(), kv_("dbid").c_str(), prof::kh_reads_ko() ? 1 : 0); }   /* K-420 */
            {   /* r020 (#247정정): 글꼴은 이름(kr_shinsun · kr_gulim · kr_dotum · jp_default → res\fonts\<이름>.bmp)으로 지정한다. 옛 파일 경로 지정도 읽는다. 보조 zip 은 더 뒤지지 않는다 */
                auto ex = [](const std::string & p) { return plat::exists_any(p); };   /* K-018j2: kv font= 한글 절대경로(UTF-8/ACP)도 와이드로 확인 */
                std::string f0 = gApp.prof_.font; bool soft = false;
                { auto fk = gApp.prof_.kv.find("font_kind");   /* t39 (#290/#291): 항목의 font= > 목록 기본 - 원판(jp)은 jp 글꼴, 한글판은 번들 한글(또는 설정에서 고른 같은 묶음 글꼴) */
                  if (f0.empty() && fk != gApp.prof_.kv.end() && fk->second == "jp") { f0 = gApp.ui_.font_jp.empty() ? std::string("jp_default") : gApp.ui_.font_jp; soft = true; }   /* 4963: jp 기본 = jp_maruminya(JIS 배치). 없으면 아래 soft 폴백이 번들 기본으로 */
                  else if (f0.empty() && fk != gApp.prof_.kv.end() && fk->second == "kr" && !gApp.ui_.font_kr.empty()) { f0 = gApp.ui_.font_kr; soft = true; }
                  else if (f0.empty() && fk != gApp.prof_.kv.end() && fk->second == "kr") { auto fw = gApp.prof_.kv.find("__x.font_weight");   /* K-399: 겹쳐 찍는 게임과 모르는 게임은 보통 굵기(kyuhachi_font), 한 번만 찍는 것을 본 게임만 굵게. 고른 글꼴이 있으면 위에서 이미 끝남 */
                    if (fw != gApp.prof_.kv.end() && fw->second == "bold" && ex(gh_res_font_path("kr_tangba_bold"))) { f0 = "kr_tangba_bold"; soft = true; } } }
                /* K-036: 폰트 참조 순서 개편 (슨상 방향: 게임 폴더 전용 폰트 우선, 한줌팩 pc98-fonts 구조에 기대지 않음).
                 * 1) 게임 이미지와 같은 폴더·같은 이름의 .bmp 있으면 그걸 바탕
                 * 2) 없으면 우리 기본 폰트(gh_default_font_path) 바탕
                 * 3) DB 배치(G01 등) 있으면 바탕 위 한글 칸에 우리 글자 덮기 → 캐시 사본 → font=
                 * 4) DB 배치 없으면: 옆 bmp 있으면 그 원본 그대로, 없으면 기본 폰트.
                 * sidecar 판정: disk[0..3]+swap 베이스명의 같은 줄기 .bmp 를 imgdir → games/<id> → disk 자체 폴더 순으로 확인. */
                /* K-068: 이름표(이름 규칙 한 벌) + 짝bmp 탐색 (공용 khfsrc). */
                std::vector<std::string> khf_nm_;
                if (gApp.cur_game >= 0 && gApp.cur_game < (int)gApp.ui_.games.size()) {
                    khf_nm_.push_back(gApp.ui_.games[gApp.cur_game].id); khf_nm_.push_back(gApp.ui_.games[gApp.cur_game].dir);
                    for (size_t fi_ = 0; fi_ < gApp.ui_.games[gApp.cur_game].fds.size(); fi_++) khf_nm_.push_back(gApp.ui_.games[gApp.cur_game].fds[fi_]); }
                for (int di_ = 0; di_ < 4; di_++)
                    if (gApp.prof_.disk[di_] && *gApp.prof_.disk[di_]) khf_nm_.push_back(gApp.prof_.disk[di_]);
                std::vector<std::string> khf_bb_(khf_nm_);
                for (auto & s : gApp.prof_.swap) khf_bb_.push_back(s);
                khfsrc::Sidecar k036_sc_ = khfsrc::find_sidecar(khf_bb_, gApp.prof_.imgdir, (gApp.prof_.id && *gApp.prof_.id) ? (gApp.exedir + "\\games\\" + std::string(gApp.prof_.id)) : std::string());
                std::string k036_side = k036_sc_.path;
                if (!k036_side.empty()) gh_log("K036 sidecar: %s (disk %s)", k036_side.c_str(), k036_sc_.from.c_str());
                else if (!k036_sc_.bad.empty()) gh_font_badsize_note(k036_sc_.bad);   /* K-372 */
                bool k036_fam = khfsrc::fam_g01(khf_nm_);
                bool k036_g02 = khfsrc::fam_g02(khf_nm_); /* K-041R-s4: G02 별도 묶음 (K030i). G01 DB 혼입 금지 */
                if (!k036_side.empty() || k036_fam || k036_g02) {
                    std::string kbase = !k036_side.empty() ? k036_side : gh_default_font_path();
                    if (!k036_side.empty()) gh_log("K036 base: sidecar %s", kbase.c_str()); else gh_log("K036 base: default (no sidecar) %s", kbase.c_str());
                    { auto lk_ = gApp.prof_.kv.find("font_layout"); auto fk_ = gApp.prof_.kv.find("font_kind");
                      if (lk_ != gApp.prof_.kv.end() && lk_->second == "B" && !(fk_ != gApp.prof_.kv.end() && fk_->second == "jp")) {
                        std::vector<uint8_t> ab_, bb2_; if (gh_read_all(kbase, ab_) && ov::BmpFont::check_mem(ab_, NULL)) {
                          fontbake::relayout(ab_, true, bb2_); const std::string dd_ = gApp.savedir + "\\_layoutB"; plat::mkdir(gApp.savedir.c_str()); plat::mkdir(dd_.c_str());
                          size_t sl_ = kbase.find_last_of("\\/"); std::string dst_ = dd_ + "\\" + (sl_ == std::string::npos ? kbase : kbase.substr(sl_ + 1));
                          if (gh_write_all(dst_, bb2_)) { gh_log("K036 layoutB: %s -> %s", kbase.c_str(), dst_.c_str()); kbase = dst_; } } } }
                    std::string kfp;
                    if (k036_fam) {
                        gh_log("K052 overlay G01 apply %s", kbase.c_str()); /* K-041R-s4: 묶음명 로그 */
                        std::vector<uint8_t> ob_, nb_;
                        if (gh_read_all(kbase, ob_) && ob_.size() == g01ov::BMP_SIZE) { nb_ = ob_; ::g_ovfont_dir = gApp.exedir;
                            int ovn_ = g01ov::overlay_apply(nb_, get_glyph_for_overlay);
                            if (ovn_ >= 0) { const std::string cp_ = g01ov::cache_path_for(gApp.savedir, kbase, ob_.size());
                                plat::mkdir(gApp.savedir.c_str()); plat::mkdir((gApp.savedir + "\\_krpatch").c_str());
                                if (gh_write_all(cp_, nb_)) { gh_log(T("font_overlay_saved"), kbase.c_str(), cp_.c_str(), ovn_); kfp = cp_; khf_toast("fontov_g01"); }
                                else { gh_log(T("font_overlay_wfail")); kfp = kbase; khf_toast("fontov_fail"); } }
                            else { gh_log(T("font_overlay_rfail")); kfp = kbase; khf_toast("fontov_fail"); } }
                        else { gh_log(T("font_overlay_rfail")); kfp = kbase; khf_toast("fontov_fail"); }
                    } else if (k036_g02) {
                        gh_log("K052 overlay G02 apply %s", kbase.c_str()); /* K-041R-s4: 묶음명 로그 */
                        std::vector<uint8_t> ob_, nb_;
                        if (gh_read_all(kbase, ob_) && ob_.size() == g02ov::BMP_SIZE) { nb_ = ob_; ::g_ovfont_dir = gApp.exedir;
                            int ovn_ = g02ov::overlay_apply(nb_, get_glyph_for_overlay);
                            if (ovn_ >= 0) { const std::string cp_ = g01ov::cache_path_for(gApp.savedir, kbase, ob_.size());
                                plat::mkdir(gApp.savedir.c_str()); plat::mkdir((gApp.savedir + "\\_krpatch").c_str());
                                if (gh_write_all(cp_, nb_)) { gh_log(T("font_overlay_saved"), kbase.c_str(), cp_.c_str(), ovn_); kfp = cp_; khf_toast("fontov_g02"); }
                                else { gh_log(T("font_overlay_wfail")); kfp = kbase; khf_toast("fontov_fail"); } }
                            else { gh_log(T("font_overlay_rfail")); kfp = kbase; khf_toast("fontov_fail"); } }
                        else { gh_log(T("font_overlay_rfail")); kfp = kbase; khf_toast("fontov_fail"); }
                    } else { kfp = kbase; gh_log("K036 no-DB: sidecar as-is %s", kfp.c_str()); khf_toast("fontov_side"); }
                    if (!kfp.empty()) c += "[pc98]\npc-98 anex86 font=" + kfp + "\n";
                } else if (!f0.empty()) {
                    bool isname = f0.find_first_of("\\/:.") == std::string::npos; std::string fp;
                    if (isname) { std::string p = gh_res_font_path(f0); if (ex(p)) { fp = p; gh_log("글꼴 이름 %s -> %s", f0.c_str(), p.c_str()); } }
                    else {
                        bool abs = f0.size() > 1 && (f0[1] == ':' || f0[0] == '\\');
                        std::vector<std::string> cand; if (abs) cand.push_back(f0); else {
                            cand.push_back(gApp.prof_.imgdir + "\\" + f0);
                            cand.push_back(gApp.exedir + "\\games\\" + std::string(gApp.prof_.id ? gApp.prof_.id : "") + "\\" + f0); cand.push_back(gApp.exedir + "\\" + f0); cand.push_back(f0);
                            { auto sd = gApp.prof_.kv.find("srcdir"); if (sd != gApp.prof_.kv.end() && !sd->second.empty()) cand.push_back(sd->second + "\\" + f0); } /* K-036: srcdir(pc98-fonts 등) 참조는 마지막 예비로 */
                        }
                        for (auto & x : cand) if (ex(x)) { fp = x; break; }
                    }
                    if (fp.empty()) {
                        if (soft) { fp = gh_default_font_path(); gh_log("WARN: 글꼴 '%s' 없음 (종류 jp/kr 기본) -> 번들 기본 글꼴 %s 로 대신 (v076r)", f0.c_str(), fp.c_str()); }
                        else {
                        std::string bf = gh_default_font_path();
                        gh_log("WARN: 글꼴 '%s' 을(를) 찾지 못함 -> 번들 글꼴 사용 (%s)  (이름 글꼴은 run\\res\\fonts\\<이름>.bmp)", f0.c_str(), bf.c_str());
                        fp = bf; gApp.osd = phr_("글꼴 '") + f0 + phr_("' 을(를) 찾지 못해 기본 글꼴로 실행합니다 (res\\fonts)"); gApp.osd_until = SDL_GetTicks() + 6000;
                        }
                    }
                    if (!fp.empty()) {   /* 5224: 작품별 한글패치 글꼴 배치 B — 고른 글꼴(A 배치)을 B 칸 위치로 다시 놓은 사본을 게임에 넘긴다(원본은 그대로). 일본어(jp) 작품은 건드리지 않음 */
                        auto lk_ = gApp.prof_.kv.find("font_layout"); auto fk_ = gApp.prof_.kv.find("font_kind");
                        if (lk_ != gApp.prof_.kv.end() && lk_->second == "B" && !(fk_ != gApp.prof_.kv.end() && fk_->second == "jp")) {
                            std::vector<uint8_t> ab_, bb_;
                            if (gh_read_all(fp, ab_) && ov::BmpFont::check_mem(ab_, NULL)) {
                                fontbake::relayout(ab_, true, bb_);
                                const std::string dd_ = gApp.savedir + "\\_layoutB"; plat::mkdir(gApp.savedir.c_str()); plat::mkdir(dd_.c_str());
                                const size_t sl_ = fp.find_last_of("\\/"); const std::string dst_ = dd_ + "\\" + (sl_ == std::string::npos ? fp : fp.substr(sl_ + 1));
                                if (gh_write_all(dst_, bb_)) { gh_log("글꼴 배치 B: %s -> %s (5224)", fp.c_str(), dst_.c_str()); fp = dst_; } else gh_log("WARN: 글꼴 배치 B 사본 쓰기 실패 -> A 그대로 (5224)");
                            } else gh_log("WARN: 글꼴 배치 B: 글꼴 읽기·형식 실패 -> A 그대로 (5224)");
                        }
                    }
                    /* K-029c (K-029 main_core_hook_b.diff 적용 — 문맥 1줄 수정: diff 첫줄 "글리프 읽기"를 실제 59행 "글꼴 읽기"로 맞춤. #2552):
                     * 새 훅 자리 = 아래 font= 줄 앞. G01 묶음(G01+G03+G04 37게임 + G05 2게임 = 39게임, 같은 2350칸 표)이면
                     * 원본 bmp(fp)를 읽어 g01ov::overlay_apply로 덮은 복사본을 캐시 폴더에 쓰고
                     * font=에 복사본 경로를 넣는다. 원본은 읽기만. 실패하면 fp 그대로(원본 경로).
                     * 캐시: <savedir>\_krpatch\<원본베이스>_<fnv1a8>.bmp (gApp.savedir 흐름, _layoutB와 같은 방식).
                     * 묶음 판정: 게임 id·dir·fds 베이스네임을 g01ov::is_g01_family_key로 대조
                     * (DB game_batch_db_c.tsv 39행과 같은 표. 확장자 제외·대소문자 무시).
                     * 글리프 공급 get_glyph_for_overlay = kyuhachi_font.fnt 전용 로더 (kh_g01_overlay_c.h, headless 대응). */
                    if (!fp.empty() && gApp.cur_game >= 0 && gApp.cur_game < (int)gApp.ui_.games.size()) {
                        bool fam_ = khfsrc::fam_g01(khf_nm_);
                        bool g02_ = false; /* K-041R-s4: G02 별도 묶음 */
                        if (!fam_) g02_ = khfsrc::fam_g02(khf_nm_);
                        if (fam_) {
                            gh_log("K052 overlay G01 apply %s", fp.c_str()); /* K-041R-s4: 묶음명 로그 */
                            std::vector<uint8_t> ob_, nb_;
                            if (gh_read_all(fp, ob_) && ob_.size() == g01ov::BMP_SIZE) {
                                nb_ = ob_;
                                ::g_ovfont_dir = gApp.exedir; /* 글리프용 FONTX2를 읽을 exe 폴더 */
                                int ovn_ = g01ov::overlay_apply(nb_, get_glyph_for_overlay);
                                if (ovn_ >= 0) {
                                    const std::string cp_ = g01ov::cache_path_for(gApp.savedir, fp, ob_.size());
                                    plat::mkdir(gApp.savedir.c_str());
                                    plat::mkdir((gApp.savedir + "\\_krpatch").c_str());
                                    if (gh_write_all(cp_, nb_)) { gh_log(T("font_overlay_saved"), fp.c_str(), cp_.c_str(), ovn_); fp = cp_; khf_toast("fontov_g01"); }   /* K-032: T(표 조회)로 — 원문 리터럴 제거 (check2) */
                                    else { gh_log(T("font_overlay_wfail")); khf_toast("fontov_fail"); }   /* K-032: T(표 조회)로 */
                                }
                            } else { gh_log(T("font_overlay_rfail")); khf_toast("fontov_fail"); }   /* K-032: T(표 조회)로 — 원문 리터럴 제거 (check2) */
                        } else if (g02_) {
                            gh_log("K052 overlay G02 apply %s", fp.c_str()); /* K-041R-s4: 묶음명 로그 */
                            std::vector<uint8_t> ob_, nb_;
                            if (gh_read_all(fp, ob_) && ob_.size() == g02ov::BMP_SIZE) {
                                nb_ = ob_;
                                ::g_ovfont_dir = gApp.exedir;
                                int ovn_ = g02ov::overlay_apply(nb_, get_glyph_for_overlay);
                                if (ovn_ >= 0) {
                                    const std::string cp_ = g01ov::cache_path_for(gApp.savedir, fp, ob_.size());
                                    plat::mkdir(gApp.savedir.c_str());
                                    plat::mkdir((gApp.savedir + "\\_krpatch").c_str());
                                    if (gh_write_all(cp_, nb_)) { gh_log(T("font_overlay_saved"), fp.c_str(), cp_.c_str(), ovn_); fp = cp_; khf_toast("fontov_g02"); }
                                    else { gh_log(T("font_overlay_wfail")); khf_toast("fontov_fail"); }
                                }
                            } else { gh_log(T("font_overlay_rfail")); khf_toast("fontov_fail"); }
                        }
                    }
                    if (!fp.empty()) c += "[pc98]\npc-98 anex86 font=" + fp + "\n";
                } else if (gApp.cur_game >= 0 && gApp.cur_game < (int)gApp.ui_.games.size() && gApp.ui_.games[gApp.cur_game].fgroup == "jis" && !(gApp.prof_.kv.count("font_kind") && gApp.prof_.kv["font_kind"] == "kr") /* K-420: decided as Korean above; the list group of an unknown disk stays jis */ && ex(gh_res_font_path(gApp.ui_.font_jp.empty() ? std::string("jp_default") : gApp.ui_.font_jp))) {   /* 4963: 글꼴·종류 미지정이어도 이 작품이 jis 묶음이면 일본 기본(번들 KS 배치로 강제하지 않는다) */
                    const std::string jf_ = gh_res_font_path(gApp.ui_.font_jp.empty() ? std::string("jp_default") : gApp.ui_.font_jp); c += "[pc98]\npc-98 anex86 font=" + jf_ + "\n"; gh_log("글꼴 미지정·jis 묶음 -> 일본 기본 %s (4963)", jf_.c_str());
                } else { const std::string bf_ = gh_default_font_path(); if (!bf_.empty() && ex(bf_)) { c += "[pc98]\npc-98 anex86 font=" + bf_ + "\n"; gh_log("글꼴 미지정 -> 번들 기본 글꼴 강제 %s (v076r)", bf_.c_str()); } else gh_log("WARN: 글꼴 미지정이고 번들 기본 글꼴도 없음 (%s) -> 엔진 기본값 (글자가 안 나올 수 있음)", bf_.c_str()); }
            }
            return c;
}
void Load_Anex86_Font(const char * fontname, bool & sbcs_ok, bool & dbcs_ok);   /* ints/int10.cpp */
static bool gh_font_put(const std::string & p) { if (p.empty() || !plat::exists_any(p)) return false; bool a = false, b = false; Load_Anex86_Font(p.c_str(), a, b); return a && b; }
static bool gh_font_switch() {   /* another game in the same window. The engine reads the font of the first game again when the machine starts, so a game with another font is started anew, as 0.8.2 did (K-362 had taken that out) */
    if (!IS_PC98_ARCH || kh88_pc88_mode()) return true;
    const std::string f = gh_font_path_of(gh_font_conf()); const bool same = f == g_font_path;
    gh_log("FONT switch: %s -> %s %s", g_font_path.c_str(), f.c_str(), same ? "same" : "other, start anew"); return same;
}
/* A save state holds the whole font. A Korean game saved while it was shown with the Japanese font (or the other way) stayed garbled for ever.
   Changed only when the saved font is one of ours, byte for byte, and not the one this game has now. The two columns a game can write (0x56, 0x57) are neither compared nor touched. */
static unsigned long long gh_font_hash() {
    unsigned long long h = 0xcbf29ce484222325ull;
    for (unsigned hi = 1; hi < 128; hi++) for (unsigned lo = 0; lo < 128; lo++) { if (lo == 0x56 || lo == 0x57) continue;
        const uint8_t * q = vga.draw.font + (hi * 128 + lo) * 32; for (int k = 0; k < 32; k += 8) { unsigned long long v = 0; for (int b = 7; b >= 0; b--) v = v << 8 | q[k + b]; h = (h ^ v) * 0x100000001b3ull; } }
    return h;
}
static void gh_font_after_load() {
    if (!IS_PC98_ARCH || kh88_active || g_font_path.empty()) return;
    static const struct { unsigned long long h; int kind; } KNOWN[] = { { 0xffe9e031969988c8ull, 2 }, { 0x677ef186f490b356ull, 1 }, { 0x9872b1c43450665cull, 1 }, { 0x7551b43cc0ec8064ull, 1 }, { 0x9adc590087bf5b38ull, 2 }, { 0x7d865283e760c061ull, 1 }, { 0x0f723a1b7f99bfd1ull, 1 }, { 0x0e963906c33304d4ull, 2 }, { 0x0f8eceab43f690d7ull, 1 }, { 0xb85585306c064becull, 1 }, { 0x9673134047809ebfull, 1 }, { 0x5f72b91f498d65b3ull, 1 }, { 0x462222c55f3c6daaull, 1 }, { 0x3df9bf05270bebb0ull, 1 }, { 0x53f3e0c0759cb3d8ull, 1 }, { 0xf53030209f02af1cull, 1 }, { 0x25b147c74a673da6ull, 1 }, { 0x5728ed3ab229e849ull, 1 }, { 0x72b358259a94a03cull, 1 }, { 0x7c89675e54fd1203ull, 1 } };   /* fonts of this and the earlier releases: 1 Korean, 2 Japanese (K-409/fonthash.py) */
    const unsigned long long h = gh_font_hash(); int was = 0; for (auto & k : KNOWN) if (k.h == h) was = k.kind;
    if (!was) { gh_log("FONT load: kept, not one of ours (%016llx)", h); return; }
    std::vector<uint8_t> all(vga.draw.font, vga.draw.font + sizeof(vga.draw.font)); const bool ok = gh_font_put(g_font_path);
    if (!ok || gh_font_hash() == h) { memcpy(vga.draw.font, all.data(), all.size()); gh_log("FONT load: kept, %s (%016llx)", ok ? "same as now" : "could not read the font of now", h); return; }
    for (unsigned hi = 1; hi < 128; hi++) memcpy(vga.draw.font + (hi * 128 + 0x56) * 32, all.data() + (hi * 128 + 0x56) * 32, 64);
    gh_log("FONT load: the save had our %s font %016llx, now %s", was == 2 ? "Japanese" : "Korean", h, g_font_path.c_str());
}
static void gh_main_conf() {
        /* the one section that lives in sdlmain.cpp: only what the subset reads */
        { Section_prop * s = control->AddSection_prop("sdl", &Gh_Null_Init); s->Add_string("output", Property::Changeable::Always, "surface"); }
        DOSBOX_SetupConfigSections();
        {   /* r020 (#248): 기본 한글 패치 글꼴 = res\fonts\kyuhachi_font.bmp (t52g: 옛 이름 pc98player_font.bmp · 옛 위치도 허용) */
            std::string cc = g_conf_common; size_t at = cc.find("@FONT@");
            if (at != std::string::npos) cc.replace(at, 6, gh_default_font_path()); cc = kha_mixer_patch(cc);
            if (gApp.prof_.disk[2] || gApp.prof_.disk[3] || gApp.prof_.bootletter >= 'C') {   /* t735: HDD 작품은 normal 코어 강제 - dynamic(JIT) 코어에서는 INT 1Bh 부팅 뒤 On_Software_CPU_Reset 의 throw int 가 JIT 프레임을 못 지나 catch 에 닿지 못하고 SIGABRT (안드로이드 t733 이후, logcat 2026-11-12 00:24~00:38 9회) */
                size_t dp = cc.find("core=dynamic"); if (dp != std::string::npos) { cc.replace(dp, 12, "core=normal"); gh_log("KHA cpu core: HDD 작품 → normal(호환) 강제"); }
            }
            control->ParseConfigString("gensei:common", cc.c_str());
            if (gApp.cdguest) { control->ParseConfigString("gensei:ide", "[ide, primary]\nenable=true\n[ide, secondary]\nenable=true\n"); gh_log(T("hanacd: IDE 컨트롤러 1·2 사용 설정")); }
        }
        {   /* 작품별 cycles / 글꼴 / extra (프로필 > 공통) */
            std::string c;
            gh_log("CPUSPD eff=%d prof_cycles=[%s]", gApp.ui_.effective(gApp.cur_game).cpuspd, gApp.prof_.cycles.c_str());   /* t681 measure */
            pdg::evdiv_init(gApp.prof_.kv.count("evdiv") ? atoi(gApp.prof_.kv["evdiv"].c_str()) : 1);   /* #P4: 디버그 전용 - 입력 훅 3개를 N 틱에 한 번만 */
            pdg::slow_init(gApp.prof_.kv.count("slowcpu") && gApp.prof_.kv["slowcpu"] == "1");   /* #P2: 디버그 전용 - 에뮬 스레드를 가장 느린 코어에 묶기 */
            if (!gApp.prof_.cycles.empty()) { bool num = true; for (char ch : gApp.prof_.cycles) if (ch < '0' || ch > '9') num = false; c += std::string("[cpu]\ncycles=") + (num ? "fixed " : "") + gApp.prof_.cycles + "\n"; }
            else { int ci = gApp.ui_.effective(gApp.cur_game).cpuspd;
                if (ci < 0 || ci > 3) ci = 0;
                static const char * const CP[4] = { "fixed 4500",
                    "fixed 12000", "fixed 24000", "max" };
                c += std::string("[cpu]\ncycles=") + CP[ci] + "\n"; }
            { const std::string f_ = gh_font_conf(); c += f_; g_font_path = gh_font_path_of(f_); }   /* K-420 */
            if (gApp.dosgame) c += gh_dos_conf(gApp.prof_, gApp.cur_game >= 0 && gApp.cur_game < ui::Ui::MAXG && gApp.ui_.has_t[gApp.cur_game] && (gApp.ui_.ovm[gApp.cur_game] >> 25 & 1ull) ? gApp.ui_.t[gApp.cur_game].cpuspd : -1);   /* K-409: 뒤의 extra= 가 이긴다 */
            if (!gApp.prof_.extra.empty()) { std::string e = gApp.prof_.extra; for (auto & ch : e) if (ch == '|') ch = '\n'; c += e + "\n"; }
            if (!c.empty()) { gh_log("profile conf:\n%s", c.c_str()); control->ParseConfigString("gensei:profile", c.c_str()); }
        }
        gh_log("config parsed");
        {   /* r020 (#247정정): 리듬 WAV(2608_*.wav) 는 res\rhythm\ 한 곳에서만 읽는다(DOSBox-X 가 현재 폴더 기준으로 읽으므로 그 폴더를 현재 폴더로). sound.rom·bios.rom 은 쓰지 않는다 */
            /* K-171b: 사용자 root\rhythm 에 파일이 있으면 그것을 현재 폴더로, 비어 있으면 앱 폴더(오늘과 동일). K-171b-fix: 파일 단위(부족분은 앱에서 씨앗). */
            std::string snd = gApp.prof_.kv.count("sound") ? gApp.prof_.kv["sound"] : std::string();
            if (snd.find("rhythm") != std::string::npos || snd.find("2608") != std::string::npos || snd.find("86") != std::string::npos) {
                std::string ard = khd::app_sub(gApp.exedir, "rhythm");   /* = exedir\res\rhythm (오늘과 같은 바이트) */
                std::string urd = khd::user_sub(gApp.exedir, "rhythm");
                std::string rd = ard; int n = 0; static const char * const rn[6] = { "bd", "sd", "top", "hh", "tom", "rim" };
                /* K-171b-fix: 파일 단위 폴백. 사용자 층에 쓸 수 있으면 6개 중 앱 쪽에만 있는 것을
                 * 사용자 쪽으로 한 번 복사해 둔다(덮어쓰지 않음). 이후 사용자 쪽 6개가 다 보인다. */
                int useed = 0, uhave = 0;
                if (khd::user_writable() && !urd.empty()) {
                    plat::mkdir(urd.c_str());
                    for (int i = 0; i < 6; i++) {
                        std::string nm = std::string("2608_") + rn[i] + ".wav";
                        if (plat::exists(khd::ujoin(urd, nm).c_str())) { uhave++; continue; }
                        std::string asrc = khd::ujoin(ard, nm);
                        if (!plat::exists(asrc.c_str())) continue;
                        FILE * fi = fopen(asrc.c_str(), "rb"); if (!fi) continue;
                        FILE * fo = fopen(khd::ujoin(urd, nm).c_str(), "wb"); if (!fo) { fclose(fi); continue; }
                        char bb[16384]; size_t nn;
                        while ((nn = fread(bb, 1, sizeof bb, fi)) > 0) fwrite(bb, 1, nn, fo);
                        fclose(fi); fclose(fo);
                        useed++; uhave++;
                    }
                    if (useed > 0) gh_log("K171B rhythm seed %d from app", useed);
                }
                int nu = 0;
                if (khd::user_writable() && !urd.empty()) nu = uhave;
                else if (!urd.empty()) for (int i = 0; i < 6; i++) if (plat::exists(khd::ujoin(urd, std::string("2608_") + rn[i] + ".wav").c_str())) nu++;
                const bool use_user = (nu > 0);   /* K-171b-fix: 사용자 쪽에 1개라도 있으면 그쪽(부족분은 위에서 씨앗으로 채움) */
                if (use_user) rd = urd;
                for (int i = 0; i < 6; i++) if (plat::exists(khd::ujoin(rd, std::string("2608_") + rn[i] + ".wav").c_str())) n++;
                if (n > 0) { plat::set_cwd(rd); gh_log("리듬 WAV %d/6 개: %s (현재 폴더로 지정)%s%s", n, rd.c_str(), n < 6 ? " - 일부 없음" : "", use_user ? " [사용자]" : ""); }
                else { gh_log("리듬음 파일 없음 - 넣는 곳: %s (sound=%s)", rd.c_str(), snd.c_str()); if (gApp.osd.empty()) { gApp.osd = phr_("리듬음 파일 없음 - 넣는 곳: res\\rhythm\\"); gApp.osd_until = SDL_GetTicks() + 10000; } }
            }
        }

}

static CDROM_Interface_Image * g_hanacd_cdi = nullptr;   /* hanacd: IDE 컨트롤러는 리셋 때 만들어지므로 장착은 전원 켠 뒤 */
static void gh_main_devinit() {
        DOSBOX_InitTickLoop();
        DOSBOX_RealInit();
        gh_log("RealInit done, machine=%d", (int)machine);

#define GH_INIT(f) do { gh_log("init " #f); f; } while (0)
        { /* sdlmain.cpp 가 만들던 메뉴항목(get_item 으로 찾기만 하는 것)을 미리 할당 - 목록은 빌드 때 소스에서 뽑는다 */
            static const char * const pre_names[] = {
#include "gensei_menu_names.inc"
                0 };
            for (int i = 0; pre_names[i]; i++) if (!mainMenu.item_exists(pre_names[i])) mainMenu.alloc_item(DOSBoxMenu::item_type_id, pre_names[i]);
#ifdef GH_DOSKERNEL
            { /* t36cd: DOS_EnableDriveMenu 가 조합해서 찾는 드라이브 메뉴 이름(Drive<X>, drive_<X>_*) 미리 할당 */
                static const char * const dsfx[] = { "_mountauto","_mounthd","_mountcd","_mountfd","_mountfro","_mountarc","_mountimg","_mountimgs","_mountiro","_unmount","_swap","_rescan","_info","_boot","_bootimg","_saveimg", 0 };
                for (char dc = 'A'; dc <= 'Z'; dc++) {
                    std::string nm = std::string("Drive") + dc;
                    if (!mainMenu.item_exists(nm)) mainMenu.alloc_item(DOSBoxMenu::item_type_id, nm);
                    for (int k = 0; dsfx[k]; k++) {
                        nm = std::string("drive_") + dc + dsfx[k];
                        if (!mainMenu.item_exists(nm)) mainMenu.alloc_item(DOSBoxMenu::item_type_id, nm);
                    }
                }
                for (int ic = 1; ic <= 8; ic++) for (int ms = 0; ms < 2; ms++) { /* ide.cpp DOS_EnableDriveIDEMenu: IDEDrive<n><m|s> */
                    char bn[32]; snprintf(bn, sizeof bn, "IDEDrive%d%c", ic, ms ? 's' : 'm');
                    std::string nm = bn;
                    if (!mainMenu.item_exists(nm)) mainMenu.alloc_item(DOSBoxMenu::item_type_id, nm);
                    for (int k = 0; dsfx[k]; k++) {
                        std::string n2 = nm + dsfx[k];
                        if (!mainMenu.item_exists(n2)) mainMenu.alloc_item(DOSBoxMenu::item_type_id, n2);
                    }
                }
            }
#endif
        }
        GH_INIT(IO_Init());
        GH_INIT(HARDWARE_Init());
        GH_INIT(CPU_PreInit());
        GH_INIT(Init_AddressLimitAndGateMask());
        GH_INIT(Init_MemoryAccessArray());
        GH_INIT(Init_A20_Gate());
        GH_INIT(Init_PS2_Port_92h());
        GH_INIT(Init_RAM());
        GH_INIT(Init_DMA());
        GH_INIT(Init_PIC());
        GH_INIT(TIMER_Init());
#if defined(__ANDROID__)
        GH_INIT(PCIBUS_Init());   /* the Android build has always carried the real PCI bus for every machine: leave it, or the callback numbers in its older saves would shift */
#else
        if (!IS_PC98_ARCH && gApp.prof_.kv.count("w98") && gApp.prof_.kv["w98"] == "1") GH_INIT(PCIBUS_Init());   /* Windows 98 only: the bus takes a callback number, which would shift the numbers kept in DOS saves */
#endif
        GH_INIT(PAGING_Init());
        GH_INIT(CMOS_Init());
        GH_INIT(ROMBIOS_Init());
        GH_INIT(CALLBACK_Init());
        GH_INIT(Init_VGABIOS());
        GH_INIT(PROGRAMS_Init());
        GH_INIT(PCSPEAKER_Init());
        gau::close_all(); GH_INIT(MIXER_Init());   /* t742 */
        GH_INIT(CPU_Init());
        GH_INIT(Weitek_Init());
        GH_INIT(FPU_Init());
        GH_INIT(VGA_Init());
        GH_INIT(ISAPNP_Cfg_Init());
        GH_INIT(FDC_Primary_Init());
        GH_INIT(KEYBOARD_Init());
        if (!IS_PC98_ARCH) { void SBLASTER_Init(); void JOYSTICK_Init(); GH_INIT(SBLASTER_Init()); GH_INIT(JOYSTICK_Init()); }   /* IBM PC only */
        GH_INIT(PS1SOUND_Init());
        GH_INIT(DISNEY_Init());
        GH_INIT(GUS_Init());
#ifdef KH_USE_FLUIDSYNTH   /* K-011: MPU-401 포트 → kh_midi_fluid (OFF이면 이 줄 없이 기존과 동일) */
        GH_INIT(MPU401_Init());
#endif
        GH_INIT(IDE_Init());
        GH_INIT(IMFC_Init());
        GH_INIT(INNOVA_Init());
        GH_INIT(WSS_Init());
        GH_INIT(BIOS_Init());
        GH_INIT(INT10_Init());
        GH_INIT(SERIAL_Init());
        GH_INIT(DONGLE_Init());
        GH_INIT(PARALLEL_Init());
        GH_INIT(NE2K_Init());
        GH_INIT(MEM_A20_Enable(true));
        GH_INIT(Init_MemHandles());
        GH_INIT(AllocCallback2());
        GH_INIT(MSG_Init());
        {   /* K-129: game.ini avshle=1 (INT D9h PCM on a real MS-DOS boot), avsvol=0..15 (HLE PCM volume cap) */
            const int ah_ = gApp.prof_.kv.count("avshle") ? atoi(gApp.prof_.kv["avshle"].c_str()) : -1;
            const int av_ = gApp.prof_.kv.count("avsvol") ? atoi(gApp.prof_.kv["avsvol"].c_str()) : -1;
            kh_avs_config(ah_, av_);
            if (ah_ >= 0 || av_ >= 0) gh_log("AVS config: avshle=%d avsvol=%d", ah_, av_);
        }
        if (gApp.dosmode) {   /* t36cd: 내장 DOS - sdlmain 의 초기화 목록 중 DOS·CD 몫 (마우스는 호스트 몫이라 제외) */
            void DOS_Init(); void XMS_Init(); void EMS_Init(); void DOS_KeyboardLayout_Init(); void CDROM_Image_Init(); void MSCDEX_Init(); void DRIVES_Init(); void AUTOEXEC_Init();
            control->ParseConfigString("gensei:dos0", (gApp.ems_req || gApp.dosgame) ? "[dos]\nems=true\n" : "[dos]\nems=false\n");   /* PC-98 에서는 EMS 불필요 - bad_alloc 회피 */
            GH_INIT(DOS_Init()); GH_INIT(XMS_Init()); GH_INIT(EMS_Init()); GH_INIT(DOS_KeyboardLayout_Init()); if (!IS_PC98_ARCH) { void MOUSE_Init(); GH_INIT(MOUSE_Init()); } GH_INIT(CDROM_Image_Init()); GH_INIT(MSCDEX_Init()); GH_INIT(DRIVES_Init()); GH_INIT(AUTOEXEC_Init());
            std::string ae = "[autoexec]\n";
            if (gApp.prof_.kv.count("kind") && gApp.prof_.kv.at("kind") == "tool") {   /* K-049: tool run: C:=tools\<id> D:=music\, then game.ini autoexec */
                /* K-085: no bundled default (MIMPI removed). boot the tool id itself. */
                std::string tid = (gApp.prof_.id && *gApp.prof_.id) ? gApp.prof_.id : "";
                ae += "mount c \"" + mim::tools_dir(gApp.exedir) + "\\" + tid + "\"\n";
                ae += "mount d \"" + mim::music_dir(gApp.exedir) + "\"\n";
                ae += "c:\n";
                gh_log("tool boot: C:=tools\\%s D:=music\\", tid.c_str());
            }
            if (gApp.dosgame) ae += gh_dos_autoexec(gApp.prof_);   /* K-409 */
            else if (!gApp.prof_.cd.empty()) {   /* t835 (#1120): game.ini cdletter=q -> CD on that drive letter (d..z). No key = d: as before */
                std::string cl_ = gApp.prof_.kv.count("cdletter") ? gApp.prof_.kv["cdletter"] : std::string("d");
                if (cl_.size() == 1) cl_[0] = (char)tolower((unsigned char)cl_[0]);
                if (cl_.size() != 1 || cl_[0] < 'd' || cl_[0] > 'z') cl_ = "d";
                ae += "imgmount " + cl_ + " \"" + gApp.prof_.cd + "\" -t iso\n";
                if (cl_ != "d") gh_log("cdletter: CD on %s:", cl_.c_str()); }
            if (gApp.dosfd) {   /* t43: A: = 첫 디스크(+교체 목록), B: = 둘째 디스크. 실행 파일이 하나면 자동 실행, 여럿/없음이면 목록만 */
                auto qp = [&](const std::string & n) { return std::string("\"") + gh_workpath(n) + "\""; };   /* t43h: 내장 DOS 의 FD 장착도 작업 사본 */
                std::string d0 = gApp.prof_.disk[0] ? gApp.prof_.disk[0] : gApp.prof_.disk[1], d1 = (gApp.prof_.disk[0] && gApp.prof_.disk[1]) ? gApp.prof_.disk[1] : std::string();
                bool hddf = gApp.prof_.kv.count("doshdd") && gApp.prof_.kv["doshdd"] == "1"; const char L1 = hddf ? 'b' : 'a', L2 = hddf ? 'c' : 'b';   /* t43d: 설치 흐름 = HDD 가 A:, FD 는 B:·C: */
                std::string a = std::string("imgmount ") + L1 + " " + qp(d0); for (auto & sw : gApp.prof_.swap) if (sw != d0 && sw != d1) a += " " + qp(sw); ae += a + " -t floppy\n";
                if (!d1.empty()) ae += std::string("imgmount ") + L2 + " " + qp(d1) + " -t floppy\n";
                /* t833 (#1084): game.ini dosdev=a:\X.SYS /arg|... -> "config -device" lines before the exe runs. No key = no change */
                { std::string dd_ = gApp.prof_.kv.count("dosdev") ? gApp.prof_.kv["dosdev"] : std::string(), cu_;
                  for (char ch_ : dd_ + "|") { if (ch_ != '|') { cu_ += ch_; continue; }
                    size_t sp_ = cu_.find(' '); std::string pa_ = cu_.substr(0, sp_), ar_;
                    if (sp_ != std::string::npos) ar_ = cu_.substr(sp_ + 1);
                    while (!ar_.empty() && ar_[0] == ' ') ar_.erase(0, 1);
                    if (!pa_.empty()) { ae += "config -device " + pa_ + (ar_.empty() ? "" : " -devparm \"" + ar_ + "\"") + "\n";
                      gh_log("dosdev: config -device %s args=[%s]", pa_.c_str(), ar_.c_str()); } cu_.clear(); } }
                std::string dv = gApp.prof_.kv.count("dosdrv") ? gApp.prof_.kv["dosdrv"] : std::string("a"); if (dv != "a" && dv != "b") dv = "a";
                if (hddf) {   /* t43c: C: = 작품별 호스트 폴더 (savedir\<id>\hdd). 비어 있으면 설치기 실행, 채워졌으면 실행 파일 탐지 */
                    std::string sd1 = gApp.savedir, sd2 = gApp.savedir + "\\" + std::string(gApp.prof_.id ? gApp.prof_.id : "x"), hd = sd2 + "\\hdd";
                    plat::mkdir(sd1.c_str()); plat::mkdir(sd2.c_str()); plat::mkdir(hd.c_str());
                    ae += "mount a \"" + hd + "\"\n";
                    std::string run, dirp; int nrun = gh_scan_hdd(hd, run, dirp);
                    std::string idv = gApp.prof_.kv.count("dosinstdrv") ? gApp.prof_.kv["dosinstdrv"] : dv, inst = gApp.prof_.kv.count("dosinst") ? gApp.prof_.kv["dosinst"] : std::string(); if (!inst.empty() && gApp.prof_.kv.count("dosinstargs") && !gApp.prof_.kv["dosinstargs"].empty()) inst += " " + gApp.prof_.kv["dosinstargs"];
                    if (nrun == 0 && !inst.empty()) { std::string fl = idv == "b" ? "c" : "b"; size_t pp; while ((pp = inst.find("@F")) != std::string::npos) inst.replace(pp, 2, fl); while ((pp = inst.find("@H")) != std::string::npos) inst.replace(pp, 2, "a"); ae += fl + ":\n" + inst + "\na:\ndir /w\n"; gh_log("HDD 설치 흐름: A: = %s (비어 있음, HDD) → %s: %s 실행", hd.c_str(), fl.c_str(), inst.c_str()); }
                    else if (nrun == 0 && gApp.prof_.kv.count("dossfx") && !gApp.prof_.kv["dossfx"].empty()) {   /* t43p (#344-3): LHA 자기풀림 - A: = 빈 호스트 폴더에서 FD 의 SFX 를 실행해 푼다. 다음 실행부터는 푼 폴더에서 실행 파일 탐지 */
                        ae += "a:\n"; { bool ub_done = false; std::string cur, rs = gApp.prof_.kv["dossfx"]; for (char ch : rs + ",") { if (ch == ',') { if (!cur.empty()) { if (cur[0] == '#') { size_t bar = cur.find('|'); int ix = atoi(cur.c_str() + 1); std::string nm = bar == std::string::npos ? std::string() : cur.substr(bar + 1); if (!nm.empty() && ix >= 2 && (size_t)(ix - 2) < gApp.prof_.swap.size()) { if (!ub_done) { ae += "imgmount -u b\n"; ub_done = true; } ae += "imgmount -u c\n"; ae += std::string("imgmount c ") + qp(gApp.prof_.swap[ix - 2]) + " -t floppy\n"; ae += "c:\\" + nm + "\n"; ae += "a:\n"; } } else ae += cur + "\n"; } cur.clear(); } else cur += ch; } } ae += "dir /w\n";
                        gh_log("HDD 풀기 흐름(LHA 자기풀림): A: = %s (비어 있음, HDD) → %s", hd.c_str(), gApp.prof_.kv["dossfx"].c_str()); }
                    else { gApp.prof_.bootkeys.clear(); ae += "a:\n"; if (!dirp.empty()) ae += "cd \\" + dirp + "\n"; ae += (nrun == 1 ? run : std::string("dir /w")) + "\n"; gh_log("HDD 설치 끝난 폴더: 실행 파일 %d개 → %s", nrun, nrun == 1 ? run.c_str() : "목록"); }
                } else {
                std::string uexe = gApp.prof_.kv.count("dosexe") ? gApp.prof_.kv["dosexe"] : std::string(), uargs = gApp.prof_.kv.count("dosargs") ? gApp.prof_.kv["dosargs"] : std::string(); const std::string ea = uargs.empty() ? std::string() : " " + uargs;   /* 2b */
                if (!uexe.empty()) {   /* 2b: 사용자가 고른 실행 파일 (실행 방법의 「실행 파일」) - "*" = DOS 프롬프트 */
                    if (uexe == "*") { ae += dv + ":\n"; gh_log("exe: DOS prompt (user choice)"); }
                    else if (uexe.size() >= 3 && uexe[1] == (char)58) {
                        char L = (char)tolower((unsigned char)uexe[0]); std::string rel = uexe.substr(2), dn = (L == L1) ? d0 : d1, dp2 = dn.empty() ? std::string() : gh_workpath(dn); size_t sl = rel.find_last_of((char)92); std::string fdir = sl == std::string::npos ? std::string() : rel.substr(0, sl), fnm = sl == std::string::npos ? rel : rel.substr(sl + 1);
                        if (!dp2.empty() && prof::dos_exists(dp2, rel)) { ae += std::string(1, L) + ":\n"; if (!fdir.empty()) ae += "cd \\" + fdir + "\n"; ae += fnm + ea + "\n"; gh_log("exe: user choice %s", uexe.c_str()); }
                        else { ae += std::string(1, L) + ":\n"; ae += "echo Executable not found - pick one in the run method\n"; gApp.osd = phr_("실행 파일을 못 찾음 - 실행 방법에서 고르세요"); gApp.osd_until = SDL_GetTicks() + 8000u; gh_log("exe: user choice not found: %s", uexe.c_str()); }
                    }
                } else {
                ae += dv + ":\n"; if (gApp.prof_.kv.count("dossub") && !gApp.prof_.kv["dossub"].empty()) ae += "cd \\" + gApp.prof_.kv["dossub"] + "\n";   /* t43s R2 */
                std::vector<std::string> rl; { std::string cur, rs = gApp.prof_.kv.count("dosrun") ? gApp.prof_.kv["dosrun"] : std::string(); for (char ch : rs + ",") { if (ch == ',') { if (!cur.empty()) rl.push_back(cur); cur.clear(); } else cur += ch; } }
                { std::string pk = gApp.prof_.kv.count("dospick") ? gApp.prof_.kv["dospick"] : std::string(); gh_log("DOS 루트 실행 후보(%d): %s | 선택: %s", (int)rl.size(), gApp.prof_.kv.count("dosrunsz") ? gApp.prof_.kv["dosrunsz"].c_str() : "-", pk.empty() ? (rl.size() == 1 ? rl[0].c_str() : "(목록)") : pk.c_str());   /* t43n (#343) */
                  if (rl.size() == 1) ae += rl[0] + ea + "\n"; else if (!pk.empty()) ae += pk + ea + "\n"; else { ae += "dir /w\n"; if (gApp.prof_.kv.count("dosdata")) ae += "echo No executable on this disk (data disk? the main disk is needed)\n"; if (rl.empty()) { gApp.osd = phr_("실행 파일을 못 찾음 - 실행 방법에서 고르세요"); gApp.osd_until = SDL_GetTicks() + 8000u; } } }   /* t43s R5 */
                }
                }
            }
            { std::string ln; for (char ch : gApp.prof_.autoexec + "|") { if (ch == '|') { if (!ln.empty()) ae += ln + "\n"; ln.clear(); } else ln += ch; } }
            gh_log("autoexec(내장 DOS):\n%s", ae.c_str());
            control->ParseConfigString("gensei:dos", ae.c_str());
        } else if (gApp.cdguest) {   /* hanacd: 디스크 부팅 + CD - 내장 DOS·MSCDEX 없이 CD 이미지를 IDE ATAPI 장치에 바로 연결(ide.cpp 의 CD 인터페이스 목록 형) */
            bool IDE_CDROM_Attach(signed char index, bool slave, const std::vector<CDROM_Interface *> & cds, bool opt_replace);
            { extern int kh_cd_end_err; kh_cd_end_err = gApp.prof_.kv.count("cd_end_err") ? atoi(gApp.prof_.kv["cd_end_err"].c_str()) : -1; }   /* K-316: CD-DA 재생 종료 뒤 0x42 에러 우회 — 0 끔·1 강제·없음 자동(TOC) */
            std::string ci = gApp.prof_.kv.count("cd_ide") ? gApp.prof_.kv["cd_ide"] : std::string("2m");   /* 시험용 키: 1m 1s 2m 2s. 기본 2m: PC-98 CD 는 IDE 2차 마스터(1차 마스터는 HDD) - 1m 이면 게스트 NECCDD 가 못 찾는다(2026-11-16 실측) */
            int ix = (ci.size() >= 1 && ci[0] >= '1' && ci[0] <= '4') ? ci[0] - '1' : 0; bool sl = ci.size() >= 2 && ci[1] == 's';
            { void CDROM_Image_Init(); static bool snd_ = false; if (!snd_) { snd_ = true; CDROM_Image_Init(); } }   /* K-398: 소리 파일이 따로 든 cue(wav · mp3 · flac · ogg)는 이 준비가 있어야 열린다. 내장 DOS 쪽은 위에서 부름 */
            CDROM_Interface_Image * cdi = new KhCdi(3);
            extern bool qmount; bool qm0 = qmount; qmount = true;   /* t831: 열기 실패 시 DOSBox 가 게스트 콘솔(DOS_WriteFile)에 쓰다 E_Exit 로 죽던 것을 막는다 */
            bool ok = cdi->SetDevice(gApp.prof_.cd.c_str(), 0);
            if (!ok) {
                std::string lc = prof::lower_s(gApp.prof_.cd); bool iscue = lc.size() > 4 && lc.compare(lc.size() - 4, 4, ".cue") == 0;
                { std::vector<uint8_t> hb; if (gh_read_all(gApp.prof_.cd, hb) && !hb.empty()) { std::string h((const char *)&hb[0], hb.size() < 240 ? hb.size() : 240); for (auto & ch : h) if (ch == '\r' || ch == '\n') ch = '|'; gh_log(T("hanacd: CD 이미지 열기 실패 - 파일 앞부분(%u바이트): %s"), (unsigned)hb.size(), h.c_str()); } else gh_log(T("hanacd: CD 이미지 열기 실패 - 파일을 읽을 수 없음: %s"), gApp.prof_.cd.c_str()); }
                if (iscue) { std::string fx, note; if (gh_cue_fix(gApp.prof_.cd, std::string(gApp.prof_.id ? gApp.prof_.id : "x"), fx, note)) {
                    delete cdi; cdi = new KhCdi(3); ok = cdi->SetDevice(fx.c_str(), 0);
                    gh_log(T("hanacd: 원본 .cue → 고친 사본 %s (%s): %s"), fx.c_str(), note.c_str(), ok ? T("성공") : T("실패")); } else gh_log(T("hanacd: .cue 보정 못 함 (%s)"), note.c_str()); }
            }
            qmount = qm0;
            gh_log(T("hanacd: CD 이미지 열기 %s: %s (IDE %d%c)"), ok ? T("성공") : T("실패"), gApp.prof_.cd.c_str(), ix + 1, sl ? 's' : 'm');
            if (ok) g_hanacd_cdi = cdi; else delete cdi;
        }
        gh_log("devices initialised");

}

/* K-332b: 시작할 때 디스크 이미지를 못 열면 - 안드로이드에는 안내 상자가 없어 그냥 꺼졌다(「튕김」). 까닭을 파일에 남기고 메뉴로 돌아가 한 줄로 보여 준다.
 * 윈도는 지금처럼 안내 상자 뒤 종료(gh_finish 안), 창 없는 시험은 rc=2 그대로. */
static void gh_spawn_menu(void);
static void gh_boot_fail(const char * name) {
    if (FILE * f = fopen((gApp.exedir + "\\boot_error.txt").c_str(), "wb")) { fputs(name ? name : "", f); fputs("\n", f); fclose(f); }
    gh_log("BOOTFAIL disk='%s' -> boot_error.txt", name ? name : "");
#if defined(__ANDROID__)
    if (!gApp.headless) { gh_spawn_menu(); gh_finish(0); }
#endif
    gh_finish(2);
}
static bool gh_cd_ide_attach() {   /* CD image on the guest IDE port; after every machine reset (the reset makes new controllers) */
    bool IDE_CDROM_Attach(signed char index, bool slave, const std::vector<CDROM_Interface *> & cds, bool opt_replace);
    if (!g_hanacd_cdi) return false;
    std::string ci = gApp.prof_.kv.count("cd_ide") ? gApp.prof_.kv["cd_ide"] : std::string("2m");
    int ix = (ci.size() >= 1 && ci[0] >= '1' && ci[0] <= '4') ? ci[0] - '1' : 0; bool sl = ci.size() >= 2 && ci[1] == 's';
    std::vector<CDROM_Interface *> cv(1, g_hanacd_cdi); bool r = IDE_CDROM_Attach((signed char)ix, sl, cv, false);
    gh_log("IBM PC: CD on IDE %d%c after reset: %s", ix + 1, sl ? 's' : 'm', r ? "ok" : "FAIL"); return r;
}
static CPU_Decoder * gh_ibm_core = NULL;   /* the core chosen by the settings; the queued reset signal may leave cpudecoder on itself (reset, then HLT) */
static void gh_ibm_reboot(int sig) {   /* IBM PC: the guest pulled its own reset line. Same order as sdlmain.cpp "reboot_machine" */
    void CPU_Snap_Back_To_Real_Mode(); void CPU_Snap_Back_Forget(); void MAPPER_ReleaseAllKeys(); void MAPPER_LosingFocus(void); void CPU_SetCPL(Bitu); void INT10_Startup(Section *);
    gh_ibm_sync(); for (int i = 0; i < 4; i++) if (gApp.disk_fh[i]) fflush(gApp.disk_fh[i]);
    gh_w98_on_reset();
    CPU_Snap_Back_To_Real_Mode(); CPU_Snap_Back_Forget(); CPU_SetCPL(0);
    if (gh_ibm_core) cpudecoder = gh_ibm_core;
#if (C_DYNAMIC_X86)
    { void CPU_Core_Dyn_X86_Cache_Reset(void); CPU_Core_Dyn_X86_Cache_Reset(); }
#endif
#if (C_DYNREC)
    { void CPU_Core_Dynrec_Cache_Reset(void); CPU_Core_Dynrec_Cache_Reset(); }   /* the machine starts over: forget code compiled before */
#endif
    DispatchVMEvent(VM_EVENT_RESET);
    MAPPER_ReleaseAllKeys(); MAPPER_LosingFocus();
    DispatchVMEvent(VM_EVENT_RESET_END);
    INT10_Startup(NULL);
    gh_cd_ide_attach();
    gApp.boot_n++; gh_log("IBM PC: guest reset (signal %d) -> machine restarted, boot %d", sig, gApp.boot_n);
}
static void gh_main_run() {
        gh_stage_init();   /* t49a (#845·#847) */
        if (gApp.demo) { std::string dn = gApp.prof_.kv.count("demo") ? gApp.prof_.kv["demo"] : std::string(); if (dn.empty() || !gh_attach(0, dn.c_str())) { gh_boot_fail(dn.c_str()); } gApp.prof_.bootletter = 'A'; gApp.autokeys = false; gh_log("DEMO boot: %s", dn.c_str()); }
        else if (kh88_pc88_mode()) { if (!kh88_start88()) gh_boot_fail("kh88.dll"); }	/* K-358: PC88 engine on the sleeping PC-98 guest */
        else if (kh88_bad_media) { gh_human(phr_("이 디스크는 PC-98/PC-88 중 무엇인지 알 수 없는 형식입니다.\n머리 정보(D88 매체 바이트)가 표준 값이 아니라서 자동으로 켜지 않았습니다.\n파일이 손상됐거나 다른 기종 디스크일 수 있습니다.")); gh_boot_fail("badmedia"); }	/* K-359: 못 알아본 디스크는 꺼지지 않고 안내 */
        else if (!gApp.dosfd) for (int i = 0; i < 4; i++) if (gApp.prof_.disk[i] && !(gApp.noB && i == 1) && !gh_attach(i, gApp.prof_.disk[i])) { gh_boot_fail(gApp.prof_.disk[i]); }

        if (!VM_PowerOn_gensei()) { gh_log("ERROR: power on failed"); gh_finish(3); }
        gh_log("powered on, running machine");
        if (g_hanacd_cdi) {   /* hanacd: 리셋(IDE_OnReset)으로 컨트롤러가 만들어진 뒤에 IDE ATAPI CD 장착 */
            bool IDE_CDROM_Attach(signed char index, bool slave, const std::vector<CDROM_Interface *> & cds, bool opt_replace);
            { extern int kh_cd_end_err; kh_cd_end_err = gApp.prof_.kv.count("cd_end_err") ? atoi(gApp.prof_.kv["cd_end_err"].c_str()) : -1; }   /* K-316: CD-DA 재생 종료 뒤 0x42 에러 우회 — 0 끔·1 강제·없음 자동(TOC) */
            std::string ci = gApp.prof_.kv.count("cd_ide") ? gApp.prof_.kv["cd_ide"] : std::string("2m");
            int ix = (ci.size() >= 1 && ci[0] >= '1' && ci[0] <= '4') ? ci[0] - '1' : 0; bool sl = ci.size() >= 2 && ci[1] == 's';
            std::vector<CDROM_Interface *> cv(1, g_hanacd_cdi); bool r = IDE_CDROM_Attach((signed char)ix, sl, cv, false);
            gh_log(T("hanacd: IDE 장착(전원 뒤) %s (IDE %d%c)"), r ? T("성공") : T("실패"), ix + 1, sl ? 's' : 'm');
        }
        gApp.pon_tick = SDL_GetTicks() | 1u; gApp.pon_pic = PIC_Ticks; g_auto_own_.clear();   /* K-421 */ gApp.loading = true;
        pwr::on_game_start();   /* B: power seq (self-skip) */
        if (!gApp.ft_dir.empty() && !ov::g_font_ok) ov::font_load(gApp.exedir);
        if (!IS_PC98_ARCH && g_hanacd_cdi) g_hanacd_cdi->Addref();   /* the IDE device drops its own reference at reset */
        gh_ibm_core = cpudecoder;
        for (;;) {   /* t51a: 창 안 전환이 요청되면 정리 · 디스크 교체 · 리셋 뒤 같은 창에서 RunMachine 재진입. 요청이 없으면 예전과 같이 한 번 돌고 끝 */
            int sig_ = 0;
            try {
                DOSBOX_RunMachine();
            } catch (int x) {
                gh_log("RunMachine exit signal %d", x); sig_ = x;
            }
            if (!IS_PC98_ARCH && !gApp.dosmode && !gApp.quit && !gApp.inwin_req && (sig_ == 3 || sig_ == 9)) { gh_ibm_reboot(sig_); continue; }
            if (!gApp.inwin_req && !gApp.inwin_timeout) break;
            kh88_stop88();	/* K-359: flush 88 disk writes before switching/restarting; start88 below reloads */
            if (!gh_inwin_cycle()) break;
            if (kh88_pc88_mode()) { if (!kh88_start88()) { gh_boot_fail("kh88.dll"); break; } }
        }
        if (!gApp.bootfail.empty()) gh_boot_fail(gApp.bootfail.c_str());   /* K-337: 부트 영역 빔·못 읽음·부팅 디스크 없음도 「못 엶」 과 같은 끝(토르: 메뉴 + 알림, 그 밖: rc 2) */
        gh_finish(0);
}
