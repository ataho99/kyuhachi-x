#pragma once
/* kh_datadir.h -- K-171b 1단계: 사용자 데이터 폴더(root) 경로 결정(한 곳).
 * K-171b 2단계: 세션 한정 root·android.ini 저장·시작 묻기 결정·표시 root·게임 폴더 따라가기.
 * root = 안드만. 기본 KHA_BASE. 지정값 = <앱 폴더>\android.ini 의 datadir=.
 * 윈도 = exe 폴더 그대로(동작·파일 위치 불변). PC 시험 = 환경변수 KH_DATADIR 로 root 흉내.
 * PC 진단 = KH_TEST_ANDROID=1 로 안드 분기 강제(배포 금지, 시험 로그용).
 * 안드 판단 밖의 부분(복사·병합·검증)은 플랫폼 중립으로, 이 헤더는
 * <string>·<vector>·<cstdio>·<cstdlib>만 쓴다(SDL/plat/gApp 의존 없음 — midi 번역 단위 포함 가능).
 * K-165 교훈: 이 헤더를 바꾸면 midi 번역 단위가 새로 빌드됐는지 로그로 확인한다.
 * NOTE: 한글 문자열 리터럴 금지(prebuild check2).
 */
#include <string>
#include <vector>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace khd {

/* user root 아래 한 칸: 두 플랫폼·시험 루트 표기 모두 이어 붙인다. */
inline char sepu(const std::string & root) { return (root.find('\\') != std::string::npos) ? '\\' : '/'; }
inline std::string ujoin(const std::string & a, const std::string & b) {
    if (a.empty()) return b;
    if (b.empty()) return a;
    char ac = a[a.size() - 1];
    if (ac == '\\' || ac == '/') return a + b;
    std::string o = a;
    o += sepu(a);
    o += b;
    return o;
}

/* PC 시험용 root (없으면 빈칸). 배포 빌드에서는 설정하지 않는다. */
inline std::string test_root() {
    const char * e = std::getenv("KH_DATADIR");
    return (e && *e) ? std::string(e) : std::string();
}
inline bool is_android() {
#ifdef __ANDROID__
    return true;
#else
    return false;
#endif
}
/* 기본 root (KHA_BASE 와 같은 값. 선언은 android_ext.h 의 KHA_BASE). */
inline const char * default_root() { return "/storage/emulated/0/Kyuhachi"; }

#ifdef __ANDROID__
extern "C" const char * SDL_AndroidGetInternalStoragePath(void);
#endif

/* <앱 폴더>\android.ini (kha_cfgpath 와 같은 파일) 의 key= 한 줄. 없으면 빈칸. */
inline std::string read_ini_value(const std::string & appdir, const char * key) {
    const size_t kl = std::strlen(key) + 1;   /* "key=" 길이 */
    std::string pre = std::string(key) + "=";
    std::vector<std::string> bases;
    bases.push_back(appdir);
#ifdef __ANDROID__
    const char * ip = SDL_AndroidGetInternalStoragePath();
    if (ip && *ip) bases.push_back(std::string(ip));
#endif
    static const char * tails[2] = { "\\android.ini", "/android.ini" };
    for (size_t bi = 0; bi < bases.size(); bi++) {
        for (int ti = 0; ti < 2; ti++) {
            std::string p = bases[bi] + tails[ti];
            FILE * f = std::fopen(p.c_str(), "r");
            if (!f) continue;
            char ln[1024];
            std::string v;
            while (std::fgets(ln, sizeof ln, f)) {
                std::string s = ln;
                while (!s.empty() && (s.back() == '\n' || s.back() == '\r')) s.pop_back();
                if (s.compare(0, kl, pre) == 0) { v = s.substr(kl); break; }
            }
            std::fclose(f);
            while (!v.empty() && (v.back() == '/' || v.back() == '\\' || v.back() == ' ')) v.pop_back();
            size_t hb = 0;
            while (hb < v.size() && v[hb] == ' ') hb++;
            if (hb) v = v.substr(hb);
            if (!v.empty()) return v;
        }
    }
    return std::string();
}
/* datadir= 한 줄. 없으면 빈칸. */
inline std::string read_datadir_ini(const std::string & appdir) {
    return read_ini_value(appdir, "datadir");
}

