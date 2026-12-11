/* kh_midi_win32.cpp -- K-173 bodies: 실기 MIDI 출력 백엔드 (Windows winmm).
 *
 * Compiled only when defined(_WIN32) && defined(KH_USE_FLUIDSYNTH).
 * 그 밖에서는 빈 TU (안드 빌드 불변, common_srcs.tsv·안드 목록 손대지 않음).
 * 윈도 링크는 기존 KH_LIBS_SYS의 winmm.lib (CMakeLists 변경은 kh_obj 1줄뿐).
 */
#if defined(_WIN32) && defined(KH_USE_FLUIDSYNTH)

#include "midi/kh_midi_win32.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <mmsystem.h>

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

/* 로그 1줄. check_android_stderr.py 규칙: stderr 호출은 #ifndef __ANDROID__
 * 안에만 (이 파일은 윈도 전용이지만 스캔 대상). */
static void xlog(const char *fmt, ...) {
#ifndef __ANDROID__
    char b[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(b, sizeof b, fmt, ap);
    va_end(ap);
    b[sizeof b - 1] = '\0';
    fprintf(stderr, "%s\n", b);
    fflush(stderr);
#else
    (void)fmt;
#endif
}

struct XState {
    HMIDIOUT out;
    HANDLE ev;
    bool open;
    bool delay_sysex;
    std::string opened_as; /* 열린 devconf 원문 (장치 바뀜 감지용) */
    /* UART 파서 (fluid feed와 같은 상태 기계, 전송만 winmm). */
    unsigned char rs;
    unsigned char buf[2];
    int want;
    int have;
    unsigned char sx[4096];
    int sx_len;
    int sx_on;
    unsigned long bytes;
    unsigned long noteon;
    FILE *dump;
};

static XState g_x = { NULL, NULL, false, false, std::string(),
                      0, { 0, 0 }, 0, 0, { 0 }, 0, 0, 0, 0, NULL };

static std::string x_lower(const std::string &s) {
    std::string o = s;
    for (size_t i = 0; i < o.size(); i++)
        if (o[i] >= 'A' && o[i] <= 'Z') o[i] = (char)(o[i] - 'A' + 'a');
    return o;
}

static std::string x_trim(const std::string &s) {
    size_t b = 0;
    while (b < s.size() && (unsigned char)s[b] <= 0x20) b++;
    size_t e = s.size();
    while (e > b && (unsigned char)s[e - 1] <= 0x20) e--;
    return s.substr(b, e - b);
}

/* 덤프 열기(시험용): KH_EXT_DUMP 가 있을 때만 (SetEnvironmentVariable도 보임).
 * K-181a 큐하치 직접 수정(팀장 #2617): 평소 사용에서는 파일을 만들지 않는다 - 되돌리지 말 것. */
static void x_dump_open(void) {
    if (g_x.dump != NULL) return;
    char ep[260];
    DWORD en = GetEnvironmentVariableA("KH_EXT_DUMP", ep, sizeof ep - 1);
    if (en == 0 || en >= sizeof ep - 1) return;
    const char *path = ep;
    g_x.dump = fopen(path, "wb");
    if (g_x.dump != NULL) xlog("K173 ext dump=%s", path);
    else xlog("K173 ext dump 열기 실패 %s", path);
}

static void x_dump_close(void) {
    if (g_x.dump != NULL) { fclose(g_x.dump); g_x.dump = NULL; }
}

static void x_dump_write(const unsigned char *d, unsigned n) {
    if (g_x.dump == NULL || d == NULL || n == 0) return;
    fwrite(d, 1, n, g_x.dump);
    fflush(g_x.dump);
}

/* 채널 메시지 1개를 ShortMsg로. 덤프가 먼저 (호출 직전 바이트). */
static int x_play_msg(unsigned char st, unsigned char a, unsigned char b,
                      int have_b) {
    if (!g_x.open || g_x.out == NULL) return -1;
    unsigned char m[3];
    m[0] = st; m[1] = a; m[2] = b;
    x_dump_write(m, have_b ? 3u : 2u);
    DWORD w = (DWORD)st | ((DWORD)a << 8) | ((DWORD)(have_b ? b : 0) << 16);
    MMRESULT r = midiOutShortMsg(g_x.out, w);
    if (r != MMSYSERR_NOERROR) { xlog("K173 ext ShortMsg 실패 rc=%u", (unsigned)r); return -1; }
    if ((st & 0xF0) == 0x90 && b != 0) g_x.noteon++;
    return 1;
}

/* SysEx 1개를 LongMsg로 (원본 PlaySysex 206-250행 뼈대: 2초 대기·헤더).
 * VSC midi_helper.dll·MS 마스터볼륨 가로채기는 없음 (헤더 주석 참조). */
static int x_play_sysex(const unsigned char *d, unsigned n) {
    if (!g_x.open || g_x.out == NULL) return -1;
    if (d == NULL || n < 2) return 0;
    if (WaitForSingleObject(g_x.ev, 2000) == WAIT_TIMEOUT) {
        xlog("K173 ext LongMsg 대기 초과");
        return -1;
    }
    x_dump_write(d, n);
    static MIDIHDR hdr;
    midiOutUnprepareHeader(g_x.out, &hdr, sizeof(hdr));
    memset(&hdr, 0, sizeof(hdr));
    /* K-181a (팀장 #2617): 비동기 전송 중 g_x.sx 가 덮이지 않게 전송 전용 버퍼로 옮긴다(앞 전송 완료는 위에서 대기). */
    static unsigned char tx[sizeof g_x.sx];
    if (n > sizeof tx) n = (unsigned)sizeof tx;
    memcpy(tx, d, n);
    hdr.lpData = (LPSTR)tx;
    hdr.dwBufferLength = (DWORD)n;
    hdr.dwBytesRecorded = (DWORD)n;
    MMRESULT r = midiOutPrepareHeader(g_x.out, &hdr, sizeof(hdr));
    if (r != MMSYSERR_NOERROR) { xlog("K173 ext Prepare 실패 rc=%u", (unsigned)r); return -1; }
    ResetEvent(g_x.ev);
    r = midiOutLongMsg(g_x.out, &hdr, sizeof(hdr));
    if (r != MMSYSERR_NOERROR) {
        xlog("K173 ext LongMsg 실패 rc=%u", (unsigned)r);
        SetEvent(g_x.ev);
        return -1;
    }
    if (g_x.delay_sysex) Sleep(5); /* midiconfig delaysysex 근사 */
    return 1;
}

/* 원본 Reset(275행): GM1 리셋 + GS 리셋 SysEx. */
static void x_reset_sysex(void) {
    static const unsigned char gm1[] = { 0xF0, 0x7E, 0x7F, 0x09, 0x01, 0xF7 };
    static const unsigned char gs[] = { 0xF0, 0x41, 0x10, 0x42, 0x12, 0x40,
                                        0x00, 0x7F, 0x00, 0x41, 0xF7 };
    x_play_sysex(gm1, sizeof gm1);
    x_play_sysex(gs, sizeof gs);
}

static int x_want_for(unsigned char st) {
    int hi = st & 0xF0;
    if (hi == 0xC0 || hi == 0xD0) return 1;
    return 2;
}

static int x_dispatch_msg(unsigned char st, unsigned char a, unsigned char b,
                           int have_b) {
    return x_play_msg(st, a, b, have_b);
}

/* 바이트 1개. 돌려값: 1 전송, 0 모으는 중·무시, 음수 장치 고장. */
static int x_feed(unsigned char ch) {
    g_x.bytes++;
    if (ch >= 0xF8) return 0; /* realtime: 파서 불변 (fluid와 동일) */
    if (ch == 0xF0) {
        g_x.sx_on = 1; g_x.sx_len = 0;
        g_x.sx[g_x.sx_len++] = ch;
        g_x.rs = 0; g_x.have = 0; g_x.want = 0;
        return 0;
    }
    if (g_x.sx_on) {
        if (ch == 0xF7) {
            if (g_x.sx_len < (int)sizeof g_x.sx) g_x.sx[g_x.sx_len++] = ch;
            g_x.sx_on = 0;
            int rc = x_play_sysex(g_x.sx, (unsigned)g_x.sx_len);
            g_x.sx_len = 0;
            return rc < 0 ? rc : 1;
        }
        if (ch >= 0x80) { g_x.sx_on = 0; g_x.sx_len = 0; }
        else {
            if (g_x.sx_len < (int)sizeof g_x.sx) g_x.sx[g_x.sx_len++] = ch;
            return 0;
        }
    }
    if (ch >= 0x80) {
        if (ch >= 0xF1) { g_x.rs = 0; g_x.have = 0; g_x.want = 0; return 0; }
        g_x.rs = ch; g_x.have = 0; g_x.want = x_want_for(ch);
        return 0;
    }
    if ((g_x.rs & 0xF0) < 0x80) return 0; /* stray data */
    if (g_x.have == 0 && g_x.want == 0) g_x.want = x_want_for(g_x.rs);
    g_x.buf[g_x.have++] = (unsigned char)(ch & 0x7F);
    if (g_x.have < g_x.want) return 0;
    g_x.have = 0;
    int w = g_x.want;
    g_x.want = 0;
    unsigned char a = g_x.buf[0];
    unsigned char b2 = (w > 1) ? g_x.buf[1] : 0;
    int rc = x_dispatch_msg(g_x.rs, a, b2, w > 1 ? 1 : 0);
    return rc < 0 ? rc : 1;
}

} /* namespace */

