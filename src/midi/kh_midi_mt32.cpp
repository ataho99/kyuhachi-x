/* kh_midi_mt32.cpp -- K-066 bodies: MPU-401 bytes into munt libmt32emu.
 *
 * Compiled only when KH_USE_MT32 is defined (see CMakeLists).
 * Default build never compiles this file, so OFF stays byte identical.
 *
 * All dispatch goes to the real munt C API; error paths return our status
 * constants with the same values as FLUID_OK/FLUID_FAILED. ROM choice follows
 * ui::midi_has_rom()-style existence checks (control+PCM pairs for
 * mt32/ and cm32l/ under the midi_roms folder); misses report KH_MT32_NO_ROM
 * instead of opening a ROM-less synth. No invented synthesis exists here.
 */
#ifdef KH_USE_MT32

#include "midi/kh_midi_mt32.h"
#include "app/kh_datadir.h"  /* K-171b: root\midi_roms 우선 (1단계 경로 층) */

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex> /* K-075: 오디오 콜백 render와 메인 스레드 begin/end 사이 UAF 방지 */
#include <string>
#include <vector>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>  /* exe-side midi_roms (ACP fallback path only) */
#endif

#if defined(__ANDROID__)
#include <android/log.h>  /* stderr is a null FILE* on Android (K-034) */
#include <SDL_system.h>   /* SDL_AndroidGetExternalStoragePath */
#endif

/* munt C API (static link, no MT32EMU_SHARED -> empty export macros). */
#include "c_interface/c_interface.h"

