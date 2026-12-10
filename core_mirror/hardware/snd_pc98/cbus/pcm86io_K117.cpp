#include    "np2glue.h"
#include	"pcm86io.h"
#include	"sound.h"
#include	"fmboard.h"
#include "../../kh_probe.h" /* M18 PROBE */
/* K-117 HOST P86 meter (playback-invariant, log only). Enabled by KH_P86LOG=1.
   KH-K117: K-116 pcm86io_K116.cpp copy; IRQ path table fields added (no behavior change). */
#include "setup.h"
#include "pic.h"
#include "logging.h"
#include <stdlib.h>
#include <math.h>

static int k117_on = -1;
static int k117_gate(void) {
	const char *e;
	if (k117_on >= 0) return k117_on;
	e = getenv("KH_P86LOG");
	k117_on = (e && e[0] == '1') ? 1 : 0;
	if (k117_on) {
		LOG(LOG_MISC,LOG_DEBUG)("HOST P86 on rate8=%u,%u,%u,%u,%u,%u,%u,%u",
			(unsigned)pcm86rate8[0], (unsigned)pcm86rate8[1],
			(unsigned)pcm86rate8[2], (unsigned)pcm86rate8[3],
			(unsigned)pcm86rate8[4], (unsigned)pcm86rate8[5],
			(unsigned)pcm86rate8[6], (unsigned)pcm86rate8[7]);
	}
	return k117_on;
}

static const char *k117_fmtname(UINT8 d) {
	switch (d & 0x70) {
	case 0x00: return "16none"; case 0x10: return "16R"; case 0x20: return "16L";
	case 0x30: return "16ST"; case 0x40: return "8none"; case 0x50: return "8R";
	case 0x60: return "8L"; case 0x70: return "8ST"; default: return "?";
	}
}

static unsigned k117_bpf(UINT8 d) {
	switch (d & 0x70) {
	case 0x10: case 0x20: return 2u;
	case 0x30: return 4u;
	case 0x50: case 0x60: return 1u;
	case 0x70: return 2u;
	default: return 0u;
	}
}

static unsigned k117_t0 = 0;
static int k117_have = 0;
static unsigned k117_a46cn = 0;
static UINT32 k117_rp0 = 0;
static SINT32 k117_rmin = 0, k117_rmax = 0, k117_vmin = 0, k117_vmax = 0;
static unsigned k117_irq_n = 0;
static unsigned k117_irq_iv[256];
static unsigned k117_irq_m = 0;
static unsigned k117_irq_min = 0, k117_irq_max = 0;
static unsigned k117_irq_last = 0;
static int k117_irq_prev = 0;
static unsigned k117_rise_logged = 0;
/* KH-K117: write counters between events (IRQ path table). */
static unsigned k117_wr_since_reset = 0;
static unsigned k117_wr_since_b3 = 0;
static unsigned k117_wr_since_irq = 0;
/* KH-K117-M2: read counters + 1KB progress (game intent probe, log only). */
static unsigned k117_rd468 = 0;
static unsigned k117_rd466 = 0;
static unsigned k117_rd468_since_irq = 0;
static REG8 k117_last468 = 0;
static REG8 k117_last466 = 0;

/* KH-K121 (round 2): NP2kai pcm86gen_intrq / datawriteirqwait gate ported to guest time (PIC_FullIndex ms).
   NP2kai: intrq() returns FALSE unless (fifo&0x20) && (curclk - lastclockforwait >= datawriteirqwait),
   datawriteirqwait = 20000*pccore.multiple clocks (pcm86c.c:127 setwaittime) ~= 20000/2,457,600 s = 8.138ms.
   lastclockforwait is stamped at buffer reset (oa468), at IRQ clear with virbuf==0 (oa468) and at every a46c write
   (oa46c: now + addClock). KH_P86POLY=0 disables this gate AND the oa468 forced-irqflag block (= K117 behaviour). */
