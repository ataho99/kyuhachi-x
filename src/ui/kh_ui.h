/* kh_ui.h -- r012 UI 화면 상태기계. kh_draw.h 위에서 그린다. 입력은 추상 키(UK_*)로 받는다.
 * 호스트가 UiGame 표(제목·디스크명·THMB·슬롯 정보)를 채워 넣고, ui_key() 의 반환 Act 를 처리한다. */
#pragma once
#ifndef KH_PRODUCT   /* t49a (#810/#811): 제품명·부제 상수 - 화면/창/문서 표기는 여기서만 */
#define KH_PRODUCT "Kyuhachi X"
#include <cerrno>
#include "kh_version.h"   /* t52a (#53): 버전 단일 소스 */
#ifndef KH_BUILD_TAG_STR
#define KH_BUILD_TAG_STR ""   /* K-367: 굽기 태그 접미(예: " K367"). 비면 지금과 똑같이 v0.8.2 */
#endif
#define KH_FULLNAME KH_PRODUCT " v" KH_VERSION
#define KH_VER_DISP "v" KH_VER_BASE KH_BUILD_TAG_STR   /* E1R: tag-free menu display · K-367: 태그가 있으면 버전 옆에 판 이름 */
#define KH_VERSION_DISP KH_VERSION KH_BUILD_TAG_STR   /* K-367: build 표시·로그용 (태그 없으면 KH_VERSION 그대로) */
#define KH_DISPNAME KH_PRODUCT " v" KH_VER_BASE KH_BUILD_TAG_STR   /* E1R */
#endif
static void gh_log(const char * fmt, ...);   /* v076zf #4071: 진단 로그 전방선언(전역, 정의는 app/opts_log.h) */
static bool kh_burn_upper_key(void);   /* K-367: 위 화면 어둡기 깨움 - 깨운 키는 삼킴(true). 정의는 app/kh_burn.h */
static bool kh_burn_upper_pointer(void);   /* K-367: 위와 같음(포인터용) */
#include "ui/kh_draw.h"
#include <stdlib.h>
#include <algorithm>
#include <map>
#include <time.h>
#include <string.h>
#include <functional>
#include "settings/kh_ent.h"
#include "settings/kh_settings.h"   /* S5: Settings struct moved out */
#include "input/kh_ukey.h"   /* S6 */
#include "input/kh_ctlzone.h"   /* t859-K: 터치 행 이름 = 조종 바 라벨(LABELS) 재사용 */
#include "text/kh_fontreg.h"
#include "text/kh_fontbake.h"   /* t865: 내 글꼴 가져오기 */
#include "text/kh_hangul_t48.h"   /* t48b: 한글 조합기 */
#include "midi/kh_smf.h"   /* K-088: 전역에 먼저 — screens/mplay.h가 ui 네임스페이스 안에서 include해도 pragma once 오염 없음 */
#include "midi/kh_mplay.h"   /* K-088: 같은 이유(SDL.h는 이 헤더가 직접 포함) */

#include "ui/kh_ui_types.h"   /* S7: ui data types */
#include "settings/kh_share.h"   /* build 5b-2: share code */
#if defined(__ANDROID__)
static bool kha_fontdir_pick(void);   /* E3R: 폴더 고르기 → fontdir 저장 */
static void kha_fontdir_set(const std::string & d);   /* E3R: fontdir 저장 → 다시 찾기 */
static void kha_font_rescan(void);   /* E3R: 글꼴 목록 다시 찾기 */
#endif
namespace ui { struct Ui; }   /* K-171b 2단계: 전방 선언(아래 static 선언용) */
static int g_appsaves_n = 0; static void kha_appsaves_go(void);   /* K-412: saves left in the app's own folder (Android): how many, and the button that brings them */
static bool kha_datadir_pick(void);   /* K-171b 2단계: 데이터 폴더 다시 지정(안드 실물·PC 진단) */
static void kha_datadir_first_no(void);   /* K-171b-fix3 ④: 첫 묻기 No/× 기록(기본 폴더 저장, 다시 묻지 않음) */
static void kha_datadir_startup(ui::Ui & U);   /* K-171b 2단계: 시작 묻기(창이 뜬 뒤, 메뉴 있을 때만) */
/* K-057 B안: 화면에 그리기 직전에만 ACP→UTF-8 (Windows만).
 * 파일 접근(열기·열거·저장 경로)은 ACP 그대로 두어 s2식 읽기 회귀를 만들지 않는다.
 * 이미 UTF-8이면 그대로 돌려주어 이중 변환을 금지한다. 안드·POSIX는 그대로. */
static inline bool kh_is_u8(const std::string & s) {
    size_t i = 0, n = s.size();
    while (i < n) {
        unsigned char c = (unsigned char)s[i];
        if (c < 0x80) { i++; continue; }
        int k = (c >= 0xC2 && c <= 0xDF) ? 1 : ((c & 0xF0) == 0xE0) ? 2 : ((c & 0xF8) == 0xF0 && c <= 0xF4) ? 3 : -1;
        if (k < 0 || i + (size_t)k >= n) return false;
        for (int j = 1; j <= k; j++) if (((unsigned char)s[i + (size_t)j] & 0xC0) != 0x80) return false;
        i += (size_t)k + 1;
    }
    return true;
}
static inline std::string kh_hdd_prefix(const std::string & name) {   /* K-393: 앱이 만든 설치 하드 이름 <id>_hdd_<숫자>.hdi 의 id(소문자) — UI 층 판정용 (설정 층 prof::hdd_app_prefix와 같은 규칙) */
    std::string base = name; { size_t sl = base.find_last_of("\\/"); if (sl != std::string::npos) base = base.substr(sl + 1); }
    size_t p = base.rfind("_hdd_"); if (p == std::string::npos || p == 0) return std::string();
    std::string num = base.substr(p + 5); size_t dt = num.find('.'); if (dt == std::string::npos || dt == 0) return std::string();
    for (size_t q = 0; q < dt; q++) if (num[q] < '0' || num[q] > '9') return std::string();
    std::string ext = num.substr(dt + 1); for (auto & ch : ext) ch = (char)tolower((unsigned char)ch);
    if (ext != "hdi") return std::string();
    std::string pre = base.substr(0, p); for (auto & ch : pre) ch = (char)tolower((unsigned char)ch);
    return pre;
}
static inline std::string kh_disp(const std::string & s) {
#if defined(_WIN32)
    if (s.empty()) return s;
    bool hi = false; for (unsigned char c : s) if (c >= 0x80) { hi = true; break; }
    if (!hi || kh_is_u8(s)) return s;
    return plat::acp_to_u8(s);
#else
    return s;
#endif
}
/* K-068: 「이 작품」 화면의 글꼴 출처 한 줄. 정의는 app/main_core.h (부팅과 같은 실제 프로필 판정). */
static std::string khf_work_line(const std::string &id, const std::string &dir, const std::vector<std::string> &fds);
namespace ui {
namespace bgx { static const int NFX = 14; }   /* 배경 효과 가짓수(끔 포함). 줄 수를 세는 자리가 kh_bgfx.h 보다 앞이라 여기 둔다 */
using namespace ov;

static void (*g_dbedit_cb)(void) = NULL;   /* K-352: set by the app; 도구 탭 「게임 DB 편집」 선택 시 브라우저로 db_editor.html 열기 */
static bool (*g_ui_sq_fn)(void) = 0;   /* K-344: 지금 화면이 정사각에 가까운가(호스트가 채움) */
static std::string g_app_games;   /* K-411: <exe folder>\games in UTF-8, Windows only (empty elsewhere). In settings.ini it is written as "games", so that a copied app folder looks at its own games folder and not at the one it was copied from */
static bool is_app_games(const std::string & d) { if (g_app_games.empty()) return false; size_t n = d.size(); while (n > 0 && (d[n - 1] == '\\' || d[n - 1] == '/')) n--; if (n != g_app_games.size()) return false;
    for (size_t i = 0; i < n; i++) { char a = d[i], b = g_app_games[i]; if (a == '/') a = '\\'; if (a >= 'A' && a <= 'Z') a += 32; if (b >= 'A' && b <= 'Z') b += 32; if (a != b) return false; } return true; }
static bool (*g_ui_panel_fn)(void) = 0;   /* v076c #3851: 아래 화면 조작판이 켜져 있는가(호스트가 채움) */
struct Ui {
    Scr scr = S_MAIN, back = S_MAIN;
    int sel = 0;               /* 현재 화면 선택 줄 */
    int mainsel = 0, pick = 2, cur = 2;  /* cur = 현재 작품 index */
    int slotsel = 0;
    int quitsel = 0, startsel = 0, swapdrv = 0, swapsel = 0;
    static const int MAXG = 256;
    Settings g, t[MAXG]; bool has_t[MAXG] = { false };   bool nofollow[MAXG] = { false }; bool all_global = false; Settings fscratch; unsigned long long ovm[MAXG] = { 0 }; unsigned long long bk_ovm = 0, cb_ovm = 0; int bk_cur = -1;   /* #587: 작품별 개별 값 표시(줄 비트) */   /* t147d: 작품별 「전역 따르기」 끔 표시 · 전역 일괄 · 따르는 중 편집을 버리는 임시 칸 */
    int scope = 0;             /* 0 전역 1 이 작품 */
    int scope_lock = 0;        /* 1 = 메인 설정/이 작품에서 들어옴: 범위가 고정(적용 범위 줄은 읽기 전용) */
    bool ent_from_extra = false, ex_rule_cmd = false; std::string ex_rule_str; int ex_rule_epoch = 0;   /* 실행 방법 목록을 「이 작품」에서 열었나 · 이 작품 폴더에 .cmd 있나 */
    std::string row_name_now; int save_note_pend = 0;   /* 설정 화면에서 지금 고른 줄의 이름 · 값이 바뀐 직후 다음 그림에서 「저장함」 문구를 만든다 */
    std::string save_note; int save_note_until = 0; std::string diag_out; int diag_wait = 0; std::string diag_ans; Scr diag_ret = S_CONF;   /* 저장함 한 줄 · 진단 화면 · K-112C: 진단 진입 출처(설정 S_CONF / 도구 탭 S_PICK) */
    Settings cb_g, cb_t; bool cb_has = false, cb_has_t = false; int cb_scope = 0, cb_cur = -1; std::string cb_fkr, cb_fjp;   /* t52e (#131 ③): 동작 환경 설정 진입 때 값 백업 */
    bool fs_now = false; Scr start_ret = S_MAIN;   /* t52i: fs_now = 호스트가 알려 주는 전체화면 여부 · start_ret = 시작 팝업을 연 화면(S_MAIN/S_PICK) */
    Settings backup; bool backup_has = false;   /* 화면 설정에서 × 로 되돌리기 */
    std::vector<UiGame> games; bool in_game = false; std::string build = "r012"; int kb_vis = 0, kb_btn = 1, kb_sh = 0;   /* t46x: 호스트가 메뉴를 열 때 채우는 화면 키보드 상태(메뉴 글자용) */
    bool dirty = false, save_now = false;   /* t859b: 키·글꼴 확정 즉시 settings.ini 저장 요청 */
    int ts_ms = 0;             /* 애니메이션용 */
    /* K-108: 별/UI 층 분리 캐시(640x400 메뉴 전용). UI 를 두 바탕(0x646464/검정, 별 없음)에 그려
     * pack=[F|glow] 으로 보관(F=(A-B)/100*255). 매 프레임은 별(시간 기반) + 합성 d=star*F/255+glow.
     * 불투명 UI 는 양쪽 동일(F=0 → 그대로), 투명 빈칸은 F=255(별+glow), 상자 안쪽은 F≈178(70%). */
    std::vector<uint32_t> k108_pack; bool k108_ok = false;   /* K-108: [F|R|G|B] 1MB. d = star*F/100 + glow */
    int k108_scr = -1, k108_sel = -1, k108_coarse = -1, k108_doff = 0;
    int k108_fxe = -99, k108_shim = -1, k108_flat = -1, k108_games = -1, k108_cur = -99, k108_lang = -99;
    unsigned k108_hits = 0, k108_miss = 0;
    /* r017: 창 배율(전역) · 작품 추가 */
    int wmult = 0, wmax = 3, winw = 0, winh = 0; int bk_wmult = 0, bk_winw = 0, bk_winh = 0;   /* wmult 0 = 사용자 지정(winw x winh) · wmax = 모니터에 들어가는 최대 배율 */
    std::string gamefolder; std::vector<std::string> add_log; int addsel = 0;
    std::vector<std::string> lang_gid, lang_why; Scr lang_ret = S_ADD; int stem_lvl = 0, stem_w = -1; std::vector<std::string> add_new, add_new_why;   /* #L6: 원판 후보 고르기 화면(0=작품 고르기 1=후보 고르기 · 고르는 중인 작품 index) */   /* t44a (#494): 언어 지정 화면의 대상(id)·자동 판정 근거 / 방금 추가한 작품 */
    enum { WMN = 5 };   /* 표시하는 배율 x1..x5 */
    int wm_next(int d) const {   /* d=+1/-1: 지금보다 큰/작은, 모니터에 들어가는 배율. 없으면 0 */
        int curw = wmult ? 640 * wmult : winw; int best = 0;
        if (d > 0) { for (int m = 1; m <= wmax && m <= WMN; m++) if (640 * m > curw) { best = m; break; } }
        else { for (int m = std::min(wmax, (int)WMN); m >= 1; m--) if (640 * m < curw) { best = m; break; } }
        return best;
    }

