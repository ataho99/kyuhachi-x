#pragma once
/* kh_ui_types.h -- S7: kh_ui.h 앞쪽 자료형(Act·SlotInfo·Env·UiGame·Scr 등)을 코드 그대로 옮김. struct Ui 는 kh_ui.h 에 남는다(S8 에서 화면별 분할). */
#include <stdlib.h>
#include <algorithm>
#include <map>
#include <string>
#include <vector>
#include <functional>
#include "ui/kh_draw.h"
#include "settings/kh_ent.h"
#include "settings/kh_settings.h"
#include "settings/kh_info.h"
#include "input/kh_ukey.h"

namespace ui {
using namespace ov;

enum ActT { A_NONE, A_START, A_LOAD, A_SAVE, A_RESUME, A_MAINMENU, A_QUIT, A_SENDKEY, A_DISKSWAP, A_APPLY, A_DELSLOT, A_EXTRA, A_ADD, A_WINMULT, A_FULLSCR, A_SHOT, A_TEST, A_SETLANG, A_KBD, A_KBBTN, A_KBSH, A_SETTITLE, A_NEXTSTAGE, A_STEMPICK, A_TIDY, A_LINEGAIN, A_RESTART };   /* K-041b: 인게임 「게임 재시작」 (맨 끝 추가 · 기존 값 재배치 없음) */ /* kx-clean: A_TIDY(arg 0 목록 다시 읽기 1 빼기(slot=1 이면 세이브도 _old 로) 2 합치기(game=남길 id 줄, slot=없앨 줄; tidy_rows 번호) 3 되살리기 4 다시 찾기 6 전체 목록 갱신 7 이 게임 갱신) */   /* #L6: A_STEMPICK(game=작품 index, arg=후보 번호 0~2 → game.ini boot_gid 로 저장) */   /* t44a (#494): A_SETLANG(game=작품 index, arg 0 자동 1 한글판 2 원판 일본어) */   /* r017: A_ADD(arg 0 파일 1 폴더 2 게임폴더 지정 3 다시 검색 4 해제) · A_WINMULT(arg=배율, 0=사용자 지정) */   /* K-187: A_ADD(arg 5 목록 갱신) */
struct Act { ActT t = A_NONE; int game = -1, slot = 0, arg = 0; bool resume = false; std::string entry; };   /* t39: entry = 실행할 항목 이름(빈칸 = 폴더 기본, 「-」 = 항목 없이) */

inline void apply_ov(Settings & s, const std::map<std::string, std::string> & m) {   /* 작품 프로필(DB·game.ini [override]) 값을 전역 위에 얹는다 */
    bool fxm = m.count("fx") != 0 || m.count("glow") != 0;   /* t48c: 새 형식 표지가 있으면 값 그대로, 없으면 옛 형식(shader=1 crt · scan/mask/bleed 옛 범위)으로 읽어 변환 */
    { std::map<std::string, std::string>::const_iterator it = m.find("shader"); if (it != m.end()) { int sv = atoi(it->second.c_str());
        if (fxm) s.shader = (sv == 2) ? 2 : 0;
        else if (sv == 1) { s.shader = 0; if (s.scan <= 0 && s.mask <= 0 && s.bleed <= 0 && s.glow <= 0) { s.scan = 5; s.mask = 3; } if (s.curve <= 0 && !m.count("curve")) s.curve = 4; }
        else { s.shader = (sv == 2) ? 2 : 0; } } }   /* t147c (답526-④): 옛 shader= 만으로 효과 5개를 0 으로 지우지 않는다 */
    auto cl = [](int v, int a, int b) { return v < a ? a : v > b ? b : v; };
    for (auto & kv : m) {
        int v = atoi(kv.second.c_str()); const std::string & k = kv.first;
        if (k == "ratio") s.ratio = cl(v, 0, 2); else if (k == "shader") { /* t48c: 위의 앞부분에서 처리 */ } else if (k == "curve") s.curve = cl(v, 0, 10); else if (k == "bleed") { s.bleed = cl(v, 0, 10); if (!fxm) s.glow = s.bleed; } else if (k == "glow") s.glow = cl(v, 0, 10);
        else if (k == "scan") s.scan = fxm ? cl(v, 0, 10) : cl(v, 1, 10); else if (k == "mask") s.mask = fxm ? cl(v, 0, 10) : fx_mask_leg(cl(v, 0, 3)); else if (k == "bgm") s.bgm = cl(v, 0, 8);
        else if (k == "se") { s.se = cl(v, 0, 8); s.vo = s.se; } else if (k == "vo") s.vo = cl(v, 0, 8); else if (k == "pad") s.pad = cl(v, 0, 3); else if (k == "boost") { static const int x[5] = { 2, 3, 4, 6, 8 }; int b = 1; for (int i = 0; i < 5; i++) if (x[i] == v) b = i; s.bmult = b; }
        else if (k == "boostmode") s.bmode = cl(v, 0, 2); else if (k == "bosd") s.bosd = cl(v, 0, 1); else if (k == "bsound") s.bsound = cl(v, 0, 2); else if (k == "dsnd") s.dsnd = cl(v, 0, 2); else if (k == "dvol") s.dvol = cl(v, 0, 8); else if (k == "pwrseq") s.pwrseq = cl(v, 0, 2); else if (k == "hddhum") s.hddhum = cl(v, 0, 2); else if (k == "hvol") s.hvol = cl(v, 0, 8); else if (k == "kbbtn") s.kbbtn = cl(v, 0, 1); else if (k == "ovbtn") s.ovbtn = cl(v, 0, 1); else if (k == "padbtn") s.padbtn = cl(v, 0, 2); else if (k == "kbshader") s.kbshader = cl(v, 0, 1); else if (k == "fpsdisp") s.fpsd = cl(v, 0, 1); else if (k == "midi_synth") s.midi_synth = midi_synth_parse(kv.second); else if (k == "midi_extdev") s.midi_extdev = midi_extdev_norm(kv.second); else if (k == "phos") s.phos = Settings::phos_norm(v);   /* #S1 · K-066 · K-066b: gamedb [override] midi_synth=mt32|cm32l|gm 문자열 (K-083: 0..2) */
    }
}
struct SlotInfo { bool used = false; std::string stamp, play; int bytes = 0; std::vector<uint32_t> th; int tw_ = 0, th_ = 0; std::string da, db; /* t799: 저장 당시 A·B 디스크(화면 표시 문자열) */ };
/* ---- t39: 목록(탭·정렬) · 실행 방법 편집용 자료형 */
struct FileItem { std::string name; bool dir = false; long long size = 0; };
struct UiEnt {   /* 작품의 실행 방법 한 가지 */
    std::string name, label, tag, lang;   /* tag: DB · game.ini · 내 것 · 수정됨 · 변형 */
    bool hidden = false, pseudo = false; int vgi = -1;   /* pseudo = 항목 정의 없음(자동 판정 한 가지) · vgi = 변형 폴더의 작품 index(-1 이면 이 폴더) */
    ent::Kv kv; int warn = -1;   /* warn: -1 미계산 · 0 정상 · 1 경고/오류 */ std::string warn_msg;
};
struct UiFont { std::string name, group, path, why; bool ok = false; };   /* 글꼴 폴더의 bmp 한 개 */
struct ValRow { std::string key, val, src, cov; };   /* t48a (#614 ③): 적용값 표 한 줄 = 키·최종값·출처·덮인 값 */
struct KbCell { std::string label, name; int x4 = 0, w4 = 0, row = 0, rows = 1; };   /* build 5a-2c: one key of the PC-98 layout */
struct DfRow { std::string path, disk, img, when; uint32_t size = 0; bool changed = false, known = false, gone = false, older = false; };   /* K-415: one file inside a disk. gone = not on the disk, only among those taken out: can be put in (K-421). known = the original disk was there to compare with */
struct DfPut { std::string file, label, when; uint32_t size = 0; int kind = 0; bool same = false; int n = 1; std::vector<std::pair<std::string, std::string>> set; };   /* n = files taken out at that time; set = all of them (file, path on the disk) for kind 3 = put them all back at once. What can be put in: 0 a file taken out before · 1 the disk before the last put · 2 the disk before the first put */
struct Env {   /* 호스트(또는 하니스)가 채우는 입출력 */
    std::function<std::vector<KbCell>()> kbcells;   /* all keys of the layout, in picker names */
    std::function<std::string(int, const std::string &)> sha_of;    /* (game, image name or path) -> sha1 hex, empty when unknown */
    std::function<std::string(int, const std::string &)> find_sha;  /* (game, sha1 prefix) -> image name in the game folder or a full path */
    std::function<std::string()> clip_get;                          /* build 5b-2: share code, clipboard and .khx files */
    std::function<void(const std::string &)> clip_set;
    std::function<bool(int, const std::string &, const std::string &)> khx_write;
    std::function<std::vector<std::string>(int)> khx_list;
    std::function<std::string(int, const std::string &)> khx_read;
    char sep = '/';
    std::function<std::vector<FileItem>(const std::string &)> list_dir;
    std::function<bool(std::string &)> fontmk_pick;   /* t865: 내 글꼴 파일 고르기(ANSI 경로) */
    std::function<bool(std::string &, std::string &)> fontmk_dirs;   /* t865: (게임 글꼴 폴더, 메뉴 글꼴 폴더) */
    std::function<std::string(const std::string &)> acp_u8;   /* t866: ANSI → UTF-8 */
    std::function<void()> fontmk_rescan;   /* t865: 글꼴 목록 다시 읽기 */
    std::function<std::vector<std::string>()> roots;
    std::function<bool(int, const std::string &)> has_img;
    std::function<bool(int, const std::string &, const ent::Kv &, const std::string &)> save;   /* (작품, 항목, 값, 기본 지정할 항목 이름 또는 빈칸) */
    std::function<bool(int, const std::string &, bool)> del;   /* (작품, 항목, 되돌리기만) */
    std::function<bool(int)> df_can; std::function<void(int, std::vector<DfRow> &)> df_list; std::function<std::string(int, const std::vector<DfRow> &, const std::vector<int> &)> df_get; std::function<void(int, const DfRow &, std::vector<DfPut> &)> df_vers; std::function<std::string(int, const DfRow &, const DfPut &)> df_put;   /* K-415: the files inside the disks */
    std::function<bool(int, const std::string &, const std::string &)> setkey;   /* user.ini [game] key=val */
    std::function<bool(int, int, std::string &)> hdd_make;   /* (작품, MB, 만든 파일 이름) */
    std::function<bool(int, const std::string &, const ent::Kv &)> save_test;   /* 임시 user.ini 에 시험용으로 */
    std::function<const uint32_t * (int, int, int, int &, int &)> cover;   /* K-409: 게임 폴더 옆의 표지. (게임, 칸 폭, 칸 높이) -> 칸에 맞게 줄인 그림. 없으면 NULL */
    std::function<bool(int, ent::Kv &)> resolved; std::function<bool(int)> font_bold;   /* 지금 실제 배치(자동 판정 포함) */
    std::function<void(int)> reload;   /* 저장 뒤 항목 다시 읽기 */
    std::function<std::string(const std::string &)> font_group;   /* 글꼴 이름 → 묶음 */
    std::function<bool(int, std::vector<ValRow> &)> values;   /* t48a (#614 ③): 작품의 적용값 표 */
    std::function<void(int, std::map<std::string, std::string> &)> pad_get;   /* t48e (#646): 작품 user.ini [pad] 의 btn_* */
    std::function<bool(int, const std::string &, const std::string &)> pad_set;   /* (작품, btn_ 키, 값; 빈 값 = 지움) */
    std::function<int(int)> indiv_reset;   /* K-384: 작품 user.ini 「지움」 열쇠 초기화 (1=됨 0=실패) */
    std::function<void(int, std::map<std::string, std::string> &)> touch_get;   /* t859-K: 작품 user.ini [touch] 의 btn_touch_* */
    std::function<bool(int, const std::string &, const std::string &)> touch_set;   /* (작품, btn_touch_ 키, 값; 빈 값 = 지움) */
    std::function<int(int, int &, bool &)> pad_cap; std::function<int(int, int &, std::string &)> pad_find; std::function<bool()> pad6; std::function<std::string(int)> pad_def88; std::function<std::string(int, int)> pad_def;   /* K-405 */    /* hotkey combo capture: 0 begin - 1 poll (0 wait 1 got 2 ended) - 2 end - 3 reload the input-layer table */
    std::function<void(int)> raw_ctl;   /* extra-buttons tab: 1 = start watching raw input, 0 = stop */
    std::function<std::string(int)> raw_line;   /* i >= 0: i-th newest raw input line; -1: "EXIT" when the tab should close */
    std::function<int()> padkind;   /* 0 그 밖 1 Xbox 2 PlayStation 3 Retroid(닌텐도 배치) */
    std::function<int(int, std::vector<FileItem> &)> dos_list;   /* K-409: 도스 게임의 실행 파일 목록(배치 → exe → 설치 · 설정, 뒤 갈래는 dir=true). 값 1 = 정해져 있어 안 물어도 됨, 0 = 물어야 함, -1 = 도스 게임 아님 */
    std::function<bool(int, const std::string &, const std::string &, std::vector<FileItem> &)> exelist;   /* 2b: (작품, 디스크 이름·경로, 이미지 안 폴더, 목록 = 하위 폴더 + 실행 파일) */
    std::function<std::string(int, const std::string &)> diag;   /* 정리안 §7: 진단 (op 0 진동 시험 · 2 컨트롤러 정보 · 3 전체 로그, 사용자 응답) → 본문 */ std::function<std::string(const std::string &)> diag_save;   /* 진단 로그 파일 저장 → 경로(실패 = 빈 문자열) */
    std::function<int(int, std::string *, bool)> special;   /* K-342: 특별 설정 (작품, 설명 받을 곳, 잊기) → -1 없음 0 안 씀 1 씀 2 안 고름 */
    std::function<std::string()> diag_logpath;   /* v076zz14: 지금 쓰는 로그 파일 경로(진단 화면 한 줄 표시용, 실패 = 빈 문자열) */
    std::function<std::vector<std::string>()> padkeys; std::function<int(int, int, long long, std::string &)> cheat;   /* kx-cheat: (op, idx, value, io) -> result; see app/kh_cheat.h */   /* 고를 수 있는 키 이름(저장용, 소문자) */
};
struct UiGame {
    std::string id, title, boot_note; std::string disk[2];
    std::string company, year, genre, patch, devices, disknote;   /* gamedb 항목(인포메이션) */
    std::string machine;   /* K-362: 작품 기종 (pc88 이면 인포메이션 칸에 「기종 PC-88」) */
    std::string savekeys, loadkeys;   /* K-366: known.ini/userdisk_keys 의 저장·불러오기 키 이름 (인포 표시용, 비면 없음) */
    std::string title_jp, intro[3];   /* v0.6.8: library_meta 에서 (일본어 제목 · 소개 최대 3줄, 화면엔 2줄) */
    int play_s = 0; bool has_demo = false;   /* 플레이 시간(초) · 오프닝(데모) 디스크 유무 */
    std::vector<std::string> fds; std::string cur_fd[2];   /* 디스크 교체 목록(표시 이름) · 지금 A/B 에 들어 있는 것 */ std::map<std::string, std::string> ov; std::string src;
    std::vector<uint32_t> thmb; int tw_ = 0, th_ = 0;  /* 마지막 저장 THMB (0x00RRGGBB) */
    SlotInfo slot[10]; /* K-413: 5 = before.g98s, the place left by the last load, 6 = before2.g98s, an earlier one · K-412: 7~9 = slot04~06, where 0.8.2 could save by moving the cursor below the list. Shown for loading only, when there is something */ int lastslot = -1;   /* 1b: 5칸 = 0 자동 · 1 퀵 · 2~4 일반 1~3 */
    /* r017: 판정·출처·실행 불가 */
    char grade = '-'; std::string judge, metasrc, block, jshort, dosnote; bool autoreg = false; bool nosrc = false; bool gone_hide = false;   /* nosrc: 원본이 없어 실행 대신 목록 정리로 보낸다 (#144-2) */
    std::string title_db, title_user;   /* t49a (#809): DB·game.ini 제목 / 사용자 지정 표시 제목(user.ini [game] title_user=, 비면 없음) */
    std::string lang_exp;   /* t44a (#494): 사용자 지정 언어(user.ini [game] game_lang=) - ko/jp, 비면 자동 (K-001) */
    std::string more;   /* r019: 함께 있는 이미지(같은 작품의 다른 이미지) 목록 */
    std::string orig, dbhit;   /* r018: 원판 제목(변형 판정) · DB 일치한 작품 이름 */
    std::string stemc;   /* #L6: 이름 줄기 점수 후보(game.ini stem_cand= 그대로: 「gid~이름~일치수 | …」, 비면 없음) - 자동으로 못 정한 작품에서 사람이 고른다 */
    std::string nkgid, bootst, bootconf;   /* #L5: gamedb_nk G id(제목 키+디스크 수가 하나로 정해질 때만) · 기동 상태(OK/SYS/HDI/NOSYS/FAIL/UNK/NA) · 신뢰(자동/눈). 비면 미확인 */
    std::string patch_by;   /* K-346: 패치 만든 이(추가 DB patch_by) */
    std::string nk_ko_title, nk_ko_desc;   /* K-023: gamedb_nk G행 한글 제목·소개(앱 언어 한국어일 때만 표시, 없으면 기존대로) */
    /* t39 */
    std::string lang, short_t, dir, imgdir, variant_of, fgroup, gfont, defent;   /* lang ko|jp|빈값(미분류) · short= · 폴더 · 이미지 폴더 · 변형이면 기반 id · 글꼴 묶음(전용=custom) · 전용 글꼴 이름 · 기본 항목 */
    int base = -1; bool fav = false, need_install = false; long long last_run = 0; int order_n = 0;   /* base = 변형이면 기반 작품 index */
    bool istool = false;   /* K-049: tools\ 도구 (게임 목록과 별도 탭) */
    std::string title_ko, title_en, title_fb, short_ko, plang;   /* v076zu 4102-47: 앱 언어별 제목 · 한글 줄임말 원본 · 패치 언어(빈칸=원판) */
    std::vector<UiEnt> ents;
};

enum Scr { S_MAIN, S_PICK, S_SCREEN, S_CONF, S_SAVE, S_EXTRA, S_QUIT, S_GAME, S_KEYS, S_HELP, S_START, S_SWAP, S_SWAPI, S_ABOUT, S_ADD, S_SORT, S_ENT, S_ENTMENU, S_TPL, S_EDIT, S_FILE, S_KEYSEQ, S_STEP, S_SWAPED, S_FONT, S_OSK, S_NAME, S_YN, S_HDDASK, S_LANG, S_PAD, S_PADKEY, S_EXEPICK, S_HOT, S_EXT, S_KBPICK, S_SET, S_GKB, S_SHARE, S_SHIMP, S_SHPREV, S_SHIM, S_STEM, S_TIDY, S_CHEAT, S_DIAG, S_LINES, S_TOUCH, S_MPLAY, S_DFILES /* K-415 */ };   /* t859-K: S_TOUCH 맨 끝 추가(기존 값 재배치 없음) */   /* K-088: S_MPLAY 맨 끝 추가(기존 값 재배치 없음) */
/* kx-clean: 「목록 정리」 한 줄 (host 가 games\<id> 를 훑어 채운다). st: 0 정상 · 1 원본 없음 · 2 중복 의심 */
struct TidyRow { std::string id, title, src; int st = 0; bool hidden = false, saves = false; };

}   /* namespace ui */