/* K-171b 2단계: 세션 한정 root(권한 거부·이번만 기본). ini에 쓰지 않는다. */
inline std::string & cache_app() { static std::string s; return s; }
inline std::string & cache_root() { static std::string s; return s; }
inline bool & cache_set() { static bool b = false; return b; }
/* 2단계(재지정) 때 무효화한다. 1단계에서는 root 가 바뀌지 않는다. */
inline void reset() { cache_set() = false; cache_app().clear(); cache_root().clear(); }
inline std::string & session_root() { static std::string s; return s; }
inline void set_session_root(const std::string & v) { session_root() = v; reset(); }
inline bool test_android() {   /* K-171b 2단계: PC 진단에서 안드 분기 강제(KH_TEST_ANDROID=1). 배포 금지. */
    const char * e = std::getenv("KH_TEST_ANDROID");
    return e && *e && *e != '0';
}
inline bool test_perm_denied() {   /* K-171b 2단계 PC 진단: KH_TEST_PERM=0 = 권한 거부 흉내 */
    const char * e = std::getenv("KH_TEST_PERM");
    return e && e[0] == '0';
}
inline std::string test_sub(const char * name) {   /* K-171b 2단계 PC 진단: 환경값(ASCII 하위폴더·경로) */
    const char * e = name ? std::getenv(name) : 0;
    return (e && *e) ? std::string(e) : std::string();
}
inline bool is_abs_path(const std::string & p) {
    return !p.empty() && ((p.size() > 1 && p[1] == ':') || p[0] == '/' || p[0] == '\\');
}
inline std::string join_appdir(const std::string & appdir, const std::string & sub) {
    return is_abs_path(sub) ? sub : (appdir + "\\" + sub);
}
inline bool android_branch() { return is_android() || test_android(); }
/* 사용자 폴더 층이 동작하는지 (안드·PC 진단, 또는 PC 시험 KH_DATADIR). */
inline bool user_active() { return android_branch() || !test_root().empty(); }
/* K-171b-fix: 사용자 폴더에 쓸 수 있는지. 권한 거부면 false(읽기 폴백과 별개).
 * 메뉴·lib_init 이 매 시작 갱신한다. 기본 true(윈도 제품은 user_active() 가 false라 동일). */
inline bool & user_writable_flag() { static bool b = true; return b; }
inline void set_user_writable(bool v) { user_writable_flag() = v; }
inline bool user_writable() { return user_active() && user_writable_flag(); }
/* root 결정 (datadir= 있으면 그것, 없으면 KHA_BASE. 존재 검사는 호출부).
 * 우선순위: 시험 KH_DATADIR > 세션 한정 > (안드·진단만) ini·기본. 윈도 제품은 빈칸. */
inline std::string root_for(const std::string & appdir) {
    std::string t = test_root();
    if (!t.empty()) return t;
    if (!session_root().empty()) return session_root();
    if (!android_branch()) return std::string();
    if (cache_set() && cache_app() == appdir) return cache_root();
    std::string v = read_datadir_ini(appdir);
    if (v.empty()) v = default_root();
    cache_app() = appdir;
    cache_root() = v;
    cache_set() = true;
    return v;
}
/* datadir= 지정 여부(첫 실행 묻기용). 존재 검사는 하지 않는다. */
inline bool configured(const std::string & appdir) { return !read_datadir_ini(appdir).empty(); }
/* 표시용 현재 root(세션 > 지정 > 기본). 플랫폼을 가리지 않는다. */
inline std::string display_root(const std::string & appdir) {
    if (!session_root().empty()) return session_root();
    std::string v = read_datadir_ini(appdir);
    return v.empty() ? default_root() : v;
}
inline bool is_default(const std::string & appdir) {
    return session_root().empty() && read_datadir_ini(appdir).empty();
}
/* android.ini 에 key= 한 줄 저장(다른 줄 유지). v 가 비면 그 줄을 지운다(핀 해제용).
 * 없으면 kha_cfgpath와 같은 자리에 새로 쓴다. 0 = 성공, -1 = 실패. */