static int k121_poly = -1;
static double k121_stamp = 0.0;
static inline int k121_on(void) {
	if (k121_poly < 0) { const char *e = getenv("KH_P86POLY"); k121_poly = (e && e[0] == '1') ? 1 : 0; }
	return k121_poly;
}
#define K121_WAIT_MS (20000.0 * 1000.0 / 2457600.0)
static BOOL k121_intrq(void) {
	if (k121_on()) {
		if (!(pcm86.fifo & 0x20) || (PIC_FullIndex() - k121_stamp) < K121_WAIT_MS) return FALSE;
	}
	return pcm86gen_intrq();
}

/* KH-K121r: guest context trace in window [KH_P86CTX_T0, +700ms) ms (default 6000). log only, needs KH_P86LOG=1 */
extern "C" void kh_guest_ctx(unsigned *o_cs, unsigned *o_ip, unsigned *o_st);
static unsigned k121r_t0 = 0xffffffffu, k121r_n = 0;
static void k121r_ctx(const char *tag, unsigned val) {
	unsigned t = (unsigned)PIC_Ticks, c, ip, st[6];
	if (k121r_t0 == 0xffffffffu) { const char *e = getenv("KH_P86CTX_T0"); k121r_t0 = e ? (unsigned)atoi(e) : 6000u; }
	if (t < k121r_t0 || t >= k121r_t0 + 700u || k121r_n >= 30000u) return;
	k121r_n++;
	kh_guest_ctx(&c, &ip, st);
	LOG(LOG_MISC,LOG_DEBUG)("HOST P86 ctx t=%u %s val=%02x cs:ip=%04x:%04x stk=%04x %04x %04x %04x %04x %04x realbuf=%d virbuf=%d fifo=%02x play=%u irqflag=%d",
		t, tag, val & 0xffu, c, ip, st[0], st[1], st[2], st[3], st[4], st[5], (int)pcm86.realbuf, (int)pcm86.virbuf,
		(unsigned)pcm86.fifo, (unsigned)((pcm86.fifo >> 7) & 1), pcm86.irqflag ? 1 : 0);
}

static void k117_iv_note(unsigned t, int f_before, int q_before, int f_after, int q_after) {
	unsigned dt = t - k117_irq_last;
	k117_irq_last = t;
	k117_irq_n++;
	if (k117_irq_n == 1 || dt < k117_irq_min) k117_irq_min = dt;
	if (dt > k117_irq_max) k117_irq_max = dt;
	if (k117_irq_m < 256) k117_irq_iv[k117_irq_m++] = dt;
	if (k117_rise_logged < 5000) {
		k117_rise_logged++;
		/* KH-K117: full state at IRQ rise (answers which path: sticky irqflag vs fresh reqirq). */
		LOG(LOG_MISC,LOG_DEBUG)("HOST P86 irq t=%u dt=%u realbuf=%d virbuf=%d fifosize=%d fifo=%02x play=%u fifomode=%u rateN=%u irqflag=%d->%d reqirq=%d->%d le=%d wrrst=%u wrb3=%u wrirq=%u rd468=%u rd466=%u",
			t, dt, (int)pcm86.realbuf, (int)pcm86.virbuf, (int)pcm86.fifosize,
			(unsigned)pcm86.fifo, (unsigned)((pcm86.fifo >> 7) & 1), (unsigned)((pcm86.fifo >> 5) & 1),
			(unsigned)(pcm86.fifo & 7), f_before, f_after, q_before, q_after,
			((int)pcm86.realbuf <= (int)pcm86.fifosize) ? 1 : 0,
			k117_wr_since_reset, k117_wr_since_b3, k117_wr_since_irq,
			k117_rd468_since_irq, k117_rd466);
	}
	k117_wr_since_irq = 0;
	k117_rd468_since_irq = 0;
}

static int k117_intrq_note(void) {
	int f_before, q_before, q, f_after, q_after;
	unsigned t;
	if (!k117_gate()) return k121_intrq() ? 1 : 0;
	f_before = pcm86.irqflag ? 1 : 0;
	q_before = pcm86.reqirq ? 1 : 0;
	q = k121_intrq() ? 1 : 0;
	f_after = pcm86.irqflag ? 1 : 0;
	q_after = pcm86.reqirq ? 1 : 0;
	t = (unsigned)PIC_Ticks;
	if (q && !k117_irq_prev) k117_iv_note(t, f_before, q_before, f_after, q_after);
	k117_irq_prev = q;
	return q;
}

