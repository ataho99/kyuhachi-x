/* kh_midi.cpp -- K-066 dispatcher bodies: one open backend at a time.
 *
 * Compiled only when KH_USE_FLUIDSYNTH is defined (dispatcher rides on the
 * existing MIDI build gate; without KH_USE_MT32 every MT-32 request falls
 * back to GM with the same note). GM calls reach the fluid backend through
 * the exact same function sequence as before, so GM output is unchanged.
 */
#ifdef KH_USE_FLUIDSYNTH

#include "midi/kh_midi.h"

#include <cstdio>
#include <mutex> /* K-075: g_cur/g_want 선택 상태 + 백엔드 전환을 오디오 콜백과 직렬화 */

namespace {

/* K-075: 디스패처 뮤텍스. render/data/byte와 begin/end/apply가 g_cur를 두고
 * 경쟁하지 않게 모든 public 진입에서 잠근다. 잠금 순서는 항상
 * 디스패처 -> 백엔드(fluid/mt32 내부 뮤텍스)이며 역방향 호출은 없다. */
static std::recursive_mutex d_mu;

int g_cur = KH_SYNTH_GM;      /* open backend (GM when nothing open) */
int g_want = KH_SYNTH_GM;     /* last requested backend */
int g_fell_back = 0;          /* MT-32 asked, GM sounding (no ROM) */
char g_note[256] = { 0 };

void clear_note(void) { g_note[0] = '\0'; g_fell_back = 0; }

void set_note_no_rom(void) {
    g_fell_back = 1;
    snprintf(g_note, sizeof g_note, "%s",
             "MT-32 ROM이 없어 기본 GM으로 냅니다");
}

} /* namespace */

int kh_midi_begin_sel(int synth, const struct kh_mpu401_begin_arg *arg, const char *rom_dir) {
    std::lock_guard<std::recursive_mutex> lk(d_mu); /* K-075 */
    if (synth != KH_SYNTH_MT32) {
        clear_note();
        kh_mpu401_end();
#ifdef KH_USE_MT32
        kh_mt32_end();
#endif
        g_cur = KH_SYNTH_GM;
        g_want = KH_SYNTH_GM;
        return kh_mpu401_begin(arg);
    }
#ifdef KH_USE_MT32
    {
        struct kh_mt32_begin_arg ma;
        ma.rom_dir = rom_dir;
        ma.rate = (arg && arg->rate) ? arg->rate : 0;
        kh_mpu401_end();
        kh_mt32_end();
        int rc = kh_mt32_begin(&ma);
        if (rc == KH_MT32_OK) {
            clear_note();
            g_cur = KH_SYNTH_MT32;
            g_want = KH_SYNTH_MT32;
            return 0;
        }
        /* NO_ROM or engine failure: same GM path as before. */
        set_note_no_rom();
        kh_mt32_end();
        g_cur = KH_SYNTH_GM;
        g_want = KH_SYNTH_MT32;
        return kh_mpu401_begin(arg);
    }
#else
    (void)rom_dir;
    /* MT32 build off: GM with the note (same audible result as GM). */
    set_note_no_rom();
    kh_mpu401_end();
    g_cur = KH_SYNTH_GM;
    g_want = KH_SYNTH_MT32;
    return kh_mpu401_begin(arg);
#endif
}

