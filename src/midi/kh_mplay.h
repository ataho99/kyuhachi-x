#pragma once
/* kh_mplay.h -- K-088: built-in MIDI player engine (header-only, one TU).
 * Menu-state playback: the menu shares no synth render path with the game
 * mixer (gh_audio.h: gau callback mixes only short PCM; synth add rides the
 * core mixer output, which runs only while a game runs). So the player opens
 * its own SDL audio device (stereo S16 44100, same rate the synth is begun
 * at) whose callback only calls kh_midi_render_add_stereo. Sequencing
 * (event feed via kh_midi_data_sel) runs on the menu thread in poll().
 * All dispatcher calls are thread-serialized inside (K-075).
 * No downloads; GM/drum names are the fixed GM standard table. MT-32 patch
 * names are read live from the open synth (kh_midi_part_patch_name), never
 * from a shipped table. */
#include <SDL.h>

#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdarg.h>   /* K-093c: plog 가변인자 */

#include <cmath>
#include <string>
#include <vector>

#include "midi/kh_smf.h"
#include "midi/kh_rcpm.h"   /* K-090: RCP/R36/G36/MCP + MMD -> SMF (memory) */
#ifdef KH_USE_FLUIDSYNTH
#include "midi/kh_midi.h"   /* dispatcher: begin/data/render/ready/part-name */
#include "text/kh_phrase.h"  /* K-135: phr_ */
#endif
#if defined(__ANDROID__)
#include <android/log.h>    /* K-093c: 1초 tick + stall 로그 (안드 stderr는 null FILE*) */
#endif

#ifdef __ANDROID__
/* K-140: 안드로이드 SDL 은 출력 장치를 한 번에 하나만 연다. 게임을 한 번 켜면 코어 믹서가 장치를 계속 쥐고 있어
 * 플레이어가 "Audio device already open" 으로 실패했다. 믹서의 열기 호출(허용 변경 != 0 인 유일한 호출)을 여기서 받아
 * 콜백을 한 겹 감싸 두고, 플레이어는 필요할 때 그 장치를 빌린다. 코어는 고치지 않는다. */
#include <dlfcn.h>
static SDL_AudioCallback g_khmix_cb = NULL; static void * g_khmix_ud = NULL;
static volatile SDL_AudioCallback g_khmix_over = NULL;
static SDL_AudioDeviceID g_khmix_dev = 0; static int g_khmix_freq = 0;
static void SDLCALL khmix_tramp(void *, Uint8 *stream, int len) {
    SDL_AudioCallback o = g_khmix_over;
    if (o) o(NULL, stream, len); else if (g_khmix_cb) g_khmix_cb(g_khmix_ud, stream, len);
}
extern "C" SDL_AudioDeviceID SDLCALL SDL_OpenAudioDevice(const char *name, int iscap, const SDL_AudioSpec *want, SDL_AudioSpec *got, int allow) {
    typedef SDL_AudioDeviceID (SDLCALL *fn_t)(const char *, int, const SDL_AudioSpec *, SDL_AudioSpec *, int);
    static fn_t real = NULL;
    if (!real) { void *h = dlopen("libSDL2.so", RTLD_NOW); if (h) real = (fn_t)dlsym(h, "SDL_OpenAudioDevice"); }
    if (!real) return 0;
    if (allow == 0 || iscap || want == NULL || want->callback == NULL) return real(name, iscap, want, got, allow);
    SDL_AudioSpec w = *want; w.callback = khmix_tramp; w.userdata = NULL;
    SDL_AudioSpec o; SDL_zero(o);
    g_khmix_cb = want->callback; g_khmix_ud = want->userdata;
    const SDL_AudioDeviceID d = real(name, iscap, &w, &o, allow);
    if (d) { g_khmix_dev = d; g_khmix_freq = o.freq; }
    if (got) *got = o;
    return d;
}
#define KHMIX_BORROWED ((SDL_AudioDeviceID)0x7fffffff)
#endif