static void k117_fill_note(void) {
	if (pcm86.realbuf < k117_rmin) k117_rmin = pcm86.realbuf;
	if (pcm86.realbuf > k117_rmax) k117_rmax = pcm86.realbuf;
	if (pcm86.virbuf < k117_vmin) k117_vmin = pcm86.virbuf;
	if (pcm86.virbuf > k117_vmax) k117_vmax = pcm86.virbuf;
}

static void k117_sec_maybe(void) {
	unsigned t, med = 0, i, j, consumed;
	if (!k117_gate()) return;
	t = (unsigned)PIC_Ticks;
	if (!k117_have) {
		k117_have = 1; k117_t0 = t; k117_rp0 = pcm86.readpos;
		k117_a46cn = 0; k117_irq_n = 0; k117_irq_m = 0;
		k117_irq_min = 0; k117_irq_max = 0; k117_irq_prev = 0;
		k117_rmin = k117_rmax = pcm86.realbuf;
		k117_vmin = k117_vmax = pcm86.virbuf;
		k117_wr_since_reset = k117_wr_since_b3 = k117_wr_since_irq = 0;
		return;
	}
	if (t - k117_t0 < 1000) return;
	consumed = (unsigned)(pcm86.readpos - k117_rp0);
	if (k117_irq_m > 0) {
		for (i = 1; i < k117_irq_m; i++) {
			unsigned v = k117_irq_iv[i]; j = i;
			while (j > 0 && k117_irq_iv[j-1] > v) { k117_irq_iv[j] = k117_irq_iv[j-1]; j--; }
			k117_irq_iv[j] = v;
		}
		if (k117_irq_m < 256) med = k117_irq_iv[k117_irq_m / 2];
		else med = k117_irq_iv[128];
	}
	LOG(LOG_MISC,LOG_DEBUG)("HOST P86 sec t=%u a46cn=%u consumed=%u realmin=%d realmax=%d realcur=%d virmin=%d virmax=%d vircur=%d irq=%u irqmin=%u irqmed=%u irqmax=%u rateN=%u rate8=%u fmt=%s bpf=%u play=%u",
		t, k117_a46cn, consumed,
		(int)k117_rmin, (int)k117_rmax, (int)pcm86.realbuf,
		(int)k117_vmin, (int)k117_vmax, (int)pcm86.virbuf,
		k117_irq_n, med ? k117_irq_min : 0, med, k117_irq_max,
		(unsigned)(pcm86.fifo & 7), (unsigned)pcm86rate8[pcm86.fifo & 7],
		k117_fmtname(pcm86.dactrl), k117_bpf(pcm86.dactrl),
		(unsigned)((pcm86.fifo >> 7) & 1));
	k117_t0 = t; k117_rp0 = pcm86.readpos;
	k117_a46cn = 0; k117_irq_n = 0; k117_irq_m = 0;
	k117_irq_min = 0; k117_irq_max = 0;
	k117_rmin = k117_rmax = pcm86.realbuf;
	k117_vmin = k117_vmax = pcm86.virbuf;
}


extern "C" PCM86CFG	pcm86cfg; /* K-116: C linkage (pcm86c.c defines C name) */


static const UINT8 pcm86bits[] = {1, 1, 1, 2, 0, 0, 0, 1};
static const SINT32 pcm86rescue[] = {PCM86_RESCUE * 32, PCM86_RESCUE * 24,
									 PCM86_RESCUE * 16, PCM86_RESCUE * 12,
									 PCM86_RESCUE *  8, PCM86_RESCUE *  6,
									 PCM86_RESCUE *  4, PCM86_RESCUE *  3};

static void IOOUTCALL pcm86_oa460(UINT port, REG8 val) {
	KH_PROBE('W', port, val); /* M18 PROBE 쓰기 */

//	TRACEOUT(("86pcm out %.4x %.2x", port, val));
	pcm86.soundflags = (pcm86.soundflags & 0xfe) | (val & 1);
	fmboard_extenable((REG8)(val & 1));
	(void)port;
}

