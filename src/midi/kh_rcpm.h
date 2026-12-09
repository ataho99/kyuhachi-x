#pragma once
/* kh_rcpm.h -- RCP/R36/G36/MCP + MMD -> SMF memory converter for the MIDI player.
 * Ported (memory input -> SMF memory output) from Valley Bell's MidiConverters
 *   rcp2mid.c / mmd2mid.c / midi_funcs.h (GPL-2.0, (c) Valley Bell).
 * Originals (read-only reference): re K-090 dl_midiconv/.
 * This port: no file I/O, no exit(), no printf, no process-global state
 * (all state lives in the ctx/out structs below), every input read is
 * bounds-checked -- truncated files return an error string, never crash.
 * Control files (CM6/GSD) are passed in as memory by the caller (same-folder
 * files loaded by the player); missing ones are reported, not fatal.
 * midi_utils.h was not downloaded -- RUN-note / balance helpers below are
 * written for this app (same audible behaviour: 2 loops, short-track fill).
 */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

typedef struct { uint8_t chn; uint8_t note; uint32_t rem; } kh_rcpm_run_t;

typedef struct {
    kh_rcpm_run_t run[32];
    int nrun;
    uint32_t tick_res;
    uint32_t tick_count;
    uint32_t tempo_ticks; /* last tempo, us per quarter */
    int num_loops;       /* 2 */
    int no_loop_ext;     /* 0 = fill short tracks */
    int keep_dummy;      /* 0 = drop channel -1 */
} kh_rcpm_ctx_t;

typedef struct {
    uint8_t *data;
    uint32_t pos;
    uint32_t alloc;
    int oom;
} kh_rcpm_out_t;

typedef struct {
    uint32_t trk_base;
    uint32_t cur_dly;
    uint8_t mid_chn;
    uint8_t run_stat;
} kh_rcpm_trk_t;

static void kh_rcpm_ctx_init(kh_rcpm_ctx_t *c) {
    memset(c, 0, sizeof(*c));
    c->num_loops = 2;
}

static int kh_rcpm_reserve(kh_rcpm_out_t *o, uint32_t need) {
    uint64_t want = (uint64_t)o->pos + need;
    if (want <= o->alloc) return 1;
    uint32_t na = o->alloc ? o->alloc : 0x8000;
    while ((uint64_t)na < want) na += 0x8000;
    uint8_t *nd = (uint8_t *)realloc(o->data, na);
    if (!nd) { o->oom = 1; return 0; }
    o->data = nd; o->alloc = na;
    return 1;
}

static void kh_rcpm_w8(kh_rcpm_out_t *o, uint8_t v) {
    if (!kh_rcpm_reserve(o, 1)) return;
    o->data[o->pos++] = v;
}
static void kh_rcpm_wbe16(kh_rcpm_out_t *o, uint16_t v) {
    if (!kh_rcpm_reserve(o, 2)) return;
    o->data[o->pos++] = (uint8_t)(v >> 8);
    o->data[o->pos++] = (uint8_t)v;
}
static void kh_rcpm_wbe32(kh_rcpm_out_t *o, uint32_t v) {
    if (!kh_rcpm_reserve(o, 4)) return;
    o->data[o->pos++] = (uint8_t)(v >> 24);
    o->data[o->pos++] = (uint8_t)(v >> 16);
    o->data[o->pos++] = (uint8_t)(v >> 8);
    o->data[o->pos++] = (uint8_t)v;
}
static void kh_rcpm_wvlq(kh_rcpm_out_t *o, uint32_t v) {
    uint8_t tmp[5]; int n = 0; uint32_t t = v;
    do { tmp[n++] = (uint8_t)(t & 0x7F); t >>= 7; } while (t && n < 5);
    if (!kh_rcpm_reserve(o, (uint32_t)n)) return;
    for (int i = n - 1; i >= 0; i--) {
        uint8_t b = tmp[i];
        if (i) b |= 0x80;
        o->data[o->pos++] = b;
    }
}

/* running notes without callbacks: time only moves here */
static void kh_rcpm_emit_off(kh_rcpm_ctx_t *c, kh_rcpm_out_t *o,
                             kh_rcpm_trk_t *m, uint8_t chn, uint8_t note) {
    (void)c;
    kh_rcpm_wvlq(o, m->cur_dly); m->cur_dly = 0;
    if (!kh_rcpm_reserve(o, 3)) return;
    uint8_t st = (uint8_t)(0x80 | (chn & 0x0F));
    if (m->run_stat != st) {
        m->run_stat = st;
        o->data[o->pos++] = st;
        o->data[o->pos++] = note;
        o->data[o->pos++] = 0;
    } else {
        o->data[o->pos++] = note;
        o->data[o->pos++] = 0;
    }
}

static void kh_rcpm_advance(kh_rcpm_ctx_t *c, kh_rcpm_out_t *o,
                            kh_rcpm_trk_t *m, uint32_t delta) {
    while (delta > 0 && !o->oom) {
        uint32_t mn = delta + 1; int found = 0;
        for (int i = 0; i < c->nrun; i++)
            if (c->run[i].rem <= delta && c->run[i].rem < mn) {
                mn = c->run[i].rem; found = 1;
            }
        if (!found) {
            for (int i = 0; i < c->nrun; i++) c->run[i].rem -= delta;
            m->cur_dly += delta; c->tick_count += delta;
            break;
        }
        for (int i = 0; i < c->nrun; i++) c->run[i].rem -= mn;
        m->cur_dly += mn; c->tick_count += mn; delta -= mn;
        for (int i = 0; i < c->nrun; ) {
            if (c->run[i].rem == 0) {
                kh_rcpm_emit_off(c, o, m, c->run[i].chn, c->run[i].note);
                c->run[i] = c->run[--c->nrun];
            } else i++;
        }
    }
    if (o->oom) return;
}

static void kh_rcpm_note_on(kh_rcpm_ctx_t *c, kh_rcpm_out_t *o,
                            kh_rcpm_trk_t *m, uint8_t chn, uint8_t note,
                            uint8_t vel, uint32_t dur) {
    for (int i = 0; i < c->nrun; i++) {
        if (c->run[i].chn == (chn & 0x0F) && c->run[i].note == (note & 0x7F)) {
            c->run[i].rem = m->cur_dly + dur; /* extend */
            dur = 0;
            break;
        }
    }
    if (dur == 0) return;
    kh_rcpm_wvlq(o, m->cur_dly); m->cur_dly = 0;
    if (!kh_rcpm_reserve(o, 3)) return;
    uint8_t st = (uint8_t)(0x90 | (chn & 0x0F));
    m->run_stat = st;
    o->data[o->pos++] = st;
    o->data[o->pos++] = (uint8_t)(note & 0x7F);
    o->data[o->pos++] = vel;
    if (c->nrun < 32) {
        c->run[c->nrun].chn = (uint8_t)(chn & 0x0F);
        c->run[c->nrun].note = (uint8_t)(note & 0x7F);
        c->run[c->nrun].rem = dur;
        c->nrun++;
    }
}

static void kh_rcpm_flush(kh_rcpm_ctx_t *c, kh_rcpm_out_t *o, kh_rcpm_trk_t *m) {
    while (c->nrun > 0 && !o->oom) {
        uint32_t mn = c->run[0].rem;
        for (int i = 1; i < c->nrun; i++)
            if (c->run[i].rem < mn) mn = c->run[i].rem;
        for (int i = 0; i < c->nrun; i++) c->run[i].rem -= mn;
        m->cur_dly += mn; c->tick_count += mn;
        for (int i = 0; i < c->nrun; ) {
            if (c->run[i].rem == 0) {
                kh_rcpm_emit_off(c, o, m, c->run[i].chn, c->run[i].note);
                c->run[i] = c->run[--c->nrun];
            } else i++;
        }
    }
}

static void kh_rcpm_ev(kh_rcpm_out_t *o, kh_rcpm_trk_t *m,
                       uint8_t evt, uint8_t v1, uint8_t v2) {
    m->run_stat = 0;
    kh_rcpm_wvlq(o, m->cur_dly); m->cur_dly = 0;
    if (!kh_rcpm_reserve(o, 3)) return;
    uint8_t st = (uint8_t)(evt | (m->mid_chn & 0x0F));
    uint8_t hi = (uint8_t)(evt & 0xF0);
    if (hi == 0xC0 || hi == 0xD0) {
        o->data[o->pos++] = st; o->data[o->pos++] = v1;
    } else if (hi == 0xF0) {
        o->data[o->pos++] = evt; o->data[o->pos++] = v1; o->data[o->pos++] = v2;
    } else {
        o->data[o->pos++] = st; o->data[o->pos++] = v1; o->data[o->pos++] = v2;
    }
}

static void kh_rcpm_long(kh_rcpm_out_t *o, kh_rcpm_trk_t *m,
                         uint8_t evt, const uint8_t *d, uint32_t n) {
    kh_rcpm_wvlq(o, m->cur_dly); m->cur_dly = 0;
    m->run_stat = 0;
    if (!kh_rcpm_reserve(o, 1)) return;
    o->data[o->pos++] = evt;
    kh_rcpm_wvlq(o, n);
    if (n && !kh_rcpm_reserve(o, n)) return;
    if (n) { memcpy(o->data + o->pos, d, n); o->pos += n; }
}

static void kh_rcpm_meta(kh_rcpm_out_t *o, kh_rcpm_trk_t *m,
                         uint8_t type, const void *d, uint32_t n) {
    kh_rcpm_wvlq(o, m->cur_dly); m->cur_dly = 0;
    m->run_stat = 0;
    if (!kh_rcpm_reserve(o, 2)) return;
    o->data[o->pos++] = 0xFF; o->data[o->pos++] = type;
    kh_rcpm_wvlq(o, n);
    if (n && !kh_rcpm_reserve(o, n)) return;
    if (n) { memcpy(o->data + o->pos, d, n); o->pos += n; }
}

static void kh_rcpm_hdr(kh_rcpm_out_t *o, uint16_t fmt, uint16_t ntrk,
                        uint16_t div) {
    kh_rcpm_wbe32(o, 0x4D546864u);
    kh_rcpm_wbe32(o, 6);
    kh_rcpm_wbe16(o, fmt);
    kh_rcpm_wbe16(o, ntrk);
    kh_rcpm_wbe16(o, div);
}
static void kh_rcpm_trk_start(kh_rcpm_out_t *o, kh_rcpm_trk_t *m) {
    kh_rcpm_wbe32(o, 0x4D54726Bu);
    kh_rcpm_wbe32(o, 0);
    m->trk_base = o->pos; m->cur_dly = 0; m->run_stat = 0;
}
static void kh_rcpm_trk_end(kh_rcpm_out_t *o, kh_rcpm_trk_t *m) {
    uint32_t len = o->pos - m->trk_base;
    o->data[m->trk_base - 4] = (uint8_t)(len >> 24);
    o->data[m->trk_base - 3] = (uint8_t)(len >> 16);
    o->data[m->trk_base - 2] = (uint8_t)(len >> 8);
    o->data[m->trk_base - 1] = (uint8_t)len;
}
/* ---- shared helpers (bounds-checked) ---- */
static int kh_rcpm_u8(const uint8_t *d, uint32_t n, uint32_t p, uint8_t *v) {
    if (p >= n) return 0;
    *v = d[p]; return 1;
}
static int kh_rcpm_le16(const uint8_t *d, uint32_t n, uint32_t p, uint16_t *v) {
    if (p + 2 > n) return 0;
    *v = (uint16_t)(d[p] | (d[p + 1] << 8)); return 1;
}
static int kh_rcpm_le32(const uint8_t *d, uint32_t n, uint32_t p, uint32_t *v) {
    if (p + 4 > n) return 0;
    *v = (uint32_t)d[p] | ((uint32_t)d[p + 1] << 8) |
         ((uint32_t)d[p + 2] << 16) | ((uint32_t)d[p + 3] << 24);
    return 1;
}

typedef struct { uint16_t max_sz; uint16_t len; const uint8_t *ptr; } kh_rcpm_str_t;

