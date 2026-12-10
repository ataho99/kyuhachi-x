/*
 *  Copyright (C) 2002-2021  The DOSBox Team
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 2 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License along
 *  with this program; if not, write to the Free Software Foundation, Inc.,
 *  51 Franklin Street, Fifth Floor, Boston, MA 02110-1301, USA.
 */

/* M18 PROBE: M15c와 같은 KH_ZZDIAG 기본값 (코어 파일 선례) */
#ifndef KH_ZZDIAG
#define KH_ZZDIAG 1
#endif
#include <assert.h>
#include <string.h>
#include <stdio.h>
#include "control.h"
#include "dosbox.h"
#include "inout.h"
#include "logging.h"
#include "setup.h"
#include "cpu.h"
#include "../src/cpu/lazyflags.h"
#include "callback.h"

//#define ENABLE_PORTLOG

#include <math.h> /* floor */

#include <vector>
#include "kh_probe.h"
#include "pic.h"
#include "mem.h"

extern bool pcibus_enable;

#define IO_callouts_max (IO_TYPE_MAX - IO_TYPE_MIN)
#define IO_callouts_index(t) (t - IO_TYPE_MIN)

class IO_callout_vector : public std::vector<IO_CalloutObject> {
public:
    IO_callout_vector() : std::vector<IO_CalloutObject>(), getcounter(0), alloc_from(0) { };
public:
    unsigned int getcounter;
    unsigned int alloc_from;
};

IO_WriteHandler * io_writehandlers[3][IO_MAX];
IO_ReadHandler * io_readhandlers[3][IO_MAX];

