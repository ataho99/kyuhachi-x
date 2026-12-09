#pragma once
/* kh_midi_testcap.h -- K-066 test-only: SMF -> backend -> .wav capture.
 * Headless (--headless --uitest + uikeys gmtest:/mt32test:/dsptest:), no
 * window, no SDL audio needed (core mixer never inits in uitest, so the
 * render here is the only synth consumer -- deterministic).
 * Product paths untouched: this header is only included from uitest.h.
 */
#ifdef KH_USE_FLUIDSYNTH

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

struct kh_tc_ev { unsigned long tick; unsigned char m[3]; int n; };
struct kh_tc_tempo { unsigned long tick; unsigned long us; };
struct kh_tc_song {
    std::vector<kh_tc_ev> evs;
    unsigned div;
    std::vector<kh_tc_tempo> tmap;
};

/* SMF parse (type 0/1, ticks timebase). Returns false on bad file. */
static bool kh_tc_parse(const std::string &path, kh_tc_song &s) {
    FILE *f = fopen(path.c_str(), "rb");
    if (!f) return false;
    std::vector<unsigned char> d;
    { char b[4096]; size_t n; while ((n = fread(b, 1, sizeof b, f)) > 0) d.insert(d.end(), b, b + n); }
    fclose(f);
    if (d.size() < 14 || memcmp(&d[0], "MThd", 4) != 0) return false;
    unsigned ntrk = ((unsigned)d[10] << 8) | d[11];
    unsigned div = ((unsigned)d[12] << 8) | d[13];
    if (div & 0x8000) return false;
    s.div = div;
    s.tmap.push_back(kh_tc_tempo()); s.tmap.back().tick = 0; s.tmap.back().us = 500000;
    size_t p = 14;
    for (unsigned t = 0; t < ntrk; t++) {
        if (p + 8 > d.size() || memcmp(&d[p], "MTrk", 4) != 0) break;
        size_t len = (((size_t)d[p + 4] << 24) | ((size_t)d[p + 5] << 16) | ((size_t)d[p + 6] << 8) | d[p + 7]);
        size_t q = p + 8, end = q + len;
        if (end > d.size()) break;
        unsigned long tick = 0;
        unsigned char rs = 0;
        while (q < end) {
            unsigned long dt = 0;
            for (;;) { if (q >= end) break; unsigned char c = d[q++]; dt = (dt << 7) | (c & 0x7F); if (!(c & 0x80)) break; }
            tick += dt;
            if (q >= end) break;
            unsigned char st = d[q];
            if (st < 0x80) st = rs; else { q++; rs = (st < 0xF0) ? st : 0; }
            if (st == 0xFF) {
                if (q + 1 >= end) break;
                unsigned char ty = d[q++];
                unsigned long L = 0;
                for (;;) { if (q >= end) break; unsigned char c = d[q++]; L = (L << 7) | (c & 0x7F); if (!(c & 0x80)) break; }
                if (ty == 0x51 && L == 3 && q + 3 <= end) {
                    kh_tc_tempo te; te.tick = tick;
                    te.us = (((unsigned long)d[q]) << 16) | (((unsigned long)d[q + 1]) << 8) | d[q + 2];
                    s.tmap.push_back(te);
                }
                if (q + (size_t)L > end) break;
                q += (size_t)L;
            } else if (st == 0xF0 || st == 0xF7) {
                unsigned long L = 0;
                for (;;) { if (q >= end) break; unsigned char c = d[q++]; L = (L << 7) | (c & 0x7F); if (!(c & 0x80)) break; }
                if (q + (size_t)L > end) break;
                q += (size_t)L; rs = 0;
            } else if (st >= 0x80) {
                unsigned char hi = st & 0xF0;
                int nd = (hi == 0xC0 || hi == 0xD0) ? 1 : 2;
                if (q + (size_t)nd > end) break;
                kh_tc_ev e; e.tick = tick; e.n = nd + 1; e.m[0] = st; e.m[1] = d[q]; e.m[2] = nd > 1 ? d[q + 1] : 0;
                q += (size_t)nd;
                if (hi >= 0x80 && hi <= 0xE0) s.evs.push_back(e);
            } else break;
        }
        p = end;
    }
    return !s.evs.empty();
}

