#pragma once
/* kh_g02_overlay_c.h -- K-041R-s4 (K-052): G02 12게임 별도 묶음 오버레이 (K030i 2068칸 표).
 * G01 DB(kh_g01_overlay_c.h)에 섞지 않는다. G07/G14 제외. K-051c 내장 9 미접촉.
 * 표: 배치\G02_글자표_K030i.tsv (cy,cx)->KS, cx19-40 x cy33-126 = 2068칸.
 * 번호->SJIS 변환은 G01과 동일: KS(EUC-KR B0A1~C8FE순 2350자)->JIS 구점->SJIS.
 * 픽셀식 동일: x=cx*16+i, y=cy*16+j, ry=2047-y, BMP 524350B/STRIDE 256.
 * 규칙(K-069c 정정): cx19~43 x cy33~126 =2350칸, idx<2337: no=idx+idx/188+((idx%188)>=63?1:0), idx>=2337: no=63+189*(idx-2337) (43열 cy114~126에 빠진 13자, K030i 표 폐기).
 */
#include <stdint.h>
#include <stddef.h>
#include <cstdio>
#include <string>
#include <vector>

namespace g02ov {

static const int CX0 = 19, CX1 = 43, CY0 = 33, CY1 = 126;
static const size_t BMP_SIZE = 524350, BMP_OFF = 62, STRIDE = 256;

static unsigned code_of_no(int no) {
    unsigned a = 0xB0u + (unsigned)(no / 94), b = 0xA1u + (unsigned)(no % 94);
    int j1 = (int)(a - 0xA0) + 0x20, j2 = (int)(b - 0xA0) + 0x20;
    int s1 = ((j1 - 0x21) >> 1) + 0x81; if (s1 > 0x9F) s1 += 0x40;
    int s2; if (j1 & 1) { s2 = j2 + 0x1F; if (s2 >= 0x7F) s2++; } else s2 = j2 + 0x7E;
    return (unsigned)((s1 << 8) | s2);
}

typedef const uint8_t * (*glyph_fn)(unsigned code);

/* K-069c 정정: K030i 표 폐기, idx<2337: no=idx+idx/188+((idx%188)>=63?1:0), idx>=2337: no=63+189*(idx-2337) */

/* bmp 메모리 내 G02 2068칸 오버레이. 반환=실제 덮은 칸 수. 원본 파일은 건드리지 않는다. */
static int overlay_apply(std::vector<uint8_t> & bmp, glyph_fn get_glyph) {
    if (bmp.size() != BMP_SIZE || !get_glyph) return -1;
    int done = 0;
    for (int cx = CX0; cx <= CX1; cx++) {
        for (int cy = CY0; cy <= CY1; cy++) {
            int idx = (cx - 19) * 94 + (cy - 33); /* 0~2349 */
            int no = (idx < 2337) ? (idx + idx / 188 + ((idx % 188) >= 63 ? 1 : 0)) : (63 + 189 * (idx - 2337)); /* K-069c 정정: KS 번호 */
            const uint8_t * g = get_glyph(code_of_no(no));
            if (!g) continue;
            int any = 0; for (int k = 0; k < 32; k++) any |= g[k];
            if (!any) continue;
            for (int j = 0; j < 16; j++) for (int i = 0; i < 16; i++) {
                int x = cx * 16 + i, y = cy * 16 + j, ry = 2047 - y;
                size_t o = BMP_OFF + (size_t)ry * STRIDE + (size_t)(x >> 3);
                uint8_t m = (uint8_t)(0x80 >> (x & 7));
                if ((g[j * 2 + (i >> 3)] >> (7 - (i & 7))) & 1) bmp[o] &= (uint8_t)~m;
                else bmp[o] |= m;
            }
            done++;
        }
    }
    return done;
}

/* 경로 -> 비교 키: 디렉토리·확장자 제거 + ASCII 소문자 (G01 DB 규칙과 동일). */
static std::string base_key(const std::string & p) {
    size_t s = p.find_last_of("\\/:");
    std::string b = (s == std::string::npos) ? p : p.substr(s + 1);
    size_t d = b.find_last_of('.');
    if (d != std::string::npos) b = b.substr(0, d);
    for (size_t i = 0; i < b.size(); i++)
        if (b[i] >= 'A' && b[i] <= 'Z') b[i] = (char)(b[i] - 'A' + 'a');
    return b;
}

/* G02 묶음 12게임 (K030i 표 공유): 눈 판정 OK 9 + G06 2 + G13 1. G01 DB에 없음.
 * K-063d(2026-12-08 대장 결정): 통째로 끔 — K030i 글자표 오식별로 대사가 깨짐(K-063). 짝 bmp 그대로 쓴다.
 * 표를 다시 만들어(K-069) 눈 판정을 통과하면 KH_G02_OVERLAY 를 1 로. 목록은 남겨 둔다. */
#ifndef KH_G02_OVERLAY
#define KH_G02_OVERLAY 1
#endif
static bool is_g02_family_key(const std::string & key) {
    if (!KH_G02_OVERLAY) return false;
    static const char * const T[] = {
        /* 눈 판정 OK 9 (G02) */
        "angel halo (kr)",
        "ankoku sennen oukoku - magical cubic (kr)",
        "elle (kr)",
        "horny sweeper 2 (kr)",
        "jack - haitoku no megami (kr)",
        "kankin (kr)",
        "marble cooking (kr)",
        "seiki - ryoujoku no kamen (kr)",
        "susume! choujou genshou kenkyuubu!! (kr)",
        /* G06 2 + G13 1 (K-051: G01 부적합·G02 적합, G01 표기 폐기하고 G02로) */
        "shangrlia 2 (kr)",
        "splush wave (red-eye uncensored) (kr)",
        "pia carrot e youkoso!! (kr)",
    };
    for (size_t i = 0; i < sizeof(T) / sizeof(T[0]); i++) if (key == T[i]) return true;
    return false;
}

} /* namespace g02ov */