#ifdef KH_ZZDIAG /* M18 PROBE: 빈도·시계열 바늘 (동작 불변, 로그만) */
static int kh_probe_on = 0; /* 기본 false. M15c REGHIT(무조건 계수)와 달리 per-access 로그라 런타임 스위치 — 사유는 probe2_design.md */
static Bitu IO_ReadSlowPath(Bitu port, Bitu iolen);
static void IO_WriteSlowPath(Bitu port, Bitu val, Bitu iolen);
extern "C" int kh_probe_active(void) { return kh_probe_on; }
extern "C" { int kh_z13_gate = 0; void kh_ztr(unsigned c, unsigned ip); }   /* zz13: */
extern "C" void kh_pit0_get(unsigned *mode, unsigned *cntr);   /* zz10: timer.cpp */
extern "C" void kh_guest_ctx(unsigned *o_cs, unsigned *o_ip, unsigned *o_st) {   /* KH-K121r: guest cs:ip + top 6 stack words (log only) */
    unsigned sp = (unsigned)reg_esp & 0xffffu; unsigned base = (unsigned)SegPhys(ss); int i;
    *o_cs = (unsigned)SegValue(cs); *o_ip = (unsigned)reg_eip;
    for (i = 0; i < 6; i++) o_st[i] = (unsigned)mem_readw((PhysPt)(base + ((sp + 2u * (unsigned)i) & 0xffffu)));
}
extern "C" unsigned kh_irq0_get(void);                          /* zz10: pic.cpp */
extern "C" unsigned kh_imr_get(void);                           /* zz10: pic.cpp */
extern "C" unsigned kh_ic08_get(void);                          /* zz10: cpu.cpp */
extern "C" void kh_cli_get(unsigned *maxus, unsigned *openms);  /* zz10: cpu.cpp */
static void kh_sec_event(Bitu val);
extern "C" void kh_probe_set(int on) { kh_probe_on = on ? 1 : 0; kh_z13_gate = on ? 1 : 0;   /* zz13: */ if (on) { PIC_RemoveEvents(kh_sec_event); PIC_AddEvent(kh_sec_event, 1000.0, 0); } }  /* zz10: 1초 타이머 재무장 */
/* zz9 fix2: cpu.cpp 는 LOG 가 무동작이라 INTCNT 출력은 여기서 (KH_ZZDIAG 안, 동작 불변) */
extern "C" void kh_intcnt_emit(unsigned kind, unsigned ah, unsigned n) {
    if (kind == 0u) LOG(LOG_MISC,LOG_DEBUG)("INTCNT int08=%u other=%u", ah, n);
    else if (kind == 1u) LOG(LOG_MISC,LOG_DEBUG)("INTCNT int60 ah=%02x n=%u", ah, n);
    else LOG(LOG_MISC,LOG_DEBUG)("INTCNT int7f ah=%02x n=%u", ah, n);
}
extern "C" int kh_probe_port_ok(unsigned port) {
    if (port >= 0x188u && port <= 0x18eu) return 1;
    if (port >= 0xa460u && port <= 0xa46fu) return 1;
    if (port >= 0x088u && port <= 0x08eu) return 1;
    if (port >= 0x030u && port <= 0x037u) return 1;
    if (port >= 0x130u && port <= 0x137u) return 1;
    if ((port & 0xfff0u) == 0xe0d0u) return 1;
    if ((port & 0xfff0u) == 0x80d0u) return 1;
    if ((port & 0xfff0u) == 0x20d0u) return 1;
    if ((port & 0xfff0u) == 0x26d0u) return 1;
    if ((port & 0xfff0u) == 0x2ad0u) return 1;
    if ((port & 0xfff0u) == 0x2cd0u) return 1;
    if ((port & 0xfff0u) == 0x2ed0u) return 1;
    if (port == 0xf46u) return 1;
    if (port == 0x71u || port == 0x77u || port == 0x02u) return 1;   /* zz10: PIT ch0 모드/카운트 쓰기·PIC 마스터 마스크 쓰기 */
    if (port >= 0xf40u && port <= 0xf47u) return 1;   /* zz9: EVE PPZ8 기기식별·타이머 후보 */
    if (port == 0xa66eu) return 1;                    /* zz9: EVE PMDPPZ */
    if (port >= 0x148u && port <= 0x14fu) return 1;
    return 0;
}
static unsigned kh_pb_used[256] = {0};
static unsigned kh_pb_key[256] = {0};
static unsigned kh_pb_cnt[256] = {0};
static unsigned kh_pb_total = 0;
static unsigned kh_pb_dropped = 0;
static unsigned kh_pb_lastdump = 0;
static unsigned kh_pf_key[64], kh_pf_n = 0;   /* zz10: 포트(R/W)별 첫 접근 */
extern "C" void kh_probe_dump(void) {
    unsigned idx[20]; unsigned n = 0;
    for (unsigned s = 0; s < 256u; s++) {
        unsigned c; unsigned j; unsigned m;
        if (!kh_pb_used[s]) continue;
        c = kh_pb_cnt[s]; j = n;
        if (n < 20u) { idx[n++] = s; j = n - 1u; }
        else { m = 0; for (unsigned k = 1; k < 20u; k++) if (kh_pb_cnt[idx[k]] < kh_pb_cnt[idx[m]]) m = k; if (c <= kh_pb_cnt[idx[m]]) continue; idx[m] = s; j = m; }
        while (j > 0u && kh_pb_cnt[idx[j]] > kh_pb_cnt[idx[j - 1u]]) { unsigned t = idx[j]; idx[j] = idx[j - 1u]; idx[j - 1u] = t; j--; }
    }
    for (unsigned k = 0; k < n; k++) { unsigned key = kh_pb_key[idx[k]]; if (key & 0x1000000u) LOG(LOG_MISC,LOG_DEBUG)("PROBE sum port=%x val=-- n=%u rw=%c", (key >> 8) & 0xffffu, kh_pb_cnt[idx[k]], (key & 0x2000000u) ? 'W' : 'R'); else LOG(LOG_MISC,LOG_DEBUG)("PROBE sum port=%x val=%x n=%u rw=%c", (key >> 8) & 0xffffu, key & 0xffu, kh_pb_cnt[idx[k]], (key & 0x2000000u) ? 'W' : 'R'); }
    LOG(LOG_MISC,LOG_DEBUG)("PROBE summary total=%u dropped=%u", kh_pb_total, kh_pb_dropped);
}
extern "C" void kh_probe_log(unsigned rw, unsigned port, unsigned val) {
    unsigned noval = (val & 0x100u) ? 1u : 0u;
    unsigned key = (((port & 0xffffu) << 8) | (val & 0xffu)) | (noval ? 0x1000000u : 0u) | ((rw == (unsigned)'W') ? 0x2000000u : 0u); /* zz9: R/W 구분 */
    unsigned h = (key * 2654435761u) & 255u;
    unsigned s = 0; unsigned hit = 0;
    for (unsigned i = 0; i < 256u; i++) {
        unsigned q = (h + i) & 255u;
        if (!kh_pb_used[q]) { kh_pb_used[q] = 1u; kh_pb_key[q] = key; kh_pb_cnt[q] = 0u; s = q; hit = 1; break; }
        if (kh_pb_key[q] == key) { s = q; hit = 1; break; }
    }
    if (!hit) { kh_pb_dropped++; return; }
    kh_pb_cnt[s]++;
    { unsigned pk = (port & 0xffffu) | ((rw == (unsigned)'W') ? 0x10000u : 0u); unsigned f; for (f = 0; f < kh_pf_n; f++) if (kh_pf_key[f] == pk) break;
      if (f == kh_pf_n && kh_pf_n < 64u) { kh_pf_key[kh_pf_n++] = pk; LOG(LOG_MISC,LOG_DEBUG)("PROBE first port=%x rw=%c t=%u cs:ip=%04x:%04x", port & 0xffffu, (int)rw, (unsigned)PIC_Ticks, (unsigned)SegValue(cs), (unsigned)reg_eip); } }  /* zz10 */
    if (kh_pb_total < 2000u && kh_pb_cnt[s] <= 8u) {
        if (noval) LOG(LOG_MISC,LOG_DEBUG)("PROBE %c port=%x val=-- t=%u", (int)rw, port & 0xffffu, (unsigned)PIC_Ticks);
        else LOG(LOG_MISC,LOG_DEBUG)("PROBE %c port=%x val=%x cs:ip=%04x:%04x t=%u", (int)rw, port & 0xffffu, val & 0xffu, (unsigned)SegValue(cs), (unsigned)reg_eip, (unsigned)PIC_Ticks);
        kh_pb_total++;
    }
    if ((unsigned)PIC_Ticks - kh_pb_lastdump >= 10000u) { kh_pb_lastdump = (unsigned)PIC_Ticks; kh_probe_dump(); }
}
#endif
#ifdef KH_ZZDIAG /* zz10: 1초 타이머 진단 — I/O 호출과 무관하게 매 초 찍는다 */
/* zz11: 음원보드 타이머·IRQ 진단 */
extern "C" unsigned kh_imrs_get(void);
extern "C" unsigned kh_irqn_get(unsigned i);
extern "C" unsigned kh_icv_get(unsigned v);
extern "C" unsigned kh_ic60_get(unsigned ah);
static unsigned kh_fmr_n[4], kh_fmr_last[4], kh_fmr_t0[4], kh_fmr_seen[4], kh_fm27_seen[8];
static unsigned kh_fmev_n[2], kh_fmev_int[2], kh_fmev_first[2], kh_i60prev[256];
static unsigned kh_iv14_have = 0, kh_iv14_off = 0, kh_iv14_seg = 0, kh_sec11_n = 0;
extern "C" void kh_fm_note(unsigned reg, unsigned val) {
    unsigned i = reg - 0x24u;
    if (reg < 0x24u || reg > 0x27u) return;
    kh_fmr_n[i]++; kh_fmr_last[i] = val & 0xffu;
    if (!kh_fmr_seen[i]) { kh_fmr_seen[i] = 1u; kh_fmr_t0[i] = (unsigned)PIC_Ticks;
        LOG(LOG_MISC,LOG_DEBUG)("Z11 fmreg first reg=%02x val=%02x t=%u cs:ip=%04x:%04x", reg, val & 0xffu, (unsigned)PIC_Ticks, (unsigned)SegValue(cs), (unsigned)reg_eip); }
    if (reg == 0x27u) { unsigned v = val & 0xffu;
        if (!(kh_fm27_seen[v >> 5] & (1u << (v & 31u)))) { kh_fm27_seen[v >> 5] |= (1u << (v & 31u));
            LOG(LOG_MISC,LOG_DEBUG)("Z11 fmreg27 newval=%02x t=%u cs:ip=%04x:%04x", v, (unsigned)PIC_Ticks, (unsigned)SegValue(cs), (unsigned)reg_eip); } }
}
extern "C" void kh_fm_ev(unsigned n, unsigned intreq) {
    n &= 1u; kh_fmev_n[n]++; if (intreq) kh_fmev_int[n]++;
    if (!kh_fmev_first[n]) { kh_fmev_first[n] = 1u; LOG(LOG_MISC,LOG_DEBUG)("Z11 fmtimer %c first expiry t=%u intreq=%u", n ? 'B' : 'A', (unsigned)PIC_Ticks, intreq); }
}
static void kh_sec11(void) {
    unsigned off, seg, v, k = 0; char buf[200]; unsigned imrs = kh_imrs_get() & 0xffu;
    kh_sec11_n++;
    buf[0] = 0;
    for (v = 8; v < 0x18u; v++) { unsigned c = kh_icv_get(v); if (c && k < 150u) k += (unsigned)snprintf(buf + k, sizeof(buf) - k, " %02x=%u", v, c); }
    LOG(LOG_MISC,LOG_DEBUG)("Z11 sec=%u r24=%u/%02x r25=%u/%02x r26=%u/%02x r27=%u/%02x ta=%u/%u tb=%u/%u irq12=%u irq0=%u imrS=%02x s4=%u vec:%s",
        kh_sec11_n, kh_fmr_n[0], kh_fmr_last[0], kh_fmr_n[1], kh_fmr_last[1], kh_fmr_n[2], kh_fmr_last[2], kh_fmr_n[3], kh_fmr_last[3],
        kh_fmev_n[0], kh_fmev_int[0], kh_fmev_n[1], kh_fmev_int[1], kh_irqn_get(12), kh_irqn_get(0), imrs, (imrs >> 4) & 1u, buf);
    off = (unsigned)phys_readb(0x50) | ((unsigned)phys_readb(0x51) << 8);
    seg = (unsigned)phys_readb(0x52) | ((unsigned)phys_readb(0x53) << 8);
    if (!kh_iv14_have || off != kh_iv14_off || seg != kh_iv14_seg) {
        LOG(LOG_MISC,LOG_DEBUG)("Z11 IVT14 %s %04x:%04x -> %04x:%04x t=%u cs:ip=%04x:%04x", kh_iv14_have ? "changed" : "first", kh_iv14_seg, kh_iv14_off, seg, off, (unsigned)PIC_Ticks, (unsigned)SegValue(cs), (unsigned)reg_eip);
        kh_iv14_have = 1; kh_iv14_off = off; kh_iv14_seg = seg;
    }
    for (v = 0; v < 256u; v++) { unsigned c = kh_ic60_get(v); if (c != kh_i60prev[v]) { LOG(LOG_MISC,LOG_DEBUG)("Z11 int60 ah=%02x d=%u tot=%u", v, c - kh_i60prev[v], c); kh_i60prev[v] = c; } }
}
/* zz13: 메모리 덤프 + I/O 시간순 + 명령 주소열 (동작 불변) */
#include <string.h>
#include "mem.h"
static unsigned kh_z13_st = 0, kh_z13_det = 0, kh_z13_dt = 0, kh_z13_t0 = 0, kh_z13_seg = 0, kh_z13_n = 0, kh_z13_new = 0, kh_z13_ioseq = 0, kh_z13_d2 = 0;
static unsigned char kh_z13_seen[1u << 20];
static unsigned char kh_z13_d1[65536];
extern "C" void kh_ztr(unsigned c, unsigned ip) {
    unsigned char bb[6]; unsigned k, key, isnew;
    if (kh_z13_st == 0u) {
        if ((c == 0x1570u && ip == 0x57b7u) || (c == 0x0848u && ip == 0x3d4eu)) {
            kh_z13_st = 1u; kh_z13_seg = c; kh_z13_t0 = (unsigned)PIC_Ticks;
            LOG(LOG_MISC,LOG_DEBUG)("Z13 begin cs:ip=%04x:%04x t=%u", c, ip, kh_z13_t0);
        } else return;
    }
    if (kh_z13_st != 1u) return;
    if (!kh_z13_det && c == kh_z13_seg && ((c == 0x1570u && ip == 0x57f9u) || (c == 0x0848u && ip == 0x3d8du))) {
        kh_z13_det = 1u; kh_z13_dt = (unsigned)PIC_Ticks;
        LOG(LOG_MISC,LOG_DEBUG)("Z13 det cs:ip=%04x:%04x t=%u insn=%u", c, ip, kh_z13_dt, kh_z13_n);
    }
    kh_z13_n++;
    key = ((c << 4) + ip) & 0xfffffu; isnew = kh_z13_seen[key] ? 0u : 1u; kh_z13_seen[key] = 1;
    if (kh_z13_n <= 3000u || (isnew && kh_z13_new < 6000u)) {
        for (k = 0; k < 6u; k++) bb[k] = (unsigned char)mem_readb((PhysPt)((c << 4) + ((ip + k) & 0xffffu)));
        if (isnew) kh_z13_new++;
        LOG(LOG_MISC,LOG_DEBUG)("Z13 i %u%s %04x:%04x %02x%02x%02x%02x%02x%02x", kh_z13_n, isnew ? " N" : "", c, ip, bb[0], bb[1], bb[2], bb[3], bb[4], bb[5]);
    }
}
static void kh_z13_ioev(unsigned r, unsigned p, unsigned v, unsigned iolen, unsigned c, unsigned ip, unsigned t) {
    if (kh_z13_st != 1u) return;
    kh_z13_ioseq++;
    if (kh_z13_ioseq <= 3000u) LOG(LOG_MISC,LOG_DEBUG)("Z13 io #%u insn=%u %c port=%x sz=%u val=%x cs:ip=%04x:%04x t=%u", kh_z13_ioseq, kh_z13_n, r ? 'W' : 'R', p, iolen, v, c, ip, t);
}
static void kh_z13_dump(unsigned seg, int pass) {
    unsigned off, k, ch = 0; unsigned char row[16];
    for (off = 0; off < 0x10000u; off += 16u) {
        for (k = 0; k < 16u; k++) row[k] = (unsigned char)mem_readb((PhysPt)((seg << 4) + off + k));
        if (pass == 1) memcpy(kh_z13_d1 + off, row, 16);
        else if (!memcmp(kh_z13_d1 + off, row, 16)) continue;
        else ch++;
        LOG(LOG_MISC,LOG_DEBUG)("Z13 m%d %04x:%04x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x", pass, seg, off,
            row[0],row[1],row[2],row[3],row[4],row[5],row[6],row[7],row[8],row[9],row[10],row[11],row[12],row[13],row[14],row[15]);
    }
    LOG(LOG_MISC,LOG_DEBUG)("Z13 dump pass=%d seg=%04x changedrows=%u t=%u insn=%u", pass, seg, ch, (unsigned)PIC_Ticks, kh_z13_n);
}
static void kh_sec13(void) {
    unsigned t = (unsigned)PIC_Ticks;
    if (kh_z13_st == 0u) return;
    if (kh_z13_st == 1u) {
        if (!kh_z13_det && t >= kh_z13_t0 + 3000u) { kh_z13_det = 1u; kh_z13_dt = kh_z13_t0; LOG(LOG_MISC,LOG_DEBUG)("Z13 det-timeout t=%u", t); }
        if (kh_z13_det && t >= kh_z13_dt + 1000u) { kh_z13_dump(kh_z13_seg, 1); kh_z13_st = 2u; kh_z13_gate = 0; }
    }
    if (kh_z13_st == 2u && !kh_z13_d2 && t >= 10000u) { kh_z13_d2 = 1u; kh_z13_dump(kh_z13_seg, 2); }
}
/* zz12: 전 포트 IN/OUT 진단 (iohandler 진입점 후크, 동작 불변) */
#define KH_AP_MAX 2048
static unsigned kh_ap_cnt[2][65536], kh_ap_prev[2][65536], kh_ap_last[2][65536];
static unsigned char kh_ap_seen[2][65536], kh_ap_nchg[2][65536];
static unsigned kh_ap_list[KH_AP_MAX], kh_ap_n = 0, kh_ap_over = 0, kh_s12_n = 0;
static const unsigned kh_rd_port[8] = { 0x188u, 0x18au, 0x18cu, 0x18eu, 0xa460u, 0xa468u, 0x88u, 0x8au };
static unsigned kh_rd_n[8];
static unsigned kh_cs_seen[128], kh_cs_n = 0, kh_ap_lastcs = 0xffffffffu, kh_segent_n = 0;
extern "C" void kh_allp(unsigned rw, unsigned port, unsigned val, unsigned iolen) {
    unsigned r = (rw == (unsigned)'W') ? 1u : 0u, p = port & 0xffffu, k;
    unsigned mask = (iolen == 1u) ? 0xffu : ((iolen == 2u) ? 0xffffu : 0xffffffffu);
    unsigned v = val & mask, c = (unsigned)SegValue(cs), ip = (unsigned)reg_eip, t = (unsigned)PIC_Ticks;
    int rc = r ? 'W' : 'R';
    kh_z13_ioev(r, p, v, iolen, c, ip, t);   /* zz13: */
    if (!kh_ap_seen[r][p]) {
        kh_ap_seen[r][p] = 1;
        if (kh_ap_n < KH_AP_MAX) kh_ap_list[kh_ap_n++] = (r << 16) | p; else kh_ap_over++;
        LOG(LOG_MISC,LOG_DEBUG)("Z12 first port=%x rw=%c sz=%u val=%x t=%u cs:ip=%04x:%04x", p, rc, iolen, v, t, c, ip);
    } else if (v != kh_ap_last[r][p]) {
        if (kh_ap_nchg[r][p] < 8u) LOG(LOG_MISC,LOG_DEBUG)("Z12 chg port=%x rw=%c %x->%x n=%u t=%u cs:ip=%04x:%04x", p, rc, kh_ap_last[r][p], v, (unsigned)kh_ap_nchg[r][p] + 1u, t, c, ip);
        if (kh_ap_nchg[r][p] < 255u) kh_ap_nchg[r][p]++;
    }
    kh_ap_cnt[r][p]++; kh_ap_last[r][p] = v;
    if (!r) {
        for (k = 0; k < 8u; k++) if (p == kh_rd_port[k]) {
            if (kh_rd_n[k] < 64u) { kh_rd_n[k]++; LOG(LOG_MISC,LOG_DEBUG)("Z12 rd port=%x #%u sz=%u val=%x t=%u cs:ip=%04x:%04x", p, kh_rd_n[k], iolen, v, t, c, ip); }
            break;
        }
    }
    if (c != kh_ap_lastcs) {
        kh_ap_lastcs = c;
        if ((c == 0x1570u || c == 0x0848u) && kh_segent_n < 64u) { kh_segent_n++; LOG(LOG_MISC,LOG_DEBUG)("Z12 segenter cs:ip=%04x:%04x port=%x rw=%c t=%u", c, ip, p, rc, t); }
    }
    if (c == 0x1570u || c == 0x0848u) {
        unsigned key = (c << 16) | (ip & 0xffffu), q;
        for (q = 0; q < kh_cs_n; q++) if (kh_cs_seen[q] == key) break;
        if (q == kh_cs_n && kh_cs_n < 128u) { kh_cs_seen[kh_cs_n++] = key; LOG(LOG_MISC,LOG_DEBUG)("Z12 segio cs:ip=%04x:%04x port=%x rw=%c sz=%u val=%x t=%u", c, ip, p, rc, iolen, v, t); }
    }
}
static void kh_sec12(void) {
    unsigned i, shown = 0, more = 0;
    kh_s12_n++;
    for (i = 0; i < kh_ap_n; i++) {
        unsigned key = kh_ap_list[i], r = key >> 16, p = key & 0xffffu, c = kh_ap_cnt[r][p], d = c - kh_ap_prev[r][p];
        if (!d) continue;
        kh_ap_prev[r][p] = c;
        if (shown < 160u) { shown++; LOG(LOG_MISC,LOG_DEBUG)("Z12 sec=%u p=%x %c d=%u tot=%u last=%x chg=%u", kh_s12_n, p, r ? 'W' : 'R', d, c, kh_ap_last[r][p], (unsigned)kh_ap_nchg[r][p]); }
        else more++;
    }
    if (more) LOG(LOG_MISC,LOG_DEBUG)("Z12 sec=%u more=%u list=%u over=%u", kh_s12_n, more, kh_ap_n, kh_ap_over);
}
static unsigned kh_sec_n = 0, kh_sec_prev[256], kh_iv_have = 0, kh_iv_off = 0, kh_iv_seg = 0;
static void kh_sec_event(Bitu) {
    unsigned mode = 0, cntr = 0, cmax = 0, copen = 0, off, seg;
    kh_sec_n++;
    kh_pit0_get(&mode, &cntr); kh_cli_get(&cmax, &copen);
    LOG(LOG_MISC,LOG_DEBUG)("Z10 sec=%u t=%u if=%u pit0_mode=%u pit0_cntr=%u imr=%02x irq0=%u int08=%u cli_max_us=%u cli_open_ms=%u",
        kh_sec_n, (unsigned)PIC_Ticks, GETFLAG(IF) ? 1u : 0u, mode, cntr, kh_imr_get() & 0xffu, kh_irq0_get(), kh_ic08_get(), cmax, copen);
    off = (unsigned)phys_readb(0x20) | ((unsigned)phys_readb(0x21) << 8);
    seg = (unsigned)phys_readb(0x22) | ((unsigned)phys_readb(0x23) << 8);
    if (!kh_iv_have || off != kh_iv_off || seg != kh_iv_seg) {
        LOG(LOG_MISC,LOG_DEBUG)("Z10 IVT08 %s %04x:%04x -> %04x:%04x t=%u cs:ip=%04x:%04x", kh_iv_have ? "changed" : "first", kh_iv_seg, kh_iv_off, seg, off, (unsigned)PIC_Ticks, (unsigned)SegValue(cs), (unsigned)reg_eip);
        kh_iv_have = 1; kh_iv_off = off; kh_iv_seg = seg;
    }
    for (unsigned s = 0; s < 256u; s++) {
        if (!kh_pb_used[s] || kh_pb_cnt[s] == kh_sec_prev[s]) continue;
        { unsigned key = kh_pb_key[s]; kh_sec_prev[s] = kh_pb_cnt[s];
          if (key & 0x1000000u) LOG(LOG_MISC,LOG_DEBUG)("PROBE sec port=%x val=-- n=%u rw=%c", (key >> 8) & 0xffffu, kh_pb_cnt[s], (key & 0x2000000u) ? 'W' : 'R');
          else LOG(LOG_MISC,LOG_DEBUG)("PROBE sec port=%x val=%x n=%u rw=%c", (key >> 8) & 0xffffu, key & 0xffu, kh_pb_cnt[s], (key & 0x2000000u) ? 'W' : 'R'); }
    }
    kh_sec11();   /* zz11: */
    kh_sec12();   /* zz12: */
    kh_sec13();   /* zz13: */
    if (kh_probe_on) PIC_AddEvent(kh_sec_event, 1000.0, 0);
}
#endif
static IO_callout_vector IO_callouts[IO_callouts_max];