    int scope3() const { return scope; }
    void scope_step(int d) { int i = scope + d; if (i < 0) i = 0; if (i > 1) i = 1; scope = i; }   /* #587: 범위는 「전역」 / 「이 작품」 둘뿐 */
    static unsigned long long fbit_of(const std::string & k) { static const char * const KN[57] = { "ratio", "shader", "curve", "bleed", "glow", "scan", "mask", "bgm", "se", "pad", "bmult", "bmode", "boot_global", "bosd", "bsound", "ovbtn", "fpsdisp", "sk_l", "sk_r", "dz_l", "dz_r", "sk_sp", "phos", "dsnd", "dvol", "cpuspd", "pwrseq", "hddhum", "hvol", "vo", "vofs", "cpucore_game", "ovpos_mode", "ovpos_edge", "ovpos_align", "ovpos_free", "ovsize", "ovalpha", "ovauto", "vpos", "vol_fm", "vol_ssg", "vol_ssgv", "vol_rhy", "vol_adp", "vol_p86", "vol_cd", "ch_seen", "fmresp", "midi_path", "midi_sf", "vol_midi", "midi_synth", "midi_reverb", "midi_chorus", "midi_extdev", "tmouse" }; for (unsigned i = 0; i < 57; i++) if (k == KN[i]) return 1ull << i; if (k == "boot") return 1ull << 12; if (k == "cpucore") return 1ull << 31; return 0ull; }   /* #587: 개별 값을 줄 단위로 (K-001: boot/cpucore = 옛 이름 호환) (K-006: midi_path = 비트 49) (K-007: midi_sf = 비트 50) (K-009: vol_midi = 비트 51) (K-066: midi_synth = 비트 52) (K-109: midi_reverb = 비트 53 · midi_chorus = 비트 54) (K-173: midi_extdev = 비트 55) */
    static unsigned long long fbits_all() { return (1ull << 17) - 1ull; }
#define KH_FIELDS(X) X(ratio, 0) X(shader, 1) X(curve, 2) X(bleed, 3) X(glow, 4) X(scan, 5) X(mask, 6) X(bgm, 7) X(se, 8) X(pad, 9) X(bmult, 10) X(bmode, 11) X(boot, 12) X(bosd, 13) X(bsound, 14) X(ovbtn, 15) X(fpsd, 16) X(stk_l, 17) X(stk_r, 18) X(dz_l, 19) X(dz_r, 20) X(stk_sp, 21) X(phos, 22) X(dsnd, 23) X(dvol, 24) X(cpuspd, 25) X(pwrseq, 26) X(hddhum, 27) X(hvol, 28) X(vo, 29) X(vofs, 30) X(cpucore, 31) X(ovpos_mode, 32) X(ovpos_edge, 33) X(ovpos_align, 34) X(ovpos_free, 35) X(ovsize, 36) X(ovalpha, 37) X(ovauto, 38) X(vpos, 39) X(vol_fm, 40) X(vol_ssg, 41) X(vol_ssgv, 42) X(vol_rhy, 43) X(vol_adp, 44) X(vol_p86, 45) X(vol_cd, 46) X(ch_seen, 47) X(fmresp, 48) X(midi_path, 49) X(midi_sf, 50) X(vol_midi, 51) X(midi_synth, 52) X(midi_reverb, 53) X(midi_chorus, 54) X(midi_extdev, 55) X(tmouse, 56)
    Settings overlay(Settings s, int gi) const { if (gi >= 0 && gi < MAXG && ovm[gi]) { const Settings & o = t[gi];
#define KH_X(f, b) if (ovm[gi] & (1ull << b)) s.f = o.f;
        KH_FIELDS(KH_X)
#undef KH_X
    } return s; }
    static unsigned long long diff_bits(const Settings & a, const Settings & b2) { unsigned long long m = 0ull;
#define KH_X(f, b) if (a.f != b2.f) m |= 1ull << b;
        KH_FIELDS(KH_X)
#undef KH_X
        return m; }
    Settings effective(int gi) const { return overlay(follow_base(gi), gi); }
    void sync_t(int gi) { if (gi >= 0 && gi < MAXG) { Settings e = effective(gi); t[gi] = e; } }   /* 이 작품 칸 = 전역(+프로파일) 위에 개별 값을 얹은 모양으로 늘 맞춘다 */
    void ov_set(int gi, unsigned long long m) { if (gi >= 0 && gi < MAXG) { ovm[gi] = m; has_t[gi] = m != 0u; nofollow[gi] = m != 0u; } }
    Settings & eff() { if (scope == 1 && cur >= 0 && cur < MAXG) { sync_t(cur); return t[cur]; } return g; }
    bool dual_row() const {   /* K-342: 「화면 구성」 줄을 보일지 — 보조 화면이 있는 기기(한 번 보이면 그 실행 동안 유지), 또는 싱글로 꺼 둔 상태 */
#if defined(__ANDROID__)
        static bool had_ = false; if ((g_ui_panel_fn && g_ui_panel_fn()) || g.dualscr == 0) had_ = true; return had_;
#else
        return false;
#endif
    }
    std::vector<int> rowids(Scr sc) const {   /* #587: 화면에 보이는 줄의 실제 번호. 이 작품 범위에서는 전역 전용 줄을 숨기고 맨 아래에 「개별 설정 초기화」 */
        std::vector<int> r;
        if (tmini && sc == S_CONF) { r.push_back(53); if (g.touchui == 1) { r.push_back(54); r.push_back(56); } r.push_back(57); r.push_back(58); r.push_back(59); r.push_back(60); r.push_back(55); r.push_back(52); return r; }   /* t862e: 터치 설정 작은 창 = 터치 모드·방향 입력·배치 편집·터치 키 표시 */
        if (sc != S_SCREEN && conf_grp != 0) return pg_rowids();   /* K-392: 소리(1)·조작(2)·시스템(3)·속도(16)·메뉴와 글꼴(17)과 그 하위 묶음 */
        if (sc == S_SCREEN) { const int rt_ = (scope == 1 && cur >= 0 && cur < MAXG) ? effective(cur).ratio : g.ratio;   /* v076c: 16:10 일 때만 화면 위치·세로 이동 줄이 보임(값은 보존) */
            if (scr_fx_pg) { r.push_back(0); r.push_back(12); for (int i = 2; i <= 7; i++) r.push_back(i); r.push_back(13); return r; }   /* K-392 + K-393: 효과 > 적용 범위·프리셋·필터·주사선·마스크·RGB·빛·곡면·형광체 */
            if (scr_osd_pg) { r.push_back(0); r.push_back(19); r.push_back(18); if (scope == 0) r.push_back(20); return r; }   /* K-392 + K-393: 화면에 띄우는 것 > 적용 범위·FPS·배속 표시·뒤로가기 위치 */
            r.push_back(0); r.push_back(1);   /* K-392: 적용 범위·비율 */
            if (rt_ == 1 || (rt_ == 0 && g_ui_sq_fn && g_ui_sq_fn())) { r.push_back(16); r.push_back(17); }   /* K-344: 화면 위치·세로 이동 */
            if (dual_row()) r.push_back(23);   /* K-342: 화면 구성(듀얼/싱글) */
#if !defined(__ANDROID__)
            if (scope == 0) { r.push_back(8); r.push_back(9); }
#endif
            if (scope == 0) r.push_back(24);   /* K-367: 번인 방지(전역만) */
            r.push_back(25); r.push_back(26); return r; }   /* K-392: 효과 > · 화면에 띄우는 것 > 폴더 (25·26 = 화면 공간 폴더 줄) — K-393: 개별 초기화(11)는 설정 첫 장 하나만 */   /* K-392: 배경 효과(14)·메뉴 꾸밈(15)·모양(21)·메뉴 화면비(22)는 메뉴와 글꼴 장으로 이동 */
        else { for (int i = 0; i <= 13; i++) {
#if defined(__ANDROID__)
            const bool a81_ = (i == 3); if (a81_ && scope == 0) r.push_back(81);   /* M3-7: 안드 소리 버퍼는 별 id. #4: 여기서 continue 하면 아래 i==3 블록(디스크 소리 줄)까지 빠진다 */
#else
            const bool a81_ = false;
#endif
            const bool skip = a81_ || (scope == 1 && (i == 3   /* E2R */
            || i >= 11)) || (conf_grp && i != 0 && conf_grp_of(i) != conf_grp); if (!skip) r.push_back(i);
            if (i == 2 && (!conf_grp || conf_grp == 1)) { r.push_back(36); if (in_game && !ln_name.empty()) r.push_back(37); }   /* t831: 음성·PCM 음량 - 효과음 바로 아래 */
            if (i == 2 && (!conf_grp || conf_grp == 1)) {   /* K-095: 안 열린 통로 줄 숨김. 70~76 중 cseen 비트 없는 것은 ri에서 뺀다. 80(MIDI)은 항상. 채널이 하나도 없으면 안내 77. 값 보존(M15c·K-009 그대로) */
                int gg_ = (cur >= 0 && cur < Ui::MAXG && cur < (int)games.size()) ? cur : -1;
                const unsigned cseen_ = (gg_ >= 0 && (scope == 1 || in_game)) ? effective(gg_).ch_seen : g.ch_seen;
                for (int cc_ = 0; cc_ < 7; cc_++) if (cseen_ & (1u << cc_)) r.push_back(70 + cc_);   /* K-009: bit7 MIDI = 줄 80 */
                r.push_back(80);
                if (!(cseen_ & 0x7Fu)) r.push_back(77); r.push_back(78); r.push_back(82); r.push_back(83); r.push_back(84); }   /* 채널 없음 → 안내 한 줄 (K-071: 82 MIDI 음원) (K-109: 83 리버브 + 84 코러스) */
            if (i == 2 && (!conf_grp || conf_grp == 1)) {   /* K-007: 경로 2(사용자 SF)일 때만 SF 파일 선택 */
                const int mp_ = (scope == 1 && cur >= 0 && cur < MAXG && cur < (int)games.size()) ? effective(cur).midi_path : g.midi_path;
                if (mp_ == 2) r.push_back(79); }
#if !defined(__ANDROID__)   /* K-173: 외부 MIDI 선택 때만 장치 줄 (85, 윈도만) */
            if (i == 2 && (!conf_grp || conf_grp == 1)) {
                const int sy_ = (scope == 1 && cur >= 0 && cur < MAXG && cur < (int)games.size()) ? effective(cur).midi_synth : g.midi_synth;
                if (sy_ == 3) r.push_back(85); }
#endif
            if (i == 3 && conf_grp == 1) { r.push_back(16); r.push_back(17); r.push_back(19); r.push_back(20); r.push_back(21); if (scope == 0) { r.push_back(26); /* v076c: 진동 2줄은 조작으로 이동 */ } }
            if (i == 10 && scope == 0 && (!conf_grp || conf_grp == 2)) {   /* E2R */
                if (g.ovpos_mode == 0) { r.push_back(22); r.push_back(23); r.push_back(24); }
                else { r.push_back(22); r.push_back(23); r.push_back(25); }
                r.push_back(48); r.push_back(49); r.push_back(50); } }   /* t848: 오버레이 크기·평소 진하기·패드 연결 시 숨김 */
            if (scope == 1) r.push_back(14);   /* K-060b #8: CONF-15 삭제 — FPS 표시는 화면(SCREEN-19) 한 곳만 */
            if (scope == 0 && (!conf_grp || conf_grp == 2)) { r.push_back(29); r.push_back(30); r.push_back(31); r.push_back(32); r.push_back(33); }   /* kx-touch */
            if (!conf_grp || conf_grp == 3) r.push_back(18);
#if defined(__ANDROID__)
            if (scope == 0 && (!conf_grp || conf_grp == 3)) r.push_back(27);   /* E3R: 글꼴 폴더(전역만, 27; E2R 22와 분리) */
            if (!conf_grp || conf_grp == 3) r.push_back(28);   /* t733: CPU 코어(전역만) */
#if defined(__ANDROID__)
            if (scope == 0 && (!conf_grp || conf_grp == 3)) r.push_back(68);   /* v076c 3852: 앱 아이콘 */
#endif
#endif
            }   /* #639: 15 = FPS display (global only, after the overlay rows) */
        return r; }
    /* #1478 메뉴 개편: 설정 페이지 트리. conf_grp 1 사운드(옛 방식) · 2 조작 · 3 실행환경 · 4 컨트롤러 · 5 터치 조작 · 6 오버레이 · 7 성능 설정 · 8 글꼴 설정 · 9 배속 설정 · 10 표시.
       폴더 줄 id 38 컨트롤러 39 터치 조작 40 오버레이 42 표시 43 성능 설정 44 글꼴 설정 45 배속 설정 · 41 패드 버튼(S_PAD) 46 진단(S_DIAG) 47 부팅 시퀀스 다시 보기. 줄 id·개별값 비트는 그대로 (저장 키 무변경) */
    static int conf_child(int f) { return f == 61 ? 11 : f == 45 ? 12 : f == 39 ? 5 : f == 40 ? 6 : f == 44 ? 8 : f == 38 ? 13 : f == 43 ? 14 : f == 86 ? 15 : 0; }   /* K-392: 38 칩별 음량 · 43 MIDI · 86 디스크 소리 폴더 */
    static int conf_par(int pg) { return (pg == 5 || pg == 6 || pg == 11 || pg == 12) ? 2 : (pg == 13 || pg == 14 || pg == 15) ? 1 : pg == 8 ? 3 : 0; }
    static int conf_folder_of(int pg) { return pg == 11 ? 61 : pg == 12 ? 45 : pg == 5 ? 39 : pg == 6 ? 40 : pg == 8 ? 44 : pg == 13 ? 38 : pg == 14 ? 43 : pg == 15 ? 86 : 0; }
    std::vector<int> pg_leaf(int pg) const {   /* 페이지 안 줄 id (0 적용 범위·14 개별 설정 초기화 제외). 비는 폴더는 숨김 */
        std::vector<int> r; const bool w = scope == 1;
        switch (pg) {
        case 1: { r.push_back(1); r.push_back(2); r.push_back(36);   /* K-392: 소리 첫 장 = 적용 범위(pg_rowids)·BGM·효과음·음성/PCM */
            if (!w) r.push_back(26);   /* 메뉴 클릭음(전역만, 옛 조건 그대로) */
#if !defined(__ANDROID__)
            if (!w) r.push_back(3);   /* 소리 장치(윈도·전역만) — 나무에 없는 줄이라 첫 장에 남김 */
#endif
            if (!pg_leaf(13).empty()) r.push_back(38); if (!pg_leaf(14).empty()) r.push_back(43); if (!pg_leaf(15).empty()) r.push_back(86); break; }
        case 2: { r.push_back(41); if (!pg_leaf(12).empty()) r.push_back(45); if (!pg_leaf(11).empty()) r.push_back(61); if (!pg_leaf(5).empty()) r.push_back(39); if (!pg_leaf(6).empty()) r.push_back(40);
#if defined(__ANDROID__)
   /* K-340: 듀얼로 되돌린 직후 조작판이 뜨기 전 잠깐에도 줄이 안 빠지게 */   /* K-339: 화면 구성(듀얼/싱글) — 보조 화면이 있는 기기, 또는 싱글로 꺼 둔 상태에서만. K-340: 게임 중 「이 작품」 범위에서도 보임(값은 전역) */
#endif
            if (!w && g_ui_panel_fn && g_ui_panel_fn()) r.push_back(69); if (!w) { r.push_back(34); r.push_back(35); } break; }   /* K-390: 패드 버튼 · 패드 스틱 · 마우스 · 터치 · 화면 위 버튼 · 아래 화면 배치[둘] · 진동 · 진동 세기 */
        case 3: { r.push_back(8); if (!in_game && cur >= 0 && cur < (int)games.size()) r.push_back(47);   /* K-392: 시스템 = 부팅 시퀀스 · 다시 보기 · 데이터 폴더 · 특별 설정 · 진단 (CPU·배속·언어·글꼴은 새 장으로) */
            if (g_appsaves_n > 0 && !w && !in_game) r.push_back(90);   /* K-412 */
            if (ov::g_kha_datadir_ui && !w) r.push_back(15);   /* K-171b 2단계: 데이터 폴더(전역만, 안드·PC 진단) */
            if (w && env.special && cur >= 0 && cur < (int)games.size() && env.special(cur, NULL, false) >= 0) r.push_back(87);   /* K-342: 특별 설정(있는 게임, 이 작품 범위만) */
            if (!w || in_game) r.push_back(46);   /* 진단> · v076zn: 게임 중에도 보임 */
            if (!(scope_lock && scope == 1)) { r.push_back(88); r.push_back(89); }   /* K-393: 조작 안내·정보·라이선스는 시스템 장 안으로 (wk에서는 숨김 — 옛 첫 장 조건 그대로) */
            break; }
        case 5: r.push_back(42); if (!w) { r.push_back(53); if (g.touchui == 1) r.push_back(54); r.push_back(52); if (in_game) r.push_back(55); r.push_back(29); r.push_back(30); } break;   /* K-390: 터치 키 배치(42)는 양 범위, 나머지 터치 줄은 전역만 */
        case 6: if (scope == 0 && g_ui_panel_fn && g_ui_panel_fn()) r.push_back(67); r.push_back(10); r.push_back(22); r.push_back(23); r.push_back((((scope == 1 && cur >= 0 && cur < MAXG) ? effective(cur).ovpos_mode : g.ovpos_mode) == 0) ? 24 : 25); r.push_back(48); r.push_back(49); r.push_back(50); break;   /* v076c: 배속 표시·FPS·뒤로가기 위치는 화면으로 이동 */
        case 7: r.push_back(18);
#if defined(__ANDROID__)
            if (!w) r.push_back(28);
#endif
            break;
        case 8: if (in_game && w) { r.push_back(51); r.push_back(11); r.push_back(12); break; }   /* v076zn: 게임 중 글꼴 페이지는 이 작품 범위에서도 줄이 보임 */
#if defined(__ANDROID__)
            if (!w) r.push_back(27);
#endif
            if (!w) { r.push_back(51); r.push_back(11); r.push_back(12); } break;
        case 9: r.push_back(5); r.push_back(6); r.push_back(7); break;
        case 10: if (!w) { r.push_back(29); r.push_back(30); } break;   /* t869: 31(마우스 클릭 표시)은 마우스 페이지로 */
        case 11: if (!w) { r.push_back(32); r.push_back(57); r.push_back(59); r.push_back(58); r.push_back(60); if (g.touchui == 1) r.push_back(56); r.push_back(31); } break;   /* K-390: 스틱 5줄은 패드 스틱 장으로 */
        case 12: r.push_back(62); r.push_back(63); r.push_back(64); r.push_back(65); r.push_back(66); break;   /* K-390: 패드 스틱 장 (전역·이 작품 공통) */
        case 13: { int gg_ = (cur >= 0 && cur < (int)games.size()) ? cur : -1; const unsigned cse_ = (gg_ >= 0 && (scope == 1 || in_game)) ? effective(gg_).ch_seen : g.ch_seen;   /* K-392: 칩별 음량 (K-095 조건 그대로) */
            for (int cc_ = 0; cc_ < 7; cc_++) if (cse_ & (1u << cc_)) r.push_back(70 + cc_);
            if (!(cse_ & 0x7Fu)) r.push_back(77);   /* 채널 없음 안내 — 칩별 음량 묶음에 남김 */
            r.push_back(78);
#if defined(__ANDROID__)
            if (scope == 0) r.push_back(81);
#endif
            if (in_game && !ln_name.empty()) r.push_back(37); break; }
        case 14: { r.push_back(80); r.push_back(82); const int mp_ = (scope == 1 && cur >= 0 && cur < MAXG && cur < (int)games.size()) ? effective(cur).midi_path : g.midi_path; if (mp_ == 2) r.push_back(79); r.push_back(83); r.push_back(84);   /* K-392: MIDI 묶음 */
#if !defined(__ANDROID__)
            { const int sy_ = (scope == 1 && cur >= 0 && cur < MAXG && cur < (int)games.size()) ? effective(cur).midi_synth : g.midi_synth; if (sy_ == 3) r.push_back(85); }
#endif
            break; }
        case 15: r.push_back(16); r.push_back(17); r.push_back(19); r.push_back(20); r.push_back(21); break;   /* K-392: 디스크 소리 묶음 */
        case 16: r.push_back(18);   /* K-392: 속도 장 */
#if defined(__ANDROID__)
            r.push_back(28);   /* K-393: CPU 코어는 범위 상관없이 (K391 조건으로 되돌림) */
#endif
            r.push_back(5); r.push_back(6); r.push_back(7); break;
        case 17: { if (!w) r.push_back(13);   /* K-392: 메뉴와 글꼴 장 — 언어(13)·메뉴 글꼴(51)·게임 글꼴 둘(11·12) */
            if (!w || in_game) { r.push_back(51); r.push_back(11); r.push_back(12); }   /* 옛 글꼴 장 조건 그대로 */
#if defined(__ANDROID__)
            if (!w) r.push_back(27);   /* 글꼴 폴더(안드·전역만) */
#endif
            if (!w) { r.push_back(14); r.push_back(15); r.push_back(21); r.push_back(22); }   /* 화면 줄 넷(배경 효과·메뉴 꾸밈·모양·메뉴 화면비)은 이 장에서만 conf id로 다룬다(screen.h 참조) */
#if defined(__ANDROID__)
            if (!w || in_game) r.push_back(68);
#endif
            break; }
        default: break; }
        return r; }
    std::vector<int> pg_rowids() const { std::vector<int> r; r.push_back(0); const std::vector<int> l = pg_leaf(conf_grp); r.insert(r.end(), l.begin(), l.end()); return r; }   /* K-390: 개별 초기화(14)는 이 작품 설정 첫 장으로 옮김 */
    std::vector<int> hub_items() const {   /* K-392: 설정 첫 장 줄 코드 (0 화면·1 소리·2 조작·3 속도(16)·4 메뉴와 글꼴(17)·5 시스템(3)·6 조작 안내·7 정보) — 비는 묶음은 줄을 숨김 */
        std::vector<int> r; r.push_back(0); r.push_back(1); r.push_back(2);
        if (!pg_leaf(16).empty()) r.push_back(3);
        if (!pg_leaf(17).empty()) r.push_back(4);
        r.push_back(5);   /* K-393: 조작 안내·정보는 시스템 장 안으로 — 첫 장은 여섯 줄까지 */
        return r; }
    int hub_idx_of_grp(int g) const { const int want = g == 1 ? 1 : g == 2 ? 2 : g == 16 ? 3 : g == 17 ? 4 : g == 3 ? 5 : -1; const std::vector<int> h = hub_items(); for (size_t i = 0; i < h.size(); i++) if (h[i] == want) return (int)i; return 0; }   /* K-392: conf_grp → 첫 장 줄 위치 */
    bool save_from_start = false;
    bool pad_from_game = false;   /* K-060b #15: GAME 바로가기로 S_PAD에 들어오면 × = GAME으로 */
    bool nav_skip = false;   /* 페이지 이동 직후 줄 위치 되돌리기(Gd) 건너뜀 */
    static unsigned long long indiv_bit(Scr s, int id);   /* build 9: own-value bit of a settings line (0 = none) */
    int rowidx(Scr sc, int id) const { std::vector<int> r = rowids(sc); for (size_t i = 0; i < r.size(); i++) if (r[i] == id) return (int)i; return 0; }
    Settings follow_base(int gi) const {   /* 전역 + 프로파일 값(화면 효과 키 제외). 개별 값은 overlay 가 얹는다 */
        Settings s = g; if (gi >= 0 && gi < (int)games.size()) { std::map<std::string, std::string> m = games[gi].ov; static const char * const fxk[] = { "ratio", "shader", "curve", "bleed", "glow", "scan", "mask", "fx", "phos" }; for (const char * k : fxk) m.erase(k); apply_ov(s, m); }
        return s; }
    Settings & edit() { return eff(); }   /* #587: 이 작품 범위의 값 쓰기는 이 작품 칸에 - 끝난 뒤 키 처리부가 바뀐 줄만 개별 값으로 표시 */
    const UiGame * game() const { return (cur >= 0 && cur < (int)games.size()) ? &games[cur] : NULL; }
    /* t48b2 (#632): 실행 막는 사유(block)는 작품 id 로 찾는다 — 배열 위치(행 gi · 현재 cur)로 곧바로 읽지 않는다. 회색 표시 · 시작 팝업 · 정보칸 · 슬롯 불러오기가 모두 이 세 함수를 쓴다 */
    const std::string & blk_id(const std::string & id) const { static const std::string E; if (id.empty()) return E; for (size_t i = 0; i < games.size(); i++) if (games[i].id == id) return games[i].block; return E; }
    const std::string & blk_cur() const { const UiGame * g = game(); return blk_id(g ? g->id : std::string()); }
    const std::string & dn_cur() const { static const std::string E; const UiGame * g = game(); if (!g || g->id.empty()) return E; for (size_t i = 0; i < games.size(); i++) if (games[i].id == g->id) return games[i].dosnote; return E; }   /* 2d (#580): 막지 않는 작품의 안내(DOS 프롬프트로 열림 사유) */
    const std::string & blk_row(int gi) const { int ei = row_ent(gi); int tg = (ei >= 0 && games[gi].ents[ei].vgi >= 0 && games[gi].ents[ei].vgi < (int)games.size()) ? games[gi].ents[ei].vgi : gi; return blk_id(games[tg].id); }
    /* ================================================================ t39: 목록(탭·정렬) · 실행 방법 · 글꼴 */
    enum { TAB_ALL, TAB_FAV, TAB_REC, TAB_PAT, TAB_TOOL };   /* v076zu #4102-47: 전체 · 즐겨찾기 · 최근 · 패치(번역 패치가 있는 작품) */   /* K-049: 도구 (tools\ kind=tool) */
    enum { SM_TITLE, SM_ORIG, SM_YEAR, SM_COMPANY, SM_RECENT, SM_PLAY, SM_CUSTOM, SM_N };
    int tab = TAB_ALL, sortm = SM_RECENT; bool sortfav = true;
    /* K-404 · K-409 기종 메뉴: 게임이 있는 기종이 둘 이상이면(msplit) 메인의 「작품 선택」 이 그 기종들 줄로 나뉘고 목록은 그 기종만. 기종 1 = PC-98, 2 = PC-88, 3 = 도스. mach 0 = 나누지 않음 */
    enum { MACH_N = 3, MID_TOOL = MACH_N + 1, MID_SET, MID_QUIT };
    static unsigned & mset_() { static unsigned v = 0; return v; } int mach = 0, machtab[MACH_N + 1] = { -1, -1, -1, -1 }; std::string machid[MACH_N + 1];   /* mset_ 의 1<<m = 그 기종의 게임이 있음 */
    static int gm_mach(const UiGame & g) { return g.machine == "pc88" ? 2 : g.machine == "dos" ? 3 : 1; }
    unsigned calc_mset() const { unsigned v = 0; for (auto & g : games) if (!g.istool && g.variant_of.empty() && !g.id.empty()) v |= 1u << gm_mach(g); return v; }
    static int mcount() { int n = 0; for (int m = 1; m <= MACH_N; m++) if (mset_() >> m & 1u) n++; return n; }
    static bool msplit() { return mcount() > 1; }
    static bool h88_() { return (mset_() >> 2 & 1u) != 0; }                                /* PC-88 게임이 있다(버튼 화면의 안내) */
    static int mbase() { return msplit() ? 4 + mcount() : 5; }                             /* 메인 메뉴 줄 수 = 최근 실행 첫 줄 번호 */
    static int mid(int row) {   /* 줄 번호 → 뜻: 0 시작, 1~3 기종(안 나누면 1 = 작품 선택), MID_TOOL · MID_SET · MID_QUIT */
        if (row <= 0) return 0;
        if (!msplit()) return row == 1 ? 1 : MID_TOOL + row - 2;
        for (int m = 1; m <= MACH_N; m++) if (mset_() >> m & 1u) if (--row == 0) return m;
        return MID_TOOL + row - 1; }
    static int mrow(int id) { for (int r = 0; r < mbase(); r++) if (mid(r) == id) return r; return 1; }
    static int mdi(int row) { const int d = row < mbase() ? mid(row) : 0; return d < 1 ? 0 : d <= MACH_N ? 1 : d - MACH_N + 1; }   /* 설명 줄 차례: 시작 · 작품 · 도구 · 설정 · 끝내기 */
    static int mpitch() { return mbase() > 6 ? 19 : mbase() > 5 ? 22 : 26; }
    static std::string disk_tr(std::string s) {   /* K-410: "FD 2장 + 오프닝" is kept in Korean in the list cache; the language may change later, so it is translated when drawn */
        const std::string u = "장"; for (size_t p = 1; (p = s.find(u, p)) != std::string::npos;) { if (s[p - 1] < '0' || s[p - 1] > '9') { p += u.size(); continue; }
            std::string t = phr_("장"); if (t == " disks" && s[p - 1] == '1' && (p < 2 || s[p - 2] == ' ')) t = " disk"; s.replace(p, u.size(), t); p += t.size(); }
        for (const char * k : { " + 오프닝", "  함께 있는 이미지: " }) { const size_t p = s.find(k); if (p != std::string::npos) s.replace(p, strlen(k), phr_(k)); }
        return s; }
    static const char * mach_name(int m) { return m == 3 ? phr_("mach_dos") : m == 2 ? "PC-88" : "PC-98"; }
    const char * list_name() const { return !msplit() || !mach ? phr_("작품 선택") : mach_name(mach); }
    void follow_mach(int m) {
        if (mach == m) return;
        if (mach) { machtab[mach] = tab; const int b = base_of(cur); if (b >= 0 && b < (int)games.size() && !games[b].istool && gm_mach(games[b]) == mach) machid[mach] = games[b].id; }
        mach = m; if (machtab[m] >= 0) tab = machtab[m];
    }
    void set_mach(int m) {   /* 메인에서 그 기종으로 들어감: 전에 고르던 작품, 없으면 마지막에 한 작품, 그것도 없으면 첫 줄 */
        follow_mach(m); int t = -1; long long best = 0;
        for (size_t i = 0; i < games.size() && !machid[m].empty(); i++) if (games[i].id == machid[m]) t = (int)i;
        if (base_of(cur) >= 0 && base_of(cur) < (int)games.size() && !games[base_of(cur)].istool && gm_mach(games[base_of(cur)]) == m) t = cur;
        if (t < 0) for (size_t i = 0; i < games.size(); i++) if (!games[i].istool && games[i].variant_of.empty() && gm_mach(games[i]) == m && (t < 0 || games[i].last_run > best)) { t = (int)i; best = games[i].last_run; }
        rebuild_vis(t < 0 ? cur : t); dirty = true;
    }
    std::vector<int> vis, rent;   /* vis: 목록에 보이는 작품(index) 순서 · rent[작품]: 행이 가리키는 실행 방법(ents index, -1 = 자동) */
    std::string sel_entry;        /* 고른 실행 방법 이름 - 실행 요청(Act.entry)에 실려 간다. 빈칸 = 폴더 기본 */
    bool reorder = false; long long now_s = 0; Env env;
    std::vector<UiFont> fonts, mfonts; std::string font_kr, font_jp, font_ui = "builtin"; int mfont_ver = 0; bool mfont_chosen = false; ov::BmpFont mbmp; std::string mbmp_name; int lang = 0; bool lang_chg = false, lang_seen = false, font_first_jp = false; int lang_lock_until = 0;   /* t52g (#133): UI 언어 0 한국어 1 English 2 にほんご (전역 전용 · settings.ini [global] ui_lang=) · K-037: 전환은 문구만 갈아끼움(목록 재로딩 없음) · lang_lock_until(ts_ms) 안에는 언어 키를 먹지 않음(한 번 눌러 한 칸 + 전환 중 입력 막기) */   /* 글꼴 폴더 목록 · 전역 선택(빈칸 = 기본) */   /* t859: menufont 없을 때 기본 mg12 → galmuri14b (슨상 결정 2026-11-20) */
    static const char * tab_name(int t) { const char * n[] = { phr_("전체"), phr_("즐겨찾기"), phr_("최근"), phr_("패치"), phr_("tab_s_tool") }; return n[t < 0 || t > 4 ? 0 : t]; }
    void lang_step(int dl) {   /* K-037: UI 언어 한 칸(←→·○). 전환 중이거나 250ms 안 연타는 먹지 않음 — 한 번 눌러 한 칸 */
        if (ts_ms < lang_lock_until) return;
        lang_lock_until = ts_ms + 250;
        lang = (lang + dl + 3) % 3; phr_set_lang(lang); lang_chg = true; dirty = true;
    }
    static const char * sort_name(int m) { static const char * n[] = { phr_("제목"), phr_("원제"), phr_("연도"), phr_("제작사"), phr_("최근 실행"), phr_("자주 실행"), phr_("사용자 지정") }; return n[m < 0 || m >= SM_N ? 0 : m]; }
    static const char * sort_id(int m) { static const char * n[] = { "title", "orig", "year", "company", "recent", "play", "custom" }; return n[m < 0 || m >= SM_N ? 0 : m]; }
    static int sort_from(const std::string & s) { for (int i = 0; i < SM_N; i++) if (s == sort_id(i)) return i; return SM_RECENT; }
    static const char * tab_id(int t) { static const char * n[] = { "all", "fav", "rec", "pat", "tool" }; return n[t < 0 || t > 4 ? 0 : t]; }
    static int tab_from(const std::string & s) { for (int i = 0; i < 5; i++) if (s == tab_id(i)) return i; return TAB_ALL; }   /* 예전 저장값(ko/jp/un)은 전체로 */

    /* ---- 제목 도우미 (#288): 자리마다 정한 규칙으로 줄인다 */
    static std::string short_of(const UiGame & g) { return kh_disp(g.short_t.empty() ? auto_short(g.title) : g.short_t); }
    static std::string ttl_fit(const UiGame & g, int px) { return fit_title(short_of(g), px); }
    static std::string ttl_suf(const UiGame & g, const char * suf, int px) { int sw = tw(std::string(" ") + suf); return fit_title(short_of(g), px - sw) + " " + suf; }
    /* t44a (#494): 작품 언어 표시 — 사용자 지정(lang_exp) > 자동 판정 */
    static std::string lang_label(const UiGame & g) { if (g.lang_exp == "ko") return phr_("한글판 (지정)"); if (g.lang_exp == "jp") return phr_("원판 일본어 (지정)"); if (g.lang == "ko") return phr_("한글판 (gamedb)"); if (g.lang == "jp") return phr_("원판 일본어 (gamedb)"); return phr_("미분류"); }
    int gidx_of(const std::string & id) const { for (size_t i = 0; i < games.size(); i++) if (games[i].id == id) return (int)i; return -1; }
    void open_lang(const std::vector<std::string> & ids, const std::vector<std::string> & why, Scr ret) { lang_gid = ids; lang_why = why; lang_ret = ret; if (lang_why.size() < lang_gid.size()) lang_why.resize(lang_gid.size()); sel = 0; scr = S_LANG; }
    void d_lang(Canvas & c);
    /* #L6: 이름 줄기 점수로 자동 연결이 안 된 작품(후보가 있고 gamedb_nk 번호가 아직 없는 것) — 사람이 후보 3개 중 고른다 */
    std::vector<int> stem_targets() const { std::vector<int> r; for (size_t i = 0; i < games.size(); i++) if (!games[i].id.empty() && games[i].variant_of.empty() && !games[i].stemc.empty() && games[i].nkgid.empty()) r.push_back((int)i); return r; }
    void open_stem() { stem_lvl = 0; stem_w = -1; sel = 0; scr = S_STEM; }
    void d_stem(Canvas & c);
    void k_stem(UKey k, Act & a);
    /* kx-clean: 목록 정리 (S_TIDY, screens/tidy.h · host 쪽 app/tidy.h) */
    std::vector<TidyRow> tidy_rows; std::vector<char> tidy_mark; int tidy_lvl = 0, tidy_filt = 0, tidy_ms = 0, tidy_keep = 0, tidy_ia = -1, tidy_ib = -1;   /* lvl 0 목록 · 1 메뉴 · 2 남길 쪽 고르기 / filt 0 전체 1 원본 없음만 2 숨긴 항목 */
    std::string tidy_msg, tidy_keep_id, tidy_drop_id; std::vector<std::string> tidy_ids;   /* host 가 읽는 입력: 대상 id 들 · 합치기의 남길/없앨 id */
    std::vector<int> tidy_vis() const; int tidy_nmark() const; std::vector<int> tidy_picked(int cursor_row) const;
    Scr tidy_ret = S_ADD; std::string tidy_goto;   /* 목록 정리에서 × 로 돌아갈 화면 · 처음 커서를 둘 작품 id */
    void open_tidy(Act & a) { tidy_lvl = 0; tidy_filt = 0; tidy_ms = 0; tidy_msg.clear(); sel = 0; tidy_ret = S_ADD; tidy_goto.clear(); scr = S_TIDY; a.t = A_TIDY; a.arg = 0; }
    void open_tidy_for(Act & a, const std::string & id) { open_tidy(a); tidy_filt = 1; tidy_ret = S_PICK; tidy_goto = id; tidy_msg = phr_("원본 없음 - △ 메뉴: 다시 찾기 / 빼기"); }
    void tidy_apply_goto() { if (tidy_goto.empty() || tidy_rows.empty()) return; std::vector<int> v = tidy_vis(); for (size_t i = 0; i < v.size(); i++) if (tidy_rows[v[i]].id == tidy_goto) { sel = (int)i; break; } tidy_goto.clear(); }
    void d_tidy(Canvas & c); void k_tidy(UKey k, Act & a); void tidy_menu_do(int mi, Act & a);
    /* kx-cheat: in-game cheat screen (screens/cheat.h, host side app/kh_cheat.h) */
    int ch_lvl = 0, ch_sel = 0, ch_pad = 0, ch_pick = 0, ch_tgt = 0, ch_n = -1, ch_conf = -1; std::string ch_buf, ch_val, ch_wval, ch_msg; std::vector<std::string> ch_lines;
    int ch_op(int op, int idx, long long v, std::string & io); long long ch_num(const std::string & s) const; void ch_lines_of(const std::string & io);
    void open_cheat(); void d_cheat(Canvas & c); void k_cheat(UKey k, Act & a);
    static std::string ttl_full(const UiGame & g, int px) { return fit_title(kh_disp(g.title), px); }

