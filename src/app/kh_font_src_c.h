#pragma once
/* kh_font_src_c.h -- K-068: font-source decision in one place.
 * Game-start toast (gh_main_conf) and S_EXTRA ("this work") share this file.
 * No duplicated rules: family tables live in kh_g01/g02_overlay_c.h,
 * sidecar search order matches gh_main_conf K036 (imgdir, games/<id>, disk dir).
 * Priority: G01 > G02 > sidecar-bmp > SILENT (default font, no line shown).
 * NOTE: no Korean string literals in this file (prebuild check2 gate).
 */
#include <cstdio>
#include <string>
#include <vector>
#include "platform/plat.h"
#include "app/kh_g01_overlay_c.h"
#include "app/kh_g02_overlay_c.h"

namespace khfsrc {

enum Kind { SILENT, G01, G02, SIDE };

struct Sidecar { std::string path; std::string from; };

/* path -> compare stem: strip directory and extension (DB rule). */
static std::string stem_of(const std::string &b) {
    size_t s = b.find_last_of("\\/:");
    std::string t = (s == std::string::npos) ? b : b.substr(s + 1);
    size_t d = t.find_last_of('.');
    if (d != std::string::npos) t = t.substr(0, d);
    return t;
}

/* anex86 BMP check, same rule as gh_font_bmp_ok (524350 B, plat::find_a). */
static bool bmp_ok(const std::string &p) {
    if (p.empty()) return false;
    bool ok = false;
    if (!plat::find_a(p, [&](const plat::DirEnt &e) { ok = !e.is_dir && e.size_hi == 0 && e.size_lo == 524350u; return false; })) return false;
    return ok;
}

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
        for (size_t ci = 0; ci < cp.size(); ci++)
            if (bmp_ok(cp[ci])) { r.path = cp[ci]; r.from = disks[bi]; break; }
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