#if C_DEBUG
void DEBUG_EnableDebugger(void);
#endif

static Bitu IO_ReadBlocked(Bitu /*port*/,Bitu /*iolen*/) {
	return ~0ul;
}

static void IO_WriteBlocked(Bitu /*port*/,Bitu /*val*/,Bitu /*iolen*/) {
#if C_DEBUG && 0
    DEBUG_EnableDebugger();
#endif
}

static Bitu IO_ReadDefault(Bitu port,Bitu iolen) {
	switch (iolen) {
	case 1:
		LOG(LOG_IO,LOG_WARN)("Read from port %04X",(int)port);
		io_readhandlers[0][port]=IO_ReadBlocked;
		return 0xff;
	case 2:
		return
			(io_readhandlers[0][port+0](port+0,1) << 0) |
			(io_readhandlers[0][port+1](port+1,1) << 8);
	case 4:
		return
			(io_readhandlers[1][port+0](port+0,2) << 0) |
			(io_readhandlers[1][port+2](port+2,2) << 16);
	}
	return ~0ul;
}

void IO_WriteDefault(Bitu port,Bitu val,Bitu iolen) {
	switch (iolen) {
	case 1:
		LOG(LOG_IO,LOG_WARN)("Writing %02X to port %04X",(int)val,(int)port);
		io_writehandlers[0][port]=IO_WriteBlocked;
		break;
	case 2:
		io_writehandlers[0][port+0](port+0,(val >> 0) & 0xff,1);
		io_writehandlers[0][port+1](port+1,(val >> 8) & 0xff,1);
		break;
	case 4:
		io_writehandlers[1][port+0](port+0,(val >> 0 ) & 0xffff,2);
		io_writehandlers[1][port+2](port+2,(val >> 16) & 0xffff,2);
		break;
	}
}