static void IOOUTCALL pcm86_oa466(UINT port, REG8 val) {
	if (k117_gate()) k121r_ctx("W466", val);

//	TRACEOUT(("86pcm out %.4x %.2x", port, val));
	if ((val & 0xe0) == 0xa0) {
		sound_sync();
		pcm86.vol5 = (~val) & 15;
		pcm86.volume = pcm86cfg.vol * pcm86.vol5;
	}
	if (k117_gate()) {
		LOG(LOG_MISC,LOG_DEBUG)("HOST P86 wr t=%u port=a466 val=%02x applied=%u vol5=%d",
			(unsigned)PIC_Ticks, (unsigned)val, (unsigned)(((val & 0xe0) == 0xa0) ? 1 : 0), (int)pcm86.vol5);
	}
	k117_sec_maybe();
	(void)port;
}

static void IOOUTCALL pcm86_oa468(UINT port, REG8 val) {
	if (k117_gate()) k121r_ctx("W468", val);

	REG8	xchgbit;
	int was_play, now_play;
	int was_reset;

//	TRACEOUT(("86pcm out %.4x %.2x", port, val));
	sound_sync();
	xchgbit = pcm86.fifo ^ val;
	was_play = (pcm86.fifo >> 7) & 1;
	now_play = (val >> 7) & 1;
	was_reset = ((xchgbit & 8) && (val & 8)) ? 1 : 0;
	// buffer reset check
	if ((xchgbit & 8) && (val & 8)) {
		if (k117_gate()) {
			/* KH-K117: reset line gains fifo/fifosize/play/flags + writes since last reset. */
			LOG(LOG_MISC,LOG_DEBUG)("HOST P86 reset t=%u val=%02x realbuf=%d virbuf=%d readpos=%u wrtpos=%u fifo=%02x fifosize=%d play=%u irqflag=%d reqirq=%d wrrst=%u rd468=%u rd466=%u l468=%02x",
				(unsigned)PIC_Ticks, (unsigned)val, (int)pcm86.realbuf, (int)pcm86.virbuf,
				(unsigned)pcm86.readpos, (unsigned)pcm86.wrtpos,
				(unsigned)pcm86.fifo, (int)pcm86.fifosize, (unsigned)was_play,
				pcm86.irqflag ? 1 : 0, pcm86.reqirq ? 1 : 0, k117_wr_since_reset,
				k117_rd468, k117_rd466, (unsigned)k117_last468);
		}
		pcm86.readpos = 0;				// buffer reset
		pcm86.wrtpos = 0;
		pcm86.realbuf = 0;
		pcm86.virbuf = 0;
		k117_wr_since_reset = 0;
		if (k121_on()) k121_stamp = PIC_FullIndex();   /* KH-K121: NP2 oa468 L107 lastclockforwait = curclk at reset */
		//pcm86.lastclock = CPU_CLOCK + CPU_BASECLOCK - CPU_REMCLOCK;
		//pcm86.lastclock <<= 6;
	}
	if ((xchgbit & 0x10) && (!(val & 0x10))) {
		pcm86.irqflag = 0;
//		pcm86.write = 0;
//		pcm86.reqirq = 0;
	}
	if (k121_on() && !(val & 0x10)) {   /* KH-K121: NP2 oa468 L113-121 (irq clear on every write with bit4=0; virbuf==0 -> longer wait) */
		pcm86.irqflag = 0;
		if (pcm86.virbuf == 0) k121_stamp = PIC_FullIndex();
	}
	// KH-K121: NP2kai cbus/pcm86io.c pcm86_oa468 L122-127 ポリスノーツ用 — 割り込み条件を満たしていれば強制的に割り込む (KH_P86POLY=0 で無効)
	{
		if (k121_on() && pcm86.virbuf <= pcm86.fifosize) {
			pcm86.irqflag = 1;
			//pcm86.reqirq = 1;
		}
	}
	// サンプリングレート変更
	if (xchgbit & 7) {
		pcm86.rescue = pcm86rescue[val & 7] << pcm86.stepbit;
		pcm86_setpcmrate(val);
	}
#if 1	// これ重大なバグ....
	pcm86.fifo = val;
#else
	pcm86.fifo = val & (~0x10);
#endif
	if ((xchgbit & 0x80) && (val & 0x80)) {
		//pcm86.lastclock = CPU_CLOCK + CPU_BASECLOCK - CPU_REMCLOCK;
		//pcm86.lastclock <<= 6;
	}
	pcm86_setnextintr();
	if (!was_play && now_play) {
		/* KH-K117: play start (b3) line: bytes available at start + writes since reset/irq. */
		k117_wr_since_b3 = 0;
		if (k117_gate()) {
			LOG(LOG_MISC,LOG_DEBUG)("HOST P86 play t=%u val=%02x realbuf=%d virbuf=%d readpos=%u wrtpos=%u fifosize=%d fmt=%s wrrst=%u wrirq=%u rd468=%u",
				(unsigned)PIC_Ticks, (unsigned)val, (int)pcm86.realbuf, (int)pcm86.virbuf,
				(unsigned)pcm86.readpos, (unsigned)pcm86.wrtpos,
				(int)pcm86.fifosize, k117_fmtname(pcm86.dactrl),
				k117_wr_since_reset, k117_wr_since_irq, k117_rd468);
		}
	}
	if (was_play && !now_play) {
		if (k117_gate()) {
			LOG(LOG_MISC,LOG_DEBUG)("HOST P86 stop t=%u val=%02x realbuf=%d virbuf=%d readpos=%u wrtpos=%u wrb3=%u rd468=%u l468=%02x",
				(unsigned)PIC_Ticks, (unsigned)val, (int)pcm86.realbuf, (int)pcm86.virbuf,
				(unsigned)pcm86.readpos, (unsigned)pcm86.wrtpos, k117_wr_since_b3,
				k117_rd468_since_irq, (unsigned)k117_last468);
		}
	}
	(void)was_reset;
	if (k117_gate()) {
		LOG(LOG_MISC,LOG_DEBUG)("HOST P86 wr t=%u port=a468 val=%02x prev=%02x reset=%u play=%u fifomode=%u rateN=%u rate8=%u stepbit=%u fifosize=%d fmt=%s",
			(unsigned)PIC_Ticks, (unsigned)val, (unsigned)(xchgbit ^ val),
			(unsigned)(((xchgbit & 8) && (val & 8)) ? 1 : 0),
			(unsigned)((val >> 7) & 1), (unsigned)((val >> 5) & 1),
			(unsigned)(val & 7), (unsigned)pcm86rate8[val & 7],
			(unsigned)pcm86.stepbit, (int)pcm86.fifosize, k117_fmtname(pcm86.dactrl));
	}
	k117_sec_maybe();
	(void)port;
}