static uint16_t kh_rcpm_trim(uint16_t n, const uint8_t *d, uint8_t ch, int leave) {
    uint16_t t = n;
    while (t > 0 && d[t - 1] == ch) t--;
    if (leave && t < n) t++;
    return t;
}
/* RCP fixed-space string: needs p+max<=n */
static int kh_rcpm_rstr(kh_rcpm_str_t *s, uint16_t mx, const uint8_t *d,
                        uint32_t n, uint32_t p) {
    if ((uint64_t)p + mx > n) return 0;
    s->max_sz = mx; s->ptr = d + p;
    s->len = kh_rcpm_trim(mx, d + p, ' ', 0);
    return 1;
}
/* NUL-terminated filename field */
static int kh_rcpm_rstr0(kh_rcpm_str_t *s, uint16_t mx, const uint8_t *d,
                         uint32_t n, uint32_t p) {
    uint16_t L;
    if ((uint64_t)p + mx > n) return 0;
    L = 0;
    while (L < mx && d[p + L] != 0) L++;
    s->max_sz = mx; s->ptr = d + p;
    s->len = kh_rcpm_trim(L, d + p, ' ', 0);
    return 1;
}

static uint32_t kh_rcpm_tempo(uint16_t bpm, uint8_t scale) {
    uint32_t div = (uint32_t)bpm * scale;
    if (!div) div = 1;
    return 60000000u * 64u / div;
}
static uint8_t kh_rcpm_shift(uint32_t v) {
    uint8_t s = 0; v >>= 1;
    while (v) { s++; v >>= 1; }
    return s;
}
static void kh_rcpm_timesig(uint8_t b[4], uint8_t num, uint8_t den) {
    uint8_t e = kh_rcpm_shift(den);
    b[0] = num; b[1] = e;
    b[2] = (uint8_t)(96 >> e); b[3] = 8;
}
static void kh_rcpm_keysig(uint8_t b[2], uint8_t k) {
    int8_t key = (k & 0x08) ? -(int8_t)(k & 0x07) : (int8_t)(k & 0x07);
    b[0] = (uint8_t)key; b[1] = (uint8_t)((k & 0x10) >> 4);
}

/* SysEx template expansion: 0x80=p1 0x81=p2 0x82=chn 0x83=ckinit 0x84=ck 0xF7=end */
static uint16_t kh_rcpm_syxexp(uint16_t mx, const uint8_t *sd, uint8_t *ob,
                               uint32_t ocap, uint8_t p1, uint8_t p2,
                               uint8_t ch) {
    uint16_t ip, op = 0; uint8_t ck = 0;
    for (ip = 0; ip < mx; ip++) {
        uint8_t v = sd[ip];
        if (v & 0x80) {
            switch (v) {
            case 0x80: v = p1; break;
            case 0x81: v = p2; break;
            case 0x82: v = ch; break;
            case 0x83: ck = 0; continue;
            case 0x84: v = (uint8_t)((0x100 - ck) & 0x7F); break;
            case 0xF7:
                if (op < ocap) ob[op++] = v;
                return op;
            default: continue; /* unknown template op: drop */
            }
        }
        if (!(v & 0x80)) {
            if (op >= ocap) return op;
            ob[op++] = v; ck = (uint8_t)(ck + v);
        }
    }
    return op;
}

static const uint8_t KH_MT32_HDR[4] = { 0x41, 0x10, 0x16, 0x12 };
static const uint8_t KH_SC55_HDR[4] = { 0x41, 0x10, 0x42, 0x12 };

static uint32_t kh_rcpm_muldiv_c(uint32_t v, uint32_t m, uint32_t d) {
    if (!d) return v;
    return (uint32_t)(((uint64_t)v * m + d - 1) / d);
}

/* Roland message with MIDI-clock delay (matches original SYXOPT_DELAY) */
static void kh_rcpm_rol(kh_rcpm_ctx_t *c, kh_rcpm_out_t *o, kh_rcpm_trk_t *m,
                        const uint8_t *hdr, uint32_t addr, const uint8_t *d,
                        uint32_t len) {
    uint32_t dl = 9 + len, i; uint8_t ck = 0;
    uint8_t tmp[300];
    if (len > 256) return; /* callers split bulk */
    tmp[0] = hdr[0]; tmp[1] = hdr[1]; tmp[2] = hdr[2]; tmp[3] = hdr[3];
    tmp[4] = (uint8_t)((addr >> 16) & 0x7F);
    tmp[5] = (uint8_t)((addr >> 8) & 0x7F);
    tmp[6] = (uint8_t)(addr & 0x7F);
    memcpy(tmp + 7, d, len);
    for (i = 4; i < 7 + len; i++) ck = (uint8_t)(ck + tmp[i]);
    tmp[7 + len] = (uint8_t)((-ck) & 0x7F);
    tmp[8 + len] = 0xF7;
    kh_rcpm_long(o, m, 0xF0, tmp, dl);
    {
        uint32_t add =
            kh_rcpm_muldiv_c(dl + 1, c->tick_res * 320, c->tempo_ticks);
        m->cur_dly += add;
        c->tick_count += add;
    }
}
static void kh_rcpm_mt32_reset(kh_rcpm_ctx_t *c, kh_rcpm_out_t *o,
                              kh_rcpm_trk_t *m) {
    static const uint8_t rst[10] =
        { 0x41, 0x10, 0x16, 0x12, 0x7F, 0x00, 0x00, 0x01, 0xF7, 0x00 };
    kh_rcpm_long(o, m, 0xF0, rst, 9);
    if (c->tempo_ticks == 0) c->tempo_ticks = 500000;
    {
        uint64_t v = (uint64_t)400 * c->tick_res * 1000;
        uint32_t add = (uint32_t)((v + c->tempo_ticks / 2) / c->tempo_ticks);
        m->cur_dly += add;
        c->tick_count += add;
    }
}

/* track-time balance: extend short looping tracks toward the longest */
typedef struct {
    uint32_t start; uint32_t tlen; uint32_t loop_ofs;
    uint32_t ticks; uint32_t loop_tick; uint16_t loop_times;
    uint8_t chn, transp, chn_dummy;
} kh_rcpm_ti_t;

static void kh_rcpm_balance(kh_rcpm_ctx_t *c, kh_rcpm_ti_t *t, int n,
                            uint32_t quant) {
    uint32_t mx = 0;
    int i;
    (void)quant;
    if (c->no_loop_ext) return;
    for (i = 0; i < n; i++) if (t[i].ticks > mx) mx = t[i].ticks;
    for (i = 0; i < n; i++) {
        int guard = 0;
        while (t[i].ticks < mx && t[i].loop_tick > 0 && guard++ < 64) {
            t[i].ticks += t[i].loop_tick;
            if (t[i].loop_times < 64) t[i].loop_times++;
        }
    }
}
/* ---- CM6 / GSD control data (memory in, SysEx track out) ---- */
typedef struct {
    uint8_t dev_type;
    kh_rcpm_str_t comment;
    const uint8_t *la_sys, *la_chnvol, *la_ptmp, *la_rhy, *la_tim,
                  *la_pmem, *la_tmem, *pcm_ptmp, *pcm_pmem, *pcm_sys,
                  *pcm_chnvol;
} kh_rcpm_cm6_t;

typedef struct {
    const uint8_t *sys, *rev, *cho, *part, *drum, *tune;
} kh_rcpm_gsd_t;

static int kh_rcpm_detect(const uint8_t *d, uint32_t n); /* fwd */

static int kh_rcpm_parse_cm6(const uint8_t *d, uint32_t n, kh_rcpm_cm6_t *c) {
    if (kh_rcpm_detect(d, n) != 0x10) return -1;
    if (n < 0x5849) return -2;
    c->dev_type = d[0x1A];
    if (!kh_rcpm_rstr(&c->comment, 0x40, d, n, 0x40)) return -2;
    c->la_sys = d + 0x80; c->la_chnvol = d + 0x97; c->la_ptmp = d + 0xA0;
    c->la_rhy = d + 0x130; c->la_tim = d + 0x284; c->la_pmem = d + 0xA34;
    c->la_tmem = d + 0xE34; c->pcm_ptmp = d + 0x4E34; c->pcm_pmem = d + 0x4EB2;
    c->pcm_sys = d + 0x5832; c->pcm_chnvol = d + 0x5843;
    return 0;
}

static void kh_rcpm_rol_bulk(kh_rcpm_ctx_t *c, kh_rcpm_out_t *o,
                             kh_rcpm_trk_t *m, const uint8_t *hdr,
                             uint32_t addr, const uint8_t *d, uint32_t len,
                             uint32_t bulk) {
    uint32_t cur = ((addr & 0x7F)) | (((addr >> 8) & 0x7F) << 7) |
                   (((addr >> 16) & 0x7F) << 14);
    uint32_t p = 0;
    while (p < len && !o->oom) {
        uint32_t w = len - p;
        if (w > bulk) w = bulk;
        uint32_t a = ((cur & 0x7F)) | (((cur >> 7) & 0x7F) << 8) |
                     (((cur >> 14) & 0x7F) << 16);
        uint8_t tmp[256];
        if (w > 256) w = 256;
        memcpy(tmp, d + p, w);
        kh_rcpm_rol(c, o, m, hdr, a, tmp, w);
        p += w; cur += w;
    }
}

static void kh_rcpm_cm6_trk(kh_rcpm_ctx_t *c, kh_rcpm_out_t *o,
                            kh_rcpm_trk_t *m, const kh_rcpm_cm6_t *g) {
    static const char s0[] = "MT-32 System";
    static const char s1[] = "MT-32 Patch Temporary";
    static const char s2[] = "MT-32 Rhythm Setup";
    static const char s3[] = "MT-32 Timbre Temporary";
    static const char s4[] = "MT-32 Patch Memory";
    static const char s5[] = "MT-32 Timbre Memory";
    static const char s6[] = "CM-32P Patch Temporary";
    static const char s7[] = "CM-32P Patch Memory";
    static const char s8[] = "CM-32P System";
    static const char s9[] = "Setup Finished.";
    if (g->comment.len)
        kh_rcpm_meta(o, m, 0x01, g->comment.ptr, g->comment.len);
    kh_rcpm_meta(o, m, 0x01, s0, (uint32_t)sizeof(s0) - 1);
    kh_rcpm_rol(c, o, m, KH_MT32_HDR, 0x100000, g->la_sys, 0x17);
    kh_rcpm_meta(o, m, 0x01, s1, (uint32_t)sizeof(s1) - 1);
    kh_rcpm_rol(c, o, m, KH_MT32_HDR, 0x030000, g->la_ptmp, 0x90);
    kh_rcpm_meta(o, m, 0x01, s2, (uint32_t)sizeof(s2) - 1);
    kh_rcpm_rol_bulk(c, o, m, KH_MT32_HDR, 0x030110, g->la_rhy, 0x154, 0x100);
    kh_rcpm_meta(o, m, 0x01, s3, (uint32_t)sizeof(s3) - 1);
    kh_rcpm_rol_bulk(c, o, m, KH_MT32_HDR, 0x040000, g->la_tim, 0x7B0, 0x100);
    kh_rcpm_meta(o, m, 0x01, s4, (uint32_t)sizeof(s4) - 1);
    kh_rcpm_rol_bulk(c, o, m, KH_MT32_HDR, 0x050000, g->la_pmem, 0x400, 0x100);
    kh_rcpm_meta(o, m, 0x01, s5, (uint32_t)sizeof(s5) - 1);
    kh_rcpm_rol_bulk(c, o, m, KH_MT32_HDR, 0x080000, g->la_tmem, 0x4000, 0x100);
    kh_rcpm_meta(o, m, 0x01, s6, (uint32_t)sizeof(s6) - 1);
    kh_rcpm_rol(c, o, m, KH_MT32_HDR, 0x500000, g->pcm_ptmp, 0x7E);
    kh_rcpm_meta(o, m, 0x01, s7, (uint32_t)sizeof(s7) - 1);
    kh_rcpm_rol_bulk(c, o, m, KH_MT32_HDR, 0x510000, g->pcm_pmem, 0x980, 0x100);
    kh_rcpm_meta(o, m, 0x01, s8, (uint32_t)sizeof(s8) - 1);
    kh_rcpm_rol(c, o, m, KH_MT32_HDR, 0x520000, g->pcm_sys, 0x11);
    kh_rcpm_meta(o, m, 0x01, s9, (uint32_t)sizeof(s9) - 1);
}