template <enum IO_Type_t iotype> static unsigned int IO_Gen_Callout_Read(Bitu &ret,IO_ReadHandler* &f,Bitu port,Bitu iolen) {
    int actual = iotype - IO_TYPE_MIN;
    IO_callout_vector &vec = IO_callouts[actual];
    unsigned int match = 0;
    IO_ReadHandler *t_f;
    size_t scan = 0;

    while (scan < vec.size()) {
        IO_CalloutObject &obj = vec[scan++];
        if (!obj.isInstalled()) continue;
        if (obj.m_r_handler == NULL) continue;
        if (!obj.MatchPort((uint16_t)port)) continue;

        t_f = obj.m_r_handler(obj,port,iolen);
        if (t_f != NULL) {
            if (match != 0) {
                if (iotype == IO_TYPE_ISA)
                    ret &= t_f(port,iolen); /* ISA pullup resisters vs ISA devices pulling data lines down (two conflicting devices) */
            }
            else {
                ret = (/*assign and call*/f=t_f)(port,iolen);
            }

            match++;
            if (iotype == IO_TYPE_PCI) /* PCI bus only one device can respond, no conflicts */
                break;
        }
    }

    return match;
}

template <enum IO_Type_t iotype> static unsigned int IO_Gen_Callout_Write(IO_WriteHandler* &f,Bitu port,Bitu val,Bitu iolen) {
    int actual = iotype - IO_TYPE_MIN;
    IO_callout_vector &vec = IO_callouts[actual];
    unsigned int match = 0;
    IO_WriteHandler *t_f;
    size_t scan = 0;

    while (scan < vec.size()) {
        IO_CalloutObject &obj = vec[scan++];
        if (!obj.isInstalled()) continue;
        if (obj.m_w_handler == NULL) continue;
        if (!obj.MatchPort((uint16_t)port)) continue;

        t_f = obj.m_w_handler(obj,port,iolen);
        if (t_f != NULL) {
            t_f(port,val,iolen);
            if (match == 0) f = t_f;
            match++;
        }
    }

    return match;
}

static unsigned int IO_Motherboard_Callout_Read(Bitu &ret,IO_ReadHandler* &f,Bitu port,Bitu iolen) {
    return IO_Gen_Callout_Read<IO_TYPE_MB>(ret,f,port,iolen);
}

static unsigned int IO_PCI_Callout_Read(Bitu &ret,IO_ReadHandler* &f,Bitu port,Bitu iolen) {
    return IO_Gen_Callout_Read<IO_TYPE_PCI>(ret,f,port,iolen);
}

static unsigned int IO_ISA_Callout_Read(Bitu &ret,IO_ReadHandler* &f,Bitu port,Bitu iolen) {
    return IO_Gen_Callout_Read<IO_TYPE_ISA>(ret,f,port,iolen);
}

static unsigned int IO_Motherboard_Callout_Write(IO_WriteHandler* &f,Bitu port,Bitu val,Bitu iolen) {
    return IO_Gen_Callout_Write<IO_TYPE_MB>(f,port,val,iolen);
}

static unsigned int IO_PCI_Callout_Write(IO_WriteHandler* &f,Bitu port,Bitu val,Bitu iolen) {
    return IO_Gen_Callout_Write<IO_TYPE_PCI>(f,port,val,iolen);
}

static unsigned int IO_ISA_Callout_Write(IO_WriteHandler* &f,Bitu port,Bitu val,Bitu iolen) {
    return IO_Gen_Callout_Write<IO_TYPE_ISA>(f,port,val,iolen);
}

