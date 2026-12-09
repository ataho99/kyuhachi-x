#pragma once
/* kh_g01_overlay_c.h -- K-029c (K-029 kh_g01_overlay_b.h 적용본. K-029 폴더 원본은 그대로 둔다).
 * K-029b 대비 변경:
 *  ① G05 2게임 추가 (K-030b: G01과 같은 세로 규칙. G05_글자표.tsv도 cx16~40 x cy33~126, 번호=(cx-16)*94+(cy-33)).
 *  ② y 식 유지: y = cy*16+j (K-029b 수정 그대로. 근거: bmp 셀 idx = cy*128+cx).
 *  ③ get_glyph_for_overlay 빌드 바인딩 (K-029b [미확인] 해소): 메뉴 한글 FONTX2 g_db(16x16)에서 가져온다.
 * 호출 순서: font_load 뒤 g_db 준비 → 훅에서 get_glyph 확보 → overlay_apply → 캐시 사본 기록 → font= 치환.
 * 실패(원본 읽기 실패·크기 다름·g_db 미준비)하면 원본 경로 그대로.
 */
#include <stdint.h>
#include <stddef.h>
#include <cstdio>
#include <string>
#include <vector>

namespace g01ov {

static const int CX0 = 16, CX1 = 40, CY0 = 33, CY1 = 126; /* 범위 */
static const size_t BMP_SIZE = 524350, BMP_OFF = 62, STRIDE = 256;

/* 번호->SJIS 코드. cp2code와 같은 변환: KS(EUC-KR B0A1~C8FE순 2350자)->JIS 구점->SJIS.
 * a = 0xB0+(n/94), b = 0xA1+(n%94) -> ku=(a-0xA0)+0x20 ... jis2sjis와 동일. */
static unsigned code_of_no(int no) {
    unsigned a = 0xB0u + (unsigned)(no / 94), b = 0xA1u + (unsigned)(no % 94);
    int j1 = (int)(a - 0xA0) + 0x20, j2 = (int)(b - 0xA0) + 0x20;
    int s1 = ((j1 - 0x21) >> 1) + 0x81; if (s1 > 0x9F) s1 += 0x40;
    int s2; if (j1 & 1) { s2 = j2 + 0x1F; if (s2 >= 0x7F) s2++; } else s2 = j2 + 0x7E;
    return (unsigned)((s1 << 8) | s2);
}

/* 우리 글자 16x16 글리프 1개를 가져온다. get_glyph(code)->32B, 빈칸이면 NULL.
 * K-029c 바인딩: ① 메뉴 한글 FONTX2 g_db(kyuhachi_font.fnt, 16x16 32B). */
typedef const uint8_t * (*glyph_fn)(unsigned code);

/* bmp 메모리 내 G01/G05 2350칸 오버레이. 반환=실제 덮은 칸 수. 원본 파일은 건드리지 않는다.
 * K-029b 수정 유지: y=cy*16+j (구 식 (cy+32)*16+j 는 뒷쪽 칸을 bmp 밖으로 보냄). */
static int overlay_apply(std::vector<uint8_t> & bmp, glyph_fn get_glyph) {
    if (bmp.size() != BMP_SIZE || !get_glyph) return -1;
    int done = 0;
    for (int cx = CX0; cx <= CX1; cx++) {
        for (int cy = CY0; cy <= CY1; cy++) {
            int no = (cx - 16) * 94 + (cy - 33); /* 0~2349 */
            const uint8_t * g = get_glyph(code_of_no(no));
            if (!g) continue;
            int any = 0; for (int k = 0; k < 32; k++) any |= g[k];
            if (!any) continue; /* 빈 글리프면 원본 칸 유지 */
            for (int j = 0; j < 16; j++) for (int i = 0; i < 16; i++) {
                int x = cx * 16 + i, y = cy * 16 + j, ry = 2047 - y; /* K-029b: y=cy*16 */
                size_t o = BMP_OFF + (size_t)ry * STRIDE + (size_t)(x >> 3);
                uint8_t m = (uint8_t)(0x80 >> (x & 7));
                if ((g[j * 2 + (i >> 3)] >> (7 - (i & 7))) & 1) bmp[o] &= (uint8_t)~m; /* 잉크 */
                else bmp[o] |= m; /* 바탕 */
            }
            done++;
        }
    }
    return done; /* 정상=2350 중 글리프 있는 칸 수 (FONTX2 한글 완비면 2350) */
}

/* ---- 경로·묶음 판정 (main_core.h 훅에서 쓴다) ---- */

/* 경로 -> 비교 키: 디렉토리·확장자 제거 + ASCII 소문자 (DB 규칙: 확장자 제외·대소문자 무시). */
static std::string base_key(const std::string & p) {
    size_t s = p.find_last_of("\\/:");
    std::string b = (s == std::string::npos) ? p : p.substr(s + 1);
    size_t d = b.find_last_of('.');
    if (d != std::string::npos) b = b.substr(0, d);
    for (size_t i = 0; i < b.size(); i++)
        if (b[i] >= 'A' && b[i] <= 'Z') b[i] = (char)(b[i] - 'A' + 'a');
    return b;
}

/* G01 묶음(같은 2350칸 표) 37게임 + G05 2게임 = 39게임. DB=game_batch_db_c.tsv.
 * G05 근거(K-030b): 25열 전부 밀림 0에서 최대 r=0.5372~0.8491, 25/25열 관측최대>섞기1000번최대.
 * G05_글자표.tsv도 G01과 같은 세로 규칙(cx16~40 x cy33~126, 번호=(cx-16)*94+(cy-33)) → 같은 표로 묶음.
 * G03·G04 근거 수치(오프셋차이.tsv): G04 자만 0·최다만 23(cy127) → G04 = G01 - cy127 23칸 = 오버레이 2350칸과 일치.
 * G03 자만 1005·최다만 0 → G01 전체 포함 + 1005 추가. 같은 2350칸은 공유하므로 같은 표로 묶음. */
static bool is_g01_family_key(const std::string & key) {
    static const char * const T[] = {
        /* G01 30 */
        "ambivalenz - niritsu haihan (kr)", "doukyuusei 2 (k_v0.71)",
        "dragon knight 4 (kr)", "dragon knight iii (kr)", "eimmy to yobanaide (kr)",
        "es no houteishiki (k-v0.7)", "etsuraku no gakuen (k_v0.5)", "eve burst error (v0.9)",
        "hana no kioku dai-2-shou (kr-v0.7)", "henshin ring (kr)",
        "hoshi no suna monogatari 2 (uncensored) (kr)", "jealousy (kr)",
        "kawarazakike no ichizoku (kr)", "kono yo no hate de koi o utau shoujo yu-no (k_v1.1.2)",
        "kuro no danshou - the literary fragment (k-v0.7)", "love escalator (kr)",
        "mugen yasoukyoku (kr)", "nonomura byouin no hitobito (kr)", "princess maker 2 (kr)",
        "rinkan gakkou", "ryouki no ori (kr-v0.7-261116)",
        "ryouki no ori dai-2-shou - the vengeful days (kr-v0.7-261116)",
        "sayonara no mukougawa", "steam heart's (kr)", "steam heart's (kr-r5)",
        "trigger (kr)", "trigger 2 (kr)", "ura mansion hakkin", "ushinawareta rakuen (kr)",
        "xenon - mugen no shitai (k_0.5)",
        /* G03 4 (원묶음 G03) */
        "himitsu no hanazono [set 1] (disk a-kr)", "himitsu no hanazono [set 1] (disk b-kr)",
        "himitsu no hanazono [set 1] (disk c-kr)", "himitsu no hanazono",
        /* G04 3 (원묶음 G04) */
        "progenitor (kr)", "round_warrior (kr)", "rusty (kr)",
        /* G05 2 (원묶음 G05, K-029c 추가) */
        "fermion (k v0.7)", "kurutta kajitsu (korea v0.8)",
        /* K-051 5 (G08/G09/G10/G11/G12) */
        "hana no kioku",
        "kairaku no okite - aoi taiken (kr v05m)",
        "koukan nikki (kr-v6.4.1)", "koukan nikki ii (kr-r2)",
        "necronomicon (kr)",
        /* K-041R-s4b 실배포 -Font- 변형 3줄 (근거=s4 시험 실파일명) */
        "kairaku no okite - aoi taiken (kr-font-v05m)",
        "koukan nikki (kr-font-v6.4.1)", "koukan nikki ii (kr-font-r2)",
    };
    for (size_t i = 0; i < sizeof(T) / sizeof(T[0]); i++) if (key == T[i]) return true;
    return false;
}

/* FNV-1a 32비트 (캐시 파일명 해시용). */
static uint32_t fnv1a_32(const uint8_t * p, size_t n) {
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < n; i++) { h ^= p[i]; h *= 16777619u; }
    return h;
}

