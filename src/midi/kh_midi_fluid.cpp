/* kh_midi_fluid.cpp -- K-008b bodies: MPU-401 bytes into FluidSynth.
 *
 * Compiled only when KH_USE_FLUIDSYNTH is defined (see CMakeLists).
 * Default build never compiles this file, so OFF stays byte identical.
 *
 * All dispatch goes to real FluidSynth 2.6 calls; error paths return the
 * FluidSynth status constants, never invented values. Soundfont choice
 * follows K-006 verdict plus K-007 midi_sf pick; misses fall back to the
 * plain GM slot with the synth still open. The K-009 open signal travels as
 * the kh_mpu401_data() return count (positive = game used the MIDI path).
 */
#ifdef KH_USE_FLUIDSYNTH

#include "midi/kh_midi_fluid.h"
#include "app/kh_datadir.h"  /* K-171b: root\soundfonts 우선 (1단계 경로 층) */

#include <atomic>  /* K-244 */
#include <chrono>  /* K-244 */
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib> /* K-018i: getenv (KH_VOICE_LOG) */
#include <cstring>
#include <mutex> /* K-075: 오디오 콜백(MIXER_CallBack)과 메인 스레드(begin/end) 사이 신스 UAF 방지 */
#include <string>
#include <vector> /* K-013: rate 변경 재오픈 시 sf 재장전 목록 */
#ifndef _WIN32
#include <dirent.h> /* K-132 */
#endif

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>  /* K-011c: GetModuleFileNameA (exe 상대 soundfonts) */
/* K-018j: GetModuleFileNameW + ACP->UTF-8 (한글 경로 sf 로드).
 * FluidSynth의 파일 열기는 UTF-8을 와이드로 열어준다
 * (third_party/fluidsynth/src/utils/fluid_sys.c:262 fluid_fopen:
 *  MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS) + _wfopen).
 * 그런데 앱이 GetModuleFileNameA(ACP)로 뽑은 한글 경로(CP949 바이트)를
 * 그대로 넘기면 UTF-8 변환이 실패해 sfload가 무음이 된다(S: 우회 때만 소리).
 * 그래서 exe 경로는 W로 뽑아 UTF-8로, 외부 입력(sf_dir/sf_name)은
 * 그대로 1차 시도 후 ACP->UTF-8 변환 2차 시도로 넘긴다.
 * 기각안: (B) 메모리 로더(set_file_callbacks 커스텀 로더) — FluidSynth 기본
 * 로더 교체가 필요해 변경이 크고, 이미 UTF-8 경로가 지원되므로 불필요.
 * (C) GetShortPathName — 8.3 비활성화 볼륨에서 실패해 환경 의존. */
#endif

#include <fluidsynth.h>  /* K-011c: umbrella (FLUIDSYNTH_API 정의 포함) — 분할 3줄 대체 */

#if defined(__ANDROID__)
#include <android/log.h>  /* K-034: 안드 stderr는 null FILE*라 FORTIFY abort — 안드 로그로 */
#endif

#if defined(__ANDROID__)
#include <SDL_system.h>  /* K-013b: SDL_AndroidGetExternalStoragePath (외부 저장소) */
#endif

/* K-171b: root\soundfonts 후보 (전역 — gm_default_dir(익명 ns 안)에서 :: 로 부른다).
 * PC 시험(KH_DATADIR) → 시험 root. 안드 → datadir=, 없으면 KHA_BASE. 비어 있으면 "". */
static std::string gm_user_dir(void) {
    std::string user;
#ifdef _WIN32
    { std::string tu = khd::test_root();
      if (!tu.empty()) user = khd::ujoin(tu, "soundfonts"); }
#elif defined(__ANDROID__)
    { std::string appd;
      const char *ip = SDL_AndroidGetInternalStoragePath();
      if (ip && *ip) appd = ip;
      std::string r = khd::root_for(appd);
      if (!r.empty()) user = khd::ujoin(r, "soundfonts"); }
#endif
    return user;
}

static std::string first_soundfont(const char *dir);   /* K-132: 전역 정의(아래). 익명 ns 안 gm_default_dir에서 본다 */

