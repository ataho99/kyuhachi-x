// kh_prof.h — 원본 파일 구조 기반 자동 프로필 + game.ini 덮어쓰기 + 게임 DB(sha1 → 작품). (#230/#237)
// 헤더만으로 형식을 판별한다(확장자 무시). 호스트(Windows)·시험 도구(Linux) 공용. 원본은 읽기만 한다.
#pragma once
#include "settings/kh_machines.h"
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <string>
#include <vector>
#include <map>
#include <algorithm>
#include <set>
#include "settings/kh_tr.h"

namespace prof {

/* ---------------------------------------------------------------- SHA-1 */
/* K-187: HW 가속. prof::Sha1 에 x86 SHA-NI(aarch64는 ARMv8 SHA1) 경로를 넣고,
 * 실행 중 CPU 검사로 고른다(없는 기기에서 죽지 않음: 기능 없음·자체시험 실패 → 스칼라).
 * 결과 값은 스칼라와 완전히 같다(전환은 블록 함수 선택만, 패딩·API 불변).
 * 강제: 환경변수 KH_SHA1=scalar(가속 끔) · =hw(가속 선호, 그래도 기능·자체시험 통과 때만). */
#if defined(_M_X64) || defined(_M_IX86)
#define KH_SHA1_HW_X86 1
#include <immintrin.h>
#if defined(_MSC_VER)
#include <intrin.h>
#else
#include <cpuid.h>
#endif
#elif (defined(__x86_64__) || defined(__i386__)) && defined(__SHA__) && defined(__SSSE3__)
#define KH_SHA1_HW_X86 1
#include <immintrin.h>
#if defined(__GNUC__) || defined(__clang__)
#include <cpuid.h>
#endif
#endif
#if (defined(__aarch64__) || defined(_M_ARM64)) && defined(__has_include)
#if __has_include(<arm_neon.h>)
#include <arm_neon.h>
#define KH_SHA1_HW_ARM 1
#endif
#endif
#if defined(__linux__) && defined(KH_SHA1_HW_ARM)
#include <sys/auxv.h>
#endif
/* 실행 중 CPU 검사: 0 스칼라 · 1 x86 SHA-NI · 2 ARMv8 SHA1.
 * KH_SHA1=scalar → 항상 0 · =hw → 가속 선호(그래도 기능·자체시험 통과 때만).
 * 없는 기기에서 죽지 않게 HW는 기능 플래그 + "abc" 자체시험을 둘 다 통과해야 쓴다. */
inline int sha1_x86_feat(void) {
#ifdef KH_SHA1_HW_X86
#if defined(_MSC_VER)
    int cpu[4]; __cpuidex(cpu, 7, 0); return (cpu[1] & (1 << 29)) != 0;
#elif defined(__GNUC__) || defined(__clang__)
    unsigned a, b, c, d; if (!__get_cpuid_count(7, 0, &a, &b, &c, &d)) return 0; return (b & (1u << 29)) != 0;
#else
    return 0;
#endif
#else
    return 0;
#endif
}
inline int sha1_arm_feat(void) {
#ifdef KH_SHA1_HW_ARM
#if defined(__linux__) || defined(__ANDROID__)
#ifdef HWCAP_SHA1
    return (getauxval(AT_HWCAP) & HWCAP_SHA1) != 0;
#else
    return 0;
#endif
#elif defined(_WIN32)
#ifndef PF_ARM_V8_CRYPTO_INSTRUCTIONS_AVAILABLE
#define PF_ARM_V8_CRYPTO_INSTRUCTIONS_AVAILABLE 30
#endif
    extern int __stdcall IsProcessorFeaturePresent(unsigned long);
    return IsProcessorFeaturePresent(PF_ARM_V8_CRYPTO_INSTRUCTIONS_AVAILABLE) != 0;
#else
    return 0;
#endif
#else
    return 0;
#endif
}
struct Sha1 {
    uint32_t h[5]; uint64_t len; uint8_t buf[64]; size_t bl;
    Sha1() { h[0] = 0x67452301; h[1] = 0xEFCDAB89; h[2] = 0x98BADCFE; h[3] = 0x10325476; h[4] = 0xC3D2E1F0; len = 0; bl = 0; }
    static uint32_t rol(uint32_t v, int s) { return (v << s) | (v >> (32 - s)); }
    void blk_scalar(const uint8_t * p) {
        uint32_t w[80];
        for (int i = 0; i < 16; i++) w[i] = ((uint32_t)p[i * 4] << 24) | ((uint32_t)p[i * 4 + 1] << 16) | ((uint32_t)p[i * 4 + 2] << 8) | p[i * 4 + 3];
        for (int i = 16; i < 80; i++) w[i] = rol(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
        uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4];
        for (int i = 0; i < 80; i++) {
            uint32_t f, k;
            if (i < 20) { f = (b & c) | (~b & d); k = 0x5A827999; } else if (i < 40) { f = b ^ c ^ d; k = 0x6ED9EBA1; }
            else if (i < 60) { f = (b & c) | (b & d) | (c & d); k = 0x8F1BBCDC; } else { f = b ^ c ^ d; k = 0xCA62C1D6; }
            uint32_t t = rol(a, 5) + f + e + k + w[i]; e = d; d = c; c = rol(b, 30); b = a; a = t;
        }
        h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e;
    }
#ifdef KH_SHA1_HW_X86
    /* x86 SHA-NI 전체 HW (스케줄 msg1/msg2 + 라운드 rnds4 + E갱신 nexte).
     * 규격(전수 대조로 확정): msg {W0 high..W3 low}(W0 high) · E high ·
     * E갱신 = nexte(abcd갱신전, zero) (E_{i+4} = ROL(A_i,30) 증명) · 로드 풀바이트반전. */
    void blk_hw_x86(const uint8_t * p) {
        const __m128i bs = _mm_setr_epi8(15, 14, 13, 12, 11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1, 0);
        const __m128i zero = _mm_setzero_si128();
        __m128i abcd = _mm_set_epi32((int)h[0], (int)h[1], (int)h[2], (int)h[3]);
        __m128i e = _mm_set_epi32((int)h[4], 0, 0, 0);
        __m128i M[20];
        M[0] = _mm_shuffle_epi8(_mm_loadu_si128((const __m128i *)(p + 0)), bs);
        M[1] = _mm_shuffle_epi8(_mm_loadu_si128((const __m128i *)(p + 16)), bs);
        M[2] = _mm_shuffle_epi8(_mm_loadu_si128((const __m128i *)(p + 32)), bs);
        M[3] = _mm_shuffle_epi8(_mm_loadu_si128((const __m128i *)(p + 48)), bs);
        for (int k = 4; k < 20; k++) M[k] = _mm_sha1msg2_epu32(_mm_xor_si128(_mm_sha1msg1_epu32(M[k - 4], M[k - 3]), M[k - 2]), M[k - 1]);
#define K187_G(func, m) do { \
            __m128i ee = _mm_add_epi32((m), e); \
            e = _mm_sha1nexte_epu32(abcd, zero); \
            abcd = _mm_sha1rnds4_epu32(abcd, ee, func); \
        } while (0)
        K187_G(0, M[0]); K187_G(0, M[1]); K187_G(0, M[2]); K187_G(0, M[3]); K187_G(0, M[4]);
        K187_G(1, M[5]); K187_G(1, M[6]); K187_G(1, M[7]); K187_G(1, M[8]); K187_G(1, M[9]);
        K187_G(2, M[10]); K187_G(2, M[11]); K187_G(2, M[12]); K187_G(2, M[13]); K187_G(2, M[14]);
        K187_G(3, M[15]); K187_G(3, M[16]); K187_G(3, M[17]); K187_G(3, M[18]); K187_G(3, M[19]);
#undef K187_G
        uint32_t o[4]; _mm_storeu_si128((__m128i *)o, abcd);
        uint32_t q[4]; _mm_storeu_si128((__m128i *)q, e);
        h[0] += o[3]; h[1] += o[2]; h[2] += o[1]; h[3] += o[0]; h[4] += q[3];
    }
#endif
#ifdef KH_SHA1_HW_ARM
    /* ARMv8 SHA1 (aarch64). lane0 = A·W0 규격, E갱신 = ROL(갱신전 A,30).
     * 실기 미검증 대비: 최초 1회 자체시험("abc")을 통과해야만 쓴다(실패 → 스칼라). */
#if defined(__clang__) && defined(__aarch64__)
#define KH_SHA1_ARM_ATTR __attribute__((target("+sha2")))
#else
#define KH_SHA1_ARM_ATTR
#endif
    void blk_hw_arm(const uint8_t * p) KH_SHA1_ARM_ATTR {
        uint32x4_t abcd = vld1q_u32(h);   /* lane0=A */
        uint32_t e = h[4];
        uint32x4_t m0 = vreinterpretq_u32_u8(vrev32q_u8(vld1q_u8(p + 0)));
        uint32x4_t m1 = vreinterpretq_u32_u8(vrev32q_u8(vld1q_u8(p + 16)));
        uint32x4_t m2 = vreinterpretq_u32_u8(vrev32q_u8(vld1q_u8(p + 32)));
        uint32x4_t m3 = vreinterpretq_u32_u8(vrev32q_u8(vld1q_u8(p + 48)));
#define K187_R(func, m, k) do { \
            uint32_t en = vsha1h_u32(vgetq_lane_u32(abcd, 0)); \
            uint32x4_t mm = vaddq_u32((m), vdupq_n_u32((uint32_t)(k))); /* K-199: K 는 네 칸 모두에 */ \
            abcd = func(abcd, e, mm); \
            e = en; \
        } while (0)
#define K187_S(d, a, b, c, dd) (d) = vsha1su1q_u32(vsha1su0q_u32((a), (b), (c)), (dd))
        K187_R(vsha1cq_u32, m0, 0x5A827999u); K187_S(m0, m0, m1, m2, m3);   /* M4 */
        K187_R(vsha1cq_u32, m1, 0x5A827999u); K187_S(m1, m1, m2, m3, m0);   /* M5 */
        K187_R(vsha1cq_u32, m2, 0x5A827999u); K187_S(m2, m2, m3, m0, m1);   /* M6 */
        K187_R(vsha1cq_u32, m3, 0x5A827999u); K187_S(m3, m3, m0, m1, m2);   /* M7 */
        K187_R(vsha1cq_u32, m0, 0x5A827999u); K187_S(m0, m0, m1, m2, m3);   /* M8 */
        K187_R(vsha1pq_u32, m1, 0x6ED9EBA1u); K187_S(m1, m1, m2, m3, m0);   /* M9 */
        K187_R(vsha1pq_u32, m2, 0x6ED9EBA1u); K187_S(m2, m2, m3, m0, m1);   /* M10 */
        K187_R(vsha1pq_u32, m3, 0x6ED9EBA1u); K187_S(m3, m3, m0, m1, m2);   /* M11 */
        K187_R(vsha1pq_u32, m0, 0x6ED9EBA1u); K187_S(m0, m0, m1, m2, m3);   /* M12 */
        K187_R(vsha1pq_u32, m1, 0x6ED9EBA1u); K187_S(m1, m1, m2, m3, m0);   /* M13 */
        K187_R(vsha1mq_u32, m2, 0x8F1BBCDCu); K187_S(m2, m2, m3, m0, m1);   /* M14 */
        K187_R(vsha1mq_u32, m3, 0x8F1BBCDCu); K187_S(m3, m3, m0, m1, m2);   /* M15 */
        K187_R(vsha1mq_u32, m0, 0x8F1BBCDCu); K187_S(m0, m0, m1, m2, m3);   /* M16 */
        K187_R(vsha1mq_u32, m1, 0x8F1BBCDCu); K187_S(m1, m1, m2, m3, m0);   /* M17 */
        K187_R(vsha1mq_u32, m2, 0x8F1BBCDCu); K187_S(m2, m2, m3, m0, m1);   /* M18 */
        K187_R(vsha1pq_u32, m3, 0xCA62C1D6u); K187_S(m3, m3, m0, m1, m2);   /* M19 */
        K187_R(vsha1pq_u32, m0, 0xCA62C1D6u);
        K187_R(vsha1pq_u32, m1, 0xCA62C1D6u);
        K187_R(vsha1pq_u32, m2, 0xCA62C1D6u);
        K187_R(vsha1pq_u32, m3, 0xCA62C1D6u);
#undef K187_S
#undef K187_R
        uint32_t o[4]; vst1q_u32(o, abcd);
        h[0] += o[0]; h[1] += o[1]; h[2] += o[2]; h[3] += o[3]; h[4] += e;
    }
#endif
    void blk(const uint8_t * p) {
        int m = use_hw();
        if (m == 1) {
#ifdef KH_SHA1_HW_X86
            blk_hw_x86(p); return;
#endif
        } else if (m == 2) {
#ifdef KH_SHA1_HW_ARM
            blk_hw_arm(p); return;
#endif
        }
        blk_scalar(p);
    }
    void add(const uint8_t * p, size_t n) {
        len += n;
        while (n) { size_t t = std::min(n, (size_t)64 - bl); memcpy(buf + bl, p, t); bl += t; p += t; n -= t; if (bl == 64) { blk(buf); bl = 0; } }
    }
    std::string hex() {
        uint64_t bits = len * 8; uint8_t pad = 0x80; add(&pad, 1); uint8_t z = 0; while (bl != 56) add(&z, 1);
        uint8_t lb[8]; for (int i = 0; i < 8; i++) lb[i] = (uint8_t)(bits >> (56 - 8 * i)); add(lb, 8);
        char o[41]; for (int i = 0; i < 5; i++) snprintf(o + i * 8, 9, "%08x", h[i]); return std::string(o, 40);
    }
    /* HW 자체시험("abc" 한 블록): 통과해야만 HW를 쓴다. 실패·미지원 → 스칼라(값은 항상 같음). */
    static bool hw_selftest_ok(int m) {
        uint8_t b[64]; memset(b, 0, sizeof b); b[0] = 'a'; b[1] = 'b'; b[2] = 'c'; b[3] = 0x80; b[63] = 0x18;
        Sha1 s;
        if (m == 1) {
#ifdef KH_SHA1_HW_X86
            s.blk_hw_x86(b);
#else
            return false;
#endif
        } else if (m == 2) {
#ifdef KH_SHA1_HW_ARM
            s.blk_hw_arm(b);
#else
            return false;
#endif
        } else return false;
        return s.h[0] == 0xa9993e36u && s.h[1] == 0x4706816au && s.h[2] == 0xba3e2571u && s.h[3] == 0x7850c26cu && s.h[4] == 0x9cd0d89du;
    }
    /* 0 스칼라 · 1 x86 SHA-NI · 2 ARMv8 SHA1 (최초 1회 판정, 이후 고정). */
    static int use_hw() {
        static int v = -2;
        if (v != -2) return v;
        v = 0;
        const char *e = getenv("KH_SHA1");
        if (e && (!strcmp(e, "0") || !strcmp(e, "scalar") || !strcmp(e, "off") || !strcmp(e, "no"))) return v;
        int want = 0;
#ifdef KH_SHA1_HW_X86
        if (sha1_x86_feat()) want = 1;
#endif
#ifdef KH_SHA1_HW_ARM
        if (!want && sha1_arm_feat()) want = 2;
#endif
        if (want && hw_selftest_ok(want)) v = want;
        return v;
    }
    static const char *use_hw_name() { int m = use_hw(); return m == 1 ? "sha-ni" : m == 2 ? "arm-sha1" : "scalar"; }
};
inline std::string sha1_file(const std::string & path) {
    FILE * f = fopen(path.c_str(), "rb"); if (!f) return "";
    Sha1 s; std::vector<uint8_t> b(1 << 20); size_t n;
    while ((n = fread(&b[0], 1, b.size(), f)) > 0) s.add(&b[0], n);
    fclose(f); return s.hex();
}

/* ---------------------------------------------------------------- 형식 판별 */
enum Fmt { F_UNKNOWN = 0, F_FDI, F_HDI, F_NHD, F_D88, F_NFD0, F_NFD1, F_TD0, F_RAWFD, F_RAWHD, F_VHD, F_ISO, F_DIM, F_NOTIMG };
struct Support { Fmt f; const char * name; const char * exts; const char * how; };
/* DOSBox-X(PC-98) 가 읽는 형식 표 — how: 호스트 지원 상태(실측 근거: 링크 객체 bios_disk.obj 만 포함) */
static const Support g_table[] = {
    { F_FDI,   "FDI",       ".fdi",            "지원(imageDisk 헤더 해석: 0x20 헤더, 섹터크기/섹터/면/실린더)" },
    { F_HDI,   "HDI",       ".hdi",            "지원(imageDisk, HDD 헤더 0x1000)" },
    { F_NHD,   "NHD (T98HDDIMAGE.R0)", ".nhd", "지원(imageDisk)" },
    { F_RAWFD, "HDM/IMG/IMA/XDF/DSK(원시 FD)", ".hdm .img .ima .xdf .dsk", "지원(크기로 지오메트리: 1261568=2HD 77x2x8x1024, 737280=2DD, 1228800/1474560)" },
    { F_RAWHD, "HDD/IMG(원시 HD)", ".hdd .img", "지원(imageDisk, 크기로 추정 - 지오메트리 불명확하면 game.ini 로 지정)" },
    { F_D88,   "D88/D77/88D", ".d88 .d77 .88d .98d", "지원(r017 링크: imageDiskD88, 헤더로 판별 - 확장자 무관)" },
    { F_NFD0,  "NFD r0",    ".nfd",            "지원(r017 링크: imageDiskNFD revision 0)" },
    { F_NFD1,  "NFD r1",    ".nfd",            "지원(r017 링크: imageDiskNFD revision 1, DOSBox-X 도 부분 지원)" },
    { F_TD0,   "TD0 (TeleDisk)", ".td0",       "미링크(imagedisk_teledisk.cpp)" },
    { F_VHD,   "VHD",       ".vhd",            "미링크(bios_vhd.cpp)" },
    { F_ISO,   "ISO/CD (CD001)", ".iso .cue .ccd .img", "CD - 부팅 불가/설치 전용(지시 #237)" },
    { F_DIM,   "DIM(X68k)", ".dim",            "PC-98 용 아님(참고)" },
};
inline const char * fmt_name(Fmt f) { for (auto & s : g_table) if (s.f == f) return s.name; return f == F_NOTIMG ? khtr::tr("이미지 아님") : khtr::tr("알 수 없음"); }
inline const char * fmt_how(Fmt f) { for (auto & s : g_table) if (s.f == f) return s.how; return ""; }
inline bool fmt_supported(Fmt f) { return f == F_FDI || f == F_HDI || f == F_NHD || f == F_RAWFD || f == F_RAWHD || f == F_D88 || f == F_NFD0 || f == F_NFD1; }   /* r017: D88/NFD 링크 (imagedisk_d88/nfd.obj) */