static Bitu IO_ReadSlowPath(Bitu port,Bitu iolen) {
    IO_ReadHandler *f = iolen > 1 ? IO_ReadDefault : IO_ReadBlocked;
    unsigned int match = 0;
    unsigned int porti;
    Bitu ret = ~0ul;

    /* check motherboard devices */
    match = IO_Motherboard_Callout_Read(/*&*/ret,/*&*/f,port,iolen);

    if (match == 0) {
        /* first PCI bus device, then ISA.
         *
         * Note that calling out ISA devices that conflict with PCI
         * is based on experience with an old Pentium system of mine in the late 1990s
         * when I had a Sound Blaster Live PCI! and a Sound Blaster clone both listening
         * to ports 220h-22Fh in Windows 98, in which both cards responded to a DOS
         * game in the DOS box even though read-wise only the Live PCI!'s data was returned.
         * Both cards responded to I/O writes.
         *
         * Based on that experience, my guess is that to keep ISA from going too slow Intel
         * designed the PIIX PCI/ISA bridge to listen for I/O and start an ISA I/O cycle
         * even while another PCI device is preparing to respond to it. Then if nobody takes
         * it, the PCI/ISA bridge completes the ISA bus cycle and takes up the PCI bus
         * transaction. If another PCI device took the I/O write, then the cycle completes
         * quietly and the result is discarded.
         *
         * That's what I think happened, anyway.
         *
         * I wish I had tools to watch I/O transactions on the ISA bus to verify this. --J.C. */
        if (pcibus_enable) {
            /* PCI and PCI/ISA bridge emulation */
            match = IO_PCI_Callout_Read(/*&*/ret,/*&*/f,port,iolen);

            if (match == 0) {
                /* PCI didn't take it, ask ISA bus */
                match = IO_ISA_Callout_Read(/*&*/ret,/*&*/f,port,iolen);
            }
            else {
                Bitu dummy;

                /* PCI did match. Based on behavior noted above, probe ISA bus anyway and discard data. */
                match += IO_ISA_Callout_Read(/*&*/dummy,/*&*/f,port,iolen);
            }
        }
        else {
            /* Pure ISA emulation */
            match = IO_ISA_Callout_Read(/*&*/ret,/*&*/f,port,iolen);
        }
    }

    /* if nothing matched, assign default handler to IO handler slot.
     * if one device responded, assign its handler to the IO handler slot.
     * if more than one responded, then do not update the IO handler slot. */
    assert(iolen >= 1 && iolen <= 4);
    porti = (iolen >= 4) ? 2 : (unsigned int)(iolen - 1); /* 1 2 x 4 -> 0 1 1 2 */
    LOG(LOG_MISC,LOG_DEBUG)("IO read slow path port=%x iolen=%u: device matches=%u",(unsigned int)port,(unsigned int)iolen,(unsigned int)match);
    if (match == 0) ret = f(port,iolen); /* if nobody responded, then call the default */
    if (match <= 1) io_readhandlers[porti][port] = f;
#ifdef KH_ZZDIAG /* M18 PROBE 읽기: ret 확정 뒤 기록 + slow path 재무장 (빈도 확보, 응답 불변) */
    if (kh_probe_active() && iolen == 1 && kh_probe_port_ok((unsigned)port)) kh_probe_log((unsigned)'R', (unsigned)port, (unsigned)(ret & 0xffu));
    if (kh_probe_active() && iolen == 1 && kh_probe_port_ok((unsigned)port)) io_readhandlers[porti][port] = IO_ReadSlowPath;
#endif

	return ret;
}

void IO_WriteSlowPath(Bitu port,Bitu val,Bitu iolen) {
    IO_WriteHandler *f = iolen > 1 ? IO_WriteDefault : IO_WriteBlocked;
    unsigned int match = 0;
    unsigned int porti;

    /* check motherboard devices */
    match = IO_Motherboard_Callout_Write(/*&*/f,port,val,iolen);

    if (match == 0) {
        /* first PCI bus device, then ISA.
         *
         * Note that calling out ISA devices that conflict with PCI
         * is based on experience with an old Pentium system of mine in the late 1990s
         * when I had a Sound Blaster Live PCI! and a Sound Blaster clone both listening
         * to ports 220h-22Fh in Windows 98, in which both cards responded to a DOS
         * game in the DOS box even though read-wise only the Live PCI!'s data was returned.
         * Both cards responded to I/O writes.
         *
         * Based on that experience, my guess is that to keep ISA from going too slow Intel
         * designed the PIIX PCI/ISA bridge to listen for I/O and start an ISA I/O cycle
         * even while another PCI device is preparing to respond to it. Then if nobody takes
         * it, the PCI/ISA bridge completes the ISA bus cycle and takes up the PCI bus
         * transaction. If another PCI device took the I/O write, then the cycle completes
         * quietly and the result is discarded.
         *
         * That's what I think happened, anyway.
         *
         * I wish I had tools to watch I/O transactions on the ISA bus to verify this. --J.C. */
        if (pcibus_enable) {
            /* PCI and PCI/ISA bridge emulation */
            match = IO_PCI_Callout_Write(/*&*/f,port,val,iolen);

            if (match == 0) {
                /* PCI didn't take it, ask ISA bus */
                match = IO_ISA_Callout_Write(/*&*/f,port,val,iolen);
            }
            else {
                /* PCI did match. Based on behavior noted above, probe ISA bus anyway and discard data. */
                match += IO_ISA_Callout_Write(/*&*/f,port,val,iolen);
            }
        }
        else {
            /* Pure ISA emulation */
            match = IO_ISA_Callout_Write(/*&*/f,port,val,iolen);
        }
    }

    /* if nothing matched, assign default handler to IO handler slot.
     * if one device responded, assign its handler to the IO handler slot.
     * if more than one responded, then do not update the IO handler slot. */
    assert(iolen >= 1 && iolen <= 4);
    porti = (iolen >= 4) ? 2 : (unsigned int)(iolen - 1); /* 1 2 x 4 -> 0 1 1 2 */
    LOG(LOG_MISC,LOG_DEBUG)("IO write slow path port=%x data=%x iolen=%u: device matches=%u",(unsigned int)port,(unsigned int)val,(unsigned int)iolen,(unsigned int)match);
    if (match == 0) f(port,val,iolen); /* if nobody responded, then call the default */
    if (match <= 1) io_writehandlers[porti][port] = f;
#ifdef KH_ZZDIAG /* M18 PROBE 쓰기: slow path 재무장 (빈도 확보, 응답 불변) */
    if (kh_probe_active() && iolen == 1 && kh_probe_port_ok((unsigned)port)) kh_probe_log((unsigned)'W', (unsigned)port, (unsigned)(val & 0xffu));
    if (kh_probe_active() && iolen == 1 && kh_probe_port_ok((unsigned)port)) io_writehandlers[porti][port] = IO_WriteSlowPath;
#endif

#if C_DEBUG && 0
    if (match == 0) DEBUG_EnableDebugger();
#endif
}

void IO_RegisterReadHandler(Bitu port,IO_ReadHandler * handler,Bitu mask,Bitu range) {
    assert((port+range) <= IO_MAX);
	while (range--) {
		if (mask&IO_MB) io_readhandlers[0][port]=handler;
		if (mask&IO_MW) io_readhandlers[1][port]=handler;
		if (mask&IO_MD) io_readhandlers[2][port]=handler;
		port++;
	}
}

void IO_RegisterWriteHandler(Bitu port,IO_WriteHandler * handler,Bitu mask,Bitu range) {
    assert((port+range) <= IO_MAX);
	while (range--) {
		if (mask&IO_MB) io_writehandlers[0][port]=handler;
		if (mask&IO_MW) io_writehandlers[1][port]=handler;
		if (mask&IO_MD) io_writehandlers[2][port]=handler;
		port++;
	}
}

void IO_FreeReadHandler(Bitu port,Bitu mask,Bitu range) {
    assert((port+range) <= IO_MAX);
	while (range--) {
		if (mask&IO_MB) io_readhandlers[0][port]=IO_ReadSlowPath;
		if (mask&IO_MW) io_readhandlers[1][port]=IO_ReadSlowPath;
		if (mask&IO_MD) io_readhandlers[2][port]=IO_ReadSlowPath;
		port++;
	}
}

void IO_FreeWriteHandler(Bitu port,Bitu mask,Bitu range) {
    assert((port+range) <= IO_MAX);
	while (range--) {
		if (mask&IO_MB) io_writehandlers[0][port]=IO_WriteSlowPath;
		if (mask&IO_MW) io_writehandlers[1][port]=IO_WriteSlowPath;
		if (mask&IO_MD) io_writehandlers[2][port]=IO_WriteSlowPath;
		port++;
	}
}