namespace {

/* K-075: 신스 상태(g_set/g_synth/g_loaded/parse state) 뮤텍스. 오디오 콜백의
 * render_add와 메인 스레드의 begin/end/set_rate가 같은 신스를 동시에 만지지
 * 않게 모든 public 진입에서 잠근다(재귀: begin이 end를 부른다). */
static std::recursive_mutex g_mu;

fluid_settings_t *g_set = NULL;
fluid_synth_t *g_synth = NULL;
int g_sf_id = 0;
int g_vol_midi = 100; /* K-011b: K-009 vol_midi 입구 게인 0..100 (기본 100) */

/* K-013: synth rate = core mixer actual freq (mixer.freq). g_rate는
 * begin 인자 rate 또는 kh_fluid_set_rate(MIXER_Init 꼬리)가 밀어 넣은 값.
 * 0 = 미확정(FluidSynth 기본값으로 생성). 고정 숫자 리터럴 없음. */
unsigned g_rate = 0;
unsigned g_opened_rate = 0; /* 열린 신스가 생성된 rate (0 = 기본값) */
std::vector<std::string> g_loaded; /* sfload 성공 경로 (rate 변경 재오픈 시 재장전, 최대 8) */

/* K-018c: 신스 입구 계수 — feed()가 받은 전 바이트 수와 note-on(velocity>0) 발성 수. */
unsigned long g_midi_bytes = 0;
unsigned long g_midi_noteon = 0;

/* K-018i: synth gain — FluidSynth 기본 0.2 → 1.0.
 * 근거: K-018h3 실측 peak 529(-35.8dBFS)는 gain 0.2 때문.
 * 1.0은 +13.98dB(20*log10(1.0/0.2)) → peak ~2645 예상,
 * 풀스케일 32767까지 21.8dB 여유라 8연타 동시 발성도 클리핑 없음.
 * 새 설정 UI 없이 코드 상수 (vol_midi=100 기본과 곱합). */
static float g_gain = 1.0f;

/* K-109: MIDI 리버브/코러스 단계 저장값 (0 끔 1 약 2 기본 3 강, 기본 2 = 기존과 같은 소리).
 * FluidSynth 기본값(리버브 on roomsize 0.5 damp 0.2 width 0.8 level 0.7 ·
 * 코러스 on nr 3 level 0.6 speed 0.2 depth 4.25 type sine)을 기본 단계에 그대로 넣어
 * 기본에서는 열기 직후 상태와 비트 동일. 약/강은 level만 바꾼다. */
static int g_rev = 2, g_cho = 2;
static void kh_fluid_fx_apply_locked(void) {   /* g_mu 를 쥔 채로. synth_create·외부 setter 공용 */
    if (g_synth == NULL) return;
    static const double rlv[4] = { 0.0, 0.35, 0.7, 1.0 };
    if (g_rev == 0) fluid_synth_reverb_on(g_synth, -1, 0);
    else {
        fluid_synth_reverb_on(g_synth, -1, 1);
        fluid_synth_set_reverb_group_roomsize(g_synth, -1, 0.5);
        fluid_synth_set_reverb_group_damp(g_synth, -1, 0.2);
        fluid_synth_set_reverb_group_width(g_synth, -1, 0.8);
        fluid_synth_set_reverb_group_level(g_synth, -1, rlv[g_rev]);
    }
    static const double clv[4] = { 0.0, 0.3, 0.6, 1.2 };
    if (g_cho == 0) fluid_synth_chorus_on(g_synth, -1, 0);
    else {
        fluid_synth_chorus_on(g_synth, -1, 1);
        fluid_synth_set_chorus_group_nr(g_synth, -1, 3);
        fluid_synth_set_chorus_group_level(g_synth, -1, clv[g_cho]);
        fluid_synth_set_chorus_group_speed(g_synth, -1, 0.2);
        fluid_synth_set_chorus_group_depth(g_synth, -1, 4.25);
        fluid_synth_set_chorus_group_type(g_synth, -1, FLUID_CHORUS_MOD_SINE);
    }
}

/* K-018i: 렌더 블록별 활성 목소리 수 로그.
 * 기본(환경변수 KH_VOICE_LOG 미설정): voices 변화가 있을 때만 1줄
 * (노트온 전후 구간만 남고 정상 구간은 조용 — 폭주 방지).
 * KH_VOICE_LOG=1: 매 블록 1줄. KH_VOICE_LOG=0: 완전 끔. */
static unsigned long g_block = 0;
static int g_last_voices = -1;

int rate_valid(unsigned r) { return (r >= 8000 && r <= 192000) ? 1 : 0; }

#if defined(__ANDROID__)
/* K-034b: FluidSynth 기본 로그 핸들러를 안드 로그로 (안드 stderr는 null FILE*라 FORTIFY abort).
 * SC-55.sf2 로드 때 invalid sample loops 경고가 기본 핸들러(stderr)로 가면 죽을 수 있음. */
static void kh_fluid_log_android(int level, const char *message, void *data) {
    (void)data;
    int prio;
    if (level == FLUID_PANIC) { prio = ANDROID_LOG_FATAL; }
    else if (level == FLUID_ERR) { prio = ANDROID_LOG_ERROR; }
    else if (level == FLUID_WARN) { prio = ANDROID_LOG_WARN; }
    else if (level == FLUID_INFO) { prio = ANDROID_LOG_INFO; }
    else { prio = ANDROID_LOG_DEBUG; }
    __android_log_print(prio, "kh_fluid", "%s", message ? message : "");
}
#endif

/* g_set/g_synth를 rate로 (재)생성. rate 0이면 sample-rate 미지정(기본값). */
int synth_create(unsigned rate) {
    if (g_synth != NULL) {
        fluid_synth_system_reset(g_synth);
        delete_fluid_synth(g_synth);
        g_synth = NULL;
    }
    if (g_set != NULL) {
        delete_fluid_settings(g_set);
        g_set = NULL;
    }
#if defined(__ANDROID__)
    /* K-034b: 기본 stderr 로그를 안드 로그로 돌린다 (synth 생성 전 1회, 재호출 무해). */
    fluid_set_log_function(FLUID_PANIC, kh_fluid_log_android, NULL);
    fluid_set_log_function(FLUID_ERR, kh_fluid_log_android, NULL);
    fluid_set_log_function(FLUID_WARN, kh_fluid_log_android, NULL);
    fluid_set_log_function(FLUID_INFO, kh_fluid_log_android, NULL);
    fluid_set_log_function(FLUID_DBG, kh_fluid_log_android, NULL);
#endif
    g_set = new_fluid_settings();
    if (g_set == NULL) {
        return FLUID_FAILED;
    }
    if (rate_valid(rate)) {
        /* K-018s: synth.sample-rate는 num형이라 setstr 대신 setnum(값 동일). */
        fluid_settings_setnum(g_set, "synth.sample-rate", (double)rate);
    }
    g_synth = new_fluid_synth(g_set);
    if (g_synth == NULL) {
        delete_fluid_settings(g_set);
        g_set = NULL;
        return FLUID_FAILED;
    }
    fluid_synth_set_gain(g_synth, g_gain); /* K-018i: 기본 0.2 대신 1.0 */
    kh_fluid_fx_apply_locked();   /* K-109: 저장된 리버브/코러스 단계 (기본 2 = 기존과 같은 소리) */
    g_opened_rate = rate_valid(rate) ? rate : 0;
    return FLUID_OK;
}

/* UART parse state, single MPU-401 stream. */
unsigned char g_rs = 0; /* running status, 0 = none */
unsigned char g_buf[2];
int g_want = 0; /* data bytes wanted for the open message */
int g_have = 0; /* data bytes gathered so far */
unsigned char g_sx[4096];
int g_sx_len = 0;
int g_sx_on = 0;

int dispatch_msg(unsigned char st, unsigned char a, unsigned char b) {
    if (g_synth == NULL) {
        return FLUID_FAILED;
    }
    int hi = st & 0xF0;
    int ch = st & 0x0F;
    if (hi == 0x90) {
        if (b == 0) {
            return fluid_synth_noteoff(g_synth, ch, a);
        }
        ++g_midi_noteon; /* K-018c: note-on 계수 */
        return fluid_synth_noteon(g_synth, ch, a, b);
    }
    if (hi == 0x80) {
        return fluid_synth_noteoff(g_synth, ch, a);
    }
    if (hi == 0xB0) {
        return fluid_synth_cc(g_synth, ch, a, b);
    }
    if (hi == 0xC0) {
        return fluid_synth_program_change(g_synth, ch, a);
    }
    if (hi == 0xA0) {
        return fluid_synth_key_pressure(g_synth, ch, a, b);
    }
    if (hi == 0xD0) {
        return fluid_synth_channel_pressure(g_synth, ch, a);
    }
    if (hi == 0xE0) {
        int bend = (a & 0x7F) | ((b & 0x7F) << 7);
        return fluid_synth_pitch_bend(g_synth, ch, bend);
    }
    return FLUID_OK;
}

int dispatch_sysex(void) {
    if (g_synth == NULL || g_sx_len <= 0) {
        return FLUID_FAILED;
    }
    char resp[64];
    int rlen = static_cast<int>(sizeof(resp));
    int handled = 0;
    return fluid_synth_sysex(g_synth, reinterpret_cast<const char *>(g_sx),
                             g_sx_len, resp, &rlen, &handled, 0);
}

int want_for(unsigned char st) {
    int hi = st & 0xF0;
    if (hi == 0xC0 || hi == 0xD0) {
        return 1;
    }
    return 2;
}

/* Feed one byte. Returns 1 per dispatched message, 0 while gathering,
 * negative FluidSynth error on failure. */
int feed(unsigned char b) {
    ++g_midi_bytes; /* K-018c: 입구 바이트 계수 */
    if (b >= 0xF8) {
        return FLUID_OK; /* realtime: no effect on parse state */
    }
    if (b == 0xF0) {
        g_sx_on = 1;
        g_sx_len = 0;
        if (g_sx_len < static_cast<int>(sizeof(g_sx))) {
            g_sx[g_sx_len++] = b;
        }
        g_rs = 0;
        g_have = 0;
        g_want = 0;
        return FLUID_OK;
    }
    if (g_sx_on) {
        if (b == 0xF7) {
            if (g_sx_len < static_cast<int>(sizeof(g_sx))) {
                g_sx[g_sx_len++] = b;
            }
            g_sx_on = 0;
            int rc = dispatch_sysex();
            g_sx_len = 0;
            if (rc != FLUID_OK) {
                return rc;
            }
            return 1;
        }
        if (b >= 0x80) {
            g_sx_on = 0; /* aborted by new status; handle it below */
            g_sx_len = 0;
        } else {
            if (g_sx_len < static_cast<int>(sizeof(g_sx))) {
                g_sx[g_sx_len++] = b;
            }
            return FLUID_OK;
        }
    }
    if (b >= 0x80) {
        if (b >= 0xF1) {
            g_rs = 0; /* system common: running status ends here */
            g_have = 0;
            g_want = 0;
            return FLUID_OK;
        }
        g_rs = b;
        g_have = 0;
        g_want = want_for(b);
        return FLUID_OK;
    }
    if ((g_rs & 0xF0) < 0x80) {
        return FLUID_OK; /* stray data with no status */
    }
    if (g_have == 0 && g_want == 0) {
        g_want = want_for(g_rs); /* running status opens a new message */
    }
    g_buf[g_have++] = static_cast<unsigned char>(b & 0x7F);
    if (g_have < g_want) {
        return FLUID_OK;
    }
    g_have = 0;
    int want = g_want;
    g_want = 0;
    unsigned char a = g_buf[0];
    unsigned char c = (want > 1) ? g_buf[1] : 0;
    int rc = dispatch_msg(g_rs, a, c);
    if (rc != FLUID_OK) {
        return rc;
    }
    return 1;
}

/* K-018j: 와이드 -> UTF-8 (exe 경로용). n = 문자 수(NULL 제외). */
std::string utf8_from_wide(const wchar_t *w, size_t n) {
    std::string o;
#ifdef _WIN32
    if (w == NULL || n == 0) {
        return o;
    }
    int m = WideCharToMultiByte(CP_UTF8, 0, w, (int)n, NULL, 0, NULL, NULL);
    if (m <= 0) {
        return o;
    }
    o.resize((size_t)m);
    if (WideCharToMultiByte(CP_UTF8, 0, w, (int)n, &o[0], m, NULL, NULL) != m) {
        o.clear();
    }
#else
    (void)w;
    (void)n;
#endif
    return o;
}

/* K-018j: ACP(예: CP949 한글) -> UTF-8 (외부 입력 경로 재시도용). */
std::string acp_to_utf8(const char *s) {
    std::string o;
#ifdef _WIN32
    if (s == NULL || s[0] == '\0') {
        return o;
    }
    int wlen = MultiByteToWideChar(CP_ACP, MB_PRECOMPOSED, s, -1, NULL, 0);
    if (wlen <= 0) {
        return o;
    }
    std::vector<wchar_t> w((size_t)wlen);
    if (MultiByteToWideChar(CP_ACP, MB_PRECOMPOSED, s, -1, w.data(), wlen) != wlen) {
        return o;
    }
    o = utf8_from_wide(w.data(), (size_t)wlen - 1);
#else
    if (s != NULL) {
        o = s;
    }
#endif
    return o;
}

std::string join_path(const char *dir, const char *name) {
    if (dir == NULL || dir[0] == '\0' || name == NULL || name[0] == '\0') {
        return std::string();
    }
    std::string o(dir);
    char last = o[o.size() - 1];
    if (last != '/' && last != '\\') {
        o += '/';
    }
    o += name;
    return o;
}

/* K-013b: GM default dir.
 * Windows: <exe dir>\KH_MIDI_GM_DIR (기존 동작 유지).
 * Android: 사용자 데이터 폴더(root)\soundfonts 에 SF 가 있으면 그것, 비어 있으면
 * 기존 외부 저장소(SDL_AndroidGetExternalStoragePath) 기준 soundfonts.
 * PC 시험(KH_DATADIR): 시험 root\soundfonts 에 SF 가 있으면 그것, 비어 있으면 exe 옆.
 * miss면 기존 동작(무음 + begin의 stderr 1줄) 유지. */
std::string gm_default_dir(void) {
    std::string base(KH_MIDI_GM_DIR);
    std::string user = gm_user_dir();   /* K-171b: root\soundfonts 후보 (전역 static, 위 정의) */
    if (!user.empty() && !first_soundfont(user.c_str()).empty()) {   /* K-171b: root 우선 (전역 K-132; 익명 ns 안이라 비한정 호출) */
#ifdef __ANDROID__
        __android_log_print(ANDROID_LOG_INFO, "kh", "K171B soundfonts user dir %s", user.c_str());
#else
        fprintf(stderr, "K171B soundfonts user dir %s\n", user.c_str());
        fflush(stderr);
#endif
        return user;
    }
#ifdef _WIN32
    wchar_t mp[MAX_PATH]; /* K-018j: W로 뽑아 UTF-8로 (A는 ACP라 한글 깨짐) */
    DWORD n = GetModuleFileNameW(NULL, mp, MAX_PATH);
    if (n > 0 && n < MAX_PATH) {
        std::string u = utf8_from_wide(mp, (size_t)n);
        if (!u.empty()) {
            size_t sl = u.find_last_of("/\\");
            std::string dir = (sl == std::string::npos) ? std::string() : u.substr(0, sl + 1);
            if (!dir.empty()) {
                base = dir + KH_MIDI_GM_DIR;
            }
        }
    }
#elif defined(__ANDROID__)
    const char *ep = SDL_AndroidGetExternalStoragePath();
    if (ep != NULL && ep[0] != '\0') {
        base = std::string(ep) + "/soundfonts";
    }
#endif
    return base;
}

int load_one(const char *path) {
    if (g_synth == NULL || path == NULL || path[0] == '\0') {
        return FLUID_FAILED;
    }
    int id = fluid_synth_sfload(g_synth, path, 1);
    std::string used(path);
#ifdef _WIN32
    /* K-018j: 1차 실패 시 ACP->UTF-8 변환 재시도 (sf_dir/sf_name이 ACP인 경우).
     * ASCII/UTF-8 경로는 1차에서 성공하므로 이중 변환 없음. */
    if (id == FLUID_FAILED) {
        std::string u = acp_to_utf8(path);
        if (!u.empty() && u != path) {
            id = fluid_synth_sfload(g_synth, u.c_str(), 1);
            if (id != FLUID_FAILED) {
                used = u;
            }
        }
    }
#endif
    if (id == FLUID_FAILED) {
        return FLUID_FAILED;
    }
    g_sf_id = id;
    /* K-013: rate 변경 재오픈 때 같은 sf를 다시 장전 (중복 없이 최대 8개) */
    if (g_loaded.size() < 8) {
        int dup = 0;
        for (size_t i = 0; i < g_loaded.size(); i++) {
            if (g_loaded[i] == used) { dup = 1; break; }
        }
        if (!dup) g_loaded.push_back(used);
    }
    return FLUID_OK;
}

} /* namespace */