static int kh_rcpm_parse_gsd(const uint8_t *d, uint32_t n, kh_rcpm_gsd_t *g) {
    if (kh_rcpm_detect(d, n) != 0x11) return -1;
    if (n < 0xA71) return -2;
    g->sys = d + 0x20; g->rev = d + 0x27; g->cho = d + 0x2E;
    g->part = d + 0x36; g->drum = d + 0x7D6; g->tune = d + 0xA6E;
    return 0;
}

static void kh_rcpm_nibbles(uint32_t nb, uint8_t *nd, const uint8_t *bd) {
    uint32_t i;
    for (i = 0; i < nb; i++) {
        nd[i * 2] = (uint8_t)((bd[i] >> 4) & 0x0F);
        nd[i * 2 + 1] = (uint8_t)(bd[i] & 0x0F);
    }
}

static void kh_rcpm_gsd_part(uint8_t *bulk, const uint8_t *p) {
    uint8_t pm[0x70]; uint8_t i, k;
    memset(pm, 0, sizeof pm);
    pm[0] = p[0]; pm[1] = p[1];
    pm[2] = 0;
    for (i = 0; i < 8; i++) pm[2] |= (uint8_t)((p[3 + i] & 1) << (7 - i));
    pm[3] = 0;
    for (i = 0; i < 8; i++) pm[3] |= (uint8_t)((p[0x0B + i] & 1) << (7 - i));
    pm[4] = p[2];
    pm[5] = (uint8_t)(((p[0x13] & 1) << 7) |
                      (((p[0x15] & 3) << 5) | (p[0x15] ? 0x10 : 0)) |
                      ((p[0x14] & 3)));
    pm[6] = p[0x16];
    pm[7] = (uint8_t)(((p[0x17] & 0x0F) << 4) | ((p[0x18] & 0x0F)));
    pm[8] = p[0x19]; pm[9] = p[0x1C]; pm[0x0A] = p[0x1B]; pm[0x0B] = p[0x1A];
    pm[0x0C] = p[0x1D]; pm[0x0D] = p[0x1E];
    for (i = 0; i < 0x0A; i++) pm[0x0E + i] = p[0x21 + i];
    pm[0x18] = 0; pm[0x19] = 0;
    for (i = 0; i < 0x0C; i++) pm[0x1A + i] = p[0x2B + i];
    pm[0x26] = p[0x1F]; pm[0x27] = p[0x20];
    for (k = 0; k < 6; k++) {
        uint8_t sp = (uint8_t)(0x37 + k * 0x0B);
        uint8_t dp = (uint8_t)(0x28 + k * 0x0C);
        uint8_t j;
        for (j = 0; j < 3; j++) pm[dp + j] = p[sp + j];
        pm[dp + 3] = (k == 2 || k == 3) ? 0x40 : 0x00;
        for (j = 0; j < 8; j++) pm[dp + 4 + j] = p[sp + 3 + j];
    }
    kh_rcpm_nibbles(0x70, bulk, pm);
}

static void kh_rcpm_gsd_trk(kh_rcpm_ctx_t *c, kh_rcpm_out_t *o,
                            kh_rcpm_trk_t *m, const kh_rcpm_gsd_t *g) {
    static const uint8_t P2C[16] =
        { 9, 0, 1, 2, 3, 4, 5, 6, 7, 8, 10, 11, 12, 13, 14, 15 };
    static const uint8_t C2P[16] =
        { 1, 2, 3, 4, 5, 6, 7, 8, 9, 0, 10, 11, 12, 13, 14, 15 };
    static const char s0[] = "SC-55 Common Settings";
    static const char s1[] = "SC-55 Voice Reserve";
    static const char s2[] = "SC-55 Reverb Settings";
    static const char s3[] = "SC-55 Chorus Settings";
    static const char s4[] = "SC-55 Part Settings";
    static const char s5[] = "SC-55 Drum Setup";
    static const char s6[] = "Setup Finished.";
    uint8_t vr[16], bulk[256], pb[128];
    uint8_t ch;
    kh_rcpm_meta(o, m, 0x01, s0, (uint32_t)sizeof(s0) - 1);
    kh_rcpm_rol(c, o, m, KH_SC55_HDR, 0x400000, g->sys, 7);
    for (ch = 0; ch < 16; ch++) vr[ch] = g->part[P2C[ch] * 0x7A + 0x79];
    kh_rcpm_meta(o, m, 0x01, s1, (uint32_t)sizeof(s1) - 1);
    kh_rcpm_rol(c, o, m, KH_SC55_HDR, 0x400110, vr, 16);
    kh_rcpm_meta(o, m, 0x01, s2, (uint32_t)sizeof(s2) - 1);
    kh_rcpm_rol(c, o, m, KH_SC55_HDR, 0x400130, g->rev, 7);
    kh_rcpm_meta(o, m, 0x01, s3, (uint32_t)sizeof(s3) - 1);
    kh_rcpm_rol(c, o, m, KH_SC55_HDR, 0x400138, g->cho, 8);
    kh_rcpm_meta(o, m, 0x01, s4, (uint32_t)sizeof(s4) - 1);
    for (ch = 0; ch < 16; ch++) {
        uint32_t ao = (uint32_t)(0x90 + C2P[ch] * 0xE0);
        uint32_t sa = ((ao & 0x7F)) | (((ao >> 7) & 0x3F) << 8);
        kh_rcpm_gsd_part(bulk, g->part + ch * 0x7A);
        kh_rcpm_rol_bulk(c, o, m, KH_SC55_HDR, 0x480000 | sa, bulk, 0xE0,
                         0x80);
    }
    kh_rcpm_meta(o, m, 0x01, s5, (uint32_t)sizeof(s5) - 1);
    for (ch = 0; ch < 2; ch++) {
        static const uint8_t DA[4] = { 0x02, 0x06, 0x08, 0x0A };
        const uint8_t *dp = g->drum + ch * 0x14C;
        uint8_t pn, pp;
        for (pp = 0; pp < 4; pp++) {
            uint32_t sa = ((uint32_t)ch << 12) | ((uint32_t)DA[pp] << 8);
            memset(pb, 0, 128);
            for (pn = 0; pn < 82; pn++)
                pb[27 + pn] = dp[pn * 4 + pp];
            kh_rcpm_nibbles(0x80, bulk, pb);
            kh_rcpm_rol_bulk(c, o, m, KH_SC55_HDR, 0x490000 | sa, bulk, 0x100,
                             0x80);
        }
    }
    kh_rcpm_meta(o, m, 0x01, s6, (uint32_t)sizeof(s6) - 1);
}
/* ---- RCP conversion ---- */
typedef struct {
    uint8_t ver;
    uint16_t ntrk, tickres, bpm;
    uint8_t beat_n, beat_d, key;
    int8_t transp;
    kh_rcpm_str_t title, comments, cm6, gsd1, gsd2;
    uint16_t cmnt_line;
    struct { kh_rcpm_str_t name; uint16_t dlen; const uint8_t *data; } usr[8];
} kh_rcpm_rcp_t;

static int kh_rcpm_detect(const uint8_t *d, uint32_t n) {
    if (!d || n < 0x20) return 0xFE;
    if (n >= 28 && memcmp(d, "RCM-PC98V2.0(C)COME ON MUSIC\r\n", 28) == 0)
        return 2;
    if (n >= 30 && memcmp(d, "COME ON MUSIC RECOMPOSER RCP3.0", 30) == 0)
        return 3;
    if (n >= 14 && memcmp(d, "COME ON MUSIC", 13) == 0 && d[13] == 0) {
        if (n >= 0x12 && d[0x0E] == 0 && d[0x0F] == 0 && d[0x10] == 'R' &&
            d[0x11] == ' ')
            return 0x10;
        if (n >= 0x1E && memcmp(d + 0x0E, "GS CONTROL 1.0", 12) == 0)
            return 0x11;
    }
    return 0xFF;
}

/* forward */
static int kh_rcpm_rcp_trk(kh_rcpm_ctx_t *c, const uint8_t *in, uint32_t inlen,
                           const kh_rcpm_rcp_t *ri, uint32_t *ppos,
                           kh_rcpm_ti_t *ti, kh_rcpm_out_t *o,
                           kh_rcpm_trk_t *m);

