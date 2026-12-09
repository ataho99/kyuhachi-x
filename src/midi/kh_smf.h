#pragma once
/* kh_smf.h -- K-088: SMF(Standard MIDI File) parser for the built-in MIDI player.
 * Written for this app (no downloads). format 0/1, ticks timebase only.
 * Tempo changes, running status, SysEx (F0/F7) handled. format 2 and SMPTE
 * timebase are rejected with an error string. Broken files return false with
 * a short reason; never crashes on truncated input (all reads bounds-checked).
 * Header-only, depends on stdio/string/vector only. No app headers. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <algorithm>
#include <string>
#include <vector>

struct kh_smf_ev {
    unsigned long tick;      /* absolute tick */
    unsigned char m[3];      /* channel voice bytes (status + up to 2 data) */
    int n;                   /* 1..3 */
    double sec;              /* filled by kh_smf_time(): absolute seconds */
};

struct kh_smf_sx {
    unsigned long tick;      /* absolute tick */
    std::vector<unsigned char> blob; /* F0 .. F7 inclusive */
    double sec;              /* filled by kh_smf_time() */
};

struct kh_smf_tempo {
    unsigned long tick;
    unsigned long us;        /* microseconds per quarter note */
};

struct kh_smf_song {
    int format;              /* 0 or 1 */
    unsigned div;            /* ticks per quarter note */
    std::vector<kh_smf_ev> evs;
    std::vector<kh_smf_sx> sxs;
    std::vector<kh_smf_tempo> tmap;
    std::string err;         /* reason when parse returns false */
};

/* ---- memory buffer parse (also used by the unit selftest) ---- */
static bool kh_smf_parse_mem(const unsigned char *d, size_t n, kh_smf_song &s) {
    s.evs.clear(); s.sxs.clear(); s.tmap.clear(); s.err.clear();
    s.format = 0; s.div = 0;
    if (!d || n < 14 || memcmp(d, "MThd", 4) != 0) {
        s.err = "not SMF (MThd 없음)"; return false;
    }
    unsigned long hlen = ((unsigned long)d[4] << 24) | ((unsigned long)d[5] << 16) |
                         ((unsigned long)d[6] << 8) | d[7];
    if (hlen != 6) { s.err = "MThd 길이 이상"; return false; }
    int fmt = ((int)d[8] << 8) | d[9];
    unsigned ntrk = ((unsigned)d[10] << 8) | d[11];
    unsigned div = ((unsigned)d[12] << 8) | d[13];
    if (fmt < 0 || fmt > 1) { s.err = "format 2 이상 미지원"; return false; }
    if (div & 0x8000) { s.err = "SMPTE 타임베이스 미지원"; return false; }
    if (div == 0) { s.err = "division 0"; return false; }
    if (ntrk == 0 || ntrk > 128) { s.err = "트랙 수 이상"; return false; }
    s.format = fmt; s.div = div;
    kh_smf_tempo t0; t0.tick = 0; t0.us = 500000;
    s.tmap.push_back(t0);
    size_t p = 14;
    for (unsigned t = 0; t < ntrk; t++) {
        if (p + 8 > n || memcmp(d + p, "MTrk", 4) != 0) {
            s.err = "MTrk 없음"; return false;
        }
        size_t len = (((size_t)d[p + 4]) << 24) | (((size_t)d[p + 5]) << 16) |
                     (((size_t)d[p + 6]) << 8) | d[p + 7];
        size_t q = p + 8, end = q + len;
        if (end > n) { s.err = "트랙 길이가 파일을 넘음"; return false; }
        unsigned long tick = 0;
        unsigned char rs = 0;
        while (q < end) {
            unsigned long dt = 0;
            int dv = 0;      /* VLQ: 최대 4바이트, 잘리면 오류 */
            for (;;) {
                if (q >= end) { s.err = "delta 잘림"; return false; }
                unsigned char c = d[q++];
                dt = (dt << 7) | (c & 0x7F);
                if (!(c & 0x80)) break;
                if (++dv >= 4) { s.err = "delta VLQ 초과"; return false; }
            }
            tick += dt;
            if (q >= end) break;   /* trailing delta only: 허용 */
            unsigned char st = d[q];
            if (st < 0x80) st = rs;
            else { q++; rs = (st < 0xF0) ? st : 0; }
            if (st == 0xFF) {      /* meta */
                if (q + 1 > end) { s.err = "meta 잘림"; return false; }
                unsigned char ty = d[q++];
                unsigned long L = 0;
                int lv = 0;
                for (;;) {
                    if (q >= end) { s.err = "meta 길이 잘림"; return false; }
                    unsigned char c = d[q++];
                    L = (L << 7) | (c & 0x7F);
                    if (!(c & 0x80)) break;
                    if (++lv >= 4) { s.err = "meta 길이 초과"; return false; }
                }
                if (q + (size_t)L > end) { s.err = "meta 내용이 트랙을 넘음"; return false; }
                if (ty == 0x51 && L == 3) {
                    kh_smf_tempo te; te.tick = tick;
                    te.us = (((unsigned long)d[q]) << 16) |
                            (((unsigned long)d[q + 1]) << 8) | d[q + 2];
                    if (te.us == 0) te.us = 500000;
                    s.tmap.push_back(te);
                }
                q += (size_t)L;
            } else if (st == 0xF0 || st == 0xF7) {   /* SysEx */
                unsigned long L = 0;
                int lv = 0;
                for (;;) {
                    if (q >= end) { s.err = "SysEx 길이 잘림"; return false; }
                    unsigned char c = d[q++];
                    L = (L << 7) | (c & 0x7F);
                    if (!(c & 0x80)) break;
                    if (++lv >= 4) { s.err = "SysEx 길이 초과"; return false; }
                }
                if (q + (size_t)L > end) { s.err = "SysEx가 트랙을 넘음"; return false; }
                if (L <= 65536) {
                    kh_smf_sx sx; sx.tick = tick;
                    sx.blob.reserve((size_t)L + 2);
                    sx.blob.push_back(0xF0);
                    sx.blob.insert(sx.blob.end(), d + q, d + q + L);
                    /* 끝바이트가 F7이 아니면 붙인다(기기 호환). */
                    if (sx.blob.empty() || sx.blob.back() != 0xF7)
                        sx.blob.push_back(0xF7);
                    sx.sec = 0.0;
                    s.sxs.push_back(sx);
                }
                q += (size_t)L; rs = 0;
            } else if (st >= 0x80) {
                unsigned char hi = st & 0xF0;
                if (hi == 0xF0) { s.err = "예약 상태바이트"; return false; }
                int nd = (hi == 0xC0 || hi == 0xD0) ? 1 : 2;
                if (q + (size_t)nd > end) { s.err = "채널 메시지 잘림"; return false; }
                if (hi >= 0x80 && hi <= 0xE0) {
                    kh_smf_ev e; e.tick = tick; e.n = nd + 1; e.sec = 0.0;
                    e.m[0] = st; e.m[1] = d[q];
                    e.m[2] = nd > 1 ? d[q + 1] : 0;
                    s.evs.push_back(e);
                }
                q += (size_t)nd;
            } else { s.err = "running status 없음"; return false; }
        }
        p = end;
    }
    if (s.evs.empty() && s.sxs.empty()) { s.err = "연주 이벤트 없음"; return false; }
    return true;
}