struct ImgInfo {
    std::string path, base, sha1;
    uint64_t size = 0;
    Fmt fmt = F_UNKNOWN;
    bool hdd = false;               // 하드(IDE/SCSI) 로 붙일 것인가
    uint32_t cyl = 0, heads = 0, sect = 0, ssize = 0; // 알면 채움
    uint32_t hdr = 0;               // 헤더 바이트 수
    bool boot_ok = false;           // 첫 섹터 비어있지 않음(부팅 가능 후보)
    bool ipl = false;               // IPL1 시그니처(HDD)
    std::string label;              // 첫 섹터 속 텍스트(디스크 이름 추정)
    uint64_t payload = 0;           // r017: 헤더를 뺀 원시 데이터 크기(FDI/HDI/NHD), 그 밖에는 파일 크기
    bool nosys_boot = false;        // t43: 부트섹터 문구가 「No system files / data disk」 — DOS 시스템 없는 FAT 디스크(스스로 부팅 못 함)
    bool has_sys = false;           // t40: FD 의 FAT 루트에 IO.SYS/MSDOS.SYS 가 있음(DOS 시스템 디스크)
    bool sheet = false;             // t40: .ccd/.cue 같은 CD 시트(이미지가 아니라 CD 이미지를 가리키는 글)
    std::string vlabel, exes;       // r017: FAT 루트의 볼륨 라벨 · 실행 파일 이름들(콤마, 대문자) — 변형 판정 증거
    std::string note;
    int media = -1;                 // K-359: D88 매체 바이트(0x1B): 0x00=2D(PC-88) 0x10=2DD 0x20=2HD — PC-88 자동 판별용
};

static inline uint32_t rd32(const uint8_t * p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24); }
static inline uint16_t rd16(const uint8_t * p) { return (uint16_t)(p[0] | (p[1] << 8)); }

inline bool pow2(uint32_t v) { return v && !(v & (v - 1)); }

inline ImgInfo probe_raw(const std::string & path) {
    ImgInfo r; r.path = path; r.payload = 0;
    size_t sl = path.find_last_of("/\\"); r.base = sl == std::string::npos ? path : path.substr(sl + 1);
    FILE * f = fopen(path.c_str(), "rb"); if (!f) { r.fmt = F_NOTIMG; r.note = "열 수 없음"; return r; }
    fseek(f, 0, SEEK_END); r.size = (uint64_t)ftell(f); fseek(f, 0, SEEK_SET);
    {   /* t40: .ccd/.cue = CD 시트. 머리를 읽지 않고 CD 로 표시 (같은 줄기의 .img/.bin 을 CD 로 묶는 근거) */
        std::string lb = r.base; for (auto & c : lb) c = (char)tolower((unsigned char)c); size_t dd = lb.find_last_of('.'); std::string ex = dd == std::string::npos ? std::string() : lb.substr(dd);
        if (ex == ".sub") { fclose(f); r.fmt = F_NOTIMG; r.note = "CD 서브채널(.sub) - 이미지 아님"; return r; }   /* t40: 크기가 512 배수면 HDD 로 오인하던 것 (s046) */
        if ((ex == ".ccd" || ex == ".cue") && r.size < (1u << 20)) { fclose(f); r.fmt = F_ISO; r.sheet = true; r.note = "CD 시트(" + ex + ")"; return r; }
    }
    std::vector<uint8_t> h(0x2000, 0); size_t hn = fread(&h[0], 1, h.size(), f); (void)hn;
    // ISO: "CD001" at 0x8001
    bool iso = false;
    if (r.size > 0x8006) { uint8_t t[6] = {0}; fseek(f, 0x8001, SEEK_SET); if (fread(t, 1, 5, f) == 5 && !memcmp(t, "CD001", 5)) iso = true; }
    // VHD footer "conectix"
    bool vhd = false;
    if (r.size >= 512) { uint8_t t[8] = {0}; fseek(f, (long)(r.size - 512), SEEK_SET); if (fread(t, 1, 8, f) == 8 && !memcmp(t, "conectix", 8)) vhd = true; }
    if (!memcmp(&h[0], "conectix", 8)) vhd = true;
    fclose(f);
    const uint8_t * p = &h[0];
    ImgInfo & o = r;
    if (!iso && r.size % 2352 == 0 && r.size >= 2352 * 300 && !memcmp(p, "\x00\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\x00", 12)) { o.fmt = F_ISO; o.note = "원시 CD 2352 (동기 패턴)"; return o; }
    if (iso) { o.fmt = F_ISO; o.note = "CD001"; return o; }
    if (!memcmp(p, "T98HDDIMAGE.R0\0", 15)) {
        o.fmt = F_NHD; o.hdd = true; o.hdr = rd32(p + 0x110); o.cyl = rd32(p + 0x114); o.heads = rd16(p + 0x118); o.sect = rd16(p + 0x11A); o.ssize = rd16(p + 0x11C);
        return o;
    }
    if (!memcmp(p, "T98FDDIMAGE.R0\0", 15)) { o.fmt = F_NFD0; o.hdr = rd32(p + 0x110); return o; }
    if (!memcmp(p, "T98FDDIMAGE.R1\0", 15)) { o.fmt = F_NFD1; return o; }
    if (!memcmp(p, "TD", 2) || !memcmp(p, "td", 2)) { if (p[2] != 0 || p[3] <= 0x30 || true) { if (p[4] >= 10 && p[4] <= 21) { o.fmt = F_TD0; return o; } } }
    if (vhd) { o.fmt = F_VHD; o.hdd = true; return o; }
    if (!memcmp(p, "DIFC HEADER", 11)) { o.fmt = F_DIM; return o; }
    // D88: 0x2B0 헤더, +0x1C = 디스크 전체 크기, +0x1B = 매체(0x00 2D, 0x10 2DD, 0x20 2HD, 0x30 1.2M, 0x40 1.44M)
    if (r.size > 0x2B0) {
        uint32_t dsz = rd32(p + 0x1C); uint8_t media = p[0x1B]; uint32_t t0 = rd32(p + 0x20);
        if (dsz <= r.size && dsz >= 0x2B0 && (media == 0x00 || media == 0x10 || media == 0x20 || media == 0x30 || media == 0x40) && t0 >= 0x2A0 && t0 < dsz && p[0x1A] != 0xFF) {
            // 트랙 표 0x20..0x2AF 는 전부 0 또는 [0x2B0, dsz) 안
            bool ok = true; for (int i = 0; i < 164 && ok; i++) { uint32_t t = rd32(p + 0x20 + i * 4); if (t != 0 && (t < 0x2B0 || t >= dsz)) ok = false; }
            if (ok) { o.fmt = F_D88; o.hdr = 0x2B0; o.media = media; o.note = media == 0x20 ? "2HD" : media == 0x10 ? "2DD" : media == 0x00 ? "2D" : "기타"; return o; }
        }
    }
    // FDI / HDI: 0x20 헤더 {dummy, type, headersize, size, sectorsize, sectors, surfaces, cylinders}
    {
        uint32_t hs = rd32(p + 8), sz = rd32(p + 12), ss = rd32(p + 16), sec = rd32(p + 20), sur = rd32(p + 24), cyl = rd32(p + 28);
        bool plaus = pow2(ss) && ss >= 128 && ss <= 1024 && hs >= 0x20 && hs <= 0x2000 && (hs % ss == 0 || hs % 256 == 0) && sec > 0 && sec <= 255 && sur > 0 && sur <= 16 && cyl > 0 && cyl <= 4096
                     && (uint64_t)hs + (uint64_t)sz <= r.size + 4096ull && sz > 0;
        if (plaus && (uint64_t)sec * sur * cyl * ss == sz) {
            o.hdr = hs; o.ssize = ss; o.sect = sec; o.heads = sur; o.cyl = cyl;
            // HDD 인가 FD 인가: 용량 > 2.88MB 이거나 섹터/면/실린더가 FD 범위 밖이면 HDD
            bool fd = (uint64_t)sz <= 2949120ull && cyl <= 85 && sur <= 2;
            o.fmt = fd ? F_FDI : F_HDI; o.hdd = !fd;
            // 확장자와 다르면 메모(DOSBox 는 확장자로 해석하므로 호스트는 확장자를 맞춰 열어야 함)
            return o;
        }
    }
    // 원시: 크기로 판정
    static const uint64_t fdsz[] = { 1261568ull, 1228800ull, 1474560ull, 737280ull, 655360ull, 327680ull, 368640ull, 163840ull, 184320ull, 1310720ull, 1638400ull };
    for (uint64_t s : fdsz) if (r.size == s || r.size == s + 1024) { o.fmt = F_RAWFD; if (s == 1261568ull) { o.cyl = 77; o.heads = 2; o.sect = 8; o.ssize = 1024; } else if (s == 1228800ull) { o.cyl = 80; o.heads = 2; o.sect = 15; o.ssize = 512; } else if (s == 1474560ull) { o.cyl = 80; o.heads = 2; o.sect = 18; o.ssize = 512; } else if (s == 737280ull) { o.cyl = 80; o.heads = 2; o.sect = 9; o.ssize = 512; } return o; }
    if (r.size >= 5ull * 1024 * 1024 && (r.size % 512) == 0) { o.fmt = F_RAWHD; o.hdd = true; o.ssize = 512; o.note = "크기만으로 추정"; return o; }
    o.fmt = F_UNKNOWN; return o;
}

inline ImgInfo probe(const std::string & path) {
    ImgInfo r = probe_raw(path);
    r.payload = ((r.fmt == F_FDI || r.fmt == F_HDI || r.fmt == F_NHD) && r.hdr > 0 && r.hdr < r.size) ? r.size - r.hdr : r.size;
    return r;
}

/* t40: FD(FDI/원시)의 FAT 루트에 IO.SYS / MSDOS.SYS 가 있으면 has_sys. 못 읽으면 조용히 false. */
inline void probe_sys(ImgInfo & r) {
    r.has_sys = false;
    FILE * f = fopen(r.path.c_str(), "rb"); if (!f) return;
    uint8_t b[512]; fseek(f, (long)r.hdr, SEEK_SET); if (fread(b, 1, 512, f) != 512) { fclose(f); return; }
    uint32_t bps = rd16(b + 0x0B), spc = b[0x0D], rsv = rd16(b + 0x0E), nfat = b[0x10], nroot = rd16(b + 0x11), spf = rd16(b + 0x16);
    if ((bps != 256 && bps != 512 && bps != 1024) || !pow2(spc) || nfat < 1 || nfat > 2 || nroot < 16 || nroot > 2048 || spf == 0 || spf > 64 || rsv == 0 || rsv > 16) { fclose(f); return; }
    uint64_t off = (uint64_t)r.hdr + (uint64_t)(rsv + nfat * spf) * bps;
    std::vector<uint8_t> d((size_t)nroot * 32); fseek(f, (long)off, SEEK_SET); size_t n = fread(&d[0], 1, d.size(), f); fclose(f);
    bool io = false, ms = false;
    for (size_t i = 0; i + 32 <= n; i += 32) {
        const uint8_t * e = &d[i]; if (e[0] == 0) break; if (e[0] == 0xE5) continue; uint8_t at = e[11]; if (at == 0x0F || (at & 0x18)) continue;
        if (!memcmp(e, "IO      SYS", 11)) io = true; else if (!memcmp(e, "MSDOS   SYS", 11)) ms = true;
    }
    r.has_sys = io || ms;
}

/* t43s (#369): 보조 — 이름 줄기(대문자), 도구(인터프리터·편집기류) 판별, D88 평탄화, FAT12 접근기(하위폴더) */
inline std::string stem_up(const std::string & n) { std::string u; for (char c : n) u += (char)toupper((unsigned char)c); size_t d = u.find_last_of('.'); return d == std::string::npos ? u : u.substr(0, d); }
inline bool is_tool_stem(const std::string & s) {   /* 인터프리터(BASIC98·N88 계열·GWBASIC)·BASIC 도구(B98*)·단순 도구 - 자동 실행 후보에서 뺀다 */
    static const char * const px[] = { "BASIC", "N88", "GWBAS", "B98", "MOUSE" };
    for (auto * k : px) { size_t n = std::string(k).size(); if (s.size() >= n && s.compare(0, n, k) == 0) return true; }
    static const char * const ex[] = { "XREF", "DEBUG", "MSD", "CMD" };
    for (auto * k : ex) if (s == k) return true;
    return false;
}
/* D88/D77 → 논리 순서(C,H,R) 로 이어 붙인 원시 FD 이미지 임시 파일. 실패하면 원래 ImgInfo 를 그대로 돌려준다 */
inline ImgInfo flat_img(const ImgInfo & r) {
    if (r.fmt != F_D88) return r;
    FILE * f = fopen(r.path.c_str(), "rb"); if (!f) return r; fseek(f, 0, SEEK_END); long n = ftell(f);
    if (n <= 0x2B0 || n > (8L << 20)) { fclose(f); return r; }
    std::vector<uint8_t> all((size_t)n); fseek(f, 0, SEEK_SET); size_t got = fread(&all[0], 1, all.size(), f); fclose(f); if (got != all.size()) return r;
    struct S { uint32_t key; size_t off, len; }; std::vector<S> v;
    for (int t = 0; t < 164; t++) {
        size_t q = rd32(&all[0x20 + t * 4]); if (!q || q + 16 > all.size()) continue; int ns = all[q + 4] | (all[q + 5] << 8);
        for (int i = 0; i < ns && q + 16 <= all.size(); i++) { size_t len = (size_t)(all[q + 14] | (all[q + 15] << 8)); if (q + 16 + len > all.size()) break; S s; s.key = ((uint32_t)all[q] << 16) | ((uint32_t)all[q + 1] << 8) | all[q + 2]; s.off = q + 16; s.len = len; v.push_back(s); q += 16 + len; }
    }
    if (v.empty()) return r;
    std::stable_sort(v.begin(), v.end(), [](const S & a, const S & b) { return a.key < b.key; });
    std::string tmp; { const char * e = getenv("TEMP"); tmp = e ? e : "."; } tmp += "\\pc98p_d88_" + std::to_string((unsigned long long)std::hash<std::string>()(r.path) ^ (unsigned long long)n) + ".raw";
    FILE * o = fopen(tmp.c_str(), "wb"); if (!o) return r; uint32_t last = 0xFFFFFFFFu;
    for (auto & s : v) { if (s.key == last) continue; last = s.key; fwrite(&all[s.off], 1, s.len, o); }   /* 같은 (C,H,R) 중복은 첫 것만 */
    fclose(o); ImgInfo q = r; q.path = tmp; q.fmt = F_RAWFD; q.hdr = 0; return q;
}
/* t45x α: BPB 검사에 실패한 PC-98 2HD(1261568B) 이미지를 FAT 머리·루트가 그럴듯할 때만 기본 지오메트리(1024/1/1/2/192/2)로 읽는다. 검사를 통과한 디스크는 이 함수를 부르지 않는다(후보 0 한정). */
inline bool geo_fb_core(const uint8_t * fh, const uint8_t * root, uint32_t & bps, uint32_t & spc, uint32_t & rsv, uint32_t & nfat, uint32_t & nroot, uint32_t & spf) {
    if (!(fh[0] >= 0xF0 && fh[1] == 0xFF && fh[2] == 0xFF)) return false; int ok = 0;
    for (size_t i = 0; i + 32 <= 6144; i += 32) { const uint8_t * e = root + i; if (e[0] == 0) break; if (e[0] == 0xE5) continue; for (int k = 0; k < 11; k++) if (e[k] < 0x20) return false; if (e[11] & 0xC0) return false; uint32_t sz = (uint32_t)e[28] | ((uint32_t)e[29] << 8) | ((uint32_t)e[30] << 16) | ((uint32_t)e[31] << 24); if (sz > 1261568u) return false; ok++; }
    if (!ok) return false; bps = 1024; spc = 1; rsv = 1; nfat = 2; nroot = 192; spf = 2; return true;
}
inline bool geo_fb(FILE * f, long hdr, uint32_t & bps, uint32_t & spc, uint32_t & rsv, uint32_t & nfat, uint32_t & nroot, uint32_t & spf) {
    if (fseek(f, 0, SEEK_END) != 0) return false; long n = ftell(f); if (n - hdr != 1261568L) return false;
    std::vector<uint8_t> v(10240); if (fseek(f, hdr + 1024, SEEK_SET) != 0 || fread(&v[0], 1, v.size(), f) != v.size()) return false;
    return geo_fb_core(&v[0], &v[4096], bps, spc, rsv, nfat, nroot, spf);
}
inline bool geo_fb_mem(const std::vector<uint8_t> & img, uint32_t & bps, uint32_t & spc, uint32_t & rsv, uint32_t & nfat, uint32_t & nroot, uint32_t & spf) {
    if (img.size() != 1261568u) return false; return geo_fb_core(&img[1024], &img[5120], bps, spc, rsv, nfat, nroot, spf);
}
struct DirEnt { std::string name; uint32_t cl = 0, size = 0; bool dir = false; };
struct Fat12 {
    std::vector<uint8_t> img; uint32_t bps = 0, spc = 0, rsv = 0, nfat = 0, nroot = 0, spf = 0; uint64_t fat0 = 0, root0 = 0, data0 = 0;
    bool open(const ImgInfo & r0) {
        ImgInfo r = flat_img(r0); if (r.fmt != F_FDI && r.fmt != F_RAWFD) return false;
        FILE * f = fopen(r.path.c_str(), "rb"); if (!f) return false; fseek(f, 0, SEEK_END); long n = ftell(f);
        if (n <= (long)r.hdr + 1024 || n - (long)r.hdr > (4L << 20)) { fclose(f); return false; }
        img.resize((size_t)(n - (long)r.hdr)); fseek(f, (long)r.hdr, SEEK_SET); size_t g = fread(&img[0], 1, img.size(), f); fclose(f); if (g != img.size()) return false;
        const uint8_t * b = &img[0]; bps = rd16(b + 0x0B); spc = b[0x0D]; rsv = rd16(b + 0x0E); nfat = b[0x10]; nroot = rd16(b + 0x11); spf = rd16(b + 0x16);
        if (((bps != 256 && bps != 512 && bps != 1024) || !pow2(spc) || nfat < 1 || nfat > 2 || nroot < 16 || nroot > 2048 || spf == 0 || spf > 64 || rsv == 0 || rsv > 16) && !geo_fb_mem(img, bps, spc, rsv, nfat, nroot, spf)) return false;
        fat0 = (uint64_t)rsv * bps; root0 = fat0 + (uint64_t)nfat * spf * bps; data0 = root0 + (((uint64_t)nroot * 32 + bps - 1) / bps) * bps; return data0 < img.size();
    }
    uint32_t next(uint32_t c) const { size_t o = (size_t)fat0 + c + c / 2; if (o + 1 >= img.size()) return 0xFFF; uint32_t w = img[o] | (img[o + 1] << 8); return (c & 1) ? (w >> 4) : (w & 0xFFF); }
    std::vector<DirEnt> parse(const uint8_t * d, size_t n) const {
        std::vector<DirEnt> out;
        for (size_t i = 0; i + 32 <= n; i += 32) {
            const uint8_t * e = d + i; if (e[0] == 0) break; if (e[0] == 0xE5 || e[11] == 0x0F || (e[11] & 0x08)) continue;
            std::string nm((const char *)e, 8), xt((const char *)e + 8, 3);
            for (auto & c : nm) if ((unsigned char)c < 0x21 || (unsigned char)c > 0x7E) c = ' '; for (auto & c : xt) if ((unsigned char)c < 0x21 || (unsigned char)c > 0x7E) c = ' ';
            while (!nm.empty() && nm.back() == ' ') nm.pop_back(); while (!xt.empty() && xt.back() == ' ') xt.pop_back();
            if (nm.empty() || nm == "." || nm == ".." || nm.find(' ') != std::string::npos || xt.find(' ') != std::string::npos) continue;
            DirEnt x; x.name = xt.empty() ? nm : nm + "." + xt; x.cl = rd16(e + 26); x.size = (uint32_t)e[28] | ((uint32_t)e[29] << 8) | ((uint32_t)e[30] << 16) | ((uint32_t)e[31] << 24); x.dir = (e[11] & 0x10) != 0; out.push_back(x);
        }
        return out;
    }
    std::vector<DirEnt> root() const { size_t n = (size_t)nroot * 32; if ((size_t)root0 + n > img.size()) n = img.size() - (size_t)root0; return parse(&img[(size_t)root0], n); }
    std::vector<DirEnt> dir(uint32_t cl) const {
        std::vector<uint8_t> d; size_t cs = (size_t)spc * bps;
        for (int g = 0; cl >= 2 && cl < 0xFF0 && g < 64; g++) { size_t o = (size_t)(data0 + (uint64_t)(cl - 2) * cs); if (o + cs > img.size()) break; d.insert(d.end(), img.begin() + o, img.begin() + o + cs); cl = next(cl); }
        return d.empty() ? std::vector<DirEnt>() : parse(&d[0], d.size());
    }
};
inline bool is_exec_name(const std::string & n) { std::string u; for (char c : n) u += (char)toupper((unsigned char)c); size_t d = u.find_last_of('.'); if (d == std::string::npos) return false; std::string x = u.substr(d + 1); return (x == "EXE" || x == "COM" || x == "BAT") && u != "COMMAND.COM"; }
/* t43: FD(FDI/원시) FAT 루트의 실행 파일(EXE/COM/BAT, COMMAND.COM 제외) 이름들. 못 읽으면 빈 목록. */
inline std::vector<std::string> dos_runlist(const ImgInfo & r0) { ImgInfo r = flat_img(r0);
    std::vector<std::string> out; if (r.fmt != F_FDI && r.fmt != F_RAWFD) return out;
    FILE * f = fopen(r.path.c_str(), "rb"); if (!f) return out;
    uint8_t b[512]; fseek(f, (long)r.hdr, SEEK_SET); if (fread(b, 1, 512, f) != 512) { fclose(f); return out; }
    uint32_t bps = rd16(b + 0x0B), spc = b[0x0D], rsv = rd16(b + 0x0E), nfat = b[0x10], nroot = rd16(b + 0x11), spf = rd16(b + 0x16);
    if (((bps != 256 && bps != 512 && bps != 1024) || !pow2(spc) || nfat < 1 || nfat > 2 || nroot < 16 || nroot > 2048 || spf == 0 || spf > 64 || rsv == 0 || rsv > 16) && !geo_fb(f, (long)r.hdr, bps, spc, rsv, nfat, nroot, spf)) { fclose(f); return out; }
    uint64_t off = (uint64_t)r.hdr + (uint64_t)(rsv + nfat * spf) * bps;
    std::vector<uint8_t> d((size_t)nroot * 32); fseek(f, (long)off, SEEK_SET); size_t n = fread(&d[0], 1, d.size(), f); fclose(f);
    for (size_t i = 0; i + 32 <= n; i += 32) {
        const uint8_t * e = &d[i]; if (e[0] == 0) break; if (e[0] == 0xE5) continue; uint8_t at = e[11]; if (at == 0x0F || (at & 0x18)) continue;
        std::string nm((const char *)e, 8), xt((const char *)e + 8, 3);
        for (auto & c : nm) if ((unsigned char)c < 0x21 || (unsigned char)c > 0x7E) c = ' '; for (auto & c : xt) if ((unsigned char)c < 0x21 || (unsigned char)c > 0x7E) c = ' ';
        while (!nm.empty() && nm.back() == ' ') nm.pop_back(); while (!xt.empty() && xt.back() == ' ') xt.pop_back();
        if (nm.empty() || nm.find(' ') != std::string::npos || xt.find(' ') != std::string::npos) continue;
        if (xt != "EXE" && xt != "COM" && xt != "BAT") continue; if (nm == "COMMAND" && xt == "COM") continue;
        out.push_back(nm + "." + xt);
    }
    std::sort(out.begin(), out.end()); out.erase(std::unique(out.begin(), out.end()), out.end()); return out;
}