static int kh_rcpm_rcp_trk(kh_rcpm_ctx_t *c, const uint8_t *in, uint32_t inlen,
                           const kh_rcpm_rcp_t *ri, uint32_t *ppos,
                           kh_rcpm_ti_t *ti, kh_rcpm_out_t *o,
                           kh_rcpm_trk_t *m) {
    uint32_t inpos = *ppos, base, end, tlen, parent = 0;
    uint16_t rep = 0xFFFF;
    uint8_t trk_id = 0, rhy = 0, mdev = 0, mch = 0, mute = 0;
    int8_t transp = 0, start_tick = 0;
    kh_rcpm_str_t tname;
    uint8_t tmp[64];
    uint32_t *mpos = NULL;
    uint16_t malloc_n = 0x100, mcnt = 0;
    uint16_t bar = 0;
    int done = 0;
    uint8_t ct, p1, p2, gs[6], xg[6];
    uint16_t d0, dur;
    uint8_t lidx = 0;
    uint32_t lpp[8], lp[8];
    uint16_t lcnt[8];
    uint8_t *txt = NULL;
    uint32_t txtcap = 0;

    if (inpos >= inlen) return 1;
    base = inpos;
    if (ri->ver == 2) {
        uint16_t L;
        if (!kh_rcpm_le16(in, inlen, inpos, &L)) return 1;
        tlen = (L & ~3u) | ((L & 3u) << 16);
        inpos += 2;
    } else {
        if (!kh_rcpm_le32(in, inlen, inpos, &tlen)) return 1;
        inpos += 4;
    }
    end = base + tlen;
    if (end > inlen) end = inlen;
    if (inpos + 0x2A > inlen || inpos + 0x2A > end) return 1;
    trk_id = in[inpos]; rhy = in[inpos + 1];
    {
        uint8_t mc = in[inpos + 2];
        if (mc & 0x80) {
            mdev = c->keep_dummy ? 0 : 0xFF; mch = 0;
        } else {
            mdev = (uint8_t)(mc >> 4); mch = (uint8_t)(mc & 0x0F);
        }
    }
    transp = (int8_t)in[inpos + 3];
    start_tick = (int8_t)in[inpos + 4];
    mute = in[inpos + 5];
    if (!kh_rcpm_rstr(&tname, 0x24, in, inlen, inpos + 6)) return 1;
    inpos += 0x2A;

    parent = m->cur_dly; m->cur_dly = 0;
    if (tname.len) kh_rcpm_meta(o, m, 0x03, tname.ptr, tname.len);
    if (o->oom) return 3;
    if (mute && !c->keep_dummy) {
        *ppos = base + tlen;
        return 0;
    }
    if (mdev != 0xFF) {
        kh_rcpm_meta(o, m, 0x21, &mdev, 1);
        kh_rcpm_meta(o, m, 0x20, &mch, 1);
    }
    if (transp & 0x80) transp = 0;
    else {
        transp = (int8_t)((transp & 0x40) ? (-0x80 + transp) : transp);
        transp = (int8_t)(transp + ri->transp);
    }
    m->cur_dly = parent;

    mpos = (uint32_t *)malloc(malloc_n * sizeof(uint32_t));
    if (!mpos) return 3;
    memset(gs, 0, 6); memset(xg, 0, 6);
    m->mid_chn = mch;
    c->nrun = 0;
    lidx = 0; bar = 0;
    if (start_tick >= 0 || -start_tick <= (int32_t)m->cur_dly) {
        m->cur_dly = (uint32_t)((int32_t)m->cur_dly + start_tick);
        start_tick = 0;
    } else {
        start_tick = (int8_t)(start_tick + (int32_t)m->cur_dly);
        m->cur_dly = 0;
    }
    mpos[0] = inpos; mcnt = 1;
    while (inpos < end && !done && !o->oom) {
        uint32_t prev = inpos;
        if (ri->ver == 2) {
            if (inpos + 4 > end || inpos + 4 > inlen) break;
            ct = in[inpos]; d0 = in[inpos + 1]; p1 = in[inpos + 2];
            dur = p1; p2 = in[inpos + 3]; inpos += 4;
        } else {
            uint16_t a, b;
            if (inpos + 6 > end || inpos + 6 > inlen) break;
            ct = in[inpos]; p2 = in[inpos + 1];
            if (!kh_rcpm_le16(in, inlen, inpos + 2, &a)) break;
            if (!kh_rcpm_le16(in, inlen, inpos + 4, &b)) break;
            d0 = a; p1 = (uint8_t)(b & 0xFF); dur = b; inpos += 6;
        }
        if (ct < 0x80) {
            uint8_t note = (uint8_t)((ct + transp) & 0x7F);
            int r, found = 0;
            kh_rcpm_advance(c, o, m, 0);
            for (r = 0; r < c->nrun; r++) {
                if (c->run[r].note == note) {
                    c->run[r].rem = m->cur_dly + dur;
                    dur = 0; found = 1; break;
                }
            }
            (void)found;
            if (dur > 0 && mdev != 0xFF)
                kh_rcpm_note_on(c, o, m, mch, note, p2, dur);
        } else switch (ct) {
        case 0x90: case 0x91: case 0x92: case 0x93:
        case 0x94: case 0x95: case 0x96: case 0x97:
            if (mdev != 0xFF) {
                const uint8_t *sd = ri->usr[ct & 7].data;
                uint16_t sl = ri->usr[ct & 7].dlen, got;
                got = kh_rcpm_syxexp(sl, sd, tmp, sizeof tmp, p1, p2, mch);
                if (got > 0 && tmp[got - 1] != 0xF7 && got < sizeof tmp)
                    tmp[got++] = 0xF7;
                if (got > 1) kh_rcpm_long(o, m, 0xF0, tmp, got);
            }
            break;
        case 0x98: {
            uint16_t sz = 0, want;
            uint32_t q = inpos;
            if (ri->ver == 2) {
                uint16_t n = 0;
                while (q < inlen && q < end && in[q] == 0xF7) {
                    n++; q += 4;
                    if (q < 4) break;
                }
                want = (uint16_t)(n * 2);
            } else {
                uint16_t n = 0;
                while (q < inlen && q < end && in[q] == 0xF7) {
                    n++; q += 6;
                    if (q < 6) break;
                }
                want = (uint16_t)(n * 5);
            }
            sz = want;
            if ((uint32_t)sz + 16 > txtcap) {
                uint32_t nc = (uint32_t)(sz + 16 + 15) & ~15u;
                uint8_t *nt = (uint8_t *)realloc(txt, nc);
                if (!nt) { free(mpos); free(txt); return 3; }
                txt = nt; txtcap = nc;
            }
            {
                uint32_t bp = 0;
                if (ri->ver == 2) {
                    while (inpos < inlen && inpos < end && in[inpos] == 0xF7) {
                        if (inpos + 4 > inlen || bp + 2 > txtcap) break;
                        txt[bp++] = in[inpos + 2]; txt[bp++] = in[inpos + 3];
                        inpos += 4;
                    }
                } else {
                    while (inpos < inlen && inpos < end && in[inpos] == 0xF7) {
                        if (inpos + 6 > inlen || bp + 5 > txtcap) break;
                        memcpy(txt + bp, in + inpos + 1, 5);
                        bp += 5; inpos += 6;
                    }
                }
                sz = (uint16_t)bp;
                if (mdev != 0xFF && sz > 0) {
                    uint16_t g2 = kh_rcpm_syxexp(sz, txt, txt, txtcap, p1, p2,
                                                mch);
                    kh_rcpm_long(o, m, 0xF0, txt, g2);
                }
            }
            break;
        }
        case 0xC0: case 0xC1: case 0xC2: case 0xC3: case 0xC5: case 0xC7:
        case 0xC8: case 0xC9: case 0xCC: case 0xCD: case 0xCE: case 0xCF:
            if (mdev != 0xFF) {
                static const uint8_t DP[16] =
                    { 8, 0, 4, 0x11, 0xFF, 0x15, 0xFF, 0x12,
                      0x13, 0x10, 0xFF, 0xFF, 0x1B, 0x18, 0x19, 0x1A };
                tmp[0] = 0x43; tmp[1] = (uint8_t)(0x10 | m->mid_chn);
                tmp[2] = DP[ct & 0x0F]; tmp[3] = p1; tmp[4] = p2;
                tmp[5] = 0xF7;
                kh_rcpm_long(o, m, 0xF0, tmp, 6);
            }
            break;
        case 0xC6:
            if (mdev != 0xFF) {
                tmp[0] = 0x43; tmp[1] = 0x75; tmp[2] = m->mid_chn;
                tmp[3] = 0x10; tmp[4] = p1; tmp[5] = p2; tmp[6] = 0xF7;
                kh_rcpm_long(o, m, 0xF0, tmp, 7);
            }
            break;
        case 0xCA: case 0xCB:
            if (mdev != 0xFF) {
                tmp[0] = 0x43; tmp[1] = (uint8_t)(0x10 | m->mid_chn);
                tmp[2] = 0x10; tmp[3] = (uint8_t)(0x7B + (ct - 0xCA));
                tmp[4] = p1; tmp[5] = p2; tmp[6] = 0xF7;
                kh_rcpm_long(o, m, 0xF0, tmp, 7);
            }
            break;
        case 0xD0: xg[2] = p1; xg[3] = p2; break;
        case 0xD1: xg[0] = p1; xg[1] = p2; break;
        case 0xD2:
            xg[4] = p1; xg[5] = p2;
            if (mdev != 0xFF) {
                tmp[0] = 0x43; memcpy(tmp + 1, xg, 6); tmp[7] = 0xF7;
                kh_rcpm_long(o, m, 0xF0, tmp, 8);
            }
            break;
        case 0xD3:
            xg[4] = p1; xg[5] = p2;
            if (mdev != 0xFF) {
                tmp[0] = 0x43; tmp[1] = 0x10; tmp[2] = 0x4C;
                memcpy(tmp + 3, xg + 2, 4); tmp[7] = 0xF7;
                kh_rcpm_long(o, m, 0xF0, tmp, 8);
            }
            break;
        case 0xDC:
            if (mdev != 0xFF) {
                tmp[0] = 0x41; tmp[1] = 0x32; tmp[2] = m->mid_chn;
                tmp[3] = p1; tmp[4] = p2; tmp[5] = 0xF7;
                kh_rcpm_long(o, m, 0xF0, tmp, 6);
            }
            break;
        case 0xDD: gs[2] = p1; gs[3] = p2; break;
        case 0xDE:
            gs[4] = p1; gs[5] = p2;
            if (mdev != 0xFF) {
                uint8_t k, ck = 0;
                tmp[0] = 0x41; tmp[1] = gs[0]; tmp[2] = gs[1]; tmp[3] = 0x12;
                for (k = 0; k < 4; k++) {
                    tmp[4 + k] = gs[2 + k]; ck = (uint8_t)(ck + gs[2 + k]);
                }
                tmp[8] = (uint8_t)((0x100 - ck) & 0x7F); tmp[9] = 0xF7;
                kh_rcpm_long(o, m, 0xF0, tmp, 10);
            }
            break;
        case 0xDF: gs[0] = p1; gs[1] = p2; break;
        case 0xE1:
            if (mdev != 0xFF) {
                kh_rcpm_ev(o, m, 0xB0, 0x20, p2);
                kh_rcpm_ev(o, m, 0xC0, p1, 0);
            }
            break;
        case 0xE2:
            if (mdev != 0xFF) {
                kh_rcpm_ev(o, m, 0xB0, 0x00, p2);
                kh_rcpm_ev(o, m, 0xC0, p1, 0);
            }
            break;
        case 0xE5: break; /* Key Scan: no MIDI equivalent */
        case 0xE6:
            p1--;
            if (p1 & 0x80) {
                if (!c->keep_dummy) { mdev = 0xFF; mch = 0; }
            } else {
                mdev = (uint8_t)(p1 >> 4); mch = (uint8_t)(p1 & 0x0F);
                kh_rcpm_meta(o, m, 0x21, &mdev, 1);
                kh_rcpm_meta(o, m, 0x20, &mch, 1);
            }
            m->mid_chn = mch;
            break;
        case 0xE7: {
            uint32_t tv = kh_rcpm_tempo(ri->bpm, p1);
            uint8_t b[4];
            b[0] = (uint8_t)(tv >> 24); b[1] = (uint8_t)(tv >> 16);
            b[2] = (uint8_t)(tv >> 8); b[3] = (uint8_t)tv;
            kh_rcpm_meta(o, m, 0x51, b + 1, 3);
            break;
        }
        case 0xEA:
            if (mdev != 0xFF) kh_rcpm_ev(o, m, 0xD0, p1, 0);
            break;
        case 0xEB:
            if (mdev != 0xFF) kh_rcpm_ev(o, m, 0xB0, p1, p2);
            break;
        case 0xEC:
            if (mdev != 0xFF) {
                if (p1 < 0x80) kh_rcpm_ev(o, m, 0xC0, p1, 0);
                else if (p1 < 0xC0 && mch >= 1 && mch < 9) {
                    static const uint8_t PC[7] =
                        { 0xFF, 0xFF, 0x18, 0x32, 0x0C, 0x00, 0x01 };
                    uint8_t a = (uint32_t)0x030000 |
                                (uint32_t)((mch - 1) << 4);
                    uint8_t pl[7];
                    memcpy(pl, PC, 7);
                    pl[0] = (uint8_t)((p1 >> 6) & 3);
                    pl[1] = (uint8_t)(p1 & 0x3F);
                    kh_rcpm_rol(c, o, m, KH_MT32_HDR, a, pl, 7);
                }
            }
            break;
        case 0xED:
            if (mdev != 0xFF) kh_rcpm_ev(o, m, 0xA0, p1, p2);
            break;
        case 0xEE:
            if (mdev != 0xFF) kh_rcpm_ev(o, m, 0xE0, p1, p2);
            break;
        case 0xF5: {
            uint8_t b[2];
            kh_rcpm_keysig(b, (uint8_t)d0);
            kh_rcpm_meta(o, m, 0x59, b, 2);
            d0 = 0;
            break;
        }
        case 0xF6: {
            uint32_t q = inpos;
            uint32_t cnt = 0;
            if (ri->ver == 2) {
                cnt = 1;
                while (q < inlen && q < end && in[q] == 0xF7) {
                    cnt++; q += 4;
                }
            } else {
                cnt = 1;
                while (q < inlen && q < end && in[q] == 0xF7) {
                    cnt++; q += 6;
                }
            }
            {
                uint32_t per = (ri->ver == 2) ? 2u : 5u;
                uint32_t total = cnt * per;
                uint32_t bp = 0;
                if (total + 16 > txtcap) {
                    uint32_t nc = (total + 16 + 15) & ~15u;
                    uint8_t *nt = (uint8_t *)realloc(txt, nc);
                    if (!nt) { free(mpos); free(txt); return 3; }
                    txt = nt; txtcap = nc;
                }
                if (ri->ver == 2) {
                    if (inpos < 2) { free(mpos); free(txt); return 1; }
                    txt[bp++] = in[inpos - 2]; txt[bp++] = in[inpos - 1];
                    while (inpos < inlen && inpos < end && in[inpos] == 0xF7) {
                        if (inpos + 4 > inlen || bp + 2 > txtcap) break;
                        txt[bp++] = in[inpos + 2]; txt[bp++] = in[inpos + 3];
                        inpos += 4;
                    }
                } else {
                    if (inpos < 5) { free(mpos); free(txt); return 1; }
                    memcpy(txt, in + inpos - 5, 5); bp += 5;
                    while (inpos < inlen && inpos < end && in[inpos] == 0xF7) {
                        if (inpos + 6 > inlen || bp + 5 > txtcap) break;
                        memcpy(txt + bp, in + inpos + 1, 5);
                        bp += 5; inpos += 6;
                    }
                }
                {
                    uint16_t tl = kh_rcpm_trim((uint16_t)bp, txt, ' ', 0);
                    kh_rcpm_meta(o, m, 0x01, txt, tl);
                }
            }
            d0 = 0;
            break;
        }
        case 0xF8:
            if (lidx == 0) {
                /* loop end without start: ignore */
            } else {
                int take = 0;
                lidx--; lcnt[lidx]++;
                if (d0 == 0 || d0 >= 0x7F) {
                    if (mdev != 0xFF && lcnt[lidx] < 0x80)
                        kh_rcpm_ev(o, m, 0xB0, 0x6F, (uint8_t)lcnt[lidx]);
                    if (lcnt[lidx] < ti->loop_times) take = 1;
                } else if (lcnt[lidx] < d0) take = 1;
                if (take) {
                    parent = lpp[lidx]; inpos = lp[lidx]; lidx++;
                }
            }
            d0 = 0;
            break;
        case 0xF9:
            if (lidx >= 8) {
                /* too deep: ignore */
            } else {
                if (inpos == ti->loop_ofs && mdev != 0xFF)
                    kh_rcpm_ev(o, m, 0xB0, 0x6F, 0);
                lpp[lidx] = parent; lp[lidx] = inpos; lcnt[lidx] = 0;
                lidx++;
            }
            d0 = 0;
            break;
        case 0xFC:
            if (parent) {
                inpos = parent; parent = 0; rep = 0xFFFF;
            } else {
                if (ri->ver == 2) inpos -= 4;
                else inpos -= 6;
                for (;;) {
                    uint16_t mid; uint32_t rpos;
                    if (ri->ver == 2) {
                        uint8_t q0, q1, q2;
                        if (inpos + 4 > inlen || inpos + 4 > end) break;
                        q0 = in[inpos + 1]; q1 = in[inpos + 2];
                        q2 = in[inpos + 3];
                        mid = (uint16_t)((q0) | ((q1 & 3) << 8));
                        rpos = (uint32_t)((q1 & ~3) | (q2 << 8));
                        inpos += 4;
                    } else {
                        uint16_t a, b;
                        if (inpos + 6 > inlen || inpos + 6 > end) break;
                        if (!kh_rcpm_le16(in, inlen, inpos + 2, &a)) break;
                        if (!kh_rcpm_le16(in, inlen, inpos + 4, &b)) break;
                        mid = a;
                        rpos = (uint32_t)(0x2E + (b - 0x30) * 6);
                        inpos += 6;
                    }
                    if (mid >= mcnt) break;
                    if (base + rpos == prev) break;
                    if (!parent) parent = inpos;
                    rep = mid;
                    inpos = base + rpos;
                    if (inpos >= inlen || inpos >= end) { inpos = end; break; }
                    if (in[inpos] != 0xFC) break;
                }
            }
            d0 = 0;
            break;
        case 0xFD:
            if (mcnt >= 0x8000) { done = 1; break; }
            if (parent) { inpos = parent; parent = 0; rep = 0xFFFF; }
            if (mcnt >= malloc_n) {
                uint16_t nn = (uint16_t)(malloc_n * 2);
                uint32_t *np =
                    (uint32_t *)realloc(mpos, nn * sizeof(uint32_t));
                if (!np) { free(mpos); free(txt); return 3; }
                mpos = np; malloc_n = nn;
            }
            mpos[mcnt++] = inpos;
            bar++;
            d0 = 0;
            break;
        case 0xFE: done = 1; d0 = 0; break;
        default: break; /* unknown: skip, keep timing */
        }
        if (o->oom) break;
        /* advance time by d0 with running-note expiry */
        if (start_tick < 0 && d0 > 0) {
            /* handled below like original */
        }
        {
            uint32_t before = m->cur_dly;
            (void)before;
            kh_rcpm_advance(c, o, m, d0);
        }
        if (start_tick < 0 && m->cur_dly > 0) {
            int32_t st = (int32_t)start_tick + (int32_t)m->cur_dly;
            if (st >= 0) {
                m->cur_dly = (uint32_t)st; start_tick = 0;
            } else {
                start_tick = (int8_t)st; m->cur_dly = 0;
            }
        }
        if (o->oom) break;
    }
    free(txt); free(mpos);
    if (o->oom) return 3;
    if (mdev == 0xFF) m->cur_dly = 0;
    kh_rcpm_flush(c, o, m);
    *ppos = base + tlen;
    return 0;
}
/* ---- RCP preparse (timing only) ---- */
static int kh_rcpm_rcp_pre(kh_rcpm_ctx_t *c, const uint8_t *in, uint32_t inlen,
                           const kh_rcpm_rcp_t *ri, uint32_t start,
                           kh_rcpm_ti_t *ti) {
    uint32_t inpos = start, base, end, tlen, parent = 0;
    uint16_t malloc_n = 0x100, mcnt = 0;
    uint32_t *mpos = NULL;
    uint8_t lidx = 0;
    uint32_t lpp[8], lp[8], lt[8];
    uint16_t lcnt[8];
    int done = 0;
    (void)c;
    if (inpos >= inlen) return 1;
    base = inpos;
    if (ri->ver == 2) {
        uint16_t L;
        if (!kh_rcpm_le16(in, inlen, inpos, &L)) return 1;
        tlen = (L & ~3u) | ((L & 3u) << 16);
        inpos += 2;
    } else {
        if (!kh_rcpm_le32(in, inlen, inpos, &tlen)) return 1;
        inpos += 4;
    }
    end = base + tlen;
    if (end > inlen) end = inlen;
    if (inpos + 0x2A > inlen || inpos + 0x2A > end) return 1;
    inpos += 0x2A;
    ti->start = base; ti->tlen = tlen;
    ti->loop_ofs = 0; ti->ticks = 0; ti->loop_tick = 0;
    mpos = (uint32_t *)malloc(malloc_n * sizeof(uint32_t));
    if (!mpos) return 3;
    mpos[0] = inpos; mcnt = 1;
    while (inpos < end && !done) {
        uint8_t ct;
        uint16_t d0 = 0;
        if (ri->ver == 2) {
            if (inpos + 4 > end || inpos + 4 > inlen) break;
            ct = in[inpos]; d0 = in[inpos + 1]; inpos += 4;
        } else {
            uint16_t b;
            if (inpos + 6 > end || inpos + 6 > inlen) break;
            ct = in[inpos];
            if (!kh_rcpm_le16(in, inlen, inpos + 2, &d0)) break;
            if (!kh_rcpm_le16(in, inlen, inpos + 4, &b)) break;
            (void)b; inpos += 6;
        }
        switch (ct) {
        case 0xF8:
            if (lidx > 0) {
                lidx--; lcnt[lidx]++;
                if (d0 == 0) {
                    ti->loop_ofs = lp[lidx]; ti->loop_tick = lt[lidx];
                    done = 1;
                } else if (lcnt[lidx] < d0) {
                    parent = lpp[lidx]; inpos = lp[lidx]; lidx++;
                }
            }
            d0 = 0; break;
        case 0xF9:
            if (lidx < 8) {
                lpp[lidx] = parent; lp[lidx] = inpos; lt[lidx] = ti->ticks;
                lcnt[lidx] = 0; lidx++;
            }
            d0 = 0; break;
        case 0xFC:
            if (parent) { inpos = parent; parent = 0; }
            else {
                if (ri->ver == 2) inpos -= 4; else inpos -= 6;
                for (;;) {
                    uint32_t rpos; uint16_t mid;
                    if (ri->ver == 2) {
                        uint8_t q0, q1, q2;
                        if (inpos + 4 > inlen || inpos + 4 > end) break;
                        q0 = in[inpos + 1]; q1 = in[inpos + 2];
                        q2 = in[inpos + 3];
                        mid = (uint16_t)(q0 | ((q1 & 3) << 8));
                        rpos = (uint32_t)((q1 & ~3) | (q2 << 8));
                        inpos += 4;
                    } else {
                        uint16_t a, b;
                        if (inpos + 6 > inlen || inpos + 6 > end) break;
                        if (!kh_rcpm_le16(in, inlen, inpos + 2, &a)) break;
                        if (!kh_rcpm_le16(in, inlen, inpos + 4, &b)) break;
                        mid = a;
                        rpos = (uint32_t)(0x2E + (b - 0x30) * 6);
                        inpos += 6;
                    }
                    if (mid >= mcnt) break;
                    if (base + rpos == inpos - 4 ||
                        base + rpos == inpos - 6) break;
                    if (!parent) parent = inpos;
                    inpos = base + rpos;
                    if (inpos >= inlen || inpos >= end) { inpos = end; break; }
                    if (in[inpos] != 0xFC) break;
                }
            }
            d0 = 0; break;
        case 0xFD:
            if (mcnt >= 0x8000) { done = 1; break; }
            if (parent) { inpos = parent; parent = 0; }
            if (mcnt >= malloc_n) {
                uint16_t nn = (uint16_t)(malloc_n * 2);
                uint32_t *np =
                    (uint32_t *)realloc(mpos, nn * sizeof(uint32_t));
                if (!np) { free(mpos); return 3; }
                mpos = np; malloc_n = nn;
            }
            mpos[mcnt++] = inpos;
            d0 = 0; break;
        case 0xFE: done = 1; d0 = 0; break;
        default:
            if (ct >= 0xF0) d0 = 0; break;
        }
        ti->ticks += d0;
    }
    free(mpos);
    return 0;
}