static bool kh_smf_parse_file(const char *path, kh_smf_song &s) {
    s.evs.clear(); s.sxs.clear(); s.tmap.clear(); s.err.clear();
    if (!path || !path[0]) { s.err = "경로 없음"; return false; }
    FILE *f = fopen(path, "rb");
    if (!f) { s.err = "열기 실패"; return false; }
    std::vector<unsigned char> d;
    { char b[4096]; size_t n; while ((n = fread(b, 1, sizeof b, f)) > 0)
        d.insert(d.end(), b, b + n); }
    fclose(f);
    if (d.size() > (size_t)(32 << 20)) { s.err = "32MB 초과"; return false; }
    return kh_smf_parse_mem(d.empty() ? NULL : &d[0], d.size(), s);
}

/* tempo map -> 각 이벤트 절대 초. 같은 tick이면 파일 순서 유지. */
static void kh_smf_time(kh_smf_song &s) {
    if (s.div == 0) return;
    /* format 1: 트랙별 수집이라 tick 순서가 아니다 — 먼저 tick 기준 안정 정렬. */
    std::stable_sort(s.tmap.begin(), s.tmap.end(),
        [](const kh_smf_tempo &a, const kh_smf_tempo &b) { return a.tick < b.tick; });
    std::stable_sort(s.evs.begin(), s.evs.end(),
        [](const kh_smf_ev &a, const kh_smf_ev &b) { return a.tick < b.tick; });
    std::stable_sort(s.sxs.begin(), s.sxs.end(),
        [](const kh_smf_sx &a, const kh_smf_sx &b) { return a.tick < b.tick; });
    size_t ti = 0;
    double sec = 0.0;
    unsigned long pt = 0, us = s.tmap.empty() ? 500000 : s.tmap[0].us;
    size_t ei = 0, si = 0;
    /* 두 줄(voice/sysex)을 tick 순서로 훑으며 누적 초를 매긴다. */
    for (;;) {
        bool has_e = ei < s.evs.size(), has_s = si < s.sxs.size();
        if (!has_e && !has_s) break;
        unsigned long nt;
        bool take_e;
        if (has_e && has_s) {
            if (s.evs[ei].tick <= s.sxs[si].tick) { nt = s.evs[ei].tick; take_e = true; }
            else { nt = s.sxs[si].tick; take_e = false; }
        } else if (has_e) { nt = s.evs[ei].tick; take_e = true; }
        else { nt = s.sxs[si].tick; take_e = false; }
        while (ti + 1 < s.tmap.size() && s.tmap[ti + 1].tick <= nt) {
            ti++;
            sec += (double)(s.tmap[ti].tick - pt) * (double)us / 1e6 / (double)s.div;
            pt = s.tmap[ti].tick; us = s.tmap[ti].us;
        }
        double at = sec + (double)(nt - pt) * (double)us / 1e6 / (double)s.div;
        if (take_e) s.evs[ei++].sec = at; else s.sxs[si++].sec = at;
    }
    /* format 1: 트랙별 수집이라 파일 순서가 시간 순서가 아니다 — 초 기준 안정 정렬. */
    std::stable_sort(s.evs.begin(), s.evs.end(),
        [](const kh_smf_ev &a, const kh_smf_ev &b) { return a.sec < b.sec; });
    std::stable_sort(s.sxs.begin(), s.sxs.end(),
        [](const kh_smf_sx &a, const kh_smf_sx &b) { return a.sec < b.sec; });
}