static void IOOUTCALL pcm86_oa46a(UINT port, REG8 val) {
	if (k117_gate()) k121r_ctx("W46A", val);

//	TRACEOUT(("86pcm out %.4x %.2x", port, val));
	sound_sync();
	if (pcm86.fifo & 0x20) {
#if 1
		if (val != 0xff) {
			pcm86.fifosize = (UINT16)((val + 1) << 7);
		}
		else {
			pcm86.fifosize = 0x7ffc;
		}
#else
		if (!val) {
			val++;
		}
		pcm86.fifosize = (WORD)(val) << 7;
#endif
	}
	else {
		pcm86.dactrl = val;
		pcm86.stepbit = pcm86bits[(val >> 4) & 7];
		pcm86.stepmask = (1 << pcm86.stepbit) - 1;
		pcm86.rescue = pcm86rescue[pcm86.fifo & 7] << pcm86.stepbit;
	}
	pcm86_setnextintr();
	if (k117_gate()) {
		LOG(LOG_MISC,LOG_DEBUG)("HOST P86 wr t=%u port=a46a val=%02x fifomode=%u fifosize=%d fmt=%s stepbit=%u",
			(unsigned)PIC_Ticks, (unsigned)val, (unsigned)((pcm86.fifo >> 5) & 1),
			(int)pcm86.fifosize, k117_fmtname(pcm86.dactrl), (unsigned)pcm86.stepbit);
	}
	k117_sec_maybe();
	(void)port;
}