int kh_ext_list(char names[][64], int max) {
    if (max <= 0) return 1;
    snprintf(names[0], 64, "%s", "default");
    int n = 1;
    unsigned total = midiOutGetNumDevs();
    for (unsigned i = 0; i < total && n < max; i++) {
        MIDIOUTCAPS c;
        if (midiOutGetDevCaps(i, &c, sizeof(c)) != MMSYSERR_NOERROR) continue;
        snprintf(names[n], 64, "%s", c.szPname);
        names[n][63] = '\0';
        n++;
    }
    return n;
}

int kh_ext_count(void) {
    return (int)midiOutGetNumDevs();
}

int kh_ext_name(int i, char *out, unsigned n) {
    if (out == NULL || n == 0 || i < 0) return -1;
    out[0] = '\0';
    MIDIOUTCAPS c;
    if (midiOutGetDevCaps((UINT)i, &c, sizeof(c)) != MMSYSERR_NOERROR) return -1;
    snprintf(out, n, "%s", c.szPname);
    out[n - 1] = '\0';
    return 0;
}

int kh_ext_begin(const char *devconf) {
    if (g_x.open) kh_ext_end();
    std::string conf = (devconf != NULL) ? x_trim(devconf) : std::string();
    g_x.delay_sysex = false;
    { /* delaysysex 토큰 분리 (원본 midi.cpp 630-635행 규칙). */
        std::string lw = x_lower(conf);
        size_t p = lw.find("delaysysex");
        if (p != std::string::npos) {
            g_x.delay_sysex = true;
            conf = x_trim(conf.substr(0, p) + conf.substr(p + 10));
        }
    }
    unsigned total = midiOutGetNumDevs();
    if (total == 0 && !conf.empty()) {
        /* 장치 자체가 없으면 번호·이름 지정은 실패 (기본 매퍼도 없음). */
    }
    UINT id = (UINT)MIDI_MAPPER;
    bool named = false;
    char pretty[64] = { 0 };
    if (!conf.empty()) {
        unsigned num = total;
        { /* 전부 숫자면 번호로 (원본: configmidi >> nummer). */
            bool alldig = true;
            for (size_t i = 0; i < conf.size(); i++)
                if (conf[i] < '0' || conf[i] > '9') alldig = false;
            if (alldig && !conf.empty()) {
                unsigned long v = strtoul(conf.c_str(), NULL, 10);
                if (v < total) num = (unsigned)v;
            }
        }
        if (num >= total) { /* 이름 부분일치 (원본: 소문자 포함 검사). */
            std::string lw = x_lower(conf);
            for (unsigned i = 0; i < total; i++) {
                MIDIOUTCAPS c;
                if (midiOutGetDevCaps(i, &c, sizeof(c)) != MMSYSERR_NOERROR) continue;
                if (x_lower(c.szPname).find(lw) != std::string::npos) { num = i; break; }
            }
        }
        if (num >= total) {
            xlog("K173 ext 장치 일치 없음 conf=[%s] devs=%u", conf.c_str(), total);
            return -1;
        }
        id = (UINT)num;
        named = true;
        MIDIOUTCAPS c;
        if (midiOutGetDevCaps(id, &c, sizeof(c)) == MMSYSERR_NOERROR) {
            snprintf(pretty, sizeof pretty, "%s", c.szPname);
            pretty[sizeof pretty - 1] = '\0';
        }
    }
    g_x.ev = CreateEvent(NULL, TRUE, TRUE, NULL);
    if (g_x.ev == NULL) { xlog("K173 ext 이벤트 실패"); return -1; }
    MMRESULT r = midiOutOpen(&g_x.out, id, (DWORD_PTR)g_x.ev, 0, CALLBACK_EVENT);
    if (r != MMSYSERR_NOERROR) {
        xlog("K173 ext 열기 실패 rc=%u conf=[%s]", (unsigned)r, conf.c_str());
        CloseHandle(g_x.ev);
        g_x.ev = NULL;
        return -1;
    }
    g_x.open = true;
    g_x.opened_as = (devconf != NULL) ? devconf : std::string();
    g_x.rs = 0; g_x.have = 0; g_x.want = 0;
    g_x.sx_on = 0; g_x.sx_len = 0;
    x_dump_open();
    x_reset_sysex(); /* 원본 Open 끝의 Reset 그대로 (GM1 + GS) */
    xlog("K173 ext 열림 id=%u%s%s%s", (unsigned)(named ? id : 9999),
         named ? " name=[" : " mapper",
         named ? pretty : "", named ? "]" : "");
    return 0;
}