/* K-109: MIDI 리버브/코러스 단계 저장+열린 신스 적용 (외부 링키지 — 디스패처가 부른다).
 * 단계 0 끔 1 약 2 기본 3 강. 기본(2) = 기존과 같은 소리. */
int kh_fluid_fx_set(int rev, int cho) {
    std::lock_guard<std::recursive_mutex> lk(g_mu); /* K-075 */
    if (rev < 0) rev = 0; if (rev > 3) rev = 3;
    if (cho < 0) cho = 0; if (cho > 3) cho = 3;
    if (rev == g_rev && cho == g_cho) return 0;   /* 메뉴 루프 매 프레임 호출 — 바뀔 때만 건드린다 */
    g_rev = rev; g_cho = cho;
    kh_fluid_fx_apply_locked();
    return 0;
}

/* K-013: MIXER_Init 꼬리에서 코어 믹서 실제 freq를 밀어 넣는다.
 * 신스가 이미 다른 rate로 열려 있으면 재오픈 + sf 재장전
 * (호출 시점은 SDL 오디오 unpause 전이라 콜백 경합 없음). */
void kh_fluid_set_rate(unsigned freq) {
    std::lock_guard<std::recursive_mutex> lk(g_mu); /* K-075 */
    if (!rate_valid(freq)) {
        return;
    }
    g_rate = freq;
    if (g_synth != NULL && freq != g_opened_rate) {
        std::vector<std::string> keep = g_loaded;
        if (synth_create(freq) != FLUID_OK) {
            return;
        }
        for (size_t i = 0; i < keep.size(); i++) {
            load_one(keep[i].c_str()); /* miss면 GM 슬롯 유지 (기존 동작) */
        }
    }
}