namespace {

/* K-075: 신스 상태(g_ctx/g_open/parse state) 뮤텍스. fluid 쪽과 같은 이유.
 * 모든 public 진입에서 잠근다(재귀: begin이 end를 부른다). */
static std::recursive_mutex g_mu;

mt32emu_context g_ctx = NULL;
int g_open = 0;
int g_vol = 100; /* K-011b style: game MIDI gain 0..100 (default 100) */

/* K-109: munt 리버브 단계 저장값 (0 끔 1 약 2 기본 3 강, 기본 2 = 기존과 같은 소리).
 * 확인된 munt C API (third_party/munt/mt32emu/src/c_interface/c_interface.h):
 * mt32emu_set_reverb_enabled(ctx, mt32emu_boolean), mt32emu_is_reverb_enabled,
 * mt32emu_set_reverb_output_gain(ctx, float), mt32emu_get_reverb_output_gain,
 * mt32emu_set_reverb_overridden / _compatibility_mode / _preallocate_reverb_memory.
 * 리버브 모드·시간 직접 설정 API는 없음 (SysEx로만). 코러스 API는 없음. */
static int g_mrev = 2;
static void kh_mt32_fx_apply_locked(void) {   /* g_mu 를 쥔 채로. open_at·외부 setter 공용 */
    if (g_ctx == NULL || !g_open) return;
    static const float rg[4] = { 0.0f, 0.5f, 1.0f, 1.5f };
    if (g_mrev == 0) mt32emu_set_reverb_enabled(g_ctx, MT32EMU_BOOL_FALSE);
    else {
        mt32emu_set_reverb_enabled(g_ctx, MT32EMU_BOOL_TRUE);
        mt32emu_set_reverb_output_gain(g_ctx, rg[g_mrev]);
    }
}

/* K-013 style: output rate = core mixer actual freq. g_rate is the
 * MIXER_Init-tail push; g_opened_rate is what the open synth renders at.
 * 0 = not fixed yet (native 32000 until the first set_rate).
 * g_romdir remembers the resolved ROM folder from begin() so set_rate
 * reopens the same ROMs (explicit rom_dir included). */
unsigned g_rate = 0;
unsigned g_opened_rate = 0;
std::string g_romdir;
int g_romwant = 1; /* K-083: begin()이 받은 요청값(1 = MT-32값, 2 = CM-32L값).
                    * set_rate 재열림이 같은 ROM 선택을 되밟는다. g_want(UART)와 다름. */

/* K-078: 마지막 열기 성공 요약(romdir + 실제 사용 control/pcm ROM + rate).
 * mt32emu_get_rom_info로 확인한 승자 ROM을 담는다. 호스트가 gh_log로 옮겨 적는다. */
std::string g_last_open;

unsigned long g_bytes = 0;
unsigned long g_noteon = 0;

/* UART parse state (same semantics as the fluid feed: running status,
 * realtime passthrough, sysex collect). */
unsigned char g_rs = 0;       /* running status (0 = none) */
unsigned char g_want = 0;     /* data bytes still needed */
unsigned char g_buf[3];       /* status + data */
unsigned char g_have = 0;
unsigned char g_sx[4096];     /* sysex collect including F0 */
unsigned g_sx_len = 0;
int g_sx_on = 0;

int rate_valid(unsigned r) { return (r >= 8000 && r <= 192000) ? 1 : 0; }

void log_line(const char *s) {
#ifdef __ANDROID__
    __android_log_print(ANDROID_LOG_INFO, "kh_mt32", "%s", s ? s : "");
#else
    fprintf(stderr, "%s\n", s ? s : "");
    fflush(stderr);
#endif
}

/* ROM file candidate, relative to the midi_roms folder. */
bool file_ok(const std::string &p) {
    FILE *f = fopen(p.c_str(), "rb");
    if (f) { fclose(f); return true; }
    return false;
}
std::string joinp(const std::string &d, const std::string &n) {
    if (d.empty() || n.empty()) return std::string();
    std::string o = d;
    char last = o[o.size() - 1];
    if (last != '/' && last != '\\') o += '/';
    o += n;
    return o;
}

/* K-171b: 선택된 ROM 폴더 한 줄 (logcat·stderr, root 우선 확인용). */
static void kh_log_rom(const std::string & d) {
#ifdef __ANDROID__
    __android_log_print(ANDROID_LOG_INFO, "kh", "K171B midi_roms dir %s", d.c_str());
#else
    fprintf(stderr, "K171B midi_roms dir %s\n", d.c_str());
    fflush(stderr);
#endif
}

/* Default midi_roms search (mirrors the fluid exe-side soundfonts logic):
 * K-171b: root\midi_roms 맨 앞 (안드·PC 시험 KH_DATADIR).
 * 1) arg rom_dir when given, 2) root midi_roms (android/test),
 * 3) exe-side midi_roms (win) / external storage (android), 4) ./midi_roms.
 * Returns the first dir holding a control ROM. */
std::string default_rom_dir(const char *want) {
    std::vector<std::string> cands;
    if (want && *want) cands.push_back(want);
#ifdef _WIN32
    { std::string tu = khd::test_root();   /* K-171b PC 시험 */
      if (!tu.empty()) cands.push_back(khd::ujoin(tu, "midi_roms")); }
#elif defined(__ANDROID__)
    { std::string appd;   /* K-171b: root\midi_roms 맨 앞 */
      const char *ip = SDL_AndroidGetInternalStoragePath();
      if (ip && *ip) appd = ip;
      std::string r = khd::root_for(appd);
      if (!r.empty()) cands.push_back(khd::ujoin(r, "midi_roms")); }
#endif
#ifdef _WIN32
    {
        wchar_t w[MAX_PATH];
        DWORD n = GetModuleFileNameW(NULL, w, MAX_PATH);
        if (n > 0 && n < MAX_PATH) {
            /* W -> UTF-8 (fluid K-018j lesson: ACP bytes break UTF-8 open). */
            int u = WideCharToMultiByte(CP_UTF8, 0, w, -1, NULL, 0, NULL, NULL);
            if (u > 1) {
                std::string s((size_t)u - 1, '\0');
                WideCharToMultiByte(CP_UTF8, 0, w, -1, &s[0], u, NULL, NULL);
                size_t p = s.find_last_of("\\/");
                if (p != std::string::npos) cands.push_back(s.substr(0, p) + "\\midi_roms");
            }
        }
    }
#elif defined(__ANDROID__)
    {
        const char *ext = SDL_AndroidGetExternalStoragePath();
        if (ext && *ext) cands.push_back(std::string(ext) + "/midi_roms");
    }
#endif
    cands.push_back("midi_roms");
    for (size_t i = 0; i < cands.size(); i++) {
        const std::string &d = cands[i];
        if (file_ok(joinp(d, "mt32/MT32_CONTROL.ROM"))) { kh_log_rom(d); return d; }   /* K-171b: 선택 로그 */
        if (file_ok(joinp(d, "cm32l/CM32L_CONTROL.ROM"))) { kh_log_rom(d); return d; }
    }
    return cands.empty() ? std::string() : cands[0];
}

int send_msg(unsigned char st, unsigned char d1, unsigned char d2, int ndata) {
    if (g_ctx == NULL || !g_open) return KH_MT32_FAILED;
    mt32emu_bit32u msg = st | ((mt32emu_bit32u)d1 << 8);
    if (ndata > 1) msg |= ((mt32emu_bit32u)d2 << 16);
    mt32emu_return_code rc = mt32emu_play_msg(g_ctx, msg);
    return (rc == MT32EMU_RC_OK) ? 1 : KH_MT32_FAILED;
}

int feed(unsigned char b) {
    g_bytes++;
    if (b >= 0xF8) return 0; /* realtime: pass through, parse state kept */
    if (b == 0xF0) {
        g_sx_on = 1; g_sx_len = 0;
        g_sx[g_sx_len++] = b;
        g_rs = 0; g_want = 0; g_have = 0;
        return 0;
    }
    if (g_sx_on) {
        if (g_sx_len < sizeof g_sx) g_sx[g_sx_len++] = b;
        if (b == 0xF7) {
            g_sx_on = 0;
            if (g_ctx == NULL || !g_open) return KH_MT32_FAILED;
            mt32emu_return_code rc = mt32emu_play_sysex(g_ctx, g_sx, g_sx_len);
            return (rc == MT32EMU_RC_OK) ? 1 : KH_MT32_FAILED;
        }
        return 0;
    }
    if (b >= 0x80) {
        if (b >= 0xF0) { g_rs = 0; g_want = 0; g_have = 0; return 0; } /* tune/system common: drop */
        g_rs = b; g_have = 0;
        unsigned char hi = b & 0xF0;
        g_want = (hi == 0xC0 || hi == 0xD0) ? 1 : 2;
        g_buf[0] = b;
        return 0;
    }
    if (g_rs == 0) return 0; /* data without status: drop */
    g_buf[1 + g_have++] = b;
    if (g_have < g_want) return 0;
    g_have = 0;
    unsigned char hi = g_rs & 0xF0;
    int chan = g_rs & 0x0F;
    if (hi == 0x90) {
        if (g_buf[2]) g_noteon++;
        return send_msg(g_rs, g_buf[1], g_buf[2], 2);
    }
    if (hi == 0x80) return send_msg(g_rs, g_buf[1], g_buf[2], 2);
    if (hi == 0xB0) return send_msg(g_rs, g_buf[1], g_buf[2], 2);
    if (hi == 0xE0) return send_msg(g_rs, g_buf[1], g_buf[2], 2);
    if (hi == 0xC0 || hi == 0xD0) return send_msg(g_rs, g_buf[1], 0, 1);
    if (hi == 0xA0) return send_msg(g_rs, g_buf[1], g_buf[2], 2);
    (void)chan;
    return 0;
}

void close_synth(void) {
    if (g_ctx != NULL) {
        if (g_open) { mt32emu_close_synth(g_ctx); g_open = 0; }
        mt32emu_free_context(g_ctx);
        g_ctx = NULL;
    }
    g_rs = 0; g_want = 0; g_have = 0; g_sx_on = 0; g_sx_len = 0;
}

/* Open at `rate` (0 = native, no resample). Returns OK/NO_ROM/FAILED.
 * K-083: want 2 = CM-32L값(cm32l 두 개만 add, 없으면 NO_ROM, mt32로 몰래 대체 없음).
 * 그 밖 = K-081 유지(MT-32 우선, 없거나 거절이면 cm32l 두 개만, 섞지 않는다). */
int open_at(const std::string &romdir, unsigned rate, int want) {
    close_synth();
    mt32emu_report_handler_i rh;
    rh.v0 = NULL; /* default handler */
    g_ctx = mt32emu_create_context(rh, NULL);
    if (g_ctx == NULL) return KH_MT32_FAILED;
    /* K-081: MT-32 우선, 섞지 않는다. mt32/ CONTROL·PCM 두 개가 다 있고 둘 다
     * 받아들여지면 그 둘만 add한다. 없거나 한쪽이 거절되면 컨텍스트를 버리고
     * cm32l/ 두 개만 add한다. (구 코드는 4개를 순서대로 add했고 munt는 같은
     * 종류를 나중에 add한 것으로 바꾸므로 두 벌이 다 있으면 CM-32L로 열렸다.) */
    auto try_pair = [&](const char *ctrl, const char *pcm) {
        std::string pc = joinp(romdir, ctrl), pp = joinp(romdir, pcm);
        if (!file_ok(pc)) {
            char msg[600];
            snprintf(msg, sizeof msg, "kh_mt32: missing %s [K087d]", pc.c_str());
            log_line(msg);
            return 0;
        }
        if (!file_ok(pp)) {
            char msg[600];
            snprintf(msg, sizeof msg, "kh_mt32: missing %s", pp.c_str());
            log_line(msg);
            return 0;
        }
        const char *files[2] = { pc.c_str(), pp.c_str() };
        for (int i = 0; i < 2; i++) {
            mt32emu_return_code arc = mt32emu_add_rom_file(g_ctx, files[i]);
            if (arc == MT32EMU_RC_OK || arc == MT32EMU_RC_ADDED_CONTROL_ROM ||
                arc == MT32EMU_RC_ADDED_PCM_ROM || arc == MT32EMU_RC_ADDED_PARTIAL_CONTROL_ROM ||
                arc == MT32EMU_RC_ADDED_PARTIAL_PCM_ROM) {
                /* K-078: 순서대로 add하므로 이 줄들로 어느 ROM이 나중에 들어가 이기는지 보인다. */
                char msg[600];
                snprintf(msg, sizeof msg, "kh_mt32: added rc=%d %s", (int)arc, files[i]);
                log_line(msg);
            }
            else {
                char msg[600];
                snprintf(msg, sizeof msg, "kh_mt32: add rejected rc=%d %s", (int)arc, files[i]);
                log_line(msg);
                return -1; /* 거절: 섞지 않는다 (MT-32값은 호출자가 cm32l로 넘어간다) */
            }
        }
        return 2;
    };
    if (want == 2) {
        /* K-083 CM-32L값: cm32l 두 개만 add한다. 없거나 거절이면 NO_ROM
         * (mt32로 몰래 대체하지 않는다. 이유 로그는 try_pair missing/rejected 줄). */
        if (try_pair("cm32l/CM32L_CONTROL.ROM", "cm32l/CM32L_PCM.ROM") != 2) {
            close_synth();
            log_line("kh_mt32: CM-32L ROM 없음 -> GM 대체 (CM-32L ROM이 없어 기본 GM으로 냅니다)");
            return KH_MT32_NO_ROM;
        }
    } else if (try_pair("mt32/MT32_CONTROL.ROM", "mt32/MT32_PCM.ROM") != 2) {
        /* mt32 실패(없음·거절): 부분 add가 컨텍스트에 남았을 수 있으니 버리고 새로 만든다. */
        if (g_ctx != NULL) {
            mt32emu_free_context(g_ctx);
            g_ctx = NULL;
        }
        g_ctx = mt32emu_create_context(rh, NULL);
        if (g_ctx == NULL) return KH_MT32_FAILED;
        if (try_pair("cm32l/CM32L_CONTROL.ROM", "cm32l/CM32L_PCM.ROM") != 2) {
            close_synth();
            return KH_MT32_NO_ROM;
        }
    }
    if (rate_valid(rate)) mt32emu_set_stereo_output_samplerate(g_ctx, (double)rate);
    if (mt32emu_open_synth(g_ctx) != MT32EMU_RC_OK) { close_synth(); return KH_MT32_FAILED; }
    g_open = 1;
    g_opened_rate = rate_valid(rate) ? rate : 0;
    kh_mt32_fx_apply_locked();   /* K-109: 저장된 리버브 단계 (기본 2 = 기존과 같은 소리: enabled + gain 1.0) */
    {   /* K-109: munt API 확인 로그 1줄 (get 값 그대로). */
        char fxm[192];
        snprintf(fxm, sizeof fxm, "K109 munt rev api=set_reverb_enabled+set_reverb_output_gain rev=%d enabled=%d gain=%.2f",
                 g_mrev, (int)mt32emu_is_reverb_enabled(g_ctx), (double)mt32emu_get_reverb_output_gain(g_ctx));
        log_line(fxm);
    }
    {   /* K-078: 열기 성공 요약. mt32emu ROM 정보 API로 실제 사용 control/pcm ROM을
         * 확인한다(mt32+cm32l 4개를 다 add하면 나중에 들어간 쪽이 이긴다). */
        mt32emu_rom_info ri;
        memset(&ri, 0, sizeof ri);
        mt32emu_get_rom_info(g_ctx, &ri);
        unsigned eff = g_opened_rate ? g_opened_rate : 32000; /* 0 = 네이티브(32000) */
        char msg[768];
        snprintf(msg, sizeof msg, "kh_mt32: opened romdir=%s ctrl=%s(%s) pcm=%s rate=%u%s",
                 romdir.c_str(),
                 ri.control_rom_id ? ri.control_rom_id : "-",
                 ri.control_rom_description ? ri.control_rom_description : "-",
                 ri.pcm_rom_id ? ri.pcm_rom_id : "-",
                 eff, g_opened_rate ? "" : "(native)");
        g_last_open = msg + 9; /* "kh_mt32: " 접두사 제외, 호스트가 gh_log로 옮겨 적는다 */
        log_line(msg);
    }
    return KH_MT32_OK;
}

} /* namespace */

