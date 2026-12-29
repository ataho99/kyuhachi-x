#pragma once
/* kh_font_src_c.h -- K-068: font-source decision in one place.
 * Game-start toast (gh_main_conf) and S_EXTRA ("this work") share this file.
 * No duplicated rules: family tables live in kh_g01/g02_overlay_c.h,
 * sidecar search order matches gh_main_conf K036 (imgdir, games/<id>, disk dir).
 * Priority: G01 > G02 > sidecar-bmp > SILENT (default font, no line shown).
 * NOTE: no Korean string literals in this file (prebuild check2 gate).
 */
#include <cstdio>
#include <cstdint>
#include <string>
#include <vector>
#include "platform/plat.h"
#include "app/kh_g01_overlay_c.h"
#include "app/kh_g02_overlay_c.h"

namespace khfsrc {

enum Kind { SILENT, G01, G02, SIDE };

struct Sidecar { std::string path; std::string from; std::string bad; };   /* bad = 이름은 맞는데 크기가 달라 못 쓴 옆 글꼴 (K-372 알림용) */

/* path -> compare stem: strip directory and extension (DB rule). */
static std::string stem_of(const std::string &b) {
    size_t s = b.find_last_of("\\/:");
    std::string t = (s == std::string::npos) ? b : b.substr(s + 1);
    size_t d = t.find_last_of('.');
    if (d != std::string::npos) t = t.substr(0, d);
    return t;
}

/* K-374: 옆 글꼴은 진짜 글꼴만 받는다 — 크기가 524350/524352 이고 머리가 BM·2048×2048(부호 무시)·1bpp 일 때만.
 * (팩의 524350짜리 332개 전부 이 검사를 통과함을 셈 — scan_pack_bmp.py) */
static bool bmp_header_ok(const std::string &p) {
    FILE * f = fopen(p.c_str(), "rb"); if (!f) return false;
    uint8_t h[62]; size_t n = fread(h, 1, sizeof h, f); fclose(f);
    if (n < 62 || h[0] != 'B' || h[1] != 'M') return false;
    auto rd32 = [](const uint8_t * q) { return (int32_t)((uint32_t)q[0] | ((uint32_t)q[1] << 8) | ((uint32_t)q[2] << 16) | ((uint32_t)q[3] << 24)); };
    const int32_t w = rd32(h + 18), ht = rd32(h + 22);
    const int bpp = h[28] | (h[29] << 8);
    return w == 2048 && (ht == 2048 || ht == -2048) && bpp == 1;
}
static int bmp_state(const std::string &p) {   /* 0 없음/글꼴 아님(조용히) 1 글꼴 2 있음·글꼴 아님(알림 대상) */
    if (p.empty()) return 0;
    uint64_t sz = 0; bool exists = false;
    if (!plat::find_a(p, [&](const plat::DirEnt &e) { if (!e.is_dir) { exists = true; sz = ((uint64_t)e.size_hi << 32) | e.size_lo; } return false; })) return 0;
    if (!exists) return 0;
    if ((sz == 524350 || sz == 524352) && bmp_header_ok(p)) return 1;
    if (sz >= 500000 && sz <= 540000) return 2;   /* 글꼴과 비슷한 크기일 때만 알린다 (화면 그림 768054 등은 조용히) */
    return 0;
}
static bool bmp_ok(const std::string &p) { return bmp_state(p) == 1; }

static bool fam_g01(const std::vector<std::string> &names) {
    for (size_t i = 0; i < names.size(); i++)
        if (!names[i].empty() && g01ov::is_g01_family_key(g01ov::base_key(names[i]))) return true;
    return false;
}

static bool fam_g02(const std::vector<std::string> &names) {
    for (size_t i = 0; i < names.size(); i++)
        if (!names[i].empty() && g02ov::is_g02_family_key(g02ov::base_key(names[i]))) return true;
    return false;
}

/* Sidecar search. disks = full disk/swap paths, imgdir = profile imgdir,
 * games_id_dir = <exedir>\games\<id> (empty = skip). Candidate order per
 * disk: imgdir, games/<id>, disk's own dir. Returns path + source disk. */
static Sidecar find_sidecar(const std::vector<std::string> &disks, const std::string &imgdir, const std::string &games_id_dir) {
    Sidecar r;
    for (size_t bi = 0; bi < disks.size() && r.path.empty(); bi++) {
        std::string st = stem_of(disks[bi]);
        if (st.empty()) continue;
        std::vector<std::string> cp;
        if (!imgdir.empty()) cp.push_back(imgdir + "\\" + st + ".bmp");
        if (!games_id_dir.empty()) cp.push_back(games_id_dir + "\\" + st + ".bmp");
        {
            size_t sl = disks[bi].find_last_of("\\/:");
            if (sl != std::string::npos) {
                std::string dd = disks[bi].substr(0, sl);
                bool abs2 = dd.size() > 1 && (dd[1] == ':' || dd[0] == '\\' || dd[0] == '/');
                cp.push_back(abs2 ? dd + "\\" + st + ".bmp" : imgdir + "\\" + dd + "\\" + st + ".bmp");
            }
        }
        for (size_t ci = 0; ci < cp.size(); ci++) {
            const int st = bmp_state(cp[ci]);
            if (st == 1) { r.path = cp[ci]; r.from = disks[bi]; break; }
            if (st == 2 && r.bad.empty()) r.bad = cp[ci];
        }
    }
    return r;
}

static Kind kind_of(bool g01, bool g02, bool has_side) {
    if (g01) return G01;
    if (g02) return G02;
    if (has_side) return SIDE;
    return SILENT;
}

/* Toast/menu line key (ASCII, registered in strings_ko/en/ja.txt). Empty = no line. */
static const char *toast_key_of(Kind k) {
    if (k == G01) return "fontov_g01";
    if (k == G02) return "fontov_g02";
    if (k == SIDE) return "fontov_side";
    return "";
}

} /* namespace khfsrc */