/* K-132: first *.sf2 / *.sf3 in a folder (name order), "" if none (전역 정의는 여기 그대로) */
static std::string first_soundfont(const char *dir) {
    std::string best;
    if (dir == NULL || dir[0] == '\0') return best;
    auto take = [&best](const std::string &n) {
        if (n.size() < 4) return;
        std::string e = n.substr(n.size() - 4);
        for (char &c : e) if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
        if ((e == ".sf2" || e == ".sf3") && (best.empty() || n < best)) best = n;
    };
#ifdef _WIN32
    const std::string pat = join_path(dir, "*.sf?");   /* K-135: UTF-8 경로 (한글 폴더) */
    wchar_t wpat[1024];
    bool have = false;
    /* K-171b: K-018j와 같은 방식 — 1차 UTF-8, 실패·빈 결과면 ACP 재시도(한글 경로 시험 root). */
    for (int pass = 0; pass < 2 && !have; pass++) {
        BOOL ok = FALSE;
        if (pass == 0) ok = MultiByteToWideChar(CP_UTF8, 0, pat.c_str(), -1, wpat, 1024) > 0;
        else ok = MultiByteToWideChar(CP_ACP, 0, pat.c_str(), -1, wpat, 1024) > 0;
        if (!ok) continue;
        WIN32_FIND_DATAW fd;
        HANDLE h = FindFirstFileW(wpat, &fd);
        if (h != INVALID_HANDLE_VALUE) {
            do {
                char u[780];
                int cvt = (pass == 0) ? WideCharToMultiByte(CP_UTF8, 0, fd.cFileName, -1, u, (int)sizeof u, NULL, NULL)
                                      : WideCharToMultiByte(CP_ACP, 0, fd.cFileName, -1, u, (int)sizeof u, NULL, NULL);
                if (cvt > 0) { take(u); have = true; }
            } while (FindNextFileW(h, &fd));
            FindClose(h);
        }
    }
#else
    if (DIR *d = opendir(dir)) { while (struct dirent *de = readdir(d)) take(de->d_name); closedir(d); }
#endif
    return best.empty() ? best : join_path(dir, best.c_str());
}