    int base_of(int g) const { if (g < 0 || g >= (int)games.size()) return g; int b = games[g].base; return b >= 0 && b < (int)games.size() ? b : g; }
    std::vector<int> vents(int gi) const { std::vector<int> r; if (gi < 0 || gi >= (int)games.size()) return r; for (size_t i = 0; i < games[gi].ents.size(); i++) if (!games[gi].ents[i].hidden) r.push_back((int)i); return r; }
    /* t41 (#306): 탭이 실행 언어를 정한다 — 한글판 탭은 원판(jp) 항목을, 원판 일본어 탭은 jp 가 아닌 항목을 ←→ 순환·행 표시에서 뺀다. 전체 탭은 전부. 항목 언어가 비면 작품 언어를 따른다. 걸러서 비면 전부(안전). 편집 메뉴(vents)는 그대로 전부 본다. */
    std::vector<int> tvents(int gi) const {
        std::vector<int> v = vents(gi); if (tab != TAB_PAT || gi < 0 || gi >= (int)games.size()) return v;
        const UiGame & g = games[gi]; std::vector<int> r;
        for (int i : v) { const std::string & el = g.ents[i].lang.empty() ? g.lang : g.ents[i].lang; if (el != "jp") r.push_back(i); }
        return r.empty() ? v : r;
    }
    int row_ent(int gi) const {   /* 행이 지금 가리키는 실행 방법. 정의가 없으면 -1(자동 판정) */
        std::vector<int> v = tvents(gi); if (v.empty()) return -1; const UiGame & g = games[gi];
        if (gi < (int)rent.size() && rent[gi] >= 0) for (int i : v) if (i == rent[gi]) return i;
        if (!g.defent.empty()) for (int i : v) if (g.ents[i].vgi < 0 && g.ents[i].name == g.defent) return i;
        for (int i : v) if (g.ents[i].vgi < 0) return i;
        return v[0];
    }
    bool row_in_tab(int gi) const {
        const UiGame & g = games[gi]; if (!g.variant_of.empty()) return false;
        if (g.istool) return tab == TAB_TOOL;   /* K-049: 도구는 도구 탭에만, 게임 목록에 없음 */
        if (tab == TAB_TOOL) return false;   /* K-112: 도구가 아닌 게임은 도구 탭에 없음(앞 줄 istool만 도구 탭) */
        if (msplit() && mach && gm_mach(g) != mach) return false;   /* K-404 */
        if (tab == TAB_ALL) return true; if (tab == TAB_FAV) return g.fav; if (tab == TAB_REC) return g.last_run > 0;
        return !g.plang.empty();   /* 패치: 한글판 판정(lang=ko)이거나 폴더 이름 표지(_kr _en _zh …)가 있는 작품 */
    }
    int ent_warn(int gi, int ei) {   /* 1 = 경고 있음 */
        if (gi < 0 || gi >= (int)games.size() || ei < 0 || ei >= (int)games[gi].ents.size()) return 0;
        UiEnt & e = games[gi].ents[ei]; if (e.warn >= 0) return e.warn;
        e.warn = 0; if (e.pseudo || !env.has_img) return 0;
        int tg = e.vgi >= 0 ? e.vgi : gi; std::vector<ent::Issue> is = ent::validate(e.kv, [&](const std::string & n) { return env.has_img(tg, n); });
        for (auto & i : is) if (i.err) { e.warn = 1; e.warn_msg = i.msg; break; }
        return e.warn;
    }
    int row_warn(int gi) { int ei = row_ent(gi); return ei >= 0 ? ent_warn(gi, ei) : 0; }
    int pos_of(int g) const { for (size_t k = 0; k < vis.size(); k++) { int gi = vis[k]; if (gi == g) return (int)k; for (auto & e : games[gi].ents) if (e.vgi == g && e.vgi >= 0) return (int)k; } return 0; }
    int game_cur = -1;   /* K-142: 마지막으로 고른 작품(도구 제외) — 도구에서 메인으로 나오면 되돌린다 */
    int last_played() const { int b = -1; for (int i = 0; i < (int)games.size(); i++) if (!games[i].istool && games[i].last_run > 0 && (b < 0 || games[i].last_run > games[b].last_run)) b = i; return b >= 0 ? b : game_cur; }
    /* 0.8.3: with no game played yet the current entry could be a tool (Diagnostics), so Start game did not mean the game just added. Outside the tool tab it is always a game when there is one */
    void cur_to_game(bool start = false) {
        if ((tab == TAB_TOOL && !start) || (cur >= 0 && cur < (int)games.size() && !games[cur].istool)) return;
        int t = last_played(); if (t < 0 || t >= (int)games.size() || games[t].istool) { t = -1; for (int i = 0; i < (int)games.size() && t < 0; i++) if (!games[i].istool && games[i].variant_of.empty() && !games[i].id.empty()) t = i; }
        if (t >= 0) { cur = t; pick = t; sel_entry.clear(); if (tab == TAB_TOOL) tab = gtab; }
    }
    void note_game_cur() { if (cur >= 0 && cur < (int)games.size() && !games[cur].istool) game_cur = cur; }
    void sync_cur() {
        note_game_cur();
        if (pick >= 0 && pick < (int)vis.size()) { int gi = vis[pick], ei = row_ent(gi); const UiEnt * e = ei >= 0 ? &games[gi].ents[ei] : NULL; cur = (e && e->vgi >= 0) ? e->vgi : gi; sel_entry = (e && e->vgi < 0 && !e->pseudo) ? e->name : std::string(); }
    }
    static int cls_of(uint32_t cp) { if (cp >= 0xAC00 && cp <= 0xD7A3) return 0; if (cp < 0x80 && isalpha((int)cp)) return 1; if (cp < 0x80 && isdigit((int)cp)) return 2; return 3; }
    static std::string title_key(const std::string & in) {   /* 맨 앞 기호·「한글판」 접두 무시, 한글 → 영문 → 숫자 → 기타 */
        const char * p = in.c_str();
        for (;;) { const char * q = p; uint32_t cp = u8next(q); if (!cp) break; bool skip = cp < 0x80 ? !isalnum((int)cp) : (cp == 0x300C || cp == 0x300E || cp == 0x3010 || cp == 0x2018 || cp == 0x201C || cp == 0x3000 || cp == 0xFF3B); if (!skip) break; p = q; }
        std::string s = p; const std::string han = phr_("한글판"); if (s.compare(0, han.size(), han) == 0) { s = s.substr(han.size()); size_t i = 0; while (i < s.size() && (s[i] == ' ' || s[i] == '-')) i++; s = s.substr(i); }
        const char * r = s.c_str(); uint32_t first = u8next(r); std::string o(1, (char)('0' + cls_of(first))); for (char ch : s) o += (ch >= 'A' && ch <= 'Z') ? (char)(ch + 32) : ch; return o;
    }
    static int year_of(const UiGame & g) { for (size_t i = 0; i + 3 < g.year.size(); i++) if (isdigit((unsigned char)g.year[i]) && isdigit((unsigned char)g.year[i + 1]) && isdigit((unsigned char)g.year[i + 2]) && isdigit((unsigned char)g.year[i + 3])) return atoi(g.year.substr(i, 4).c_str()); return 99999; }
    long long row_last(int gi) const { long long m = games[gi].last_run; for (auto & e : games[gi].ents) if (e.vgi >= 0 && e.vgi < (int)games.size()) m = std::max(m, games[e.vgi].last_run); return m; }
    int row_play(int gi) const { int s = games[gi].play_s; for (auto & e : games[gi].ents) if (e.vgi >= 0 && e.vgi < (int)games.size()) s += games[e.vgi].play_s; return s; }
    bool less_rows(int a, int b) const {
        const UiGame & A = games[a], & B = games[b];
        if (sortfav && A.fav != B.fav) return A.fav;
        switch (sortm) {
        case SM_ORIG: { bool ea = A.orig.empty(), eb = B.orig.empty(); if (ea != eb) return eb; if (!ea) { int c = title_key(A.orig).compare(title_key(B.orig)); if (c) return c < 0; } break; }
        case SM_YEAR: { int ya = year_of(A), yb = year_of(B); if (ya != yb) return ya < yb; break; }
        case SM_COMPANY: { bool ea = A.company.empty(), eb = B.company.empty(); if (ea != eb) return eb; if (!ea && A.company != B.company) return A.company < B.company; break; }
        case SM_RECENT: { long long la = row_last(a), lb = row_last(b); if (la != lb) return la > lb; break; }
        case SM_PLAY: { int pa = row_play(a), pb = row_play(b); if (pa != pb) return pa > pb; break; }
        case SM_CUSTOM: { int oa = A.order_n > 0 ? A.order_n : (1 << 30), ob = B.order_n > 0 ? B.order_n : (1 << 30); if (oa != ob) return oa < ob; break; }
        default: break;
        }
        int c = title_key(A.title).compare(title_key(B.title)); if (c) return c < 0; return a < b;
    }
    void rebuild_vis(int keep_game = -2) { note_game_cur();
        int keep = keep_game == -2 ? cur : keep_game;
        { const int was = mbase(), id0 = mainsel < was ? mid(mainsel) : 0; mset_() = calc_mset(); mainsel = mainsel >= was ? mainsel + mbase() - was : mrow(id0);   /* K-404: 줄이 늘거나 줄면 고르던 줄을 따라간다 */
          const int kb = base_of(keep); if (!msplit()) mach = 0; else if (tab != TAB_TOOL && kb >= 0 && kb < (int)games.size() && !games[kb].istool) follow_mach(gm_mach(games[kb])); else if (!mach) mach = 1; }
 if (rent.size() < games.size()) rent.resize(games.size(), -1);
        vis.clear(); for (size_t i = 0; i < games.size(); i++) if (row_in_tab((int)i)) vis.push_back((int)i);
        std::stable_sort(vis.begin(), vis.end(), [&](int a, int b) { return less_rows(a, b); });
        pick = pos_of(keep); if (pick >= (int)vis.size()) pick = 0; sync_cur(); pick_seen = -1;
    }
    void renumber_order() { for (size_t k = 0; k < vis.size(); k++) games[vis[k]].order_n = (int)(k + 1) * 10; }
    /* 처음 한 번: 마지막 작품이 탭에 안 보이면 탭을 맞춘다 */
    void fit_tab_to_cur() { int b = base_of(cur); if (b < 0 || b >= (int)games.size()) return; mset_() = calc_mset(); if (msplit() && !games[b].istool) follow_mach(gm_mach(games[b])); if (row_in_tab(b)) return; tab = TAB_ALL; }

    /* ---- 편집 상태 */
    int eg = -1;                 /* 편집 대상 작품(user.ini 를 쓸 폴더) */
    int entg = -1;               /* 실행 방법 목록의 행 작품(base) */
    std::string en_orig; bool enew = false; ent::Kv ed, ed0; std::string ed_name, ed_name0; bool ed_setdef = false;
    std::string msg;             /* 한 줄 알림 */
    std::string yn_msg[3]; int yn_act = 0, ynsel = 1, yn_frames = 0, yn_lock_frames = 18;   /* t854: 확인창이 열린 뒤 18프레임(≈0.3초) 방향 입력 무시 */ Scr yn_ret = S_MAIN; int yn_arg = 0;
    enum { YN_ALLGAMES = 900, YN_DISCARD = 0, YN_DELETE, YN_TEST, YN_INSTDONE, YN_RESET, YN_TITLE, YN_MAINMENU, YN_DELSLOT, YN_DISKRESET, YN_INDIVRESET, YN_INDIVALL, YN_PREDEL, YN_TIDYHIDE, YN_TIDYMERGE, YN_TIDYDEL, YN_KEYDISCARD, YN_RESTART, YN_DATADIR_FIRST, YN_DATADIR_RETRY, YN_SPECIAL, YN_DFPUT };   /* t52e (#131) · K-060b #11: KEYSEQ 되묻기 · K-041b: 게임 재시작 확인(맨 끝 추가) · K-171b 2단계: 데이터 폴더 묻기(맨 끝 추가) */
    /* 파일 고르기 */
    std::string fl_key, fl_dir; std::vector<std::pair<std::string, std::string> > fl_roots; int fl_ri = 0, fl_swapi = -1; std::vector<FileItem> fl_items; bool fl_sort_kind = false; Scr fl_ret = S_EDIT;
    /* 자동 입력 · 교체 목록 */
    std::vector<ent::Step> ks; int ksel = 0, stepi = 0; std::vector<std::string> sw; int swsel = 0;
    /* 글꼴 선택 */
    /* ---- t48e (#646/#651): 패드 버튼 — 저장 키 이름은 SDL 표준 버튼 이름 하나(btn_b btn_a btn_x btn_start btn_leftshoulder btn_rightshoulder btn_back).
       전역 = settings.ini [global], 이 작품 = user.ini [pad] (작품이 이긴다) */
    std::map<std::string, std::string> gpad;   /* 전역 btn_* */
    std::vector<std::string> pk_opts; int pk_row = 0, pad_sel_keep = 0; bool hot_cap = false; int hot_cap_t0 = 0; bool ext_wait = false; int ext_t0 = 0;
    std::string xb_get(int n) const { auto it = gpad.find(std::string("btn_xreg") + std::to_string(n)); return it == gpad.end() ? std::string() : it->second; }   /* build 5a-2b: registered extra button n = kind|code|name */
    std::string xb_name(int n) const { const std::string v = xb_get(n); const size_t a = v.find('|'), b = a == std::string::npos ? a : v.find('|', a + 1); return b == std::string::npos ? std::string("?") : v.substr(b + 1); }
    int xb_cnt() const; int xb_slot(int row) const;
    std::vector<KbCell> kb_cells; int kb_sel = 0;   /* build 5a-2c: key picker on the PC-98 layout (screens/kbpick.h) */
    bool kb_used(const std::string & nm) const; void kb_open(); void d_kbpick(Canvas & c); void k_kbpick(UKey k, Act & a);
    bool tmini = false;   /* t862e: 터치 설정 작은 창 모드 */
    int conf_grp = 0; bool save_mode = false; bool can_auto = true;   /* K-409: 나갈 때 자동 칸에 저장할 수 있는 때인가(앱이 메뉴를 열 때 적는다) */ Scr scr_from = S_MAIN;   /* build 5b-1: settings group (0 all, 1 sound, 2 control, 3 system) */
    /* build 5b-3: main list = start/pick/settings/save/extra/quit (screen settings only via settings hub) - tests find rows by id */
    int extra_sub = 0; int fnow_cur = -2; std::string fnow_line, fnow_kr, fnow_jp;   /* work menu: 0 main list, 1 "this game's settings" list */
    static int mi(Scr s) { return s == S_START ? 0 : s == S_PICK ? 1 : s == S_SET ? mbase() - 2 : s == S_QUIT ? mbase() - 1 : -1; }   /* K-098: 메인 5줄 (게임 시작·작품 선택·도구·설정·끝내기, 도구=2) · #1478 */
    static const int * extra_main() { static const int o[6] = { 10, 11, 8, 5, 12, 6 }; return o; }   /* ids: 2 boot seq, 3 help, 4 about, 7 values, 100 this-game submenu, 6 reset (5 fav, 8 language live in the submenu). #B4: 옛 id 0 「디스크 정보」 줄은 어느 플랫폼에서도 핸들러가 없어 삭제(오른쪽 인포메이션이 같은 내용) */
    static int extra_row(int id) { const int * o = extra_main(); for (int i = 0; i < 6; i++) if (o[i] == id) return i; return 0; }
    std::vector<int> extra_ids() const { std::vector<int> v; if (extra_sub) { v.push_back(8); v.push_back(5); } else v.assign(extra_main(), extra_main() + 6); return v; }
    const std::string & font_now();
    void d_cap_panel(Canvas & c, bool isconf);   /* v076zg */
    void d_set(Canvas & c); void k_set(UKey k, Act & a); void d_diag(Canvas & c); void k_diag(UKey k, Act & a); void d_lines(Canvas & c); void k_lines(UKey k, Act & a); std::vector<std::string> ln_name; std::vector<int> ln_pct;   /* t844: 줄 음량 */ void d_gkb(Canvas & c); void k_gkb(UKey k, Act & a);
    std::string sh_code, sh_ename, sh_msg; share::Decoded sh_dec; std::vector<std::string> sh_missing, sh_files; int sh_found = 0, sh_total = 0;
    void shr_open_make(int g, int menu_i); void shr_open_import(); void shr_preview(const std::string & code);
    void d_share(Canvas & c); void k_share(UKey k, Act & a); void d_shimp(Canvas & c); void k_shimp(UKey k, Act & a);
    void d_shprev(Canvas & c); void k_shprev(UKey k, Act & a);
    static int conf_grp_of(int i) { if (i >= 70 && i <= 84) return 1;   /* M15c: 통로 슬라이더 = 소리 (K-007 79 + K-009 80 포함) (K-109: 83 리버브 + 84 코러스도 소리) */ if (i == 34 || i == 36 || i == 37) return 1; if (i == 28) return 3; if (i >= 22) return 2;   /* E2R: overlay pos rows */
        return (i >= 1 && i <= 3) || i == 16 || i == 17 || i == 19 || i == 20 || i == 21 || i == 26 /*E1R*/ ? 1 : (i == 8 || (i >= 11 && i != 15)) ? 3 : 2; }
    void leave_cfg() {   /* leaving S_SCREEN / S_CONF: back to the settings hub when it was opened from there */
        const bool sc = scr == S_SCREEN;
        if (sc && scr_from == S_SET) go(S_SET, 0);
        else if (!sc && (conf_grp == 5 || conf_grp == 6 || conf_grp == 8 || conf_grp == 11 || conf_grp == 12 || conf_grp == 13 || conf_grp == 14 || conf_grp == 15)) { const int pg0 = conf_grp; conf_grp = conf_par(pg0); go(S_CONF, rowidx(S_CONF, conf_folder_of(pg0))); nav_skip = true; }   /* K-392: 하위 묶음 → 부모 장의 폴더 줄 위 */
        else if (!sc && conf_grp) go(S_SET, hub_idx_of_grp(conf_grp));   /* K-392: 장 → 첫 장의 해당 줄 위 (16 속도·17 메뉴와 글꼴 포함) */
        else { go(in_game ? S_GAME : S_MAIN, in_game ? 4 : 0); if (!in_game) sel = 0; }
    }
    void pad_jump(int pb) { if (scr == S_PAD && pb >= 0 && pb < PAD_N && pad_new.empty()) sel = pad_row(pb); }   /* a pad press on L2 R2 L3 R3 moves the cursor to that button */
    static std::string pad_show_s(const std::string & v) {   /* short label for the layout panel */
        if (v == "fn:boost_hold") return phr_("fn_boost_hold_s"); if (v == "fn:boost_toggle") return phr_("fn_boost_toggle_s"); if (v == "fn:next_disk") return phr_("fn_next_disk_s"); if (v == "fn:fps") return phr_("fn_fps_s"); return pad_show(v); }
    enum { PAD_N = 16, PAD_FN_N = 10, HOT_N = 7 };   /* 빌드 5a: 배정 가능 버튼 = 16 (옛 7 + 북 · 십자 4 · L2 R2 · L3 R3) */
    static const char * pad_key(int i) { static const char * const K[PAD_N + 8] = { "btn_b", "btn_a", "btn_x", "btn_start", "btn_leftshoulder", "btn_rightshoulder", "btn_back", "btn_y", "btn_dpup", "btn_dpdown", "btn_dpleft", "btn_dpright", "btn_lefttrigger", "btn_righttrigger", "btn_leftstick", "btn_rightstick", "btn_ext0", "btn_ext1", "btn_ext2", "btn_ext3", "btn_ext4", "btn_ext5", "btn_ext6", "btn_ext7" }; return K[i < 0 ? 0 : i >= PAD_N + 8 ? PAD_N + 7 : i]; }
    static const char * pad_fn_name(int q) { static const char * const N[PAD_FN_N] = { "", "menu", "boost_hold", "boost_toggle", "quick_save", "quick_load", "osk", "screenshot", "next_disk", "fps" }; return N[q < 0 || q >= PAD_FN_N ? 0 : q]; }   /* kh_input12.h FN_* 순서와 같게 */
    static const char * pad_fn_key(int q) { static const char * const N[PAD_FN_N] = { "", "fn_menu", "fn_boost_hold", "fn_boost_toggle", "fn_quick_save", "fn_quick_load", "fn_osk", "fn_screenshot", "fn_next_disk", "fn_fps" }; return N[q < 0 || q >= PAD_FN_N ? 0 : q]; }
    /* K-405: 한 버튼의 이름은 이 두 함수만 정한다(목록 · 배치 그림 · 핫키 · 자판 고르기가 같이 쓴다)
       글자를 아는 기기 = 「A 버튼 (오른쪽)」, 여섯 버튼 기기 = 「A 버튼」, 모르는 기기 = 「오른쪽 버튼」 */
    static int pad_face(int i) { return i == 0 ? 0 : i == 1 ? 1 : i == 2 ? 2 : i == 7 ? 3 : -1; }   /* 0 오른쪽 1 아래 2 왼쪽 3 위 */
    static const char * pad_pos(int f) { static const char * const P[4] = { "map_p0", "map_p1", "map_p2", "map_p3" }; return phr_(P[f & 3]); }
    std::string pad_letter(int f, bool six) const {
        const int kd = env.padkind ? env.padkind() : 0;
        if (kd == 1 || (kd == 0 && six)) { static const char * const L[4] = { "B", "A", "X", "Y" }; return L[f]; }
        if (kd == 2) { static const char * const L[4] = { "pad_t_e", "pad_t_s", "pad_t_w", "pad_t_n" }; return phr_(L[f]); }
        if (kd == 3) { static const char * const L[4] = { "A", "B", "Y", "X" }; return L[f]; }
        return std::string(); }
    std::string pad_plain(int i) const {   /* 네 버튼이 아닌 것의 이름 */
        static const char * const AR[4] = { "\xE2\x86\x91", "\xE2\x86\x93", "\xE2\x86\x90", "\xE2\x86\x92" };
        if (i >= 8 && i <= 11) return std::string(phr_("map_dp")) + " " + AR[i - 8];
        const bool x = env.padkind && env.padkind() == 1;
        switch (i) { case 3: return "START"; case 4: return x ? "LB" : "L1"; case 5: return x ? "RB" : "R1"; case 6: return "SELECT"; case 12: return x ? "LT" : "L2"; case 13: return x ? "RT" : "R2"; case 14: return "L3"; case 15: return "R3"; default: return std::string(); } }
    std::string pad_row_name(int i) const {
        if (i >= PAD_N && i < PAD_N + 8) return xb_name(i - PAD_N);
        if (i < 0 || i >= PAD_N) i = 0;
        const int f = pad_face(i);
        if (f >= 0) { const bool six = env.pad6 && env.pad6(); const std::string l = pad_letter(f, six);
            if (l.empty()) return std::string(pad_pos(f)) + " " + phr_("pad_btn");
            return l + " " + phr_("pad_btn") + (six ? std::string() : std::string(" (") + pad_pos(f) + ")"); }
        if (i == 14 || i == 15) return pad_plain(i) + " (" + phr_(i == 14 ? "map_ls" : "map_rs") + ")";
        return pad_plain(i);
    }
    std::string pad_tag(int i) const {   /* 짧은 이름 */
        if (i < 0 || i >= PAD_N) i = 0;
        const int f = pad_face(i); if (f < 0) return pad_plain(i);
        const std::string l = pad_letter(f, env.pad6 && env.pad6()); return l.empty() ? std::string(pad_pos(f)) : l;
    }
    /* 목록에 보이는 차례. 저장 이름은 그대로. id: -1 눌러서 찾기 -2 적용 범위 -3 결정 버튼 -4 십자키 한 번에, 0~15 버튼, 100+n 추가 버튼, -5 등록 */
    std::vector<int> pad_ids() const {
        static const int O[PAD_N] = { 8, 9, 10, 11, 0, 1, 2, 7, 4, 5, 12, 13, 3, 6, 14, 15 };
        std::vector<int> r = { -1, -2, -3, -4 }; for (int q : O) r.push_back(q);
        int n = 0; for (int q = 0; q < 8; q++) if (!xb_get(q).empty()) { r.push_back(100 + q); n++; }
        if (n < 8) r.push_back(-5); return r; }
    int pad_row(int id) const { const std::vector<int> v = pad_ids(); for (size_t q = 0; q < v.size(); q++) if (v[q] == id) return (int)q; return 0; }
    bool pad_find = false, pk_from_pad = false; int pad_find_t0 = 0, pad_new_keep = 0; std::string pad_new, pad_msg;
    static std::string pad_norm(const std::string & v) { return v == "down" ? "dn" : v == "left" ? "lt" : v == "right" ? "rt" : (v == "enter" || v == "return") ? "ret" : v; }
    int dpad_set() { static const char * const A[4] = { "up", "dn", "lt", "rt" }, * const N[4] = { "kp8", "kp2", "kp4", "kp6" }; bool a = true, n = true;   /* 0 방향키 1 숫자판 2 섞임 */
        for (int q = 0; q < 4; q++) { const std::string v = pad_norm(pad_val(8 + q)); if (v != A[q]) a = false; if (v != N[q]) n = false; } return a ? 0 : n ? 1 : 2; }
    void dpad_put(int m); void pad_find_go(); void pad_poll(); void pad_add_new(Act & a);
    Scr pk_back() const { return pk_row >= TOUCH_PK ? S_TOUCH : (pk_row >= PAD_N && !pk_from_pad) ? S_EXT : S_PAD; }
    bool pad_88() const { return (in_game || scope == 1) && cur >= 0 && cur < (int)games.size() && gm_mach(games[cur]) == 2; }   /* K-406: 이 화면이 88 게임의 것인가 */
    std::string pad_default(int i) {   /* 서양식이면 동쪽·남쪽 기본이 서로 바뀐다 */
        if (pad_88()) {   /* K-406: 88 의 처음 값은 결정 버튼 설정을 안 따른다(ui_env.h 의 kh88 pad defaults 와 같은 값) */
            if (i == 0) return "ret"; if (i == 1) return "space";
            if (in_game && (i == 4 || i == 5) && env.pad_def88) { const std::string v = env.pad_def88(i); if (!v.empty()) return v; } }
        if (scope == 1 && i < PAD_N && env.pad_def && cur >= 0 && cur < (int)games.size()) { const std::string v = env.pad_def(cur, i); if (!v.empty()) return v; }   /* K-408: 게임 DB 의 [pad:] 버튼 줄 (러스티 = 숫자판) */
        bool w = eff().pad == 1;
        switch (i) { case 0: return w ? "esc" : "space"; case 1: return w ? "space" : "esc"; case 2: return "caps"; case 3: return "ret"; case 4: return "mouse_left"; case 5: return "mouse_right"; case 7: return "fn:menu"; case 8: return "up"; case 9: return "down"; case 10: return "left"; case 11: return "right"; case 13: return "fn:boost_hold"; case 14: return "fn:boost_toggle"; default: return "none"; }
    }
    static std::string pad_show(const std::string & v) {
        if (v.compare(0, 3, "fn:") == 0) { for (int q = 1; q < PAD_FN_N; q++) if (v.compare(3, std::string::npos, pad_fn_name(q)) == 0) return phr_(pad_fn_key(q)); }
        if (v == "none") return phr_("배정 없음"); if (v == "mouse_left") return phr_("마우스 왼"); if (v == "mouse_right") return phr_("마우스 오른");
        {   /* K-405: 방향키와 숫자판은 말로 (DN · LT · KP8 은 알아보기 어렵다) */
            static const char * const AR[4] = { "\xE2\x86\x91", "\xE2\x86\x93", "\xE2\x86\x90", "\xE2\x86\x92" }, * const AN[4] = { "up", "dn", "lt", "rt" }; const std::string q = pad_norm(v);
            for (int i = 0; i < 4; i++) if (q == AN[i]) return std::string(phr_("map_ar")) + " " + AR[i];
            if (q.size() == 3 && q.compare(0, 2, "kp") == 0 && q[2] >= '0' && q[2] <= '9') return std::string(phr_("map_dp_num")) + " " + q[2]; }
        {   /* K-408: 기호 키는 자판에 찍힌 꼴로 (저장 이름 semicolon · kpstar 는 그대로) */
            static const char * const S[][2] = { { "semicolon", ";" }, { "colon", ":" }, { "comma", "," }, { "period", "." }, { "slash", "/" }, { "underscore", "_" }, { "lbracket", "[" }, { "rbracket", "]" }, { "yen", "\\" }, { "minus", "-" }, { "caret", "^" }, { "at", "@" }, { "star", "*" }, { "plus", "+" }, { "equals", "=" }, { "enter", "ENTER" } };
            const bool kp = v.size() > 3 && v.compare(0, 2, "kp") == 0; const std::string q = kp ? v.substr(2) : v;
            if (kp || v != "enter") for (auto & e : S) if (q == e[0]) return kp ? std::string(phr_("map_dp_num")) + " " + e[1] : std::string(e[1]); }
        std::string u = v; for (auto & c : u) c = (char)toupper((unsigned char)c); if (kbt::g_dos && u == "RET") return "ENTER"; return kbt::dosname(u.c_str());
    }
    std::string pad_val(int i, bool * from_work = NULL, bool * is_def = NULL) {   /* 지금 이 범위에서 보이는 값 */
        std::string k = pad_key(i), v; if (from_work) *from_work = false; if (is_def) *is_def = false;
        if (scope == 1 && i < PAD_N && env.pad_get && cur >= 0 && cur < (int)games.size()) { std::map<std::string, std::string> m; env.pad_get(cur, m); auto it = m.find(k); if (it != m.end() && !it->second.empty()) { if (from_work) *from_work = true; return it->second; } }
        auto g2 = gpad.find(k); if (g2 != gpad.end() && !g2->second.empty()) return g2->second;
        if (is_def) *is_def = true; return pad_default(i);
    }
    void open_padkey(int row) {
        if (row >= TOUCH_PK) { open_touchkey(row - TOUCH_PK); return; }   /* t859-K: 터치 줄은 터치 목록으로 */
        pk_row = row; pad_sel_keep = sel; pad_top_keep = lst_top;   /* K-389: 돌아오면 목록 첫 줄 그대로 */ pk_from_pad = scr == S_PAD;
        /* K-405: 게임에서 많이 쓰는 키 먼저, 그다음 앱 기능, 나머지 자판 */
        pk_opts.clear(); pk_opts.push_back(std::string());
        std::vector<std::string> all; if (env.padkeys) all = env.padkeys();
        if (kbt::g_dos) { std::vector<std::string> v; for (auto & n : all) if (n != "xfer" && n != "nfer" && n != "stop" && n != "copy" && n != "kana" && n != "help") v.push_back(n); all.swap(v); }   /* K-409: 도스에 없는 키 */
        static const char * const F1[] = { "up", "dn", "lt", "rt", "space", "ret", "esc", "shift", "ctrl", "grph", "z", "x", "xfer", "nfer", "kp8", "kp2", "kp4", "kp6", "kp5", "kp7", "kp9", "kp1", "kp3", "kp0" };
        for (const char * q : F1) for (auto & n : all) if (n == q) { pk_opts.push_back(n); break; }
        const size_t nf = pk_opts.size();
        pk_opts.push_back("none"); pk_opts.push_back("mouse_left"); pk_opts.push_back("mouse_right"); for (int q = 1; q < PAD_FN_N; q++) pk_opts.push_back(std::string("fn:") + pad_fn_name(q));   /* 빌드 5a: 큐하치 기능 */
        for (auto & n : all) { bool had = false; for (size_t q = 0; q < nf; q++) if (pk_opts[q] == n) had = true; if (!had) pk_opts.push_back(n); }
        std::string cv; { std::string k = pad_key(row); if (scope == 1 && row < PAD_N && env.pad_get && cur >= 0 && cur < (int)games.size()) { std::map<std::string, std::string> m; env.pad_get(cur, m); auto it = m.find(k); if (it != m.end()) cv = it->second; } else if (scope == 0 || row >= PAD_N) { auto it = gpad.find(k); if (it != gpad.end()) cv = it->second; } }
        if (cv.empty()) cv = pad_val(row);   /* K-405: 커서는 지금 쓰이는 키에 */
        cv = pad_norm(cv);
        sel = 0; for (size_t i = 0; i < pk_opts.size(); i++) if (pk_opts[i] == cv) sel = (int)i; scr = S_PADKEY;
    }
    /* ---- t859-K: 터치 8칸(←→↑↓ Enter Esc Space Tab) 재배정. 저장 키 btn_touch_*. 전역 gpad / 작품 [touch].
       S_PAD 맨 끝 줄에서 진입(scope 계승), 뒤로가기는 S_PAD. fn:/mouse_* 는 목록에 없음. */
    enum { TOUCH_N = 8, TOUCH_PK = 100 };   /* TOUCH_PK = S_PADKEY에서 터치 줄 식별( 기존 pad 0..15·ext 16..23과 겹치지 않음) */
    static const char * touch_key(int i) { static const char * const K[TOUCH_N] = { "btn_touch_left", "btn_touch_right", "btn_touch_up", "btn_touch_down", "btn_touch_enter", "btn_touch_esc", "btn_touch_space", "btn_touch_tab" }; return K[i < 0 ? 0 : i >= TOUCH_N ? TOUCH_N - 1 : i]; }
    std::string touch_row_name(int i) const { if (i < 0 || i >= TOUCH_N) i = 0; return ctlzone::LABELS[i]; }   /* 조종 바와 같은 라벨 */
    static std::string touch_default(int i) {
        switch (i) { case 0: return "left"; case 1: return "right"; case 2: return "up"; case 3: return "down"; case 4: return "enter"; case 5: return "esc"; case 6: return "space"; default: return "tab"; }
    }
    std::string touch_val(int i, bool * from_work = NULL, bool * is_def = NULL) {   /* 지금 이 범위에서 보이는 값 */
        std::string k = touch_key(i); if (from_work) *from_work = false; if (is_def) *is_def = false;
        if (scope == 1 && env.touch_get && cur >= 0 && cur < (int)games.size()) { std::map<std::string, std::string> m; env.touch_get(cur, m); auto it = m.find(k); if (it != m.end() && !it->second.empty()) { if (from_work) *from_work = true; return it->second; } }
        auto g2 = gpad.find(k); if (g2 != gpad.end() && !g2->second.empty()) return g2->second;
        if (is_def) { *is_def = true; } return touch_default(i);
    }
    void open_touchkey(int t) {
        pk_row = TOUCH_PK + t; pad_sel_keep = sel; pad_top_keep = lst_top;   /* K-389: 돌아오면 목록 첫 줄 그대로 */ pk_opts.clear(); pk_opts.push_back(std::string()); pk_opts.push_back("none");
        if (env.padkeys) for (auto & n : env.padkeys()) pk_opts.push_back(n);   /* PC-98 키 이름만(mouse·fn 제외) */
        std::string cv = touch_val(t);
        sel = 0; for (size_t i = 0; i < pk_opts.size(); i++) if (pk_opts[i] == cv) sel = (int)i; scr = S_PADKEY;
    }
    void d_touch(Canvas & c); void k_touch(UKey k, Act & a);
    void d_mplay(Canvas & c); void k_mplay(UKey k, Act & a); void mplay_scan(void); void mplay_rescan(void); int mp_top = 0, mp_n = 0; int mp_nd = 0, mp_stop = 0, mp_ftop = 0, mp_ch = 0; bool mp_done = false; std::string mp_musdir, mp_root, mp_rel;   /* K-089: MIDI 플레이어 화면(확정 시안) */
    void d_mplay_lower(Canvas & c); bool mplay_lower_act(int id); bool mplay_tap(int vx, int vy); int mplay_hit_at(int vx, int vy);   /* K-093: 아래 화면 하단판(폴더·곡·버튼 6개, hit id 1000~1005) */
    void d_pad(Canvas & c);
    void d_padkey(Canvas & c);
    void d_hot(Canvas & c); void k_hot(UKey k, Act & a); void hot_poll(); void d_ext(Canvas & c); void k_ext(UKey k, Act & a);   /* build 5a-2: hotkey tab (screens/hot.h) */
    static int hot_fn(int k) { static const int F[HOT_N] = { 4, 5, 6, 7, 8, 9, 3 };   /* K-405: 끝 = 배속 켜고 끄기 */  return F[k < 0 || k >= HOT_N ? 0 : k]; }   /* pad_fn_name numbers: quick save/load, osk, screenshot, next disk, fps */
    static std::string hot_default(int q); std::string hot_val(int q, bool * custom = NULL); int hot_btn(const std::string & v, bool * sel);
    std::string hot_text(const std::string & v); bool hot_overlap(int q);
    int fnt_mode = 0;            /* 0 전역 한글 · 1 전역 일본어 · 2 항목 */
    std::vector<std::string> fnt_opts; std::string fnt_need; Scr fnt_ret = S_CONF; std::map<std::string, ov::BmpFont> fnt_cache;
    /* 화면 키보드 */
    Act pend;   /* t49a: 키 처리 중 만들어진 동작(표시 제목 저장) */
    std::string stage_next_label;   /* t49a (#845): 지금 단계의 다음 단계 이름(비면 없음) - 일시정지 메뉴에 「다음 단계」 */
    std::string osk_buf; int osk_target = 0, osk_r = 0, osk_c = 0; bool osk_upper = false; Scr osk_ret = S_EDIT; std::string ime_comp;   /* t48a: ime_comp = IME 조합 중 글자 */
    hg::Composer hc; bool osk_hg = false, osk_shift = false;   /* t48b: 한글 화면 키보드(이름 칸) - osk_hg = 켜짐, osk_shift = SHIFT 한 번 눌림(다음 자모 하나만) */
    int tplsel = 0, menusel = 0, hddsel = 0;
    bool install_start = false;  /* 설치 필요 게임을 처음 시작할 때의 HDD 만들기 */