/* 16-bit stereo WAV writer. Returns false on failure. */
static bool kh_tc_wav_write(const std::string &path, const std::vector<int16_t> &pcm, unsigned rate) {
    FILE *f = fopen(path.c_str(), "wb");
    if (!f) return false;
    unsigned datasz = (unsigned)pcm.size() * 2u;
    unsigned char h[44];
    memcpy(h, "RIFF", 4);
    h[4] = (unsigned char)((36 + datasz) & 0xFF); h[5] = (unsigned char)(((36 + datasz) >> 8) & 0xFF);
    h[6] = (unsigned char)(((36 + datasz) >> 16) & 0xFF); h[7] = (unsigned char)(((36 + datasz) >> 24) & 0xFF);
    memcpy(h + 8, "WAVEfmt ", 8);
    h[16] = 16; h[17] = h[18] = h[19] = 0; h[20] = 1; h[21] = 0; h[22] = 2; h[23] = 0;
    h[24] = (unsigned char)(rate & 0xFF); h[25] = (unsigned char)((rate >> 8) & 0xFF);
    h[26] = (unsigned char)((rate >> 16) & 0xFF); h[27] = (unsigned char)((rate >> 24) & 0xFF);
    unsigned br = rate * 4u;
    h[28] = (unsigned char)(br & 0xFF); h[29] = (unsigned char)((br >> 8) & 0xFF);
    h[30] = (unsigned char)((br >> 16) & 0xFF); h[31] = (unsigned char)((br >> 24) & 0xFF);
    h[32] = 4; h[33] = 0; h[34] = 16; h[35] = 0;
    memcpy(h + 36, "data", 4);
    h[40] = (unsigned char)(datasz & 0xFF); h[41] = (unsigned char)((datasz >> 8) & 0xFF);
    h[42] = (unsigned char)((datasz >> 16) & 0xFF); h[43] = (unsigned char)((datasz >> 24) & 0xFF);
    bool ok = fwrite(h, 1, 44, f) == 44 && fwrite(pcm.data(), 2, pcm.size(), f) == pcm.size();
    fclose(f);
    return ok;
}

struct kh_tc_stats { long long frames; double rms, rmsL, rmsR; int peak; long noteon; long fed; };

/* Render the parsed song through feed/render callbacks into a wav.
 * feed(m,n): like kh_mpu401_data. render(out_lr,n): stereo add into zeroed buf. */
template <typename FFeed, typename FRender>
static bool kh_tc_render(kh_tc_song &s, unsigned rate, FFeed feed, FRender render,
                         std::vector<int16_t> &pcm, kh_tc_stats &st) {
    std::stable_sort(s.evs.begin(), s.evs.end(),
                     [](const kh_tc_ev &a, const kh_tc_ev &b) { return a.tick < b.tick; });
    std::stable_sort(s.tmap.begin(), s.tmap.end(),
                     [](const kh_tc_tempo &a, const kh_tc_tempo &b) { return a.tick < b.tick; });
    double sec = 0.0;
    double sum = 0.0, sumL = 0.0, sumR = 0.0;
    long long nsamp = 0;
    int peak = 0;
    size_t tmi = 0;
    unsigned long cur_us = s.tmap.empty() ? 500000 : s.tmap[0].us;
    long noteon = 0, fed = 0;
    static int16_t rb[4096 * 2];
    pcm.clear();
    for (size_t i = 0; i < s.evs.size(); i++) {
        while (tmi + 1 < s.tmap.size() && s.tmap[tmi + 1].tick <= s.evs[i].tick) { tmi++; cur_us = s.tmap[tmi].us; }
        double t = (double)s.evs[i].tick * (double)cur_us / 1e6 / (double)s.div;
        double dt = t - sec;
        if (dt < 0) dt = 0;
        long frames = (long)(dt * (double)rate);
        if (frames > (long)rate * 120) frames = (long)rate * 120;
        while (frames > 0) {
            long n = frames > 4096 ? 4096 : frames;
            for (long k = 0; k < n * 2; k++) rb[k] = 0;
            if (render(rb, (int)n) != 0) return false;
            for (long k = 0; k < n; k++) {
                int L = rb[k * 2], R = rb[k * 2 + 1];
                pcm.push_back((int16_t)L); pcm.push_back((int16_t)R);
                sum += (double)L * L + (double)R * R;
                sumL += (double)L * L; sumR += (double)R * R;
                int aL = L < 0 ? -L : L, aR = R < 0 ? -R : R;
                if (aL > peak) peak = aL;
                if (aR > peak) peak = aR;
            }
            nsamp += n; frames -= n;
        }
        sec = t;
        const kh_tc_ev &e = s.evs[i];
        if (feed(e.m, (unsigned long)e.n) >= 0) {
            fed++;
            if ((e.m[0] & 0xF0) == 0x90 && e.m[2]) noteon++;
        }
    }
    long tail = (long)rate * 2;
    while (tail > 0) {
        long n = tail > 4096 ? 4096 : tail;
        for (long k = 0; k < n * 2; k++) rb[k] = 0;
        if (render(rb, (int)n) != 0) return false;
        for (long k = 0; k < n; k++) {
            int L = rb[k * 2], R = rb[k * 2 + 1];
            pcm.push_back((int16_t)L); pcm.push_back((int16_t)R);
            sum += (double)L * L + (double)R * R;
            sumL += (double)L * L; sumR += (double)R * R;
            int aL = L < 0 ? -L : L, aR = R < 0 ? -R : R;
            if (aL > peak) peak = aL;
            if (aR > peak) peak = aR;
        }
        nsamp += n; tail -= n;
    }
    st.frames = nsamp;
    st.rms = nsamp ? sqrt(sum / (double)(nsamp * 2)) : 0.0;
    st.rmsL = nsamp ? sqrt(sumL / (double)nsamp) : 0.0;
    st.rmsR = nsamp ? sqrt(sumR / (double)nsamp) : 0.0;
    st.peak = peak; st.noteon = noteon; st.fed = fed;
    return true;
}

#endif /* KH_USE_FLUIDSYNTH */