int kh_mpu401_begin(const struct kh_mpu401_begin_arg *arg) {
    std::lock_guard<std::recursive_mutex> lk(g_mu); /* K-075 */
    kh_mpu401_end();
    if (arg == NULL) {
        return FLUID_FAILED;
    }
    /* K-013b: synth rate는 코어 믹서 실제 freq가 우선. g_rate는 MIXER_Init이
     * 넘긴 실제 freq이며 arg->rate(mixer 설정값)보다 먼저 쓴다.
     * 둘 다 없으면 0 = FluidSynth 기본값 (고정 리터럴 없음). */
    unsigned rate = 0;
    if (rate_valid(g_rate)) {
        rate = g_rate;
    } else if (rate_valid(arg->rate)) {
        rate = arg->rate;
    }
    if (synth_create(rate) != FLUID_OK) {
        return FLUID_FAILED;
    }
    g_block = 0; /* K-018i: 세션별 블록 번호 (노트온 기준) */
    g_last_voices = -1;
    if (g_synth != NULL) {
#ifdef __ANDROID__
        __android_log_print(ANDROID_LOG_INFO, "kh", "kh_gain gain=%.2f", (double)fluid_synth_get_gain(g_synth));  /* K-034: stderr null FILE*라 로그로 */
#else
        fprintf(stderr, "kh_gain gain=%.2f\n", (double)fluid_synth_get_gain(g_synth));
        fflush(stderr);
#endif
        {   /* K-109: 현황 실측 1줄 (get API 값 그대로, 추정 없음). on/off는 저장 단계에서 옴(rev/cho 0=끔). */
            double rs = -1, dp = -1, wd = -1, lv = -1, cl = -1, sp = -1, dt = -1;
            int cn = -1, ct = -1;
            fluid_synth_get_reverb_group_roomsize(g_synth, 0, &rs);
            fluid_synth_get_reverb_group_damp(g_synth, 0, &dp);
            fluid_synth_get_reverb_group_width(g_synth, 0, &wd);
            fluid_synth_get_reverb_group_level(g_synth, 0, &lv);
            fluid_synth_get_chorus_group_nr(g_synth, 0, &cn);
            fluid_synth_get_chorus_group_level(g_synth, 0, &cl);
            fluid_synth_get_chorus_group_speed(g_synth, 0, &sp);
            fluid_synth_get_chorus_group_depth(g_synth, 0, &dt);
            fluid_synth_get_chorus_group_type(g_synth, 0, &ct);
            char fxm[256];
            snprintf(fxm, sizeof fxm, "K109 fx rev=%d(%s) room=%.2f damp=%.2f width=%.2f level=%.2f cho=%d(%s) nr=%d level=%.2f speed=%.2f depth=%.2f type=%d",
                     g_rev, g_rev == 0 ? "off" : "on", rs, dp, wd, lv,
                     g_cho, g_cho == 0 ? "off" : "on", cn, cl, sp, dt, ct);
#ifdef __ANDROID__
            __android_log_print(ANDROID_LOG_INFO, "kh", "%s", fxm);
#else
            fprintf(stderr, "%s\n", fxm);
            fflush(stderr);
#endif
        }
    }
    g_rs = 0;
    g_have = 0;
    g_want = 0;
    g_sx_on = 0;
    g_sx_len = 0;
    int verdict = arg->resolved;
    if (verdict < static_cast<int>(KH_MIDI_BE_GM) ||
        verdict > static_cast<int>(KH_MIDI_BE_ROM)) {
        verdict = static_cast<int>(KH_MIDI_BE_GM);
    }
    if (verdict == static_cast<int>(KH_MIDI_BE_SF)) {
        if (arg->sf_name != NULL && arg->sf_name[0] != '\0') {
            std::string p = join_path(arg->sf_dir, arg->sf_name);
            if (!p.empty()) {
                load_one(p.c_str()); /* miss keeps GM slot, synth stays open */
            }
        } else {
            std::string p = join_path(arg->sf_dir, "Roland.SC-55.sf2");
            if (load_one(p.c_str()) != FLUID_OK) {
                p = join_path(arg->sf_dir, "SC-55.sf2");
                load_one(p.c_str()); /* miss keeps GM slot, synth stays open */
            }
        }
    }
    if (verdict == static_cast<int>(KH_MIDI_BE_GM)) {
        /* K-011c: GM 기본 슬롯 — sf_dir이 비면 exe 옆 soundfonts에서 sfload 시도. */
        std::string gmdef;
        const char *gmdir = arg->sf_dir;
        if (gmdir == NULL || gmdir[0] == '\0') {
            gmdef = gm_default_dir();
            gmdir = gmdef.c_str();
        }
        std::string p = join_path(gmdir, "Roland.SC-55.sf2");
        if (load_one(p.c_str()) != FLUID_OK) {
            p = join_path(gmdir, "SC-55.sf2");
            load_one(p.c_str()); /* miss keeps synth open, silent */
        }
        if (g_sf_id == 0) {   /* K-132: any other soundfont the user put there */
            const std::string any = first_soundfont(gmdir);
            if (!any.empty()) load_one(any.c_str());
        }
        if (g_sf_id == 0) {
#ifdef __ANDROID__
            __android_log_print(ANDROID_LOG_INFO, "kh", "kh_midi: no GM sf2 in %s, silent", gmdir);  /* K-034 */
#else
            fprintf(stderr, "kh_midi: no GM sf2 in %s, silent\n", gmdir);
#endif
        }
    }
    return FLUID_OK;
}