void kh_midi_apply_game(int synth) {
    std::lock_guard<std::recursive_mutex> lk(d_mu); /* K-075 */
    int want = (synth == KH_SYNTH_MT32) ? KH_SYNTH_MT32 : KH_SYNTH_GM;
    if (want == g_want) {
        /* Same request as last time: reopen only when nothing is open
         * (boot already opened GM in MPU401_Init). */
        if (want == KH_SYNTH_GM && kh_fluid_ready() == 0) return;
#ifdef KH_USE_MT32
        /* K-075: MT-32 요청이 ROM 없음으로 GM 폴백된 상태(g_cur==GM)에서는
         * fluid를 매번 해제·재생성하지 않는다. 재생성이 오디오 콜백의
         * render와 경쟁해 c0000005를 냈다. ROM을 나중에 넣으면 게임 재시작
         * (또는 MT-32 토글)으로 연다. */
        if (want == KH_SYNTH_MT32) {
            if (kh_mt32_ready() == 0) return;
            if (g_cur == KH_SYNTH_GM && kh_fluid_ready() == 0) return;
        }
#else
        if (want == KH_SYNTH_MT32 && g_cur == KH_SYNTH_GM && kh_fluid_ready() == 0) return;
#endif
    }
    struct kh_mpu401_begin_arg arg;
    arg.resolved = (int)KH_MIDI_BE_GM;
    arg.sf_name = NULL;
    arg.sf_dir = NULL;
    arg.rate = 0;
    kh_midi_begin_sel(want, &arg, NULL);
}

int kh_midi_current(void) {
    std::lock_guard<std::recursive_mutex> lk(d_mu); /* K-075 */
    return g_cur;
}

const char *kh_midi_no_rom_note(void) {
    std::lock_guard<std::recursive_mutex> lk(d_mu); /* K-075 */
    return g_fell_back ? g_note : NULL;
}

int kh_midi_data_sel(const unsigned char *d, unsigned long n) {
    std::lock_guard<std::recursive_mutex> lk(d_mu); /* K-075 */
    if (g_cur == KH_SYNTH_MT32) {
#ifdef KH_USE_MT32
        return kh_mt32_data(d, n);
#else
        return -1;
#endif
    }
    return kh_mpu401_data(d, n);
}

int kh_midi_byte_sel(unsigned char b) {
    std::lock_guard<std::recursive_mutex> lk(d_mu); /* K-075 */
    if (g_cur == KH_SYNTH_MT32) {
#ifdef KH_USE_MT32
        return kh_mt32_byte(b);
#else
        return -1;
#endif
    }
    return kh_mpu401_byte(b);
}

int kh_midi_render_add_stereo(int16_t *out_lr, int n) {
    std::lock_guard<std::recursive_mutex> lk(d_mu); /* K-075: 오디오 콜백 경로 */
    if (g_cur == KH_SYNTH_MT32) {
#ifdef KH_USE_MT32
        return kh_mt32_render_add_stereo(out_lr, n);
#else
        return -1;
#endif
    }
    return kh_fluid_render_add_stereo(out_lr, n);
}

void kh_midi_set_rate(unsigned freq) {
    std::lock_guard<std::recursive_mutex> lk(d_mu); /* K-075 */
    kh_fluid_set_rate(freq);
#ifdef KH_USE_MT32
    kh_mt32_set_rate(freq);
#endif
}

int kh_midi_vol_set(int v) {
    std::lock_guard<std::recursive_mutex> lk(d_mu); /* K-075 */
    int r = kh_fluid_vol_midi_set(v);
#ifdef KH_USE_MT32
    kh_mt32_vol_set(v);
#endif
    return r;
}

int kh_midi_ready_sel(void) {
    std::lock_guard<std::recursive_mutex> lk(d_mu); /* K-075 */
    if (g_cur == KH_SYNTH_MT32) {
#ifdef KH_USE_MT32
        return kh_mt32_ready();
#else
        return -1;
#endif
    }
    return kh_fluid_ready();
}

void kh_midi_end_sel(void) {
    std::lock_guard<std::recursive_mutex> lk(d_mu); /* K-075 */
    kh_mpu401_end();
#ifdef KH_USE_MT32
    kh_mt32_end();
#endif
    g_cur = KH_SYNTH_GM;
}

void kh_midi_log_count_sel(void) {
    std::lock_guard<std::recursive_mutex> lk(d_mu); /* K-075 */
    if (g_cur == KH_SYNTH_MT32) {
#ifdef KH_USE_MT32
        kh_mt32_log_count();
        return;
#endif
    }
    kh_midi_log_count();
}

#endif /* KH_USE_FLUIDSYNTH */
