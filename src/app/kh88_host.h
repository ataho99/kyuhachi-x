/* app/kh88_host.h -- K-358: PC-88 (kh88.dll = QUASI88-libretro) inside Kyuhachi.
 * Active only when game.ini [game] has machine=pc88; otherwise nothing moves.
 * The PC-98 guest stays asleep (boot sector of sti;hlt;jmp) while the 88
 * engine runs on top: its frames replace the PC-98 picture at the drawline
 * sink, its OPN register writes are forwarded (timed, by frame position)
 * to the app's PC-98 YM2608, and app keyboard events go to the 88 engine.
 * Included in gensei_host.cpp after app/boot.h (single translation unit). */
#if defined(_WIN32) || defined(__ANDROID__)
#include <libretro.h>
#include "timer.h"
#include "inout.h"
#if defined(__ANDROID__)
#include <dlfcn.h>
#define KH88_LOAD(p) dlopen((p), RTLD_NOW | RTLD_LOCAL)
#define KH88_SYM(h, n) dlsym((h), (n))
#else
#define KH88_LOAD(p) LoadLibraryA(p)
#define KH88_SYM(h, n) ((void *)GetProcAddress((HMODULE)(h), (n)))
#endif

static void *kh88_dll = NULL;
static bool kh88_active = false;
static uint32_t kh88_crc32(const unsigned char *p, size_t n);   /* K-366: known.ini 대조용 (정의는 아래) */
static void kh88_ud_swap_in(void);   /* K-366: 저장 키에서 유저 디스크로 교체 (정의는 아래) */
static void kh88_ud_restore(const char *why);   /* K-366 */
static int kh88_ud_drive = -1;   /* K-366: userdisk 드라이브 (0=A, 1=B, -1 없음) */
static const char * kh88_sub_mode = "0";   /* K-403: 0 = 디스크 쓸 때만 보조 CPU, 1 = 디스크 쓰는 동안 둘을 같이. 게임별(sub_cpu) */
static KBD_KEYS kh88_ud_savek = KBD_NONE, kh88_ud_loadk = KBD_NONE;   /* K-366: 교체 키 (ini > known.ini) */
static bool kh88_ud_swapped = false, kh88_ud_seen = false;
static unsigned long long kh88_ud_swap_vus = 0, kh88_ud_last_vus = 0;
static unsigned kh88_ud_last_fdc = 0;
static std::string kh88_ud_gamepath[2], kh88_ud_userpath;
static std::string kh88_cur[2];   /* K-404: 지금 두 드라이브에 꽂힌 이미지(전체 경로). 저장 디스크 자동 교체는 안 센다 */
static bool kh88_inited = false;	/* K-362: retro_init 1회만 (deinit↔init 재진입 불가) */
static bool kh88_failed = false;
static std::vector<uint32_t> kh88_px;	/* 640x400 ARGB shadow of the last engine frame */
static unsigned char kh88_keytab[512];
static unsigned char kh88_key_seen[512];   /* K-353: 엔진이 input_state 로 읽은 횟수 */
static unsigned long long kh88_key_down_us[512];   /* K-368: 방향키 짧은 톡의 최소 보임 시간 기준 (눌린 시각) */
static unsigned char kh88_key_pend[512];   /* K-353: 떼기 전에 다시 눌린 횟수 (두 번 누름이 붙지 않게) */
static bool kh88_key_wantup[512];   /* K-353: 떼기가 걸려 있음 (두 프레임 본 뒤에 떼어진다) */
static unsigned kh88_frame_us = 18051;	/* 55.4 Hz frame period in us (updated from av_info) */
static unsigned long long kh88_vus = 0;	/* virtual clock: +1000us per 1ms tick */
static unsigned kh88_acc_us = 0;

/* libretro function pointers */
typedef void (*kh88_pf_setenv_t)(retro_environment_t);
typedef void (*kh88_pf_init_t)(void);
typedef bool (*kh88_pf_load_t)(const struct retro_game_info *);
typedef bool (*kh88_pf_loadsp_t)(unsigned, const struct retro_game_info *, size_t);
typedef void (*kh88_pf_setopn_t)(void (*)(unsigned, int, int, int));
typedef void (*kh88_pf_setbeep_t)(void (*)(unsigned, int));
typedef size_t (*kh88_pf_sersize_t)(void);
typedef bool (*kh88_pf_ser_t)(void *, size_t);
typedef bool (*kh88_pf_unser_t)(const void *, size_t);
typedef int (*kh88_pf_diskins_t)(int, const char *);
typedef const char *(*kh88_pf_diskname_t)(int);
typedef unsigned (*kh88_pf_mainpc_t)(void);
typedef void (*kh88_pf_reset_t)(void);   /* K-364: kh88_poweron_reset */
typedef int (*kh88_pf_insertro_t)(int, const char *, int);   /* K-366: kh88_disk_insert_ro */
typedef int (*kh88_pf_extget_t)(unsigned char *); typedef void (*kh88_pf_extset_t)(const unsigned char *, int); static kh88_pf_extget_t p88_extget = NULL; static kh88_pf_extset_t p88_extset = NULL;   /* K-406 */
typedef unsigned (*kh88_pf_fdccount_t)(int);   /* K-366: kh88_fdc_count(drive) */
static kh88_pf_setenv_t p88_setenv = NULL;
static kh88_pf_init_t p88_init = NULL, p88_deinit = NULL, p88_run = NULL;
static kh88_pf_load_t p88_load = NULL;
static kh88_pf_loadsp_t p88_loadsp = NULL;
static kh88_pf_setopn_t p88_setopn = NULL;
static kh88_pf_setbeep_t p88_setbeep = NULL;
static kh88_pf_init_t p88_unload = NULL;
static kh88_pf_sersize_t p88_sersize = NULL;
static kh88_pf_ser_t p88_ser = NULL;
static kh88_pf_unser_t p88_unser = NULL;
static kh88_pf_diskins_t p88_diskins = NULL;
static kh88_pf_diskname_t p88_diskname = NULL;
static kh88_pf_mainpc_t p88_mainpc = NULL;
static kh88_pf_reset_t p88_hardreset = NULL;   /* K-364 */
static kh88_pf_insertro_t p88_insert_ro = NULL;   /* K-366 */
static kh88_pf_fdccount_t p88_fdccount = NULL;   /* K-366 */
typedef int (*kh88_pf_setkanji_t)(const unsigned char *);   /* K-403 */
static kh88_pf_setkanji_t p88_setkanji = NULL;
static bool kh88_just_loaded = false;
static bool kh88_run_guarded(void)
{
#if defined(_WIN32)
    __try { p88_run(); return true; }
    __except (EXCEPTION_EXECUTE_HANDLER) { gh_log("kh88 run SEH code=0x%08lx", GetExceptionCode()); return false; }
#else
    p88_run(); return true;   /* Android: SEH 없음 — 코어 충돌은 앱 종료로 드러난다 */
#endif
}
static char kh88_romdir[1024] = ".", kh88_savedir[1024] = ".";