/* t43d (#330 C1): FD(FDI/원시) FAT12 루트에서 name(8.3 대문자) 파일의 앞 8KB. 못 읽으면 빈 문자열. */
inline std::string dos_readfile(const ImgInfo & r0, const std::string & name) { ImgInfo r = flat_img(r0);
    std::string out; if (r.fmt != F_FDI && r.fmt != F_RAWFD) return out;
    FILE * f = fopen(r.path.c_str(), "rb"); if (!f) return out;
    uint8_t b[512]; fseek(f, (long)r.hdr, SEEK_SET); if (fread(b, 1, 512, f) != 512) { fclose(f); return out; }
    uint32_t bps = rd16(b + 0x0B), spc = b[0x0D], rsv = rd16(b + 0x0E), nfat = b[0x10], nroot = rd16(b + 0x11), spf = rd16(b + 0x16);
    if (((bps != 256 && bps != 512 && bps != 1024) || !pow2(spc) || nfat < 1 || nfat > 2 || nroot < 16 || nroot > 2048 || spf == 0 || spf > 64 || rsv == 0 || rsv > 16) && !geo_fb(f, (long)r.hdr, bps, spc, rsv, nfat, nroot, spf)) { fclose(f); return out; }
    uint64_t base = (uint64_t)r.hdr, fat0 = base + (uint64_t)rsv * bps, root0 = fat0 + (uint64_t)nfat * spf * bps, data0 = root0 + (uint64_t)nroot * 32;
    data0 = (data0 + bps - 1) / bps * bps; data0 = root0 + (((uint64_t)nroot * 32 + bps - 1) / bps) * bps;
    std::vector<uint8_t> fat((size_t)spf * bps); fseek(f, (long)fat0, SEEK_SET); if (fread(&fat[0], 1, fat.size(), f) != fat.size()) { fclose(f); return out; }
    std::vector<uint8_t> d((size_t)nroot * 32); fseek(f, (long)root0, SEEK_SET); size_t n = fread(&d[0], 1, d.size(), f);
    uint32_t cl = 0, sz = 0; std::string want = name;
    for (size_t i = 0; i + 32 <= n; i += 32) {
        const uint8_t * e = &d[i]; if (e[0] == 0) break; if (e[0] == 0xE5 || (e[11] & 0x18) || e[11] == 0x0F) continue;
        std::string nm((const char *)e, 8), xt((const char *)e + 8, 3); while (!nm.empty() && nm.back() == ' ') nm.pop_back(); while (!xt.empty() && xt.back() == ' ') xt.pop_back();
        if (nm + "." + xt == want) { cl = rd16(e + 26); sz = (uint32_t)e[28] | ((uint32_t)e[29] << 8) | ((uint32_t)e[30] << 16) | ((uint32_t)e[31] << 24); break; }
    }
    for (int guard = 0; cl >= 2 && cl < 0xFF0 && guard < 32 && out.size() < 8192 && out.size() < sz; guard++) {
        std::vector<char> c((size_t)spc * bps); fseek(f, (long)(data0 + (uint64_t)(cl - 2) * spc * bps), SEEK_SET); size_t k = fread(&c[0], 1, c.size(), f); out.append(&c[0], k);
        size_t o = cl + cl / 2; if (o + 1 >= fat.size()) break; uint32_t w = fat[o] | (fat[o + 1] << 8); cl = (cl & 1) ? (w >> 4) : (w & 0xFFF);
    }
    fclose(f); if (out.size() > sz) out.resize(sz); return out;
}
/* t43c (#330 C1): 설치 프로그램 이름(확장자 뺀 대문자) — 정확히 이 이름들만. *INST* 전부는 쓰지 않는다(PCing 같은 모음 디스크 오탐 방지) */
inline std::string stem_up(const std::string & n);
inline bool is_tool_stem(const std::string & s);
inline int inst_rank(const std::string & fn) {
    std::string u; for (char c : fn) u += (char)toupper((unsigned char)c); size_t d = u.find_last_of('.'); if (d != std::string::npos) u = u.substr(0, d);
    static const char * const nm[] = { "HDINST", "HDDINST", "HDINSTAL", "HDINSTALL", "HDSETUP", "INSTALL", "INSTAL", "INSTALLER", "SETUP", "INST", "HINST", "HDINSTALLER", "HDD_INST" };
    for (size_t i = 0; i < sizeof nm / sizeof nm[0]; i++) if (u == nm[i]) return (int)i + 1; return 0;
}
inline std::string inst_pick(const std::vector<std::string> & l) { std::string b; int br = 999; int real = 0; for (auto & x : l) { std::string s = stem_up(x); if (!inst_rank(x) && !is_tool_stem(s) && s != "AUTOEXEC") real++; } for (auto & x : l) { int r = inst_rank(x); if (!r || (r >= 9 && real > 0)) continue; if (r < br) { br = r; b = x; } } return b; }   /* t43s: 약한 이름은 다른 실행 후보가 없을 때만 설치기로 */   /* 9 = SETUP · 10 = INST: 약한 이름 */
/* 설치 대화 자동 응답(부팅 후 ms:키). 기본 = 설치 드라이브 「C」 → 기본 디렉터리 → 확인 Y. 설치기별 보정은 여기 표에 */
inline std::string inst_keys(const std::string &) { return "8000:type=y~,14000:type=y~,21000:type=y~"; }   /* t43d: 설치 대상 기본 = A:(HDD) 라 드라이브 입력은 필요 없다 - 확인(Y) 대화만 응답 */

/* t43n (#343): 루트 실행 후보(이름+크기) — dos_runlist 와 같은 걸음, 크기(바이트)를 같이 돌려준다 */
struct RunEnt { std::string name; uint32_t size = 0; };
inline std::vector<RunEnt> dos_runlist_sz(const ImgInfo & r0) { ImgInfo r = flat_img(r0);
    std::vector<RunEnt> out; if (r.fmt != F_FDI && r.fmt != F_RAWFD) return out;
    FILE * f = fopen(r.path.c_str(), "rb"); if (!f) return out;
    uint8_t b[512]; fseek(f, (long)r.hdr, SEEK_SET); if (fread(b, 1, 512, f) != 512) { fclose(f); return out; }
    uint32_t bps = rd16(b + 0x0B), spc = b[0x0D], rsv = rd16(b + 0x0E), nfat = b[0x10], nroot = rd16(b + 0x11), spf = rd16(b + 0x16);
    if (((bps != 256 && bps != 512 && bps != 1024) || !pow2(spc) || nfat < 1 || nfat > 2 || nroot < 16 || nroot > 2048 || spf == 0 || spf > 64 || rsv == 0 || rsv > 16) && !geo_fb(f, (long)r.hdr, bps, spc, rsv, nfat, nroot, spf)) { fclose(f); return out; }
    uint64_t off = (uint64_t)r.hdr + (uint64_t)(rsv + nfat * spf) * bps;
    std::vector<uint8_t> d((size_t)nroot * 32); fseek(f, (long)off, SEEK_SET); size_t n = fread(&d[0], 1, d.size(), f); fclose(f);
    for (size_t i = 0; i + 32 <= n; i += 32) {
        const uint8_t * e = &d[i]; if (e[0] == 0) break; if (e[0] == 0xE5) continue; uint8_t at = e[11]; if (at == 0x0F || (at & 0x18)) continue;
        std::string nm((const char *)e, 8), xt((const char *)e + 8, 3);
        for (auto & c : nm) if ((unsigned char)c < 0x21 || (unsigned char)c > 0x7E) c = ' '; for (auto & c : xt) if ((unsigned char)c < 0x21 || (unsigned char)c > 0x7E) c = ' ';
        while (!nm.empty() && nm.back() == ' ') nm.pop_back(); while (!xt.empty() && xt.back() == ' ') xt.pop_back();
        if (nm.empty() || nm.find(' ') != std::string::npos || xt.find(' ') != std::string::npos) continue;
        if (xt != "EXE" && xt != "COM" && xt != "BAT") continue; if (nm == "COMMAND" && xt == "COM") continue;
        RunEnt x; x.name = nm + "." + xt; x.size = (uint32_t)e[28] | ((uint32_t)e[29] << 8) | ((uint32_t)e[30] << 16) | ((uint32_t)e[31] << 24); out.push_back(x);
    }
    return out;
}
/* t43n (#343): 루트 실행 후보가 여럿일 때 실행 파일을 고른다. 우선순위 = 디스크의 AUTOEXEC.BAT(원래 부팅 절차) > 로더 이름 BAT(GAME·START·RUN·GO·PLAY·MAIN·BOOT·<라벨>) > 설치기·유틸이 아닌 BAT 가 딱 1개 > 로더 이름 EXE/COM(같은 이름들) > 가장 큰 EXE(없으면 가장 큰 COM). 설치기·유틸·드라이버는 후보에서 뺀다. 못 고르면 빈 문자열(= 목록). */
/* 2b: FD(FAT12) 이미지 안 폴더 보기. dir = "" 이면 루트, 아니면 "A\B". 목록 = 하위 폴더 + 실행 파일(EXE/COM/BAT, COMMAND.COM 제외). */
inline std::string up_s(std::string s) { for (auto & c : s) c = (char)toupper((unsigned char)c); return s; }
inline bool dos_walk(const Fat12 & fx, const std::string & dir, uint32_t & cl_out) {
    uint32_t cl = 0; std::string cur;
    for (size_t i = 0; i <= dir.size(); i++) {
        if (i == dir.size() || dir[i] == (char)92 || dir[i] == (char)47) {
            if (!cur.empty()) { std::vector<DirEnt> v = cl ? fx.dir(cl) : fx.root(); bool ok = false; for (auto & e : v) if (e.dir && up_s(e.name) == up_s(cur)) { cl = e.cl; ok = true; break; } if (!ok) return false; cur.clear(); }
        } else cur += dir[i];
    }
    cl_out = cl; return true;
}
inline bool dos_browse(const std::string & path, const std::string & dir, std::vector<DirEnt> & out) {
    out.clear(); Fat12 fx; if (!fx.open(probe(path))) return false; uint32_t cl = 0; if (!dos_walk(fx, dir, cl)) return false;
    std::vector<DirEnt> v = cl ? fx.dir(cl) : fx.root();
    for (auto & e : v) if (e.dir || (is_exec_name(e.name) && up_s(e.name) != "COMMAND.COM")) out.push_back(e);
    std::stable_sort(out.begin(), out.end(), [](const DirEnt & a, const DirEnt & b) { if (a.dir != b.dir) return a.dir; return up_s(a.name) < up_s(b.name); });
    return true;
}
/* file = "폴더\이름.EXE" (대소문자 무시). 이미지를 못 읽으면 false. */
inline bool dos_exists(const std::string & path, const std::string & file) {
    size_t p = file.find_last_of("\\/"); std::string d = p == std::string::npos ? std::string() : file.substr(0, p), n = p == std::string::npos ? file : file.substr(p + 1);
    std::vector<DirEnt> v; if (!dos_browse(path, d, v)) return false;
    for (auto & e : v) if (!e.dir && up_s(e.name) == up_s(n)) return true; return false;
}
/* t43p (#344-3): LHA 자기풀림(SFX) EXE 판별 — 앞부분에 LHa 문구 + -lh 헤더 */
inline bool is_lha_sfx(const std::string & t) { if (t.size() < 1000) return false; size_t n = t.size() < 200000 ? t.size() : 200000; std::string h = t.substr(0, n); bool lh = h.find("-lh") != std::string::npos; bool nm = h.find("SFX") != std::string::npos || h.find("LHa") != std::string::npos || h.find("LHA") != std::string::npos || h.find("lha") != std::string::npos; return (lh && nm) || h.find("LHa's SFX") != std::string::npos || h.find("LHA's SFX") != std::string::npos; }
inline std::string dos_pick(const std::vector<RunEnt> & in, const std::string & label) {
    auto up = [](std::string s) { for (auto & c : s) c = (char)toupper((unsigned char)c); return s; };
    auto stem = [&](const std::string & s) { size_t d = s.find_last_of('.'); return up(d == std::string::npos ? s : s.substr(0, d)); };
    auto ext = [&](const std::string & s) { size_t d = s.find_last_of('.'); return d == std::string::npos ? std::string() : up(s.substr(d + 1)); };
    static const char * const util[] = { "COMMAND", "FORMAT", "DISKCOPY", "CHKDSK", "XCOPY", "LHA", "LHARC", "LHX", "LHEXT", "LHZ", "ARC", "PKUNZIP", "PKZIP", "UNLHA", "MSCDEX", "EDIT", "DEBUG", "FDISK", "MOUSE", "FMDRV", "FILES", "README", "DOC", "READ", "HELP", "COPY", "DISKCOMP", "SYS", "UNINST", "UNINSTAL", "DELETE", "BACKUP", "RESTORE", "MENU" };
    static const char * const ldr[] = { "GAME", "START", "RUN", "GO", "PLAY", "MAIN", "BOOT" };
    std::vector<RunEnt> c; bool autoexec = false;
    for (auto & x : in) { std::string s = stem(x.name), e = ext(x.name); if (s == "AUTOEXEC" && e == "BAT") { autoexec = true; continue; } if (inst_rank(x.name)) continue; if (s.compare(0, 4, "INST") == 0 || s.compare(0, 5, "SETUP") == 0 || s.compare(0, 5, "HDINS") == 0 || s.compare(0, 6, "DOSINS") == 0) continue; bool u = false;   /* t43o: 설치기 계열 접두어(INST·SETUP·HDINS·DOSINS)도 후보에서 뺀다 */ for (auto * k : util) if (s == k) u = true; if (u || is_tool_stem(s)) continue; c.push_back(x); }   /* t43s: 인터프리터·도구 */
    if (autoexec) return "AUTOEXEC.BAT";
    std::string lb = up(label);
    auto isldr = [&](const std::string & s) { for (auto * k : ldr) if (s == k) return true; if (s == "SYSTEM" || s == "DISK" || s == "DATA" || s == "USER" || s == "SYS") return false; if (s.size() >= 4 && lb.find(s) != std::string::npos) return true; return false; };   /* t43o: 디스크 이름에 흔한 낱말(System disk 등)로는 라벨 일치 판정하지 않는다 */
    std::vector<RunEnt> bats; for (auto & x : c) if (ext(x.name) == "BAT") bats.push_back(x);
    for (auto & x : bats) if (isldr(stem(x.name))) return x.name;
    if (bats.size() == 1) return bats[0].name;
    for (auto & x : c) if (isldr(stem(x.name))) return x.name;
    const RunEnt * best = NULL; for (auto & x : c) if (ext(x.name) == "EXE" && (!best || x.size > best->size)) best = &x;
    if (!best) for (auto & x : c) if (ext(x.name) == "COM" && (!best || x.size > best->size)) best = &x;
    return best ? best->name : std::string();
}