static void IOOUTCALL pcm86_oa46c(UINT port, REG8 val) {
	kh_ch_wr(KH_CH_P86);   /* M15c: PCM86 FIFO(0xA46C) 쓰기 = 음성 묶음 후보·걸림 표시 */
#ifdef KH_ZZDIAG
	kh_reghit(KH_RH_P86);   /* M15c REGHIT p86fifo */
#endif
 	(void)port;
	/* (FIX1 reverted; rb_before unused) */

//	TRACEOUT(("86pcm out %.4x %.2x", port, val));
#if 1
	if (pcm86.virbuf < PCM86_LOGICALBUF) {
		pcm86.virbuf++;
	}
	pcm86.buffer[pcm86.wrtpos] = val;
	pcm86.wrtpos = (pcm86.wrtpos + 1) & PCM86_BUFMSK;
	pcm86.realbuf++;
	// Check buffer overflow
	if (pcm86.realbuf >= PCM86_REALBUFSIZE) {
#if 1
		pcm86.realbuf -= 4;
		pcm86.readpos = (pcm86.readpos + 4) & PCM86_BUFMSK;
#else
		pcm86.realbuf &= 3;				// align4決めウチ
		pcm86.realbuf += PCM86_REALBUFSIZE - 4;
#endif
	}
//	pcm86.write = 1;
	pcm86.reqirq = 1;
	if (k121_on()) {   /* KH-K121: NP2 oa46c L206-215 lastclockforwait = now + addClock (wait ∝ fifosize; full/2x -> full wait) */
		double w = K121_WAIT_MS, add = 0.0;
		if (pcm86.fifosize < 8192) add = w - w * (double)pcm86.fifosize / 8192.0;
		if (pcm86.virbuf > pcm86.fifosize * 2 || pcm86.virbuf >= PCM86_LOGICALBUF) add = w;
		k121_stamp = PIC_FullIndex() + add;
	}
	/* KH-K117-FIX1: REVERTED (round 1 falsified). Stale-flag hypothesis refuted by values:
	   waste-reset lines show irqflag=0 (game ACKs via b3->a3 which clears the flag itself);
	   clr never fired in K117f2 (0/60s). Kept as no-op note. See 결과.md §4. */
#else
	if (pcm86.virbuf < PCM86_LOGICALBUF) {
		pcm86.virbuf++;
		pcm86.buffer[pcm86.wrtpos] = val;
		pcm86.wrtpos = (pcm86.wrtpos + 1) & PCM86_BUFMSK;
		pcm86.realbuf++;
		// バッファオーバーフローの監視
		if (pcm86.realbuf >= PCM86_REALBUFSIZE) {
			pcm86.realbuf &= 3;				// align4決めウチ
			pcm86.realbuf += PCM86_REALBUFSIZE - 4;
		}
//		pcm86.write = 0;
		pcm86.reqirq = 1;
	}
#endif
	if (k117_gate()) {
		k117_a46cn++;
		k117_wr_since_reset++;
		k117_wr_since_b3++;
		k117_wr_since_irq++;
		k117_fill_note();
		if ((k117_a46cn & 255u) == 0) k117_sec_maybe();
		/* KH-K117-M2: 1KB progress (dribble vs burst timing). */
		if ((k117_wr_since_reset & 1023u) == 0) {
			LOG(LOG_MISC,LOG_DEBUG)("HOST P86 kb t=%u wrrst=%u realbuf=%d play=%u",
				(unsigned)PIC_Ticks, k117_wr_since_reset, (int)pcm86.realbuf,
				(unsigned)((pcm86.fifo >> 7) & 1));
		}
	}
	(void)port;
}

static REG8 IOINPCALL pcm86_ia460(UINT port) {

    (void)port;
	KH_PROBE('R', port, pcm86.soundflags); /* M18 PROBE 읽기 (멤버 직접 읽기, 부수효과 없음) */
	return pcm86.soundflags;
}

// Bit0 flips synchronizing with the sampling rate set by port A468h.
// but I could not think of a good way to implement it.
// NEC Windows 3.1 sound driver freeze if bit0 does not change, 
// so I have added a process to switch it on each call.
static uint8_t lrclock;