/* K-109: munt 리버브 단계 저장+열린 신스 적용 (외부 링키지 — 디스패처가 부른다).
 * 단계 0 끔 1 약 2 기본 3 강. 기본(2) = 기존과 같은 소리. 코러스는 munt에 없음. */
int kh_mt32_fx_set(int rev) {
    std::lock_guard<std::recursive_mutex> lk(g_mu); /* K-075 */
    if (rev < 0) rev = 0; if (rev > 3) rev = 3;
    if (rev == g_mrev) return 0;   /* 메뉴 루프 매 프레임 호출 — 바뀔 때만 건드린다 */
    g_mrev = rev;
    kh_mt32_fx_apply_locked();
    return 0;
}

void kh_mt32_set_rate(unsigned freq) {
    std::lock_guard<std::recursive_mutex> lk(g_mu); /* K-075 */
    if (!rate_valid(freq)) return;
    g_rate = freq;
    if (g_ctx != NULL && g_open && freq != g_opened_rate) {
        /* Reopen on the same ROMs at the mixer freq (fluid K-013 lesson:
         * the call happens before audio unpause, no callback race). */
        if (open_at(g_romdir, freq, g_romwant) != KH_MT32_OK) {
            char msg[256];
            snprintf(msg, sizeof msg, "kh_mt32: set_rate %u reopen failed", freq);
            log_line(msg);
        }
    }
}