/* 캐시 복사본 경로 규칙: <savedir>\_krpatch\<원본베이스>_<fnv1a8>.bmp
 * 해시 입력=원본 전체 경로 바이트 + 파일 크기 4B → 같은 이름 다른 파일 충돌 방지.
 * 폴더는 gApp.savedir 흐름(_layoutB와 같은 방식: savedir + "\_krpatch"). 파일명 금지문자 치환. */
static std::string cache_path_for(const std::string & savedir, const std::string & orig, size_t fsize) {
    size_t s = orig.find_last_of("\\/:");
    std::string b = (s == std::string::npos) ? orig : orig.substr(s + 1);
    size_t d = b.find_last_of('.');
    if (d != std::string::npos) b = b.substr(0, d);
    for (size_t i = 0; i < b.size(); i++) {
        char c = b[i];
        if (c == '\\' || c == '/' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|' ) b[i] = '_';
    }
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < orig.size(); i++) { h ^= (uint8_t)orig[i]; h *= 16777619u; }
    for (int i = 0; i < 4; i++) { h ^= (uint8_t)((fsize >> (i * 8)) & 0xFF); h *= 16777619u; }
    char hx[16]; snprintf(hx, sizeof hx, "%08x", h);
    return savedir + "\\_krpatch\\" + b + "_" + hx + ".bmp";
}

} /* namespace g01ov */