/* 현재 템포(BPM) — sec 시각이 속한 구간의 us에서 환산. */static double kh_smf_bpm_at(const kh_smf_song &s, double sec) {
    unsigned long us = s.tmap.empty() ? 500000 : s.tmap[0].us;
    for (size_t i = 0; i + 1 < s.tmap.size(); i++) {
        /* tmap은 tick 기준이므로 sec 비교가 아니라 순서상 마지막으로 둔다:
         * 호출자는 이미 지난 구간의 us를 원한다. tick->sec 변환은 단조라
         * tempo tick의 sec를 재계산해 비교한다(저렴: 구간 수 적음). */
        unsigned long tk = s.tmap[i + 1].tick;
        double tsec = 0.0;
        {   /* 0..tk 구간 초 재계산 */
            size_t ti = 0; double sc = 0.0; unsigned long ptk = 0, uu = s.tmap[0].us;
            while (ti + 1 < s.tmap.size() && s.tmap[ti + 1].tick <= tk) {
                ti++;
                sc += (double)(s.tmap[ti].tick - ptk) * (double)uu / 1e6 / (double)s.div;
                ptk = s.tmap[ti].tick; uu = s.tmap[ti].us;
            }
            tsec = sc + (double)(tk - ptk) * (double)uu / 1e6 / (double)s.div;
        }
        if (tsec <= sec) us = s.tmap[i + 1].us; else break;
    }
    if (us == 0) us = 500000;
    return 60e6 / (double)us;
}

/* 시험곡 바이트(idx 0 fmt0 · 1 fmt1+템포변화 · 2 running+SysEx). 자가진단·시험 파일 생성이 공유. */
static bool kh_smf_testfile(int idx, std::vector<unsigned char> &d) {
    d.clear();
    if (idx == 0) {
        static const unsigned char b[] = {
            'M','T','h','d', 0,0,0,6, 0,0, 0,1, 0,96,
            'M','T','r','k', 0,0,0,22,
            0, 0xFF,0x51,0x03, 0x07,0xA1,0x20,
            0, 0xC0,0x00,
            0, 0x90,0x3C,0x40,
            96, 0x80,0x3C,0x40,
            0, 0xFF,0x2F,0x00 };
        d.assign(b, b + sizeof b);
        return true;
    }
    if (idx == 1) {
        static const unsigned char b[] = {
            'M','T','h','d', 0,0,0,6, 0,1, 0,2, 0,96,
            'M','T','r','k', 0,0,0,18,
            0, 0xFF,0x51,0x03, 0x07,0xA1,0x20,
            96, 0xFF,0x51,0x03, 0x03,0xD0,0x90,
            0, 0xFF,0x2F,0x00,
            'M','T','r','k', 0,0,0,15,
            0, 0x90,0x40,0x50,
            96, 0x40,0x00,
            96, 0x80,0x40,0x00,
            0, 0xFF,0x2F,0x00 };
        d.assign(b, b + sizeof b);
        return true;
    }
    if (idx == 2) {
        static const unsigned char b[] = {
            'M','T','h','d', 0,0,0,6, 0,0, 0,1, 0,96,
            'M','T','r','k', 0,0,0,21,
            0, 0xC0,0x05,
            0, 0x90,0x3C,0x40,
            48, 0x40,0x00,
            0, 0xF0,0x04, 0x41,0x10,0x42,0x12,
            0, 0xFF,0x2F,0x00 };
        d.assign(b, b + sizeof b);
        return true;
    }
    return false;
}