/* ---- RCP main entry ---- */
static int kh_rcpm_rcp_to_smf(const uint8_t *in, uint32_t inlen,
                              const uint8_t *cm6, uint32_t cm6len,
                              const uint8_t *gsd1, uint32_t gsd1len,
                              const uint8_t *gsd2, uint32_t gsd2len,
                              uint8_t **out, uint32_t *outlen, int *ntrks,
                              char *err, uint32_t errcap,
                              char *ctrlmsg, uint32_t cmcap) {
    kh_rcpm_ctx_t ctx;
    kh_rcpm_out_t o;
    kh_rcpm_trk_t m;
    kh_rcpm_rcp_t ri;
    kh_rcpm_ti_t *ti = NULL;
    uint32_t inpos = 0, init_delay = 0;
    uint16_t t;
    int ctrl_cnt = 0, rc = 0;
    kh_rcpm_cm6_t cm6i; int have_cm6 = 0;
    kh_rcpm_gsd_t g1i, g2i; int have_g1 = 0, have_g2 = 0;
    uint8_t tmpb[8];

#define KERR(s) do { if (err && errcap) { strncpy(err, s, errcap - 1); \
    err[errcap - 1] = 0; } } while (0)
#define KMSG(s) do { if (ctrlmsg && cmcap && !ctrlmsg[0]) { \
    strncpy(ctrlmsg, s, cmcap - 1); ctrlmsg[cmcap - 1] = 0; } } while (0)

    kh_rcpm_ctx_init(&ctx);
    memset(&o, 0, sizeof o);
    if (ctrlmsg && cmcap) ctrlmsg[0] = 0;
    ri.ver = (uint8_t)kh_rcpm_detect(in, inlen);
    if (ri.ver >= 0x10) { KERR("RCP 아님"); return 0x10; }
    if (ri.ver != 2 && ri.ver != 3) { KERR("RCP 버전 미지원"); return 0x11; }

    if (ri.ver == 2) {
        if (inlen < 0x406) { KERR("헤더 잘림"); return 1; }
        if (!kh_rcpm_rstr(&ri.title, 0x40, in, inlen, 0x20) ||
            !kh_rcpm_rstr(&ri.comments, 0x150, in, inlen, 0x60)) {
            KERR("헤더 잘림"); return 1;
        }
        ri.cmnt_line = 28;
        ri.tickres = in[0x1C0];
        ri.bpm = in[0x1C1];
        ri.beat_n = in[0x1C2]; ri.beat_d = in[0x1C3];
        ri.key = in[0x1C4]; ri.transp = (int8_t)in[0x1C5];
        if (!kh_rcpm_rstr0(&ri.cm6, 0x10, in, inlen, 0x1C6) ||
            !kh_rcpm_rstr0(&ri.gsd1, 0x10, in, inlen, 0x1D6)) {
            KERR("헤더 잘림"); return 1;
        }
        ri.gsd2.max_sz = ri.gsd2.len = 0; ri.gsd2.ptr = NULL;
        ri.ntrk = in[0x1E6];
        ri.tickres = (uint16_t)(ri.tickres | (in[0x1E7] << 8));
        inpos = 0x206 + 0x200;
    } else {
        uint16_t v;
        if (inlen < 0xB18) { KERR("헤더 잘림"); return 1; }
        if (!kh_rcpm_rstr(&ri.title, 0x80, in, inlen, 0x20) ||
            !kh_rcpm_rstr(&ri.comments, 0x168, in, inlen, 0xA0)) {
            KERR("헤더 잘림"); return 1;
        }
        ri.cmnt_line = 30;
        if (!kh_rcpm_le16(in, inlen, 0x208, &ri.ntrk) ||
            !kh_rcpm_le16(in, inlen, 0x20A, &ri.tickres) ||
            !kh_rcpm_le16(in, inlen, 0x20C, &v)) {
            KERR("헤더 잘림"); return 1;
        }
        ri.bpm = v;
        ri.beat_n = in[0x20E]; ri.beat_d = in[0x20F];
        ri.key = in[0x210]; ri.transp = (int8_t)in[0x211];
        if (!kh_rcpm_rstr0(&ri.gsd1, 0x10, in, inlen, 0x298) ||
            !kh_rcpm_rstr0(&ri.gsd2, 0x10, in, inlen, 0x2A8) ||
            !kh_rcpm_rstr0(&ri.cm6, 0x10, in, inlen, 0x2B8)) {
            KERR("헤더 잘림"); return 1;
        }
        inpos = 0x318 + 0x800;
    }
    if (ri.bpm == 0) ri.bpm = 120;
    if (ri.tickres == 0) ri.tickres = 48;
    if (ri.ntrk == 0) ri.ntrk = 18;
    if (ri.ntrk > 64) ri.ntrk = 64;
    if (inpos > inlen) { KERR("헤더 잘림"); return 1; }

    ti = (kh_rcpm_ti_t *)calloc(ri.ntrk, sizeof(kh_rcpm_ti_t));
    if (!ti) { KERR("메모리 부족"); return 3; }
    {
        uint32_t p = inpos;
        p += 0x30 * 8;
        for (t = 0; t < ri.ntrk; t++) {
            int r;
            if (p >= inlen) break;
            r = kh_rcpm_rcp_pre(&ctx, in, inlen, &ri, p, &ti[t]);
            if (r == 3) { free(ti); KERR("메모리 부족"); return 3; }
            if (r) break;
            ti[t].loop_times =
                (uint16_t)(ti[t].loop_ofs ? ctx.num_loops : 0);
            p += ti[t].tlen;
            if (ti[t].tlen == 0) break;
        }
    }
    kh_rcpm_balance(&ctx, ti, ri.ntrk, ri.tickres / 4);

    if (cm6 && cm6len) {
        if (kh_rcpm_parse_cm6(cm6, cm6len, &cm6i) == 0) {
            have_cm6 = 1; ctrl_cnt++;
        } else KMSG("CM6 형식 오류");
    } else if (ri.cm6.len) KMSG("CM6 없음");
    if (gsd1 && gsd1len) {
        if (kh_rcpm_parse_gsd(gsd1, gsd1len, &g1i) == 0) {
            have_g1 = 1; ctrl_cnt++;
        } else KMSG("GSD 형식 오류");
    } else if (ri.gsd1.len) KMSG("GSD 없음");
    if (gsd2 && gsd2len) {
        if (kh_rcpm_parse_gsd(gsd2, gsd2len, &g2i) == 0) {
            have_g2 = 1; ctrl_cnt++;
        } else KMSG("GSD2 형식 오류");
    } else if (ri.gsd2.len) KMSG("GSD2 없음");

    o.alloc = 0x20000;
    o.data = (uint8_t *)malloc(o.alloc);
    if (!o.data) { free(ti); KERR("메모리 부족"); return 3; }
    o.pos = 0;
    ctx.tick_res = ri.tickres;

    kh_rcpm_hdr(&o, 1, (uint16_t)(1 + ctrl_cnt + ri.ntrk), ri.tickres);
    kh_rcpm_trk_start(&o, &m);
    m.mid_chn = 0; ctx.nrun = 0; ctx.tick_count = 0;
    if (ri.title.len) kh_rcpm_meta(&o, &m, 0x03, ri.title.ptr, ri.title.len);
    if (ri.comments.len) {
        uint16_t s;
        for (s = 0; s < ri.comments.len; s += ri.cmnt_line) {
            uint16_t L = kh_rcpm_trim(
                (uint16_t)(s + ri.cmnt_line <= ri.comments.len
                               ? ri.cmnt_line
                               : ri.comments.len - s),
                ri.comments.ptr + s, ' ', 0);
            if (L == 0) L = 1;
            kh_rcpm_meta(&o, &m, 0x01, ri.comments.ptr + s, L);
        }
    }
    {
        uint32_t tv = kh_rcpm_tempo(ri.bpm, 0x40);
        uint8_t b[4];
        ctx.tempo_ticks = tv;
        b[0] = (uint8_t)(tv >> 24); b[1] = (uint8_t)(tv >> 16);
        b[2] = (uint8_t)(tv >> 8); b[3] = (uint8_t)tv;
        kh_rcpm_meta(&o, &m, 0x51, b + 1, 3);
    }
    if (ri.beat_n > 0) {
        kh_rcpm_timesig(tmpb, ri.beat_n, ri.beat_d);
        kh_rcpm_meta(&o, &m, 0x58, tmpb, 4);
    }
    {
        uint8_t kb[2];
        kh_rcpm_keysig(kb, ri.key);
        kh_rcpm_meta(&o, &m, 0x59, kb, 2);
    }
    kh_rcpm_ev(&o, &m, 0xFF, 0x2F, 0x00);
    kh_rcpm_trk_end(&o, &m);

    if (have_cm6) {
        kh_rcpm_trk_start(&o, &m);
        m.mid_chn = 0; ctx.nrun = 0;
        {
            uint32_t before = ctx.tick_count;
            (void)before;
            if (ri.cm6.len) kh_rcpm_meta(&o, &m, 0x03, ri.cm6.ptr, ri.cm6.len);
            kh_rcpm_mt32_reset(&ctx, &o, &m);
            kh_rcpm_cm6_trk(&ctx, &o, &m, &cm6i);
            init_delay += ctx.tick_count;
            ctx.tick_count = 0;
        }
        kh_rcpm_ev(&o, &m, 0xFF, 0x2F, 0x00);
        kh_rcpm_trk_end(&o, &m);
    }
    if (have_g1) {
        kh_rcpm_trk_start(&o, &m);
        m.mid_chn = 0; ctx.nrun = 0;
        {
            if (ri.gsd1.len) kh_rcpm_meta(&o, &m, 0x03, ri.gsd1.ptr,
                                          ri.gsd1.len);
            if (ri.gsd2.len) {
                tmpb[0] = 0;
                kh_rcpm_meta(&o, &m, 0x21, tmpb, 1);
            }
            kh_rcpm_gsd_trk(&ctx, &o, &m, &g1i);
            init_delay += ctx.tick_count;
            ctx.tick_count = 0;
        }
        kh_rcpm_ev(&o, &m, 0xFF, 0x2F, 0x00);
        kh_rcpm_trk_end(&o, &m);
    }
    if (have_g2) {
        kh_rcpm_trk_start(&o, &m);
        m.mid_chn = 0; ctx.nrun = 0;
        {
            if (ri.gsd2.len) kh_rcpm_meta(&o, &m, 0x03, ri.gsd2.ptr,
                                          ri.gsd2.len);
            tmpb[0] = 1;
            kh_rcpm_meta(&o, &m, 0x21, tmpb, 1);
            kh_rcpm_gsd_trk(&ctx, &o, &m, &g2i);
            init_delay += ctx.tick_count;
            ctx.tick_count = 0;
        }
        kh_rcpm_ev(&o, &m, 0xFF, 0x2F, 0x00);
        kh_rcpm_trk_end(&o, &m);
    }

    for (t = 0; t < 8; t++) {
        if (inpos + 0x30 > inlen) break;
        if (!kh_rcpm_rstr(&ri.usr[t].name, 0x18, in, inlen, inpos)) break;
        inpos += 0x18;
        ri.usr[t].data = in + inpos;
        ri.usr[t].dlen =
            kh_rcpm_trim(0x18, in + inpos, (char)0xF7, 1);
        inpos += 0x18;
    }
    if (init_delay > 0) {
        uint32_t bar;
        if (ri.beat_n == 0 || ri.beat_d == 0)
            bar = 4 * ctx.tick_res;
        else
            bar = (uint32_t)ri.beat_n * 4 * ctx.tick_res / ri.beat_d;
        if (bar == 0) bar = 1;
        init_delay = (init_delay + bar - 1) / bar * bar;
    }

    rc = 0;
    {
        uint16_t done = 0;
        for (t = 0; t < ri.ntrk; t++) {
            int r;
            kh_rcpm_trk_start(&o, &m);
            m.mid_chn = 0; ctx.nrun = 0; ctx.tick_count = 0;
            m.cur_dly = init_delay;
            r = kh_rcpm_rcp_trk(&ctx, in, inlen, &ri, &inpos, &ti[t], &o, &m);
            kh_rcpm_ev(&o, &m, 0xFF, 0x2F, 0x00);
            kh_rcpm_trk_end(&o, &m);
            done++;
            if (r == 1) break; /* early EOF: assume trkCnt wrong */
            if (r) { rc = r; break; }
            if (o.oom) { rc = 3; break; }
        }
        *out = o.data; *outlen = o.pos;
        if (ntrks) *ntrks = done;
        o.pos = 0;
        kh_rcpm_hdr(&o, 1, (uint16_t)(1 + ctrl_cnt + done), ri.tickres);
    }
    free(ti);
    if (o.oom) {
        free(*out); *out = NULL; *outlen = 0;
        KERR("메모리 부족");
        return 3;
    }
    if (rc == 3) { KERR("메모리 부족"); return 3; }
    return 0;
}
/* ---- MMD conversion ---- */
typedef struct {
    uint8_t bpm;
    int8_t transp;
    const uint8_t *usr[8];
    const char *title;
    uint32_t title_len;
} kh_rcpm_mmd_t;