void kh_ext_end(void) {
    if (!g_x.open) return;
    kh_ext_all_notes_off(-1);
    if (g_x.out != NULL) {
        midiOutReset(g_x.out);
        midiOutClose(g_x.out);
        g_x.out = NULL;
    }
    if (g_x.ev != NULL) { CloseHandle(g_x.ev); g_x.ev = NULL; }
    g_x.open = false;
    x_dump_close();
    g_x.rs = 0; g_x.have = 0; g_x.want = 0;
    g_x.sx_on = 0; g_x.sx_len = 0;
}

int kh_ext_data(const unsigned char *d, unsigned long n) {
    if (d == NULL) return -1;
    int out = 0;
    for (unsigned long i = 0; i < n; i++) {
        int rc = x_feed(d[i]);
        if (rc < 0) return rc;
        out += rc;
    }
    return out;
}

int kh_ext_byte(unsigned char b) {
    return x_feed(b);
}

int kh_ext_ready(void) {
    return g_x.open ? 0 : -1;
}

void kh_ext_log_count(void) {
#ifndef __ANDROID__
    fprintf(stderr, "kh_midi_count bytes=%lu noteon=%lu\n", g_x.bytes, g_x.noteon);
    fflush(stderr);
#endif
}

void kh_ext_counters(unsigned long *bytes, unsigned long *noteon) {
    if (bytes != NULL) *bytes = g_x.bytes;
    if (noteon != NULL) *noteon = g_x.noteon;
}

int kh_ext_all_notes_off(int chan) {
    if (!g_x.open || g_x.out == NULL) return -1;
    int lo = 0, hi = 15;
    if (chan >= 0 && chan <= 15) lo = hi = chan;
    for (int c = lo; c <= hi; c++) {
        unsigned char m[3];
        m[0] = (unsigned char)(0xB0 | c); m[1] = 64; m[2] = 0;
        x_dump_write(m, 3);
        midiOutShortMsg(g_x.out, (DWORD)m[0] | ((DWORD)m[1] << 8));
        m[1] = 123; m[2] = 0;
        x_dump_write(m, 3);
        midiOutShortMsg(g_x.out, (DWORD)m[0] | ((DWORD)m[1] << 8));
    }
    return 0;
}

long kh_ext_dump_pos(void) {
    if (g_x.dump == NULL) return 0;
    long p = ftell(g_x.dump);
    return p < 0 ? 0 : p;
}

#endif /* defined(_WIN32) && defined(KH_USE_FLUIDSYNTH) */