/* K-029c 빌드 바인딩 (K-029b [미확인] 해소): 메뉴 한글 FONTX2(kyuhachi_font.fnt, 16x16)와 같은 파일을
 * 전용 FontX로 직접 읽는다. headless에서는 UI 글꼴 로드(gh_font_init, main_setup.h:173)가 돌지 않아
 * g_db가 비어 있으므로(2차 시험 0칸 확인) g_db를 쓰지 않는다. 경로는 훅이 g_ovfont_dir에 준다. */
struct OvFont {
    ov::FontX fx; bool tried = false;
    const uint8_t * get(const std::string & exedir, unsigned code) {
        if (!tried) {
            tried = true;
            const std::string c[2] = { exedir + "\\res\\fonts\\kyuhachi_font.fnt", exedir + "\\kyuhachi_font.fnt" };
            for (int q = 0; q < 2 && !fx.ok; q++) fx.load(c[q]);
        }
        if (!fx.ok || fx.w != 16 || fx.h != 16) return NULL;
        return fx.glyph(code);
    }
};
static OvFont g_ovfont; static std::string g_ovfont_dir;
static const uint8_t * get_glyph_for_overlay(unsigned code) {
    if (g_ovfont_dir.empty()) return NULL;
    return g_ovfont.get(g_ovfont_dir, code);
}