static int kh_rcpm_is_mmd(const uint8_t *d, uint32_t n) {
    uint32_t s[18];
    int t;
    if (!d || n < 0x4C) return 0;
    if (d[0] < 20 || d[0] > 240) return 0;
    for (t = 0; t < 18; t++) {
        uint16_t st;
        uint8_t ch;
        if (2u + (uint32_t)t * 4 + 4 > n) return 0;
        st = (uint16_t)(d[2 + t * 4] | (d[3 + t * 4] << 8));
        ch = d[5 + t * 4];
        if (!(ch == 0xFF || (ch & 0x0F) <= 0x0F)) return 0;
        if (st < 0x4A || st > 0x8000) return 0;
        s[t] = st;
    }
    if (s[0] < 0x4A || s[0] > 0x400) return 0;
    for (t = 1; t < 18; t++)
        if (s[t] < s[t - 1]) return 0;
    return 1;
}

static uint32_t kh_rcpm_syx_size(const uint8_t *d, uint32_t n, uint32_t p) {
    uint32_t q = p;
    while (q < n && d[q] != 0xF7) q++;
    if (q < n) q++;
    return q - p;
}

static int kh_rcpm_mmd_pre(kh_rcpm_ctx_t *c, const uint8_t *in, uint32_t inlen,
                           kh_rcpm_ti_t *ti) {
    uint32_t inpos;
    uint8_t done = 0, lidx = 0;
    uint8_t cm[4], tb;
    uint8_t lcm[16][4];
    uint32_t lp[16], lt[16];
    uint16_t lc[16];
    (void)c;
    if (ti->start >= inlen) return 1;
    inpos = ti->start;
    ti->ticks = 0; ti->loop_ofs = 0; ti->loop_tick = 0;
    memset(cm, 0, 4); memset(lcm, 0, sizeof lcm);
    memset(lp, 0, sizeof lp); memset(lt, 0, sizeof lt);
    memset(lc, 0, sizeof lc);
    while (inpos < inlen && !done) {
        uint8_t ct, dl;
        ct = in[inpos];
        if (ct >= 0x80 && ct <= 0x8F) {
            uint8_t mask = (uint8_t)(ct & 0x0F);
            inpos++;
            for (tb = 0; tb < 4; tb++, mask <<= 1) {
                if (mask & 0x08) {
                    if (inpos >= inlen) return 0;
                    cm[tb] = in[inpos++];
                }
            }
        } else {
            if (inpos + 4 > inlen) return 0;
            for (tb = 0; tb < 4; tb++) cm[tb] = in[inpos + tb];
            inpos += 4;
        }
        ct = cm[0];
        dl = (ct >= 0xF0) ? 0 : cm[1];
        switch (ct) {
        case 0x98:
            inpos += kh_rcpm_syx_size(in, inlen, inpos);
            break;
        case 0xF8:
            if (lidx > 0) {
                lidx--; lc[lidx]++;
                if (cm[1] == 0 || cm[1] >= 0x7F) {
                    ti->loop_ofs = lp[lidx]; ti->loop_tick = lt[lidx];
                    done = 1;
                } else if (lc[lidx] < cm[1]) {
                    memcpy(cm, lcm[lidx], 4);
                    inpos = lp[lidx]; lidx++;
                }
            }
            break;
        case 0xF9:
            if (lidx < 16) {
                memcpy(lcm[lidx], cm, 4);
                lp[lidx] = inpos; lt[lidx] = ti->ticks; lc[lidx] = 0;
                if (lidx > 0 && lp[lidx] == lp[lidx - 1]) lidx--;
                lidx++;
            }
            break;
        case 0xFE: done = 1; break;
        }
        ti->ticks += dl;
    }
    return 0;
}