inline int save_ini_value(const std::string & appdir, const char * key, const std::string & v) {
    const size_t kl = std::strlen(key) + 1;
    std::string pre = std::string(key) + "=";
    std::string ip;
    static const char * tails[2] = { "\\android.ini", "/android.ini" };
    for (int ti = 0; ti < 2 && ip.empty(); ti++) {
        std::string p = appdir + tails[ti];
        FILE * f = std::fopen(p.c_str(), "r");
        if (f) { std::fclose(f); ip = p; }
    }
    if (ip.empty()) {
        if (v.empty()) return 0;   /* 지울 것도 새로 만들 것도 없음 */
        ip = appdir + "\\android.ini";
    }
    std::vector<std::string> keep;
    { FILE * f = std::fopen(ip.c_str(), "r");
      if (f) { char ln[1100];
        while (std::fgets(ln, sizeof ln, f)) {
          std::string s = ln;
          while (!s.empty() && (s.back() == '\n' || s.back() == '\r')) s.pop_back();
          if (s.compare(0, kl, pre) == 0) continue;
          keep.push_back(s);
        }
        std::fclose(f);
      } }
    { FILE * f = std::fopen(ip.c_str(), "w");
      if (!f) return -1;
      for (size_t i = 0; i < keep.size(); i++) std::fprintf(f, "%s\n", keep[i].c_str());
      if (!v.empty()) std::fprintf(f, "%s=%s\n", key, v.c_str());
      std::fclose(f); }
    reset();
    return 0;
}
/* android.ini 에 datadir= 한 줄 저장(다른 줄 유지). 없으면 kha_cfgpath와 같은 자리에 새로 쓴다.
 * 0 = 성공, -1 = 실패. 성공하면 root 캐시를 무효화한다. */
inline int save_datadir_ini(const std::string & appdir, const std::string & v) {
    return save_ini_value(appdir, "datadir", v);
}
/* 시작 묻기 결정(순수 함수). suppress = headless·uitest·gamefile. 존재 검사는 호출부가 plat 로 한다. */
enum StartAct { SA_NONE, SA_ASK_FIRST, SA_ASK_RETRY, SA_USE_CFG, SA_APP_FALLBACK };
inline StartAct decide_startup(bool cfg, bool cfg_exists, bool perm_ok, bool suppress_ui) {
    if (suppress_ui) return SA_NONE;
    if (!perm_ok) return SA_APP_FALLBACK;
    if (!cfg) return SA_ASK_FIRST;
    return cfg_exists ? SA_USE_CFG : SA_ASK_RETRY;
}
/* 재지정 뒤 게임 폴더 따라가기(기본 위치를 쓰던 사람만 새 root 를 따라감. 직접 지정은 유지).
 * true = 바꿨다. 1단계 kha_lib_init 과 같은 규칙(문자열만, 플랫폼 중립).
 * K-353: 권한이 없으면 폴더를 정하지 않는다(앱 속 빈 폴더로 굳어 버리는 것 방지).
 * 앱 속 기본 폴더(app_games)에 자동으로 정해져 있고 비어 있으면 자료 폴더 games 로 옮긴다. 직접 고른 폴더(그 밖)는 그대로. */