/* 첫 섹터 읽기로 부팅 후보·이름 추정 (FD: 섹터크기 256/1024 가능, HD: IPL) */
inline void probe_boot(ImgInfo & r) {
    if (!(fmt_supported(r.fmt))) return;
    FILE * f = fopen(r.path.c_str(), "rb"); if (!f) return;
    if (r.fmt == F_NFD0 || r.fmt == F_NFD1) { fclose(f); r.boot_ok = true; return; }   // NFD: 섹터 표를 따라가야 첫 섹터가 나온다 — 부팅 가능으로 보고 라벨은 비움
    long off0 = (long)r.hdr;
    if (r.fmt == F_D88) { uint8_t t[4] = {0}; fseek(f, 0x20, SEEK_SET); if (fread(t, 1, 4, f) != 4) { fclose(f); return; } off0 = (long)rd32(t) + 16; }   // 첫 트랙 첫 섹터 데이터(섹터 머리 16바이트 뒤)
    std::vector<uint8_t> b(1024, 0); fseek(f, off0, SEEK_SET); size_t n = fread(&b[0], 1, b.size(), f); fclose(f);
    bool nz = false; for (size_t i = 0; i < n && i < 512; i++) if (b[i]) { nz = true; break; }
    bool ff256 = n >= 16; for (size_t i = 0; i < n && i < 256; i++) if (b[i] != 0xFF) { ff256 = false; break; }   /* t43i: 첫 섹터 앞 256바이트가 전부 FF = 포맷만 된 데이터 디스크(부팅 불가) */
    if ((r.fmt == F_FDI || r.fmt == F_RAWFD || (r.fmt == F_D88 && r.media != 0x00)) && n >= 2 && !b[0] && !b[1]) nz = false;   /* K-415: the same test as the boot itself (boot.h "boot sector empty"): a data disk can have a name in its first sector */
    r.boot_ok = nz && !ff256;
    if (r.fmt == F_FDI || r.fmt == F_RAWFD || r.fmt == F_D88) {   /* t43: 부트섹터 문구(대소문자 무시) */
        std::string t; for (size_t i = 0; i < n && i < 512; i++) { char c = (char)b[i]; t += (c >= 0x20 && c < 0x7F) ? (char)tolower((unsigned char)c) : ' '; }
        r.nosys_boot = t.find("no system") != std::string::npos || t.find("non-system") != std::string::npos || t.find("data disk") != std::string::npos;
    }
    if (n >= 8 && !memcmp(&b[4], "IPL1", 4)) r.ipl = true;
    if (r.fmt == F_FDI || r.fmt == F_RAWFD) probe_sys(r);   /* t40: 시스템 디스크 판별(부팅 디스크 선택 근거) */
    // 라벨: 인쇄 가능한 ASCII 연속 구간 중 가장 긴 것
    std::string best, cur;
    for (size_t i = 0; i < n; i++) { if (b[i] >= 0x20 && b[i] < 0x7F) cur += (char)b[i]; else { if (cur.size() > best.size()) best = cur; cur.clear(); } }
    if (cur.size() > best.size()) best = cur;
    if (best.size() >= 4) r.label = best.substr(0, 40);
}

/* r017: 변형 판정의 증거 — 플로피(FDI/원시)의 FAT 루트에서 볼륨 라벨·실행 파일 이름을 읽는다. 못 읽으면 조용히 빈 값. */
inline void fat_sig(ImgInfo & r) {
    r.vlabel.clear(); r.exes.clear();
    if (r.fmt != F_FDI && r.fmt != F_RAWFD) return;
    FILE * f = fopen(r.path.c_str(), "rb"); if (!f) return;
    uint8_t b[512]; fseek(f, (long)r.hdr, SEEK_SET); if (fread(b, 1, 512, f) != 512) { fclose(f); return; }
    uint32_t bps = rd16(b + 0x0B), spc = b[0x0D], rsv = rd16(b + 0x0E), nfat = b[0x10], nroot = rd16(b + 0x11), spf = rd16(b + 0x16);
    if ((bps != 256 && bps != 512 && bps != 1024) || !pow2(spc) || nfat < 1 || nfat > 2 || nroot < 16 || nroot > 2048 || spf == 0 || spf > 64 || rsv == 0 || rsv > 16) { fclose(f); return; }
    uint64_t off = (uint64_t)r.hdr + (uint64_t)(rsv + nfat * spf) * bps;
    std::vector<uint8_t> d((size_t)nroot * 32); fseek(f, (long)off, SEEK_SET); size_t n = fread(&d[0], 1, d.size(), f); fclose(f);
    std::vector<std::string> ex;
    for (size_t i = 0; i + 32 <= n; i += 32) {
        const uint8_t * e = &d[i]; if (e[0] == 0) break; if (e[0] == 0xE5) continue; uint8_t at = e[11]; if (at == 0x0F) continue;
        std::string nm((const char *)e, 8), xt((const char *)e + 8, 3);
        for (auto & c : nm) if ((unsigned char)c < 0x20 || (unsigned char)c > 0x7E) c = '?'; for (auto & c : xt) if ((unsigned char)c < 0x20 || (unsigned char)c > 0x7E) c = '?';
        while (!nm.empty() && nm.back() == ' ') nm.pop_back(); while (!xt.empty() && xt.back() == ' ') xt.pop_back();
        if (at & 0x08) { r.vlabel = nm + xt; while (!r.vlabel.empty() && r.vlabel.back() == ' ') r.vlabel.pop_back(); continue; }
        if (at & 0x10) continue;
        std::string full = xt.empty() ? nm : nm + "." + xt;
        if (xt == "EXE" || xt == "COM" || xt == "BAT" || xt == "SYS") ex.push_back(full);
    }
    std::sort(ex.begin(), ex.end()); for (size_t i = 0; i < ex.size() && i < 24; i++) { if (i) r.exes += ","; r.exes += ex[i]; }
}

/* ---------------------------------------------------------------- 프로필 */
struct Profile {
    std::string id, title, engine, src;     // src = "자동" | "game.ini" | "DB"
    std::vector<std::string> disk;           // disk[0..3] = A,B,C,D 에 붙일 파일(상대 이름), 빈칸 = 없음
    char bootletter = 'A';
    std::vector<std::string> swap;           // 교체 목록
    std::map<std::string, std::string> kv;   // cycles, font, extra, bgm, se, shader, ratio, curve, scan, mask, pad.* , never_map ...
    std::string reason;                      // 자동 판정 근거(한 줄)
    std::vector<std::string> ignore;
    std::map<std::string, std::string> ov, pad;   // 전역 위에 얹는 작품별 값 / 패드 표
    std::map<std::string, std::string> pad_def;   // K-408: 추가 DB 의 btn_* = 이 작품의 처음 값 (전역 btn_* 아래)
    bool install_required = false;
    std::string note;
    std::string grade, judge, metasrc, block;   // r017: 판정 등급(A/B/C/-) · 판정 문장 · 메타 출처 · 실행 불가 사유(빈칸 = 실행 가능)
    std::string dbhit_id, dbhit_title;          // r018: 게임 DB(sha1) 와 일치한 작품 (game.ini 로 직접 정했어도 같이 기록)
    Profile() : disk(4) {}
};

inline bool has_ci(const std::string & s, const char * k) { std::string a = s, b = k; for (auto & c : a) c = (char)tolower((unsigned char)c); for (auto & c : b) c = (char)tolower((unsigned char)c); return a.find(b) != std::string::npos; }

/* 디스크 중요도 점수: 시스템/부팅/Disk A/1 이 앞 */
inline int sys_score(const ImgInfo & i) {
    int s = 0; const std::string & n = i.base;
    if (has_ci(n, "system") || has_ci(n, "boot") || has_ci(n, "sys")) s += 50;
    if (has_ci(n, "disk a") || has_ci(n, "disk_a") || has_ci(n, "disk-a") || has_ci(n, "(disk a)") || has_ci(n, "disk 1") || has_ci(n, "disk1") || has_ci(n, "disk.1")) s += 40;
    if (has_ci(n, "alt 1")) s += 5;
    if (has_ci(n, "game")) s += 30;
    if (has_ci(n, "data") || has_ci(n, "user")) s -= 20;
    if (has_ci(n, "demo") || has_ci(n, "option")) s -= 25;
    if (has_ci(n, "alt 2") || has_ci(n, "alt 3")) s -= 5;
    if (i.boot_ok) s += 10; else s -= 60;   /* t43i: 첫 섹터가 비었거나 전부 FF 인 디스크는 A(부팅)로 뽑지 않는다 */
    if (has_ci(n, "400-line") || has_ci(n, "400 line")) s -= 15;   /* t43l (#334): 일반판(200줄) 우선, 400-line 변형은 후순위 */
    if (i.ipl) s += 20;
    if (i.has_sys) s += 45;   /* t40: DOS 시스템 파일이 든 디스크는 부팅 디스크 */
    return s;
}

/* t40: 같은 디스크의 중복(형식 중복 d88/nfd, [Alt N] 덤프)을 한 장으로 묶는다. 키 = 확장자·[Alt N] 을 뺀 소문자 이름. */
inline std::string lower_s(const std::string & s) { std::string o = s; for (auto & c : o) c = (char)tolower((unsigned char)c); return o; }
inline std::string ext_of(const std::string & base) { size_t d = base.find_last_of('.'); return d == std::string::npos ? std::string() : lower_s(base.substr(d)); }
inline std::string stem_s(const std::string & base) { size_t d = base.find_last_of('.'); return d == std::string::npos ? base : base.substr(0, d); }
/* [Alt N] 번호(없으면 0) 와 그것을 뺀 이름 */
inline std::string strip_alt(const std::string & stem, int * altno) {
    std::string l = lower_s(stem), o; if (altno) *altno = 0; size_t i = 0;
    while (i < stem.size()) {
        if (l.compare(i, 5, "[alt ") == 0) { size_t e = l.find(']', i); if (e != std::string::npos) { if (altno) *altno = atoi(l.c_str() + i + 5); i = e + 1; while (!o.empty() && o.back() == ' ' && (i >= stem.size() || stem[i] == ' ' || stem[i] == '.')) o.pop_back(); continue; } }
        o += l[i]; i++;
    }
    std::string r; bool sp = false; for (char c : o) { if (c == ' ') { if (!sp && !r.empty()) r += c; sp = true; } else { r += c; sp = false; } }
    while (!r.empty() && r.back() == ' ') r.pop_back(); return r;
}
inline int fmt_pri(Fmt f) { switch (f) { case F_RAWFD: return 0; case F_D88: return 1; case F_FDI: return 2; case F_NFD1: return 3; case F_NFD0: return 4; default: return 5; } }   /* 형식 우선순위: 원시 > D88 > FDI > NFD */
/* 「(Disk X)」 의 X — 같은 번호의 다른 디스크(설치 전/후 판 등)를 A 와 B 로 따로 잡지 않기 위한 표 */
inline std::string disk_no(const std::string & base) {
    std::string l = lower_s(base); size_t p = l.find("(disk "); if (p == std::string::npos) return "";
    size_t e = l.find(')', p); if (e == std::string::npos) return ""; std::string r = l.substr(p + 6, e - p - 6); size_t sp = r.find(' '); if (sp != std::string::npos) r = r.substr(0, sp);
    if (r.size() == 1 && r[0] >= 'a' && r[0] <= 'z') r = std::to_string(r[0] - 'a' + 1);   /* Disk A = Disk 1 */
    return r;
}
/* 같은 키·같은 내용을 한 장으로: 남길 것 = [Alt] 없는 것 > 번호 작은 Alt, 그다음 형식 우선순위, 이름순. dropped 에 버려진 개수. */
inline std::vector<ImgInfo *> collapse_dups(std::vector<ImgInfo *> v, int & dropped) {
    struct K { std::string key; int alt, pri; ImgInfo * p; };
    std::vector<K> ks; for (auto * p : v) { K k; int a = 0; k.key = strip_alt(stem_s(p->base), &a); k.alt = a; k.pri = fmt_pri(p->fmt); k.p = p; ks.push_back(k); }
    std::stable_sort(ks.begin(), ks.end(), [](const K & a, const K & b) { if (a.key != b.key) return a.key < b.key; if (a.alt != b.alt) return a.alt < b.alt; if (a.pri != b.pri) return a.pri < b.pri; return a.p->base < b.p->base; });
    std::vector<ImgInfo *> out; std::set<std::string> seen; dropped = 0;
    for (auto & k : ks) {
        if (seen.count(k.key)) { dropped++; continue; }
        std::string sh = k.p->sha1.empty() ? std::string() : k.p->sha1 + ":" + std::to_string(k.p->size);
        if (!sh.empty()) { bool dup = false; for (auto * o : out) if (!o->sha1.empty() && o->sha1 == k.p->sha1 && o->size == k.p->size) { dup = true; break; } if (dup) { dropped++; seen.insert(k.key); continue; } }
        seen.insert(k.key); out.push_back(k.p);
    }
    return out;
}
inline int cd_pri(const ImgInfo & i) { std::string e = ext_of(i.base); if (e == ".iso") return 0; if (e == ".cue") return 1; if (e == ".img") return 2; if (e == ".mdf") return 3; if (e == ".bin") return 4; if (e == ".ccd") return 5; return 6; }

/* 자동 프로필: 폴더(또는 파일 목록)의 이미지에서 결정.
   규칙(t40): 같은 디스크의 형식 중복·[Alt N] 은 한 장으로 묶는다(형식 우선순위 원시>D88>FDI>NFD).
   HDD 가 있으면 HDD(C) 부팅. 없으면 FD 중 부팅 점수 최고(DOS 시스템 파일 든 디스크 우대) = A, 같은 번호 디스크가 아닌 다음 것 = B, 나머지 = 교체 목록.
   .ccd/.cue 와 같은 줄기의 .img/.bin 은 CD. FD·HDD 없이 CD 만 있으면 cd= 로 잡는다(내장 DOS 에서 D:).
   미지원 형식만 있으면 reason 에 사유를 적고 disk 비움. */