/* 자가진단(메모리 내장 시험곡, 파일 불필요). 결과 여러 줄 "이름 PASS/FAIL".
 * format 0·1, 템포 변화, running status·SysEx, 깨진 입력 6종. */
static std::string kh_smf_selftest(void) {
    std::string out;
    int pass = 0, total = 0;
    struct T { const char *nm; std::vector<unsigned char> d; bool want; };
    std::vector<T> ts;
    for (int ti = 0; ti < 3; ti++) {
        std::vector<unsigned char> dd;
        if (!kh_smf_testfile(ti, dd)) continue;
        ts.push_back(T());
        ts.back().nm = ti == 0 ? "fmt0" : ti == 1 ? "fmt1_tempo" : "running_sysex";
        ts.back().d = dd; ts.back().want = true;
    }
    { unsigned char b[] = { 'X','X','X','X', 0,0,0,6, 0,0, 0,1, 0,96 };
      ts.push_back(T()); ts.back().nm = "bad_magic";
      ts.back().d.assign(b, b + sizeof b); ts.back().want = false; }
    { unsigned char b[] = { 'M','T','h','d', 0,0,0,6, 0,0, 0,1, 0,96,
          'M','T','r','k', 0,0,0,100, 0, 0x90 };
      ts.push_back(T()); ts.back().nm = "truncated";
      ts.back().d.assign(b, b + sizeof b); ts.back().want = false; }
    { unsigned char b[] = { 'M','T','h','d', 0,0,0,6, 0,2, 0,1, 0,96 };
      ts.push_back(T()); ts.back().nm = "format2";
      ts.back().d.assign(b, b + sizeof b); ts.back().want = false; }
    { unsigned char b[] = { 'M','T','h','d', 0,0,0,6, 0,0, 0,1, 0x80,0x00 };
      ts.push_back(T()); ts.back().nm = "smpte";
      ts.back().d.assign(b, b + sizeof b); ts.back().want = false; }
    { unsigned char b[] = {
          'M','T','h','d', 0,0,0,6, 0,0, 0,1, 0,96,
          'M','T','r','k', 0,0,0,10,
          0x81,0x81,0x81,0x81,0x01, 0x90,0x3C,0x40,
          0, 0xFF,0x2F,0x00 };
      ts.push_back(T()); ts.back().nm = "bad_vlq";
      ts.back().d.assign(b, b + sizeof b); ts.back().want = false; }
    { unsigned char b[] = {
          'M','T','h','d', 0,0,0,6, 0,0, 0,1, 0,96,
          'M','T','r','k', 0,0,0,8,
          0, 0x3C,0x40,
          0, 0xFF,0x2F,0x00 };
      ts.push_back(T()); ts.back().nm = "no_status";
      ts.back().d.assign(b, b + sizeof b); ts.back().want = false; }
    for (size_t i = 0; i < ts.size(); i++) {
        kh_smf_song s;
        bool ok = kh_smf_parse_mem(&ts[i].d[0], ts[i].d.size(), s);
        bool good = (ok == ts[i].want);
        if (good && ok) {
            kh_smf_time(s);
            if (i == 0) good = (s.evs.size() == 3 && s.tmap.size() == 2);
            if (i == 1) {
                double b0 = kh_smf_bpm_at(s, 0.0);
                double b1 = kh_smf_bpm_at(s, 10.0);
                good = (b0 > 119.0 && b0 < 121.0 && b1 > 239.0 && b1 < 241.0);
            }
            if (i == 2) good = (s.evs.size() == 3 && s.sxs.size() == 1);
        }
        total++;
        if (good) pass++;
        char ln[128];
        snprintf(ln, sizeof ln, "%s %s", ts[i].nm, good ? "PASS" : "FAIL");
        out += ln; out += "\n";
    }
    { char ln[64]; snprintf(ln, sizeof ln, "합계 %d / %d", pass, total); out += ln; out += "\n"; }
    return out;
}