    static const std::vector<std::string> & key_names() { static std::vector<std::string> v = { "enter", "space", "esc", "tab", "up", "down", "left", "right", "y", "n", "f1", "f2", "f3", "f4", "f5", "f6", "f7", "f8", "f9", "f10", "bs", "del", "caps", "kana", "pageup", "pagedown", "ctrl", "shift" }; return v; }
    static const std::vector<std::string> & type_presets() { static std::vector<std::string> v = { "dir~", "cd..~", "y~", "n~", "1~", "2~", "a:~", "c:~", "d:~" }; return v; }
    static const std::vector<std::string> & name_presets() { static std::vector<std::string> v = { phr_("한글판"), phr_("원판 일본어"), phr_("CD 모드"), phr_("HDD 부팅"), phr_("FD 부팅"), phr_("데모 먼저"), phr_("다장 디스크"), phr_("설치 필요"), phr_("내 실행 방법") }; return v; }
    std::string imgdir_of(int g) const { return g >= 0 && g < (int)games.size() ? (games[g].imgdir.empty() ? games[g].dir : games[g].imgdir) : std::string(); }
    std::string kv_get(const char * k) const { auto it = ed.find(k); return it == ed.end() || it->second == "-" ? std::string() : it->second; }
    void kv_set(const char * k, const std::string & v) { if (v.empty()) ed.erase(k); else ed[k] = v; }
    std::vector<std::string> ents_used(int g, const std::string & except = std::string()) const { std::vector<std::string> u; if (g >= 0 && g < (int)games.size()) for (auto & e : games[g].ents) if (!e.pseudo && e.name != except) u.push_back(e.name); return u; }
    bool ed_dirty() const { return ed != ed0 || ed_name != ed_name0 || enew; }
    int test_secs() {   /* t47a (#559): 시험 창 초 = 마지막 단계 끝 시각(글자 입력은 글자당 220ms) 올림 + 10, 하한 20(단계 없음 포함)·상한 700 */
        std::vector<ent::Step> v = ent::parse_steps(kv_get("bootkeys")); unsigned long long end = 0;
        for (const ent::Step & s : v) { unsigned long long e = (unsigned long long)(s.ms < 0 ? 0 : s.ms) + (s.type ? (unsigned long long)s.val.size() * 220ull : 0ull); if (e > end) end = e; }
        if (v.empty()) return 20; int sec = (int)((end + 999ull) / 1000ull) + 10; return sec < 20 ? 20 : (sec > 700 ? 700 : sec);
    }

    /* K-409: 빠르기 칸은 PC-98 과 같은 자리, 도스 게임이면 숫자만 다르다. 값 0~3 = 6000 · 12000 · 25000 · 최대, 4 = 3000(도스에만). 이 작품에서 고르지 않았으면 처음 값(DB · 6000)이다 */
    bool dos_scope() const { return (scope == 1 || in_game) && cur >= 0 && cur < (int)games.size() && gm_mach(games[cur]) == 3; }
    int dos_spd_pos() const { const int v = (cur >= 0 && cur < MAXG && has_t[cur] && (ovm[cur] >> 25 & 1ull)) ? t[cur].cpuspd : 0; return v == 4 ? 0 : clampi(v, 0, 3) + 1; }   /* 화면 차례: 3k 6k 12k 25k 최대 */
    static int dos_spd_val(int pos) { return pos <= 0 ? 4 : pos > 4 ? 3 : pos - 1; }
    bool ed_dos() const { return eg >= 0 && eg < (int)games.size() && gm_mach(games[eg]) == 3; }
    std::vector<int> ed_rows() const { if (ed_dos()) return { 0, 12, 13, 14, 15, 5, 10, 7 }; std::vector<int> v; for (int i = 0; i < 14; i++) v.push_back(i); return v; }   /* 도스에는 디스크 칸 대신 소리 카드(14) · 그래픽(15) */
    std::vector<ent::Issue> ed_issues() const { if (ed_dos()) return std::vector<ent::Issue>(); if (!env.has_img) return std::vector<ent::Issue>(); int tg = eg; return ent::validate(ed, [&](const std::string & n) { return env.has_img(tg, n); }); }
    void files_of(int g, std::vector<std::string> & out) const { out.clear(); if (!env.list_dir) return; for (auto & f : env.list_dir(imgdir_of(g))) if (!f.dir && ent::img_kind(f.name)) out.push_back(f.name); }
    void midi_sf_opts(std::vector<std::string> & out) const;   /* K-007: soundfonts 폴더의 .sf2/.sf3 목록(정렬) */
    static std::string disk_label(const std::string & v) { if (v.empty() || v == "-") return phr_("(없음)"); return ent::base_name(v); }

    /* ---- 그리기 공통 */
    void titlebar(Canvas & c, const char * name) {
        if (g_pbcap && g_pbcap->on && name && name[0]) g_pbcap->title = name;
        if (center_on(c)) { text(c, 16, 0, KH_DISPNAME, WH, NOBG); return; }   /* K-420: the version is in the name; it used to stand at both ends */   /* K-092c: 가운데 머리줄 제목 왼쪽·버전 오른쪽(초록) */
        (void)name; text(c, 40, 0, KH_DISPNAME, WH, K); /*E1R*/   /* 맨 윗줄은 제품명만 (화면 이름은 창 제목에) */
    }
    struct Hit { int x, y, w, h, i, sel; int la0 = 0, la1 = 0, ra0 = 0, ra1 = 0; Hit(int x_ = 0, int y_ = 0, int w_ = 0, int h_ = 0, int i_ = 0, int s_ = 0) : x(x_), y(y_), w(w_), h(h_), i(i_), sel(s_) {} };   /* K-340: ◀ 를 누르는 x 범위 la0~la1 · ▶ 는 ra0~ra1 (ra1 = 0 이면 화살표 없는 줄) */   /* t55a: touch hit-test rows (rect, index, selection at draw time) */
    std::vector<Hit> hits;
    int prof_x = 0, prof_y = 0, prof_w = 0, prof_h = 0;   /* v0.6.8: 인포 「실행」 줄(방법 2개 이상일 때만) - 터치하면 다음 방법 */
    /* t677 (#662): 선택 막대 높이를 줄 간격에 맞춘다(간격 24 이상이면 종전 22 그대로, 그보다 좁으면 간격-2, 최소 16). */
    static int gh_bar_h(int pitch) { int h = pitch - 2; if (h > 22) h = 22; if (h < 16) h = 16; return h; }
    int it_key = -1, it_since = 0;
    int mq_calc(int t, int avail, int since) const {   /* t851: 선택 줄 흐르기 공용식 (1초 쉼 → 흐름 → 끝에서 0.8초) */
        if (t <= avail) return 0; int maxoff = t - avail + 8, span = maxoff * 25, hold0 = 1000, hold1 = 800, cyc = hold0 + span + hold1;
        int e = ts_ms - since; if (e < 0) e = 0; int tc = e % cyc; if (tc < hold0) return 0; if (tc < hold0 + span) return (tc - hold0) / 25; return maxoff;
    }
    void items(Canvas & c, int x, int y, int w, const std::vector<std::string> & a, int sel, int pitch, const std::vector<bool> * dim = NULL, int base = 0) {
        if (g_pbcap && g_pbcap->on && !g_pbcap->got && x < 100 && y >= 40) { g_pbcap->got = true; g_pbcap->isel = sel; for (size_t i_ = 0; i_ < a.size(); i_++) { g_pbcap->names.push_back(a[i_]); g_pbcap->ys.push_back(y + (int)i_ * pitch); } }   /* v076zg: 이름 받기 */
        const bool fl_ = flat_on(c);   /* K-092 플랫: 반전 막대 없음. 고른 줄은 왼쪽 화살표+글자색 */
        for (size_t i = 0; i < a.size(); i++) {
            int yy = y + (int)i * pitch; bool d = dim && (*dim)[i]; int bh = gh_bar_h(pitch), by = yy - (bh - 16) / 2; { Hit ht = { x - 6, by, w, bh, (int)i + base, sel }; hits.push_back(ht); }
            const bool sl_ = (int)i + base == sel;
            if (sl_ && fl_) text(c, x - 16, yy, "\xE2\x96\xB6", d ? GY : YL, NOBG);
            if (sl_ && !fl_) c.rect(x - 6, by, w, bh, d ? GY : WH);
            c.clip(x, by, w - 12, bh);   /* r018: 글자가 막대·상자 밖으로 나가지 않게 */
            if (sl_) {
                const int tt_ = tw(a[i]);
                if (tt_ > w - 12) { const int key = (int)scr * 4096 + sel * 16 + (int)(a.size() & 15); if (key != it_key) { it_key = key; it_since = ts_ms; } text(c, x - mq_calc(tt_, w - 12, it_since), yy, a[i], fl_ ? (d ? GY : YL) : K, fl_ ? NOBG : (d ? GY : WH)); }
                else text(c, x, yy, a[i], fl_ ? (d ? GY : YL) : K, fl_ ? NOBG : (d ? GY : WH));
            } else text(c, x, yy, fit(a[i], w - 12), d ? GY : CY, fl_ ? NOBG : K);
            c.unclip();
        }
    }
    /* t50a (#873 안 A): help 를 받으면 도움말이 두 줄이 될 때 알림 칸이 도움말 시작(c.h-32)을 침범하지 않게 칸을 줄이고 글줄 간격을 16 으로 모은다 (줄은 하나도 빼지 않는다) */
    /* K-326: 게임 설명이 상자보다 길면 한 줄씩 위로 올린다. 5초 읽고 → 3초마다 한 줄(움직임 0.24초) → 끝에서 4초 뒤 처음으로. 시각만으로 정해지므로 그리는 주기와 무관하고, 메뉴 캐시는 위치가 바뀔 때만 다시 만든다 */
    std::string dsc_txt; int dsc_t0 = 0, dsc_over = 0, dsc_dy = 16;
    int dsc_off(int now) const {
        if (dsc_over <= 0) return 0; const int H0 = 5000, ST = 3000, MV = 240, H1 = 4000; int t = (now - dsc_t0) % (H0 + (dsc_over - 1) * ST + MV + H1);
        if (t < H0) return 0; t -= H0; const int k = t / ST, r = t % ST; if (k >= dsc_over) return dsc_over * dsc_dy; return k * dsc_dy + (r >= MV ? dsc_dy : dsc_dy * r / MV);
    }
    void desc(Canvas & c, int y, int h, const std::vector<std::string> & ln, int orfrom = -1, const char * help = NULL, bool roll = false) {
        int y0 = 14, dy = 20;
        if (help && y + h > c.h - 32 && help_rows(c, help) == 2) { h = c.h - 32 - 1 - y; y0 = 6; dy = 16; }
        /* t851: 글자 단위 줄바꿈 — 상자 높이만큼 줄을 쓰고(간격 20 → 모자라면 16) 넘으면 마지막 줄을 … 로 */
        std::vector<std::pair<std::string, uint32_t> > rows;
        for (int pass = 0; pass < 2; pass++) {
            rows.clear(); for (size_t i = 0; i < ln.size(); i++) { std::vector<std::string> w = wrap_words(ln[i], 560); for (auto & s1 : w) rows.push_back(std::make_pair(s1, (orfrom >= 0 && (int)i >= orfrom) ? OR : WH)); }
            const int maxl = (h - 28) / dy + 1; if ((int)rows.size() <= (maxl < 1 ? 1 : maxl) || dy <= 16 || pass) break; dy = 16;
        }
        int over = 0, vis_n = 0;
        { int maxl = (h - 28) / dy + 1; if (maxl < 1) maxl = 1;
          if (roll) { std::string key; for (auto & s1 : ln) key += s1 + "\n"; if (key != dsc_txt || ts_ms < dsc_t0) { dsc_txt = key; dsc_t0 = ts_ms; }
              over = (int)rows.size() > maxl ? (int)rows.size() - maxl : 0; vis_n = maxl; dsc_over = over; dsc_dy = dy; }
          if (!over && (int)rows.size() > maxl) { rows.resize((size_t)maxl); std::string & L = rows.back().first; const std::string el = "\xE2\x80\xA6"; while (!L.empty() && tw(L + el) > 560) { size_t k = L.size() - 1; while (k > 0 && ((unsigned char)L[k] & 0xC0) == 0x80) k--; L.erase(k); } L += el; } }
        { int blkh = (rows.empty() ? 0 : ((over ? vis_n : (int)rows.size()) - 1) * dy) + 16, cy = (h - blkh) / 2; if (cy < y0) y0 = cy; }   /* v0.6.8 어긋남 수정: 두 줄 글이 상자 아래 테두리에 닿지 않게 세로 가운데 */
        rbox(c, 16, y, 608, h, OR, NULL); if (g_ovf_on) ovf_box(16, y, 608, h);
        if (over) {
            const int off = dsc_off(ts_ms), th = (vis_n - 1) * dy + 16; c.clip(17, y + y0, 606, th);
            for (size_t i = 0; i < rows.size(); i++) { const int ry_ = (int)i * dy - off; if (ry_ > -16 && ry_ < th) text(c, 40, y + y0 + ry_, rows[i].first, rows[i].second, K); }
            c.unclip();
        } else
        for (size_t i = 0; i < rows.size(); i++) text(c, 40, y + y0 + (int)i * dy, rows[i].first, rows[i].second, K);
        ovf_nobox();
    }
    /* K-409: 표지가 있으면 표지(비율 그대로), 없으면 false -> 저장한 장면 */
    bool cover_draw(Canvas & c, const UiGame * g, int x, int y, int w, int h) {
        if (!g || !env.cover || games.empty() || g < &games[0] || g > &games[games.size() - 1]) return false;
        const int bw = c.xf() ? c.PX(x + w) - c.PX(x) : w, bh = c.xf() ? c.PY(y + h) - c.PY(y) : h; int iw = 0, ih = 0;
        const uint32_t * p = env.cover((int)(g - &games[0]), bw, bh, iw, ih); if (!p) return false;
        blit_fit(c, p, iw, ih, x, y, w, h); return true;
    }
    void thumb(Canvas & c, const UiGame * g, int x, int y, int w, int h) {
        c.rect(x - 1, y - 1, w + 2, h + 2, GY); c.rect(x, y, w, h, K); if (cover_draw(c, g, x, y, w, h)) return;
        if (g && !g->thmb.empty()) blit_fit(c, g->thmb.data(), g->tw_, g->th_, x, y, w, h);   /* #M3: 비율 유지 */
        else { const char * m = phr_("저장 없음"); text(c, x + (w - tw(m)) / 2, y + h / 2 - 8, m, GY, K); }   /* r018: 표본 그림 대신 빈 칸 (나중에 타이틀 화면 캡처로 채움) */
    }
    static void menu_names(std::vector<std::string> & v) { if (msplit()) { v = { phr_("게임 시작") }; for (int m = 1; m <= MACH_N; m++) if (mset_() >> m & 1u) v.push_back(mach_name(m)); v.push_back(phr_("tab_s_tool")); v.push_back(phr_("mm_settings")); v.push_back(phr_("끝내기")); return; } v = { phr_("게임 시작"), phr_("작품 선택"), phr_("tab_s_tool"), phr_("mm_settings"), phr_("끝내기") }; }   /* K-098: 「도구」를 메인의 작품 선택 밑으로 (tab_s_tool=도구/Tool/ツール) */
    static std::string play_str(int s) { char b[48]; if (s >= 3600) snprintf(b, sizeof b, phr_("%d시간 %02d분"), s / 3600, (s / 60) % 60); else snprintf(b, sizeof b, phr_("%d분"), s / 60); return b; }
    int cbx = 0, cby = 0, cbw = 0, cbh = 0;   /* kx-touch: 마지막으로 그린 팝업 상자(바깥 탭 = 취소) */
    /* 확인 창: 화면 가운데, 뒤 화면 어둡게. 반환 = 창 왼쪽 위 x,y */
    void confirm_box(Canvas & c, int w, int h, const char * title, int & bx, int & by) {
        hits.clear(); ov::g_chit.clear(); ov::g_hbtn.clear();   /* K-420: rows behind a window are not tapped */
        if (flat_on(c)) {   /* K-092c: 플랫 알림 띠 - 속을 검정으로 채우고(테두리 없음) 글자만 */
            dim(c); bx = (c.w - w) / 2; by = (c.h - h) / 2; c.rect(bx, by, w, h, K);
            if (title && *title) { std::string tt_ = title; int ttw_ = tw(tt_) + 16; int txx_ = bx + ((w - ttw_) >> 1); c.rect(txx_, by + 2, ttw_, 20, K); text(c, txx_ + 8, by + 6, tt_, WH, K); }
            cbx = bx; cby = by; cbw = w; cbh = h;
            return;
        }
        dim(c); bx = (c.w - w) / 2; by = (c.h - h) / 2; c.rect(bx, by, w, h, K); rbox(c, bx, by, w, h, YL, title);
        cbx = bx; cby = by; cbw = w; cbh = h;
    }
    void sample_or_game(Canvas & c, int x, int y, int w, int h) { thumb(c, game(), x, y, w, h); }