inline Profile auto_profile(std::vector<ImgInfo> imgs, const std::string & id) {
    Profile p; p.id = id; p.src = "자동";
    {   /* t40: CD 시트(.ccd/.cue) 가 있으면 같은 줄기(.cue 는 모든 .bin/.img)의 데이터 이미지는 CD 로 */
        bool has_cue = false; std::set<std::string> ccd;
        for (auto & i : imgs) { std::string e = ext_of(i.base); if (e == ".cue" && i.sheet) has_cue = true; if (e == ".ccd" && i.sheet) ccd.insert(lower_s(stem_s(i.base))); }
        if (has_cue || !ccd.empty()) for (auto & i : imgs) {
            if (i.sheet) continue; std::string e = ext_of(i.base);
            if ((e == ".img" || e == ".bin" || e == ".iso" || e == ".mdf") && (has_cue || ccd.count(lower_s(stem_s(i.base))))) { i.fmt = F_ISO; i.hdd = false; if (i.note.empty()) i.note = "CD 데이터(시트와 같은 줄기)"; }
        }
    }
    std::vector<ImgInfo *> hd, fd, cd, bad;
    for (auto & i : imgs) {
        if (i.fmt == F_ISO) { cd.push_back(&i); continue; }
        if (!fmt_supported(i.fmt)) { bad.push_back(&i); continue; }
        (i.hdd ? hd : fd).push_back(&i);
    }
    int dh = 0, df = 0; hd = collapse_dups(hd, dh); fd = collapse_dups(fd, df);
    std::string dupnote = (dh + df) ? " · " + khtr::fmt(khtr::tr("중복 %d장 묶음"), dh + df) : std::string();
    if (!hd.empty()) {
        // 가장 큰 HDD 하나(여러 개면 이름순 첫 번째) 를 C 로, 둘째는 D
        std::sort(hd.begin(), hd.end(), [](ImgInfo * a, ImgInfo * b) { return a->base < b->base; });
        p.disk[2] = hd[0]->base; if (hd.size() > 1) p.disk[3] = hd[1]->base;
        p.bootletter = 'C';
        p.reason = std::string(khtr::tr("HDD 있음 → C 부팅")) + dupnote;
        if (!fd.empty()) {   /* 2c: HDD+FD auto bundle: best FD -> A only, all FDs -> swap list, boot stays C */
            auto sc = [](ImgInfo * a, ImgInfo * b) { int x = sys_score(*a), y = sys_score(*b); return x != y ? x > y : a->base < b->base; };
            std::sort(fd.begin(), fd.end(), sc); p.disk[0] = fd[0]->base;
            if (fd.size() > 1) for (auto * x : fd) p.swap.push_back(x->base);
            p.reason += " + " + khtr::fmt(fd.size() > 1 ? khtr::tr("FD %d개 (A 부착, 전부 교체 목록)") : khtr::tr("FD %d개 (A 부착)"), (int)fd.size());
        }
        if (!cd.empty()) {   /* K312: HDD+CD 폴더(예: 폴리스너츠 hdi+ccd/img)도 CD 를 cd= 로 잡는다. CD 시트(.ccd/.cue)가 있으면 시트 우선(CD-DA 트랙 정보) */
            std::sort(cd.begin(), cd.end(), [](ImgInfo * a, ImgInfo * b) { int pa = a->sheet ? -1 : cd_pri(*a), pb = b->sheet ? -1 : cd_pri(*b); if (pa != pb) return pa < pb; return a->base < b->base; });
            p.kv["cd"] = cd[0]->base;
            p.reason += " + " + std::string("CD → cd=") + ": " + cd[0]->base;
        }
        return p;
    }
    if (!fd.empty()) {
        { bool anyboot = false; for (auto * x : fd) if (x->boot_ok) anyboot = true;   /* t43j (#323 C4): 첫 섹터가 비었거나 전부 FF 인 디스크뿐 = 추가 시나리오·데이터 디스크만 든 세트 - 부팅시키지 않고 사유를 보인다 */
          if (!anyboot) { p.reason = std::string(khtr::tr("부팅할 수 있는 디스크가 없음 - 첫 섹터가 비어 있거나 전부 FF 인 데이터 디스크뿐 (본편 디스크가 필요한 추가 디스크)")) + dupnote; return p; } }
        std::sort(fd.begin(), fd.end(), [](ImgInfo * a, ImgInfo * b) { int sa = sys_score(*a), sb = sys_score(*b); if (sa != sb) return sa > sb; return a->base < b->base; });
        /* B = A 와 같은 번호가 아닌 디스크 중 점수 최고. 같은 번호(설치 전/후 등)는 뒤로 */
        std::string an = disk_no(fd[0]->base);
        if (!an.empty() && fd.size() > 2) std::stable_partition(fd.begin() + 1, fd.end(), [&](ImgInfo * x) { return disk_no(x->base) != an; });
        if (fd.size() > 2 && !an.empty()) { int ai = atoi(an.c_str()); if (ai > 0) for (size_t k = 1; k < fd.size(); k++) if (atoi(disk_no(fd[k]->base).c_str()) == ai + 1) { std::rotate(fd.begin() + 1, fd.begin() + k, fd.begin() + k + 1); break; } }   /* t43d (#323 C2): 2번 디스크 = B */
        p.disk[0] = fd[0]->base; p.bootletter = 'A';
        if (fd.size() >= 2) p.disk[1] = fd[1]->base;
        for (size_t k = 2; k < fd.size(); k++) p.swap.push_back(fd[k]->base);
        p.reason = khtr::fmt(khtr::tr("FD %d개 → 부팅 점수 최고 = A"), (int)fd.size()) + (fd[0]->has_sys ? khtr::tr("(DOS 시스템 디스크)") : "") + (fd.size() >= 2 ? std::string(", ") + khtr::tr("다음 = B") : std::string()) + (fd.size() > 2 ? std::string(", ") + khtr::tr("나머지 교체 목록") : std::string()) + dupnote;
        if (KH_OTHER_MACHINES && fd[0]->fmt == F_D88 && fd[0]->media == 0x00) { p.kv["machine"] = "pc88"; p.reason += " · PC-88 (2D)"; return p; }   /* K-359: 부팅 디스크가 PC-88 2D면 PC-98 DOS 흐름을 타지 않는다 */
        if (fd[0]->nosys_boot) {   /* t43 (#315 A1): 부트섹터가 「시스템 없음」 - 이 디스크는 스스로 부팅하지 못한다 → 내장 DOS 에 A:/B: 로 장착하고 실행 파일을 찾는다 */
            std::vector<std::string> ra = dos_runlist(*fd[0]), rb; if (fd.size() >= 2) rb = dos_runlist(*fd[1]);
            if (ra.empty() && rb.empty() && fd.size() > 2) {   /* t45x β: A·B 후보 0 이면 교체 목록(swap)에서 실행 파일이 든 첫 디스크를 B 로 올린다(정렬 순서 첫째) */
                for (size_t k = 2; k < fd.size(); k++) { std::vector<std::string> rk = dos_runlist(*fd[k]); if (rk.empty()) continue; std::swap(fd[1], fd[k]); p.disk[1] = fd[1]->base; p.swap.clear(); for (size_t m = 2; m < fd.size(); m++) p.swap.push_back(fd[m]->base); rb = rk; p.reason += " → " + std::string(khtr::tr("swap 에서 실행 디스크 승격")) + ": " + fd[1]->base; break; } }
            const std::vector<std::string> & use = !ra.empty() ? ra : rb; std::string j; for (auto & x : use) { if (!j.empty()) j += ","; j += x; }
            p.kv["dosfd"] = "1"; p.kv["dosdrv"] = fd.size() >= 2 && ra.empty() ? "b" : "a"; p.kv["dosrun"] = j;
            {   /* t43n (#343): 실행 후보가 여럿이면 선택 규칙으로 하나 고른다 - dosrunsz = 이름:크기 목록, dospick = 고른 이름 */
                const ImgInfo & ud = (!ra.empty() || fd.size() < 2) ? *fd[0] : *fd[1];   /* t43t: FD 1장이면 fd[1] 이 없다(범위 밖 접근 = 프로필 생성 중 크래시, rc=5) */ std::vector<RunEnt> ents = dos_runlist_sz(ud); std::string sz; for (auto & x : ents) { if (!sz.empty()) sz += ","; sz += x.name + ":" + std::to_string(x.size); }
                p.kv["dosrunsz"] = sz; if (ents.size() > 1) { std::string pk = dos_pick(ents, ud.base); if (!pk.empty()) p.kv["dospick"] = pk; } }
            if (ra.empty() && rb.empty()) {   /* t43s R2: 루트에 실행이 없고 하위폴더(3개 이하)가 하나만 후보를 가지면 그 폴더로 들어가 실행. 모음 디스크(폴더 4개 이상)는 목록 유지 */
                for (size_t k = 0; k < fd.size() && k < 2; k++) {
                    Fat12 fx; if (!fx.open(*fd[k])) continue; std::vector<DirEnt> rt = fx.root(), dirs; for (auto & e : rt) if (e.dir) dirs.push_back(e);
                    if (dirs.empty() || dirs.size() >= 4) continue; std::string bd, bp; int cnt = 0;
                    for (auto & d : dirs) { std::vector<RunEnt> es; for (auto & e : fx.dir(d.cl)) if (!e.dir && is_exec_name(e.name)) { RunEnt x; x.name = e.name; x.size = e.size; es.push_back(x); }
                        if (es.empty()) continue; std::string pk = dos_pick(es, fd[k]->base); if (pk.empty()) continue; cnt++; bd = d.name; bp = pk; }
                    if (cnt == 1) { p.kv["dosdrv"] = k == 0 ? "a" : "b"; p.kv["dosrun"] = bp; p.kv["dossub"] = bd; p.kv["dospick"] = bp; p.kv["dosrunsz"] = bd + "\\" + bp; j = bp; p.reason += " → " + khtr::fmt(khtr::tr("하위폴더 %s 자동 실행(t43s R2)"), (bd + "\\" + bp).c_str()); break; }
                }
                if (!p.kv.count("dossub")) { std::string ia0 = inst_pick(ra), ib0 = inst_pick(rb); if (ia0.empty() && ib0.empty() && !p.kv.count("doshdd")) p.kv["dosdata"] = "1"; }   /* t43s R5: 실행도 설치기도 없음 = 데이터 전용 가능성 */
            }
            {   /* t43p (#344-3): LHA 자기풀림 EXE 는 FD 에 쓰지 못해 "Write Error A:" 로 멈춘다 → 작품별 호스트 폴더(HDD)를 A: 로 두고 거기서 풀게 한다. 설치기가 있으면 설치기가 우선 */
                if (!p.kv.count("doshdd")) { std::vector<std::string> sx; int other = 0;   /* t43q: 후보가 전부 LHA 자기풀림 EXE 일 때만(모음 디스크·게임 EXE 섞인 디스크·LHA 도구는 제외) */
                    for (size_t k = 0; k < fd.size(); k++) { std::vector<RunEnt> es = dos_runlist_sz(*fd[k]); for (auto & e : es) { std::string u = e.name; for (auto & c : u) c = (char)toupper((unsigned char)c); if (u == "AUTOEXEC.BAT" || u == "CONFIG.SYS") continue; if (inst_rank(u) || u.compare(0, 3, "LHA") == 0 || u.compare(0, 5, "UNLHA") == 0 || u.compare(0, 3, "LHX") == 0 || u.compare(0, 4, "LHEX") == 0 || u.compare(0, 4, "INST") == 0 || u.compare(0, 5, "SETUP") == 0) continue;
                            if (u.size() > 4 && u.substr(u.size() - 4) == ".EXE" && is_lha_sfx(dos_readfile(*fd[k], u))) sx.push_back(k < 2 ? std::string(k == 0 ? "b" : "c") + ":\\" + u : "#" + std::to_string(k) + "|" + u); else if (k < 2) other++; } }
                    if (!sx.empty() && other == 0) { std::string j; for (auto & x : sx) { if (!j.empty()) j += ","; j += x; } p.kv["doshdd"] = "1"; p.kv["dossfx"] = j; p.kv.erase("dospick"); } } }
            {   /* t43c (#330 C1): 설치 프로그램이 있으면 C: = 작품별 호스트 폴더로 두고 설치기를 먼저 돌린다(설치 끝난 폴더는 실행 파일 탐지) */
                std::string ia = inst_pick(ra), ib = inst_pick(rb);
                if (!ia.empty() || !ib.empty()) { p.kv["doshdd"] = "1"; p.kv["dosinst"] = !ia.empty() ? ia : ib; p.kv["dosinstdrv"] = !ia.empty() ? "a" : "b"; p.kv["bootkeys"] = inst_keys(p.kv["dosinst"]);
                    {   /* t43d: BAT 설치기가 %1·%2 를 쓰면 인자를 준다 - 둘이면 「설치기 FD 드라이브 C」, 하나면 「C」 (설치 대상 = C:) */
                        const std::string & in = p.kv["dosinst"]; const ImgInfo & src = (!ia.empty() || fd.size() < 2) ? *fd[0] : *fd[1];
                        if (in.size() > 4 && (in.substr(in.size() - 4) == ".EXE" || in.substr(in.size() - 4) == ".COM") && in.compare(0, 7, "INSTALL") == 0) { p.kv["dosinstargs"] = "@H:"; p.kv["bootkeys"] = "9000:type=y~,16000:type=y~"; }   /* t43f: INSTALL.EXE 류는 「INSTALL A:」(설치 대상 드라이브)가 사용법 */
                        else if (in.size() > 4 && in.substr(in.size() - 4) == ".BAT") { std::string t = dos_readfile(src, in); std::string tn; for (char c : t) if (c != ' ') tn += c; bool a2 = (t.find("%2") != std::string::npos && t.find("\"%2\"") == std::string::npos) || tn.find("\"%2\"==\"\"") != std::string::npos, a1 = t.find("%1") != std::string::npos;
                            if (a2) { p.kv["dosinstargs"] = "@F @H"; p.kv["bootkeys"] = "9000:type=y~,16000:type=y~"; } else if (a1) { p.kv["dosinstargs"] = "@H:"; p.kv["bootkeys"] = "9000:type=y~,16000:type=y~"; } }
                    } }
            }
            p.reason += " → " + std::string(khtr::tr("부트섹터에 DOS 시스템 없음: 내장 DOS 에 A: 장착")) + (j.empty() ? khtr::tr("(실행 파일 못 찾음 - 목록만)") : (use.size() == 1 ? khtr::tr("(실행 1개: 자동 실행)") : khtr::tr("(실행 여럿: 목록)")));
        }
        return p;
    }
    if (!cd.empty()) {
        std::sort(cd.begin(), cd.end(), [](ImgInfo * a, ImgInfo * b) { int pa = cd_pri(*a), pb = cd_pri(*b); if (pa != pb) return pa < pb; return a->base < b->base; });
        p.kv["cd"] = cd[0]->base; p.install_required = false;
        p.reason = std::string(khtr::tr("CD 이미지 → cd= 로 잡음(내장 DOS 의 D:)")) + ": " + cd[0]->base;
        return p;
    }
    if (!bad.empty()) { p.reason = std::string(khtr::tr("미지원 형식만 있음")) + ": " + fmt_name(bad[0]->fmt); return p; }
    p.reason = khtr::tr("이미지 없음"); return p;
}

/* ---------------------------------------------------------------- INI (game.ini / gamedb.ini) */
typedef std::map<std::string, std::map<std::string, std::string> > Ini;   // 섹션 → 키 → 값 (키 소문자)
inline std::string trim(const std::string & s) { size_t a = 0, b = s.size(); while (a < b && (unsigned char)s[a] <= ' ') a++; while (b > a && (unsigned char)s[b - 1] <= ' ') b--; return s.substr(a, b - a); }
/* K-409: files that are there but could not be read. ini_write leaves them alone, so a file full of the user's own values is not replaced by one with only the new line. */
inline std::set<std::string> & ini_unread() { static std::set<std::string> s; return s; }
inline bool ini_load(const std::string & path, Ini & out, std::vector<std::string> * order = NULL) {
    FILE * f = fopen(path.c_str(), "rb"); if (!f) { if (!plat::absent(path)) ini_unread().insert(path); return false; }
    std::string data; char buf[4096]; size_t n; while ((n = fread(buf, 1, sizeof(buf), f)) > 0) data.append(buf, n);
    { const bool bad = ferror(f) != 0; fclose(f); if (bad) { ini_unread().insert(path); return false; } } if (!ini_unread().empty()) ini_unread().erase(path);
    if (data.size() >= 3 && (uint8_t)data[0] == 0xEF && (uint8_t)data[1] == 0xBB && (uint8_t)data[2] == 0xBF) data.erase(0, 3);
    std::string sec; size_t pos = 0;
    while (pos <= data.size()) {
        size_t e = data.find('\n', pos); if (e == std::string::npos) e = data.size();
        std::string ln = trim(data.substr(pos, e - pos)); pos = e + 1;
        if (ln.empty() || ln[0] == ';' || ln[0] == '#') { if (pos > data.size()) break; continue; }
        if (ln[0] == '[' && ln.back() == ']') { sec = trim(ln.substr(1, ln.size() - 2)); if (order && out.find(sec) == out.end()) order->push_back(sec); out[sec]; }
        else { size_t q = ln.find('='); if (q != std::string::npos) { std::string k = trim(ln.substr(0, q)); for (auto & c : k) c = (char)tolower((unsigned char)c); out[sec][k] = trim(ln.substr(q + 1)); } }
        if (pos > data.size()) break;
    }
    return true;
}
inline std::vector<std::string> split_list(const std::string & s, char sep = ',') {
    std::vector<std::string> v; std::string cur;
    for (char c : s) { if (c == sep) { v.push_back(trim(cur)); cur.clear(); } else cur += c; }
    if (!trim(cur).empty() || !v.empty()) v.push_back(trim(cur));
    std::vector<std::string> r; for (auto & x : v) if (!x.empty()) r.push_back(x); return r;
}

/* game.ini 형식 (게임 폴더 또는 DB 의 작품 절 공통):
   [game]
   id=hukyou           title=환세풍광전
   engine=compile_gensei
   disk_a=hukyou_kr.fdi  disk_b=  disk_c=  disk_d=
   boot_drive=A           (A|B|C|D, K-001: 옛 boot 호환)
   swap=a.fdi,b.fdi
   cycles=3000         font=gensei_np2kai_font.bmp   extra=<dosbox conf 한 줄들 ; 로 구분>
   keys=15000:enter,17000:enter     (게임 부팅 후 자동 입력)
   [override]          (전역 설정 위에 얹는 작품별 값 - 화면·소리·패드·배속·글꼴·cycles)
   ratio=0..2 shader=0..2 curve=0..10 scan=0..9 mask=0..3 bgm=0..8 se=0..8 pad=<표> boost=2..8 boostmode=0..2 font=… cycles=…
   [pad]               o=RETURN x=ESC sq=CAPS ...
   never_map=F10,STOP,HELP     (패드·단축키 배정 금지)
*/
/* t36cd: 슬롯 별칭 — fd1/fd2/hd1/hd2 = disk_a/b/c/d, cd1 = cd. 같은 절에 옛 이름이 이미 있으면 옛 이름이 이긴다 */
inline std::map<std::string, std::string> slot_alias(const std::map<std::string, std::string> & g0) {
    std::map<std::string, std::string> g = g0;
    static const char * const al[][2] = { { "fd1", "disk_a" }, { "fd2", "disk_b" }, { "hd1", "disk_c" }, { "hd2", "disk_d" }, { "cd1", "cd" } };
    for (auto & a : al) { auto it = g0.find(a[0]); if (it != g0.end() && g.find(a[1]) == g.end()) g[a[1]] = it->second; }
    return g;
}
static std::set<std::string> g_ex_keys;   /* t48a (#614 ③): 이번 층이 줄로 적은 키(층 끝에서 비운다) */
inline bool apply_ini_section(Profile & p, const std::map<std::string, std::string> & g_in) {
    const std::map<std::string, std::string> g = slot_alias(g_in);
    for (auto & kvx : g) g_ex_keys.insert(kvx.first);
    auto get = [&](const char * k) -> std::string { auto it = g.find(k); return it == g.end() ? std::string() : it->second; };
    auto get2 = [&](const char * nw, const char * old) -> std::string { std::string v = get(nw); return !v.empty() ? v : get(old); };   /* K-001: 새 이름 우선, 옛 이름 호환 */
    if (!get("id").empty()) p.id = get("id");
    if (!get("title").empty()) p.title = get("title");
    if (!get("engine").empty()) p.engine = get("engine");
    const char * dk[4] = { "disk_a", "disk_b", "disk_c", "disk_d" };
    bool any = false;
    for (int i = 0; i < 4; i++) { auto it = g.find(dk[i]); if (it != g.end()) { p.disk[i] = it->second == "-" ? std::string() : it->second; any = true; } }   /* t39: 「-」 = 이 칸을 비운다 */
    if (!get2("boot_drive", "boot").empty()) { char c = (char)toupper((unsigned char)get2("boot_drive", "boot")[0]); if (c >= 'A' && c <= 'D') p.bootletter = c; }   /* K-001 */
    if (g.find("swap") != g.end()) p.swap = split_list(get("swap"));
    if (g.find("ignore") != g.end()) p.ignore = split_list(get("ignore"));
    if (!get("install_required").empty()) p.install_required = get("install_required") == "1";
    if (!get("note").empty()) p.note = get("note");
    for (const char * k : { "w98", "w98_reg", "w98_screen", "w98_ddraw", "w98_d3d", "w98_midi", "w98_vol", "slot_rule", "cd_ide", "cd_end_err", "cd", "bootkeys", "autoexec", "entry", "next", "next_label", "dosmode", "cycles", "font", "font_kind", "font_layout", "extra", "keys", "never_map", "mouse", "machine", "userdisk", "userdisk_keys", "joystick", "sound", "order", "label_a", "label_b", "label_c", "label_d", "container_sha1", "demo", "label_demo", "company", "year", "genre", "patch", "devices", "auto", "grade", "judge", "metasrc", "srcdir", "nk_gid", "block", "jshort", "nk_flags", "nk_media", "boot_gid", "orig", "sig", "auto_note", "curated", "label", "hide", "kind", "tpl", "base", "game_lang", "variant_of", "variant_label", "install", "hdd_mb", "hdd_name", "font_file", "swap_first", "entry_order", "short", "font_group", "fav_note", "dosexe", "dosargs", "dosdev", "cdletter", "slowcpu", "evdiv", "linekey", "linegain", "special", "special_cycles", "special_segment_limits", "special_note", "special_note_en", "special_note_jp", "split_from", "dosdir", "dosid", "pc_speed", "pc_sound", "pc_video" }) if (g.find(k) != g.end()) p.kv[k] = get(k);   /* K-385: split_from — 갈라진 새 줄이 옛 id 사본을 베껴 시작 */   /* K-037: boot_gid·orig — 목록 gid 찾기(#L5 2.5·3단계)용 */   /* K-049: kind=tool (도구 탭 분류) */
    if (p.kv.find("game_lang") == p.kv.end() && g.find("lang") != g.end()) p.kv["game_lang"] = get("lang");   /* K-001: 옛 이름 호환 읽기 */
    { auto c = p.kv.find("cd"); if (c != p.kv.end() && c->second == "-") p.kv.erase(c); }
    return any;
}