static REG8 IOINPCALL pcm86_ia466(UINT port) {

//	UINT32	past;
//	UINT32	cnt;
//	UINT32	stepclock;
	REG8	ret;
#if 0
	past = CPU_CLOCK + CPU_BASECLOCK - CPU_REMCLOCK;
	past <<= 6;
	past -= pcm86.lastclock;
	stepclock = pcm86.stepclock;
	if (past >= stepclock) {
		cnt = past / stepclock;
		pcm86.lastclock += (cnt * stepclock);
		past -= cnt * stepclock;
		if (pcm86.fifo & 0x80) {
			sound_sync();
			RECALC_NOWCLKWAIT(cnt);
		}
	}
	ret = ((past << 1) >= stepclock)?1:0;
#endif
	{   /* KH-K121s: KH_P86LR=1 -> NP2 pcm86_ia466 (#if 0 block above) meaning on guest time: bit0 = second half of the sample period.
	       period T(ms) = 1000 / (pcm86rate8[fifo&7]/8 Hz); phase = PIC_FullIndex mod T. KH_P86LR=0/unset = current toggle. */
		static int k121s_lr = -1;
		if (k121s_lr < 0) { const char *e = getenv("KH_P86LR"); k121s_lr = (e && e[0] == '1') ? 1 : 0; }
		if (k121s_lr) {
			double T = 1000.0 * 8.0 / (double)pcm86rate8[pcm86.fifo & 7];
			double ph = fmod(PIC_FullIndex(), T);
			lrclock = (ph * 2.0 >= T) ? 1 : 0;
		} else {
			lrclock ^= 1;
		}
	}
	ret = lrclock & 1;
	if (pcm86.realbuf >= PCM86_REALBUFSIZE) {			// バッファフル
		ret |= 0x80;
	}
	else if (!pcm86.realbuf) {						// バッファ０
		ret |= 0x40;								// ちと変…
	}
	(void)port;
//	TRACEOUT(("86pcm in %.4x %.2x", port, ret));
	KH_PROBE('R', port, ret); /* M18 PROBE 읽기 (지역 ret, 재호출 없음 — lrclock 토글 1회 유지) */
	if (k117_gate()) { k117_rd466++; k117_last466 = ret; }
	if (k117_gate()) k121r_ctx("R466", ret);
	return(ret);
}

static REG8 IOINPCALL pcm86_ia468(UINT port) {

	REG8	ret;

	ret = pcm86.fifo & (~0x10);
#if 1
	if (k117_intrq_note()) {
		ret |= 0x10;
	}
#elif 1		// むしろこう？
	if (pcm86.fifo & 0x20) {
		sound_sync();
		if (pcm86.virbuf <= pcm86.fifosize) {
			if (pcm86.write) {
				pcm86.write = 0;
			}
			else {
				ret |= 0x10;
			}
		}
	}
#else
	if ((pcm86.write) && (pcm86.fifo & 0x20)) {
//		pcm86.write = 0;
		sound_sync();
		if (pcm86.virbuf <= pcm86.fifosize) {
			pcm86.write = 0;
			ret |= 0x10;
		}
	}
#endif
	(void)port;
//	TRACEOUT(("86pcm in %.4x %.2x", port, ret));
	KH_PROBE('R', port, ret); /* M18 PROBE 읽기 (지역 ret, 재호출 없음) */
	if (k117_gate()) { k117_rd468++; k117_rd468_since_irq++; k117_last468 = ret; }
	if (k117_gate()) k121r_ctx("R468", ret);
	return(ret);
}

static REG8 IOINPCALL pcm86_ia46a(UINT port) {

	(void)port;
//	TRACEOUT(("86pcm in %.4x %.2x", port, pcm86.dactrl));
	KH_PROBE('R', port, pcm86.dactrl); /* M18 PROBE 읽기 (멤버 직접 읽기, 부수효과 없음) */
	return(pcm86.dactrl);
}

static REG8 IOINPCALL pcm86_inpdummy(UINT port) {

	(void)port;
	return(0);
}

/* KH-K126h: guest stub (AVSDRV$$ device header) OUTs to A464 at INIT; with KH_AVSHLE=1 point INT D9h at the core's AVSDRV PCM HLE
   (PC98_AVSDRV_PCM_Handler, pc98_fm.cpp) so a real-MS-DOS (HDI) boot can use it. Without KH_AVSHLE the write is ignored. */