namespace khmp {

static const unsigned RATE = 44100;   /* device rate == synth begin rate */

/* K-093c: 제품·시험 공용 한 줄 로그. 안드는 logcat, 그 밖은 stderr.
 * 1초 tick(콜백 횟수·장치 상태·RMS) + stall + enter/exit 근거 — APK에 항상 포함. */
static void plog(const char *fmt, ...) {
    char b[256];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(b, sizeof b, fmt, ap);
    va_end(ap);
#if defined(__ANDROID__)
    __android_log_print(ANDROID_LOG_INFO, "kh", "khmp: %s", b);
#else
    fprintf(stderr, "khmp: %s\n", b);
    fflush(stderr);
#endif
}

/* ---- GM Level 1 program names (fixed standard, 0..127) ---- */
static const char *gm_name(int p) {
    static const char *n[128] = {
        "Acoustic Grand Piano", "Bright Acoustic Piano", "Electric Grand Piano",
        "Honky-tonk Piano", "Electric Piano 1", "Electric Piano 2", "Harpsichord",
        "Clavi", "Celesta", "Glockenspiel", "Music Box", "Vibraphone", "Marimba",
        "Xylophone", "Tubular Bells", "Dulcimer", "Drawbar Organ",
        "Percussive Organ", "Rock Organ", "Church Organ", "Reed Organ",
        "Accordion", "Harmonica", "Tango Accordion", "Acoustic Guitar (nylon)",
        "Acoustic Guitar (steel)", "Electric Guitar (jazz)",
        "Electric Guitar (clean)", "Electric Guitar (muted)", "Overdriven Guitar",
        "Distortion Guitar", "Guitar harmonics", "Acoustic Bass",
        "Electric Bass (finger)", "Electric Bass (pick)", "Fretless Bass",
        "Slap Bass 1", "Slap Bass 2", "Synth Bass 1", "Synth Bass 2",
        "Violin", "Viola", "Cello", "Contrabass", "Tremolo Strings",
        "Pizzicato Strings", "Orchestral Harp", "Timpani", "String Ensemble 1",
        "String Ensemble 2", "SynthStrings 1", "SynthStrings 2", "Choir Aahs",
        "Voice Oohs", "Synth Voice", "Orchestra Hit", "Trumpet", "Trombone",
        "Tuba", "Muted Trumpet", "French Horn", "Brass Section", "SynthBrass 1",
        "SynthBrass 2", "Soprano Sax", "Alto Sax", "Tenor Sax", "Baritone Sax",
        "Oboe", "English Horn", "Bassoon", "Clarinet", "Piccolo", "Flute",
        "Recorder", "Pan Flute", "Blown Bottle", "Shakuhachi", "Whistle",
        "Ocarina", "Lead 1 (square)", "Lead 2 (sawtooth)", "Lead 3 (calliope)",
        "Lead 4 (chiff)", "Lead 5 (charang)", "Lead 6 (voice)", "Lead 7 (fifths)",
        "Lead 8 (bass+lead)", "Pad 1 (new age)", "Pad 2 (warm)", "Pad 3 (polysynth)",
        "Pad 4 (choir)", "Pad 5 (bowed)", "Pad 6 (metallic)", "Pad 7 (halo)",
        "Pad 8 (sweep)", "FX 1 (rain)", "FX 2 (soundtrack)", "FX 3 (crystal)",
        "FX 4 (atmosphere)", "FX 5 (brightness)", "FX 6 (goblins)",
        "FX 7 (echoes)", "FX 8 (sci-fi)", "Sitar", "Banjo", "Shamisen", "Koto",
        "Kalimba", "Bag pipe", "Fiddle", "Shanai", "Tinkle Bell", "Agogo",
        "Steel Drums", "Woodblock", "Taiko Drum", "Melodic Tom", "Synth Drum",
        "Reverse Cymbal", "Guitar Fret Noise", "Breath Noise", "Seashore",
        "Bird Tweet", "Telephone Ring", "Helicopter", "Applause", "Gunshot",
    };
    return (p >= 0 && p < 128) ? n[p] : "?";
}

/* ---- GM percussion names, note 35..81 (fixed standard) ---- */
static const char *drum_name(int k) {
    static const char *n[] = {
        "Acoustic Bass Drum", "Bass Drum 1", "Side Stick", "Acoustic Snare",
        "Hand Clap", "Electric Snare", "Low Floor Tom", "Closed Hi Hat",
        "High Floor Tom", "Pedal Hi-Hat", "Low Tom", "Open Hi-Hat",
        "Low-Mid Tom", "Hi Mid Tom", "Crash Cymbal 1", "High Tom",
        "Ride Cymbal 1", "Chinese Cymbal", "Ride Bell", "Tambourine",
        "Splash Cymbal", "Cowbell", "Crash Cymbal 2", "Vibraslap",
        "Ride Cymbal 2", "Hi Bongo", "Low Bongo", "Mute Hi Conga",
        "Open Hi Conga", "Low Conga", "High Timbale", "Low Timbale",
        "High Agogo", "Low Agogo", "Cabasa", "Maracas", "Short Whistle",
        "Long Whistle", "Short Guiro", "Long Guiro", "Claves", "Hi Wood Block",
        "Low Wood Block", "Mute Cuica", "Open Cuica", "Mute Triangle",
        "Open Triangle",
    };
    return (k >= 35 && k <= 81) ? n[k - 35] : "?";
}

struct song {
    std::string path;   /* ACP bytes (fopen용) */
    std::string name;   /* U8 표시명(파일명) */
    kh_smf_song smf;
    double dur;         /* 마지막 이벤트 초 + 꼬리 2초 */
    bool ok;
    std::string err;    /* 파서 오류 문구(깨진 파일 표시용) */
    std::vector<int8_t> tgrid; /* K-089: 16분음표 그리드(rows*16, -1 빈칸 else 0..127) */
    int trows;          /* 그리드 행 수(0 = 미생성) */
    int tstep;          /* 행당 tick */
    std::string conv;   /* K-090: 변환 표시(RCP/MMD/CM6없음 등, 빈 문자열=원본 SMF) */
    song() : dur(0.0), ok(false), trows(0), tstep(0) {}
};

namespace {
struct st {
    std::vector<song> songs;
    int cur;
    bool playing, paused;
    int repeat;         /* 0 끔 · 1 한 곡 · 2 전체 */
    int synth;          /* 0 GM · 1 MT-32 · 2 CM-32L (dispatcher 값) */
    bool muted[16];
    int prog[16];
    int vel[16];        /* 최근 벨로시티(미터 표시·감쇠는 draw 쪽) */
    unsigned long long last_ms[16];
    int drum_key;       /* 10채널 마지막 노트(드럼 이름 표시) */
    size_t ei, si;      /* 다음에 먹일 voice/sysex 위치 */
    unsigned long long t0;  /* 재생 시작 tick(ms) */
    double base;        /* 일시정지 누적 위치(초) */
    double pos;         /* 현재 위치(초, poll이 갱신) */
    unsigned long fed, noteon;  /* 이번 곡에 먹인 수 */
    SDL_AudioDeviceID dev;
    SDL_atomic_t cb_frames;     /* 콜백이 뽑은 프레임 수(검증용) */
    /* K-093c: 헤드리스 콜백 캡처(mplaycbwav). cb가 쌓고 시험이 wav로 쓴다. */
    std::vector<int16_t> cap;   /* interleaved stereo S16 */
    bool cap_on;
    /* K-093c: 1초 tick + stall 스로틀 상태(메뉴 스레드) */
    unsigned last_tick_ms;
    unsigned last_tick_cb;
    unsigned last_stall_ms;
    /* K-089: 실제 신스 출력 탭(오실로스코프·스펙트럼용). cb(오디오 실)가 쓰고
     * draw(메뉴 실)가 읽는다. 단일 생산·소비 + 16비트 찢김은 눈에 안 보임. */
    static const int WAVN = 4096;
    int16_t wav_ring[WAVN];
    SDL_atomic_t wav_wpos;      /* 다음에 쓸 자리(단조 증가, &4095로 인덱스) */
    SDL_atomic_t wav_peak;      /* 마지막 콜백의 |peak| (정지=0) */
    /* K-089: 스펙트럼 캐시(고정 CPU: 120ms마다 128pt 1회) */
    float spec_mag[64];
    unsigned spec_ms;
    /* K-089: 폴더(곡 목록과 분리). set_browse가 채운다. */
    std::vector<std::string> bdirs; /* U8 하위 폴더명(정렬) */
    std::string err;    /* 마지막 오류(장치·신스 열기 실패 등) */
    bool begun;         /* synth begin 성공 상태 */
};
static st g;
static bool g_init;
static std::string g_romdir;   /* K-093c: MT-32 실롬 탐색 덮개(시험 전용) — 정의는 init_once 뒤 */
static void init_once(void) {
    if (g_init) return;
    g_init = true;
    g.cur = -1; g.playing = false; g.paused = false;
    g.repeat = 0; g.synth = 0;
    for (int i = 0; i < 16; i++) {
        g.muted[i] = false; g.prog[i] = 0; g.vel[i] = 0; g.last_ms[i] = 0;
    }
    g.drum_key = -1; g.ei = 0; g.si = 0; g.t0 = 0; g.base = 0; g.pos = 0;
    g.fed = 0; g.noteon = 0; g.dev = 0; g.begun = false;
    g.cap.clear(); g.cap_on = false;   /* K-093c */
    g.last_tick_ms = 0; g.last_tick_cb = 0; g.last_stall_ms = 0;   /* K-093c */
    g_romdir.clear();   /* K-093c */
    SDL_AtomicSet(&g.cb_frames, 0);
    for (int i = 0; i < st::WAVN; i++) g.wav_ring[i] = 0;
    SDL_AtomicSet(&g.wav_wpos, 0);
    SDL_AtomicSet(&g.wav_peak, 0);
    for (int i = 0; i < 64; i++) g.spec_mag[i] = 0.0f;
    g.spec_ms = 0;
}
static void set_romdir(const char *r) { init_once(); g_romdir = (r && r[0]) ? r : ""; }
} /* namespace */
static int wav_peak(void);   /* K-093c: 아래 정의(전방 선언 — poll tick이 쓴다, khmp 스코프) */

static void all_notes_off(void) {
#ifdef KH_USE_FLUIDSYNTH
    init_once();
    for (int ch = 0; ch < 16; ch++) {
        unsigned char m[3];
        m[0] = (unsigned char)(0xB0 | ch); m[1] = 64; m[2] = 0;
        kh_midi_data_sel(m, 3);
        m[1] = 123; m[2] = 0;
        kh_midi_data_sel(m, 3);
    }
#endif
}

/* 목록 교체: path(이미 ACP)·name(U8) 쌍. 파서 오류는 곡에 남기고 건너뛰지 않는다. */
static void build_grid(song &s);   /* K-089: 아래 정의 */
/* K-090: 한 곡 적재. .mid는 그대로, .rcp/.r36/.g36/.mcp/.mmd는 메모리에서
 * SMF로 변환해 파싱. CM6/GSD는 같은 폴더에 있으면 SysEx로 함께 넣고,
 * 없으면 conv에 표시만 한다. 게임 곡 파일은 저장소에 넣지 않는다(읽기만). */
static bool read_bytes(const char *path, std::vector<unsigned char> &out,
                       size_t cap) {
    out.clear();
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    unsigned char b[4096];
    size_t n;
    while ((n = fread(b, 1, sizeof b, f)) > 0) {
        if (out.size() + n > cap) { fclose(f); out.clear(); return false; }
        out.insert(out.end(), b, b + n);
    }
    fclose(f);
    return !out.empty();
}

static bool load_one(const std::string &path, song &s) {
    s.path = path;
    s.conv.clear();
    const char *ek = kh_rcpm_ext_kind(path.c_str());
    if (!ek) {
        s.ok = kh_smf_parse_file(path.c_str(), s.smf);
        if (!s.ok) { s.dur = 0.0; s.err = s.smf.err; return false; }
    } else {
        std::vector<unsigned char> in;
        uint8_t *o = NULL;
        uint32_t ol = 0;
        int ntrk = 0;
        char err[128] = { 0 }, cm[128] = { 0 };
        int rc = -1;
        if (!read_bytes(path.c_str(), in, (size_t)(32 << 20))) {
            s.ok = false; s.dur = 0.0; s.err = "읽기 실패";
            return false;
        }
        const char *dk = kh_rcpm_data_kind(&in[0], (uint32_t)in.size());
        if (!dk) {
            s.ok = false; s.dur = 0.0; s.err = "형식 미지원";
            return false;
        }
        if (!strcmp(dk, "mmd")) {
            rc = kh_rcpm_mmd_to_smf(&in[0], (uint32_t)in.size(), &o, &ol,
                                    &ntrk, err, sizeof err);
            if (rc == 0) s.conv = "MMD";
        } else if (!strcmp(dk, "rcp")) {
            std::vector<unsigned char> cb, g1, g2;
            const uint8_t *cp = NULL, *p1 = NULL, *p2 = NULL;
            uint32_t cl = 0, l1 = 0, l2 = 0;
            char rcm[20] = { 0 }, rg1[20] = { 0 }, rg2[20] = { 0 };
            std::string pre;
            { size_t sl = path.find_last_of("/\\");
              pre = (sl == std::string::npos) ? std::string()
                                             : path.substr(0, sl + 1); }
            if (kh_rcpm_rcp_refs(&in[0], (uint32_t)in.size(), rcm,
                                 sizeof rcm, rg1, sizeof rg1, rg2,
                                 sizeof rg2) >= 2) {
                if (rcm[0] && read_bytes((pre + rcm).c_str(), cb,
                                         (size_t)(4 << 20))) {
                    cp = &cb[0]; cl = (uint32_t)cb.size();
                }
                if (rg1[0] && read_bytes((pre + rg1).c_str(), g1,
                                         (size_t)(4 << 20))) {
                    p1 = &g1[0]; l1 = (uint32_t)g1.size();
                }
                if (rg2[0] && read_bytes((pre + rg2).c_str(), g2,
                                         (size_t)(4 << 20))) {
                    p2 = &g2[0]; l2 = (uint32_t)g2.size();
                }
            }
            rc = kh_rcpm_rcp_to_smf(&in[0], (uint32_t)in.size(), cp, cl,
                                    p1, l1, p2, l2, &o, &ol, &ntrk, err,
                                    sizeof err, cm, sizeof cm);
            if (rc == 0) {
                s.conv = "RCP";
                if (cm[0]) { s.conv += " "; s.conv += cm; }
            }
        } else {
            s.ok = false; s.dur = 0.0; s.err = "형식 미지원";
            return false;
        }
        if (rc != 0 || !o) {
            s.ok = false; s.dur = 0.0;
            s.err = err[0] ? err : "변환 실패";
            if (o) free(o);
            return false;
        }
        s.ok = kh_smf_parse_mem(o, ol, s.smf);
        free(o);
        if (!s.ok) { s.dur = 0.0; s.err = s.smf.err; return false; }
    }
    kh_smf_time(s.smf);
    { double last = 0.0;
      if (!s.smf.evs.empty() && s.smf.evs.back().sec > last)
          last = s.smf.evs.back().sec;
      if (!s.smf.sxs.empty() && s.smf.sxs.back().sec > last)
          last = s.smf.sxs.back().sec;
      s.dur = last + 2.0; }
    build_grid(s);
    return true;
}
static void set_list(const std::vector<std::string> &paths,
                     const std::vector<std::string> &names) {
    init_once();
    all_notes_off();
    g.songs.clear(); g.cur = -1; g.playing = false; g.paused = false;
    g.ei = g.si = 0; g.pos = 0; g.base = 0;
    for (size_t i = 0; i < paths.size(); i++) {
        song s;
        s.name = i < names.size() ? names[i] : paths[i];
        if (!load_one(paths[i], s)) {
            s.dur = 0.0;
            if (s.err.empty()) s.err = s.smf.err;
        }
        g.songs.push_back(s);
    }
    for (size_t i = 0; i < g.songs.size(); i++)
        if (g.songs[i].ok) { g.cur = (int)i; break; }
}

/* K-089: 트래커 그리드(16분음표 행 × 16채널). 긴 곡은 행을 2배씩 굵게(512행 상한).
 * 같은 칸 첫 note-on만 남긴다(흐름 표시용). */
static void build_grid(song &s) {
    s.tgrid.clear(); s.trows = 0; s.tstep = 0;
    if (!s.ok || s.smf.div == 0) return;
    int step = (int)s.smf.div / 4;
    if (step < 1) step = 1;
    unsigned long last = 0;
    for (size_t i = 0; i < s.smf.evs.size(); i++)
        if (s.smf.evs[i].tick > last) last = s.smf.evs[i].tick;
    long rows = (long)(last / (unsigned long)step) + 1;
    while (rows > 512 && step < (int)s.smf.div) { step *= 2; rows = (long)(last / (unsigned long)step) + 1; }
    if (rows < 1) rows = 1;
    if (rows > 512) rows = 512;
    s.tstep = step; s.trows = (int)rows;
    s.tgrid.assign((size_t)rows * 16, (int8_t)-1);
    for (size_t i = 0; i < s.smf.evs.size(); i++) {
        const kh_smf_ev &e = s.smf.evs[i];
        if ((e.m[0] & 0xF0) != 0x90 || e.n < 3 || e.m[2] == 0) continue;
        long r = (long)(e.tick / (unsigned long)step);
        if (r < 0 || r >= rows) continue;
        int ch = e.m[0] & 0x0F;
        int8_t &c = s.tgrid[(size_t)r * 16 + (size_t)ch];
        if (c < 0) c = (int8_t)e.m[1];
    }
}

/* K-089: 폴더 내용 교체(dirs=U8 하위 폴더명 + path/name 쌍). set_list와 같이
 * 파싱·시간·그리드를 만든다. 곡 선택(cur)은 유지 불가라 처음으로 맞춘다. */
static void set_browse(const std::vector<std::string> &dirs,
                       const std::vector<std::string> &paths,
                       const std::vector<std::string> &names) {
    init_once();
    all_notes_off();
    g.bdirs = dirs;
    g.songs.clear(); g.cur = -1; g.playing = false; g.paused = false;
    g.ei = g.si = 0; g.pos = 0; g.base = 0;
    for (size_t i = 0; i < paths.size(); i++) {
        song s;
        s.name = i < names.size() ? names[i] : paths[i];
        if (!load_one(paths[i], s)) {
            s.dur = 0.0;
            if (s.err.empty()) s.err = s.smf.err;
        }
        g.songs.push_back(s);
    }
    for (size_t i = 0; i < g.songs.size(); i++)
        if (g.songs[i].ok) { g.cur = (int)i; break; }
}

static int dir_count(void) { init_once(); return (int)g.bdirs.size(); }
static const std::string &dir_name(int i) { init_once(); return g.bdirs[(size_t)i]; }

static int song_count(void) { init_once(); return (int)g.songs.size(); }
static int song_cur(void) { init_once(); return g.cur; }

static bool backend_ensure(void) {
#ifdef KH_USE_FLUIDSYNTH
    init_once();
    if (kh_midi_ready_sel() == 0 && kh_midi_want() == g.synth && g.begun) return true;
    kh_midi_set_rate(RATE);
    struct kh_mpu401_begin_arg ba;
    ba.resolved = 1; ba.sf_name = ""; ba.sf_dir = ""; ba.rate = RATE;
    int rc = kh_midi_begin_sel(g.synth, &ba, g_romdir.empty() ? NULL : g_romdir.c_str());   /* K-093c: 시험 romdir 덮개(비우면 기본 탐색) */
    if (rc != 0 || kh_midi_ready_sel() != 0) {
        g.err = "신스 열기 실패";
        g.begun = false;
        return false;
    }
    g.begun = true;
    g.err.clear();
    return true;
#else
    init_once();
    g.err = "이 빌드는 MIDI 없음";
    return false;
#endif
}

static void song_reset_counters(void) {
    init_once();
    g.ei = 0; g.si = 0; g.pos = 0; g.fed = 0; g.noteon = 0;
    for (int i = 0; i < 16; i++) { g.prog[i] = 0; g.vel[i] = 0; }
    g.drum_key = -1;
}

/* i번 곡을 처음부터 재생(신스 준비 포함). 실패면 err에 이유. */
static bool play_at(int i) {
    init_once();
    if (i < 0 || i >= (int)g.songs.size() || !g.songs[(size_t)i].ok) return false;
    if (!backend_ensure()) { g.playing = false; return false; }
    all_notes_off();
#ifdef KH_USE_FLUIDSYNTH
    kh_midi_clear_mem();   /* K-094: 새 곡 시작=기억 비우기(이전 곡 SysEx가 전환 재전송에 섞이지 않게) */
#endif
    g.cur = i;
    song_reset_counters();
    g.base = 0.0;
    g.t0 = SDL_GetTicks();
    g.playing = true; g.paused = false;
    return true;
}

static void wav_clear(void);   /* K-089: 아래 정의(정지=파형 0) */
static void stop(void) {
    init_once();
    all_notes_off();
    g.playing = false; g.paused = false;
    wav_clear();   /* K-089: 정지=파형 0 */
}

static void pause_toggle(void) {
    init_once();
    if (!g.playing) {
        if (g.cur >= 0 && g.paused) {   /* 이어듣기 */
            g.t0 = SDL_GetTicks();
            g.playing = true; g.paused = false;
        }
        return;
    }
    g.base = g.pos;
    g.playing = false; g.paused = true;
    all_notes_off();
    wav_clear();   /* K-094: 일시정지=파형·스펙트럼 0 */
}

static void restart(void) {
    init_once();
    if (g.cur >= 0) play_at(g.cur);
}

static void next_song(int d) {
    init_once();
    if (g.songs.empty()) return;
    bool was = g.playing || g.paused;
    int n = (int)g.songs.size(), i = g.cur < 0 ? 0 : g.cur;
    for (int k = 0; k < n; k++) {
        i = (i + d + n) % n;
        if (g.songs[(size_t)i].ok) break;
    }
    if (!g.songs[(size_t)i].ok) return;
    if (was) play_at(i);
    else { all_notes_off(); g.cur = i; song_reset_counters(); }
}

static void cycle_repeat(void) {
    init_once();
    g.repeat = (g.repeat + 1) % 3;
}

/* 음원 전환: notes off 후 begin. ROM 없으면 GM 폴백(문구는 no_rom_note). */
static void switch_synth(int w) {
    init_once();
    if (w < 0 || w > 2) w = 0;
    all_notes_off();
    g.synth = w;
    g.begun = false;
    if (!g.playing && !g.paused) return;
#ifdef KH_USE_FLUIDSYNTH
    kh_midi_set_rate(RATE);
    struct kh_mpu401_begin_arg ba;
    ba.resolved = 1; ba.sf_name = ""; ba.sf_dir = ""; ba.rate = RATE;
    if (kh_midi_begin_sel(g.synth, &ba, g_romdir.empty() ? NULL : g_romdir.c_str()) == 0 && kh_midi_ready_sel() == 0)   /* K-093c: 시험 romdir 덮개 */
        g.begun = true;
#endif
    /* 같은 곡 처음부터 다시(프로그램·SysEx 재전송) */
    if (g.cur >= 0) {
        song_reset_counters();
        g.base = 0.0;
        g.t0 = SDL_GetTicks();
        g.playing = true; g.paused = false;
    }
}

static void toggle_mute(int ch) {
    init_once();
    if (ch < 0 || ch >= 16) return;
    g.muted[ch] = !g.muted[ch];
    if (g.muted[ch]) {
#ifdef KH_USE_FLUIDSYNTH
        unsigned char m[3];
        m[0] = (unsigned char)(0xB0 | ch); m[1] = 64; m[2] = 0;
        kh_midi_data_sel(m, 3);
        m[1] = 123; m[2] = 0;
        kh_midi_data_sel(m, 3);
#endif
        g.vel[ch] = 0;
    }
}

/* 메뉴 루프에서 매 프레임: due 이벤트를 신스로. */
static void poll(unsigned now_ms) {
    init_once();
    if (!g.playing || g.cur < 0 || g.cur >= (int)g.songs.size()) return;
#ifdef KH_USE_FLUIDSYNTH
    /* K-093c: 렌더가 안 도는 상태에서는 노트를 밀어 넣지 않는다(링버퍼 폭주 방지).
     * paused(메뉴·백그라운드 mute) / 장치 닫힘 / 신스 미준비는 위치를 얼리고
     * 먹이를 건너뛴다. 게임 믹서 경로·K-077 동작은 그대로(디스패처 불변). */
    {
        bool paused = kh_midi_paused();
        bool devok = (g.dev != 0);
        bool ready = (kh_midi_ready_sel() == 0);
        /* 1초 tick: 콜백 횟수·장치 상태·RMS — 실기 확인 로그(APK 항상 포함). */
        unsigned cb = (unsigned)SDL_AtomicGet(&g.cb_frames);
        if (g.last_tick_ms == 0) { g.last_tick_ms = now_ms; g.last_tick_cb = cb; }
        if (now_ms - g.last_tick_ms >= 1000u) {
            int w = SDL_AtomicGet(&g.wav_wpos);
            double sq = 0.0;
            int nn = 2048;
            for (int i = 0; i < nn; i++) {
                int16_t s = g.wav_ring[(w - nn + i) & (st::WAVN - 1)];
                sq += (double)s * (double)s;
            }
            double rms = nn ? sqrt(sq / (double)nn) : 0.0;
            int peak = wav_peak();
            int cur = kh_midi_current();
            int want = kh_midi_want();
            plog("tick cb=%u(+%u) peak=%d rms=%.1f paused=%d dev=%d be=%d/%d fed=%lu noteon=%lu play=%d",
                cb, cb - g.last_tick_cb, peak, rms,
                paused ? 1 : 0, devok ? 1 : 0, cur, want,
                (unsigned long)g.fed, (unsigned long)g.noteon, g.playing ? 1 : 0);
            g.last_tick_ms = now_ms; g.last_tick_cb = cb;
        }
        if (paused || !devok || !ready) {
            /* 위치 얼림(복귀 뒤 같은 자리에서 재개) + 먹이 중단. */
            g.t0 = now_ms;
            if (now_ms - g.last_stall_ms >= 5000u) {
                g.last_stall_ms = now_ms;
                plog("stall skip-feed paused=%d dev=%d ready=%d fed=%lu noteon=%lu",
                    paused ? 1 : 0, devok ? 1 : 0, ready ? 1 : 0,
                    (unsigned long)g.fed, (unsigned long)g.noteon);
            }
            return;
        }
    }
#endif
    song &s = g.songs[(size_t)g.cur];
    if (!s.ok) return;
    g.pos = g.base + (double)(now_ms - g.t0) / 1000.0;
    for (;;) {
        bool has_e = g.ei < s.smf.evs.size(), has_s = g.si < s.smf.sxs.size();
        if (!has_e && !has_s) break;
        double nt;
        bool take_e;
        if (has_e && has_s) {
            if (s.smf.evs[g.ei].sec <= s.smf.sxs[g.si].sec) {
                nt = s.smf.evs[g.ei].sec; take_e = true;
            } else { nt = s.smf.sxs[g.si].sec; take_e = false; }
        } else if (has_e) { nt = s.smf.evs[g.ei].sec; take_e = true; }
        else { nt = s.smf.sxs[g.si].sec; take_e = false; }
        if (nt > g.pos) break;
        if (take_e) {
            const kh_smf_ev &e = s.smf.evs[g.ei++];
            int ch = e.m[0] & 0x0F, hi = e.m[0] & 0xF0;
            bool is_on = (hi == 0x90 && e.n > 2 && e.m[2] != 0);
            if (is_on && g.muted[ch]) {
                /* 끈 채널 note-on은 버린다(note-off는 항상 먹임). */
            } else {
#ifdef KH_USE_FLUIDSYNTH
                if (kh_midi_data_sel(e.m, (unsigned long)e.n) >= 0) g.fed++;
#else
                (void)0;
#endif
            }
            if (hi == 0x90) {
                if (e.n > 2 && e.m[2] != 0) {
                    if (!g.muted[ch]) {
                        g.vel[ch] = e.m[2]; g.last_ms[ch] = now_ms; g.noteon++;
                        if (ch == 9) g.drum_key = e.m[1];
                    }
                }
            } else if (hi == 0xC0 && e.n > 1) {
                g.prog[ch] = e.m[1] & 0x7F;
            }
        } else {
            const kh_smf_sx &sx = s.smf.sxs[g.si++];
#ifdef KH_USE_FLUIDSYNTH
            if (!sx.blob.empty())
                kh_midi_data_sel(&sx.blob[0], (unsigned long)sx.blob.size());
#endif
        }
    }
    if (g.ei >= s.smf.evs.size() && g.si >= s.smf.sxs.size() && g.pos >= s.dur) {
        if (g.repeat == 1) {
            play_at(g.cur);
        } else if (g.repeat == 2) {
            next_song(1);
            if (!g.playing) play_at(g.cur);
        } else {
            stop();
        }
    }
}

/* ---- device ---- */
static void SDLCALL cb(void *ud, Uint8 *st, int len) {
    (void)ud;
    int n = len / 4;   /* stereo S16 */
    if (n <= 0) return;
    int16_t *o = (int16_t *)st;
    for (int i = 0; i < n * 2; i++) o[i] = 0;
#ifdef KH_USE_FLUIDSYNTH
    kh_midi_render_add_stereo_np(o, n);   /* K-093c: pause 게이트 없음(플레이어 전용). 게임 믹서는 gated 버전 그대로. */
#endif
    /* K-089: 실제 출력 탭(모노 평균). draw 쪽이 오실로스코프·FFT로 읽는다. */
    int w = SDL_AtomicGet(&g.wav_wpos);
    int peak = 0;
    for (int i = 0; i < n; i++) {
        int m = ((int)o[i * 2] + (int)o[i * 2 + 1]) / 2;
        g.wav_ring[(w + i) & (st::WAVN - 1)] = (int16_t)m;
        int a = m < 0 ? -m : m;
        if (a > peak) peak = a;
    }
    SDL_AtomicSet(&g.wav_wpos, w + n);
    SDL_AtomicSet(&g.wav_peak, peak);
    SDL_AtomicAdd(&g.cb_frames, n);
    /* K-093c: 콜백 캡처(헤드리스 mplaycbwav — 장치로 나가는 버퍼 그대로). */
    if (g.cap_on) {
        size_t was = g.cap.size();
        g.cap.resize(was + (size_t)n * 2);
        memcpy(&g.cap[was], o, (size_t)n * 2 * sizeof(int16_t));
    }
}

/* K-089: 파형 탭 비우기(정지=0 표시). 오디오 실과 경합해도 눈에 안 보임. */
static void wav_clear(void) {
    init_once();
    for (int i = 0; i < st::WAVN; i++) g.wav_ring[i] = 0;
    SDL_AtomicSet(&g.wav_wpos, 0);
    SDL_AtomicSet(&g.wav_peak, 0);
    for (int i = 0; i < 64; i++) g.spec_mag[i] = 0.0f;
}

/* K-089: 마지막 콜백 |peak| (헤드리스 검증·무음 판정용). */
static int wav_peak(void) { init_once(); return SDL_AtomicGet(&g.wav_peak); }

/* K-089: 128pt 실수 FFT 크기(64빈). draw 실에서 120ms마다 1회. */
/* K-094: 정지·끝·일시정지(!playing)에서는 꼬리 잔향으로 다시 채우지 않고 0 유지. */
static void fft128(float *re, float *im) {
    for (int len = 2; len <= 128; len <<= 1) {
        float ang = -2.0f * 3.14159265f / (float)len;
        float wr = cosf(ang), wi = sinf(ang);
        for (int b = 0; b < 128; b += len) {
            float cr = 1.0f, ci = 0.0f;
            for (int j = 0; j < len / 2; j++) {
                float tr = cr * re[b + j + len / 2] - ci * im[b + j + len / 2];
                float ti = cr * im[b + j + len / 2] + ci * re[b + j + len / 2];
                re[b + j + len / 2] = re[b + j] - tr;
                im[b + j + len / 2] = im[b + j] - ti;
                re[b + j] += tr;
                im[b + j] += ti;
                float nr = cr * wr - ci * wi;
                ci = cr * wi + ci * wr;
                cr = nr;
            }
        }
    }
}

/* K-089: 링에서 최신 256개 → 128평균 → Hann → FFT → 64빈 캐시. */
static void spec_update(unsigned now_ms) {
    init_once();
    if (!g.playing) {   /* K-094: 재생 중이 아니면 캐시를 0으로 고정(꼬리 FFT 금지) */
        for (int i = 0; i < 64; i++) g.spec_mag[i] = 0.0f;
        g.spec_ms = now_ms;
        return;
    }
    if (now_ms - g.spec_ms < 120u) return;
    g.spec_ms = now_ms;
    int w = SDL_AtomicGet(&g.wav_wpos);
    float re[128], im[128];
    for (int i = 0; i < 128; i++) {
        int a = g.wav_ring[(w - 256 + i * 2) & (st::WAVN - 1)];
        int b = g.wav_ring[(w - 256 + i * 2 + 1) & (st::WAVN - 1)];
        float v = (float)(a + b) * 0.5f / 32768.0f;
        float hn = 0.5f - 0.5f * cosf(2.0f * 3.14159265f * (float)i / 127.0f);
        re[i] = v * hn; im[i] = 0.0f;
    }
    fft128(re, im);
    for (int i = 0; i < 64; i++)
        g.spec_mag[i] = sqrtf(re[i] * re[i] + im[i] * im[i]);
}

/* K-089: pos(초)→tick (템포맵 역산. 트래커 현재 행용). */
static unsigned long tick_now(void) {
    init_once();
    if (g.cur < 0 || g.cur >= (int)g.songs.size()) return 0;
    const kh_smf_song &sm = g.songs[(size_t)g.cur].smf;
    if (sm.div == 0 || sm.tmap.empty()) return 0;
    double sec = g.pos, acc = 0.0;
    unsigned long pt = 0, us = sm.tmap[0].us;
    for (size_t i = 1; i < sm.tmap.size(); i++) {
        unsigned long tk = sm.tmap[i].tick;
        double seg = (double)(tk - pt) * (double)us / 1e6 / (double)sm.div;
        if (acc + seg >= sec) {
            double left = sec - acc;
            return pt + (unsigned long)(left * 1e6 * (double)sm.div / (double)us);
        }
        acc += seg; pt = tk; us = sm.tmap[i].us;
    }
    if (us == 0) return pt;
    double left = sec - acc;
    if (left < 0) left = 0;
    return pt + (unsigned long)(left * 1e6 * (double)sm.div / (double)us);
}

/* K-089: MT-32 액정 문구. GM이면 빈 문자열. MT-32/CM-32L 요청인데 ROM이 없어
 * GM으로 떨어졌으면 폴백 안내(읽기만). 진짜 MT-32가 열렸으면 munt 표시 상태. */
static std::string lcd_text(void) {
    init_once();
    if (g.synth == 0) return std::string();
#ifdef KH_USE_FLUIDSYNTH
    const char *nn = kh_midi_no_rom_note();   /* 폴백이면 안내가 우선 */
    if (nn && nn[0]) return std::string(phr_(nn));
    if (g.begun) {
        char b[24];
        if (kh_midi_lcd_text(b, sizeof b) == 0 && b[0]) return std::string(b);
    }
#endif
    return std::string();
}

/* K-089: MIDI 음이름(C4·F#2, 없으면 "--"). */
static const char *note_name(int n) {
    static char b[8];
    if (n < 0 || n > 127) return "--";
    static const char *nm[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    snprintf(b, sizeof b, "%s%d", nm[n % 12], n / 12 - 1);
    return b;
}


static bool audio_open(std::string &err) {
    init_once();
    if (g.dev) return true;
    SDL_AudioSpec w, h;
    SDL_zero(w); SDL_zero(h);
    w.freq = (int)RATE; w.format = AUDIO_S16SYS; w.channels = 2;
    w.samples = 2048; w.callback = cb; w.userdata = NULL;
    g.dev = SDL_OpenAudioDevice(NULL, 0, &w, &h, 0);
    if (!g.dev) {
        err = SDL_GetError();
#ifdef __ANDROID__
        if (g_khmix_dev && g_khmix_freq == (int)RATE) {   /* K-140: 코어 믹서 장치를 빌린다 */
            SDL_LockAudioDevice(g_khmix_dev); g_khmix_over = cb; SDL_UnlockAudioDevice(g_khmix_dev);
            SDL_PauseAudioDevice(g_khmix_dev, 0);
            g.dev = KHMIX_BORROWED; err.clear();
            return true;
        }
#endif
        return false;
    }
    if (h.freq != (int)RATE || h.format != AUDIO_S16SYS || h.channels != 2) {
        SDL_CloseAudioDevice(g.dev); g.dev = 0;
        /* K-093c: 안드 실기 판정용으로 얻은 값도 남긴다(허용 변경 0이라 SDL이
         * 변환하므로 보통 RATE/S16/2ch 그대로 — 다르면 이 문구가 근거). */
        char b[192];
        snprintf(b, sizeof b, "오디오 형식 불일치 want=%d/S16/2ch got=%d/%d/%dch",
            (int)RATE, (int)h.freq, (int)h.format, (int)h.channels);
        err = b;
        return false;
    }
    SDL_PauseAudioDevice(g.dev, 0);
    return true;
}

static void audio_close(void) {
    init_once();
    if (!g.dev) return;
#ifdef __ANDROID__
    if (g.dev == KHMIX_BORROWED) { SDL_LockAudioDevice(g_khmix_dev); g_khmix_over = NULL; SDL_UnlockAudioDevice(g_khmix_dev); g.dev = 0; return; }
#endif
    SDL_PauseAudioDevice(g.dev, 1);
    SDL_CloseAudioDevice(g.dev);
    g.dev = 0;
}

static bool audio_is_open(void) { init_once(); return g.dev != 0; }

/* K-093c: 콜백 캡처 제어(헤드리스 mplaycbwav — 장치로 나가는 버퍼를 wav로).
 * 제품 재생 경로와 같은 cb를 그대로 떠서 RMS를 잰다(offline 렌더 아님). */
static void cap_start(void) { init_once(); g.cap.clear(); g.cap_on = true; }
static void cap_stop(void) { init_once(); g.cap_on = false; }
static bool cap_wav_write(const char *path, double &rms, int &peak) {
    init_once();
    rms = 0.0; peak = 0;
    if (!path || !path[0] || g.cap.empty()) return false;
    double sum = 0.0;
    for (size_t i = 0; i < g.cap.size(); i++) {
        int s = g.cap[i];
        sum += (double)s * (double)s;
        int a = s < 0 ? -s : s;
        if (a > peak) peak = a;
    }
    rms = sqrt(sum / (double)g.cap.size());
    FILE *f = fopen(path, "wb");
    if (!f) return false;
    unsigned datasz = (unsigned)g.cap.size() * 2u;
    unsigned char h[44];
    memcpy(h, "RIFF", 4);
    h[4] = (unsigned char)((36 + datasz) & 0xFF);
    h[5] = (unsigned char)(((36 + datasz) >> 8) & 0xFF);
    h[6] = (unsigned char)(((36 + datasz) >> 16) & 0xFF);
    h[7] = (unsigned char)(((36 + datasz) >> 24) & 0xFF);
    memcpy(h + 8, "WAVEfmt ", 8);
    h[16] = 16; h[17] = h[18] = h[19] = 0;
    h[20] = 1; h[21] = 0; h[22] = 2; h[23] = 0;
    h[24] = (unsigned char)(RATE & 0xFF); h[25] = (unsigned char)((RATE >> 8) & 0xFF);
    h[26] = (unsigned char)((RATE >> 16) & 0xFF); h[27] = (unsigned char)((RATE >> 24) & 0xFF);
    unsigned br = RATE * 4u;
    h[28] = (unsigned char)(br & 0xFF); h[29] = (unsigned char)((br >> 8) & 0xFF);
    h[30] = (unsigned char)((br >> 16) & 0xFF); h[31] = (unsigned char)((br >> 24) & 0xFF);
    h[32] = 4; h[33] = 0; h[34] = 16; h[35] = 0;
    memcpy(h + 36, "data", 4);
    h[40] = (unsigned char)(datasz & 0xFF); h[41] = (unsigned char)((datasz >> 8) & 0xFF);
    h[42] = (unsigned char)((datasz >> 16) & 0xFF); h[43] = (unsigned char)((datasz >> 24) & 0xFF);
    bool wok = fwrite(h, 1, 44, f) == 44 &&
        fwrite(&g.cap[0], 2, g.cap.size(), f) == g.cap.size();
    fclose(f);
    return wok;
}

/* ---- 헤드리스 검증용 오프라인 렌더: 새 파서 -> 디스패처 -> wav ----
 * be 0 GM · 1 MT-32 · 2 CM-32L. SDL 장치 없이 합성기만 돌린다. */
struct offstat { long fed, noteon; long long frames; double rms; int peak; };

static bool render_offline(int be, const char *smf, const char *wav,
                           const char *romdir, offstat &st, std::string &err) {
    st.fed = 0; st.noteon = 0; st.frames = 0; st.rms = 0.0; st.peak = 0;
#ifdef KH_USE_FLUIDSYNTH
    init_once();
    song s;
    s.ok = kh_smf_parse_file(smf, s.smf);
    if (!s.ok) { err = s.smf.err; return false; }
    kh_smf_time(s.smf);
    if (be < 0 || be > 2) be = 0;
    kh_midi_set_rate(RATE);
    struct kh_mpu401_begin_arg ba;
    ba.resolved = 1; ba.sf_name = ""; ba.sf_dir = ""; ba.rate = RATE;
    if (kh_midi_begin_sel(be, &ba, romdir && romdir[0] ? romdir : NULL) != 0 ||
        kh_midi_ready_sel() != 0) {
        err = "신스 열기 실패"; return false;
    }
    double sec = 0.0, sum = 0.0;
    long long nsamp = 0;
    int peak = 0, noteon = 0;
    long fed = 0;
    size_t ei = 0, si = 0, ti = 0;
    static int16_t rb[4096 * 2];
    std::vector<int16_t> out;   /* 함수 범위(루프 밖 wav 쓰기에서 읽음) */
    out.reserve(1 << 20);
    double last = 0.0;
    if (!s.smf.evs.empty() && s.smf.evs.back().sec > last)
        last = s.smf.evs.back().sec;
    if (!s.smf.sxs.empty() && s.smf.sxs.back().sec > last)
        last = s.smf.sxs.back().sec;
    double end = last + 2.0;
    for (;;) {
        double nt = end;
        bool has_e = ei < s.smf.evs.size(), has_s = si < s.smf.sxs.size();
        if (!has_e && !has_s && sec >= end) break;
        if (has_e && s.smf.evs[ei].sec < nt) nt = s.smf.evs[ei].sec;
        if (has_s && s.smf.sxs[si].sec < nt) nt = s.smf.sxs[si].sec;
        if (nt > end) nt = end;
        double dt = nt - sec;
        if (dt < 0) dt = 0;
        long frames = (long)(dt * (double)RATE);
        if (frames > (long)RATE * 120) frames = (long)RATE * 120;
        while (frames > 0) {
            long n = frames > 4096 ? 4096 : frames;
            for (long k = 0; k < n * 2; k++) rb[k] = 0;
            if (kh_midi_render_add_stereo(rb, (int)n) != 0) {
                kh_midi_end_sel(); err = "render 실패"; return false;
            }
            for (long k = 0; k < n; k++) {
                int L = rb[k * 2], R = rb[k * 2 + 1];
                out.push_back((int16_t)L); out.push_back((int16_t)R);
                sum += (double)L * L + (double)R * R;
                int aL = L < 0 ? -L : L, aR = R < 0 ? -R : R;
                if (aL > peak) peak = aL;
                if (aR > peak) peak = aR;
            }
            nsamp += n; frames -= n;
        }
        sec = nt;
        while (ei < s.smf.evs.size() && s.smf.evs[ei].sec <= sec + 1e-9) {
            const kh_smf_ev &e = s.smf.evs[ei++];
            if (kh_midi_data_sel(e.m, (unsigned long)e.n) >= 0) {
                fed++;
                if ((e.m[0] & 0xF0) == 0x90 && e.n > 2 && e.m[2]) noteon++;
            }
        }
        while (si < s.smf.sxs.size() && s.smf.sxs[si].sec <= sec + 1e-9) {
            const kh_smf_sx &sx = s.smf.sxs[si++];
            if (!sx.blob.empty())
                kh_midi_data_sel(&sx.blob[0], (unsigned long)sx.blob.size());
        }
        (void)ti;
        if (!has_e && !has_s) break;
    }
    bool wok = false;
    {   /* 16-bit stereo wav */
        FILE *f = fopen(wav, "wb");
        if (f) {
            unsigned datasz = (unsigned)out.size() * 2u;
            unsigned char h[44];
            memcpy(h, "RIFF", 4);
            h[4] = (unsigned char)((36 + datasz) & 0xFF);
            h[5] = (unsigned char)(((36 + datasz) >> 8) & 0xFF);
            h[6] = (unsigned char)(((36 + datasz) >> 16) & 0xFF);
            h[7] = (unsigned char)(((36 + datasz) >> 24) & 0xFF);
            memcpy(h + 8, "WAVEfmt ", 8);
            h[16] = 16; h[17] = h[18] = h[19] = 0;
            h[20] = 1; h[21] = 0; h[22] = 2; h[23] = 0;
            h[24] = (unsigned char)(RATE & 0xFF); h[25] = (unsigned char)((RATE >> 8) & 0xFF);
            h[26] = (unsigned char)((RATE >> 16) & 0xFF); h[27] = (unsigned char)((RATE >> 24) & 0xFF);
            unsigned br = RATE * 4u;
            h[28] = (unsigned char)(br & 0xFF); h[29] = (unsigned char)((br >> 8) & 0xFF);
            h[30] = (unsigned char)((br >> 16) & 0xFF); h[31] = (unsigned char)((br >> 24) & 0xFF);
            h[32] = 4; h[33] = 0; h[34] = 16; h[35] = 0;
            memcpy(h + 36, "data", 4);
            h[40] = (unsigned char)(datasz & 0xFF); h[41] = (unsigned char)((datasz >> 8) & 0xFF);
            h[42] = (unsigned char)((datasz >> 16) & 0xFF); h[43] = (unsigned char)((datasz >> 24) & 0xFF);
            wok = fwrite(h, 1, 44, f) == 44 &&
                fwrite(out.data(), 2, out.size(), f) == out.size();
            fclose(f);
        }
    }
    kh_midi_end_sel();
    if (!wok) { err = "wav 쓰기 실패"; return false; }
    st.fed = fed; st.noteon = noteon; st.frames = nsamp;
    st.rms = nsamp ? sqrt(sum / (double)(nsamp * 2)) : 0.0;
    st.peak = peak;
    return true;
#else
    (void)be; (void)smf; (void)wav;
    err = "이 빌드는 MIDI 없음";
    return false;
#endif
}

/* 화면 진입/이탈: 들어갈 땐 장치+신스, 나갈 땐 정지+장치 닫기(신스는 게임 설정으로). */
static bool enter(std::string &err) {
    init_once();
    if (!backend_ensure()) { err = g.err; return false; }
#ifdef KH_USE_FLUIDSYNTH
    /* K-093c: 낡은 pause 해제(게임 중 메뉴·백그라운드 mute가 플레이어 프로세스에
     * 남아 있으면 렌더가 영구 무음 + 노트만 쌓인다(토르 K093a 로그와 동일).
     * 디스패처 게이트·K-077 동작은 불변 — 입장 시점 1회 해제만 한다. */
    {
        bool was = kh_midi_paused();
        if (was) kh_midi_pause(false);
        plog("enter synth=%d begun=%d was_paused=%d", g.synth, g.begun ? 1 : 0, was ? 1 : 0);
    }
#endif
    if (!audio_open(err)) { plog("enter audio FAIL %s", err.c_str()); return false; }
    plog("enter audio OK dev=%d", (int)(g.dev != 0));
    g.last_tick_ms = 0; g.last_tick_cb = (unsigned)SDL_AtomicGet(&g.cb_frames);
    return true;
}

static void exit(void) {
    init_once();
    cap_stop();   /* K-093c: 캡처 중단(시험) */
    stop();
    audio_close();
    plog("exit");
}

} /* namespace khmp */