/* ---------------------------------------------------------------- 게임 DB: sha1 → 작품 */
struct DbGame { std::string id; std::map<std::string, std::string> g, ov, pad; std::vector<std::pair<std::string, std::string> > media; /* (role, sha1) */ };
inline bool db_load(const std::string & path, std::vector<DbGame> & out) {
    Ini ini; std::vector<std::string> order; if (!ini_load(path, ini, &order)) return false;
    for (auto & s : order) {
        if (s.compare(0, 5, "game:") != 0) continue;
        DbGame d; d.id = s.substr(5); d.g = ini[s];
        auto o = ini.find("override:" + d.id); if (o != ini.end()) d.ov = o->second;
        auto pd = ini.find("pad:" + d.id); if (pd != ini.end()) d.pad = pd->second;
        for (auto & kv : d.g) if (kv.first.compare(0, 6, "media_") == 0) d.media.push_back(std::make_pair(kv.first.substr(6), kv.second));   // media_<역할>=<sha1>[,<sha1>...]
        out.push_back(d);
    }
    return true;
}
inline bool img_is_blank_hdi(const ImgInfo & i) { return i.sha1 == "4a6d98cb08c32fcd400a425793d81cb2f8893e3e"; }   /* K-396: 전부 0인 빈 하드(41906176바이트) — DB 작품으로 맞대지 않는다 */
inline const DbGame * db_find(const std::vector<DbGame> & db, const std::vector<ImgInfo> & imgs) {
    for (auto & d : db) for (auto & m : d.media) for (auto & hs : split_list(m.second)) for (auto & i : imgs) if (!i.sha1.empty() && i.sha1 == hs && !img_is_blank_hdi(i)) return &d;
    return NULL;
}

/* 빌드 3 (#547): 목록 구분 — lang=ko|jp(gamedb 의 sha1 일치 항목 또는 사용자 지정)가 있을 때만 그것, 나머지는 추측하지 않고 빈 값(미분류) */
inline bool & kh_reads_ko() { static bool v = true; return v; }   /* K-420: the menu is in Korean now */
inline bool & kh_font_first_jp() { static bool v = false; return v; }   /* 4890: 첫 실행에서 시스템 언어가 영어·일본어일 때 true(settings.ini font_first=jp). 한국어/기존 설치 = false */
inline std::string eff_lang(const Profile & p) {
    auto g = [&](const char * k) -> std::string { auto it = p.kv.find(k); return it == p.kv.end() ? std::string() : it->second; };
    std::string l = g("game_lang"); if (l.empty()) l = g("lang"); if (l == "ko" || l == "jp") return l;   /* K-001: lang = 옛 이름 호환 */
    return std::string();
}
static std::string g_entry_req;   /* t36cd: --entry <이름> (호스트가 채움) */
static std::string g_userini_override;   /* t39: --userini 로 시험 실행에만 쓰는 user.ini 경로 */
/* t48a (#614 ③): 키별 출처 추적 — 층(자동·DB·game.ini·항목·user.ini·계산)이 끝날 때마다 직전과 값이 달라진 키, 또는 그 층이 줄로 적은 키의 출처를 그 층으로 적고,
   값이 바뀌면 덮인 옛 값(출처)을 쌓는다. 결과는 p.kv 의 __val.<키> · __src.<키> · __cov.<키> 로 호스트에 넘긴다(값이 같은 층은 줄로 적은 경우만 출처가 바뀐다). */
inline std::map<std::string, std::string> src_snap(const Profile & p) {
    std::map<std::string, std::string> m; static const char * const dk[4] = { "disk_a", "disk_b", "disk_c", "disk_d" };
    for (int i = 0; i < 4; i++) if (!p.disk[i].empty()) m[dk[i]] = p.disk[i];
    m["boot_drive"] = std::string(1, p.bootletter);   /* K-001: 작품 부팅 드라이브 (settings boot_global 와 구분) */
    { std::string s; for (auto & x : p.swap) { if (!s.empty()) s += ","; s += x; } if (!s.empty()) m["swap"] = s; }
    if (!p.title.empty()) m["title"] = p.title;
    for (auto & kv : p.kv) { if (kv.first.compare(0, 2, "__") == 0) continue; if (!kv.second.empty()) m[kv.first] = kv.second; }
    for (auto & kv : p.ov) m["[override] " + kv.first] = kv.second;
    for (auto & kv : p.pad) m["[pad] " + kv.first] = kv.second;
    return m;
}
struct SrcTrack {
    std::map<std::string, std::string> last, src, cov;
    void step(const Profile & p, const std::string & tag) {
        std::map<std::string, std::string> now = src_snap(p); std::set<std::string> ks;
        for (auto & kv : now) ks.insert(kv.first); for (auto & kv : last) ks.insert(kv.first);
        for (auto & k : ks) {
            auto a = last.find(k), b = now.find(k); std::string o = a == last.end() ? std::string() : a->second, n = b == now.end() ? std::string() : b->second;
            if (o == n) continue;
            if (!o.empty()) { auto s = src.find(k); std::string c = o + " (" + (s == src.end() ? std::string("자동") : s->second) + ")"; auto cv = cov.find(k); cov[k] = cv == cov.end() ? c : c + " ← " + cv->second; }
            src[k] = tag;
        }
        for (auto & k : g_ex_keys) if (now.count(k)) src[k] = tag;
        g_ex_keys.clear(); last = now;
    }
    void emit(Profile & p) {
        std::set<std::string> ks; for (auto & kv : last) ks.insert(kv.first); for (auto & kv : cov) ks.insert(kv.first);
        for (auto & k : ks) { auto a = last.find(k); p.kv["__val." + k] = a == last.end() ? std::string() : a->second; auto s = src.find(k); p.kv["__src." + k] = s == src.end() ? std::string("자동") : s->second; auto c = cov.find(k); if (c != cov.end()) p.kv["__cov." + k] = c->second; }
    }
};
/* ---------------------------------------------------------------- K-326: 추가 DB (db 폴더의 *.ini, 앱과 따로 갱신)
 * 형식은 gamedb.ini 와 같은 [game:<이름>] 절. 이미지 sha1(media_*) 로 맞춘다. 파일 이름순으로 읽고, 같은 이미지를 둘이 적으면 뒤 파일의 (빈칸 아닌) 칸이 이긴다.
 * 표시용 칸(제목·제작사·소개…)은 늘 쓰고, 실행 설정 칸은 그 절에 verified=1 이 있을 때만 쓴다. 호스트 경로·원시 설정(disk_*·cd·extra·autoexec…)은 받지 않는다. */
struct XDb {
    typedef std::map<std::string, std::string> KV;
    struct Ent { KV meta, run, ov, pad; int sec = 0; };
    std::vector<int> up;   /* 작품 묶음: 같은 이미지를 적은 절끼리는 한 묶음 */
    int root(int i) const { while (up[(size_t)i] != i) i = up[(size_t)i]; return i; }
    int group(const std::string & h) const { auto it = by.find(h); return it == by.end() || it->second.sec <= 0 ? 0 : root(it->second.sec); }   /* 0 = 모름 */
    std::map<std::string, Ent> by; int files = 0, games = 0, bad = 0, verified = 0, bi_files = 0, bi_games = 0;   /* bi_ = 앱에 든 gamedb_ko.ini (K-347) */
    /* K-409: 도스 게임 [dos:<이름>]. 폴더 안의 파일 이름과 sha1 을 둘까지 적고, 다 맞아야 그 게임이다 (file1=이름:sha1 · file2=) */
    struct DosEnt { std::string id; KV meta, run; std::vector<std::pair<std::string, std::string> > files; };
    std::vector<DosEnt> dos;
    const DosEnt * dos_find(const std::string & id) const { for (size_t i = dos.size(); i-- > 0;) if (dos[i].id == id) return &dos[i]; return NULL; }
    void clear() { dos.clear(); by.clear(); up.assign(1, 0); files = games = bad = verified = bi_files = bi_games = 0; }
    static bool text_ok(const std::string & s, size_t cap) {   /* 바른 UTF-8 · 제어 문자 없음 */
        if (s.empty() || s.size() > cap) return false;
        for (size_t i = 0; i < s.size();) { const unsigned char c = (unsigned char)s[i]; int n;
            if (c < 0x20 || c == 0x7F) return false; if (c < 0x80) n = 0; else if (c >= 0xC2 && c <= 0xDF) n = 1; else if (c >= 0xE0 && c <= 0xEF) n = 2; else if (c >= 0xF0 && c <= 0xF4) n = 3; else return false;
            if (i + (size_t)n >= s.size() + (n ? 0 : 1)) return false;
            for (int k = 1; k <= n; k++) if (((unsigned char)s[i + k] & 0xC0) != 0x80) return false; i += (size_t)n + 1; }
        return true; }
    static bool sha_ok(std::string & h) { if (h.size() != 40) return false; for (auto & c : h) { c = (char)tolower((unsigned char)c); if (!isxdigit((unsigned char)c)) return false; } return true; }
    static void put(KV & d, const KV & s) { for (auto & kv : s) d[kv.first] = kv.second; }
    bool load(const std::string & path) {
        { FILE * f = fopen(path.c_str(), "rb"); if (!f) { bad++; return false; } fseek(f, 0, SEEK_END); const long n = ftell(f); fclose(f); if (n < 0 || n > (8L << 20)) { bad++; return false; } }
        Ini ini; std::vector<std::string> order; if (!ini_load(path, ini, &order)) { bad++; return false; }
        static const char * const MK[] = { "title", "title_en", "title_jp", "company", "year", "genre", "patch", "patch_by", "desc", "lang", "font_weight" };   /* K-399: font_weight=bold = 글자를 한 번만 찍는 것을 본 한글판(굵은 탕바를 기본으로) */   /* K-346: patch_by = 패치 만든 이 */   /* K-329: lang = 패치 언어(ko/en/jp/cn) */
        static const char * const RK[] = { "boot", "boot_drive", "keys", "bootkeys", "cycles", "font", "font_kind", "mouse", "joystick", "sound", "never_map", "slowcpu", "special_cycles", "special_segment_limits", "special_note", "special_note_en", "special_note_jp" };   /* K-342: special_* */
        int got = 0;
        for (auto & s : order) if (s.compare(0, 4, "dos:") == 0) {   /* K-409 */
            const KV & g = ini[s]; DosEnt e; e.id = s.substr(4); bool ok = !e.id.empty();
            for (auto k : MK) { auto it = g.find(k); if (it != g.end() && text_ok(it->second, strcmp(k, "desc") == 0 ? 6000 : 300)) e.meta[k] = it->second; }
            for (const char * k : { "dosexe", "dosargs", "cycles", "pc_speed", "pc_sound", "pc_video", "mouse", "never_map" }) { auto it = g.find(k); if (it != g.end() && text_ok(it->second, 200)) e.run[k] = it->second; }
            for (const char * k : { "file1", "file2" }) { auto it = g.find(k); if (it == g.end() || it->second.empty()) continue; const size_t c = it->second.find_last_of(':'); std::string h = c == std::string::npos ? std::string() : trim(it->second.substr(c + 1)), n = c == std::string::npos ? std::string() : trim(it->second.substr(0, c));
                for (auto & ch : n) ch = (char)tolower((unsigned char)ch); if (n.empty() || n.find_first_of("/\\") != std::string::npos || !sha_ok(h)) ok = false; else e.files.push_back(std::make_pair(n, h)); }
            if (ok && !e.files.empty()) { dos.push_back(e); got++; }
        }
        for (auto & s : order) {
            if (s.compare(0, 5, "game:") != 0) continue;
            const KV & g = ini[s]; const std::string id = s.substr(5); Ent e;
            for (auto k : MK) { auto it = g.find(k); if (it != g.end() && text_ok(it->second, strcmp(k, "desc") == 0 ? 6000 : 300)) e.meta[k] = it->second; }
            { auto v = g.find("verified"); if (v != g.end() && v->second == "1") { verified++;
                for (auto k : RK) { auto it = g.find(k); if (it == g.end() || !text_ok(it->second, 2000)) continue;
                    if (strcmp(k, "font") == 0 && it->second.find_first_of("/\\:") != std::string::npos) continue; e.run[k] = it->second; }
                auto o = ini.find("override:" + id); if (o != ini.end()) for (auto & kv : o->second) if (text_ok(kv.second, 300)) e.ov[kv.first] = kv.second;
                auto p = ini.find("pad:" + id); if (p != ini.end()) for (auto & kv : p->second) if (text_ok(kv.second, 300)) e.pad[kv.first] = kv.second; } }
            if (up.empty()) up.push_back(0);
            const int sec = (int)up.size(); up.push_back(sec);
            if (!e.meta.count("lang") && e.meta.count("patch") && e.meta.count("title")) { const std::string & t_ = e.meta["title"]; for (size_t q_ = 0; q_ + 2 < t_.size(); q_++) { const unsigned char c_ = (unsigned char)t_[q_]; if (c_ >= 0xEA && c_ <= 0xED) { e.meta["lang"] = "ko"; break; } } }   /* K-330: 패치판인데 제목이 한글이면 한글판 */
            { auto l_ = e.meta.find("lang"); if (l_ != e.meta.end() && l_->second != "ko" && l_->second != "jp" && l_->second != "en" && l_->second != "cn") e.meta.erase(l_); }
            int sh = 0;
            for (auto & kv : g) if (kv.first.compare(0, 6, "media_") == 0) for (auto h : split_list(kv.second)) if (sha_ok(h)) { Ent & d = by[h]; if (d.sec <= 0) d.sec = sec; else { const int a = root(d.sec), b = root(sec); if (a != b) up[(size_t)std::max(a, b)] = std::min(a, b); } put(d.meta, e.meta); put(d.run, e.run); put(d.ov, e.ov); put(d.pad, e.pad); sh++; }
            if (sh) got++;
        }
        files++; games += got; if (!got) bad++; return got > 0;
    }
    const Ent * find(const std::string & h) const { auto it = by.find(h); return it == by.end() ? NULL : &it->second; }
};
inline XDb & xdb() { static XDb x; return x; }
/* 표시용 칸은 p.kv 의 「__x.」 로 넘긴다(목록 캐시에 같이 남음) */
inline void xdb_meta(Profile & p, const XDb::Ent & e) { for (auto & kv : e.meta) p.kv["__x." + kv.first] = kv.second;
    { auto l = e.meta.find("lang"); if (l != e.meta.end() && (l->second == "ko" || l->second == "jp") && !p.kv.count("game_lang") && !p.kv.count("lang")) p.kv["lang"] = l->second; } }   /* K-330: 언어(글꼴 기본)도 추가 DB 에서. game.ini·user.ini 의 game_lang 이 있으면 그쪽이 이긴다 */
/* K-342: 특별 설정 — 앱이 말없이 맞춰 주던 게임(가이나록 R)과 추가 DB 의 special_* 를 한 곳에서 판정·적용한다.
 * kv: __sp=1 특별 설정이 있는 게임 · __sp.on=1/0 · __sp.ask=1 아직 안 고름 · __sp.note(_en/_jp) 설명 글. 고른 값은 user.ini [game] special=1/0 (없으면 쓴다).
 * 사용자가 같은 값을 직접 정해 두었으면(cycles·segment) 그것을 존중하고 특별 설정이 없는 게임으로 본다. */
inline void special_apply(Profile & p, bool gy) {
    if (p.kv.count("__sp")) return;
    std::string cyc, note, ne, nj; bool seg = false;
    if (gy) { seg = true; note = "메모리 검사를 느슨하게 합니다. 안 쓰면 게임 도중에 꺼질 수 있습니다."; }
    else { auto g = [&](const char * k) { auto it = p.kv.find(k); return it == p.kv.end() ? std::string() : it->second; };
        cyc = g("special_cycles"); seg = g("special_segment_limits") == "0"; note = g("special_note"); ne = g("special_note_en"); nj = g("special_note_jp");
        for (char ch : cyc) if (ch < '0' || ch > '9') { cyc.clear(); break; } if (cyc.size() > 6) cyc.clear(); }
    std::string ex = p.kv.count("extra") ? p.kv["extra"] : std::string(), exl = ex; for (auto & ch : exl) ch = (char)tolower((unsigned char)ch);
    if (exl.find("segment") != std::string::npos) seg = false;
    if (p.kv.count("cycles")) cyc.clear();
    if (cyc.empty() && !seg) return;
    auto sp = p.kv.find("special"); const bool ask = sp == p.kv.end() || (sp->second != "0" && sp->second != "1"), on = ask || sp->second == "1";
    p.kv["__sp"] = "1"; p.kv["__sp.on"] = on ? "1" : "0"; if (ask) p.kv["__sp.ask"] = "1"; p.kv["__sp.note"] = note; p.kv["__sp.note_en"] = ne; p.kv["__sp.note_jp"] = nj;
    if (!on) { p.reason += " + special off"; return; }
    if (seg) { const std::string add = "[cpu]|segment limits=false"; p.kv["extra"] = ex.empty() ? add : ex + "|" + add; p.reason += gy ? " + guynarock-R segment limits=false" : " + special segment limits=false"; }
    if (!cyc.empty()) { p.kv["cycles"] = cyc; p.reason += " + special cycles=" + cyc; }
}
/* K-415: a translated version often changes only some of its disks; the others are the same files as in the original. So one known disk does not make a set the translated version:
 * when every disk of the set is a disk of the original (gamedb_nk), the set is the original. A new version of a translation has a disk that is in neither list and stays what it was. */