int kh_mt32_begin(const struct kh_mt32_begin_arg *arg) {
    std::lock_guard<std::recursive_mutex> lk(g_mu); /* K-075 */
    kh_mt32_end();
    std::string d = default_rom_dir(arg ? arg->rom_dir : NULL);
    g_romdir = d;
    g_romwant = (arg && arg->want == 2) ? 2 : 1; /* K-083: 재열림(set_rate)이 같은 선택을 되밟는다 */
    unsigned rate = 0;
    if (rate_valid(g_rate)) rate = g_rate;
    else if (arg && rate_valid(arg->rate)) rate = arg->rate;
    int rc = open_at(d, rate, g_romwant);
    if (rc == KH_MT32_NO_ROM) {
        char msg[512];
        if (g_romwant == 2)
            snprintf(msg, sizeof msg, "kh_mt32: no ROM in %s -> GM fallback (CM-32L ROM이 없어 기본 GM으로 냅니다)",
                     d.c_str());
        else
            snprintf(msg, sizeof msg, "kh_mt32: no ROM in %s -> GM fallback (MT-32 ROM이 없어 기본 GM으로 냅니다)",
                     d.c_str());
        log_line(msg);
    } else if (rc != KH_MT32_OK) {
        log_line("kh_mt32: engine open failed");
        return KH_MT32_FAILED;
    }
    return rc;
}