static void kh88_a2u8(char *buf, size_t cap)	/* ACP -> UTF-8 (engine file IO is UTF-8) */
{
#if !defined(_WIN32)
    (void)cap; for (char *p = buf; *p; p++) if (*p == '\\') *p = '/';   /* Android: 경로는 UTF-8 그대로, 구분자만 엔진용으로 */
    return;
#else
    int wl = MultiByteToWideChar(CP_ACP, 0, buf, -1, NULL, 0);
    if (wl <= 0) return;
    wchar_t *w = (wchar_t *)malloc((size_t)wl * sizeof(wchar_t));
    if (!w) return;
    MultiByteToWideChar(CP_ACP, 0, buf, -1, w, wl);
    char tmp[1024]; int ml = WideCharToMultiByte(CP_UTF8, 0, w, -1, tmp, sizeof(tmp), NULL, NULL);
    if (ml > 0) snprintf(buf, cap, "%s", tmp);
    free(w);
#endif
}
static int kh88_mode_cache = -1;	/* -1 미정, 0 PC-98, 1 PC-88 (작품당 1회만 판정) */
static bool kh88_bad_media = false;
static bool kh88_pc88_mode(void)
{
    if (!KH_OTHER_MACHINES) return false;   /* K-421: every way to start a game ends here, also a disk that is recognised by its header below */
    if (kh88_mode_cache >= 0) return kh88_mode_cache == 1;
    auto it = gApp.prof_.kv.find("machine");
    if (it != gApp.prof_.kv.end()) {
        std::string v = it->second;
        for (auto & c : v) c = (char)tolower((unsigned char)c);
        kh88_mode_cache = (v == "pc88") ? 1 : 0;
        return kh88_mode_cache == 1;
    }
    /* K-359: machine= 줄이 없으면 부팅 디스크 머리로 판별 (D88 0x1B==0x00 → PC-88) */
    kh88_mode_cache = 0;
    if (gApp.prof_.disk[0] && *gApp.prof_.disk[0]) {
        std::string path = gApp.prof_.imgdir + "\\" + gApp.prof_.disk[0];
        prof::ImgInfo ii = prof::probe(path);
        if (ii.fmt == prof::F_D88) {
            if (ii.media == 0x00) { kh88_mode_cache = 1; gh_log("kh88 auto-detect: PC-88 (D88 2D) %s", path.c_str()); }
            else if (ii.media != 0x10 && ii.media != 0x20 && ii.media != 0x30 && ii.media != 0x40) kh88_bad_media = true;
        }
    }
    return kh88_mode_cache == 1;
}
static void kh88_log(enum retro_log_level level, const char *fmt, ...)
{
    char buf[1024]; va_list ap; va_start(ap, fmt); vsnprintf(buf, sizeof(buf), fmt, ap); va_end(ap);
    gh_log("kh88 L%d %s", (int)level, buf);
}
static void kh88_video(const void *data, unsigned w, unsigned h, size_t pitch)
{
    if (!data || w == 0 || h == 0) return;
    { static unsigned vc_ = 0; if ((vc_++ % 300) == 0) { long nz_ = 0; const uint16_t *p_ = (const uint16_t *)data; for (unsigned i_ = 0; i_ < w * h; i_++) if (p_[i_]) nz_++; gh_log("kh88 video #%u %ux%u pitch=%u nonzero=%ld active=%d", vc_, w, h, (unsigned)pitch, nz_, (int)kh88_active); } }
    if (kh88_px.empty()) kh88_px.assign(640 * 400, 0);
    const uint16_t *src = (const uint16_t *)data;
    for (unsigned y = 0; y < h && y < 400; y++) {
        const uint16_t *row = (const uint16_t *)((const unsigned char *)src + (size_t)y * pitch);
        uint32_t *dst = &kh88_px[(size_t)y * 640];
        unsigned lim = w < 640 ? w : 640;
        for (unsigned x = 0; x < lim; x++) {
            uint16_t v = row[x];
            unsigned r = ((v >> 11) & 31) * 255 / 31, g = ((v >> 5) & 63) * 255 / 63, b = (v & 31) * 255 / 31;
            dst[x] = 0xFF000000u | (r << 16) | (g << 8) | b;
        }
    }
}
static size_t kh88_audio_batch(const int16_t *data, size_t frames) { (void)data; return frames; }
static unsigned kh88_poll_count = 0;
static void kh88_poll(void) { kh88_poll_count++; }	/* state is read on demand in kh88_input_state */
static int16_t kh88_input_state(unsigned port, unsigned device, unsigned index, unsigned id)
{
    (void)port; (void)index;
    if (device == RETRO_DEVICE_KEYBOARD && id < 512) { if (kh88_keytab[id]) { if (kh88_key_seen[id] < 250) kh88_key_seen[id]++; return 1; } return 0; }   /* K-353: 엔진이 읽은 횟수를 센다 */
    return 0;
}
static bool kh88_environ(unsigned cmd, void *data)
{
    switch (cmd) {
    case RETRO_ENVIRONMENT_GET_CORE_ASSETS_DIRECTORY: *(const char **)data = kh88_romdir; return true;
    case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY: *(const char **)data = kh88_romdir; return true;
    case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY: *(const char **)data = kh88_savedir; return true;
    case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT: return true;
    case RETRO_ENVIRONMENT_SET_GEOMETRY: return true;
    case RETRO_ENVIRONMENT_SET_SYSTEM_AV_INFO: return true;
    case RETRO_ENVIRONMENT_SET_VARIABLES:
    case RETRO_ENVIRONMENT_SET_CORE_OPTIONS_V2:
    case RETRO_ENVIRONMENT_SET_CORE_OPTIONS_DISPLAY:
    case RETRO_ENVIRONMENT_SET_SUBSYSTEM_INFO:
    case RETRO_ENVIRONMENT_SET_SERIALIZATION_QUIRKS:
    case RETRO_ENVIRONMENT_SET_INPUT_DESCRIPTORS:
    case RETRO_ENVIRONMENT_SET_CONTROLLER_INFO:
    case RETRO_ENVIRONMENT_SET_SUPPORT_NO_GAME: {
        if (cmd == RETRO_ENVIRONMENT_SET_SUPPORT_NO_GAME && data) *(bool *)data = true;
        return true; }
    case RETRO_ENVIRONMENT_GET_VARIABLE: { struct retro_variable *v = (struct retro_variable *)data; if (v->key && !strcmp(v->key, "q88_save_to_disk_image")) { v->value = "enabled"; return true; } if (v->key && !strcmp(v->key, "q88_sub_cpu_mode")) { v->value = kh88_sub_mode; return true; }   /* K-403 */   /* K-365: 쓰기는 .srm이 아니라 디스크 이미지( USER.d88 )에 직접 */
        v->value = NULL; return false; }
    case RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE: *(bool *)data = false; return true;
    case RETRO_ENVIRONMENT_GET_CAN_DUPE: *(bool *)data = true; return true;
    case RETRO_ENVIRONMENT_GET_CORE_OPTIONS_VERSION: *(unsigned int *)data = 0; return true;
    case RETRO_ENVIRONMENT_GET_LOG_INTERFACE: ((struct retro_log_callback *)data)->log = kh88_log; return true;
    case RETRO_ENVIRONMENT_SET_KEYBOARD_CALLBACK: return true;
    default: return false;
    }
}
/* ---- timed OPN/beep write queue (engine frame -> next frame, by pos) ---- */
struct Kh88W { unsigned long long due_us; int bank; int reg; int val; };
static std::vector<Kh88W> kh88_queue;
static size_t kh88_qhead = 0;
static int kh88_bank = 0;
static unsigned long long kh88_frame_due0 = 0;
static void kh88_opn_capture(unsigned pos, int bank, int reg, int val)
{
    Kh88W w; w.due_us = kh88_frame_due0 + kh88_frame_us + (unsigned long long)((unsigned long long)pos * kh88_frame_us / 65535ull);
    w.bank = bank; w.reg = reg; w.val = val;
    kh88_queue.push_back(w);
}
static void kh88_beep_capture(unsigned pos, int val)
{
    Kh88W w; w.due_us = kh88_frame_due0 + kh88_frame_us + (unsigned long long)((unsigned long long)pos * kh88_frame_us / 65535ull);
    w.bank = 3; w.reg = 0; w.val = val;
    kh88_queue.push_back(w);
}
static void kh88_beep_apply(int val)
{
    /* PC-98 speaker gate sits in port 62h bit2 in DOSBox-X's PC98 model;
     * read-modify-write so other bits of the sleeping machine stay put. */
    unsigned cur = IO_ReadB(0x62);
    unsigned nv = (cur & ~0x04u) | ((val & 0x20) ? 0x04u : 0u);
    if (nv != cur) IO_WriteB(0x62, nv);
}
static unsigned char kh88_shadow[2][256];	/* K-359: FM register shadow per bank (state save replay) */
static unsigned char kh88_shadow2[256];	/* K-359: ADPCM register shadow */
static void kh88_apply_w(const Kh88W & w)
{
    if (w.bank == 3) { kh88_beep_apply(w.val); return; }
    if (w.bank == 2) {	/* ADPCM registers land in YM2608 bank1 0x00..0x10 */
        kh88_shadow2[w.reg & 0xFF] = (unsigned char)(w.val & 0xFF);
        IO_WriteB(0x18C, (unsigned)w.reg); IO_WriteB(0x18E, (unsigned)(w.val & 0xFF)); return;
    }
    if (w.reg == 0x29) { kh88_bank = w.val & 1; return; }	/* bank switch stays host-side */
    if (w.reg == 0x24 || w.reg == 0x25 || w.reg == 0x26) return;	/* timers live in the engine */
    int val = w.val & 0xFF;
    if (w.reg == 0x27) val &= 0xC0;
    kh88_shadow[kh88_bank][w.reg & 0xFF] = (unsigned char)val;
    IO_WriteB(kh88_bank ? 0x18C : 0x188, (unsigned)w.reg);
    IO_WriteB(kh88_bank ? 0x18E : 0x18A, (unsigned)val);
}
static void kh88_drain_queue(void)
{
    while (kh88_qhead < kh88_queue.size() && kh88_queue[kh88_qhead].due_us <= kh88_vus) kh88_apply_w(kh88_queue[kh88_qhead++]);
    if (kh88_qhead > 4096) { kh88_queue.erase(kh88_queue.begin(), kh88_queue.begin() + (long)kh88_qhead); kh88_qhead = 0; }
}
static unsigned long long kh88_emu_frames = 0;
/* K-353: 짧게 눌렀다 뗀 키는 엔진이 두 프레임 볼 때까지 떼지 않는다. 프레임 사이에 눌렀다 떼면 종전에는 안 보인 채로 덮였다 */
static bool kh88_dir_rc(int rc) { return rc == RETROK_UP || rc == RETROK_DOWN || rc == RETROK_LEFT || rc == RETROK_RIGHT || (rc >= RETROK_KP0 && rc <= RETROK_KP9); }   /* K-368: 방향키(화살표·숫자판) */
static void kh88_keytab_tick(void)
{
    for (int rc = 0; rc < 512; rc++) {
        if (!kh88_keytab[rc]) continue;
        const int need_ = kh88_dir_rc(rc) ? 3 : 6;   /* K-368: 방향키는 세 번 볼 때까지만 잡아 둔다 (톡 한 번 = 한 걸음쯤). 여섯 번은 톡 한 번에 두 칸 가까이 갔다. 나머지 글쇠는 K-353과 같이 여섯 번 (게스트 대기 주기). 방향키도 같은 버퍼를 프레임마다 읽으므로 세 번이면 게스트 주기가 한 번은 닿는다 */
        if (kh88_key_wantup[rc] && kh88_key_seen[rc] >= need_) {   /* kh88_key_seen 은 엔진이 input_state 로 읽은 횟수 */
            if (kh88_key_pend[rc] > 0) { kh88_key_pend[rc]--; kh88_key_seen[rc] = 0; }   /* 줄 선 다음 누름 계속 */
            else { kh88_keytab[rc] = 0; kh88_key_wantup[rc] = false; kh88_key_seen[rc] = 0; }
        }
    }
}
static void kh88_tick1ms(void)
{
    if (!kh88_active) return;
    static bool was_menu = false;
    const bool mo = gApp.menu_open || gApp.menupause_on;	/* K-359: headless --menupause window counts as menu open */
    if (mo && !was_menu) gh_log("kh88 MENU-FREEZE start frames=%llu", kh88_emu_frames);
    if (!mo && was_menu) gh_log("kh88 MENU-FREEZE end frames=%llu", kh88_emu_frames);
    was_menu = mo;
    if (mo) return;	/* K-359: menu open -> engine and its sound queue stay frozen */
    kh88_vus += 1000;
    kh88_acc_us += 1000;
    while (kh88_acc_us >= kh88_frame_us) {
        kh88_acc_us -= kh88_frame_us;
        kh88_frame_due0 = kh88_vus;
        if (kh88_just_loaded) { gh_log("kh88 post-load run #%llu mainPC=%04X", kh88_emu_frames, p88_mainpc ? p88_mainpc() : 0xFFFFu); }
        if (!kh88_run_guarded()) { kh88_active = false; gh_log("kh88 engine stopped after SEH (post-load=%d)", (int)kh88_just_loaded); return; }
        kh88_emu_frames++;
        kh88_keytab_tick();   /* K-353 */
        if (kh88_just_loaded && kh88_emu_frames % 60 == 0) kh88_just_loaded = false;
    }
    kh88_drain_queue();
    if (kh88_ud_swapped && p88_fdccount) {   /* K-366: 드라이브가 조용하면 게임 디스크로 되돌린다 */
        unsigned fc_ = p88_fdccount(kh88_ud_drive);
        if (fc_ != kh88_ud_last_fdc) { kh88_ud_last_fdc = fc_; kh88_ud_seen = true; kh88_ud_last_vus = kh88_vus; }
        else if (kh88_ud_seen && kh88_vus - kh88_ud_last_vus >= 2000000ULL) kh88_ud_restore("quiet 2s");   /* kh88_vus 는 µs — 2초 */
        else if (kh88_vus - kh88_ud_swap_vus >= 60000000ULL) kh88_ud_restore("timeout 60s (cancel?)");   /* 60초 */
    }
}
/* ---- keyboard: app KBD_* -> libretro RETROK ids (88 engine input) ---- */
/* K-409: KBD_KEYS runs in keyboard order (q w e ... a s d ... z x c), not a b c. Counting from KBD_a gave the wrong letter (D typed c) and nothing at all for q-p. */
static const KBD_KEYS KH88_AZ[26] = { KBD_a, KBD_b, KBD_c, KBD_d, KBD_e, KBD_f, KBD_g, KBD_h, KBD_i, KBD_j, KBD_k, KBD_l, KBD_m, KBD_n, KBD_o, KBD_p, KBD_q, KBD_r, KBD_s, KBD_t, KBD_u, KBD_v, KBD_w, KBD_x, KBD_y, KBD_z };
static int kh88_kbd_map(KBD_KEYS kk)
{
    for (int i = 0; i < 26; i++) if (KH88_AZ[i] == kk) return RETROK_a + i;
    if (kk >= KBD_1 && kk <= KBD_9) return RETROK_1 + (int)(kk - KBD_1);
    if (kk == KBD_0) return RETROK_0;
    if (kk >= KBD_kp1 && kk <= KBD_kp9) return RETROK_KP1 + (int)(kk - KBD_kp1);
    if (kk == KBD_kp0) return RETROK_KP0;
    switch (kk) {
    case KBD_enter: return RETROK_RETURN;
    case KBD_esc: return RETROK_ESCAPE;
    case KBD_backspace: return RETROK_BACKSPACE;
    case KBD_tab: return RETROK_TAB;
    case KBD_space: return RETROK_SPACE;
    case KBD_up: return RETROK_KP8;	/* K-359: pad cross (and arrows) drive the tenkey, like the engine's own pad map */
    case KBD_down: return RETROK_KP2;
    case KBD_left: return RETROK_KP4;
    case KBD_right: return RETROK_KP6;
    case KBD_insert: return RETROK_INSERT;
    case KBD_delete: return RETROK_DELETE;
    case KBD_home: return RETROK_HOME;
    case KBD_end: return RETROK_END;	/* PC88 HELP reads END in the engine map */
    case KBD_help: return RETROK_END;
    case KBD_pageup: return RETROK_PAGEUP;
    case KBD_pagedown: return RETROK_PAGEDOWN;
    case KBD_capslock: return RETROK_CAPSLOCK;
    case KBD_leftshift: return RETROK_LSHIFT;
    case KBD_rightshift: return RETROK_RSHIFT;
    case KBD_leftctrl: return RETROK_LCTRL;
    case KBD_rightctrl: return RETROK_RCTRL;
    case KBD_leftalt: return RETROK_LALT;	/* PC88 GRPH */
    case KBD_rightalt: return RETROK_RALT;	/* PC88 ZENKAKU */
    case KBD_kana: return RETROK_LSUPER;	/* PC88 KANA */
    case KBD_stop: return RETROK_BREAK;	/* PC88 STOP */
    case KBD_copy: return RETROK_PRINT;	/* PC88 COPY */
    case KBD_minus: return RETROK_MINUS;
    case KBD_equals: return RETROK_EQUALS;
    case KBD_leftbracket: return RETROK_LEFTBRACKET;
    case KBD_rightbracket: return RETROK_RIGHTBRACKET;
    case KBD_semicolon: return RETROK_SEMICOLON;
    case KBD_quote: return RETROK_QUOTE;
    case KBD_comma: return RETROK_COMMA;
    case KBD_period: return RETROK_PERIOD;
    case KBD_slash: return RETROK_SLASH;
    case KBD_backslash: return RETROK_BACKSLASH;
    case KBD_grave: return RETROK_BACKQUOTE;
    case KBD_kpdivide: return RETROK_KP_DIVIDE;
    case KBD_kpmultiply: return RETROK_KP_MULTIPLY;
    case KBD_kpminus: return RETROK_KP_MINUS;
    case KBD_kpplus: return RETROK_KP_PLUS;
    case KBD_kpenter: return RETROK_KP_ENTER;
    case KBD_kpperiod: return RETROK_KP_PERIOD;
    case KBD_kpequals: return RETROK_KP_EQUALS;
    case KBD_f1: case KBD_f2: case KBD_f3: case KBD_f4: case KBD_f5:
    case KBD_f6: case KBD_f7: case KBD_f8: case KBD_f9: case KBD_f10:
        return RETROK_F1 + (int)(kk - KBD_f1);
    default: return -1;
    }
}
static void gh_kb_addkey(KBD_KEYS kk, bool d)
{
    if (kh88_active) { if (d && kh88_ud_drive >= 0 && (kk == kh88_ud_savek || kk == kh88_ud_loadk)) kh88_ud_swap_in();   /* K-366: 저장/불러오기 키에서 유저 디스크로 */
        int rc = kh88_kbd_map(kk);
        if (rc >= 0 && rc < 512) {   /* K-353: 바로 덮어쓰지 않고 두 프레임 본 뒤에 떼어지게 걸어 둔다 */
            if (d) { if (!kh88_keytab[rc]) { kh88_keytab[rc] = 1; kh88_key_seen[rc] = 0; kh88_key_wantup[rc] = false; kh88_key_down_us[rc] = kh88_vus; }   /* K-368 */
                     else if (kh88_key_wantup[rc]) { kh88_key_pend[rc]++; kh88_key_wantup[rc] = false; kh88_key_down_us[rc] = kh88_vus; } }   /* K-368: 줄 선 다음 누름도 새로 잰다 */
            else if (kh88_keytab[rc]) kh88_key_wantup[rc] = true;
        }
        return; }
    KEYBOARD_AddKey(kk, d);
}
/* ---- video sink hook (declared before video_sink.h in gensei_host.cpp) ---- */
static bool kh88_drawline_apply(const void *src)
{
    (void)src;
    if (!kh88_active || kh88_px.empty()) return false;
    if (gApp.cury < 0 || gApp.cury >= gApp.fbh || gApp.fbw <= 0) return false;
    unsigned y = (unsigned)gApp.cury;
    unsigned sy = y * 400u / (unsigned)gApp.fbh;
    if (sy >= 400) return false;
    uint32_t *dst = &gApp.fb[(size_t)y * (size_t)gApp.fbw];
    const uint32_t *srow = &kh88_px[(size_t)sy * 640];
    if (gApp.fbw == 640) memcpy(dst, srow, 640 * 4);
    else for (int x = 0; x < gApp.fbw; x++) dst[x] = srow[(unsigned)x * 640u / (unsigned)gApp.fbw];
    return true;
}
/* ---- sleep boot image for the PC-98 guest (1.2MB D88, sti;hlt;jmp) ---- */
static bool kh88_make_sleep_image(const std::string & path)
{
    FILE * f = fopen(path.c_str(), "wb");
    if (!f) return false;
    static const unsigned char hdrsect[16] = { 0,0,1,3, 8,0, 1,0, 0,0, 0,0,0, 0, 0,4 };	/* D88SEC: C0 H0 R1 N=3(1024) count8 mfm1 size1024 */
    unsigned char head[0x2B0]; memset(head, 0, sizeof(head));
    memcpy(head, "KH88SLEEP", 9);
    head[0x1B] = 0x20;	/* 2HD */
    const unsigned nfats = 77 * 2;
    const unsigned trackbytes = 8 * (16 + 1024);
    unsigned total = sizeof(head) + nfats * trackbytes;
    memcpy(head + 0x1C, &total, 4);
    for (unsigned t = 0; t < nfats; t++) { unsigned off = sizeof(head) + t * trackbytes; memcpy(head + 0x20 + t * 4, &off, 4); }
    bool ok = fwrite(head, 1, sizeof(head), f) == sizeof(head);
    static unsigned char zeros[1024]; static unsigned char sec[1040];
    for (unsigned t = 0; ok && t < nfats; t++) {
        unsigned c = t / 2, h = t % 2;
        for (unsigned s = 1; ok && s <= 8; s++) {
            memcpy(sec, hdrsect, 16); sec[0] = (unsigned char)c; sec[1] = (unsigned char)h; sec[2] = (unsigned char)s;
            memset(sec + 16, 0, 1024);
            if (c == 0 && h == 0 && s == 1) { sec[16] = 0xFB; sec[17] = 0xF4; sec[18] = 0xEB; sec[19] = 0xFD; }	/* sti; hlt; jmp hlt */
            ok = fwrite(sec, 1, 1040, f) == 1040;
        }
    }
    if (fclose(f) != 0) ok = false;
    (void)zeros;
    gh_log("kh88 sleep image: %s (%s, %u bytes)", path.c_str(), ok ? "OK" : "FAIL", total);
    return ok;
}
static bool kh88_attach_sleep(int idx)
{
    std::string dd = gh_disk_dir();
    plat::mkdir(gApp.savedir.c_str()); plat::mkdir((gApp.savedir + "\\" + std::string(gApp.prof_.id ? gApp.prof_.id : "x")).c_str()); plat::mkdir(dd.c_str());
    std::string path = dd + "\\kh88_sleep.d88";
    if (!plat::exists(path.c_str())) { if (!kh88_make_sleep_image(path)) return false; }
    FILE * f = fopen(path.c_str(), "rb+");
    if (!f) f = fopen(path.c_str(), "rb");
    if (!f) { gh_log("kh88 sleep image open fail: %s", path.c_str()); return false; }
    fseeko64(f, 0, SEEK_END); uint64_t sz = (uint64_t)ftello64(f); fseeko64(f, 0, SEEK_SET);
    imageDisk * img = new imageDiskD88(f, "kh88_sleep.d88", (uint32_t)(sz / 1024ull), false);
    imageDiskList[idx] = img; imageDiskChange[idx] = true; img->Addref();
    if (idx <= 1) FDC_AssignINT13Disk((unsigned char)idx);
    gh_log("kh88 sleep attach[%d]: %s", idx, path.c_str());
    return true;
}
static std::string kh88_find_romdir(void)
{
    std::string cand[4];
    cand[0] = gApp.exedir + "/res/pc88";   /* K-360: '/' 는 양쪽에서 열리고, 안드로이드 풀기 위치와 같다 */
    cand[1] = gApp.exedir + "/kha/pc88";
    cand[2] = gApp.exedir + "/pc88";
    cand[3] = "res/pc88";
    for (auto & c : cand) if (plat::exists((c + "/N88.ROM").c_str())) return c;
    return cand[0];
}
/* K-361 step 3: blank 2D user disk (40 cyl x 2 head x 16 sec x 256B, "USER DISK" name, E5 fill) */
static bool kh88_make_user_disk(const std::string & path)
{
    FILE * f = fopen(path.c_str(), "wb");
    if (!f) return false;
    unsigned char head[0x2B0]; memset(head, 0, sizeof(head));
    memcpy(head, "USER DISK", 9);
    const unsigned tb = 16 * (16 + 256);
    unsigned total = 0x2B0 + 80 * tb;
    memcpy(head + 0x1C, &total, 4);
    for (unsigned t = 0; t < 80; t++) { unsigned off = 0x2B0 + t * tb; memcpy(head + 0x20 + t * 4, &off, 4); }
    bool ok = fwrite(head, 1, sizeof(head), f) == sizeof(head);
    unsigned char sec[16 + 256];
    for (unsigned t = 0; ok && t < 80; t++) {
        for (unsigned s = 1; s <= 16; s++) {
            memset(sec, 0, sizeof(sec)); sec[0] = (unsigned char)(t / 2); sec[1] = (unsigned char)(t % 2); sec[2] = (unsigned char)s; sec[3] = 1;
            sec[4] = 16; sec[5] = 0; sec[6] = 0; sec[7] = 0; sec[8] = 0; sec[14] = 0; sec[15] = 1;	/* sectors=16, size=256 LE */
            memset(sec + 16, 0xE5, 256);
            ok = fwrite(sec, 1, sizeof(sec), f) == sizeof(sec);
            if (!ok) break;
        }
    }
    if (fclose(f) != 0) ok = false;
    gh_log("kh88 USER disk: %s (%s, %u bytes)", path.c_str(), ok ? "created" : "FAIL", total);
    return ok;
}
static std::string kh88_ensure_user_disk(void)
{
    std::string dd = gh_disk_dir();
    plat::mkdir(gApp.savedir.c_str()); plat::mkdir((gApp.savedir + "\\" + std::string(gApp.prof_.id ? gApp.prof_.id : "x")).c_str()); plat::mkdir(dd.c_str());
    std::string path = dd + "\\USER.d88";
    if (plat::absent(path)) {   /* K-409: 정말 없을 때만, 옆에 다 만든 뒤 놓는다 */
        const std::string t = path + ".tmp"; if (!kh88_make_user_disk(t) || !plat::absent(path) || !plat::move_file(t, path)) { plat::remove_file(t.c_str()); return std::string(); } }
    return path;
}
/* ---- K-366: 유저 디스크(userdisk) — 게임 디스크는 쓰기 막음, 저장/불러오기 키에서 USER.d88로 교체 ---- */
static KBD_KEYS kh88_ud_parse_key(const std::string & s_)
{
    std::string s = s_; for (auto & c : s) c = (char)tolower((unsigned char)c);
    size_t b = s.find_first_not_of(" \t\r\n"), e = s.find_last_not_of(" \t\r\n");
    if (b == std::string::npos) return KBD_NONE; s = s.substr(b, e - b + 1);
    if (s.size() == 2 && s[0] == 'f' && s[1] >= '1' && s[1] <= '9') return (KBD_KEYS)(KBD_f1 + (s[1] - '1'));
    if (s == "f10") return KBD_f10;
    if (s == "space") return KBD_space;
    if (s == "enter" || s == "return") return KBD_enter;
    if (s == "esc") return KBD_esc;
    if (s.size() == 1 && s[0] >= 'a' && s[0] <= 'z') return KH88_AZ[s[0] - 'a'];
    if (s.size() == 1 && s[0] >= '0' && s[0] <= '9') return s[0] == '0' ? KBD_0 : (KBD_KEYS)(KBD_1 + (s[0] - '1'));   /* KBD_0 은 숫자 행 0 — kp0 아님(주석) */
    return KBD_NONE;
}
/* K-409: when the work copy could not be made, gh_workpath gives back the user's own file. The 88 engine opens what it gets for writing, so such a disk goes in write-protected and the player is told. */
static bool kh88_is_orig(const std::string & full) { return !full.empty() && aw::norm_path(aw::dir_of(full)) == aw::norm_path(gApp.imgdir); }
static bool kh88_ud_insert(int drive, const std::string & path_acp, bool ro)
{
    if (kh88_is_orig(path_acp)) ro = true;
    if (path_acp.empty()) return false;
    char u8[1024]; snprintf(u8, sizeof(u8), "%s", path_acp.c_str()); kh88_a2u8(u8, sizeof(u8));
    int ok = 0;
    if (p88_insert_ro) ok = p88_insert_ro(drive, u8, ro ? 1 : 0);
    else if (p88_diskins) ok = p88_diskins(drive, u8);
    gh_log("kh88 userdisk insert drive=%c ro=%d path=%s -> %d", drive ? 'B' : 'A', (int)ro, u8, ok);
    return ok != 0;
}
static void kh88_ud_swap_in(void)
{
    if (kh88_ud_swapped || kh88_ud_drive < 0 || kh88_ud_userpath.empty()) return;
    if (!kh88_ud_insert(kh88_ud_drive, kh88_ud_userpath, false)) return;
    kh88_ud_swapped = true; kh88_ud_seen = false;
    kh88_ud_swap_vus = kh88_vus; kh88_ud_last_vus = kh88_vus;
    kh88_ud_last_fdc = p88_fdccount ? p88_fdccount(kh88_ud_drive) : 0;
    gh_osd(phr_(kh88_ud_drive ? "저장 디스크를 드라이브 2에 넣었습니다" : "저장 디스크를 드라이브 1에 넣었습니다"), 3000);
    gh_log("kh88 userdisk swapped in drive %c (USER.d88)", kh88_ud_drive ? 'B' : 'A');
}
static void kh88_ud_restore(const char *why)
{
    if (!kh88_ud_swapped || kh88_ud_drive < 0) return;
    const std::string & gp = kh88_ud_gamepath[kh88_ud_drive];
    bool ok = !gp.empty() && kh88_ud_insert(kh88_ud_drive, gp, true);
    kh88_ud_swapped = false;
    gh_log("kh88 userdisk restored drive %c to game disk (%s): %s", kh88_ud_drive ? 'B' : 'A', why, ok ? "OK" : "FAIL");
}
/* known.ini: 섹션은 디스크 crc32(8자리 hex), 값은 userdisk_keys=save,load. 없으면 false. */
static bool kh88_known_lookup_str(const std::string & diskpath, std::string & sk, std::string & lk, const char * key = "userdisk_keys")   /* K-403: key */
{
    FILE * f = fopen(diskpath.c_str(), "rb"); if (!f) return false;
    std::vector<uint8_t> buf; std::vector<uint8_t> chunk(65536); size_t n_;   /* K-353: 스택 배열 64KB는 목록 빌드에서 스택 초과 - 힙으로 */
    while ((n_ = fread(chunk.data(), 1, chunk.size(), f)) > 0) buf.insert(buf.end(), chunk.data(), chunk.data() + n_);
    fclose(f);
    char hex[16]; snprintf(hex, sizeof hex, "%08X", kh88_crc32(buf.data(), buf.size()));
    std::string ini = kh88_find_romdir() + "/known.ini";
    FILE * g = fopen(ini.c_str(), "rb"); if (!g) return false;
    char line[512]; bool insec = false; bool found = false;
    while (fgets(line, sizeof line, g)) {
        std::string s = line; while (!s.empty() && (s.back() == '\n' || s.back() == '\r' || s.back() == ' ' || s.back() == '\t')) s.pop_back();
        size_t b = s.find_first_not_of(" \t"); if (b == std::string::npos || s[b] == ';' || s[b] == '#') continue; s = s.substr(b);
        if (s[0] == '[') { insec = (s.find(hex) != std::string::npos); continue; }
        if (!insec) continue;
        size_t eq = s.find('='); if (eq == std::string::npos) continue;
        std::string k = s.substr(0, eq); while (!k.empty() && k.back() == ' ') k.pop_back();
        if (k != key) continue;
        std::string v = s.substr(eq + 1); size_t cm = v.find(',');
        sk = cm == std::string::npos ? v : v.substr(0, cm);
        lk = cm == std::string::npos ? std::string() : v.substr(cm + 1);
        found = true; break;
    }
    fclose(g); gh_log("kh88 known lookup: %s crc=%s ini=%s found=%d sk=%s lk=%s", diskpath.c_str(), hex, ini.c_str(), (int)found, sk.c_str(), lk.c_str());   /* K-366 diag */
    return found;
}
static bool kh88_known_lookup(const std::string & diskpath, KBD_KEYS & sk, KBD_KEYS & lk)
{
    std::string s1, s2; if (!kh88_known_lookup_str(diskpath, s1, s2)) return false;
    sk = kh88_ud_parse_key(s1); lk = kh88_ud_parse_key(s2); return sk != KBD_NONE;
}
/* 프로필(또는 현재 프로필)의 디스크로 known.ini 를 대조하는 공용 진입점 (인포·패드 공용) */
static bool kh88_known_for_profile(const GProfile & p, KBD_KEYS & sk, KBD_KEYS & lk)
{
    if (p.disk[0]) { std::string orig = p.imgdir + "\\" + p.disk[0]; size_t bs = orig.find_last_of("\\/"); std::string work = gh_disk_dir() + "\\" + (bs == std::string::npos ? orig : orig.substr(bs + 1)); if (kh88_known_lookup(plat::exists(work.c_str()) ? work : orig, sk, lk)) return true; }
    if (p.disk[1]) { std::string orig = p.imgdir + "\\" + p.disk[1]; size_t bs = orig.find_last_of("\\/"); std::string work = gh_disk_dir() + "\\" + (bs == std::string::npos ? orig : orig.substr(bs + 1)); if (kh88_known_lookup(plat::exists(work.c_str()) ? work : orig, sk, lk)) return true; }
    return false;
}
static void kh88_ud_resolve_keys(void)
{
    kh88_ud_savek = kh88_ud_loadk = KBD_NONE;
    auto it = gApp.prof_.kv.find("userdisk_keys");   /* 손으로 적은 것이 먼저 */
    if (it != gApp.prof_.kv.end() && !it->second.empty()) {
        size_t cm = it->second.find(',');
        kh88_ud_savek = kh88_ud_parse_key(it->second.substr(0, cm));
        if (cm != std::string::npos) kh88_ud_loadk = kh88_ud_parse_key(it->second.substr(cm + 1));
        if (kh88_ud_savek != KBD_NONE) return;
    }
    kh88_known_for_profile(gApp.prof_, kh88_ud_savek, kh88_ud_loadk);
}
static void kh88_ud_setup(void)   /* start88 에서 로드 직후: 드라이브 결정 + 게임 디스크 쓰기 막음 */
{
    kh88_ud_drive = -1; kh88_ud_swapped = false; kh88_ud_seen = false;
    auto it = gApp.prof_.kv.find("userdisk");
    if (it == gApp.prof_.kv.end() || it->second.empty()) return;
    std::string v = it->second; for (auto & c : v) c = (char)tolower((unsigned char)c);
    if (v == "b" || v == "2") kh88_ud_drive = 1; else if (v == "a" || v == "1") kh88_ud_drive = 0; else return;
    kh88_ud_resolve_keys();
    kh88_ud_userpath = kh88_ensure_user_disk();
    for (int i = 0; i < 2; i++) if (!kh88_ud_gamepath[i].empty()) kh88_ud_insert(i, kh88_ud_gamepath[i], true);   /* 게임 디스크는 읽기 전용으로 */
    gh_log("kh88 userdisk mode drive=%c savek=%d loadk=%d user=%s", kh88_ud_drive ? 'B' : 'A', (int)kh88_ud_savek, (int)kh88_ud_loadk, kh88_ud_userpath.c_str());
}
static bool kh88_menu_swap(int drive, const char *path_acp);	/* defined below */
/* ---- K-403: 게임 옆 한글 글꼴 <부팅 디스크 이름>.f88 ----
 * 내용 = KANJI1 에 덮는 IPS 조각, 또는 128KB 통짜. 진짜 롬이 없으므로 바탕은 비우고
 * 숫자 · 영문 · 기호(JIS 1~7구)와 반각만 앱 글꼴로 채운 뒤 조각을 얹는다. 그 게임에만 쓰고 파일은 읽기만 한다. */