inline bool (*&orig_sha())(const std::string &) { static bool (*f)(const std::string &) = NULL; return f; }   /* set by the app when gamedb_nk is loaded */
inline bool orig_set(const std::vector<std::string> & shas) { if (!orig_sha()) return false; bool known = false; int n = 0; for (auto & h : shas) { if (h.empty()) continue; if (!orig_sha()(h)) return false; n++; if (xdb().find(h)) known = true; } return known && n >= 2; }   /* every disk is an original disk. One changed or unknown disk (a new version, a user disk) or one disk alone: not decided here */
inline bool ko_mark(const std::string & base) { std::string b = base; for (auto & c : b) c = (char)tolower((unsigned char)c); for (const char * m : { "(kr", "[kr", "korea", "(k-v", "(k_v", "(k v", "\xed\x95\x9c\xea\xb8\x80" }) if (b.find(m) != std::string::npos) return true; return false; }
/* 프로필 결정 — 우선순위: user.ini > 게임 폴더 game.ini(+entry) > 추가 DB(K-326) > DB(sha1) > 자동. 반환 시 p.src 에 출처. */
inline Profile resolve(const std::string & dir, const std::vector<ImgInfo> & imgs, const std::vector<DbGame> & db, const std::string & id_hint) {
    Profile p = auto_profile(imgs, id_hint);
    SrcTrack st; g_ex_keys.clear(); st.step(p, "자동");   /* t48a (#614 ③) */
    const DbGame * d = db_find(db, imgs);
    if (d) {
        // DB 항목은 디스크 배치를 이미지 파일명 → 슬롯으로 풀어낸다(해시 일치한 이미지의 base 로 치환)
        Profile q = p; q.src = "DB"; apply_ini_section(q, d->g);
        for (auto & kv : d->ov) q.ov[kv.first] = kv.second;
        for (auto & kv : d->pad) q.pad[kv.first] = kv.second;
        q.reason = std::string(khtr::tr("DB 일치")) + ": " + d->id; p = q; st.step(p, "DB");
        p.dbhit_id = d->id; { auto tt = d->g.find("title"); p.dbhit_title = (tt == d->g.end() || tt->second.empty()) ? d->id : tt->second; }
    }
    std::string xkeys; bool orig_ = false; { std::vector<std::string> hs; bool ko = false; for (auto & im : imgs) { if (ko_mark(im.base)) ko = true; if (!im.sha1.empty() && !img_is_blank_hdi(im)) hs.push_back(im.sha1); } orig_ = !ko && orig_set(hs); if (orig_) p.kv["__orig"] = "1"; if (!ko && !hs.empty() && orig_sha()) { bool all = true; for (auto & h : hs) if (!orig_sha()(h)) all = false; if (all) p.kv["__origall"] = "1"; } }
    if (!orig_) for (auto & im : imgs) {   /* K-326: 추가 DB */
        if (im.sha1.empty() || img_is_blank_hdi(im)) continue; const XDb::Ent * x = xdb().find(im.sha1); if (!x) continue;   /* K-396: 빈 하드는 추가 DB와도 맞대지 않는다 */
        xdb_meta(p, *x);
        if (!p.kv.count("game_lang") && !p.kv.count("lang")) { std::string b_ = im.base; for (auto & ch : b_) ch = (char)tolower((unsigned char)ch);   /* K-330: 추가 DB 에 있는 작품인데 언어가 안 적혔으면 파일 이름의 한글판 표지로 */
            for (const char * m_ : { "(kr", "[kr", "korea", "(k-v", "(k_v", "(k v", "\xed\x95\x9c\xea\xb8\x80" }) if (b_.find(m_) != std::string::npos) { p.kv["lang"] = "ko"; p.kv["__x.lang"] = "ko"; break; } }
        if (!x->run.empty()) apply_ini_section(p, x->run);
        { auto k = x->run.find("keys"); if (k != x->run.end()) xkeys = k->second; }
        for (auto & kv : x->ov) p.ov[kv.first] = kv.second;
        for (auto & kv : x->pad) (kv.first.compare(0, 4, "btn_") == 0 ? p.pad_def : p.pad)[kv.first] = kv.second;   /* K-408 */
        st.step(p, "추가 DB"); break;
    }
    Ini gi; if (ini_load(dir + "/game.ini", gi) && gi.count("game")) {
        { auto & g = gi["game"]; if (g.count("disk_a") || g.count("disk_b") || g.count("disk_c") || g.count("disk_d")) { for (auto & d : p.disk) d.clear(); p.swap.clear(); p.kv.erase("keys"); if (!xkeys.empty() && g["auto"] == "1") p.kv["keys"] = xkeys; } }   // game.ini 가 디스크를 정하면 DB/자동 배치는 전부 버린다. K-326: 자동 등록이 적은 디스크 줄이면 추가 DB 의 자동 키는 살린다
        { auto di = gi["game"].find("dosid"); if (di != gi["game"].end()) if (const XDb::DosEnt * de = xdb().dos_find(di->second)) { XDb::Ent t; t.meta = de->meta; xdb_meta(p, t); apply_ini_section(p, de->run); } }   /* K-409 */
        apply_ini_section(p, gi["game"]); p.src = "game.ini"; p.reason = "game.ini";
        if (gi.count("override")) for (auto & kv : gi["override"]) p.ov[kv.first] = kv.second;
        if (gi.count("pad")) for (auto & kv : gi["pad"]) p.pad[kv.first] = kv.second;
        st.step(p, "game.ini");
    }
    /* t39: 실행 항목 [entry:<이름>] — 이름은 한 번만 정한다: --entry/실행 요청(「-」 = 항목 없이 기본) > user.ini [game] entry > game.ini [game] entry > DB entry.
       같은 이름의 항목은 game.ini → user.ini 순으로 키 단위 병합(항목이 디스크 슬롯을 정하면 앞선 배치를 비우고 항목 것으로) */
    {
        Ini gi2, ui; bool hg = ini_load(dir + "/game.ini", gi2), hu = ini_load(g_userini_override.empty() ? dir + "/user.ini" : g_userini_override, ui);
        std::string en = g_entry_req;
        if (en.empty() && hu && ui.count("game") && ui["game"].count("entry")) en = ui["game"]["entry"];
        if (en.empty() && hg && gi2.count("game") && gi2["game"].count("entry")) en = gi2["game"]["entry"];
        if (en.empty() && p.kv.count("entry")) en = p.kv["entry"];
        if (en == "-") en.clear();
        p.kv.erase("entry"); p.kv.erase("entry_name");
        auto apply_entry = [&](Ini & ini, const char * from) {
            if (en.empty()) return;
            auto it = ini.find("entry:" + en); if (it == ini.end()) return;
            const std::map<std::string, std::string> e = slot_alias(it->second);
            if (e.count("disk_a") || e.count("disk_b") || e.count("disk_c") || e.count("disk_d") || e.count("cd")) { for (auto & d : p.disk) d.clear(); p.swap.clear(); p.kv.erase("keys"); p.kv.erase("cd"); }
            apply_ini_section(p, it->second); p.kv["entry_name"] = en; p.reason += std::string(" + entry ") + en + "(" + from + ")"; st.step(p, std::string("entry:") + en + " (" + from + ")");
        };
        if (hg) apply_entry(gi2, "game.ini");
        /* user.ini — 사용자 값이 game.ini·DB 보다 우선. [game] 과 [entry:<이름>] 만 읽는다(디스크 슬롯이 있으면 앞 배치를 비움) */
        if (hu) {
            if (ui.count("game")) {
                const std::map<std::string, std::string> u = slot_alias(ui["game"]);
                if (u.count("disk_a") || u.count("disk_b") || u.count("disk_c") || u.count("disk_d")) { for (auto & d : p.disk) d.clear(); p.swap.clear(); p.kv.erase("keys"); p.kv.erase("cd"); }
                apply_ini_section(p, ui["game"]); p.reason += " + user.ini"; st.step(p, "user.ini");
            }
            apply_entry(ui, "user.ini");
            if (ui.count("override")) for (auto & kv : ui["override"]) p.ov[kv.first] = kv.second;
            if (ui.count("pad")) for (auto & kv : ui["pad"]) p.pad[kv.first] = kv.second;
            st.step(p, "user.ini");
        }
        p.kv.erase("entry");   /* 「entry」 는 이름 지정용 키 - 결과에는 entry_name 만 남긴다 */
    }
    // disk/swap/ignore 값이 sha1(40 hex) 이면 해시가 같은 이미지의 파일 이름으로 바꾼다
    /* K-181 5b: 가이나록 R(한글판 CD)만 [cpu] segment limits=false. 게임 DB에 sha1 항목이 없어도 폴더·원판 이름으로 판정.
     * 사용자 extra에 segment 지정이 있으면 그것을 존중(덮어쓰지 않음). 전역 기본값은 그대로. */
    {
        std::string nm = dir; { size_t s = nm.find_last_of("\\/"); if (s != std::string::npos) nm = nm.substr(s + 1); }
        std::string nl = nm; for (auto & ch : nl) ch = (char)tolower((unsigned char)ch);
        std::string sr0 = p.kv.count("srcdir") ? p.kv["srcdir"] : std::string(), srl = sr0;
        for (auto & ch : srl) ch = (char)tolower((unsigned char)ch);
        /* K-328: 폴더 이름을 바꿔도 걸리게 이미지 파일 이름(영문·한글)으로도 판정 */
        auto gy_ = [](const std::string & v) { return v.find("guynarock") != std::string::npos || v.find("\xea\xb0\x80\xec\x9d\xb4\xeb\x82\x98\xeb\xa1\x9d") != std::string::npos; };
        bool gyh_ = gy_(nl) || gy_(srl); for (auto & im : imgs) { std::string b_ = im.base; for (auto & ch : b_) ch = (char)tolower((unsigned char)ch); if (gy_(b_)) gyh_ = true; }
        { auto c_ = p.kv.find("cd"); if (c_ != p.kv.end()) { std::string b_ = c_->second; for (auto & ch : b_) ch = (char)tolower((unsigned char)ch); if (gy_(b_)) gyh_ = true; } }
        /* K-343: 브란마커·에이미의 cycles=20000 을 뺌. 음성 스트리밍이 멈추지 않는 최소가 4050(K-212)인데 기본 속도가 0.8.0 부터 4500 이라 없어도 끝까지 이어짐(두 게임 켬·끔 비교, 재개/K-326/spwin.sh).
         * 켜 두면 느린 기기에서 오히려 실시간을 못 따라갔다. 이름이 닮은 브란마커 2 에도 까닭 없이 걸렸다. */
        special_apply(p, gyh_);
    }
    auto fix = [&](std::string & v) { if (v.size() == 40) for (auto & im : imgs) if (im.sha1 == v) { v = im.base; break; } };
    for (int i = 0; i < 4; i++) fix(p.disk[i]);
    for (auto & v : p.swap) fix(v);
    for (auto & v : p.ignore) fix(v);
    { auto it = p.kv.find("demo"); if (it != p.kv.end()) fix(it->second); }
    /* K-332: DB 가 적은 디스크 해시가 이 작품 파일에 없을 때(패치가 새로 나와 그 디스크만 바뀐 경우) - 해시 글자를 파일 이름으로 열려다 실패해 꺼졌다.
     * 못 푼 칸이 하나이고, DB 가 가리키지 않은 이미지도 하나뿐이면 그 이미지가 그 칸이다. 그 밖(둘 이상)은 손대지 않는다. */
    {
        auto hex40 = [](const std::string & v) { if (v.size() != 40) return false; for (char c : v) if (!isxdigit((unsigned char)c)) return false; return true; };
        int un = -1, nun = 0; for (int i = 0; i < 4; i++) if (hex40(p.disk[i])) { un = i; nun++; }
        if (nun == 1) {
            std::set<std::string> used; for (int i = 0; i < 4; i++) used.insert(p.disk[i]); for (auto & v : p.swap) used.insert(v); for (auto & v : p.ignore) used.insert(v);
            { auto it = p.kv.find("demo"); if (it != p.kv.end()) used.insert(it->second); }
            const ImgInfo * one = NULL; int nfree = 0; for (auto & im : imgs) if (!used.count(im.base)) { one = &im; nfree++; }
            if (nfree == 1 && one) { p.reason += " + disk " + std::string(1, (char)('A' + un)) + " = " + one->base + " (DB 해시와 다른 판)"; p.disk[un] = one->base; }
        }
    }
    /* t39 (#290): 글꼴 기본값은 목록 구분을 따른다 — 항목의 font= > font_kind= > 목록 기본(한글판 = 번들 한글, 원판 = jp). lang 이 없으면 한글 증거(패치 표기·제목의 「한글」)로 판정 */
    {
        bool hf = p.kv.count("font") && !p.kv["font"].empty(), hk = p.kv.count("font_kind") && !p.kv["font_kind"].empty();
        std::string lg = eff_lang(p); p.kv["lang_eff"] = lg;
        /* t44a (#494): 사용자 「언어」(game_lang=ko/jp)는 저장된 font_kind 보다 먼저 본다 — font= 가 없을 때만. 자동 감지는 game_lang 이 비고 font_kind 도 비었을 때의 기본값 */
        if (!hf) { std::string l0 = p.kv.count("game_lang") ? p.kv["game_lang"] : (p.kv.count("lang") ? p.kv["lang"] : std::string()); if (l0 == "jp") { p.kv["font_kind"] = "jp"; p.kv["font_kind_src"] = "user"; } else if (l0 == "ko") { p.kv["font_kind"] = "kr"; p.kv["font_kind_src"] = "user"; }   /* K-001: lang = 옛 이름 호환 */
          else if (!hk) { if (lg == "ko") { p.kv["font_kind"] = "kr"; p.kv["font_kind_src"] = "list"; }
          else if (l0.empty() && (p.kv.count("dosfd") || p.src == "자동" || (!p.kv.count("dbid") && p.dbhit_id.empty()))) { const bool jp_ = !kh_reads_ko() || kh_font_first_jp() || p.kv.count("__orig") || p.kv.count("__origall") || (p.kv.count("sha1s") && orig_set(split_list(p.kv["sha1s"])));   /* K-420: a renamed Korean disk looks just as unknown as a rare original; people who read Korean get the Korean font unless it is a known original */
              p.kv["font_kind"] = jp_ ? "jp" : "kr"; p.kv["font_kind_src"] = jp_ ? "auto" : "unknown"; }
          else if (l0.empty() && kh_font_first_jp()) { p.kv["font_kind"] = "jp"; p.kv["font_kind_src"] = "first"; } } }   /* 4890: 첫 실행 언어가 영어·일본어면 한글 증거 없는 항목의 글꼴 기본 = 일본어 원판(font=·font_kind=·lang= 가 있으면 그것이 먼저) */   /* t43c (#330-2): 자동·자동등록 + lang 미지정 + 한글 증거 없음 = 일본어 원판 → jp_default */   /* t39ui3: lang 이 명시되지 않은 항목은 옛 동작(번들 한글 글꼴) 유지 - 이관 전 데이터가 일본어 글꼴로 바뀌지 않게 */
    }
    /* K-354: 마우스 기본값은 한곳(resolve)에서 - 게임 폴더 지정으로 등록한 작품(game.ini mouse=required)과 그냥 넣어 둔 작품(아직 game.ini 없음)이 같은 값을 본다. user.ini·game.ini·DB가 정한 것이 있으면 그것이 먼저(위에서 이미 얹힘) */
    if (!p.kv.count("mouse") || p.kv["mouse"].empty()) { p.kv["mouse"] = "required"; p.kv["mouse_src"] = "default"; }
    st.step(p, "계산(언어·글꼴 기본, 해시→파일명)"); st.emit(p);   /* t48a (#614 ③) */
    return p;
}


/* ---------------------------------------------------------------- t39: 실행 방법(항목) 목록 · user.ini 쓰기 */
struct EntInfo { std::string name, label, tag; bool hidden = false, in_game = false, in_user = false; };
inline std::string ini_get(const Ini & ini, const std::string & sec, const char * k) { auto s = ini.find(sec); if (s == ini.end()) return std::string(); auto it = s->second.find(k); return it == s->second.end() ? std::string() : it->second; }
/* game.ini + user.ini 의 [entry:*] 를 모은다. 순서 = user [game] entry_order > game.ini entry_order > 파일 등장 순. def = 기본으로 지정된 항목 이름 */
inline std::vector<EntInfo> list_entries(const std::string & dir, std::string * def = NULL) {
    Ini gi, ui; std::vector<std::string> go, uo; bool hg = ini_load(dir + "/game.ini", gi, &go), hu = ini_load(dir + "/user.ini", ui, &uo);
    std::vector<std::string> names; auto add = [&](const std::string & n) { for (auto & x : names) if (x == n) return; names.push_back(n); };
    std::vector<std::string> ord = split_list(hu ? ini_get(ui, "game", "entry_order") : std::string()); if (ord.empty() && hg) ord = split_list(ini_get(gi, "game", "entry_order"));
    for (auto & n : ord) { if ((hg && gi.count("entry:" + n)) || (hu && ui.count("entry:" + n))) add(n); }
    for (auto & sct : go) if (sct.compare(0, 6, "entry:") == 0) add(sct.substr(6));
    for (auto & sct : uo) if (sct.compare(0, 6, "entry:") == 0) add(sct.substr(6));
    std::vector<EntInfo> r;
    for (auto & n : names) {
        EntInfo e; e.name = n; e.in_game = hg && gi.count("entry:" + n); e.in_user = hu && ui.count("entry:" + n);
        std::string lb = e.in_user ? ini_get(ui, "entry:" + n, "label") : std::string(); if (lb.empty() && e.in_game) lb = ini_get(gi, "entry:" + n, "label"); e.label = lb.empty() ? n : lb;
        std::string hd = e.in_user ? ini_get(ui, "entry:" + n, "hide") : std::string(); if (hd.empty() && e.in_game) hd = ini_get(gi, "entry:" + n, "hide"); e.hidden = hd == "1";
        e.tag = e.in_user && e.in_game ? "수정됨" : e.in_user ? "내 것" : "game.ini";
        r.push_back(e);
    }
    if (def) { std::string d = hu ? ini_get(ui, "game", "entry") : std::string(); if (d.empty() && hg) d = ini_get(gi, "game", "entry"); *def = d; }
    return r;
}
/* user.ini 쓰기: UTF-8, 섹션 순서 유지, 키는 자주 쓰는 순서 → 나머지 가나다. 첫 쓰기 전에 user.ini.bak 보관 */
inline bool ini_write(const std::string & path, const Ini & ini, const std::vector<std::string> & order, const char * header, bool backup = true) {
    if (ini_unread().count(path)) return false;   /* K-409 */
    if (backup) { FILE * t = fopen(path.c_str(), "rb"); if (t) { fclose(t); std::string bk = path + ".bak"; FILE * b = fopen(bk.c_str(), "rb"); if (b) fclose(b); else { FILE * in = fopen(path.c_str(), "rb"); FILE * out = fopen(bk.c_str(), "wb"); if (in && out) { char buf[4096]; size_t n; while ((n = fread(buf, 1, sizeof buf, in)) > 0) fwrite(buf, 1, n, out); } if (in) fclose(in); if (out) fclose(out); } } }
    std::string tmp = path + ".tmp"; FILE * f = fopen(tmp.c_str(), "wb"); if (!f) return false;
    if (header && *header) fprintf(f, "%s\n", header);
    static const char * const pk[] = { "label", "tpl", "base", "entry", "entry_order", "game_lang", "disk_a", "disk_b", "disk_c", "disk_d", "cd", "boot_drive", "demo", "swap", "swap_first", "bootkeys", "autoexec", "install", "hdd_mb", "hdd_name", "font", "font_kind", "font_layout", "font_file", "mouse", "hide", "dosexe", "dosargs" };
    for (auto & sct : order) {
        auto it = ini.find(sct); if (it == ini.end()) continue;
        fprintf(f, "\n[%s]\n", sct.c_str()); std::set<std::string> done;
        for (const char * k : pk) { auto q = it->second.find(k); if (q != it->second.end()) { fprintf(f, "%s=%s\n", k, q->second.c_str()); done.insert(k); } }
        for (auto & kv : it->second) if (!done.count(kv.first)) fprintf(f, "%s=%s\n", kv.first.c_str(), kv.second.c_str());
    }
    bool ok = fflush(f) == 0 && ferror(f) == 0; if (fclose(f) != 0) ok = false;   /* K-400: 다 못 썼으면(디스크 꽉 참) 앞 설정을 그대로 둔다 */
    if (ok) ok = plat::replace_file(tmp, path);   /* K-400: 지우고 옮기는 사이 꺼져 설정이 사라지지 않게 한 번에 덮는다 */
    if (!ok) plat::remove_file(tmp.c_str());
    return ok;
}