void kh_mpu401_end(void) {
    std::lock_guard<std::recursive_mutex> lk(g_mu); /* K-075 */
    if (g_synth != NULL) {
        fluid_synth_system_reset(g_synth);
        delete_fluid_synth(g_synth);
        g_synth = NULL;
    }
    if (g_set != NULL) {
        delete_fluid_settings(g_set);
        g_set = NULL;
    }
    g_sf_id = 0;
    g_rs = 0;
    g_have = 0;
    g_want = 0;
    g_sx_on = 0;
    g_sx_len = 0;
    g_block = 0; /* K-018i */
    g_last_voices = -1; /* K-018i */
}

int kh_mpu401_data(const unsigned char *d, unsigned long n) {
    std::lock_guard<std::recursive_mutex> lk(g_mu); /* K-075 */
    if (d == NULL) {
        return FLUID_FAILED;
    }
    int out = 0;
    for (unsigned long i = 0; i < n; ++i) {
        int rc = feed(d[i]);
        if (rc < FLUID_OK) {
            return rc;
        }
        out += rc;
    }
    return out;
}

int kh_mpu401_byte(unsigned char b) {
    std::lock_guard<std::recursive_mutex> lk(g_mu); /* K-075 */
    return feed(b);
}

/* K-018c: 종료 시 입구 계수 1줄 (stderr — 헤드리스 stdout/stderr 캡처에서 확인). */
void kh_midi_log_count(void) {
    std::lock_guard<std::recursive_mutex> lk(g_mu); /* K-075 */
#ifdef __ANDROID__
    __android_log_print(ANDROID_LOG_INFO, "kh", "kh_midi_count bytes=%lu noteon=%lu", g_midi_bytes, g_midi_noteon);  /* K-034 */
#else
    fprintf(stderr, "kh_midi_count bytes=%lu noteon=%lu\n", g_midi_bytes, g_midi_noteon);
    fflush(stderr);
#endif
}