void kh_mt32_end(void) {
    std::lock_guard<std::recursive_mutex> lk(g_mu); /* K-075 */
    close_synth();
}

int kh_mt32_data(const unsigned char *d, unsigned long n) {
    std::lock_guard<std::recursive_mutex> lk(g_mu); /* K-075 */
    if (d == NULL) return KH_MT32_FAILED;
    int out = 0;
    for (unsigned long i = 0; i < n; ++i) {
        int rc = feed(d[i]);
        if (rc < KH_MT32_OK) return rc;
        out += rc;
    }
    return out;
}

int kh_mt32_byte(unsigned char b) {
    std::lock_guard<std::recursive_mutex> lk(g_mu); /* K-075 */
    return feed(b);
}

void kh_mt32_log_count(void) {
    std::lock_guard<std::recursive_mutex> lk(g_mu); /* K-075 */
    char msg[128];
    snprintf(msg, sizeof msg, "kh_mt32_count bytes=%lu noteon=%lu", g_bytes, g_noteon);
    log_line(msg);
}

/* K-078: 입구 계수 읽기(메인 스레드 10초 틱용). 로그를 찍지 않고 값만 돌려준다. */
void kh_mt32_counters(unsigned long *bytes, unsigned long *noteon) {
    std::lock_guard<std::recursive_mutex> lk(g_mu); /* K-075 */
    if (bytes) *bytes = g_bytes;
    if (noteon) *noteon = g_noteon;
}