/* ---------------------------------------------------------------- t39: 항목 읽기/저장 (user.ini) */
static const char * const UINI_HEADER = "; " KH_FULLNAME " user.ini -- 이 파일은 큐하치가 씁니다(손으로 고쳐도 되나 주석은 저장 때 사라집니다). UTF-8.";
typedef std::map<std::string, std::string> Kv;
/* game.ini → user.ini 순으로 병합한 항목 값. 디스크 슬롯 값 「-」 는 비움. 없으면 false */
inline bool entry_kv(const std::string & dir, const std::string & name, Kv & out, bool * in_game = NULL, bool * in_user = NULL) {
    Ini gi, ui; bool hg = ini_load(dir + "/game.ini", gi), hu = ini_load(dir + "/user.ini", ui); out.clear();
    bool a = hg && gi.count("entry:" + name), b = hu && ui.count("entry:" + name); if (in_game) *in_game = a; if (in_user) *in_user = b;
    if (!a && !b) return false;
    auto put = [&](const Kv & src) {
        Kv u = slot_alias(src); bool slots = u.count("disk_a") || u.count("disk_b") || u.count("disk_c") || u.count("disk_d") || u.count("cd");
        if (slots) for (const char * k : { "disk_a", "disk_b", "disk_c", "disk_d", "cd", "swap", "bootkeys" }) if (!u.count(k)) out.erase(k);
        for (auto & kv : u) { if ((kv.first.compare(0, 5, "disk_") == 0 || kv.first == "cd") && kv.second == "-") out.erase(kv.first); else out[kv.first] = kv.second; }
    };
    if (a) put(gi["entry:" + name]); if (b) put(ui["entry:" + name]);
    {   /* K-001: 옛 키 호환 — 새 이름이 없으면 옛 값을 옮긴다(저장은 새 이름으로) */
        auto mv = [&](const char * nw, const char * old) { if (!out.count(nw) && out.count(old)) out[nw] = out[old]; out.erase(old); };
        mv("boot_drive", "boot"); mv("game_lang", "lang");
    }
    return true;
}
/* 사용자 값 쓰기. kv = 편집기의 전체 값(빈 값은 「없음」). game.ini 가 같은 항목을 정의하면 지워진 칸은 「-」/빈 값으로 덮는다 */
inline bool save_entry(const std::string & dir, const std::string & name, const Kv & kv, const std::string & set_default = std::string(), const std::string & new_order = std::string(), bool order_set = false) {
    Ini gi, ui; std::vector<std::string> uo; ini_load(dir + "/game.ini", gi); ini_load(dir + "/user.ini", ui, &uo);
    Kv base; if (gi.count("entry:" + name)) base = slot_alias(gi["entry:" + name]);
    Kv w;
    for (auto & kv1 : kv) if (!kv1.second.empty()) w[kv1.first] = kv1.second;
    for (const char * k : { "disk_a", "disk_b", "disk_c", "disk_d", "cd" }) if (!w.count(k) && base.count(k) && !base[k].empty() && base[k] != "-") w[k] = "-";
    for (auto & b : base) if (!w.count(b.first) && b.first.compare(0, 5, "disk_") != 0 && b.first != "cd" && !b.second.empty()) w[b.first] = "";
    ui["entry:" + name] = w; if (std::find(uo.begin(), uo.end(), "entry:" + name) == uo.end()) uo.push_back("entry:" + name);
    if (!ui.count("game")) { ui["game"]; uo.insert(uo.begin(), "game"); }
    if (!set_default.empty()) ui["game"]["entry"] = set_default == "-" ? std::string() : set_default;
    if (order_set) { if (new_order.empty()) ui["game"].erase("entry_order"); else ui["game"]["entry_order"] = new_order; }
    return ini_write(dir + "/user.ini", ui, uo, UINI_HEADER);
}
/* 항목 지우기: 사용자 섹션 삭제. game.ini 에 있던 항목이면 hide=1 만 남긴다(원본 불변). reset=true 면 숨김 없이 섹션만 삭제(DB 기본값으로 되돌리기) */
inline bool delete_entry(const std::string & dir, const std::string & name, bool reset) {
    Ini gi, ui; std::vector<std::string> uo; ini_load(dir + "/game.ini", gi); if (!ini_load(dir + "/user.ini", ui, &uo)) { ui.clear(); uo.clear(); }
    bool in_game = gi.count("entry:" + name) > 0;
    ui.erase("entry:" + name); uo.erase(std::remove(uo.begin(), uo.end(), "entry:" + name), uo.end());
    if (!reset && in_game) { ui["entry:" + name]["hide"] = "1"; uo.push_back("entry:" + name); }
    if (ui.count("game")) { if (ui["game"]["entry"] == name && !reset) ui["game"].erase("entry"); auto o = split_list(ui["game"]["entry_order"]); o.erase(std::remove(o.begin(), o.end(), name), o.end()); std::string j; for (auto & x : o) { if (!j.empty()) j += ","; j += x; } if (j.empty()) ui["game"].erase("entry_order"); else ui["game"]["entry_order"] = j; }
    return ini_write(dir + "/user.ini", ui, uo, UINI_HEADER);
}
/* t48e (#646): user.ini [pad] 한 줄 쓰기(빈 값 = 줄 지움). 다른 구역·줄은 그대로 보존 */
inline bool set_pad_key(const std::string & dir, const std::string & key, const std::string & val) {
    Ini ui; std::vector<std::string> uo; if (!ini_load(dir + "/user.ini", ui, &uo)) { ui.clear(); uo.clear(); }
    if (!ui.count("pad")) { ui["pad"]; uo.push_back("pad"); }
    if (val.empty()) ui["pad"].erase(key); else ui["pad"][key] = val;
    if (ui["pad"].empty()) { ui.erase("pad"); uo.erase(std::remove(uo.begin(), uo.end(), "pad"), uo.end()); }
    return ini_write(dir + "/user.ini", ui, uo, UINI_HEADER);
}
/* t48e: user.ini [pad] 의 btn_* 줄만 읽기 */
inline void get_pad_keys(const std::string & dir, std::map<std::string, std::string> & out) {
    out.clear(); Ini ui; if (!ini_load(dir + "/user.ini", ui)) return; auto it = ui.find("pad"); if (it == ui.end()) return;
    for (auto & kv : it->second) if (kv.first.compare(0, 4, "btn_") == 0) out[kv.first] = kv.second;
}
/* t859-K: user.ini [touch] 한 줄 쓰기(빈 값 = 줄 지움). set_pad_key 쌍둥이, 구역만 [touch]. */
inline bool set_touch_key(const std::string & dir, const std::string & key, const std::string & val) {
    Ini ui; std::vector<std::string> uo; if (!ini_load(dir + "/user.ini", ui, &uo)) { ui.clear(); uo.clear(); }
    if (!ui.count("touch")) { ui["touch"]; uo.push_back("touch"); }
    if (val.empty()) ui["touch"].erase(key); else ui["touch"][key] = val;
    if (ui["touch"].empty()) { ui.erase("touch"); uo.erase(std::remove(uo.begin(), uo.end(), "touch"), uo.end()); }
    return ini_write(dir + "/user.ini", ui, uo, UINI_HEADER);
}
/* t859-K: user.ini [touch] 의 btn_touch_* 줄만 읽기 */
inline void get_touch_keys(const std::string & dir, std::map<std::string, std::string> & out) {
    out.clear(); Ini ui; if (!ini_load(dir + "/user.ini", ui)) return; auto it = ui.find("touch"); if (it == ui.end()) return;
    for (auto & kv : it->second) if (kv.first.compare(0, 10, "btn_touch_") == 0) out[kv.first] = kv.second;
}
/* K-384 + K-386: 개별 설정 초기화 — user.ini의 「지움」 열쇠만 한 번에 지운다. user.ini가 없으면 만들지 않고 성공으로 본다(1).
 * 읽을 수 없으면 아무것도 안 쓰고 0을 돌려준다(K-386). 지우기 전에 user.ini.bak으로 지금 파일을 베껴 둔다(덮어씀). 베끼기 실패면 안 지운다.
 * 지움: [game] entry·game_lang·special·slot_rule·linegain·글꼴 열쇠·(boot_how=pick이면 boot_gid·boot_how), [pad]·[touch] 구역째,
 *      [entry:*]의 나머지 열쇠·글꼴·언어·hide. 남김: title_user·tidy_*·entry_order·내 항목의 나머지,
 *      그리고 game.ini에도 있는 항목 구역에서 game.ini와 다른 디스크·CD·install·hdd_mb (따로 붙인 하드가 떼어지면 안의 게임 저장이 안 보인다 — K-386).
 *      그 디스크로 부팅하던 boot_drive도 같이 남긴다. 남은 열쇠가 없으면 그때 구역을 지운다. */
/* K-393: 앱이 만든 설치 하드 이름 <id>_hdd_<숫자>.hdi 의 id(소문자) — 아니면 빈칸. 하드 이름 판정은 여기 하나만 */
inline std::string hdd_app_prefix(const std::string & name) {
    std::string base = name; { size_t sl = base.find_last_of("\\/"); if (sl != std::string::npos) base = base.substr(sl + 1); }
    size_t p = base.rfind("_hdd_"); if (p == std::string::npos || p == 0) return std::string();
    std::string num = base.substr(p + 5); size_t dt = num.find('.'); if (dt == std::string::npos || dt == 0) return std::string();
    for (size_t q = 0; q < dt; q++) if (num[q] < '0' || num[q] > '9') return std::string();
    std::string ext = num.substr(dt + 1); for (auto & ch : ext) ch = (char)tolower((unsigned char)ch);
    if (ext != "hdi") return std::string();
    std::string pre = base.substr(0, p); for (auto & ch : pre) ch = (char)tolower((unsigned char)ch);
    return pre;
}
inline int indiv_reset(const std::string & dir, const std::string & keep_entry = std::string()) {
    const std::string path = dir + "/user.ini";
    Ini gi, ui; std::vector<std::string> uo;
    ini_load(dir + "/game.ini", gi);
    if (!ini_load(path, ui, &uo)) return plat::exists(path) ? 0 : 1;   /* K-387: 파일이 있는데 못 열면(다른 프로그램이 쥐고 있음) 0=못 함, 없으면 1=없음(K-386: 못 읽으면 안 건드린다) */
    const Ini ui0 = ui; const std::vector<std::string> uo0 = uo;   /* K-393: 결과가 지금과 같으면 쓰지 않는다 */
    bool any = false;
    if (ui.count("game")) {
        for (const char * k : { "entry", "game_lang", "special", "slot_rule", "linegain", "font", "font_kind", "font_layout", "font_file" }) if (ui["game"].count(k)) any = true;
        if (ui["game"].count("boot_how") && ui["game"]["boot_how"] == "pick") any = true;
    }
    if (ui.count("pad") || ui.count("touch")) any = true;
    for (auto & kv : ui) {
        if (kv.first.compare(0, 6, "entry:") != 0) continue;
        const bool ingame = gi.count(kv.first) > 0;
        for (auto & ekv : kv.second) {
            const std::string & k = ekv.first;
            if (k == "disk_a" || k == "disk_b" || k == "disk_c" || k == "disk_d" || k == "cd" || k == "install" || k == "hdd_mb") {
                if (ingame && (!gi[kv.first].count(k) || gi[kv.first][k] != ekv.second)) continue;   /* K-386: game.ini와 다른 하드 지정은 남긴다 */
                if (!ingame) continue;
                any = true;   /* game.ini와 같은 값은 지운다 */
            } else if (k == "boot_drive" || k == "boot") {
                if (!ingame) continue;   /* 내 항목의 부팅 지정은 남긴다 */
                const char L = ekv.second.empty() ? 0 : (char)toupper((unsigned char)ekv.second[0]);
                char dk[16]; snprintf(dk, sizeof dk, "disk_%c", (char)tolower((unsigned char)L));
                const bool kept = kv.second.count(dk) && (!gi[kv.first].count(dk) || gi[kv.first][dk] != kv.second[dk]);
                if (!kept) any = true;
            } else if (!ingame && !(k == "font" || k == "font_kind" || k == "font_layout" || k == "font_file" || k == "game_lang" || k == "hide")) continue;   /* 내 항목의 나머지(이름·디스크·부팅·자동입력 등)는 남긴다 */
            else any = true;   /* 나머지 열쇠는 지운다 (내 항목도 글꼴·언어·hide 포함) */
        }
    }
    if (!any) return 2;   /* 지울 것 없음 (바뀐 것 없음) */
    if (ui.count("game")) {
        auto & gm = ui["game"];
        for (const char * k : { "entry", "game_lang", "special", "slot_rule", "linegain", "font", "font_kind", "font_layout", "font_file" }) gm.erase(k);
        if (gm.count("boot_how") && gm["boot_how"] == "pick") { gm.erase("boot_gid"); gm.erase("boot_how"); }
    }
    ui.erase("pad"); ui.erase("touch");
    uo.erase(std::remove(uo.begin(), uo.end(), "pad"), uo.end());
    uo.erase(std::remove(uo.begin(), uo.end(), "touch"), uo.end());
    for (size_t i = 0; i < uo.size();) {
        const std::string & sct = uo[i];
        if (sct.compare(0, 6, "entry:") == 0) {
            auto & ek = ui[sct];
            const bool ingame = gi.count(sct) > 0;
            if (!ingame) {
                for (const char * k : { "font", "font_kind", "font_layout", "font_file", "game_lang", "hide" }) ek.erase(k);
            } else {
                std::set<std::string> kept;
                for (const char * k : { "disk_a", "disk_b", "disk_c", "disk_d", "cd", "install", "hdd_mb" }) if (ek.count(k) && (!gi[sct].count(k) || gi[sct][k] != ek[k])) kept.insert(k);
                /* boot_drive: 그 디스크가 남았으면 같이 남긴다 */
                for (const char * bk : { "boot_drive", "boot" }) {
                    auto it = ek.find(bk); if (it == ek.end() || it->second.empty()) continue;
                    char dk[16]; snprintf(dk, sizeof dk, "disk_%c", (char)tolower((unsigned char)it->second[0]));
                    if (kept.count(dk)) kept.insert(bk);
                }
                for (auto it = ek.begin(); it != ek.end();) { if (kept.count(it->first)) ++it; else it = ek.erase(it); }
            }
            if (ek.empty()) { ui.erase(sct); uo.erase(uo.begin() + i); continue; }
        }
        i++;
    }
    {   /* K-393: 부르는 쪽(ui_env)이 켤 수 있는지 확인한 설치 항목이 있으면 그 이름으로 남긴다 (하드 찾기는 하지 않는다) */
        if (!keep_entry.empty() && ui.count("entry:" + keep_entry)) {
            if (!ui.count("game")) { ui["game"]; uo.insert(uo.begin(), "game"); }
            ui["game"]["entry"] = keep_entry;
        }
    }
    if (ui.count("game") && ui["game"].empty()) { ui.erase("game"); uo.erase(std::remove(uo.begin(), uo.end(), "game"), uo.end()); }
    if (ui == ui0 && uo == uo0) return 2;   /* K-393: 결과가 지금 파일과 같으면 user.ini·user.ini.bak 둘 다 안 건드린다 (두 번 눌러도 첫 .bak 유지) */
    {   /* 베껴 두기 (ini_write의 첫-한-번 백업과 달리 지금 파일로 덮어쓴다) */
        FILE * in = fopen(path.c_str(), "rb"); if (!in) return 0;
        FILE * out = fopen((path + ".bak").c_str(), "wb"); if (!out) { fclose(in); return 0; }
        char buf[8192]; size_t n; bool okb = true;
        while ((n = fread(buf, 1, sizeof buf, in)) > 0) if (fwrite(buf, 1, n, out) != n) { okb = false; break; }
        if (fclose(out) != 0) okb = false;
        fclose(in);
        if (!okb) return 0;
    }
    return ini_write(path, ui, uo, UINI_HEADER, false) ? 1 : 0;
}
inline bool set_game_key(const std::string & dir, const std::string & key, const std::string & val) {
    Ini ui; std::vector<std::string> uo; if (!ini_load(dir + "/user.ini", ui, &uo)) { ui.clear(); uo.clear(); }
    if (!ui.count("game")) { ui["game"]; uo.insert(uo.begin(), "game"); }
    if (val.empty()) ui["game"].erase(key); else ui["game"][key] = val;
    return ini_write(dir + "/user.ini", ui, uo, UINI_HEADER);
}

} // namespace prof