    /* ---- 화면별 그리기 */
    void draw(Canvas & c); void draw_body(Canvas & c, bool for_cache = false, uint32_t fill = 0); ov::PanelXf draw_panel_xf(std::vector<uint32_t> & out, int pw, int ph, bool arrow, const std::string & bw, const std::string & osd);   /* v076w */
    void d_shim(Canvas & c); void k_shim(UKey k, Act & a);
    /* 인포메이션 = 현재 작품의 게임 정보 */
    static std::string src_label(const std::string & m) {   /* 내부 출처 이름 → 화면 글 (내부 용어는 쓰지 않는다) */
        if (m.empty() || m == "none") return std::string();
        if (m == "tosec") return "TOSEC"; if (m == "nkset") return phr_("롬셋 폴더"); if (m == "nk") return phr_("롬셋"); if (m == "curated" || m == "큐레이션") return "DB";
        return m;
    }
    std::string mk_line(const UiGame & g) const {   /* 제작 · 연도 · 장르 + 출처. 빈 값은 「-」 */
        std::string mk = g.company.empty() ? std::string("-") : g.company; if (!g.year.empty()) mk += " · " + g.year; if (!g.genre.empty()) mk += " · " + g.genre;
        std::string sl = src_label(g.metasrc); if (!sl.empty() && !(g.company.empty() && g.year.empty() && g.genre.empty())) mk += " (" + sl + ")";
        return mk;
    }
    void info_box(Canvas & c, int x, int y, int w, int h) {
        rbox(c, x, y, w, h, WH, phr_("인포메이션"));
        const UiGame * gm = game(); if (!gm) return;
        int LW = 56;   /* t52h (#134): 라벨 칸 폭 = 가장 긴 라벨 + 8 (한국어는 그대로 56, 일본어·영어는 넓어짐) */
        { const char * const lb[9] = { phr_("제작"), phr_("패치"), phr_("디스크"), phr_("장치"), phr_("설정"), phr_("판정"), phr_("사유"), phr_("플레이"), phr_("저장") }; for (int q = 0; q < 9; q++) { int t = tw(lb[q]) + 8; if (t > LW) LW = t; } }
        const int X = x + 24, VW = w - 48 - LW - 8; int yy = y + 16;
        auto line = [&](const char * lab, const std::string & v, uint32_t col = WH) { text(c, X, yy, lab, CY, K); text(c, X + LW, yy, fit(v, VW), col, K); yy += 20; };
        { std::vector<std::string> tl = title_lines(gm->title, w - 48, 2); for (auto & l : tl) { text(c, X, yy, l, blk_cur().empty() ? YL : GY, K); yy += 20; } yy += 2; }
        line(phr_("제작"), mk_line(*gm));
        line(phr_("패치"), gm->patch.empty() ? std::string("-") : gm->patch);
        line(phr_("디스크"), gm->disknote.empty() ? std::string("-") : disk_tr(gm->disknote));
        { std::string dv; if (gm->devices.empty()) dv = phr_("특별한 장치 불필요"); else { size_t p = 0; const std::string & s0 = gm->devices;   /* v076zd #4047-28: 장치 값도 문구 사전으로(쉼표 단위) */
            while (p <= s0.size()) { size_t q = s0.find(',', p); if (q == std::string::npos) q = s0.size(); std::string t = s0.substr(p, q - p); size_t a = t.find_first_not_of(' '), b = t.find_last_not_of(' ');
                t = a == std::string::npos ? std::string() : t.substr(a, b - a + 1); if (!t.empty()) { if (!dv.empty()) dv += ", "; dv += phr_(t.c_str()); } p = q + 1; } }
          line(phr_("장치"), dv); }
        { static const struct { const char * k; const char * n; } T[] = { { "ratio", phr_("비율") }, { "shader", phr_("셰이더") }, { "curve", phr_("곡면") }, { "scan", phr_("주사선") }, { "mask", phr_("마스크") }, { "bleed", phr_("RGB번짐") }, { "glow", phr_("빛번짐") }, { "bgm", "BGM" }, { "se", phr_("효과음") }, { "vo", phr_("snd_voice") }, { "pad", phr_("패드") }, { "boost", phr_("배속") }, { "boostmode", phr_("배속방식") } };
          std::string o; for (auto & t : T) if (gm->ov.count(t.k)) { if (!o.empty()) o += ", "; o += t.n; }
          if (cur >= 0 && cur < MAXG && ovm[cur]) { if (!o.empty()) o += " + "; o += phr_("내 설정"); }
          line(phr_("설정"), o.empty() ? std::string(phr_("전역과 같음")) : o); }
        line(phr_("판정"), gm->jshort.empty() ? std::string("-") : kh_jtr(gm->jshort));
        if (!blk_cur().empty()) line(phr_("사유"), blk_cur(), OR); else line(phr_("플레이"), play_str(gm->play_s));
        line(phr_("저장"), (gm->lastslot >= 0 && gm->slot[gm->lastslot].used) ? phr_("슬롯 ") + slot_lbl(gm->lastslot) + "  " + gm->slot[gm->lastslot].stamp : std::string(phr_("없음")));
    }
    static std::string slot_lbl(int i) { return i == 0 ? std::string(phr_("자동")) : i == 1 ? std::string(phr_("퀵")) : i == 5 ? std::string(phr_("sv_before")) : i == 6 ? std::string(phr_("sv_before2")) : std::string(phr_("일반 ")) + std::to_string(i > 6 ? i - 3 : i - 1); }   /* 1b */
    static std::string slot_name(int i) { return i == 5 || i == 6 ? slot_lbl(i) : phr_("슬롯 ") + slot_lbl(i); }   /* K-413 */
    bool has_save(const UiGame * g) const { return g && g->lastslot >= 0 && g->slot[g->lastslot].used; }
    /* mode 0 = 메인, 1 = 게임 시작 창, 2 = 끝내기 확인(타이틀에서) */
    void d_main(Canvas & c, int mode);
    /* #M4: 정보 칸 공용 그리기(screens/infopane.h) — 작품 선택·메인메뉴가 같이 쓴다 */
    void info_title(Canvas & c, const UiGame & gb, bool blk, int X, int W, bool big, int tyo = -1);
    void info_cap(Canvas & c, const UiGame * g, int x, int y, int w, int h);
    void info_cols(Canvas & c, const UiGame & gb, const UiGame & g, bool blk, const std::string & bk, int RX, int RV, int RW, int ry, int rows, bool dim);
    void info_pane(Canvas & c, const UiGame * gm, int gi);   /* t855 시안 v3: 오른쪽 인포 상자 전체 (제목 · 캡처 200x125 · 2열 4행) - 메인·작품 선택 공용 */
    bool desc_box(Canvas & c, const UiGame * gm, const std::string & fallback, const std::string & keys);   /* t855: 아래 상자 3줄 = 게임 설명(흐름) · 없으면 fallback(도움말). 설명을 그렸으면 true */
    void recent_runs(std::vector<int> & rc) const {   /* K-098: 최근 실행 3 (슨상 「3개만」) */
        std::vector<std::pair<long long, int> > v; for (size_t i = 0; i < games.size(); i++) if (games[i].last_run > 0 && !games[i].id.empty()) v.push_back(std::make_pair(games[i].last_run, (int)i));
        std::sort(v.begin(), v.end(), [](const std::pair<long long, int> & a, const std::pair<long long, int> & b) { return a.first > b.first; });
        rc.clear(); for (size_t i = 0; i < v.size() && i < 3; i++) rc.push_back(v[i].second);
    }
    int main_nrc() const { std::vector<int> rc; recent_runs(rc); return (int)rc.size(); }
    void d_main_info(Canvas & c);
    void d_quit(Canvas & c);
    void d_swap(Canvas & c);
    void d_swapi(Canvas & c);
    void d_about(Canvas & c);
    static std::vector<std::string> wrap(const std::string & s, int maxw, int maxlines) {   /* 폭(px) 기준 줄바꿈 */
        std::vector<std::string> o; std::string cur; const char * p = s.c_str();
        for (;;) {
            const char * q = p; uint32_t cp = u8next(q); if (!cp) break; std::string ch(p, q - p); p = q;
            if (tw(cur + ch) > maxw && !cur.empty()) { o.push_back(cur); cur.clear(); if ((int)o.size() >= maxlines) { return o; } }
            cur += ch;
        }
        if (!cur.empty() && (int)o.size() < maxlines) o.push_back(cur);
        return o;
    }
    /* ---- r018: 글자 단위 줄바꿈 · 단어 단위 줄바꿈 · 마퀴 */
    static std::vector<std::string> wrap_words(const std::string & s, int w) {   /* 공백에서 우선 줄바꿈, 한 단어가 길면 글자 단위 */
        std::vector<std::string> out; std::string cur; size_t p = 0;
        while (p <= s.size()) {
            size_t q = s.find(' ', p); if (q == std::string::npos) q = s.size(); std::string t = s.substr(p, q - p); p = q + 1;
            if (t.empty()) { if (q >= s.size()) break; continue; }
            std::string cand = cur.empty() ? t : cur + " " + t;
            if (tw(cand) <= w) { cur = cand; }
            else {
                if (!cur.empty()) { out.push_back(cur); cur.clear(); }
                if (tw(t) <= w) cur = t;
                else { const char * pp = t.c_str(); for (;;) { const char * qq = pp; uint32_t cp = u8next(qq); if (!cp) break; std::string ch(pp, qq - pp); pp = qq; if (!cur.empty() && tw(cur + ch) > w) { out.push_back(cur); cur.clear(); } cur += ch; } }
            }
            if (q >= s.size()) break;
        }
        if (!cur.empty()) out.push_back(cur);
        return out;
    }
    static std::vector<std::string> clamp_lines(std::vector<std::string> v, int maxl, int w) {   /* maxl 줄을 넘으면 마지막 줄을 … 로 줄인다 */
        if ((int)v.size() <= maxl) return v;
        std::string rest; for (size_t k = (size_t)maxl - 1; k < v.size(); k++) { if (k > (size_t)maxl - 1) rest += " "; rest += v[k]; }
        v.resize((size_t)maxl); v[(size_t)maxl - 1] = fit_title(rest, w); return v;
    }
    static std::vector<std::string> title_lines(const std::string & s, int w, int maxl) {   /* 「제목」 / 「(부제)」 로 나눌 수 있으면 그 자리에서 */
        std::vector<std::string> parts; size_t p = s.find(" ("); if (p == std::string::npos) p = s.find(" [");
        if (p != std::string::npos && p > 0 && tw(s.substr(0, p)) <= w) { parts.push_back(s.substr(0, p)); parts.push_back(s.substr(p + 1)); } else parts.push_back(s);
        std::vector<std::string> out; for (auto & part : parts) for (auto & l : wrap_words(part, w)) out.push_back(l);
        return clamp_lines(out, maxl, w);
    }
    int pick_seen = -1, pick_since = 0;
    int mq_off(const std::string & full, int avail) const {   /* 선택된 줄: 1초 쉬고 가로로 흐르다 끝에서 잠깐 멈춘 뒤 처음으로 */
        int t = tw(full); if (t <= avail) return 0;
        int maxoff = t - avail + 8, span = maxoff * 25, hold0 = 1000, hold1 = 800, cyc = hold0 + span + hold1;
        int e = ts_ms - pick_since; if (e < 0) e = 0; int tc = e % cyc;
        if (tc < hold0) return 0; if (tc < hold0 + span) return (tc - hold0) / 25; return maxoff;
    }
    int dq_key = -1, dq_since = 0;
    void dline(Canvas & c, int x, int y, int w, const std::string & full) {   /* 4 (#543): 한 줄 설명이 칸보다 길면 가로로 흐른다(1초 쉼 → 흐름 → 끝에서 잠깐 멈춤 → 처음). 줄이 바뀌면 처음부터 */
        const int key = (int)scr * 256 + sel; if (key != dq_key) { dq_key = key; dq_since = ts_ms; }
        const int t = tw(full); if (t <= w) { text(c, x, y, full, WH, K); return; }
        const int maxoff = t - w + 8, span = maxoff * 25, hold0 = 1000, hold1 = 800, cyc = hold0 + span + hold1;
        int e = ts_ms - dq_since; if (e < 0) e = 0; const int tc = e % cyc; const int off = tc < hold0 ? 0 : tc < hold0 + span ? (tc - hold0) / 25 : maxoff;
        c.clip(x, y - 3, w, 22); text(c, x - off, y, full, WH, K); c.unclip();
    }
    void desc_mq(Canvas & c, int y, int h, const std::string & full, const char * help = NULL) {   /* desc() 와 같은 상자 + 한 줄 흐름 */
        int y0 = 14; if (help && y + h > c.h - 32 && help_rows(c, help) == 2) { h = c.h - 32 - 1 - y; y0 = 6; }
        rbox(c, 16, y, 608, h, OR, NULL); dline(c, 40, y + y0, 560, full);
    }
    /* ================================================================ t39: 새 화면 그리기 */