void IO_InvalidateCachedHandler(Bitu port,Bitu range) {
    assert((port+range) <= IO_MAX);
    for (Bitu mb=0;mb <= 2;mb++) {
        Bitu p = port;
        Bitu r = range;
        while (r--) {
            io_writehandlers[mb][p]=IO_WriteSlowPath;
            io_readhandlers[mb][p]=IO_ReadSlowPath;
            p++;
        }
    }
}

void IO_ReadHandleObject::Install(Bitu port,IO_ReadHandler * handler,Bitu mask,Bitu range) {
	if(!installed) {
		installed=true;
		m_port=port;
		m_mask=mask;
		m_range=range;
		IO_RegisterReadHandler(port,handler,mask,range);
	} else E_Exit("IO_readHandler already installed port %x",(int)port);
}

void IO_ReadHandleObject::Uninstall(){
	if(!installed) return;
	IO_FreeReadHandler(m_port,m_mask,m_range);
	installed=false;
}

IO_ReadHandleObject::~IO_ReadHandleObject(){
	Uninstall();
}

void IO_WriteHandleObject::Install(Bitu port,IO_WriteHandler * handler,Bitu mask,Bitu range) {
	if(!installed) {
		installed=true;
		m_port=port;
		m_mask=mask;
		m_range=range;
		IO_RegisterWriteHandler(port,handler,mask,range);
	} else E_Exit("IO_writeHandler already installed port %x",(int)port);
}

void IO_WriteHandleObject::Uninstall() {
	if(!installed) return;
	IO_FreeWriteHandler(m_port,m_mask,m_range);
	installed=false;
}

IO_WriteHandleObject::~IO_WriteHandleObject(){
	Uninstall();
	//LOG_MSG("FreeWritehandler called with port %X",m_port);
}


/* Some code to make io operations take some virtual time. Helps certain
 * games with their timing of certain operations
 */

/* how much delay to add to I/O in nanoseconds */
int io_delay_ns[3] = {-1,-1,-1};

/* nonzero if we're in a callback */
extern unsigned int last_callback;

inline void IO_USEC_read_delay(const unsigned int szidx) {
	if (io_delay_ns[szidx] > 0 && last_callback == 0/*NOT running within a callback function*/) {
		Bits delaycyc = (CPU_CycleMax * io_delay_ns[szidx]) / 1000000;
		CPU_Cycles -= delaycyc;
		CPU_IODelayRemoved += delaycyc;
	}
}

inline void IO_USEC_write_delay(const unsigned int szidx) {
	if (io_delay_ns[szidx] > 0 && last_callback == 0/*NOT running within a callback function*/) {
		Bits delaycyc = (CPU_CycleMax * io_delay_ns[szidx] * 3) / (1000000 * 4);
		CPU_Cycles -= delaycyc;
		CPU_IODelayRemoved += delaycyc;
	}
}

#ifdef ENABLE_PORTLOG
static uint8_t crtc_index = 0;
const char* const len_type[] = {" 8","16","32"};
void log_io(Bitu width, bool write, Bitu port, Bitu val) {
	switch(width) {
	case 0:
		val&=0xff;
		break;
	case 1:
		val&=0xffff;
		break;
	}
	if (write) {
		// skip the video cursor position spam
		if (port==0x3d4) {
			if (width==0) crtc_index = (uint8_t)val;
			else if(width==1) crtc_index = (uint8_t)(val>>8);
		}
		if (crtc_index==0xe || crtc_index==0xf) {
			if((width==0 && (port==0x3d4 || port==0x3d5))||(width==1 && port==0x3d4))
				return;
		}

		switch(port) {
		//case 0x020: // interrupt command
		//case 0x040: // timer 0
		//case 0x042: // timer 2
		//case 0x043: // timer control
		//case 0x061: // speaker control
		case 0x3c8: // VGA palette
		case 0x3c9: // VGA palette
		// case 0x3d4: // VGA crtc
		// case 0x3d5: // VGA crtc
		// case 0x3c4: // VGA seq
		// case 0x3c5: // VGA seq
			break;
		default:
			LOG_MSG("iow%s % 4x % 4x, cs:ip %04x:%04x", len_type[width],
				(int)port, (int)val, (int)SegValue(cs), (int)reg_eip);
			break;
		}
	} else {
		switch(port) {
		//case 0x021: // interrupt status
		//case 0x040: // timer 0
		//case 0x042: // timer 2
		//case 0x061: // speaker control
		case 0x201: // joystick status
		case 0x3c9: // VGA palette
		// case 0x3d4: // VGA crtc index
		// case 0x3d5: // VGA crtc
		case 0x3da: // display status - a real spammer
			// don't log for the above cases
			break;
		default:
			LOG_MSG("ior%s % 4x % 4x,\t\tcs:ip %04x:%04x", len_type[width],
				(int)port, (int)val, (int)SegValue(cs), (int)reg_eip);
			break;
		}
	}
}
#else
#define log_io(W, X, Y, Z)
#endif


void IO_WriteB(Bitu port,uint8_t val) {
	log_io(0, true, port, val);
	if (GCC_UNLIKELY(GETFLAG(VM) && (CPU_IO_Exception(port,1)))) {
		CPU_ForceV86FakeIO_Out(port,val,1);
	}
	else {
		IO_USEC_write_delay(0);
		io_writehandlers[0][port](port,val,1);
#ifdef KH_ZZDIAG
		if (kh_probe_active()) kh_allp((unsigned)'W', (unsigned)port, (unsigned)val, 1);   /* zz12: */
#endif
	}
}

void IO_WriteW(Bitu port,uint16_t val) {
	log_io(1, true, port, val);
	if (GCC_UNLIKELY(GETFLAG(VM) && (CPU_IO_Exception(port,2)))) {
		CPU_ForceV86FakeIO_Out(port,val,2);
	}
	else {
		IO_USEC_write_delay(1);
		io_writehandlers[1][port](port,val,2);
#ifdef KH_ZZDIAG
		if (kh_probe_active()) kh_allp((unsigned)'W', (unsigned)port, (unsigned)val, 2);   /* zz12: */
#endif
	}
}

void IO_WriteD(Bitu port,uint32_t val) {
	log_io(2, true, port, val);
	if (GCC_UNLIKELY(GETFLAG(VM) && (CPU_IO_Exception(port,4)))) {
		CPU_ForceV86FakeIO_Out(port,val,4);
	}
	else {
		IO_USEC_write_delay(2);
		io_writehandlers[2][port](port,val,4);
#ifdef KH_ZZDIAG
		if (kh_probe_active()) kh_allp((unsigned)'W', (unsigned)port, (unsigned)val, 4);   /* zz12: */
#endif
	}
}

/* KH-K119: port-read census + clock-port timestamps (log only, no behavior change).
   Enabled by KH_P86LOG=1 (same gate+clock PIC_Ticks as HOST P86). Off by default. */