/* K-078: 입구 계수 읽기(메인 스레드 10초 틱용). 로그를 찍지 않고 값만 돌려준다. */
void kh_fluid_counters(unsigned long *bytes, unsigned long *noteon) {
    std::lock_guard<std::recursive_mutex> lk(g_mu); /* K-075 */
    if (bytes) *bytes = g_midi_bytes;
    if (noteon) *noteon = g_midi_noteon;
}

int kh_fluid_ready(void) {
    std::lock_guard<std::recursive_mutex> lk(g_mu); /* K-075 */
    return (g_synth != NULL) ? FLUID_OK : FLUID_FAILED;
}

int kh_fluid_noteon(int chan, int key, int vel) {
    std::lock_guard<std::recursive_mutex> lk(g_mu); /* K-075 */
    if (g_synth == NULL) {
        return FLUID_FAILED;
    }
    return fluid_synth_noteon(g_synth, chan, key, vel);
}

int kh_fluid_noteoff(int chan, int key) {
    std::lock_guard<std::recursive_mutex> lk(g_mu); /* K-075 */
    if (g_synth == NULL) {
        return FLUID_FAILED;
    }
    return fluid_synth_noteoff(g_synth, chan, key);
}

int kh_fluid_cc(int chan, int ctrl, int val) {
    std::lock_guard<std::recursive_mutex> lk(g_mu); /* K-075 */
    if (g_synth == NULL) {
        return FLUID_FAILED;
    }
    return fluid_synth_cc(g_synth, chan, ctrl, val);
}

int kh_fluid_program_change(int chan, int program) {
    std::lock_guard<std::recursive_mutex> lk(g_mu); /* K-075 */
    if (g_synth == NULL) {
        return FLUID_FAILED;
    }
    return fluid_synth_program_change(g_synth, chan, program);
}

int kh_fluid_sysex(const char *data, int len) {
    std::lock_guard<std::recursive_mutex> lk(g_mu); /* K-075 */
    if (g_synth == NULL || data == NULL || len <= 0) {
        return FLUID_FAILED;
    }
    char resp[64];
    int rlen = static_cast<int>(sizeof(resp));
    int handled = 0;
    return fluid_synth_sysex(g_synth, data, len, resp, &rlen, &handled, 0);
}

int kh_fluid_sfload(const char *filename) {
    std::lock_guard<std::recursive_mutex> lk(g_mu); /* K-075 */
    return load_one(filename);
}

int kh_fluid_all_notes_off(int chan) {
    std::lock_guard<std::recursive_mutex> lk(g_mu); /* K-075 */
    if (g_synth == NULL) {
        return FLUID_FAILED;
    }
    if (chan < 0 || chan > 15) {
        for (int c = 0; c < 16; ++c) {
            int rc = fluid_synth_all_notes_off(g_synth, c);
            if (rc != FLUID_OK) {
                return rc;
            }
        }
        return FLUID_OK;
    }
    return fluid_synth_all_notes_off(g_synth, chan);
}

/* K-244: MIDI 신스 렌더 비용 계측 (저사양 옵션 설계용). fluid_synth_write_s16 호출만 잰다.
 * 렌더 스레드가 쓰고 perf 줄(에뮬 스레드)이 읽는다 -> atomic. 로그 전용, 동작 불변. */