static int kh_rcpm_mmd_trk(kh_rcpm_ctx_t *c, const uint8_t *in, uint32_t inlen,
                           const kh_rcpm_mmd_t *mi, kh_rcpm_ti_t *ti,
                           kh_rcpm_out_t *o, kh_rcpm_trk_t *m, int tid) {
    uint32_t inpos;
    uint8_t mdev = 0, mch = 0;
    int8_t transp;
    uint8_t tmp[64], gs[6];
    uint8_t done = 0, lidx = 0, tb;
    uint8_t cm[4], lcm[16][4];
    uint32_t lp[16];
    uint16_t lc[16];
    uint8_t *txt = NULL;
    uint32_t txtcap = 0;

    if (ti->start >= inlen) return 1;
    inpos = ti->start;
    if (ti->chn_dummy) { mdev = 0xFF; }
    else { mdev = (uint8_t)(ti->chn >> 4); mch = (uint8_t)(ti->chn & 0x0F); }
    transp = ti->transp;
    if (mdev != 0xFF) kh_rcpm_meta(o, m, 0x20, &mch, 1);
    if (transp & 0x80) transp = 0;
    else {
        transp = (int8_t)((transp & 0x40) ? (-0x80 + transp) : transp);
        transp = (int8_t)(transp + mi->transp);
    }
    memset(gs, 0, 6); memset(cm, 0, 4);
    c->nrun = 0; m->mid_chn = mch;
    while (inpos < inlen && !done && !o->oom) {
        uint32_t prev = inpos;
        uint8_t ct, dl;
        ct = in[inpos];
        if (ct >= 0x80 && ct <= 0x8F) {
            uint8_t mask = (uint8_t)(ct & 0x0F);
            inpos++;
            for (tb = 0; tb < 4; tb++, mask <<= 1) {
                if (mask & 0x08) {
                    if (inpos >= inlen) goto mmd_trunc;
                    cm[tb] = in[inpos++];
                }
            }
        } else {
            if (inpos + 4 > inlen) goto mmd_trunc;
            for (tb = 0; tb < 4; tb++) cm[tb] = in[inpos + tb];
            inpos += 4;
        }
        ct = cm[0];
        dl = (ct >= 0xF0) ? 0 : cm[1];
        if (ct < 0x80) {
            uint8_t dur = cm[2];
            int play = (dur > 0 && cm[3] > 0);
            if (play) {
                uint8_t note = (uint8_t)((ct + transp) & 0x7F);
                int r, found = 0;
                kh_rcpm_advance(c, o, m, 0);
                for (r = 0; r < c->nrun; r++) {
                    if (c->run[r].note == note) {
                        c->run[r].rem = (uint16_t)m->cur_dly + dur;
                        play = 0; found = 1; break;
                    }
                }
                (void)found;
                if (play && mdev != 0xFF)
                    kh_rcpm_note_on(c, o, m, mch, note, cm[3], dur);
            }
        } else switch (ct) {
        case 0x90: case 0x91: case 0x92: case 0x93:
        case 0x94: case 0x95: case 0x96: case 0x97:
            if (mdev != 0xFF) {
                const uint8_t *sd = mi->usr[ct & 7];
                uint16_t gl;
                if (!sd) break;
                gl = kh_rcpm_syxexp(sizeof tmp, sd, tmp, sizeof tmp, cm[2],
                                   cm[3], mch);
                if (gl > 1) kh_rcpm_long(o, m, 0xF0, tmp, gl);
            }
            break;
        case 0x98: {
            uint32_t sz = kh_rcpm_syx_size(in, inlen, inpos);
            if (sz + 16 > txtcap) {
                uint32_t nc = (sz + 16 + 15) & ~15u;
                uint8_t *nt = (uint8_t *)realloc(txt, nc);
                if (!nt) { free(txt); return 3; }
                txt = nt; txtcap = nc;
            }
            if (mdev != 0xFF) {
                uint32_t gl = kh_rcpm_syxexp((uint16_t)(sz > 0xFFFF ? 0xFFFF : sz),
                                            in + inpos, txt, txtcap, cm[2],
                                            cm[3], mch);
                kh_rcpm_long(o, m, 0xF0, txt, gl);
            }
            inpos += sz;
            break;
        }
        case 0xC0: case 0xC1: case 0xC2: case 0xC3: case 0xC7: case 0xC8:
        case 0xC9: case 0xCC: case 0xCD: case 0xCE:
            if (mdev != 0xFF) {
                static const uint8_t DP[16] =
                    { 8, 0, 4, 0x11, 0xFF, 0x15, 0xFF, 0x12,
                      0x13, 0x10, 0xFF, 0xFF, 0x1B, 0x18, 0x19, 0x1A };
                tmp[0] = 0x43; tmp[1] = (uint8_t)(0x10 | m->mid_chn);
                tmp[2] = (uint8_t)(DP[ct & 0x0F] | (cm[2] >> 7));
                tmp[3] = cm[2]; tmp[4] = cm[3]; tmp[5] = 0xF7;
                kh_rcpm_long(o, m, 0xF0, tmp, 6);
            }
            break;
        case 0xC5:
            if (mdev != 0xFF) {
                tmp[0] = 0x43; tmp[1] = (uint8_t)(0x10 | m->mid_chn);
                tmp[2] = 0x15; tmp[3] = cm[2];
                if (cm[2] < 0x40) {
                    tmp[4] = cm[3]; tmp[5] = (uint8_t)(cm[3] & 0x0F);
                    tmp[6] = (uint8_t)(cm[3] >> 4); tmp[7] = 0xF7;
                    kh_rcpm_long(o, m, 0xF0, tmp, 8);
                } else {
                    tmp[4] = (uint8_t)(cm[3] & 0x0F);
                    tmp[5] = (uint8_t)(cm[3] >> 4); tmp[6] = 0xF7;
                    kh_rcpm_long(o, m, 0xF0, tmp, 7);
                }
            }
            break;
        case 0xC6:
            if (mdev != 0xFF) {
                tmp[0] = 0x43; tmp[1] = 0x75; tmp[2] = m->mid_chn;
                tmp[3] = 0x10; tmp[4] = cm[2]; tmp[5] = cm[3];
                tmp[6] = 0xF7;
                kh_rcpm_long(o, m, 0xF0, tmp, 7);
            }
            break;
        case 0xCA: case 0xCB:
            if (mdev != 0xFF) {
                tmp[0] = 0x43; tmp[1] = (uint8_t)(0x10 | m->mid_chn);
                tmp[2] = (uint8_t)(0x7B + (ct - 0xCA));
                tmp[3] = cm[2]; tmp[4] = cm[3]; tmp[5] = 0xF7;
                kh_rcpm_long(o, m, 0xF0, tmp, 6);
            }
            break;
        case 0xCF:
            if (mdev != 0xFF) {
                tmp[0] = 0x43; tmp[1] = (uint8_t)(0x10 | m->mid_chn);
                tmp[2] = 0x1A; tmp[3] = cm[2];
                if (cm[2] < 0x1B || cm[2] >= 0x60) {
                    tmp[4] = cm[3]; tmp[5] = 0xF7;
                    kh_rcpm_long(o, m, 0xF0, tmp, 6);
                } else {
                    tmp[4] = (uint8_t)(cm[3] >> 7);
                    tmp[5] = (uint8_t)(cm[3] & 0x7F); tmp[6] = 0xF7;
                    kh_rcpm_long(o, m, 0xF0, tmp, 7);
                }
            }
            break;
        case 0xDC:
            if (mdev != 0xFF) {
                tmp[0] = 0x41; tmp[1] = 0x32; tmp[2] = m->mid_chn;
                tmp[3] = cm[2]; tmp[4] = cm[3]; tmp[5] = 0xF7;
                kh_rcpm_long(o, m, 0xF0, tmp, 6);
            }
            break;
        case 0xDD: gs[2] = cm[2]; gs[3] = cm[3]; break;
        case 0xDE:
            gs[4] = cm[2]; gs[5] = cm[3];
            if (mdev != 0xFF) {
                uint8_t k, ck = 0;
                tmp[0] = 0x41; tmp[1] = gs[0]; tmp[2] = gs[1]; tmp[3] = 0x12;
                for (k = 0; k < 4; k++) {
                    tmp[4 + k] = gs[2 + k]; ck = (uint8_t)(ck + gs[2 + k]);
                }
                tmp[8] = (uint8_t)((0x100 - ck) & 0x7F); tmp[9] = 0xF7;
                kh_rcpm_long(o, m, 0xF0, tmp, 10);
            }
            break;
        case 0xDF: gs[0] = cm[2]; gs[1] = cm[3]; break;
        case 0xE2:
            if (mdev != 0xFF) {
                kh_rcpm_ev(o, m, 0xB0, 0x00, cm[3]);
                kh_rcpm_ev(o, m, 0xB0, 0x20, 0x00);
                kh_rcpm_ev(o, m, 0xC0, cm[2], 0x00);
            }
            break;
        case 0xE6: {
            uint8_t tb2 = (uint8_t)(cm[2] - 1);
            if (tb2 == 0xFF) {
                if (!c->keep_dummy) { mdev = 0xFF; mch = 0; }
            } else {
                mdev = (uint8_t)(tb2 >> 4); mch = (uint8_t)(tb2 & 0x0F);
                kh_rcpm_meta(o, m, 0x20, &mch, 1);
            }
            m->mid_chn = mch;
            break;
        }
        case 0xE7: {
            uint32_t tv = kh_rcpm_tempo(mi->bpm, cm[2]);
            uint8_t b[4];
            b[0] = (uint8_t)(tv >> 24); b[1] = (uint8_t)(tv >> 16);
            b[2] = (uint8_t)(tv >> 8); b[3] = (uint8_t)tv;
            kh_rcpm_meta(o, m, 0x51, b + 1, 3);
            break;
        }
        case 0xEA:
            if (mdev != 0xFF) kh_rcpm_ev(o, m, 0xD0, cm[2], 0);
            break;
        case 0xEB:
            if (mdev != 0xFF) kh_rcpm_ev(o, m, 0xB0, cm[2], cm[3]);
            break;
        case 0xEC:
            if (mdev != 0xFF) kh_rcpm_ev(o, m, 0xC0, cm[2], 0);
            break;
        case 0xED:
            if (mdev != 0xFF) kh_rcpm_ev(o, m, 0xA0, cm[2], cm[3]);
            break;
        case 0xEE:
            if (mdev != 0xFF) kh_rcpm_ev(o, m, 0xE0, cm[2], cm[3]);
            break;
        case 0xF8:
            if (lidx == 0) {
                /* ignore */
            } else {
                int take = 0;
                lidx--; lc[lidx]++;
                if (cm[1] == 0 || cm[1] >= 0x7F) {
                    if (lc[lidx] < 0x80 && mdev != 0xFF)
                        kh_rcpm_ev(o, m, 0xB0, 0x6F, (uint8_t)lc[lidx]);
                    if (lc[lidx] < ti->loop_times) take = 1;
                } else if (lc[lidx] < cm[1]) take = 1;
                if (take) {
                    memcpy(cm, lcm[lidx], 4);
                    inpos = lp[lidx]; lidx++;
                }
            }
            break;
        case 0xF9:
            if (lidx >= 16) {
                /* ignore */
            } else {
                if (inpos == ti->loop_ofs && mdev != 0xFF)
                    kh_rcpm_ev(o, m, 0xB0, 0x6F, 0);
                memcpy(lcm[lidx], cm, 4);
                lp[lidx] = inpos; lc[lidx] = 0;
                if (lidx > 0 && lp[lidx] == lp[lidx - 1]) lidx--;
                lidx++;
            }
            break;
        case 0xFE: case 0xFF: done = 1; break;
        default:
            kh_rcpm_ev(o, m, 0xB0, 0x70, (uint8_t)(ct & 0x7F));
            break;
        }
        (void)prev;
        kh_rcpm_advance(c, o, m, dl);
        if (o->oom) break;
    }
mmd_trunc:
    free(txt);
    if (o->oom) return 3;
    if (mdev == 0xFF) m->cur_dly = 0;
    kh_rcpm_flush(c, o, m);
    return 0;
}