#include <stdlib.h>
static int kh119_io_on = -1;
static int kh119_io_gate(void) {
	const char *e;
	if (kh119_io_on >= 0) return kh119_io_on;
	e = getenv("KH_P86LOG");
	kh119_io_on = (e && e[0] == '1') ? 1 : 0;
	return kh119_io_on;
}
static unsigned kh119_cnt[65536] = {0};
static unsigned char kh119_first_n[65536] = {0};
static unsigned kh119_ts_n[8] = {0,0,0,0,0,0,0,0};
static unsigned kh119_sec_last = 0;
static int kh119_cand_slot(unsigned port) {
	switch (port) {
	case 0x60: return 0; case 0x62: return 1;
	case 0x71: return 2; case 0x73: return 3;
	case 0x75: return 4; case 0x77: return 5;
	case 0x42: return 6; case 0x43: return 7;
	default: return -1;
	}
}
static void kh119_sec_dump(unsigned t) {
	unsigned top_p[8] = {0,0,0,0,0,0,0,0}, top_c[8] = {0,0,0,0,0,0,0,0};
	unsigned p, c, j;
	for (p = 0; p < 65536u; p++) {
		c = kh119_cnt[p]; if (!c) continue;
		for (j = 0; j < 8u; j++) if (c > top_c[j]) break;
		if (j >= 8u) continue;
		for (unsigned k = 8u - 1u; k > j; k--) { top_c[k] = top_c[k-1]; top_p[k] = top_p[k-1]; }
		top_c[j] = c; top_p[j] = p;
	}
	LOG(LOG_MISC,LOG_DEBUG)("HOST IOSEC t=%u c60=%u c62=%u c71=%u c73=%u c75=%u c77=%u c42=%u c43=%u top=%x:%u,%x:%u,%x:%u,%x:%u,%x:%u,%x:%u,%x:%u,%x:%u",
		t, kh119_cnt[0x60], kh119_cnt[0x62], kh119_cnt[0x71], kh119_cnt[0x73],
		kh119_cnt[0x75], kh119_cnt[0x77], kh119_cnt[0x42], kh119_cnt[0x43],
		top_p[0], top_c[0], top_p[1], top_c[1], top_p[2], top_c[2], top_p[3], top_c[3],
		top_p[4], top_c[4], top_p[5], top_c[5], top_p[6], top_c[6], top_p[7], top_c[7]);
}
static void kh119_note(unsigned port, unsigned val, unsigned iolen) {
	unsigned t; int s;
	if (!kh119_io_gate()) return;
	if (port >= 65536u) return;
	kh119_cnt[port]++;
	t = (unsigned)PIC_Ticks;
	s = kh119_cand_slot(port);
	if (s >= 0) {
		if (kh119_ts_n[s] < 5000u) {
			kh119_ts_n[s]++;
			LOG(LOG_MISC,LOG_DEBUG)("HOST IO t=%u port=%x val=%x sz=%u", t, port & 0xffffu, val & 0xffffu, iolen);
		} else if ((kh119_cnt[port] % 1000u) == 0u) {
			LOG(LOG_MISC,LOG_DEBUG)("HOST IOs t=%u port=%x val=%x sz=%u n=%u", t, port & 0xffffu, val & 0xffffu, iolen, kh119_cnt[port]);
		}
	} else if (kh119_first_n[port] < 8u) {
		kh119_first_n[port]++;
		LOG(LOG_MISC,LOG_DEBUG)("HOST IOf t=%u port=%x val=%x sz=%u", t, port & 0xffffu, val & 0xffffu, iolen);
	}
	if (t - kh119_sec_last >= 1000u) { kh119_sec_last = t; kh119_sec_dump(t); }
}

uint8_t IO_ReadB(Bitu port) {
	uint8_t retval;
	if (GCC_UNLIKELY(GETFLAG(VM) && (CPU_IO_Exception(port,1)))) {
		return (uint8_t)CPU_ForceV86FakeIO_In(port,1);
	}
	else {
		IO_USEC_read_delay(0);
		retval = (uint8_t)io_readhandlers[0][port](port,1);
#ifdef KH_ZZDIAG
		if (kh_probe_active()) kh_allp((unsigned)'R', (unsigned)port, (unsigned)retval, 1);   /* zz12: */
#endif
		kh119_note((unsigned)port, (unsigned)retval, 1u);
	}
	log_io(0, false, port, retval);
	return retval;
}

uint16_t IO_ReadW(Bitu port) {
	uint16_t retval;
	if (GCC_UNLIKELY(GETFLAG(VM) && (CPU_IO_Exception(port,2)))) {
		return (uint16_t)CPU_ForceV86FakeIO_In(port,2);
	}
	else {
		IO_USEC_read_delay(1);
		retval = (uint16_t)io_readhandlers[1][port](port,2);
#ifdef KH_ZZDIAG
		if (kh_probe_active()) kh_allp((unsigned)'R', (unsigned)port, (unsigned)retval, 2);   /* zz12: */
#endif
		kh119_note((unsigned)port, (unsigned)retval, 2u);
	}
	log_io(1, false, port, retval);
	return retval;
}

uint32_t IO_ReadD(Bitu port) {
	uint32_t retval;
	if (GCC_UNLIKELY(GETFLAG(VM) && (CPU_IO_Exception(port,4)))) {
		return (uint32_t)CPU_ForceV86FakeIO_In(port,4);
	}
	else {
		IO_USEC_read_delay(2);
		retval = (uint32_t)io_readhandlers[2][port](port,4);
#ifdef KH_ZZDIAG
		if (kh_probe_active()) kh_allp((unsigned)'R', (unsigned)port, (unsigned)retval, 4);   /* zz12: */
#endif
		kh119_note((unsigned)port, (unsigned)retval, 4u);
	}
	log_io(2, false, port, retval);
	return retval;
}

void IO_Reset(Section * /*sec*/) { // Reset or power on
	Section_prop * section=static_cast<Section_prop *>(control->GetSection("dosbox"));

	io_delay_ns[0] = section->Get_int("iodelay");
	if (io_delay_ns[0] < 0) { // 8-bit transfers are said to have a transfer cycle with 4 wait states
		// TODO: How can we emulate Intel 440FX chipsets that allow 8-bit PIO with 1 wait state, or zero wait state devices?
		double t = (1000000000.0 * clockdom_ISA_BCLK.freq_div * 8.5) / clockdom_ISA_BCLK.freq;
		io_delay_ns[0] = (int)floor(t);
	}

	io_delay_ns[1] = section->Get_int("iodelay16");
	if (io_delay_ns[1] < 0) { // 16-bit transfers are said to have a transfer cycle with 1 wait state
		// TODO: How can we emulate ISA devices that support zero wait states?
		double t = (1000000000.0 * clockdom_ISA_BCLK.freq_div * 5.5) / clockdom_ISA_BCLK.freq;
		io_delay_ns[1] = (int)floor(t);
	}

	io_delay_ns[2] = section->Get_int("iodelay32");
	if (io_delay_ns[2] < 0) { // assume ISA bus details that turn 32-bit PIO into two 16-bit I/O transfers
		// TODO: If the device is a PCI device, then 32-bit PIO should take the same amount of time as 8/16-bit PIO
		double t = (1000000000.0 * clockdom_ISA_BCLK.freq_div * (5.5 + 5.5)) / clockdom_ISA_BCLK.freq;
		io_delay_ns[2] = (int)floor(t);
	}

	LOG(LOG_IO,LOG_DEBUG)("I/O 8-bit delay %uns",io_delay_ns[0]);
	LOG(LOG_IO,LOG_DEBUG)("I/O 16-bit delay %uns",io_delay_ns[1]);
	LOG(LOG_IO,LOG_DEBUG)("I/O 32-bit delay %uns",io_delay_ns[2]);
}

void IO_Init() {
	LOG(LOG_MISC,LOG_DEBUG)("Initializing I/O port handler system");

	/* init the ports, rather than risk I/O jumping to random code */
	IO_FreeReadHandler(0,IO_MA,IO_MAX);
	IO_FreeWriteHandler(0,IO_MA,IO_MAX);

	/* please call our reset function on power-on and reset */
	AddVMEventFunction(VM_EVENT_RESET,AddVMEventFunctionFuncPair(IO_Reset));

    /* prepare callouts */
    IO_InitCallouts();
}

void IO_CalloutObject::InvalidateCachedHandlers(void) {
    Bitu p;

    /* NTS: Worst case scenario might be a 10-bit ISA device with 16 I/O ports,
     *      which would then require resetting 1024 entries of the array.
     *
     *      A 10-bit decode ignores the upper 6 bits = 1 << 6 = 64
     *
     *      64 * 16 = 1024 I/O ports to be reset.
     *
     *      Not too bad, really. */

    /* for both the base I/O, as well as its aliases, revert the I/O ports back to "slow path" */
    for (p=m_port;p < 0x10000ul;p += alias_mask+1ul)
        IO_InvalidateCachedHandler(p,range_mask+1ul);
}