static std::atomic<unsigned long long> g_pf_calls(0), g_pf_frames(0), g_pf_us(0), g_pf_max(0);
static inline unsigned long long kh_pf_now_us() {
    return (unsigned long long)std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
static inline void kh_pf_add(unsigned long long us, int frames) {
    g_pf_calls.fetch_add(1, std::memory_order_relaxed);
    g_pf_frames.fetch_add((unsigned long long)frames, std::memory_order_relaxed);
    g_pf_us.fetch_add(us, std::memory_order_relaxed);
    if (us > g_pf_max.load(std::memory_order_relaxed)) g_pf_max.store(us, std::memory_order_relaxed);
}
void kh_fluid_perf_take(unsigned long long *calls, unsigned long long *frames, unsigned long long *us, unsigned long long *maxus) {
    *calls = g_pf_calls.exchange(0); *frames = g_pf_frames.exchange(0); *us = g_pf_us.exchange(0); *maxus = g_pf_max.exchange(0);
}

/* K-240: 채널별 현재 프로그램 로그 (메뉴 왕복 피아노 문제 진단). */
void kh_fluid_log_programs(const char *tag) {
    std::lock_guard<std::recursive_mutex> lk(g_mu);
    if (g_synth == NULL) return;
    char b[160]; int n = 0;
    for (int c = 0; c < 16; ++c) {
        int sf = 0, bk = 0, pr = 0;
        fluid_synth_get_program(g_synth, c, &sf, &bk, &pr);
        n += snprintf(b + n, sizeof b - n, "%d/%d ", bk, pr);
    }
#ifndef __ANDROID__
    fprintf(stderr, "K240 programs %s: %s\n", tag, b);
#else
    (void)tag; (void)b;
#endif
}

int kh_fluid_system_reset(void) {
    std::lock_guard<std::recursive_mutex> lk(g_mu); /* K-075 */
    if (g_synth == NULL) {
        return FLUID_FAILED;
    }
    return fluid_synth_system_reset(g_synth);
}

int kh_fluid_vol_midi_set(int v) {
    std::lock_guard<std::recursive_mutex> lk(g_mu); /* K-075 */
    if (v < 0) v = 0;
    if (v > 100) v = 100;
    g_vol_midi = v;
    return g_vol_midi;
}

int kh_fluid_vol_midi_get(void) {
    std::lock_guard<std::recursive_mutex> lk(g_mu); /* K-075 */
    return g_vol_midi;
}

/* K-018i: 렌더 블록별 활성 목소리 수 (기본=변화시만, 1=매블록, 0=끔). 모노·스테레오 공용. */
static void kh_fluid_voice_tick(void) {
    int voices = fluid_synth_get_active_voice_count(g_synth);
    unsigned long blk = g_block++;
    const char *vlog = getenv("KH_VOICE_LOG");
    int vmode = 2;
    if (vlog != NULL) {
        if (vlog[0] == '0') vmode = 0;
        else if (vlog[0] == '1') vmode = 1;
    }
    if (vmode == 1 || (vmode == 2 && voices != g_last_voices)) {
#ifdef __ANDROID__
        __android_log_print(ANDROID_LOG_INFO, "kh", "kh_voice block=%lu voices=%d", blk, voices);  /* K-034 */
#else
        fprintf(stderr, "kh_voice block=%lu voices=%d\n", blk, voices);
        fflush(stderr);
#endif
    }
    if (vmode != 0) g_last_voices = voices;
}

/* K-013: 신스 PCM n프레임을 뽑아(신스 생성 rate = 코어 믹서 실제 freq,
 * 고정값 없음) 스테레오->모노 평균
 * 후 vol_midi를 곱해 out(모노 버퍼)에 가산·클램프. 게임 코어 믹서(스테레오)는
 * 호출자가 0으로 채운 temp에 받아 L/R에 더한다. 신스 없음·인자 불량은 FLUID_FAILED. */
int kh_fluid_render_add(int16_t *out, int n) {
    std::lock_guard<std::recursive_mutex> lk(g_mu); /* K-075 */
    if (out == NULL || n <= 0) {
        return FLUID_FAILED;
    }
    if (g_synth == NULL) {
        return FLUID_FAILED; /* synth 없음: 가산 없이 무음 유지 */
    }
    kh_fluid_voice_tick(); /* K-018i */
    static thread_local int16_t tmp[8192 * 2]; /* interleaved stereo temp, 아래에서 chunk (K-075: 스레드별) */
    int done = 0;
    while (done < n) {
        int m = n - done;
        if (m > 8192) m = 8192;
        const unsigned long long pf0_ = kh_pf_now_us();
        if (fluid_synth_write_s16(g_synth, m, tmp, 0, 2, tmp + 1, 0, 2) != FLUID_OK) {
            return FLUID_FAILED;
        }
        kh_pf_add(kh_pf_now_us() - pf0_, m);
        int v = g_vol_midi;
        if (v < 0) v = 0;
        if (v > 100) v = 100;
        int16_t *o = out + done;
        for (int i = 0; i < m; i++) {
            int s = ((int)tmp[2 * i] + (int)tmp[2 * i + 1]) / 2;
            s = (s * v) / 100;
            int t = (int)o[i] + s;
            o[i] = (int16_t)(t > 32767 ? 32767 : t < -32768 ? -32768 : t);
        }
        done += m;
    }
    return FLUID_OK;
}

/* 스테레오 변형: 신스 L/R를 평균 내지 않고 인터리브 그대로 out_lr(2*n int16)에
 * vol_midi를 곱해 가산·클램프. 호출자는 0으로 채운 인터리브 temp를 준다.
 * 모노版과 같은 KH_VOICE_LOG 정책(공용 tick). 신스 없음·인자 불량은 FLUID_FAILED. */
int kh_fluid_render_add_stereo(int16_t *out_lr, int n) {
    std::lock_guard<std::recursive_mutex> lk(g_mu); /* K-075 */
    if (out_lr == NULL || n <= 0) {
        return FLUID_FAILED;
    }
    if (g_synth == NULL) {
        return FLUID_FAILED; /* synth 없음: 가산 없이 무음 유지 */
    }
    kh_fluid_voice_tick(); /* K-018i */
    static thread_local int16_t tmp[8192 * 2]; /* interleaved stereo temp, 아래에서 chunk (K-075: 스레드별) */
    int done = 0;
    while (done < n) {
        int m = n - done;
        if (m > 8192) m = 8192;
        const unsigned long long pf0_ = kh_pf_now_us();
        if (fluid_synth_write_s16(g_synth, m, tmp, 0, 2, tmp + 1, 0, 2) != FLUID_OK) {
            return FLUID_FAILED;
        }
        kh_pf_add(kh_pf_now_us() - pf0_, m);
        int v = g_vol_midi;
        if (v < 0) v = 0;
        if (v > 100) v = 100;
        int16_t *o = out_lr + done * 2;
        for (int i = 0; i < m * 2; i++) {
            int s = ((int)tmp[i] * v) / 100;
            int t = (int)o[i] + s;
            o[i] = (int16_t)(t > 32767 ? 32767 : t < -32768 ? -32768 : t);
        }
        done += m;
    }
    return FLUID_OK;
}

#endif /* KH_USE_FLUIDSYNTH */
