/* kh88_api.c -- K-358: callback storage + frame-relative clock. */
#include "kh88_api.h"
#include "quasi88.h"
#include "intr.h"
#include "pc88cpu.h"
#include "event.h"
#include "memory.h"
#include "screen.h"
#include <stdlib.h>
#include <string.h>

extern char file_disk[2][QUASI88_MAX_FILENAME];	/* fname.c */

kh88_opn_out_fn kh88_opn_cb = 0;
kh88_beep_out_fn kh88_beep_cb = 0;

KH88_EXPORT void kh88_set_opn_out(kh88_opn_out_fn fn)
{
    kh88_opn_cb = fn;
}

KH88_EXPORT void kh88_set_beep_out(kh88_beep_out_fn fn)
{
    kh88_beep_cb = fn;
}

KH88_EXPORT int kh88_disk_insert(int drive, const char *path)
{
    if (drive < 0 || drive > 1 || !path) return 0;
    return quasi88_disk_insert(drive, path, 0, 0);
}

KH88_EXPORT int kh88_disk_insert_ro(int drive, const char *path, int ro)   /* K-366 */
{
    if (drive < 0 || drive > 1 || !path) return 0;
    return quasi88_disk_insert(drive, path, 0, ro);
}

KH88_EXPORT unsigned kh88_fdc_count(int drive)   /* K-366 */
{
    if (drive == 0 || drive == 1) return kh88_fdc_cmd_count[drive];
    return kh88_fdc_cmd_count[0] + kh88_fdc_cmd_count[1];
}

KH88_EXPORT const char *kh88_disk_name(int drive)
{
    if (drive < 0 || drive > 1) return "";
    return file_disk[drive];
}

/* ---- K-403: fixed ROM entries the compatible ROM does not provide ----
 * Some games CALL fixed addresses inside the original ROM. PC88Behavior pins most of them; the
 * ones below were found by watching what the games pass in (no original ROM was read).
 *  main 369C  = 369A that reads A sectors in a row (369A itself = one sector). Valis II
 *  main 3AB4, 3926 = called once at start with an MML string in DE; return at once. Valis
 *  sub  070F  = called with no arguments before reading; return at once (guess). Valis II
 *  sub  01AA  = seek: C=unit D=cylinder, CY=error (not reached in our runs yet). Valis II
 * Only taken when the program jumps in from RAM and our compatible ROM is the one mapped. */
int kh88_read_left = 0;
static word kh88_read_ret, kh88_read_sp;
static byte kh88_read_flags;

static void kh88_ret(z80arch *z)
{
    z->PC.W = (word)(z->fetch(z->SP.W) | (z->fetch((word)(z->SP.W + 1)) << 8));
    z->SP.W += 2;
}
static void kh88_read_again(z80arch *z)
{
    z->mem_write(z->SP.W, 0x9C); z->mem_write((word)(z->SP.W + 1), 0x36);	/* 369A の戻り先を 369C にする */
    z->PC.W = 0x369A;
}
static int kh88_seek_code(void)	/* 互換 DISK.ROM の空き(00)に置く。戻り値 = 入口 */
{
    static const byte code[] = {
        0xF5, 0xDB,0xFA, 0xE6,0xC0, 0xFE,0x80, 0x20,0xF8, 0xF1, 0xD3,0xFB, 0xC9,		/* 1F80 書く */
        0xDB,0xFA, 0xE6,0xC0, 0xFE,0xC0, 0x20,0xF8, 0xDB,0xFB, 0xC9,				/* 1F8D 読む */
        0x3E,0x0F, 0xCD,0x80,0x1F, 0x79, 0xCD,0x80,0x1F, 0x7A, 0xCD,0x80,0x1F,			/* 1F98 SEEK C D */
        0x3E,0x08, 0xCD,0x80,0x1F, 0xCD,0x8D,0x1F, 0xFE,0x80, 0x28,0xF4,			/* SENSE INT、まだなら繰返し */
        0x47, 0xCD,0x8D,0x1F, 0x78, 0xE6,0xC0, 0xC8, 0x37, 0xC9 };
    unsigned i;
    if (memcmp(&sub_romram[0x1F80], code, sizeof code)) {
        for (i = 0; i < sizeof code; i++) if (sub_romram[0x1F80 + i]) return 0;
        memcpy(&sub_romram[0x1F80], code, sizeof code);
    }
    return 0x1F98;
}
void kh88_rom_entry(z80arch *z, word from)
{
    word p = z->PC.W;
    if (main_rom[0x369A] != 0xC3) return;	/* 互換 ROM ではない */
    if (z == &z80main_cpu) {
        if (grph_ctrl & GRPH_CTRL_64RAM) return;
        if (p == 0x369C) {
            if (kh88_read_left && z->SP.W == (word)(kh88_read_sp + 2)) {	/* 1枚読み終えて戻ってきた */
                if ((z->AF.B.l & 1) || --kh88_read_left == 0) { kh88_read_left = 0; z->PC.W = kh88_read_ret; return; }
                z->HL.W += 0x100;
                if (++z->BC.B.l > 16) { z->BC.B.l = 1; z->BC.B.h++; }
                z->AF.B.l = kh88_read_flags; z->SP.W -= 2;
                kh88_read_again(z);
            } else if (from >= 0x8000) {
                kh88_read_left = z->AF.B.h ? z->AF.B.h : 1;
                kh88_read_flags = z->AF.B.l; kh88_read_sp = z->SP.W;
                kh88_read_ret = (word)(z->fetch(z->SP.W) | (z->fetch((word)(z->SP.W + 1)) << 8));
                kh88_read_again(z);
            }
        }
        else if (from >= 0x8000 && (p == 0x3AB4 || p == 0x3926)) kh88_ret(z);
    } else if (z == &z80sub_cpu && from >= 0x4000 && p < 0x2000) {
        if (p == 0x070F) kh88_ret(z);
        else if (p == 0x01AA) { int e = kh88_seek_code(); if (e) z->PC.W = (word)e; }
    }
}