static void kh88_f88_base(std::vector<unsigned char> & rom)
{
    std::string fp = gApp.exedir + "/res/fonts/kyuhachi_font.bmp";
    std::vector<uint8_t> b;
    FILE * f = fopen(fp.c_str(), "rb");
    if (f) { b.resize(524350); size_t n = fread(b.data(), 1, b.size(), f); b.resize(n); fclose(f); }
    if (b.size() != 524350 || b[0] != 'B' || b[1] != 'M') { gh_log("kh88 f88: base font missing (%s)", fp.c_str()); return; }
    auto row = [&](unsigned col, unsigned cell, unsigned y) { return &b[62 + (2047 - (cell * 16 + y)) * 256 + col]; };   /* 1bpp 아래부터, 0 = 획 */
    for (unsigned h = 0x21; h <= 0x27; h++) for (unsigned l = 0x21; l <= 0x7E; l++) {
        unsigned a = ((l & 0x1F) << 4) | ((h & 7) << 9) | ((l & 0x60) << 7);
        for (unsigned y = 0; y < 16; y++) { const uint8_t * s = row((h - 0x20) * 2, l, y); rom[(a + y) * 2] = (unsigned char)~s[0]; rom[(a + y) * 2 + 1] = (unsigned char)~s[1]; }
    }
    for (unsigned c = 0x20; c < 0x7F; c++) for (unsigned y = 0; y < 16; y++) rom[c * 16 + y] = (unsigned char)~row(0, c, y)[0];   /* 반각 8x16 */
}
static bool kh88_f88_patch(std::vector<unsigned char> & rom, const std::vector<unsigned char> & d)
{
    if (d.size() == rom.size()) { rom = d; return true; }
    if (d.size() < 8 || memcmp(d.data(), "PATCH", 5)) return false;
    /* 조각은 원본과 달라진 바이트만 담는다. 처음 손대는 글자 칸은 바탕 글꼴을 비우고 써야 밑의 획이 안 비친다. */
    std::vector<bool> seen(rom.size() / 16, false);
    auto put = [&](size_t a, unsigned char v) {
        size_t w = a < 0x1000 ? 16 : 32, g = a & ~(w - 1);
        if (!seen[g / 16]) { seen[g / 16] = true; memset(&rom[g], 0, w); }
        rom[a] = v;
    };
    size_t i = 5;
    for (;;) {
        if (i + 3 > d.size()) return false;
        if (!memcmp(&d[i], "EOF", 3)) return true;
        if (i + 5 > d.size()) return false;
        size_t o = ((size_t)d[i] << 16) | ((size_t)d[i + 1] << 8) | d[i + 2], n = ((size_t)d[i + 3] << 8) | d[i + 4]; i += 5;
        if (n) { if (i + n > d.size() || o + n > rom.size()) return false; for (size_t k = 0; k < n; k++) put(o + k, d[i + k]); i += n; }
        else { if (i + 3 > d.size()) return false; n = ((size_t)d[i] << 8) | d[i + 1]; if (o + n > rom.size()) return false; for (size_t k = 0; k < n; k++) put(o + k, d[i + 2]); i += 3; }
    }
}
static void kh88_apply_f88(void)
{
    if (!p88_setkanji) return;
    p88_setkanji(NULL);   /* 앞 게임 글꼴이 남지 않게 먼저 되돌린다 */
    if (!gApp.prof_.disk[0] || !*gApp.prof_.disk[0]) return;
    std::string p = gApp.prof_.imgdir + "\\" + gApp.prof_.disk[0];
    size_t dot = p.find_last_of('.'), bs = p.find_last_of("\\/");
    if (dot != std::string::npos && (bs == std::string::npos || dot > bs)) p.resize(dot);
    p += ".f88";
    FILE * f = fopen(p.c_str(), "rb");
    if (!f) {   /* 글꼴 조각이 없는 게임: 진짜 롬도 없으면 띄어쓰기 · 숫자 · 부호 칸만 채운다(한자 칸은 전처럼 흰 칸) */
        std::string rd = kh88_find_romdir();
        if (plat::exists((rd + "/KANJI1.ROM").c_str()) || plat::exists((rd + "/N88KNJ1.ROM").c_str())) return;
        std::vector<unsigned char> r(0x20000, 0xFF);
        for (unsigned h = 0x21; h <= 0x27; h++) for (unsigned l = 0x20; l <= 0x7F; l++) memset(&r[(((l & 0x1F) << 4) | ((h & 7) << 9) | ((l & 0x60) << 7)) * 2], 0, 32);
        memset(&r[0], 0, 0x1000);
        kh88_f88_base(r); p88_setkanji(r.data()); return;
    }
    std::vector<unsigned char> d(0x40000); size_t n = fread(d.data(), 1, d.size(), f); fclose(f); d.resize(n);
    std::vector<unsigned char> rom(0x20000, 0);
    kh88_f88_base(rom);
    if (!kh88_f88_patch(rom, d)) { gh_log("kh88 f88: bad file (%u bytes) %s", (unsigned)n, p.c_str()); return; }
    int ok = p88_setkanji(rom.data());
    gh_log("kh88 f88: %s (%u bytes) -> %d", p.c_str(), (unsigned)n, ok);
}
/* K-403: 디스크 장치와 주고받는 때가 빠듯한 게임(바리스 1)은 두 CPU 를 같이 돌려야 안 멎는다. 이스 2 는 거꾸로 0 이어야 켜진다 */
static void kh88_pick_sub_mode(void)
{
    kh88_sub_mode = "0"; std::string v, dum;
    auto it = gApp.prof_.kv.find("sub_cpu");
    if (it != gApp.prof_.kv.end() && !it->second.empty()) v = it->second;
    else if (gApp.prof_.disk[0] && *gApp.prof_.disk[0]) kh88_known_lookup_str(gApp.prof_.imgdir + "\\" + gApp.prof_.disk[0], v, dum, "sub_cpu");
    if (v == "1") kh88_sub_mode = "1"; else if (v == "2") kh88_sub_mode = "2";
    gh_log("kh88 sub cpu mode=%s", kh88_sub_mode);
}
static bool kh88_start88(void)
{
    if (kh88_active) return true;
    if (kh88_failed) return false;
    gApp.boot400 = true;	/* guest frame must be 640x400 like the 88 engine */
#if defined(__ANDROID__)
    kh88_dll = KH88_LOAD("libkh88.so");
    if (!kh88_dll) { gh_log("kh88: libkh88.so load fail (%s)", dlerror() ? dlerror() : "?"); kh88_failed = true; return false; }
#else
    kh88_dll = KH88_LOAD((gApp.exedir + "\\kh88.dll").c_str());
    if (!kh88_dll) kh88_dll = KH88_LOAD("kh88.dll");
    if (!kh88_dll) { gh_log("kh88: kh88.dll load fail (err=%lu)", (unsigned long)GetLastError()); kh88_failed = true; return false; }
#endif
    p88_setenv = (kh88_pf_setenv_t)KH88_SYM(kh88_dll, "retro_set_environment");
    p88_init = (kh88_pf_init_t)KH88_SYM(kh88_dll, "retro_init");
    p88_deinit = (kh88_pf_init_t)KH88_SYM(kh88_dll, "retro_deinit");
    p88_load = (kh88_pf_load_t)KH88_SYM(kh88_dll, "retro_load_game");
    p88_loadsp = (kh88_pf_loadsp_t)KH88_SYM(kh88_dll, "retro_load_game_special");
    p88_run = (kh88_pf_init_t)KH88_SYM(kh88_dll, "retro_run");
    p88_setopn = (kh88_pf_setopn_t)KH88_SYM(kh88_dll, "kh88_set_opn_out");
    p88_setbeep = (kh88_pf_setbeep_t)KH88_SYM(kh88_dll, "kh88_set_beep_out");
    p88_unload = (kh88_pf_init_t)KH88_SYM(kh88_dll, "retro_unload_game");
    p88_sersize = (kh88_pf_sersize_t)KH88_SYM(kh88_dll, "retro_serialize_size");
    p88_ser = (kh88_pf_ser_t)KH88_SYM(kh88_dll, "retro_serialize");
    p88_unser = (kh88_pf_unser_t)KH88_SYM(kh88_dll, "retro_unserialize");
    p88_diskins = (kh88_pf_diskins_t)KH88_SYM(kh88_dll, "kh88_disk_insert");
    p88_diskname = (kh88_pf_diskname_t)KH88_SYM(kh88_dll, "kh88_disk_name");
    p88_mainpc = (kh88_pf_mainpc_t)KH88_SYM(kh88_dll, "kh88_main_pc");
    p88_hardreset = (kh88_pf_reset_t)KH88_SYM(kh88_dll, "kh88_poweron_reset");   /* K-364 */
    p88_insert_ro = (kh88_pf_insertro_t)KH88_SYM(kh88_dll, "kh88_disk_insert_ro");   /* K-366 */
    p88_fdccount = (kh88_pf_fdccount_t)KH88_SYM(kh88_dll, "kh88_fdc_count");   /* K-366 */
    p88_extget = (kh88_pf_extget_t)KH88_SYM(kh88_dll, "kh88_ext_get"); p88_extset = (kh88_pf_extset_t)KH88_SYM(kh88_dll, "kh88_ext_set");   /* K-406 */
    p88_setkanji = (kh88_pf_setkanji_t)KH88_SYM(kh88_dll, "kh88_set_kanji1");   /* K-403 */
    void *p_avinfo = (void *)KH88_SYM(kh88_dll, "retro_get_system_av_info");
    typedef void (*kh88_pf_setcb_t)(void *);
    kh88_pf_setcb_t set_video = (kh88_pf_setcb_t)KH88_SYM(kh88_dll, "retro_set_video_refresh");
    kh88_pf_setcb_t set_audio = (kh88_pf_setcb_t)KH88_SYM(kh88_dll, "retro_set_audio_sample_batch");
    kh88_pf_setcb_t set_audio1 = (kh88_pf_setcb_t)KH88_SYM(kh88_dll, "retro_set_audio_sample");
    kh88_pf_setcb_t set_poll = (kh88_pf_setcb_t)KH88_SYM(kh88_dll, "retro_set_input_poll");
    kh88_pf_setcb_t set_input = (kh88_pf_setcb_t)KH88_SYM(kh88_dll, "retro_set_input_state");
    if (!p88_setenv || !p88_init || !p88_load || !p88_run || !p88_setopn || !p88_setbeep || !set_video || !set_audio || !set_poll || !set_input) {
        gh_log("kh88: missing exports in kh88.dll"); kh88_failed = true; return false;
    }
    /* rom/save dirs (engine sees UTF-8 paths) */
    std::string romdir = kh88_find_romdir();
    std::string savedir = gApp.savedir + "\\" + std::string(gApp.prof_.id ? gApp.prof_.id : "x") + "\\pc88";
    plat::mkdir(gApp.savedir.c_str()); plat::mkdir((gApp.savedir + "\\" + std::string(gApp.prof_.id ? gApp.prof_.id : "x")).c_str()); plat::mkdir(savedir.c_str());
    snprintf(kh88_romdir, sizeof(kh88_romdir), "%s", romdir.c_str()); kh88_a2u8(kh88_romdir, sizeof(kh88_romdir));
    snprintf(kh88_savedir, sizeof(kh88_savedir), "%s", savedir.c_str()); kh88_a2u8(kh88_savedir, sizeof(kh88_savedir));
    gh_log("kh88 romdir=%s savedir=%s", kh88_romdir, kh88_savedir);
    set_video((void *)kh88_video); set_audio((void *)kh88_audio_batch);
    if (set_audio1) set_audio1(NULL);
    set_poll((void *)kh88_poll); set_input((void *)kh88_input_state);
    p88_setenv(kh88_environ);
    p88_setopn(kh88_opn_capture); p88_setbeep(kh88_beep_capture);
    if (!kh88_inited) { p88_init(); kh88_inited = true; }   /* K-362: quasi88 은 같은 프로세스에서 deinit→init 을 못 한다(재시작 때 두 번째 load 에서 죽음) — 초기화는 한 번만 */
    if (p_avinfo) { struct retro_system_av_info av; memset(&av, 0, sizeof(av)); ((void (*)(struct retro_system_av_info *))p_avinfo)(&av);
        if (av.timing.fps > 0) kh88_frame_us = (unsigned)(1000000.0 / av.timing.fps + 0.5);
        gh_log("kh88 av fps=%.3f rate=%.0f frame_us=%u", av.timing.fps, av.timing.sample_rate, kh88_frame_us); }
    /* disks: AS copies of the real images */
    static char diskA_u8[1024] = "", diskB_u8[1024] = "";
    struct retro_game_info gi[2]; memset(gi, 0, sizeof(gi));
    bool haveA = gApp.prof_.disk[0] && *gApp.prof_.disk[0];
    bool haveB = gApp.prof_.disk[1] && *gApp.prof_.disk[1];
    std::string diskA_acp, diskB_acp;   /* K-366: kh88_ud_insert 가 ACP→UTF-8 변환하므로 원본(ACP)을 따로 보관 */
    if (haveA) { std::string p = gh_workpath(gApp.prof_.disk[0]); diskA_acp = p; snprintf(diskA_u8, sizeof(diskA_u8), "%s", p.c_str()); kh88_a2u8(diskA_u8, sizeof(diskA_u8)); gi[0].path = diskA_u8; }
    if (haveB) { std::string p = gh_workpath(gApp.prof_.disk[1]); diskB_acp = p; snprintf(diskB_u8, sizeof(diskB_u8), "%s", p.c_str()); kh88_a2u8(diskB_u8, sizeof(diskB_u8)); gi[1].path = diskB_u8; }
    else { std::string up = kh88_ensure_user_disk(); if (!up.empty()) { snprintf(diskB_u8, sizeof(diskB_u8), "%s", up.c_str()); kh88_a2u8(diskB_u8, sizeof(diskB_u8)); gi[1].path = diskB_u8; haveB = true; gh_log("kh88 USER disk in drive 2: %s", diskB_u8); } }
    if (p88_hardreset) { p88_hardreset(); gh_log("kh88 poweron reset done"); }   /* K-364: 다시 시작·전환 때는 VRAM/서브 RAM/화면을 처음 켤 때처럼 비우고 시작한다 (첫 부팅 때도 무해) */
    else gh_log("kh88 poweron reset MISSING (export not found)");
    kh88_apply_f88();   /* K-403: 게임 옆 한글 글꼴 */
    kh88_pick_sub_mode();
    bool ok = false;
    if (haveA && haveB && p88_loadsp) ok = p88_loadsp(0x0101, gi, 2);
    else ok = p88_load(haveA ? &gi[0] : NULL);
    if (!ok) { gh_log("kh88: retro_load_game failed (A=%s B=%s)", diskA_u8, diskB_u8); kh88_failed = true; return false; }
    gh_log("kh88 engine up: A=%s B=%s", diskA_u8, haveB ? diskB_u8 : "(none)");
    if (p88_diskname) gh_log("kh88 drives at load: drv1=[%s] drv2=[%s]", p88_diskname(0), p88_diskname(1));
    /* sleeping PC-98 guest drives */
    if (!kh88_attach_sleep(0)) { gh_log("kh88: sleep image attach A fail"); kh88_failed = true; return false; }
    if (haveB) kh88_attach_sleep(1);
    kh88_px.assign(640 * 400, 0);
    memset(kh88_keytab, 0, sizeof kh88_keytab); memset(kh88_key_seen, 0, sizeof kh88_key_seen); memset(kh88_key_pend, 0, sizeof kh88_key_pend); memset(kh88_key_wantup, 0, sizeof kh88_key_wantup); memset(kh88_key_down_us, 0, sizeof kh88_key_down_us);   /* K-353 · K-368 */
    kh88_active = true;
    kh88_cur[0] = diskA_acp; kh88_cur[1] = diskB_acp;
    kh88_ud_gamepath[0] = diskA_acp; kh88_ud_gamepath[1] = diskB_acp;   /* K-366: ACP 원본 (UTF-8 버퍼 아님) */
    for (int i = 0; i < 2; i++) if (kh88_is_orig(kh88_cur[i])) {   /* K-409 */
        const bool ro_ = p88_insert_ro && kh88_ud_insert(i, kh88_cur[i], true); gh_log("kh88 drive %d is the original image, write-protected=%d: %s", i, (int)ro_, kh88_cur[i].c_str());
        if (!ro_) { kh88_failed = true; kh88_active = false; return false; }
        gApp.note = phr_("disk_ro"); gApp.note_until = SDL_GetTicks() + 15000u; }
    kh88_ud_setup();   /* K-366: userdisk 모드면 게임 디스크 쓰기 막음 + 교체 키 확정 */
    TIMER_AddTickHandler(kh88_tick1ms);
    return true;
}
/* ---- K-359 step 2: flush engine disk writes on quit/switch ---- */
static void kh88_stop88(void)
{
    kh88_mode_cache = -1;	/* K-362: 엔진이 꺼져 있어도 판정 캐시는 지운다 — 98→88 창 안 전환에서 옛 기종 판정이 남아 88 엔진이 안 켜졌다 */
    if (!kh88_active) return;
    TIMER_DelTickHandler(kh88_tick1ms);
    if (p88_unload) p88_unload();	/* K-362: retro_deinit 은 부르지 않는다 — quasi88 재초기화가 안 돼서 다음 load 가 죽었다. 디스크 핸들은 다음 load 의 eject_all 이 닫는다 */
    kh88_active = false;
    kh88_mode_cache = -1;
    kh88_queue.clear(); kh88_qhead = 0;
    memset(kh88_shadow, 0, sizeof(kh88_shadow)); memset(&kh88_shadow2, 0, sizeof(kh88_shadow2)); kh88_bank = 0;   /* K-364: 소리 칩 그림자·뱅크를 처음 켤 때로 */
    IO_WriteB(0x188, 0x28); IO_WriteB(0x18A, 0); IO_WriteB(0x18C, 0x28); IO_WriteB(0x18E, 0);   /* K-364: 게스트 YM2608 키 전부 오프 — 남은 레지스터는 게임이 부팅 때 다시 쓰므로 전원 0 초기화가 오히려 첫 음을 틀어지게 했다(실측) */
    kh88_vus = 0; kh88_acc_us = 0;
    gh_log("kh88 stopped (engine unloaded, disk writes flushed)");
}
/* ---- K-359 step 4: menu disk swap (drive 0/1, ACP path) ---- */
static bool kh88_on(void) { return kh88_active; }
static bool kh88_menu_swap(int drive, const char *path_acp)
{
    if (!kh88_active || !p88_diskins || !path_acp || !*path_acp) return false;
    /* K-404: 메뉴는 이미지 이름만 넘긴다 → 작업 사본의 전체 경로로. 「저장 디스크」 와 시험은 전체 경로 그대로 */
    const bool bare = !strchr(path_acp, '\\') && !strchr(path_acp, '/');
    const std::string full = bare ? gh_workpath(path_acp) : std::string(path_acp); path_acp = full.c_str();
    static char u8[1024];
    snprintf(u8, sizeof(u8), "%s", path_acp); kh88_a2u8(u8, sizeof(u8));
    const bool game = full != kh88_ud_userpath;
    const bool orig_ = kh88_is_orig(full); if (orig_ && !p88_insert_ro) return false; if (orig_) { gApp.note = phr_("disk_ro"); gApp.note_until = SDL_GetTicks() + 15000u; }   /* K-409 */
    int ok = ((orig_ || (game && kh88_ud_drive >= 0)) && p88_insert_ro) ? p88_insert_ro(drive, u8, 1) : p88_diskins(drive, u8);   /* 저장 디스크를 따로 쓰는 게임이면 게임 디스크는 읽기 전용(시작 때와 같게) */
    if (ok && (drive == 0 || drive == 1)) kh88_cur[drive] = full;
    if (ok && game && (drive == 0 || drive == 1)) kh88_ud_gamepath[drive] = full;   /* 저장이 끝나고 되돌릴 디스크 = 방금 넣은 것 */
    if (ok && kh88_ud_drive >= 0 && drive == kh88_ud_drive) {   /* K-366: 메뉴 교체도 자동 상태와 맞춘다 */
        kh88_ud_swapped = (std::string(path_acp) == kh88_ud_userpath);
        if (kh88_ud_swapped) { kh88_ud_seen = false; kh88_ud_swap_vus = kh88_vus; kh88_ud_last_vus = kh88_vus; kh88_ud_last_fdc = p88_fdccount ? p88_fdccount(kh88_ud_drive) : 0; }
    }
    const char *now = p88_diskname ? p88_diskname(drive) : "";
    gh_log("kh88 DISKSWAP drive=%c path=%s engineNow=%s %s", drive ? 'B' : 'A', u8, now, ok ? "OK" : "FAIL");
    return ok != 0;
}
/* ---- K-359 step 3: companion state file (<state>.kh88) ---- */
static uint32_t kh88_crc32(const unsigned char *p, size_t n)
{
    static uint32_t tab[256]; static bool init = false;
    if (!init) { for (uint32_t i = 0; i < 256; i++) { uint32_t c = i; for (int k = 0; k < 8; k++) c = (c & 1u) ? 0xEDB88320u ^ (c >> 1) : c >> 1; tab[i] = c; } init = true; }
    uint32_t c = 0xFFFFFFFFu;
    for (size_t i = 0; i < n; i++) c = tab[(c ^ p[i]) & 255u] ^ (c >> 8);
    return c ^ 0xFFFFFFFFu;
}
static bool kh88_read_all(const std::string & path, std::vector<uint8_t> & out)
{
    FILE * f = fopen(path.c_str(), "rb"); if (!f) return false;
    std::vector<uint8_t> t(1 << 20);
    for (;;) { size_t n = fread(t.data(), 1, t.size(), f); if (!n) break; out.insert(out.end(), t.begin(), t.begin() + (long)n); }
    fclose(f); return true;
}
static bool kh88_companion_valid(const std::vector<uint8_t> & b)
{
    return b.size() >= 12 && !memcmp(b.data(), "KH88", 4) && kh88_crc32(b.data(), b.size() - 4) == (uint32_t)b[b.size() - 4] | ((uint32_t)b[b.size() - 3] << 8) | ((uint32_t)b[b.size() - 2] << 16) | ((uint32_t)b[b.size() - 1] << 24);
}
static bool kh88_state_check(const std::string & statepath)
{
    std::vector<uint8_t> b;
    return kh88_read_all(statepath + ".kh88", b) && kh88_companion_valid(b);
}
static bool kh88_companion_exists(const std::string & statepath) { return plat::exists((statepath + ".kh88").c_str()); }
static std::string kh88_base(const std::string & p) { const size_t q = p.find_last_of("\\/"); return q == std::string::npos ? p : p.substr(q + 1); }
/* K-404: 저장할 때 꽂혀 있던 디스크를 먼저 다시 꽂는다. 디스크를 갈아야 하는 게임(이스 2)은 이게 없으면 이어한 뒤 다음 읽기에서 딴 디스크를 읽는다 */
static bool kh88_state_disks(const std::vector<uint8_t> & b)
{
    auto g32 = [&](size_t p) { return (uint32_t)b[p] | ((uint32_t)b[p + 1] << 8) | ((uint32_t)b[p + 2] << 16) | ((uint32_t)b[p + 3] << 24); };
    uint64_t sz = 0; for (int i = 0; i < 8; i++) sz |= (uint64_t)b[8 + i] << (8 * i);
    if (sz > b.size()) return true;
    size_t pos = 16 + (size_t)sz + 256 * 3 + 1; if (pos + 4 > b.size()) return true;
    const uint64_t qc = g32(pos); if (qc > b.size()) return true;
    pos += 4 + (size_t)qc * 8 + 4; if (pos + 4 + 4 > b.size() || memcmp(&b[pos], "DSK1", 4)) return true;   /* 옛 저장 */
    pos += 4;
    for (int d = 0; d < 2; d++) {
        if (pos + 4 > b.size()) return true;
        const uint32_t n = g32(pos); pos += 4; if (n > 1000 || pos + n > b.size()) return true;
        const std::string nm((const char *)&b[pos], n); pos += n;
        if (nm.empty() || nm == kh88_base(kh88_cur[d])) continue;
        const std::string full = gh_workpath(nm);
        if (!plat::exists(full.c_str()) || !kh88_menu_swap(d, nm.c_str())) { gh_log("kh88 state load: drive %d disk missing: %s", d, nm.c_str()); gh_osd(std::string(phr_("원본 이미지가 없습니다: ")) + aw::acp_to_u8(nm), 4000); return false; }
        ui::UiGame * g = gApp.cur_game >= 0 && gApp.cur_game < (int)gApp.ui_.games.size() ? &gApp.ui_.games[gApp.cur_game] : NULL;
        if (g) { auto it = gApp.fdfiles.find(g->id); if (it != gApp.fdfiles.end()) for (size_t i = 0; i < it->second.size() && i < g->fds.size(); i++) if (kh88_base(it->second[i]) == nm) g->cur_fd[d] = g->fds[i]; }
        gh_log("kh88 state load: drive %d <- %s", d, nm.c_str());
    }
    return true;
}
static bool kh88_state_save(const std::string & statepath)
{
    if (!kh88_active || !p88_sersize || !p88_ser) return false;
    size_t sz = p88_sersize();
    if (!sz) { gh_log("kh88 state save: serialize_size=0"); return false; }
    std::vector<uint8_t> buf(sz);
    if (!p88_ser(buf.data(), sz)) { gh_log("kh88 state save: retro_serialize failed"); return false; }
    std::vector<uint8_t> out;
    auto put32 = [&](uint32_t v) { for (int i = 0; i < 4; i++) out.push_back((uint8_t)(v >> (8 * i))); };
    auto put64 = [&](uint64_t v) { for (int i = 0; i < 8; i++) out.push_back((uint8_t)(v >> (8 * i))); };
    out.insert(out.end(), { 'K', 'H', '8', '8' });
    put32(1);
    put64((uint64_t)sz);
    out.insert(out.end(), buf.begin(), buf.end());
    out.insert(out.end(), &kh88_shadow[0][0], &kh88_shadow[0][0] + 256);
    out.insert(out.end(), &kh88_shadow[1][0], &kh88_shadow[1][0] + 256);
    out.insert(out.end(), &kh88_shadow2[0], &kh88_shadow2[0] + 256);
    out.push_back((uint8_t)kh88_bank);
    uint32_t qc = 0;
    for (size_t i = kh88_qhead; i < kh88_queue.size(); i++) if (kh88_queue[i].due_us > kh88_vus) qc++;
    put32(qc);
    for (size_t i = kh88_qhead; i < kh88_queue.size(); i++) {
        const Kh88W & w = kh88_queue[i];
        if (w.due_us <= kh88_vus) continue;
        put32((uint32_t)(w.due_us - kh88_vus));
        out.push_back((uint8_t)w.bank); out.push_back((uint8_t)w.reg);
        uint16_t v = (uint16_t)(w.val & 0xFFFF); out.push_back((uint8_t)v); out.push_back((uint8_t)(v >> 8));
    }
    put32(kh88_ud_swapped ? 1u : 0u);   /* K-366: 지금 유저 디스크가 들어 있는가 (구 파일에는 없음) */
    /* K-404: 꽂혀 있던 디스크 이름 둘 (옛 판은 이 꼬리를 읽지 않고 지나간다) */
    out.insert(out.end(), { 'D', 'S', 'K', '1' });
    for (int d = 0; d < 2; d++) { std::string n = kh88_base(kh88_cur[d]); if (n.size() > 1000) n.clear(); put32((uint32_t)n.size()); out.insert(out.end(), n.begin(), n.end()); }
    if (p88_extget) { unsigned char x[64]; const int n = p88_extget(x); out.insert(out.end(), { 'E', 'X', 'T', '1' }); put32((uint32_t)n); out.insert(out.end(), x, x + n); if (x[0] | x[1]) gh_log("kh88 state save: mid-read left=%d", x[0] | (x[1] << 8)); }   /* K-406: 엔진이 메모리 밖에 두는 값 */
    put32(kh88_crc32(out.data(), out.size()));
    const std::string kp = statepath + ".kh88";
    if (plat::exists(kp.c_str())) gh_copy_file(kp, kp + ".bak");   /* K-376: 상태 .bak과 짝이 맞게 앞 짝도 .kh88.bak으로 남긴다 */
    else plat::remove_file((kp + ".bak").c_str());   /* 앞 짝이 없는데 옛 .kh88.bak이 남으면 새 .bak 상태와 어긋나므로 지운다 */
    const std::string tmp = kp + ".tmp"; FILE * f = fopen(tmp.c_str(), "wb");
    if (!f) { gh_log("kh88 state save: cannot open %s", tmp.c_str()); return false; }
    bool ok = fwrite(out.data(), 1, out.size(), f) == out.size();
    if (fclose(f) != 0) ok = false;
    if (!ok) { plat::remove_file(tmp.c_str()); gh_log("kh88 state save: short write %s (앞 저장 그대로)", statepath.c_str()); return false; }   /* K-376: 다 못 썼으면 임시만 치운다 */
    if (!plat::replace_file(tmp, kp)) { plat::remove_file(tmp.c_str()); gh_log("kh88 state save: replace failed %s (앞 저장 그대로)", statepath.c_str()); return false; }   /* K-376: 원자적 교체 */
    gh_log("kh88 state save: %s ser=%zu queue=%u total=%zu OK", statepath.c_str(), sz, qc, out.size());
    return true;
}
static bool kh88_state_apply(const std::string & statepath)
{
    if (!kh88_active || !p88_unser || !p88_sersize) return false;
    std::vector<uint8_t> b;
    if (!kh88_read_all(statepath + ".kh88", b) || !kh88_companion_valid(b)) return false;
    if (!kh88_state_disks(b)) return false;   /* K-404 */
    size_t pos = 8;
    uint64_t sz = 0; for (int i = 0; i < 8; i++) sz |= (uint64_t)b[pos + i] << (8 * i);
    pos += 8;
    if (sz != p88_sersize() || pos + sz > b.size()) { gh_log("kh88 state load: size mismatch"); return false; }
    if (!p88_unser(b.data() + pos, (size_t)sz)) { gh_log("kh88 state load: retro_unserialize failed"); return false; }
    pos += (size_t)sz;
    if (p88_extset) {   /* K-406: 꼬리 끝의 EXT1. 없으면(옛 저장) 비운다 */
        const size_t e_ = b.size() - 4 - 14 - 8; const bool has_ = b.size() > pos + 26 && !memcmp(&b[e_], "EXT1", 4) && b[e_ + 4] == 14 && !b[e_ + 5];
        p88_extset(has_ ? &b[e_ + 8] : NULL, has_ ? 14 : 0); gh_log("kh88 state load: ext=%d left=%d", (int)has_, has_ ? b[e_ + 8] | (b[e_ + 9] << 8) : 0); }
    if (pos + 256 * 3 + 1 + 4 > b.size()) return false;
    const unsigned char *sh0 = &b[pos]; pos += 256;
    const unsigned char *sh1 = &b[pos]; pos += 256;
    const unsigned char *sh2 = &b[pos]; pos += 256;
    kh88_bank = b[pos++];
    uint32_t qc = (uint32_t)b[pos] | ((uint32_t)b[pos + 1] << 8) | ((uint32_t)b[pos + 2] << 16) | ((uint32_t)b[pos + 3] << 24); pos += 4;
    /* replay the FM register shadow so the host YM2608 sounds immediate */
    for (int r = 0; r < 256; r++) { if (r == 0x29 || r == 0x24 || r == 0x25 || r == 0x26) continue; IO_WriteB(0x188, (unsigned)r); IO_WriteB(0x18A, sh0[r]); }
    for (int r = 0; r < 256; r++) { if (r == 0x29 || r == 0x24 || r == 0x25 || r == 0x26) continue; IO_WriteB(0x18C, (unsigned)r); IO_WriteB(0x18E, sh1[r]); }
    for (int r = 0; r < 16; r++) { IO_WriteB(0x18C, (unsigned)r); IO_WriteB(0x18E, sh2[r]); }
    memcpy(&kh88_shadow[0][0], sh0, 256); memcpy(&kh88_shadow[1][0], sh1, 256); memcpy(&kh88_shadow2[0], sh2, 256);
    kh88_queue.clear(); kh88_qhead = 0;
    for (uint32_t i = 0; i < qc; i++) {
        if (pos + 8 > b.size()) break;
        uint32_t rel = (uint32_t)b[pos] | ((uint32_t)b[pos + 1] << 8) | ((uint32_t)b[pos + 2] << 16) | ((uint32_t)b[pos + 3] << 24); pos += 4;
        Kh88W w; w.due_us = kh88_vus + rel; w.bank = b[pos++]; w.reg = b[pos++]; w.val = (int)b[pos] | ((int)b[pos + 1] << 8); pos += 2;
        kh88_queue.push_back(w);
    }
    if (pos + 4 <= b.size() - 4 && kh88_ud_drive >= 0) {   /* K-366: 꼬리 플래그 (없으면 구 파일) */
        uint32_t fl_ = (uint32_t)b[pos] | ((uint32_t)b[pos + 1] << 8) | ((uint32_t)b[pos + 2] << 16) | ((uint32_t)b[pos + 3] << 24); pos += 4;
        if (fl_ & 1) { kh88_ud_swapped = false; kh88_ud_swap_in(); }   /* 저장 당시 유저 디스크가 들어 있었으면 다시 넣는다 */
        else if (kh88_ud_swapped) kh88_ud_restore("state load (game disk)");
        gh_log("kh88 state load: userdisk flag=%u now=%d", fl_, (int)kh88_ud_swapped);
    }
    gh_log("kh88 state load: %s ser=%llu queue=%u", statepath.c_str(), (unsigned long long)sz, qc);
    kh88_just_loaded = true;
    return true;
}
#endif /* _WIN32 || __ANDROID__ (K-360: 빈 통과 스텁을 걷고 안드로이드에서도 같은 구현을 쓴다) */