#include "callback.h"
#include "mem.h"
extern Bitu PC98_AVSDRV_PCM_Handler(void);
static CALLBACK_HandlerObject k126_cb;
static int k126_inst = 0;
static void IOOUTCALL k126_trigger(UINT port, REG8 val) {
	const char *e = getenv("KH_AVSHLE");
	(void)port; (void)val;
	LOG_MSG("KH AVSHLE trigger port=%04X val=%02X env=%s", (unsigned)port, (unsigned)val, e ? e : "(unset)");   /* K126h: positive control for the stub INIT OUT */
	if (!(e && e[0] == '1')) return;
	if (!k126_inst) { k126_cb.Install(&PC98_AVSDRV_PCM_Handler, CB_IRET, "KH AVSDRV HLE"); k126_inst = 1; }
	{
		RealPt p = k126_cb.Get_RealPointer();
		mem_writew(0xD9 * 4 + 0, RealOff(p));
		mem_writew(0xD9 * 4 + 2, RealSeg(p));
		LOG_MSG("KH AVSHLE: INT D9h -> %04X:%04X", (unsigned)RealSeg(p), (unsigned)RealOff(p));
	}
}

static const IOOUT pcm86_o1[4] = {
			pcm86_oa460,	NULL,	k126_trigger,	NULL };

static const IOINP pcm86_i1[4] = {
			pcm86_ia460,	NULL,	NULL,	NULL};

static const IOOUT pcm86_o2[4] = {
			pcm86_oa466,	pcm86_oa468,	pcm86_oa46a,	pcm86_oa46c };

static const IOINP pcm86_i2[4] = {
			pcm86_ia466,	pcm86_ia468,	pcm86_ia46a,	pcm86_inpdummy};

void pcm86io_bind(void) {

	//sound_streamregist(&pcm86, (SOUNDCB)pcm86gen_getpcm);
	cbuscore_attachsndex(0xa460, pcm86_o1, pcm86_i1);
	cbuscore_attachsndex(0xa466, pcm86_o2, pcm86_i2);
}

extern "C" void pcm86io_setid(unsigned int baseio)
{
	if(baseio == 0x288) {
		// PC-9801-86 port=028xh
		pcm86.soundflags = 0x50;
	} else {
		// PC-9801-86 port=018xh
		pcm86.soundflags = 0x40;
	}
}

// AVSDRV.SYS helper
extern "C" void pcm86io_setfreq(unsigned char val)
{
	pcm86.rescue = pcm86rescue[val & 7] << pcm86.stepbit;
	pcm86_setpcmrate(val);
}

extern "C" void pcm86io_outpcm(unsigned char val)
{
	pcm86.buffer[pcm86.wrtpos] = val;
	pcm86.wrtpos = (pcm86.wrtpos + 1) & PCM86_BUFMSK;
	pcm86.realbuf++;
	if (pcm86.realbuf >= PCM86_REALBUFSIZE) {
		pcm86.realbuf -= 4;
		pcm86.readpos = (pcm86.readpos + 4) & PCM86_BUFMSK;
	}
	pcm86.reqirq = 1;
}

extern "C" void pcm86io_setvol(unsigned char val)
{
	pcm86.vol5 = val & 15;
	pcm86.volume = pcm86cfg.vol * pcm86.vol5;
}

extern "C" void pcm86io_setpcm(unsigned char val)
{
	pcm86.dactrl = (pcm86.dactrl & 0x0f) | 0xb0;
	if((val & 0x80) == 0) {
		pcm86.dactrl |= 0x40;
	}
	pcm86.stepbit = pcm86bits[(pcm86.dactrl >> 4) & 7];
	pcm86.stepmask = (1 << pcm86.stepbit) - 1;
	pcm86.rescue = pcm86rescue[pcm86.fifo & 7] << pcm86.stepbit;
}

extern "C" unsigned char pcm86io_get_lrclock(void){return lrclock;}
extern "C" void pcm86io_set_lrclock(unsigned char v){lrclock=v;}