/* K-078: 마지막 열기 성공 요약. 성공한 적이 없으면 빈 문자열. */
const char *kh_mt32_last_open_info(void) {
    std::lock_guard<std::recursive_mutex> lk(g_mu); /* K-075 */
    return g_last_open.c_str();
}

int kh_mt32_ready(void) {
    std::lock_guard<std::recursive_mutex> lk(g_mu); /* K-075 */
    return (g_ctx != NULL && g_open) ? KH_MT32_OK : KH_MT32_FAILED;
}

int kh_mt32_noteon(int chan, int key, int vel) {
    std::lock_guard<std::recursive_mutex> lk(g_mu); /* K-075 */
    if (chan < 0 || chan > 15 || key < 0 || key > 127 || vel < 0 || vel > 127) return KH_MT32_FAILED;
    if (vel) g_noteon++;
    return send_msg((unsigned char)(0x90 | chan), (unsigned char)key, (unsigned char)vel, 2);
}

int kh_mt32_noteoff(int chan, int key) {
    std::lock_guard<std::recursive_mutex> lk(g_mu); /* K-075 */
    if (chan < 0 || chan > 15 || key < 0 || key > 127) return KH_MT32_FAILED;
    return send_msg((unsigned char)(0x80 | chan), (unsigned char)key, (unsigned char)64, 2);
}

int kh_mt32_cc(int chan, int ctrl, int val) {
    std::lock_guard<std::recursive_mutex> lk(g_mu); /* K-075 */
    if (chan < 0 || chan > 15 || ctrl < 0 || ctrl > 127 || val < 0 || val > 127) return KH_MT32_FAILED;
    return send_msg((unsigned char)(0xB0 | chan), (unsigned char)ctrl, (unsigned char)val, 2);
}

int kh_mt32_program_change(int chan, int program) {
    std::lock_guard<std::recursive_mutex> lk(g_mu); /* K-075 */
    if (chan < 0 || chan > 15 || program < 0 || program > 127) return KH_MT32_FAILED;
    return send_msg((unsigned char)(0xC0 | chan), (unsigned char)program, 0, 1);
}

int kh_mt32_sysex(const char *data, int len) {
    std::lock_guard<std::recursive_mutex> lk(g_mu); /* K-075 */
    if (data == NULL || len <= 0) return KH_MT32_FAILED;
    if (g_ctx == NULL || !g_open) return KH_MT32_FAILED;
    mt32emu_return_code rc = mt32emu_play_sysex(g_ctx, (const mt32emu_bit8u *)data, (mt32emu_bit32u)len);
    return (rc == MT32EMU_RC_OK) ? 1 : KH_MT32_FAILED;
}

int kh_mt32_vol_set(int v) {
    std::lock_guard<std::recursive_mutex> lk(g_mu); /* K-075 */
    if (v < 0) v = 0;
    if (v > 100) v = 100;
    g_vol = v;
    return g_vol;
}

int kh_mt32_vol_get(void) {
    std::lock_guard<std::recursive_mutex> lk(g_mu); /* K-075 */
    return g_vol;
}