void IO_CalloutObject::Install(Bitu port,Bitu portmask/*IOMASK_ISA_10BIT, etc.*/,IO_ReadCalloutHandler *r_handler,IO_WriteCalloutHandler *w_handler) {
	if(!installed) {
        if (portmask == 0 || (portmask & ~0xFFFFU)) {
            LOG(LOG_MISC,LOG_ERROR)("IO_CalloutObject::Install: Port mask %x is invalid",(unsigned int)portmask);
            return;
        }

        /* we need a mask for the distance between aliases of the port, and the range of I/O ports. */
        /* only the low part of the mask where bits are zero, not the upper.
         * This loop is the reason portmask cannot be ~0 else it would become an infinite loop.
         * This also serves to check that the mask is a proper combination of ISA masking and
         * I/O port range (example: IOMASK_ISA_10BIT & (~0x3) == 0x3FF & 0xFFFFFFFC = 0x3FC for a device with 4 I/O ports).
         * A proper mask has (from MSB to LSB):
         *   - zero or more 0 bits from MSB
         *   - 1 or more 1 bits in the middle
         *   - zero or more 0 bits to LSB */
        {
            Bitu m = 1;
            Bitu test;

            /* compute range mask from zero bits at LSB */
            range_mask = 0;
            test = portmask ^ 0xFFFFU;
            while ((test & m) == m) {
                range_mask = (uint16_t)m;
                m = (m << 1) + 1;
            }

            /* DEBUG */
            if ((portmask & range_mask) != 0 ||
                ((range_mask + 1) & range_mask) != 0/* should be a mask, therefore AND by itself + 1 should be zero (think (0xF + 1) & 0xF = 0x10 & 0xF = 0x0) */) {
                LOG(LOG_MISC,LOG_ERROR)("IO_CalloutObject::Install: portmask(%x) & range_mask(%x) != 0 (%x). You found a corner case that broke this code, fix it.",
                    (unsigned int)portmask,
                    (unsigned int)range_mask,
                    (unsigned int)(portmask & range_mask));
                return;
            }

            /* compute alias mask from middle 1 bits */
            alias_mask = range_mask;
            test = portmask + range_mask; /* will break if portmask & range_mask != 0 */
            while ((test & m) == m) {
                alias_mask = (uint16_t)m;
                m = (m << 1) + 1;
            }

            /* any bits after that should be zero. */
            /* confirm this by XORing portmask by (alias_mask ^ range_mask). */
            /* we already confirmed that portmask & range_mask == 0. */
            /* Example:
             *
             *    Sound Blaster at port 220-22Fh with 10-bit ISA decode would be 0x03F0 therefore:
             *      portmask =    0x03F0
             *      range_mask =  0x000F
             *      alias_mask =  0x03FF
             *
             *      portmask ^ range_mask = 0x3FF
             *      portmask ^ range_mask ^ alias_mask = 0x0000
             *
             * Example of invalid portmask 0x13F0:
             *      portmask =    0x13F0
             *      range_mask =  0x000F
             *      alias_mask =  0x03FF
             *
             *      portmask ^ range_mask = 0x13FF
             *      portmask ^ range_mask ^ alias_mask = 0x1000 */
            if ((portmask ^ range_mask ^ alias_mask) != 0 ||
                ((alias_mask + 1) & alias_mask) != 0/* should be a mask, therefore AND by itself + 1 should be zero */) {
                LOG(LOG_MISC,LOG_ERROR)("IO_CalloutObject::Install: portmask(%x) ^ range_mask(%x) ^ alias_mask(%x) != 0 (%x). Invalid portmask.",
                    (unsigned int)portmask,
                    (unsigned int)range_mask,
                    (unsigned int)alias_mask,
                    (unsigned int)(portmask ^ range_mask ^ alias_mask));
                return;
            }

            if (port & range_mask) {
                LOG(LOG_MISC,LOG_ERROR)("IO_CalloutObject::Install: port %x and port mask %x not aligned (range_mask %x)",
                    (unsigned int)port,(unsigned int)portmask,(unsigned int)range_mask);
                return;
            }
        }

		installed=true;
		m_port=port;
		m_mask=0; /* not used */
		m_range=0; /* not used */
        io_mask=(uint16_t)portmask;
        m_r_handler=r_handler;
        m_w_handler=w_handler;

        /* add this object to the callout array.
         * don't register any I/O handlers. those will be registered during the "slow path"
         * callout process when the CPU goes to access them. to encourage that to happen,
         * we invalidate the I/O ranges */
        LOG(LOG_MISC,LOG_DEBUG)("IO_CalloutObject::Install added device with port=0x%x io_mask=0x%x rangemask=0x%x aliasmask=0x%x",
            (unsigned int)port,(unsigned int)io_mask,(unsigned int)range_mask,(unsigned int)alias_mask);

        InvalidateCachedHandlers();
    }
}

void IO_CalloutObject::Uninstall() {
	if(!installed) return;
    InvalidateCachedHandlers();
    installed=false;
}

void IO_InitCallouts(void) {
    /* make sure each vector has enough for a typical load */
    IO_callouts[IO_callouts_index(IO_TYPE_ISA)].resize(64);
    IO_callouts[IO_callouts_index(IO_TYPE_PCI)].resize(64);
    IO_callouts[IO_callouts_index(IO_TYPE_MB)].resize(64);
}

/* callers maintain a handle to it.
 * if they need to touch it, they get a pointer, which they then have to put back.
 * The way DOSBox/DOSbox-X code handles IO callbacks it's common to declare an IO object,
 * call the install, but then never touch it again, so this should work fine.
 *
 * this allows us to maintain ready-made IO callout objects to return quickly rather
 * than write more complicated code where the caller has to make an IO_CalloutObject
 * and then call install and we have to add its pointer to a list/vector/whatever.
 * It also avoids problems where if we have to resize the vector, the pointers become
 * invalid, because callers have only handles and they have to put all the pointers
 * back in order for us to resize the vector. */
IO_Callout_t IO_AllocateCallout(IO_Type_t t) {
    if (t < IO_TYPE_MIN || t >= IO_TYPE_MAX)
        return IO_Callout_t_none;

    IO_callout_vector &vec = IO_callouts[t - IO_TYPE_MIN];

try_again:
    while (vec.alloc_from < vec.size()) {
        IO_CalloutObject &obj = vec[vec.alloc_from];

        if (!obj.alloc) {
            obj.alloc = true;
            assert(obj.isInstalled() == false);
            return IO_Callout_t_comb(t,vec.alloc_from++); /* make combination, then increment alloc_from */
        }

        vec.alloc_from++;
    }

    /* okay, double the size of the vector within reason.
     * if anyone has pointers out to our elements, then we cannot resize. vector::resize() may invalidate them. */
    if (vec.size() < 4096 && vec.getcounter == 0) {
        size_t nsz = vec.size() * 2;

        LOG(LOG_MISC,LOG_WARN)("IO_AllocateCallout type %u expanding array to %u",(unsigned int)t,(unsigned int)nsz);
        vec.alloc_from = (unsigned int)vec.size(); /* allocate from end of old vector size */
        vec.resize(nsz);
        goto try_again;
    }

    LOG(LOG_MISC,LOG_WARN)("IO_AllocateCallout type %u no free entries",(unsigned int)t);
    return IO_Callout_t_none;
}

void IO_FreeCallout(IO_Callout_t c) {
    enum IO_Type_t t = IO_Callout_t_type(c);

    if (t < IO_TYPE_MIN || t >= IO_TYPE_MAX)
        return;

    IO_callout_vector &vec = IO_callouts[t - IO_TYPE_MIN];
    uint32_t idx = IO_Callout_t_index(c);

    if (idx >= vec.size())
        return;

    IO_CalloutObject &obj = vec[idx];
    if (!obj.alloc) return;

    if (obj.isInstalled())
        obj.Uninstall();

    obj.alloc = false;
    if (vec.alloc_from > idx)
        vec.alloc_from = idx; /* an empty slot just opened up, you can alloc from there */
}

IO_CalloutObject *IO_GetCallout(IO_Callout_t c) {
    enum IO_Type_t t = IO_Callout_t_type(c);

    if (t < IO_TYPE_MIN || t >= IO_TYPE_MAX)
        return NULL;

    IO_callout_vector &vec = IO_callouts[t - IO_TYPE_MIN];
    uint32_t idx = IO_Callout_t_index(c);

    if (idx >= vec.size())
        return NULL;

    IO_CalloutObject &obj = vec[idx];
    if (!obj.alloc) return NULL;
    obj.getcounter++;

    return &obj;
}

void IO_PutCallout(IO_CalloutObject *obj) {
    if (obj == NULL) return;
    if (obj->getcounter == 0) return;
    obj->getcounter--;
}

//save state support
namespace
{
class SerializeIO : public SerializeGlobalPOD
{
public:
    SerializeIO() : SerializeGlobalPOD("IO handler")
    {
        //io_writehandlers -> quasi constant
        //io_readhandlers  -> quasi constant

        //registerPOD(iof_queue.used); registerPOD(iof_queue.entries);
    }
} dummy;
}