static int kh_rcpm_mmd_to_smf(const uint8_t *in, uint32_t inlen,
                              uint8_t **out, uint32_t *outlen, int *ntrks,
                              char *err, uint32_t errcap) {
    kh_rcpm_ctx_t ctx;
    kh_rcpm_out_t o;
    kh_rcpm_trk_t m;
    kh_rcpm_mmd_t mi;
    kh_rcpm_ti_t ti[18];
    int t;
    uint8_t tmpb[8];

    kh_rcpm_ctx_init(&ctx);
    memset(&o, 0, sizeof o);
    if (!kh_rcpm_is_mmd(in, inlen)) {
        if (err && errcap) {
            strncpy(err, "MMD 아님", errcap - 1); err[errcap - 1] = 0;
        }
        return 0x20;
    }
    mi.bpm = in[0];
    if (mi.bpm == 0) mi.bpm = 120;
    mi.transp = (int8_t)in[1];
    for (t = 0; t < 18; t++) {
        uint16_t st;
        kh_rcpm_le16(in, inlen, 2 + t * 4, &st);
        ti[t].start = st; ti[t].tlen = 0;
        ti[t].transp = in[2 + t * 4 + 2];
        ti[t].chn = in[2 + t * 4 + 3];
        ti[t].chn_dummy = (ti[t].chn == 0xFF) ? 1 : 0;
        if (ti[t].chn_dummy && !ctx.keep_dummy) ti[t].chn = 0;
        ti[t].loop_ofs = 0; ti[t].ticks = 0; ti[t].loop_tick = 0;
        ti[t].loop_times = 0;
    }
    {
        uint16_t up;
        for (t = 0; t < 8; t++) mi.usr[t] = NULL;
        if (kh_rcpm_le16(in, inlen, 0x4A, &up) && ti[0].start >= 0x4C && up &&
            up < inlen) {
            uint32_t p = up;
            for (t = 0; t < 8 && p + 1 < inlen; t++, p += 2) {
                uint16_t sp;
                kh_rcpm_le16(in, inlen, p, &sp);
                if (sp >= inlen) continue;
                mi.usr[t] = in + sp;
            }
        }
    }
    mi.title = NULL; mi.title_len = 0;
    if (ti[0].start > 0x50 && 0x50 < inlen) {
        uint32_t mx = inlen - 0x50, L = 0;
        while (L < mx && in[0x50 + L] != 0) L++;
        if (L > 0 && L < 256) { mi.title = (const char *)(in + 0x50); mi.title_len = L; }
    }
    for (t = 0; t < 18; t++) {
        kh_rcpm_mmd_pre(&ctx, in, inlen, &ti[t]);
        ti[t].loop_times =
            (uint16_t)(ti[t].loop_ofs ? ctx.num_loops : 0);
    }
    kh_rcpm_balance(&ctx, ti, 18, 48 / 4);

    o.alloc = 0x20000;
    o.data = (uint8_t *)malloc(o.alloc);
    if (!o.data) {
        if (err && errcap) {
            strncpy(err, "메모리 부족", errcap - 1); err[errcap - 1] = 0;
        }
        return 3;
    }
    o.pos = 0;
    ctx.tick_res = 48;
    kh_rcpm_hdr(&o, 1, 18, 48);
    {
        int done = 0, rc = 0;
        for (t = 0; t < 18; t++) {
            int r;
            kh_rcpm_trk_start(&o, &m);
            m.mid_chn = 0; ctx.nrun = 0; ctx.tick_count = 0;
            if (t == 0) {
                uint32_t tv;
                uint8_t b[4];
                if (mi.title && mi.title_len)
                    kh_rcpm_meta(&o, &m, 0x03, mi.title, mi.title_len);
                tv = kh_rcpm_tempo(mi.bpm, 0x40);
                b[0] = (uint8_t)(tv >> 24); b[1] = (uint8_t)(tv >> 16);
                b[2] = (uint8_t)(tv >> 8); b[3] = (uint8_t)tv;
                kh_rcpm_meta(&o, &m, 0x51, b + 1, 3);
            }
            r = kh_rcpm_mmd_trk(&ctx, in, inlen, &mi, &ti[t], &o, &m, t);
            kh_rcpm_ev(&o, &m, 0xFF, 0x2F, 0x00);
            kh_rcpm_trk_end(&o, &m);
            done++;
            if (r == 1) break;
            if (r) { rc = r; break; }
            if (o.oom) { rc = 3; break; }
        }
        *out = o.data; *outlen = o.pos;
        if (ntrks) *ntrks = done;
        o.pos = 0;
        kh_rcpm_hdr(&o, 1, (uint16_t)done, 48);
        (void)tmpb;
        if (o.oom) {
            free(*out); *out = NULL; *outlen = 0;
            if (err && errcap) {
                strncpy(err, "메모리 부족", errcap - 1); err[errcap - 1] = 0;
            }
            return 3;
        }
        if (rc == 3) {
            if (err && errcap) {
                strncpy(err, "메모리 부족", errcap - 1); err[errcap - 1] = 0;
            }
            return 3;
        }
    }
    return 0;
}

#ifdef KERR
#undef KERR
#endif
#ifdef KMSG
#undef KMSG
#endif

/* referenced control filenames (NUL-terminated, "" if none). returns 2/3 or <0 */
static int kh_rcpm_rcp_refs(const uint8_t *in, uint32_t inlen,
                            char *cm6, uint32_t cm6cap,
                            char *gsd1, uint32_t g1cap,
                            char *gsd2, uint32_t g2cap) {
    int v;
    if (cm6 && cm6cap) cm6[0] = 0;
    if (gsd1 && g1cap) gsd1[0] = 0;
    if (gsd2 && g2cap) gsd2[0] = 0;
    v = kh_rcpm_detect(in, inlen);
    if (v != 2 && v != 3) return -1;
    {
        kh_rcpm_str_t a, b, c;
        if (v == 2) {
            if (inlen < 0x1E6 ||
                !kh_rcpm_rstr0(&a, 0x10, in, inlen, 0x1C6) ||
                !kh_rcpm_rstr0(&b, 0x10, in, inlen, 0x1D6))
                return -2;
            c.len = 0; c.ptr = NULL;
            if (cm6 && cm6cap) {
                uint32_t L = a.len < cm6cap - 1 ? a.len : cm6cap - 1;
                memcpy(cm6, a.ptr, L); cm6[L] = 0;
            }
            if (gsd1 && g1cap) {
                uint32_t L = b.len < g1cap - 1 ? b.len : g1cap - 1;
                memcpy(gsd1, b.ptr, L); gsd1[L] = 0;
            }
        } else {
            if (inlen < 0x2C8 ||
                !kh_rcpm_rstr0(&a, 0x10, in, inlen, 0x298) ||
                !kh_rcpm_rstr0(&b, 0x10, in, inlen, 0x2A8) ||
                !kh_rcpm_rstr0(&c, 0x10, in, inlen, 0x2B8))
                return -2;
            if (gsd1 && g1cap) {
                uint32_t L = a.len < g1cap - 1 ? a.len : g1cap - 1;
                memcpy(gsd1, a.ptr, L); gsd1[L] = 0;
            }
            if (gsd2 && g2cap) {
                uint32_t L = b.len < g2cap - 1 ? b.len : g2cap - 1;
                memcpy(gsd2, b.ptr, L); gsd2[L] = 0;
            }
            if (cm6 && cm6cap) {
                uint32_t L = c.len < cm6cap - 1 ? c.len : cm6cap - 1;
                memcpy(cm6, c.ptr, L); cm6[L] = 0;
            }
        }
    }
    return v;
}

/* filename (ASCII) -> "rcp" | "mmd" | NULL. .r36/.g36/.mcp are RCP sisters. */
static const char *kh_rcpm_ext_kind(const char *name) {
    const char *dot = NULL, *p;
    if (!name) return NULL;
    for (p = name; *p; p++)
        if (*p == '.') dot = p;
    if (!dot || !dot[1]) return NULL;
    {
        char a = dot[1], b = dot[2], c = dot[3], d = dot[4];
        if (a >= 'A' && a <= 'Z') a = (char)(a + 32);
        if (b >= 'A' && b <= 'Z') b = (char)(b + 32);
        if (c >= 'A' && c <= 'Z') c = (char)(c + 32);
        if (d >= 'A' && d <= 'Z') d = (char)(d + 32);
        if (a == 'r' && b == 'c' && c == 'p' && d == 0) return "rcp";
        if (a == 'r' && b == '3' && c == '6' && d == 0) return "rcp";
        if (a == 'g' && b == '3' && c == '6' && d == 0) return "rcp";
        if (a == 'm' && b == 'c' && c == 'p' && d == 0) return "rcp";
        if (a == 'm' && b == 'm' && c == 'd' && d == 0) return "mmd";
        if (a == 'c' && b == 'm' && c == '6' && d == 0) return "cm6";
        if (a == 'g' && b == 's' && c == 'd' && d == 0) return "gsd";
    }
    return NULL;
}

/* convenience: detect raw bytes -> "rcp" | "cm6" | "gsd" | "mmd" | NULL */
static const char *kh_rcpm_data_kind(const uint8_t *d, uint32_t n) {
    int v;
    if (!d || !n) return NULL;
    v = kh_rcpm_detect(d, n);
    if (v == 2 || v == 3) return "rcp";
    if (v == 0x10) return "cm6";
    if (v == 0x11) return "gsd";
    if (kh_rcpm_is_mmd(d, n)) return "mmd";
    return NULL;
}