    int def_ent(int gi) const {
        std::vector<int> v = vents(gi); if (v.empty()) return -1; const UiGame & g = games[gi];
        if (!g.defent.empty()) for (int i : v) if (g.ents[i].vgi < 0 && g.ents[i].name == g.defent) return i;
        for (int i : v) if (g.ents[i].vgi < 0) return i; return v[0];
    }
    void rowlist(Canvas & c, int x, int y, int w, int nvis, const std::vector<std::string> & r, int s, int pitch, const std::vector<uint32_t> * col = NULL, const std::vector<bool> * dm = NULL) {
        int n = (int)r.size(); int top = s - nvis / 2; if (top > n - nvis) top = n - nvis; if (top < 0) top = 0;
        const bool fl_ = flat_on(c);   /* K-092 플랫: 반전 막대 없음. 고른 줄은 왼쪽 화살표+글자색 */
        for (int k = 0; k < nvis && top + k < n; k++) {
            int i = top + k, yy = y + k * pitch; bool d = dm && (*dm)[i]; uint32_t cc = (col && (*col)[i]) ? (*col)[i] : CY;
            int bh = gh_bar_h(pitch), by = yy - (bh - 16) / 2; hits.push_back(Hit(x - 6, yy - pitch / 2 + 8, w, pitch, i, s));   /* K-420: a drawn list is a list that can be tapped */
            if (i == s && fl_) text(c, x - 16, yy, "\xE2\x96\xB6", d ? GY : YL, NOBG);
            if (i == s && !fl_) c.rect(x - 6, by, w, bh, d ? GY : WH);
            c.clip(x, by, w - 12, bh); if (i == s) text(c, x, yy, fit(r[i], w - 12), fl_ ? (d ? GY : YL) : K, fl_ ? NOBG : (d ? GY : WH)); else text(c, x, yy, fit(r[i], w - 12), d ? GY : cc, fl_ ? NOBG : K); c.unclip();
        }
        if (top > 0) text(c, x + w - 30, y - 18, "↑", CY, K); if (top + nvis < n) text(c, x + w - 30, y + nvis * pitch - 4, "↓", CY, K);
    }
    void d_pick(Canvas & c);
    void d_sort(Canvas & c);
    static std::string tag_disp(const std::string & t) { return (t == "자동" || t == "수정됨" || t == "내 것") ? std::string(phr_(t.c_str())) : t; }   /* t672: display only (internal compare values stay Korean) */
    std::string ent_line(const UiGame & g, int ei, int w) { const UiEnt & e = g.ents[ei]; std::string t = phr_(e.label.c_str()); if (!e.tag.empty()) t += "  [" + tag_disp(e.tag) + "]"; return fit(t, w); }
    void d_ent(Canvas & c);
    void d_entmenu(Canvas & c);
    /* t49a (#845): 실행 순서 = 항목의 next= 사슬. 후보: 없음 → (정의 없는 작품이면 기본 실행) → 같은 폴더의 다른 항목들 */
    std::vector<std::string> next_cands(int gi, int ei) const {
        std::vector<std::string> r; r.push_back("none"); if (gi < 0 || gi >= (int)games.size()) return r; const UiGame & g = games[gi];
        bool pse = false; for (auto & e : g.ents) if (e.pseudo) pse = true; if (pse) r.push_back("-");
        for (size_t i = 0; i < g.ents.size(); i++) if ((int)i != ei && !g.ents[i].pseudo && !g.ents[i].hidden && g.ents[i].vgi < 0) r.push_back(g.ents[i].name);
        return r;
    }
    std::string next_menu_name(int gi, int menu_i) const {   /* F12 메뉴에 나타나는 이름(속성 「다음 단계로」 의 메뉴 이름). 비면 기본 문구 */
        std::vector<int> v = vents(gi); if (menu_i < 0 || menu_i >= (int)v.size()) return std::string(); const UiEnt & e = games[gi].ents[v[menu_i]]; auto it = e.kv.find("next_label");
        return (it != e.kv.end() && !it->second.empty()) ? it->second : std::string(phr_("다음 단계로 넘어가기")); }
    std::string nl_name;   /* 메뉴 이름을 고치는 중인 항목 이름 */
    std::string next_label(int gi, int menu_i) const {
        std::vector<int> v = vents(gi); if (menu_i < 0 || menu_i >= (int)v.size()) return phr_("없음"); const UiGame & g = games[gi]; auto it = g.ents[v[menu_i]].kv.find("next");
        if (it == g.ents[v[menu_i]].kv.end() || it->second.empty() || it->second == "none") return phr_("없음"); if (it->second == "-") return phr_("기본 실행");
        for (auto & e : g.ents) if (e.name == it->second) return e.label.empty() ? e.name : e.label; return it->second;
    }
    std::vector<bool> menu_dim() const {
        std::vector<bool> dm(9, false); std::vector<int> v = vents(entg); int ei = (menu_ent >= 0 && menu_ent < (int)v.size()) ? v[menu_ent] : -1; const UiGame & g = games[entg];
        if (ei < 0 || g.ents[ei].pseudo || g.ents[ei].vgi >= 0) { for (auto x : { 0, 2, 3, 4, 5, 6, 7 }) dm[x] = true; if (ei < 0 || g.ents[ei].pseudo) dm[1] = true; }
        else if (g.ents[ei].tag == "자동") { for (auto x : { 0, 2, 3, 4, 5 }) dm[x] = true; }
        else { if (g.ents[ei].tag != "수정됨") dm[3] = true; }
        return dm;
    }
    int menu_ent = 0;
    void d_tpl(Canvas & c);
    static const char * mouse_label(const std::string & m) { if (m == "none") return phr_("사용 안 함"); if (m == "optional" || m == "pointer" || m == "required") return phr_("사용"); return phr_("기본"); }   /* t869: 3값 → 사용 안 함 / 사용 / 기본 */
    std::string font_label(const std::string & f, const std::string & fk) const { if (!f.empty()) return fnt_nice_(f); if (fk == "jp") return phr_("일본어 (목록 기본)"); if (fk == "kr") return phr_("한글 (목록 기본)"); return phr_("자동 (목록 기본)"); }
    void d_edit(Canvas & c);
    int fl_filter() const { if (fl_key == "disk_c" || fl_key == "disk_d") return 2; if (fl_key == "cd") return 3; return 1; }
    static std::string size_str(long long b) { char s[32]; if (b >= 1048576) snprintf(s, sizeof s, "%d.%dMB", (int)(b >> 20), (int)(((b * 10) >> 20) % 10)); else snprintf(s, sizeof s, "%dKB", (int)(b >> 10)); return s; }
    void d_file(Canvas & c);
    void d_keyseq(Canvas & c);
    void d_step(Canvas & c);
    void d_swaped(Canvas & c);
    void d_exepick(Canvas & c);
    void k_exepick(UKey k, Act & a);
    /* 2b: 실행 파일 고르기 — 이미지 안 폴더 보기 */
    std::vector<FileItem> xp_items; std::string xp_dir, xp_dk[2]; int xp_drv = 0, xp_nd = 1; bool xp_err = false;
    void xp_load() { xp_items.clear(); xp_err = !(env.exelist && !xp_dk[xp_drv].empty() && env.exelist(eg, xp_dk[xp_drv], xp_dir, xp_items)); }
    bool xp_dos = false, xp_first = false; int xp_g = -1;   /* K-409: 도스 게임의 실행 파일 고르기. xp_first = 처음 켤 때(고르면 바로 시작) */
    bool xp_dos_open(int gi, bool first) { xp_items.clear(); if (!env.dos_list || env.dos_list(gi, xp_items) < 0) return false; xp_dos = true; xp_first = first; xp_g = gi; xp_err = false; sel = 0; scr = S_EXEPICK; return true; }
    void xp_open() {   xp_dos = false; /* A: = 첫 FD(디스크 A, 없으면 B), B: = 둘째 FD (둘 다 있을 때만) - 내장 DOS 장착 순서와 같다 */
        if (eg >= 0 && eg < (int)games.size() && gm_mach(games[eg]) == 3) { xp_dos_open(eg, false); return; }   /* K-409 */
        std::string da = kv_get("disk_a"), db = kv_get("disk_b"); xp_dk[0] = da.empty() ? db : da; xp_dk[1] = (!da.empty() && !db.empty()) ? db : std::string();
        xp_nd = xp_dk[1].empty() ? 1 : 2; xp_drv = 0; xp_dir.clear(); xp_load(); sel = 0; scr = S_EXEPICK;
    }
    void d_font(Canvas & c);
    void d_fontmk(Canvas & c); void k_fontmk(UKey k, Act & a); void mk_open(int from_mode); void mk_close(); void mk_rebake(); void mk_save();   /* t865: screens/fontmk.h */
    fontbake::State mk; fontbake::Baker mk_b; ov::BmpFont mk_pv, mk_pv2; fontbake::Info mk_info2; std::string mk_del; void mk_delete(const std::string & o, Act & a); std::vector<uint8_t> mk_base_g, mk_base_m;
    static std::string fnt_nice_(const std::string & n) { if (n == "kyuhachi_font") return phr_("탕바"); if (n == "kr_tangba_bold") return phr_("탕바 굵게"); if (n == "jp_default") return phr_("유니폰트"); if (n == "kr_mg15") return phr_("M갈무리 15"); if (n == "kr_maruminya") return phr_("마루미냐(한글)"); if (n == "jp_maruminya") return phr_("마루미냐(일본어)"); if (n.compare(0, 2, "u_") == 0) return std::string(phr_("내 글꼴")) + ": " + fontbake::label(n); return kh_disp(n); }   /* #1729 ③: 내부 파일 이름 대신 사용자용 이름 */
    std::string fnt_default_name() const { if (fnt_mode == 3) return "builtin"; if (fnt_mode == 1) return font_jp.empty() ? "kyuhachi_font" : font_jp; return font_kr.empty() ? "kyuhachi_font" : font_kr; }   /* t52g: 임시 이름 pc98player_font → kyuhachi_font */
    void jp_refresh() { const ov::BmpFont * bf = font_jp.empty() ? NULL : fnt_font(font_jp); ov::jp_set(lang == 2, bf); }   /* t858 (#1857): 일본어 글꼴을 따로 고르지 않았으면 BMP 를 쓰지 않는다 - kyuhachi_font.bmp 는 한글이 한자 칸에 들어 있어 言語 가 밋몄로 찍혔다. 비면 동봉 Shinonome FONTX2 가 쓰인다 · t52h (#134): 일본어 글꼴 BMP · 언어를 글자 그리기에 알림 */
    /* t855 (#1711): 메뉴 글꼴 = M갈무리(MonadABXY, OFL) 계열. 이름 = <계열 mg|dg|gg><크기 10|12|15>[b = 진짜 Bold 판]. quiple 갈무리(galmuri14 …)는 뒤쪽 선택지 */
    static bool mf_split(const std::string & n, std::string & fam, int & sz, bool & bd) {
        if (n.size() < 3) return false; fam = n.substr(0, 2); if (fam != "mg" && fam != "dg" && fam != "gg") return false;
        size_t i = 2; int v = 0, d = 0; while (i < n.size() && isdigit((unsigned char)n[i])) { v = v * 10 + (n[i] - '0'); i++; d++; }
        if (!d) return false; bd = false; if (i < n.size()) { if (n[i] == 'b' && i + 1 == n.size()) bd = true; else return false; }
        sz = v; return true;
    }
    static std::string mf_make(const std::string & fam, int sz, bool bd) { return fam + std::to_string(sz) + (bd ? "b" : ""); }
    static int mf_usz(const std::string & n) { size_t p = n.find_last_of('_'); if (p == std::string::npos || p < 2 || p + 1 >= n.size()) return 0; int v = 0; for (size_t i = p + 1; i < n.size(); i++) { if (!isdigit((unsigned char)n[i])) return 0; v = v * 10 + (n[i] - '0'); } return (v >= 8 && v <= 16) ? v : 0; }   /* t865: 내 글꼴 메뉴용 u_<이름>_<칸폭> */
    static bool mf_user(const std::string & n) { return n.size() > 4 && n.compare(0, 2, "u_") == 0 && mf_usz(n) > 0; }
    static int mf_full(const std::string & n) { std::string f; int s; bool b; if (mf_user(n)) return mf_usz(n); if (mf_split(n, f, s, b)) return s; return (n == "galmuri14" || n == "galmuri14b") ? 14 : 11; }   /* 전각 칸 폭 = 글꼴 크기 */   /* t858: galmuri14b = 14 (합성 Bold 시트) */
    static int mf_half(const std::string & n) { std::string f; int s; bool b; if (mf_user(n)) return mf_usz(n) / 2 + 2; if (mf_split(n, f, s, b)) return s / 2 + 2; return 8; }   /* 반각 칸 폭 (10→7 · 12→8 · 15→9) */
    bool menu_tall() const { return (mf_user(font_ui) && mf_usz(font_ui) >= 14) || font_ui == "mg15" || font_ui == "mg15b" || font_ui == "galmuri14" || font_ui == "galmuri14b"; }   /* t858: 14·15px급 메뉴 글꼴 - 목록·값 열 줄 피치 18 */
    bool mf_have(const std::string & n) const { for (auto & x : mfonts) if (x.ok && x.name == n) return true; return false; }
    std::map<std::string, std::vector<int> > adv_cache;   /* t855: M갈무리 시트 열 1 → 글자 폭표 */
    const int * mf_adv(const std::string & name, const ov::BmpFont * b) {
        std::string f_; int s_; bool b_; if (!b || !b->ok || !(mf_split(name, f_, s_, b_) || mf_user(name))) return NULL;
        auto it = adv_cache.find(name); if (it == adv_cache.end()) { std::vector<int> v(128, 0); bool any = false; const int hw_ = mf_half(name); for (int ch = 32; ch < 127; ch++) { int n = 0; for (int i = 0; i < 16; i++) if (b->ink(1600 + i, ch * 16)) n++; v[ch] = n ? n : hw_; if (n) any = true; } if (!any) v.clear(); it = adv_cache.insert(std::make_pair(name, v)).first; }
        return it->second.empty() ? NULL : it->second.data();
    }
    void menu_font_apply() {
        if (font_ui.empty() || font_ui == "builtin") { ov::g_menu_bmp = NULL; ov::g_menu_advp = NULL; ov::g_menu_half = 8; ov::g_menu_full = 16; return; }
        std::string fu = font_ui; if (!mf_have(fu)) { if (mf_have("mg12")) fu = "mg12"; else if (mf_have("galmuri14")) fu = "galmuri14"; }   /* 시트가 없으면 있는 것으로 */
        if (mbmp_name != fu) { mbmp_name = fu; mbmp.ok = false; for (auto & x : mfonts) if (x.name == fu) { mbmp.load(x.path); break; } }
        ov::g_menu_bmp = mbmp.ok ? &mbmp : NULL; ov::g_menu_advp = mbmp.ok ? mf_adv(fu, &mbmp) : NULL; ov::g_menu_half = mbmp.ok ? mf_half(fu) : 8; ov::g_menu_full = mbmp.ok ? mf_full(fu) : 16;
    }
    const ov::BmpFont * mfont_get(const std::string & name) { for (auto & x : mfonts) if (x.name == name && x.ok) { auto it = fnt_cache.find("\x01" + name); if (it == fnt_cache.end()) { ov::BmpFont & f = fnt_cache["\x01" + name]; f.load(x.path); return f.ok ? &f : NULL; } return it->second.ok ? &it->second : NULL; } return NULL; }
    static std::string mfont_label(const std::string & n) { { std::string f_; int s_; bool b_; if (mf_split(n, f_, s_, b_)) return std::string(f_ == "mg" ? phr_("M갈무리") : f_ == "dg" ? phr_("둥근갈무리") : phr_("굴린갈무리")) + " " + std::to_string(s_) + (b_ ? " Bold" : ""); } if (mf_user(n)) return std::string(phr_("내 글꼴")) + ": " + kh_disp(fontbake::label(n)); if (n == "galmuri14") return phr_("갈무리14"); if (n == "galmuri14b") return phr_("갈무리14 굵게"); if (n == "galmuri11") return phr_("갈무리11"); if (n == "galmuri11bold") return phr_("갈무리11 굵게"); if (n == "galmurimono11") return phr_("갈무리 모노11"); if (n == "builtin") return phr_("옛 메뉴 글꼴"); return kh_disp(n); }
    std::string fnt_cur() const { if (fnt_mode == 3) return font_ui; if (fnt_mode == 0) return font_kr; if (fnt_mode == 1) return font_jp; return kv_get("font"); }
    const ov::BmpFont * fnt_font(const std::string & name) {
        if (name.empty()) return NULL; auto it = fnt_cache.find(name); if (it != fnt_cache.end()) return it->second.ok ? &it->second : NULL;
        ov::BmpFont & f = fnt_cache[name]; for (auto & x : fonts) if (x.name == name && x.ok) { f.load(x.path); break; } return f.ok ? &f : NULL;
    }
    /* ================= t48b: 한글 화면 키보드 (이름 칸). 패드 · 마우스/터치 · 물리 키보드(보조) 모두. 게임으로 키가 가지 않는다(메뉴 프로세스, kbov 는 메뉴 중 꺼짐) ================= */
    static const char * hk_row(int r) { static const char * const R[4] = { "1234567890", "qwertyuiop", "asdfghjkl-", "zxcvbnm.,_" }; return R[r]; }
    static int hk_len(int r) { return r < 4 ? 10 : 6; }
    static void hk_rect(int r, int q, int & x, int & y, int & w, int & h) {
        h = 28; y = 84 + r * 34;
        if (r < 4) { w = 52; x = 40 + q * 56; return; }
        static const int W[6] = { 84, 84, 120, 84, 84, 84 }; x = 40; for (int i = 0; i < q; i++) x += W[i] + 8; w = W[q];
    }
    std::string hk_label(int r, int q) const {
        if (r == 4) { static const char * const L[6] = { phr_("한/영"), "SHIFT", phr_("띄어쓰기"), phr_("지움"), phr_("완료"), phr_("취소") }; return L[q]; }
        char ch = hk_row(r)[q]; bool al = ch >= 'a' && ch <= 'z'; std::string s;
        if (al && hc.han) hg::put_utf8(s, hg::key_to_jamo(ch, osk_shift)); else s += (al && osk_shift) ? (char)(ch - 32) : ch;
        return s;
    }
    void hk_cancel() { scr = osk_ret; if (osk_ret == S_EDIT) sel = 0; }
    void hk_press(int r, int q) {   /* 키 하나를 누른다(패드 ○ · 마우스 · 시험 스크립트 공통). 맨 아랫줄 = 한/영 · SHIFT · 띄어쓰기 · 지움 · 완료 · 취소 */
        hc.buf = osk_buf;
        if (r < 4) {
            char ch = hk_row(r)[q]; bool al = ch >= 'a' && ch <= 'z';
            if (al && hc.han) hc.key_jamo(hg::key_to_jamo(ch, osk_shift)); else hc.put_ascii((al && osk_shift) ? (char)(ch - 32) : ch);
            osk_shift = false;
        } else switch (q) {
            case 0: hc.toggle(); osk_shift = false; break;
            case 1: osk_shift = !osk_shift; break;
            case 2: hc.put_ascii(' '); osk_shift = false; break;
            case 3: hc.back(); osk_shift = false; break;
            case 4: osk_buf = hc.buf; osk_done(); return;
            case 5: osk_buf = hc.buf; hk_cancel(); return; }
        osk_buf = hc.buf;
    }
    void hk_key(UKey k) {   /* 패드: 방향 = 이동, ○ = 누르기, □ = 지움, △ = 한/영, L = SHIFT, R = 띄어쓰기, SELECT = 완료, × = 취소 */
        auto clampc = [&]() { int n = hk_len(osk_r); if (osk_c >= n) osk_c = n - 1; };
        if (k == UK_UP) { osk_r = (osk_r + 4) % 5; clampc(); } else if (k == UK_DOWN) { osk_r = (osk_r + 1) % 5; clampc(); }
        else if (k == UK_LEFT) { int n = hk_len(osk_r); osk_c = (osk_c + n - 1) % n; } else if (k == UK_RIGHT) { int n = hk_len(osk_r); osk_c = (osk_c + 1) % n; }
        else if (k == UK_OK) hk_press(osk_r, osk_c);
        else if (k == UK_SQ) hk_press(4, 3); else if (k == UK_TRI) hk_press(4, 0); else if (k == UK_L) hk_press(4, 1); else if (k == UK_R) hk_press(4, 2);
        else if (k == UK_SELECT) hk_press(4, 4); else if (k == UK_CANCEL) hk_press(4, 5);
    }
    bool pointer(int vx, int vy) {   /* 마우스 · 터치: 가상 640x400 좌표. 키 위면 그 키를 누른다 */
        if (kh_burn_upper_pointer()) return false;   /* K-367: 깨운 포인터는 메뉴로 안 넘긴다 */
        if (scr == S_MPLAY && mplay_tap(vx, vy)) return true;   /* K-093: 하단판 버튼 탭(헤드리스 tap: 토큰·실기기 공통) */
        if (scr != S_OSK || !osk_hg) return false;
        for (int r = 0; r < 5; r++) for (int q = 0; q < hk_len(r); q++) { int x, y, w, h; hk_rect(r, q, x, y, w, h); if (vx >= x && vx < x + w && vy >= y && vy < y + h) { osk_r = r; osk_c = q; hk_press(r, q); return true; } }
        return false;
    }
    void hk_text(const std::string & s) {   /* 물리 키보드(SDL 글자 이벤트): 영문 글자는 한 모드면 두벌식, 그 밖(IME 가 확정한 한글 · 숫자 · 기호)은 그대로 */
        hc.buf = osk_buf; size_t i = 0;
        while (i < s.size()) {
            unsigned char b = (unsigned char)s[i]; size_t n = b < 0x80 ? 1 : (b >= 0xF0 ? 4 : (b >= 0xE0 ? 3 : (b >= 0xC0 ? 2 : 1))); if (i + n > s.size()) n = s.size() - i;
            if (b < 0x80) { if (b >= 0x20 && b != 0x7F) { if (hc.han && ((b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z'))) hc.key_jamo(hg::key_to_jamo((char)b, b >= 'A' && b <= 'Z')); else hc.put_ascii((char)b); } }
            else hc.put_utf8_text(s.substr(i, n));
            i += n;
        }
        osk_buf = hc.buf;
    }
    void hk_script(const std::string & sc) {   /* 시험 전용: hg::run_script 와 같은 토큰으로 실제 키(hk_press)를 누른다. 영문 = 글자 키, ^ = SHIFT, _ = 띄어쓰기, < = 지움, ! = 한/영 */
        for (char ch : sc) {
            if (ch == '^') { hk_press(4, 1); continue; } if (ch == '!') { hk_press(4, 0); continue; } if (ch == '<') { hk_press(4, 3); continue; } if (ch == '_') { hk_press(4, 2); continue; }
            bool found = false; char lc = (ch >= 'A' && ch <= 'Z') ? (char)(ch + 32) : ch;
            for (int r = 0; r < 4 && !found; r++) for (int q = 0; q < 10; q++) if (hk_row(r)[q] == lc) { if (ch >= 'A' && ch <= 'Z') hk_press(4, 1); hk_press(r, q); found = true; break; }
        }
    }
    void d_hosk(Canvas & c);
    void d_osk(Canvas & c);
    void d_name(Canvas & c);
    void d_yn(Canvas & c, Scr under);
    void d_hddask(Canvas & c);
    void d_add(Canvas & c);
    void d_screen(Canvas & c);
    void d_phos(Canvas & c); Act k_phos(UKey k, Act & a); bool phos_pg = false;
    void d_bgfx(Canvas & c); Act k_bgfx(UKey k, Act & a); bool bgfx_pg = false; bool scr_fx_pg = false, scr_osd_pg = false;   /* K-392: 화면 > 효과 · 화면에 띄우는 것 하위 */ bool back_xy(int & x, int & y) const { const int p = g.backpos; if (p < 0 || p > 3) return false; x = (p & 1) ? 592 : 0; y = (p & 2) ? 336 : 0; return true; } int bgfx_pv() const { return bgfx_pg && scr == S_SCREEN && sel >= 0 && sel < bgx::NFX ? sel : -1; }   /* kx-bg */   /* t662 (#635): phosphor sub-page of S_SCREEN */
    bool back_arrow_on(void) const { return scr != S_MAIN && !ov::g_khd_nobk && ov::g_helpdev == 2; }   /* K-097 추가3: 뒤로 화살표 중앙 판정 — 기본 숨김, 마지막 입력이 터치일 때만. 위 그리기·아래 그리기·터치 판정이 전부 여기를 지난다 */
    bool back_arrow_panel_on(void) const { return scr != S_MAIN && ov::g_helpdev == 2; }   /* K-389: 아래 화면은 g_khd_nobk(위 화살표 숨김)를 보지 않는다 — 아래 화면 ←는 터치 때 그린다 */
    void d_screen_t48b2_old(Canvas & c) {
        titlebar(c, phr_("화면 설정"));
        Settings & s = eff(); bool crt = s.shader == 1;
        rbox(c, 16, 24, 288, 212, WH, phr_("화면 설정"));
        std::vector<std::string> n = { phr_("적용 범위"), phr_("비율"), phr_("셰이더"), phr_("곡면"), phr_("번짐"), phr_("주사선 세기"), phr_("마스크"), phr_("창 배율") };
        std::vector<bool> dim = { false, false, false, !crt, !crt, !crt, !crt, false };
        items(c, 40, 44, 256, n, sel, 24, &dim);
        rbox(c, 320, 24, 304, 212, WH, phr_("선택지"));
        auto row = [&](int i) { return sel == i; };
        const char * sc[] = { phr_("전역"), phr_("작품·따름"), phr_("작품·전용") }; choices(c, 344, 44, sc, 3, scope3(), WH, row(0));
        const char * rt[] = { "4:3", "16:10", phr_("정수배") }; choices(c, 344, 68, rt, 3, s.ratio, WH, row(1));
        const char * sh[] = { "sharp", "crt", "nearest" }; choices(c, 344, 92, sh, 3, s.shader, WH, row(2));
        if (crt) {
            char b[16]; snprintf(b, sizeof b, "%.2f", s.curve_f()); barv(c, 340, 116, 232, s.curve / 10.0, phr_("평면"), phr_("최대"), WH, row(3)); text(c, 578, 116, b, WH, K);
            snprintf(b, sizeof b, "%d", s.bleed * 10); barv(c, 340, 140, 232, s.bleed / 10.0, phr_("없음"), phr_("최대"), WH, row(4)); text(c, 578, 140, b, WH, K);
            snprintf(b, sizeof b, "%d", s.scan * 10); barv(c, 340, 164, 232, s.scan / 10.0, phr_("약"), phr_("강"), WH, row(5)); text(c, 578, 164, b, WH, K);
            const char * mk[] = { phr_("꺼짐"), phr_("약"), phr_("중"), phr_("강") }; choices(c, 344, 188, mk, 4, s.mask, WH, row(6));
        } else for (int i = 3; i < 7; i++) text(c, 344, 44 + i * 24, phr_("(crt 에서만)"), GY, K);
        { const char * wm[] = { "x1", "x2", "x3", "x4", "x5", phr_("사용자 지정") }; unsigned dmk = 0; for (int i = 0; i < WMN; i++) if (i + 1 > wmax) dmk |= 1u << i;
          choicesd(c, 344, 212, wm, 6, wmult ? wmult - 1 : 5, WH, dmk); }
        rbox(c, 16, 240, 608, 82, WH, phr_("미리보기"));
        thumb(c, game(), 40, 258, 96, 60);
        const UiGame * gm = game();
        { std::string sf = gm && gm->lastslot >= 0 ? phr_("  마지막 저장 (") + gm->slot[gm->lastslot].stamp + ")" : std::string(); text(c, 156, 258, gm && gm->lastslot >= 0 ? fit_title(kh_disp(gm->title), 440 - tw(sf)) + sf : std::string(phr_("표본 화면")), CY, K); }
        text(c, 156, 278, phr_("값을 바꾸면 이 화면에도 바로 적용됩니다."), WH, K);
        text(c, 156, 298, dkey(phr_("{○}:확정   {×}:바꾸기 전 값으로 되돌림")), WH, K);
        char wb[192]; if (wmult) snprintf(wb, sizeof wb, phr_("창 x%d (%dx%d) · 회색 = 모니터에 안 들어감 · Alt+[ ]"), wmult, 640 * wmult, 480 * wmult); else snprintf(wb, sizeof wb, phr_("창 사용자 지정 %dx%d · 테두리로 끈 크기 · Alt+[ ]"), winw, winh);
        static std::string wd; wd = wb;
        static const char * dd[] = { phr_("적용 범위: 전역은 모든 작품, 이 작품은 고른 작품만."), phr_("화면 비율: 4:3 은 원래 비율, 정수배는 또렷한 배율."), phr_("셰이더: sharp 는 또렷, crt 는 주사선과 마스크, nearest 는 원본."), phr_("모니터 곡면: crt 셰이더에서 화면 가장자리를 둥글게 보이게 합니다."), phr_("번짐: 색 어긋남·가로 번짐·밝은 곳 번짐을 함께 줍니다 (0 = 끔)."), phr_("주사선 세기: 가로줄 무늬의 진하기입니다."), phr_("마스크: 화소 배열 무늬의 진하기입니다.") };
        desc(c, 324, 44, { fit(sel < 7 ? std::string(dd[sel]) : wd, 560) });
        helpline(c, phr_("↑↓:선택, ←→:값, ○:결정, ×:취소(되돌림), △:출하 시 설정"));
    }
    void d_conf(Canvas & c);
    void d_save(Canvas & c);
    void d_extra(Canvas & c);
    void d_game(Canvas & c);
    bool no_games() const { for (auto & gm : games) if (!gm.istool && !gm.id.empty()) return false; return true; }
    void start_ok(Act & a) {   /* t52i (B1): 0 이어하기 · 1 처음부터 · 2 시스템 디스크만 부팅(= 부가 메뉴의 같은 항목, 호스트 A_EXTRA arg 1) */
        /* K-181 #10: 게임이 하나도 없으면 시작 금지(도구 오실행 방지). 도구 탭에서는 도구를 그대로 쓴다. */
        if (tab != TAB_TOOL) {
            int nreal = 0; for (auto & gm : games) if (!gm.istool && !gm.id.empty()) nreal++;
            if (nreal == 0 || (game() && (game()->id.empty() || game()->istool))) {
                msg.clear(); go(S_ADD, 0); return;   /* K-409: 넣는 화면으로 바로 */
            }
        }
        if (game() && game()->id == "diag") {   /* K-112C: 도구 탭 「진단」 = 기존 S_DIAG로, 취소하면 도구 탭으로(설정 쪽 진입은 screen.h sel==46 그대로) */
            diag_wait = 0; diag_ans.clear(); diag_ret = S_PICK; sel = 0; go(S_DIAG, 0); return;
        }
        if (game() && game()->id == "midplay") {   /* K-088: 도구 탭 MIDI 플레이어 = 내부 화면(에뮬 시작 없음). 장치·목록은 메뉴 루프가 연다 */
            mp_top = 0; mp_n = 0; mp_done = false; sel = 0; go(S_MPLAY, 0); return;
        }
        if (game() && game()->id == "dbedit") {   /* K-352: 도구 탭 「게임 DB 편집」 = 브라우저 페이지 열기 (호스트 콜백; 화면은 그대로 둔다) */
            if (g_dbedit_cb) g_dbedit_cb(); else msg = std::string(phr_("게임 DB 편집")); return;
        }
        if (startsel == 3) { slotsel = 0; save_mode = false; save_from_start = true; go(S_SAVE, 0); { const UiGame * gl_ = game(); if (gl_ && gl_->lastslot >= 0) slotsel = gl_->lastslot; } return; }   /* #1478: 세이브 관리 = 시작 팝업 4번째 줄 (취소하면 팝업으로 돌아옴) */
        if (startsel == 0 && !has_save(game())) return;
        if (game() && (game()->id.empty() || !blk_cur().empty())) return;
        if (startsel >= 1 && game() && game()->need_install) { begin_install(cur); return; }
        if (startsel == 2 && game() && gm_mach(*game()) == 3) { xp_dos_open(cur, true); return; }   /* K-409: 도스에는 시스템 디스크가 없다 → 실행 파일 고르기 */
        if (startsel == 2) { a.t = A_EXTRA; a.arg = 1; a.game = cur; return; }
        if (startsel == 1 && game() && gm_mach(*game()) == 3 && env.dos_list) { std::vector<FileItem> l_; if (env.dos_list(cur, l_) == 0 && xp_dos_open(cur, true)) return; }   /* K-409: 무엇으로 켤지 모르면 한 번 묻는다 */
        a.t = A_START; a.game = cur; a.entry = sel_entry; a.resume = (startsel == 0);
    }
    void d_help(Canvas & c);
    void d_keys(Canvas & c);

    /* ================================================================ t39: 새 화면 입력 */
    bool new_scr() const { switch (scr) { case S_SORT: case S_ENT: case S_ENTMENU: case S_TPL: case S_EDIT: case S_FILE: case S_KEYSEQ: case S_STEP: case S_SWAPED: case S_FONT: case S_OSK: case S_NAME: case S_YN: case S_HDDASK: case S_LANG: case S_STEM: case S_TIDY: case S_CHEAT: case S_PAD: case S_TOUCH: case S_MPLAY: case S_PADKEY: case S_HOT: case S_EXT: case S_KBPICK: case S_SET: case S_GKB: case S_SHARE: case S_SHIMP: case S_SHPREV: case S_SHIM: case S_EXEPICK: return true; default: return false; } }
    static std::string parent_of(const std::string & p) { size_t d = p.find_last_of("\\/"); return d == std::string::npos || d == 0 ? std::string() : p.substr(0, d); }
    static std::vector<std::string> split_commas(const std::string & s) { std::vector<std::string> r; size_t p = 0; while (p <= s.size() && !s.empty()) { size_t e = s.find(',', p); if (e == std::string::npos) e = s.size(); if (e > p) r.push_back(s.substr(p, e - p)); p = e + 1; } return r; }
    static std::string join_commas(const std::vector<std::string> & v) { std::string o; for (auto & x : v) { if (!o.empty()) o += ","; o += x; } return o; }
    int lst_top = 0;   /* kx-nova: 설정 목록 스크롤 - 맨 위에 보이는 줄 번호. 커서를 따라간다 */
    int lst_vis = 0, lst_page = 0;   /* K-387: 아래 화면 큰 칸 목록의 보이는 줄 수·한 쪽 줄 수 (▶◀ 쪽 넘김용) */
    int lst_pg_top = 0, pg_fwd_top = -1, pg_fwd_sel = 0, pg_back_top = -1, pg_back_sel = 0, pad_top_keep = 0;   /* K-389: 쪽 넘김 목표 자리 + 들어갔다 나올 때 목록 첫 줄 보관 */
    bool touch_from_conf = false;   /* K-390: 터치 키 배치를 조작 > 터치에서 열었는가 (뒤로 복귀용) */
    int lst_win(int n, int sel, int cap) { if (n <= cap) { lst_top = 0; return 0; } if (sel < lst_top) lst_top = sel; if (sel >= lst_top + cap) lst_top = sel - cap + 1; if (lst_top > n - cap) lst_top = n - cap; if (lst_top < 0) lst_top = 0; return lst_top; }
    void lst_arrows(Canvas & c, int top, int n, int cap, int x, int yu, int yd) {   /* 위/아래에 숨은 줄이 있으면 ▲▼ */
        if (top > 0) for (int i = 0; i < 5; i++) c.rect(x - i, yu + i, 1 + 2 * i, 1, CY);
        if (top + cap < n) for (int i = 0; i < 5; i++) c.rect(x - i, yd + 4 - i, 1 + 2 * i, 1, CY);
    }
    int sv_arm = -1;   /* kx-touch: 이미 쓴 슬롯에 저장 = 두 번 눌러야 덮어쓴다 */
    void yn_open(Scr ret, int act, const std::string & a0, const std::string & a1 = std::string(), const std::string & a2 = std::string(), int arg = 0) { yn_msg[0] = a0; yn_msg[1] = a1; yn_msg[2] = a2; yn_act = act; yn_ret = ret; ynsel = 1; yn_frames = 0; yn_arg = arg; scr = S_YN; }
    void indiv_yn_open(Scr ret, bool all) { yn_open(ret, all ? YN_INDIVALL : YN_INDIVRESET, phr_(all ? "indiv_allq1" : "indiv_q1"), phr_("indiv_what"), phr_("indiv_savesafe")); }   /* K-384: 지우는 것을 한 줄로 + 세이브는 안 지움 */
    std::string default_label(int g) const { return games[g].lang == "jp" ? std::string(phr_("원판 일본어")) : games[g].lang == "ko" ? std::string(phr_("한글판")) : std::string(phr_("기본")); }
    void resolved_into(int g, ent::Kv & out) { out.clear(); if (env.resolved) env.resolved(g, out); }
    void begin_new_from_kv(int g, const ent::Kv & kv, const std::string & name) { eg = g; ed = kv; ed_name = ent::unique_name(name, ents_used(g)); en_orig = ed_name; ed0 = ent::Kv(); ed_name0 = ed_name; enew = true; ed_setdef = false; msg.clear(); sel = 0; scr = S_EDIT; }
    void begin_edit_ent(int gi, int vi) {
        std::vector<int> v = vents(gi); const UiEnt * e = (vi >= 0 && vi < (int)v.size()) ? &games[gi].ents[v[vi]] : NULL;
        if (!e || e->pseudo) { ent::Kv kv; resolved_into(gi, kv); begin_new_from_kv(gi, kv, e ? e->label : default_label(gi)); return; }
        if (e->vgi >= 0) {
            int tg = e->vgi; int di = def_ent(tg);
            if (di >= 0 && !games[tg].ents[di].pseudo) { const UiEnt & e2 = games[tg].ents[di]; eg = tg; ed = e2.kv; ed_name = e2.name; en_orig = e2.name; ed0 = ed; ed_name0 = ed_name; enew = false; ed_setdef = false; msg.clear(); sel = 0; scr = S_EDIT; return; }
            ent::Kv kv; resolved_into(tg, kv); begin_new_from_kv(tg, kv, e->label); return;
        }
        eg = gi; ed = e->kv; ed_name = e->name; en_orig = e->name; ed0 = ed; ed_name0 = ed_name; enew = false; ed_setdef = false; msg.clear(); sel = 0; scr = S_EDIT;
    }
    void begin_new_tpl_quick(int t) {   /* K-060b #16: 템플릿 고르면 편집 화면 없이 바로 등록. 편집은 나중에 ENT에서 □(선택) */
        int g = entg; ent::Kv kv; std::string nm;
        if (t < 8) { kv = ent::tpl_kv(t); std::vector<std::string> fl; files_of(g, fl); ent::autofill(kv, fl); nm = kv["label"]; if (t == 6 && games[g].lang == "ko") nm = phr_("원판 일본어"); }
        else { resolved_into(g, kv); nm = default_label(g) + phr_(" 복사"); }
        nm = ent::unique_name(nm, ents_used(g)); kv["label"] = nm;
        std::string setdef; { bool anyreal = false; for (auto & e : games[g].ents) if (!e.pseudo && e.vgi < 0 && !e.hidden) anyreal = true; if (!anyreal) setdef = nm; }   /* 첫 항목은 자동으로 기본 (save_ed와 같은 규칙) */
        bool ok = env.save && env.save(g, nm, kv, setdef);
        if (ok && env.reload) env.reload(g);
        msg = ok ? (std::string(phr_("저장했습니다: ")) + nm) : std::string(phr_("저장하지 못했습니다."));
        dirty = true; scr = S_ENT; std::vector<int> v = vents(entg); sel = 0; for (size_t i = 0; i < v.size(); i++) if (games[entg].ents[v[i]].name == nm && games[entg].ents[v[i]].vgi < 0) sel = (int)i;
    }
    bool save_ed(int * out_index = NULL) {
        if (ed_name.empty()) { msg = phr_("이름이 비어 있습니다."); return false; }
        std::string nm = ed_name; if (enew || nm != en_orig) nm = ent::unique_name(nm, ents_used(eg, en_orig));
        ed["label"] = nm; ed_name = nm; std::string setdef = ed_setdef ? nm : std::string();
        if (setdef.empty() && games[eg].defent.empty()) { bool anyreal = false; for (auto & e : games[eg].ents) if (!e.pseudo && e.vgi < 0 && !e.hidden) anyreal = true; if (!anyreal) setdef = nm; }   /* 첫 항목은 자동으로 기본 */
        if (!enew && nm != en_orig && games[eg].defent == en_orig) setdef = nm;
        bool ok = env.save && env.save(eg, nm, ed, setdef);
        if (ok && !enew && nm != en_orig && env.del) env.del(eg, en_orig, false);
        if (ok) { if (env.reload) env.reload(eg); ed0 = ed; ed_name0 = nm; en_orig = nm; enew = false; msg = phr_("저장했습니다: ") + nm; dirty = true; } else msg = phr_("저장하지 못했습니다.");
        (void)out_index; return ok;
    }
    void leave_edit_to_ent() { scr = S_ENT; std::vector<int> v = vents(entg); sel = 0; for (size_t i = 0; i < v.size(); i++) if (games[entg].ents[v[i]].name == en_orig && games[entg].ents[v[i]].vgi < 0) sel = (int)i; }
    void fl_goto(const std::string & p) {
        fl_dir = kh_disp(p); fl_items.clear(); std::string root = fl_ri < (int)fl_roots.size() ? kh_disp(fl_roots[fl_ri].second) : std::string();   /* K-393: 경로는 UTF-8 한 가지로 — ACP 루트에 UTF-8 이름을 이어 붙이면 깨진다 */
        if (!fl_dir.empty() && fl_dir != root) { FileItem u; u.name = ".."; u.dir = true; fl_items.push_back(u); }
        std::vector<FileItem> all; if (env.list_dir) all = env.list_dir(p); std::vector<FileItem> ds, fs;
        for (auto & f : all) { if (f.dir) ds.push_back(f); else if (ent::img_kind(f.name) == fl_filter()) fs.push_back(f); }
        std::sort(ds.begin(), ds.end(), [](const FileItem & a, const FileItem & b) { return ent::lower(a.name) < ent::lower(b.name); });
        std::sort(fs.begin(), fs.end(), [&](const FileItem & a, const FileItem & b) { if (fl_sort_kind) { std::string ea = ent::ext_of(a.name), eb = ent::ext_of(b.name); if (ea != eb) return ea < eb; } return ent::lower(a.name) < ent::lower(b.name); });
        for (auto & f : ds) fl_items.push_back(f); for (auto & f : fs) fl_items.push_back(f); sel = 0;
    }
    int fl_prev_sel = 0;
    void fl_open(const std::string & key, int swi = -1) {
        fl_key = key; fl_swapi = swi; fl_ret = key.compare(0, 4, "swap") == 0 ? S_SWAPED : S_EDIT; fl_prev_sel = sel; fl_roots.clear();
        fl_roots.push_back(std::make_pair(std::string(phr_("이 게임 폴더")), imgdir_of(eg))); std::string par = parent_of(games[eg].dir); if (!par.empty()) fl_roots.push_back(std::make_pair(std::string(phr_("작품 폴더들")), par));
        if (env.roots) for (auto & r : env.roots()) {
            std::string lab = r;   /* #B4: 안드로이드 저장소 루트는 탭 폭(120)에 경로가 안 들어가므로 「내장 저장소」 / SD 이름으로 */
            if (r == "/storage/emulated/0") lab = phr_("내장 저장소"); else if (r.compare(0, 9, "/storage/") == 0 && r.size() > 9) lab = r.substr(9);
            fl_roots.push_back(std::make_pair(lab, r)); }
        fl_ri = 0; scr = S_FILE; fl_goto(fl_roots[0].second);
    }
    std::string fl_value(const std::string & name) const {
        std::string path = fl_dir + std::string(1, env.sep) + name, base = kh_disp(imgdir_of(eg)) + std::string(1, env.sep);   /* K-394: fl_dir(UTF-8)과 같은 글자로 맞춘다 */
        if (path.compare(0, base.size(), base) == 0) return path.substr(base.size()); return path;
    }
    void fl_apply(const std::string & v) {   /* v 가 빈칸이면 비움 */
        if (fl_key == "swap_add") { if (!v.empty()) sw.push_back(v); }
        else if (fl_key == "swap_set") { if (fl_swapi >= 0 && fl_swapi < (int)sw.size()) { if (v.empty()) sw.erase(sw.begin() + fl_swapi); else sw[fl_swapi] = v; } }
        else kv_set(fl_key.c_str(), v);
        scr = fl_ret; sel = fl_prev_sel; if (fl_ret == S_SWAPED && sel >= (int)sw.size() + 1) sel = (int)sw.size();
    }
    void open_font(int mode, Scr ret) {
        fnt_mode = mode; fnt_ret = ret; fnt_prev_sel = sel; fnt_opts.clear(); fnt_need.clear(); fnt_opts.push_back(std::string());
        if (mode == 3) {   /* t852: 메뉴 글꼴 - 갈무리 시트만(게임 글꼴은 섞지 않는다). 맨 끝 builtin = 옛 메뉴 글꼴 */
            fnt_opts.clear(); { static const char * fm[1] = { "mg" }; for (const char * q : fm) { bool any = false; for (auto & f : mfonts) { std::string f_; int s_; bool b_; if (f.ok && mf_split(f.name, f_, s_, b_) && f_ == q) any = true; } if (any) fnt_opts.push_back(std::string("#") + q); } }   /* t855: M갈무리 계열 3 → quiple 갈무리 → 옛 글꼴 → 크기 · 굵기 줄 */
            /* #1729: 메뉴 글꼴 선택지 = M갈무리만(크기 10·12·15 · Bold). quiple 갈무리·옛 글꼴·둥근·굴린은 뺌 */
            if (mf_have("galmuri14")) fnt_opts.push_back("galmuri14"); if (mf_have("galmuri14b")) fnt_opts.push_back("galmuri14b"); for (auto & x_ : mfonts) if (x_.ok && mf_user(x_.name)) fnt_opts.push_back(x_.name); fnt_opts.push_back("builtin"); fnt_opts.push_back("#sz"); fnt_opts.push_back("#bd");
            fnt_opts.push_back("#mk");   /* t865: 내 글꼴 가져오기 (윈도 먼저) */
   /* t857: 슨상 「14」 - quiple 갈무리14 복원 */   /* t858: galmuri14b (합성 Bold 시트) */
            sel = 0; { std::string f_; int s_; bool b_; const std::string want = mf_split(font_ui, f_, s_, b_) ? std::string("#") + f_ : font_ui; for (size_t i = 0; i < fnt_opts.size(); i++) if (fnt_opts[i] == want) sel = (int)i; } scr = S_FONT; return;
        }
        if (mode == 2) {
            const UiGame & g = games[eg]; std::string fk = kv_get("font_kind"), lg = kv_get("game_lang"); if (lg.empty()) lg = kv_get("lang"); std::string lang = !lg.empty() ? lg : fk == "jp" ? "jp" : fk == "kr" ? "ko" : g.lang;   /* K-001: lang = 옛 이름 호환 읽기 */
            fnt_need = !g.fgroup.empty() ? g.fgroup : (lang == "jp" ? "jis" : "ks2350");
            for (auto & f : fonts) if (f.ok && f.group == fnt_need) fnt_opts.push_back(f.name);   /* t52c: 이 작품의 묶음 글꼴을 먼저, 그다음 다른 묶음·전용 글꼴도 고를 수 있다(전용 글꼴 작품용) */
            for (auto & f : fonts) if (f.ok && f.group != fnt_need) fnt_opts.push_back(f.name);
        } else { std::string grp = mode == 0 ? "ks2350" : "jis"; fnt_need = grp; for (auto & f : fonts) if (f.ok && f.group == grp) fnt_opts.push_back(f.name); for (auto & f : fonts) if (f.ok && f.group != grp) fnt_opts.push_back(f.name); }   /* t52c: 다른 묶음도 고를 수 있다 */
        if (mode == 0) fnt_opts.push_back("#mk");   /* t865: 내 글꼴 가져오기 */
        if (mode == 2) fnt_opts.push_back("#ly");   /* 5224: 한글패치 글꼴 배치 A/B (작품별, 기본 A) */
        sel = 0; std::string cv = fnt_cur(); for (size_t i = 0; i < fnt_opts.size(); i++) if (fnt_opts[i] == cv) sel = (int)i; scr = S_FONT;
    }
    int fnt_prev_sel = 0;
    void osk_open(int target, const std::string & init, Scr ret, bool hangul = false) { osk_target = target; osk_buf = init; osk_ret = ret; osk_r = 0; osk_c = 0; osk_upper = false; ime_comp.clear(); osk_hg = hangul && (target == 0 || target == 2 || target == 3); osk_shift = false; hc = hg::Composer(); hc.buf = init; hc.han = true; scr = S_OSK; }   /* t48b: hangul = 이름 칸의 한글 키보드 */
    void text_in(const std::string & s) {   /* 호스트가 물리 키보드 글자를 넘긴다(S_OSK 일 때만) */
        if (scr != S_OSK) return;
        ime_comp.clear();
        if (osk_hg) { hk_text(s); return; }   /* t48b: 한글 키보드 켜짐 - 물리 키(영문)는 두벌식으로, IME 가 확정한 글자는 그대로 */
        for (char ch : s) { if (osk_target == 1) { char l = (char)tolower((unsigned char)ch); if (!(isalnum((unsigned char)l) || strchr(".-/\\:|~_'() ", l))) continue; osk_buf += l; } else if ((unsigned char)ch >= 0x20) osk_buf += ch; }
        if (osk_buf.size() > 60) { size_t cut = 60; while (cut > 0 && ((unsigned char)osk_buf[cut] & 0xC0) == 0x80) cut--; osk_buf.resize(cut); }   /* t48a: 한글 3바이트 중간에서 자르지 않는다 */
    }
    void ime_edit(const char * s) { if (scr == S_OSK) ime_comp = s ? s : ""; }   /* t48a: SDL_TEXTEDITING = 조합 중 글자 */
    void osk_back() { while (!osk_buf.empty()) { unsigned char c0 = (unsigned char)osk_buf.back(); osk_buf.pop_back(); if ((c0 & 0xC0) != 0x80) break; } }
    void osk_done() {
        if (osk_hg) { hc.buf = osk_buf; hc.flush(); osk_buf = hc.buf; }   /* t48b: 조합 중 글자 확정 */
        if (osk_target == 0) { std::string n = ent::clean_name(osk_buf); if (!n.empty()) ed_name = ent::unique_name(n, ents_used(eg, en_orig)); sel = 0; }
        else if (osk_target == 3) { std::string t = osk_buf; while (!t.empty() && (unsigned char)t.back() <= 0x20) t.pop_back(); size_t b = 0; while (b < t.size() && (unsigned char)t[b] <= 0x20) b++; t = t.substr(b); if (!t.empty() && !nl_name.empty()) { for (auto & e : games[entg].ents) if (e.name == nl_name) { ent::Kv kv = e.kv; kv["next_label"] = t; std::string nm = e.name; bool ok = env.save && env.save(entg, nm, kv, std::string()); if (ok && env.reload) env.reload(entg); dirty = true; msg = ok ? phr_("메뉴 이름을 바꿨습니다.") : phr_("저장하지 못했습니다."); break; } } }
        else if (osk_target == 4) { std::string t = osk_buf; while (!t.empty() && (unsigned char)t.back() <= 0x20) t.pop_back(); size_t b = 0; while (b < t.size() && (unsigned char)t[b] <= 0x20) b++; t = t.substr(b); kv_set("dosargs", t); sel = 13; }   /* 2b: 실행 인자 한 줄 */
        else if (osk_target == 2) { std::string t = osk_buf; while (!t.empty() && (unsigned char)t.back() <= 0x20) t.pop_back(); size_t b = 0; while (b < t.size() && (unsigned char)t[b] <= 0x20) b++; t = t.substr(b); std::string t2; for (char ch : t) if ((unsigned char)ch >= 0x20) t2 += ch; if (!t2.empty() && entg >= 0 && entg < (int)games.size()) { pend.t = A_SETTITLE; pend.game = entg; pend.entry = t2; dirty = true; } }
        else if (osk_target == 1 && stepi >= 0 && stepi < (int)ks.size()) { ks[stepi].val = osk_buf.empty() ? std::string("enter") : osk_buf; if (osk_buf.empty()) ks[stepi].type = false; sel = 2; }
        scr = osk_ret;
    }
    void begin_install(int g) {
        ent::Kv kv; resolved_into(g, kv); kv["install"] = "hdd_new"; if (!kv.count("hdd_mb")) kv["hdd_mb"] = "40"; kv.erase("disk_c");
        eg = g; entg = base_of(g); begin_new_from_kv(g, kv, phr_("설치")); install_start = true; hddsel = 0; scr = S_HDDASK;
    }
    void ask_install_done(int g, const std::string & entry) { eg = g; en_orig = entry; yn_open(S_MAIN, YN_INSTDONE, phr_("설치를 마쳤습니까?"), phr_("예 = 이 작품의 실행 방법을 「HDD 부팅」으로 바꿉니다."), phr_("아니오 = 그대로 두고 설치기를 다시 실행할 수 있습니다.")); }
    bool finish_install_start(Act & a) {
        std::string nm = ed_name; ed["label"] = nm; bool ok = env.save && env.save(eg, nm, ed, nm); if (ok && env.reload) env.reload(eg);
        install_start = false; if (!ok) { msg = phr_("저장하지 못했습니다."); scr = S_MAIN; return false; }
        a.t = A_START; a.game = eg; a.entry = nm; a.resume = false; scr = S_MAIN; return true;
    }
    Act sp_act;   /* K-342: 특별 설정을 묻는 동안 들고 있는 시작 요청 */
    void special_open(const Act & a, const std::string & note) {
        std::vector<std::string> w = wrap_words(note, 472); std::string l2; for (size_t i = 1; i < w.size(); i++) l2 += (i > 1 ? " " : "") + w[i];
        sp_act = a; yn_open(scr, YN_SPECIAL, T("이 게임은 특별 설정이 필요합니다"), w.empty() ? std::string() : w[0], l2); ynsel = 0; dirty = true; }
    Act yn_do() {
        Act a; int act = yn_act;
        if (act == YN_SPECIAL) { a = sp_act; scr = yn_ret; if (env.setkey && a.game >= 0) env.setkey(a.game, "special", ynsel == 0 ? "1" : "0"); if (env.special) env.special(a.game, NULL, true); return a; }
        if (act == YN_DISCARD) { leave_edit_to_ent(); msg.clear(); }
        else if (act == YN_KEYDISCARD) { kv_set("bootkeys", ent::join_steps(ks)); sel = 7; scr = S_EDIT; msg.clear(); }   /* K-060b #11 · K-135: 예 = 저장하고 닫힘 */
        else if (act == YN_TITLE) { a.t = A_SETTITLE; a.game = entg; a.entry.clear(); scr = S_ENT; msg = phr_("DB 제목으로 되돌렸습니다."); }
        else if (act == YN_DELETE || act == YN_RESET) {
            std::vector<int> v = vents(entg); if (yn_arg >= 0 && yn_arg < (int)v.size()) { const UiEnt & e = games[entg].ents[v[yn_arg]]; if (env.del) env.del(entg, e.name, act == YN_RESET); if (env.reload) env.reload(entg); dirty = true; }
            scr = S_ENT; sel = 0; msg = act == YN_RESET ? phr_("DB 기본값으로 되돌렸습니다.") : phr_("삭제(숨김)했습니다.");
        }
        else if (act == YN_INDIVRESET || act == YN_INDIVALL) {   /* #587 + K-384: 줄 비트 + user.ini의 지움 열쇠를 지우고 전역을 따른다 (베끼기 실패 작품은 건너뛰고 알림) */
            bool anyfail = false, anychanged = false;
            for (int gi = (act == YN_INDIVALL ? 0 : cur); gi < (act == YN_INDIVALL ? (int)games.size() : cur + 1); gi++) {
                if (gi < 0 || gi >= (int)games.size()) continue;
                const int rr = env.indiv_reset ? env.indiv_reset(gi) : 0;
                if (!rr) { anyfail = true; continue; }
                if (rr == 1) { anychanged = true; if (gi < (int)rent.size()) rent[gi] = -1; }   /* K-387: 옛 실행 방법 선택(rent)을 지워 목록 「실행」 칸이 새 기본값으로 바로 바뀐다 */
                if (gi < MAXG) { ov_set(gi, 0u); sync_t(gi); }
                if (rr == 1 && env.reload) env.reload(gi);   /* K-387: 바뀐 작품만 그 자리에서 다시 읽는다 (예전엔 cur 하나만 다시 읽었다) */
            }
            resnap_backups();   /* K-384: B로 나가도 되돌아가지 않게 백업을 초기화 뒤 값으로 다시 잡는다 */
            dirty = true; a.t = A_APPLY; scr = yn_ret;
            msg = anyfail ? phr_("user.ini를 백업하지 못해 일부를 초기화하지 못했습니다.") : phr_("개별 설정을 초기화했습니다.");
        }
        else if (act == YN_PREDEL) { if (yn_arg >= PRE_NB && yn_arg < PRE_NB + (int)presets.size()) { presets.erase(presets.begin() + (yn_arg - PRE_NB)); pre_i = clampi(pre_i, 0, pre_total() - 1); dirty = true; } scr = yn_ret; }   /* 빌드 6: 내 프리셋 삭제(지금 화면 값은 그대로) */
        else if (act == YN_TIDYHIDE) { a.t = A_TIDY; a.arg = 1; a.slot = yn_arg; scr = S_TIDY; tidy_lvl = 0; }   /* kx-clean: slot=1 이면 세이브도 _old 로 */
        else if (act == YN_TIDYMERGE) { a.t = A_TIDY; a.arg = 2; scr = S_TIDY; tidy_lvl = 0; }
        else if (act == YN_TIDYDEL) { a.t = A_TIDY; a.arg = 5; a.slot = yn_arg; scr = S_TIDY; tidy_lvl = 0; }   /* t798: 완전삭제 (slot 0 유지 · 1 백업 후 · 2 전부) */
        else if (act == YN_MAINMENU) { a.t = A_MAINMENU; scr = S_GAME; }   /* t52e (#131 ①) */
        else if (act == YN_ALLGAMES) { if (cur >= 0 && cur < MAXG) { g = effective(cur); dirty = true; save_now = true; a.t = A_APPLY; save_note = phr_("ag_done"); save_note_until = ts_ms + 2500; } scr = S_GAME; }   /* K-409: 묻지 않고 모든 게임의 기본값이 바뀌던 것 */
        else if (act == YN_RESTART) { a.t = A_RESTART; scr = S_GAME; }   /* K-041b: 확인창에서 「예」 = 게임 재시작(취소는 yn_ret=S_GAME 으로 복귀) */
        else if (act == YN_DELSLOT) { a.t = A_DELSLOT; a.game = cur; a.slot = yn_arg; scr = S_SAVE; }   /* t52e (#131 ②) */
        else if (act == YN_DFPUT) { std::string m = env.df_put && yn_arg >= 0 && yn_arg < (int)df_puts.size() && df_cur < (int)df_rows.size() ? env.df_put(cur, df_rows[(size_t)df_cur], df_puts[(size_t)yn_arg]) : std::string(); df_open(); df_msg = m; }   /* K-416 */
        else if (act == YN_DATADIR_FIRST) { scr = yn_ret; kha_datadir_pick(); }   /* K-171b 2단계: 예=다른 폴더(고르면 저장) · 아니오/×=기본 저장(k_yn에서 first_no) */
        else if (act == YN_DATADIR_RETRY) { scr = yn_ret; kha_datadir_pick(); }   /* K-171b 2단계: 예=다시 고르기 · 아니오/×=이번만 기본(이미 세션 지정) */
        else if (act == YN_DISKRESET) { a.t = A_EXTRA; a.arg = 6; a.game = cur; scr = S_EXTRA; }   /* t52e (#131 ②) */
        else if (act == YN_TEST) { if (env.save_test) env.save_test(eg, ed_name, ed); a.t = A_TEST; a.game = eg; a.entry = ed_name; a.arg = test_secs(); scr = S_EDIT; }
        else if (act == YN_INSTDONE) {
            int g = eg; std::string nm = en_orig; ent::Kv kv; for (auto & e : games[g].ents) if (e.name == nm) kv = e.kv;
            kv.erase("install"); kv.erase("hdd_mb"); kv["boot_drive"] = "C"; kv.erase("disk_a"); kv["made_by"] = "install";   /* K-391: 앱이 만든 설치 항목 표시 (초기화 뒤에도 이 하드로 켜지게) */ std::string n2 = ent::unique_name(phr_("HDD 부팅"), ents_used(g)); kv["label"] = n2;   /* K-001: 작품 부팅 드라이브 boot_drive */
            if (env.save && env.save(g, n2, kv, n2)) { if (env.reload) env.reload(g); dirty = true; } scr = S_MAIN;
        }
        return a;
    }
    Act key2(UKey k) {
        Act a; if (k == UK_NONE) return a;
        switch (scr) {
        case S_SORT: k_sort(k, a); break;
        case S_ENT: k_ent(k, a); break;
        case S_ENTMENU: k_entmenu(k, a); break;
        case S_TPL: k_tpl(k, a); break;
        case S_EDIT: k_edit(k, a); break;
        case S_FILE: k_file(k, a); break;
        case S_KEYSEQ: k_keyseq(k, a); break;
        case S_STEP: k_step(k, a); break;
        case S_SWAPED: k_swaped(k, a); break;
        case S_EXEPICK: k_exepick(k, a); break;
        case S_FONT: k_font(k, a); break;
        case S_PAD: k_pad(k, a); break;   /* t48e (#646): 패드 버튼 */
        case S_TOUCH: k_touch(k, a); break;   /* t859-K: 터치 키 배치 */
        case S_MPLAY: k_mplay(k, a); break;   /* K-088: MIDI 플레이어 */
        case S_PADKEY: k_padkey(k, a); break;
        case S_HOT: k_hot(k, a); break;
        case S_EXT: k_ext(k, a); break;
        case S_KBPICK: k_kbpick(k, a); break;
        case S_SET: k_set(k, a); break;
        case S_GKB: k_gkb(k, a); break;
        case S_SHARE: k_share(k, a); break;
        case S_SHIMP: k_shimp(k, a); break;
        case S_SHPREV: k_shprev(k, a); break;
        case S_SHIM: k_shim(k, a); break;
        case S_OSK: k_osk(k, a); break;
        case S_NAME: k_name(k, a); break;
        case S_YN: k_yn(k, a); break;
        case S_LANG: k_lang(k, a); break;
        case S_STEM: k_stem(k, a); break;
        case S_TIDY: k_tidy(k, a); break;
        case S_CHEAT: k_cheat(k, a); break;
        case S_HDDASK: k_hddask(k, a); break;
        default: break;
        }
        return a;
    }
    /* ---- 입력 */
    struct Preset { std::string name; Settings st; };   /* 빌드 6: 화면 프리셋 = 비율·필터·주사선·마스크·RGB 번짐·빛 번짐·곡면 한 묶음 */
    std::vector<Preset> presets; int pre_i = 0;   /* pre_i: 프리셋 줄에서 마지막으로 고른 칸 */
    enum { PRE_NB = 5, PRE_MAX = 12 };   /* 기본 제공 3 · 내 프리셋 최대 12 · 맨 끝에 「지금 값을 저장」 칸 */
    static Settings pre_builtin(int i) { Settings s; if (i == 1) { s.scan = 3; s.mask = 3; s.bleed = 2; s.glow = 2; s.curve = 2; } else if (i == 2) { s.scan = 6; s.mask = 6; s.bleed = 4; s.glow = 4; s.curve = 4; } else if (i == 3) { s.phos = 2 | (2 << 4) | (1 << 6) | (3 << 8); } else if (i == 4) { s.shader = 3; s.scan = 3; s.mask = 3; s.bleed = 0; s.glow = 0; s.curve = 0; } return s; }   /* t852: preset 4 = geom 풍(주사선 3·마스크 3·번짐 0·빛번짐 0·곡면 0·필터 더 선명) */   /* t662: preset 3 = OLED vivid (beam 2, persistence 18 ms [#S1: 옛 90 ms], breathing 2, glow 1) */
    static bool pre_same(const Settings & a, const Settings & b) { return a.ratio == b.ratio && ((a.shader == 2 || a.shader == 3) ? a.shader : 0) == ((b.shader == 2 || b.shader == 3) ? b.shader : 0) && a.curve == b.curve && a.bleed == b.bleed && a.glow == b.glow && a.scan == b.scan && a.mask == b.mask && a.phos == b.phos; }
    static void pre_copy(Settings & d, const Settings & p) { if (p.ratio != d.ratio) d.ratio = p.ratio < 0 ? 0 : p.ratio > 2 ? 2 : p.ratio; d.shader = (p.shader == 2 || p.shader == 3) ? p.shader : 0; d.curve = p.curve; d.bleed = p.bleed; d.glow = p.glow; d.scan = p.scan; d.mask = p.mask; d.phos = Settings::phos_norm(p.phos); }   /* #S1 */
    int pre_total() const { return PRE_NB + (int)presets.size() + 1; }
    Settings pre_get(int i) const { if (i >= PRE_NB) return presets[(size_t)(i - PRE_NB)].st; Settings p = pre_builtin(i); p.ratio = const_cast<Ui *>(this)->eff().ratio; return p; }   /* K-409: 붙박이 프리셋은 화면비를 안 바꾼다(기본이 16:10 이 된 뒤 한 번 넘기면 4:3 이 되던 것). 만든 프리셋은 담아 둔 화면비 그대로 */
    int pre_match() { const Settings e = eff(); for (int i = 0; i < PRE_NB + (int)presets.size(); i++) if (pre_same(e, pre_get(i))) return i; return -1; }
    int pre_pos() { const int nb = PRE_NB + (int)presets.size(); if (pre_i >= 0 && pre_i <= nb) { if (pre_i >= nb) return pre_i; if (pre_same(eff(), pre_get(pre_i))) return pre_i; } return pre_match(); }   /* 지금 줄이 가리키는 칸(-1 = 직접 조정) */
    std::string pre_name(int i) const { if (i < PRE_NB) { static const char * const KN[5] = { "preset_b0", "preset_b1", "preset_b2", "preset_b3", "preset_b4" }; return std::string(phr_(KN[i])); } if (i < PRE_NB + (int)presets.size()) return presets[(size_t)(i - PRE_NB)].name; return std::string(phr_("preset_new")); }
    void pre_add(const Settings & s) { if ((int)presets.size() >= PRE_MAX) return; std::string nm; for (int n = 1; n < 100; n++) { nm = std::string(phr_("preset_user")) + " " + std::to_string(n); bool dup = false; for (size_t q = 0; q < presets.size(); q++) if (presets[q].name == nm) dup = true; if (!dup) break; } Preset p; p.name = nm; pre_copy(p.st, s); presets.push_back(p); pre_i = PRE_NB + (int)presets.size() - 1; dirty = true; }
    std::vector<DfRow> df_rows; std::string df_msg; int df_nchg = 0; bool df_multi = false, df_unk = false, df_sub = false; std::vector<DfPut> df_puts; int df_cur = 0; void df_open(); std::vector<std::string> df_text(std::vector<uint32_t> * col) const; void d_dfiles(Canvas & c); void d_dfput(Canvas & c); static const char * df_warn(const DfRow & x, const DfPut & p); void k_dfiles(UKey k, Act & a);   /* K-415 */
    int sv_dfi() const { return !in_game && game() && env.df_can && env.df_can(cur) ? sv_base() : -1; }   /* the row 「디스크 안 파일」, after the slots */
    int sv_rows() const { return sv_base() + (sv_dfi() >= 0 ? 1 : 0); }
    int sv_base() const { int n = 5; const UiGame * gm = game(); if (!(in_game && save_mode) && gm) for (int i = 5; i < 10; i++) if (gm->slot[i].used) n = i + 1; return n; }   /* K-412 */
    int nitems() const {
        switch (scr) { case S_MAIN: return mbase() + main_nrc(); case S_START: return 4; case S_SWAP: return 2; case S_SWAPI: return (game() ? (int)game()->fds.size() : 1); case S_ABOUT: return 1; case S_PICK: return (int)vis.size() + (tab == TAB_TOOL ? 0 : 2); case S_ADD: return 10; case S_SCREEN: return bgfx_pg ? bgx::NFX + 2 : phos_pg ? 4 : (int)rowids(S_SCREEN).size(); case S_CONF: return bgfx_pg ? bgx::NFX + 2 : (int)rowids(S_CONF).size(); case S_SAVE: return sv_rows(); case S_DFILES: return df_sub ? (int)df_puts.size() : (int)df_rows.size() + 1; case S_SET: return (int)hub_items().size() + (scope == 1 ? 1 : 0); case S_SHIM: return 5; case S_GKB: return 5; case S_EXTRA: return extra_sub ? 2 : 6; case S_DIAG: return 5; case S_LINES: return ln_name.empty() ? 1 : (int)ln_name.size(); case S_GAME: return 12 + (stage_next_label.empty() ? 0 : 1);   /* K-134: 0..10 + 게임 재시작(11) */ case S_KEYS: return 9; case S_HELP: return 1; case S_MPLAY: return mp_n + mp_nd + 16; default: return 1; }
    }
    /* K-420: screens where a tap on another row only selects it (they also have buttons that act on the selected row, or a tap would load at once) */
    bool tap2() const { return (scr == S_DFILES && !df_sub) || (scr == S_SAVE && !(in_game && save_mode) && !ov::g_pause_full) || scr == S_SWAPED || scr == S_KEYSEQ || scr == S_ENT || (scr == S_CHEAT && ch_lvl == 3); }
    /* buttons of the help line that change or delete at once: asked twice when tapped */
    bool hb_ask(char k) const { if (k == 's') return scr == S_KEYSEQ || scr == S_SWAPED || scr == S_FILE; if (k != 'd') return false;
        return !(scr == S_PICK || scr == S_SAVE || scr == S_ENT || scr == S_DFILES || scr == S_KEYSEQ || scr == S_SWAPED || scr == S_FILE || scr == S_EDIT || scr == S_FONT || scr == S_OSK || scr == S_MPLAY); }
    std::string pb_keys;   /* lower screen: help text whose key actions become buttons under the big rows (one drawing) */
    int & curSel() { if (scr == S_MAIN) return mainsel; if (scr == S_PICK) return pick; if (scr == S_SAVE) return slotsel; if (scr == S_START) return startsel; if (scr == S_SWAP) return swapdrv; if (scr == S_SWAPI) return swapsel; return sel; }
    int mach_tab(int m) const { if (mach == m || !mach) return tab == TAB_TOOL ? gtab : tab; return machtab[m] >= 0 ? machtab[m] : (int)TAB_ALL; }   /* K-404: 설정에 적는 기종별 탭 */
    int gtab = TAB_ALL;   /* K-182: 도구 화면에 들어가기 전의 게임 탭 */
    void go(Scr s, int selv = 0) { if (s == S_MAIN && cur >= 0 && cur < (int)games.size() && games[cur].istool) { const int lp = last_played(); if (lp >= 0 && lp < (int)games.size()) cur = lp; } if (s == S_MAIN && tab == TAB_TOOL) { tab = gtab; cur_to_game(); rebuild_vis(cur); } scr = s; sel = selv; phos_pg = false; bgfx_pg = false; scr_fx_pg = false; scr_osd_pg = false; fnow_cur = -2; if (s == S_EXTRA) extra_sub = 0; }   /* build 5b-3: font-now cache reset / work menu back to its main list */
    void enter_conf_cfg() { cb_g = g; cb_cur = cur; cb_has_t = false; if (cur >= 0 && cur < MAXG) { cb_has_t = has_t[cur]; cb_t = t[cur]; } cb_scope = scope; cb_ovm = (cur >= 0 && cur < MAXG) ? ovm[cur] : 0u; cb_fkr = font_kr; cb_fjp = font_jp; cb_has = true; }
    static void conf_fields(Settings & d, const Settings & s) { d.bgm = s.bgm; d.se = s.se; d.vo = s.vo; d.vol_fm = s.vol_fm; d.vol_ssg = s.vol_ssg; d.vol_ssgv = s.vol_ssgv; d.vol_rhy = s.vol_rhy; d.vol_adp = s.vol_adp; d.vol_p86 = s.vol_p86; d.vol_cd = s.vol_cd; d.vol_midi = s.vol_midi; d.midi_synth = s.midi_synth; d.midi_reverb = s.midi_reverb; d.midi_chorus = s.midi_chorus;   /* K-009 · K-066 · K-109 */ d.fmresp = s.fmresp;   /* M15c (ch_seen 제외: 새로 걸리면 유지) */ d.device = s.device; d.bmult = s.bmult; d.bmode = s.bmode; d.bsound = s.bsound; d.dsnd = s.dsnd; d.dvol = s.dvol; d.pwrseq = s.pwrseq; d.hddhum = s.hddhum; d.hvol = s.hvol; d.cpuspd = s.cpuspd; d.boot = s.boot; d.bosd = s.bosd; d.ovbtn = s.ovbtn; }   /* 패드 버튼(pad)은 하위 화면 [S_PAD] 몫이라 복원하지 않는다 */
    bool conf_restore() { if (!cb_has) return false; cb_has = false; conf_fields(g, cb_g); if (cb_cur >= 0 && cb_cur < MAXG) { if (cb_has_t) { has_t[cb_cur] = true; conf_fields(t[cb_cur], cb_t); } else has_t[cb_cur] = false; } if (cb_cur >= 0 && cb_cur < MAXG) { ov_set(cb_cur, cb_ovm); sync_t(cb_cur); } scope = cb_scope; font_kr = cb_fkr; font_jp = cb_fjp; return true; }
    void resnap_backups() {   /* K-384: 초기화를 되돌리기 백업(cb_*·backup·bk_*)에 다시 잡는다 — B로 나가도 초기화 전 값으로 안 되돌아간다 */
        if (cb_has) { cb_g = g; cb_scope = scope; cb_fkr = font_kr; cb_fjp = font_jp; if (cb_cur >= 0 && cb_cur < MAXG) { cb_has_t = has_t[cb_cur]; cb_t = t[cb_cur]; cb_ovm = ovm[cb_cur]; } }
        if (backup_has) { backup = eff(); bk_cur = cur; bk_ovm = (cur >= 0 && cur < MAXG) ? ovm[cur] : 0u; bk_wmult = wmult; bk_winw = winw; bk_winh = winh; }
    }
    void enter_screen_cfg() { pre_i = 0; phos_pg = false; bgfx_pg = false; scr_fx_pg = false; scr_osd_pg = false; bk_cur = cur; bk_ovm = (cur >= 0 && cur < MAXG) ? ovm[cur] : 0u; backup = eff(); backup_has = true; bk_wmult = wmult; bk_winw = winw; bk_winh = winh; }
    static int clampi(int v, int a, int b) { return v < a ? a : v > b ? b : v; }

    void k_quit(UKey k, Act & a);
    void k_main(UKey k, Act & a);
    void k_pick(UKey k, Act & a);
    void k_start(UKey k, Act & a);
    void k_extra(UKey k, Act & a);
    void k_about(UKey k, Act & a);
    void k_lang(UKey k, Act & a);
    void k_sort(UKey k, Act & a);
    void k_swap(UKey k, Act & a);
    void k_swapi(UKey k, Act & a);
    void k_add(UKey k, Act & a);
    void k_pad(UKey k, Act & a);
    void k_padkey(UKey k, Act & a);
    void k_font(UKey k, Act & a);
    void k_osk(UKey k, Act & a);
    Act k_screen_conf(UKey k, Act & a);
    void k_save(UKey k, Act & a);
    void k_game(UKey k, Act & a);
    void k_keys(UKey k, Act & a);
    void k_help(UKey k, Act & a);
    void k_ent(UKey k, Act & a);
    void k_entmenu(UKey k, Act & a);
    void k_tpl(UKey k, Act & a);
    void k_edit(UKey k, Act & a);
    void k_file(UKey k, Act & a);
    void k_keyseq(UKey k, Act & a);
    void k_step(UKey k, Act & a);
    void k_swaped(UKey k, Act & a);
    void k_name(UKey k, Act & a);
    void k_yn(UKey k, Act & a);
    void k_hddask(UKey k, Act & a);
    Act key(UKey k);
};
#include "ui/screen_table.h"   /* S8a: draw/key dispatch and the home-flow screens */

static void (*g_cfg_cb)(bool ok, const char * path) = NULL;   /* #646: set by the app; told about every save (log + on-screen line on failure) */
/* K-350: 지금 목록에 없는 작품의 칸(바로 연 작품 등)은 저장 때 그대로 남긴다 — settings.ini 에 있던 해당 구역을 글자 그대로 옮긴다 (전역·last·fav·order·play·preset 칸과 지금 목록의 작품은 메모리 값이 이긴다). */
static std::string settings_keep_blocks(const Ui & u, const std::string & path) {
    FILE * f = fopen(path.c_str(), "rb"); if (!f) return std::string();
    std::string out; char ln[4096]; bool keep = false;
    while (fgets(ln, sizeof ln, f)) {
        std::string s = ln; while (!s.empty() && (s.back() == '\n' || s.back() == '\r')) s.pop_back();
        if (!s.empty() && s[0] == '[' && s.size() >= 2 && s.back() == ']') {
            std::string id = s.substr(1, s.size() - 2);
            keep = !(id == "global" || id == "last" || id == "fav" || id == "order" || id == "play" || id.compare(0, 7, "preset.") == 0);
            if (keep) for (auto & g : u.games) if (g.id == id) { keep = false; break; }
            if (keep) { out += s; out += '\n'; }
            continue;
        }
        if (keep) { out += s; out += '\n'; }
    }
    fclose(f); return out;
}
static void settings_write(const Ui & u, FILE * f, const std::string & keep_blocks) {
    fprintf(f, "; " KH_FULLNAME " 설정 -- [global] 전역, [작품id] 작품별 덮어쓰기(작품별 > 전역)\n[global]\n"); ini_put(f, u.g); fprintf(f, "all_global=%d\n", u.all_global ? 1 : 0);
    fprintf(f, "lastgame=%d\nwmult=%d\nwinw=%d\nwinh=%d\ngamefolder=%s\nui_lang=%d\n", u.cur, u.wmult, u.winw, u.winh, is_app_games(u.gamefolder) ? "games" : u.gamefolder.c_str(), u.lang);   /* K-001: settings [global] ui_lang (작품 game_lang 과 구분) */
    fprintf(f, "lastgame_id=%s\nlastentry=%s\nsort=%s\nsortfav=%d\ntab=%s\ntab98=%s\ntab88=%s\ntabdos=%s\nfont_kr=%s\nfont_jp=%s\nmenufont=%s\n", (u.cur >= 0 && u.cur < (int)u.games.size()) ? u.games[u.cur].id.c_str() : "", u.sel_entry.c_str(), Ui::sort_id(u.sortm), u.sortfav ? 1 : 0, Ui::tab_id(u.tab == Ui::TAB_TOOL ? u.gtab : u.tab), Ui::tab_id(u.mach_tab(1)), Ui::tab_id(u.mach_tab(2)), Ui::tab_id(u.mach_tab(3)), u.font_kr.c_str(), u.font_jp.c_str(), u.font_ui.c_str());
    if (u.font_first_jp) fprintf(f, "font_first=jp\n");   /* 4890 */
    fprintf(f, "menufont_v=3\n"); if (u.mfont_chosen) fprintf(f, "menufont_chosen=1\n");   /* t859: 메뉴 글꼴 기본 galmuri14b 이주 표시 */
    for (auto & kv : u.gpad) if (!kv.second.empty()) fprintf(f, "%s=%s\n", kv.first.c_str(), kv.second.c_str());   /* t48e (#646): 전역 패드 버튼 btn_* (표준 버튼 이름) */
    fprintf(f, "[last]\n"); for (size_t i = 0; i < u.games.size(); i++) if (u.games[i].last_run > 0) fprintf(f, "%s=%lld\n", u.games[i].id.c_str(), u.games[i].last_run);
    fprintf(f, "[fav]\n"); for (size_t i = 0; i < u.games.size(); i++) if (u.games[i].fav) fprintf(f, "%s=1\n", u.games[i].id.c_str());
    fprintf(f, "[order]\n"); for (size_t i = 0; i < u.games.size(); i++) if (u.games[i].order_n > 0) fprintf(f, "%s=%d\n", u.games[i].id.c_str(), u.games[i].order_n);
    fprintf(f, "[play]\n"); for (size_t i = 0; i < u.games.size(); i++) if (u.games[i].play_s > 0) fprintf(f, "%s=%d\n", u.games[i].id.c_str(), u.games[i].play_s);
    for (size_t i = 0; i < u.games.size() && i < (size_t)Ui::MAXG; i++) if (u.ovm[i]) { fprintf(f, "[%s]\nindiv=1\nfx=1\n", u.games[i].id.c_str()); ini_put_masked(f, u.t[i], u.ovm[i]); }   /* #587: 바꾼 줄만 */
    if (!keep_blocks.empty()) { fwrite(keep_blocks.data(), 1, keep_blocks.size(), f); if (keep_blocks.back() != '\n') fputc('\n', f); }   /* K-350: 목록에 없는 작품 칸 보존 */
    for (size_t i = 0; i < u.presets.size(); i++) { const Settings & p = u.presets[i].st; fprintf(f, "[preset.%s]\nfx=1\nratio=%d\nshader=%d\ncurve=%d\nbleed=%d\nglow=%d\nscan=%d\nmask=%d\nphos=%d\n", u.presets[i].name.c_str(), p.ratio, ((p.shader == 2 || p.shader == 3) ? p.shader : 0), p.curve, p.bleed, p.glow, p.scan, p.mask, p.phos); }   /* 빌드 6: 내 프리셋 */
}
/* #646: write to <path>.tmp and rename over the real file (atomic where the file system allows); a read-only or foreign-owned old copy
   is removed and replaced; last resort writes in place. A failure is reported through g_cfg_cb, never swallowed. */
static std::string g_cfg_unread;   /* K-409: settings.ini is there but could not be read: this run does not write it (the defaults would replace the user's settings) */
static void settings_save(const Ui & u, const std::string & path) {
    if (!g_cfg_unread.empty() && g_cfg_unread == path) { if (g_cfg_cb) g_cfg_cb(false, path.c_str()); return; }
    const std::string keep_blocks = settings_keep_blocks(u, path);   /* K-350: 덮어쓰기 전에 먼저 읽는다 (폴백의 자리 쓰기에서도 산다) */
    const std::string tmp = path + ".tmp"; bool ok = false;
    FILE * f = fopen(tmp.c_str(), "wb"); if (!f) { plat::remove_file(tmp); f = fopen(tmp.c_str(), "wb"); }
    const int why = f ? 0 : errno;
    if (f) {
        settings_write(u, f, keep_blocks); ok = fflush(f) == 0 && ferror(f) == 0; if (fclose(f) != 0) ok = false;   /* K-400: 다 못 썼으면(디스크 꽉 참) 앞 설정에 손대지 않는다 */
        if (ok) {
            ok = plat::replace_file(tmp, path);   /* K-400: 지우고 옮기는 사이 꺼져 설정이 사라지지 않게 한 번에 덮는다 */
#if !defined(_WIN32)
            if (!ok) {   /* #646: 주인이 다른 옛 파일. 먼저 지우지 않고 비켜 두었다가, 새 것이 놓인 뒤에 치운다 */
                const std::string aside = path + ".aside"; plat::remove_file(aside);
                if (rename(path.c_str(), aside.c_str()) == 0) { ok = rename(tmp.c_str(), path.c_str()) == 0; if (ok) plat::remove_file(aside); else rename(aside.c_str(), path.c_str()); }
            }
#endif
        }
        if (!ok) plat::remove_file(tmp);
    } else if (why != ENOSPC) {   /* 폴더에 새 파일을 못 만들 때만 제자리에 쓴다 */
        FILE * g = fopen(path.c_str(), "wb");
        if (g) { settings_write(u, g, keep_blocks); ok = fflush(g) == 0 && ferror(g) == 0; if (fclose(g) != 0) ok = false; }
    }
    if (g_cfg_cb) g_cfg_cb(ok, path.c_str());
}
static void settings_load(Ui & u, const std::string & path) {
    FILE * f = fopen(path.c_str(), "rb");
#if !defined(_WIN32)
    if (!f && rename((path + ".aside").c_str(), path.c_str()) == 0) f = fopen(path.c_str(), "rb");   /* K-402: 비켜 둔 사이에 꺼졌으면 되찾는다 (settings_save) */
#endif
    for (int i = 0; !f && i < 5 && !plat::absent(path); i++) { SDL_Delay(100); f = fopen(path.c_str(), "rb"); }   /* K-409: held for a moment by another program */
    g_cfg_unread = (!f && !plat::absent(path)) ? path : std::string();
    if (!f) { u.g.ratio = Settings::factory_ratio();   /* K-369: 새로 까신 분만 16:10 시작 (파일이 있는 분은 줄 유무와 무관하게 기존대로) */ u.fit_tab_to_cur(); u.rebuild_vis(u.cur); return; }   /* t39ui2: 설정 파일이 없어도 목록을 만든다 */
    std::vector<unsigned long long> seen((size_t)Ui::MAXG, 0ull); std::vector<char> indiv((size_t)Ui::MAXG, 0), fullold((size_t)Ui::MAXG, 0); for (int i0 = 0; i0 < (int)Ui::MAXG; i0++) u.ov_set(i0, 0u); u.presets.clear();   /* #587 · 빌드 6 */
    char ln[2048]; Settings * pre_p = NULL; Settings * cur = NULL; bool in_play = false; int in_sec = 0; std::string last_id; bool has_id = false;   /* in_sec: 1 last · 2 fav · 3 order */
    while (fgets(ln, sizeof ln, f)) {
        std::string s = ln; while (!s.empty() && (s.back() == '\n' || s.back() == '\r' || s.back() == ' ')) s.pop_back();
        if (s.empty() || s[0] == ';' || s[0] == '#') continue;
        if (s[0] == '[') {
            std::string id = s.substr(1, s.size() - 2); if (cur) fx_finish(*cur); cur = NULL; in_play = (id == "play"); in_sec = id == "last" ? 1 : id == "fav" ? 2 : id == "order" ? 3 : 0; if (in_sec) continue;
            pre_p = NULL; if (id.compare(0, 7, "preset.") == 0) { std::string pn = id.substr(7); bool dup = pn.empty(); for (size_t q = 0; q < u.presets.size(); q++) if (u.presets[q].name == pn) dup = true; if (!dup && (int)u.presets.size() < Ui::PRE_MAX) { Ui::Preset np; np.name = pn; u.presets.push_back(np); pre_p = &u.presets.back().st; } continue; }   /* 빌드 6: [preset.이름] - 빈 이름·중복·13번째부터는 버린다 */
            if (id == "global") cur = &u.g; else for (size_t i = 0; i < u.games.size() && i < (size_t)Ui::MAXG; i++) if (u.games[i].id == id) { u.has_t[i] = true; u.t[i] = u.g; cur = &u.t[i]; }
            if (cur) fx_begin(*cur);   /* t48c: 구역마다 「옛 형식으로 가정」 → fx=1 줄을 만나면 새 형식 */
            continue;
        }
        if (in_sec) { size_t e2 = s.find('='); if (e2 != std::string::npos) { std::string id = s.substr(0, e2); long long v = atoll(s.c_str() + e2 + 1); for (size_t i = 0; i < u.games.size(); i++) if (u.games[i].id == id) { if (in_sec == 1) u.games[i].last_run = v; else if (in_sec == 2) u.games[i].fav = v != 0; else u.games[i].order_n = (int)v; } } continue; }
        if (in_play) { size_t e2 = s.find('='); if (e2 != std::string::npos) { std::string id = s.substr(0, e2); for (size_t i = 0; i < u.games.size(); i++) if (u.games[i].id == id) u.games[i].play_s = atoi(s.c_str() + e2 + 1); } continue; }
        if (pre_p) { size_t ep = s.find('='); if (ep != std::string::npos) ini_set(*pre_p, s.substr(0, ep), atoi(s.c_str() + ep + 1)); continue; }   /* 빌드 6 */
        if (cur && cur != &u.g && s.compare(0, 14, "follow_global=") == 0) { size_t ix = (size_t)(cur - u.t); if (ix < (size_t)Ui::MAXG) fullold[ix] = atoi(s.c_str() + 14) == 0; continue; }   /* #587: 옛 파일 - follow_global=0 이면 구역 값 전부 개별 값, 1 이면 없음 */
        if (cur && cur != &u.g && s.compare(0, 6, "indiv=") == 0) { size_t ix = (size_t)(cur - u.t); if (ix < (size_t)Ui::MAXG) indiv[ix] = 1; continue; }   /* t147d: 없으면 따름(기본) - 옛 통째 복사 구역도 값은 보관만 */
        if (cur == &u.g && s.compare(0, 11, "all_global=") == 0) { u.all_global = atoi(s.c_str() + 11) != 0; continue; }
        if (cur == &u.g && s.compare(0, 6, "wmult=") == 0) { u.wmult = atoi(s.c_str() + 6); continue; }
        if (cur == &u.g && s.compare(0, 5, "winw=") == 0) { u.winw = atoi(s.c_str() + 5); continue; }
        if (cur == &u.g && s.compare(0, 5, "winh=") == 0) { u.winh = atoi(s.c_str() + 5); continue; }
        if (cur == &u.g && s.compare(0, 11, "gamefolder=") == 0) { u.gamefolder = s.substr(11); if (u.gamefolder == "games" && !g_app_games.empty()) u.gamefolder = g_app_games; continue; }
        if (cur == &u.g && s.compare(0, 12, "lastgame_id=") == 0) { last_id = s.substr(12); has_id = true; for (size_t i = 0; i < u.games.size(); i++) if (u.games[i].id == last_id) { u.cur = (int)i; u.pick = (int)i; } continue; }
        if (cur == &u.g && s.compare(0, 10, "lastentry=") == 0) { u.sel_entry = s.substr(10); continue; }
        if (cur == &u.g && s.compare(0, 5, "sort=") == 0) { u.sortm = Ui::sort_from(s.substr(5)); continue; }
        if (cur == &u.g && s.compare(0, 8, "sortfav=") == 0) { u.sortfav = atoi(s.c_str() + 8) != 0; continue; }
        if (cur == &u.g && s.compare(0, 6, "tab98=") == 0) { u.machtab[1] = Ui::tab_from(s.substr(6)); continue; }   /* K-404 */
        if (cur == &u.g && s.compare(0, 6, "tab88=") == 0) { u.machtab[2] = Ui::tab_from(s.substr(6)); continue; }
        if (cur == &u.g && s.compare(0, 7, "tabdos=") == 0) { u.machtab[3] = Ui::tab_from(s.substr(7)); continue; }   /* K-409 */
        if (cur == &u.g && s.compare(0, 4, "tab=") == 0) { u.tab = Ui::tab_from(s.substr(4)); continue; }
        if (cur == &u.g && s.compare(0, 8, "ui_lang=") == 0) { int lv = atoi(s.c_str() + 8); u.lang = (lv >= 0 && lv <= 2) ? lv : 0; u.lang_seen = true; continue; }   /* t52g (#133) (K-001: ui_lang) */
        if (cur == &u.g && s.compare(0, 5, "lang=") == 0) { int lv = atoi(s.c_str() + 5); u.lang = (lv >= 0 && lv <= 2) ? lv : 0; u.lang_seen = true; continue; }   /* K-001: 옛 이름 호환 읽기 */
        if (cur == &u.g && s.compare(0, 11, "font_first=") == 0) { u.font_first_jp = s.substr(11) == "jp"; continue; }   /* 4890 */
        if (cur == &u.g && s.compare(0, 8, "font_kr=") == 0) { u.font_kr = s.substr(8); continue; }
        if (cur == &u.g && s.compare(0, 8, "font_jp=") == 0) { u.font_jp = s.substr(8); continue; }
        if (cur == &u.g && s.compare(0, 8, "font_ui=") == 0) { continue; }   /* t855: 옛 키(갈무리14 기본) 무시 - 새 기본 M갈무리12 */
        if (cur == &u.g && s.compare(0, 9, "menufont=") == 0) { u.font_ui = s.substr(9); continue; }
        if (cur == &u.g && s.compare(0, 11, "menufont_v=") == 0) { u.mfont_ver = atoi(s.c_str() + 11); continue; }   /* t859 */
        if (cur == &u.g && s.compare(0, 16, "menufont_chosen=") == 0) { u.mfont_chosen = atoi(s.c_str() + 16) != 0; continue; }   /* 12-01: 사용자가 직접 고른 메뉴 글꼴 표시 - 이주 제외 */
        if (cur == &u.g && s.compare(0, 4, "btn_") == 0) { size_t e3 = s.find('='); if (e3 != std::string::npos && e3 > 4) { std::string kk = s.substr(0, e3); for (auto & ch : kk) ch = (char)tolower((unsigned char)ch); u.gpad[kk] = s.substr(e3 + 1); } continue; }   /* t48e (#646) */
        if (s.compare(0, 9, "lastgame=") == 0) { if (has_id) continue; int v = atoi(s.c_str() + 9); if (v >= 0 && v < (int)u.games.size()) { u.cur = v; u.pick = v; } continue; }
        size_t e = s.find('='); if (e == std::string::npos || !cur) continue;
        { std::string kk = s.substr(0, e);   /* K-007: midi_sf 문자열 값(작품구역 fbit 50) · K-066b: midi_synth 문자열 값(mt32|cm32l|gm, K-083). K-173: midi_extdev 문자열 값(작품구역 fbit 55) */
          if (kk == "midi_sf" || kk == "midi_synth" || kk == "midi_extdev") { ini_set_str(*cur, kk, s.substr(e + 1)); if (cur != &u.g) { size_t ix = (size_t)(cur - u.t); if (ix < (size_t)Ui::MAXG) seen[ix] |= Ui::fbit_of(kk); } continue; } }
        ini_set(*cur, s.substr(0, e), atoi(s.c_str() + e + 1));
        if (cur != &u.g) { size_t ix = (size_t)(cur - u.t); if (ix < (size_t)Ui::MAXG) seen[ix] |= Ui::fbit_of(s.substr(0, e)); }
    }
    if (ferror(f)) g_cfg_unread = path;   /* K-412: read only in part: do not write it back this run */
    fclose(f);
    for (int i1 = 0; i1 < (int)Ui::MAXG; i1++) if (u.has_t[i1]) { if (seen[i1] & (1u << 8)) seen[i1] |= (1u << 29);   /* t831: 옛 개별 se 는 vo 도 함께(t[i1].vo 는 ini_set 이 se 에서 복사해 둠) */
        unsigned long long m = indiv[i1] ? seen[i1] : fullold[i1] ? (Ui::fbits_all() | (1ull << 29)) : 0ull; u.ov_set(i1, m); }   /* #587: 읽을 때 해석 - 다음 저장 때 새 모양 */
    if (u.mfont_ver < 3 && (u.font_ui == "mg12" || u.font_ui == "galmuri14b") && !u.mfont_chosen) u.font_ui = "builtin"; u.mfont_ver = 3;   /* t859: 옛 기본(mg12) 1회 이주 - 저장 때 menufont_v=2 가 붙는다 */
    if (u.all_global) { for (int i1 = 0; i1 < (int)Ui::MAXG; i1++) u.ov_set(i1, 0u); u.all_global = false; }   /* 옛 「전역 일괄 적용」 = 모든 작품의 개별 값 없음 */
    u.cur_to_game(); u.fit_tab_to_cur(); u.rebuild_vis(u.cur);   /* t39: 탭·정렬을 적용한 목록 만들기 */   if (cur) fx_finish(*cur);   u.menu_font_apply();
}

} /* namespace ui */