/* K-406: values the ROM entries above keep outside the emulated memory. They must go into the save,
 * or a state saved between two sectors of 369C comes back to a halted CPU.
 * 14 bytes: left(4, LE) ret sp flags installed prev_pc(main) prev_pc(sub). data NULL = clear. */
KH88_EXPORT int kh88_ext_get(unsigned char *o)
{
    o[0] = (byte)kh88_read_left; o[1] = (byte)(kh88_read_left >> 8); o[2] = (byte)(kh88_read_left >> 16); o[3] = (byte)(kh88_read_left >> 24);
    o[4] = (byte)kh88_read_ret; o[5] = (byte)(kh88_read_ret >> 8); o[6] = (byte)kh88_read_sp; o[7] = (byte)(kh88_read_sp >> 8);
    o[8] = kh88_read_flags; o[9] = sub_romram[0x1F80] == 0xF5;	/* seek code in use */
    o[10] = (byte)z80main_cpu.kh_prev_pc; o[11] = (byte)(z80main_cpu.kh_prev_pc >> 8);
    o[12] = (byte)z80sub_cpu.kh_prev_pc; o[13] = (byte)(z80sub_cpu.kh_prev_pc >> 8);
    return 14;
}
KH88_EXPORT void kh88_ext_set(const unsigned char *o, int n)
{
    kh88_read_left = 0; z80main_cpu.kh_prev_pc = z80sub_cpu.kh_prev_pc = 0;
    if (!o || n < 14) return;
    kh88_read_left = o[0] | (o[1] << 8);
    if (kh88_read_left > 256) kh88_read_left = 0;
    kh88_read_ret = (word)(o[4] | (o[5] << 8)); kh88_read_sp = (word)(o[6] | (o[7] << 8)); kh88_read_flags = o[8];
    if (o[9] && main_rom[0x369A] == 0xC3) kh88_seek_code();
    z80main_cpu.kh_prev_pc = (word)(o[10] | (o[11] << 8)); z80sub_cpu.kh_prev_pc = (word)(o[12] | (o[13] << 8));
}

/* K-403: per-game KANJI1 contents. The ROM loaded at init is kept so the next game gets it back. */
KH88_EXPORT int kh88_set_kanji1(const unsigned char *rom)
{
    static unsigned char *orig = NULL;
    if (!kanji_rom) return 0;
    if (!orig) {
        orig = (unsigned char *)malloc(0x20000);
        if (!orig) return 0;
        memcpy(orig, kanji_rom[0][0], 0x20000);
    }
    memcpy(kanji_rom[0][0], rom ? rom : orig, 0x20000);
    return 1;
}

KH88_EXPORT unsigned kh88_main_pc(void)
{
    return z80main_cpu.PC.W;
}

KH88_EXPORT unsigned kh88_frame_count(void)
{
    return kh88_frame_counter;
}

/* states since vsync, scaled to 0..65535 across one frame */
unsigned kh88_frame_pos(void)
{
    long long cur = (long long)state_of_cpu + (long long)z80main_cpu.state0;
    unsigned p;
    if (cur < 0) cur = 0;
    if (state_of_vsync <= 0) return 0;
    p = (unsigned)(cur * 65535LL / (long long)state_of_vsync);
    return (p > 65535u) ? 65535u : p;
}