inline bool follow_gamefolder(std::string & gamefolder, const std::string & new_root, bool perm_ok = true, const std::string & app_games = std::string(), bool app_games_empty = true) {
    std::string rg = ujoin(new_root, "games");
    if (gamefolder.empty()) { if (perm_ok) { gamefolder = rg; return true; } return false; }
    std::string kb = std::string(default_root()) + "/games";
    if (gamefolder == kb && gamefolder != rg) { if (perm_ok) { gamefolder = rg; return true; } return false; }
    if (!app_games.empty() && gamefolder == app_games && app_games_empty && perm_ok && gamefolder != rg) { gamefolder = rg; return true; }
    return false;
}
/* K-353 자체 검사: 첫 실행 판정 다섯 경우 이상 (순수 함수만) */
inline int follow_selftest_counts(int * fails) {
    int pass = 0, total = 0; int bad = 0;
    auto ck = [&](bool ok) { total++; if (ok) pass++; else bad++; };
    { std::string g; ck(follow_gamefolder(g, "/data/root", true, "/app/games", true) && g == "/data/root/games"); }          /* 빈칸+권한 → 정해짐 */
    { std::string g; ck(!follow_gamefolder(g, "/data/root", false, "/app/games", true) && g.empty()); }                       /* 빈칸+권한없음 → 그대로 */
    { std::string g = "/storage/emulated/0/Kyuhachi/games"; ck(follow_gamefolder(g, "/data/root", true, "/app/games", true) && g == "/data/root/games"); }   /* 기본위치 → 따라감 */
    { std::string g = "/storage/emulated/0/Kyuhachi/games"; ck(!follow_gamefolder(g, "/data/root", false, "/app/games", true) && g == "/storage/emulated/0/Kyuhachi/games"); }   /* 기본위치+권한없음 → 그대로 */
    { std::string g = "/my/games"; ck(!follow_gamefolder(g, "/data/root", true, "/app/games", true) && g == "/my/games"); }   /* 직접 지정 → 그대로 */
    { std::string g = "/app/games"; ck(follow_gamefolder(g, "/data/root", true, "/app/games", true) && g == "/data/root/games"); }   /* 앱속 빈 폴더 → 옮김 */
    { std::string g = "/app/games"; ck(!follow_gamefolder(g, "/data/root", true, "/app/games", false) && g == "/app/games"); }   /* 앱속 차있는 폴더 → 그대로 */
    { std::string g = "/app/games"; ck(!follow_gamefolder(g, "/data/root", false, "/app/games", true) && g == "/app/games"); }   /* 권한 전에 갱신 → 그대로 */
    if (fails) *fails = bad;
    return pass;
}

/* K-368: 수동 갱신·다시검색 때 권한이 없으면 폴더 고르기 권한 화면을 먼저 띄운다 (순수 판정). */
inline bool perm_gate_needed(bool android_, bool perm_ok, bool manual) { return android_ && manual && !perm_ok; }
/* K-372: 권한을 받으면 앱 속 폴백(session_root==앱 폴더)을 비운다. display_root를 끼우면 session이 있을 때 늘 거짓이 되어 안 풀린다.
 * root_result는 세션을 빼고 본 루트(datadir= 또는 기본값)여야 한다 — root_for는 세션을 먼저 돌려줘 그걸로 판정하면 다시 늘 거짓이 된다.
 * 자료 폴더가 없어진 경우(datadir_missing)와 사용자가 앱 속 폴더를 고른 경우(root_result==appdir)는 건드리지 않는다. */