int kh_mt32_render_add_stereo(int16_t *out_lr, int n) {
    std::lock_guard<std::recursive_mutex> lk(g_mu); /* K-075 */
    if (out_lr == NULL || n <= 0) return KH_MT32_FAILED;
    if (g_ctx == NULL || !g_open) return KH_MT32_FAILED; /* synth 없음: 무음 유지 */
    static thread_local float tmp[8192 * 2]; /* interleaved stereo float, 아래에서 chunk (K-075: 스레드별) */
    int done = 0;
    while (done < n) {
        int m = n - done;
        if (m > 8192) m = 8192;
        mt32emu_render_float(g_ctx, tmp, (mt32emu_bit32u)m);
        int v = g_vol;
        if (v < 0) v = 0;
        if (v > 100) v = 100;
        int16_t *o = out_lr + done * 2;
        for (int i = 0; i < m * 2; i++) {
            float f = tmp[i] * 32767.0f;
            int s = (int)(f >= 0.0f ? f + 0.5f : f - 0.5f);
            if (s > 32767) s = 32767;
            if (s < -32768) s = -32768;
            s = (s * v) / 100;
            int t = (int)o[i] + s;
            o[i] = (int16_t)(t > 32767 ? 32767 : t < -32768 ? -32768 : t);
        }
        done += m;
    }
    return KH_MT32_OK;
}

int kh_mt32_all_notes_off(int chan) {
    std::lock_guard<std::recursive_mutex> lk(g_mu); /* K-075 */
    int lo = chan, hi = chan;
    if (chan < 0 || chan > 15) { lo = 0; hi = 15; }
    for (int c = lo; c <= hi; c++) {
        if (send_msg((unsigned char)(0xB0 | c), 123, 0, 2) < KH_MT32_OK) return KH_MT32_FAILED;
    }
    return KH_MT32_OK;
}

int kh_mt32_system_reset(void) {
    std::lock_guard<std::recursive_mutex> lk(g_mu); /* K-075 */
    int lo = 0, hi = 15;
    for (int c = lo; c <= hi; c++) {
        if (send_msg((unsigned char)(0xB0 | c), 121, 0, 2) < KH_MT32_OK) return KH_MT32_FAILED; /* reset controllers */
        if (send_msg((unsigned char)(0xB0 | c), 123, 0, 2) < KH_MT32_OK) return KH_MT32_FAILED; /* all notes off */
    }
    return KH_MT32_OK;
}

/* K-089: 열린 MT-32 액정(munt display state, 20자) — 뒤 공백 제거, 비었으면 "".
 * 닫혀 있으면 "". 표시 전용 읽기(신스 상태 불변). out은 21바이트 이상. */
int kh_mt32_lcd_text(char *out, unsigned n) {
    std::lock_guard<std::recursive_mutex> lk(g_mu); /* K-075 */
    if (!out || n == 0) return KH_MT32_FAILED;
    out[0] = '\0';
    if (g_ctx == NULL || !g_open) return KH_MT32_FAILED;
    char b[32];
    mt32emu_get_display_state(g_ctx, b, (mt32emu_boolean)0);
    size_t k = strlen(b);
    while (k > 0 && (b[k - 1] == ' ' || b[k - 1] == '\t')) k--;
    b[k] = '\0';
    size_t c = 0;
    while (c + 1 < n && b[c]) { out[c] = b[c]; c++; }
    out[c] = '\0';
    return KH_MT32_OK;
}

/* K-088: 열린 MT-32 파트의 현재 음색 이름(munt getPatchName). 파트 0..8,
 * 닫혀 있거나 이름이 없으면 NULL. 표시 전용 읽기(신스 상태 불변). */
const char *kh_mt32_part_patch_name(int part) {
    std::lock_guard<std::recursive_mutex> lk(g_mu); /* K-075 */
    static char nb[9][64];
    if (part < 0 || part > 8) return NULL;
    if (g_ctx == NULL || !g_open) return NULL;
    const char *n = mt32emu_get_patch_name(g_ctx, (mt32emu_bit8u)part);
    if (!n || !n[0]) return NULL;
    size_t k = 0;
    while (k + 1 < sizeof nb[0] && n[k]) { nb[part][k] = n[k]; k++; }
    nb[part][k] = '\0';
    return nb[part];
}

/* K-160: 음원 가져오기용 - ROM 내용으로 종류를 알아낸다 (이름·폴더로 추측하지 않는다) */
extern "C" int kh_mt32_identify(const char *path, char *ctrl, char *pcm, int n) {
    mt32emu_rom_info info; memset(&info, 0, sizeof info);
    if (mt32emu_identify_rom_file(&info, path, NULL) != MT32EMU_RC_OK) return 0;
    snprintf(ctrl, (size_t)n, "%s", info.control_rom_id ? info.control_rom_id : "");
    snprintf(pcm, (size_t)n, "%s", info.pcm_rom_id ? info.pcm_rom_id : "");
    return 1;
}

#endif /* KH_USE_MT32 */