inline bool perm_session_clear(bool perm_ok, const std::string & session_root, const std::string & appdir, const std::string & root_result, bool datadir_missing) {
    return perm_ok && !datadir_missing && session_root == appdir && root_result != appdir;
}
/* K-370: 권한 게이트 결과 판정 (순수 함수). 수동일 때만 묻고, 받고 돌아오면 자료 폴더를 훑고, 취소하면 막는다 (앱 속 폴더로 정하지 않음). */
enum PermGateOut { PG_SCAN, PG_BLOCK };
inline PermGateOut perm_gate_outcome(bool android_, bool perm_before, bool perm_after, bool manual) {
    if (!manual || !android_ || perm_before || perm_after) return PG_SCAN;
    return PG_BLOCK;
}
inline int perm_gate_outcome_selftest(int * fails) {
    int pass = 0, bad = 0;
    auto ck = [&](bool ok) { if (ok) pass++; else bad++; };
    ck(perm_gate_outcome(true, false, true, true) == PG_SCAN);      /* 받고 돌아옴 → 훑는다 */
    ck(perm_gate_outcome(true, false, false, true) == PG_BLOCK);    /* 취소 → 막는다 */
    ck(perm_gate_outcome(true, true, true, true) == PG_SCAN);       /* 이미 있음 → 바로 훑는다 */
    ck(perm_gate_outcome(false, false, false, true) == PG_SCAN);    /* 윈도 → 게이트 없음 */
    ck(perm_gate_outcome(true, false, false, false) == PG_SCAN);    /* 자동 훑기 → 게이트 없음 */
    if (fails) *fails = bad;
    return pass;
}
inline int perm_selftest_counts(int * fails) {
    int pass = 0, bad = 0;
    auto ck = [&](bool ok) { if (ok) pass++; else bad++; };
    ck(perm_gate_needed(true, false, true));    /* 안드+권한없음+수동 → 게이트 */
    ck(!perm_gate_needed(true, true, true));    /* 안드+권한있음 → 통과 */
    ck(!perm_gate_needed(false, false, true));  /* 윈도 → 통과 */
    ck(!perm_gate_needed(true, false, false));  /* 시작 훑기(자동) → 게이트 안 함 */
    ck(!perm_gate_needed(false, true, false));  /* 전부 아님 → 통과 */
    if (fails) *fails = bad;
    return pass;
}

/* sub: games | saves | fonts | soundfonts | midi_roms | rhythm | disk-noises | music */
/* 앱(내장·기존) 쪽. 오늘과 같은 바이트(윈도 불변). */
inline std::string app_sub(const std::string & appdir, const std::string & sub) {
    if (sub == "rhythm" || sub == "disk-noises") return appdir + "\\res\\" + sub;
    if (sub == "fonts") return appdir + "\\res\\fonts";
    return appdir + "\\" + sub;
}
/* 사용자 쪽. 층이 꺼져 있으면(윈도 제품) 빈칸. */
inline std::string user_sub(const std::string & appdir, const std::string & sub) {
    if (!user_active()) return std::string();
    std::string r = root_for(appdir);
    if (r.empty()) return std::string();
    return ujoin(r, sub);
}
inline bool file_exists(const std::string & p) {
    FILE * f = std::fopen(p.c_str(), "rb");
    if (f) { std::fclose(f); return true; }
    return false;
}
/* 파일 단위 폴백: 사용자 폴더에 그 이름이 있으면 그것, 없으면 내장(앱). */
inline std::string pick(const std::string & appdir, const std::string & sub, const std::string & name) {
    std::string u = user_sub(appdir, sub);
    if (!u.empty()) {
        std::string up = ujoin(u, name);
        if (file_exists(up)) return up;
    }
    return app_sub(appdir, sub) + "\\" + name;
}
/* p 가 사용자 관리 상대경로면 user 절대경로, 아니면 빈칸. (E.list_dir 병합용.
 * 절대경로(C:\·/·\ 시작)는 합치지 않는다 — 호출부 기존 경로 그대로.) */
inline std::string map_user_path(const std::string & appdir, const std::string & p) {
    if (!user_active() || p.empty()) return std::string();
    if (p.size() > 1 && p[1] == ':') return std::string();
    if (p[0] == '/' || p[0] == '\\') return std::string();
    std::string q = p;
    for (size_t i = 0; i < q.size(); i++) if (q[i] == '\\') q[i] = '/';
    while (q.compare(0, 2, "./") == 0) q = q.substr(2);
    size_t sl = q.find('/');
    std::string head = (sl == std::string::npos) ? q : q.substr(0, sl);
    std::string rest = (sl == std::string::npos) ? std::string() : q.substr(sl + 1);
    static const char * subs[8] = {
        "games", "saves", "fonts", "soundfonts", "midi_roms", "rhythm", "disk-noises", "music"
    };
    bool hit = false;
    for (int i = 0; i < 8; i++) if (head == subs[i]) { hit = true; break; }
    if (!hit) return std::string();
    std::string r = user_sub(appdir, head);
    if (r.empty() || rest.empty()) return r;
    return ujoin(r, rest);
}

} /* namespace khd */
