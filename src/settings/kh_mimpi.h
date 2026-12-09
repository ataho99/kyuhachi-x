#pragma once
/* kh_mimpi.h -- K-049 (K-041R-s3): MIMPI bundled tool, built-in restore.
 * Bundle bytes come from src/mimpi_bundle.h (generated from the original
 * mimpiv38.lzh + a DEFLATED repack of its 3 members; repack verified
 * byte-identical to the lzh contents at bundle time).
 * Restore extracts the embedded zip with the built-in kh_zip code only:
 * external executable calls = 0 (see body below: fopen/fread/fwrite only).
 * Restored files are verified by size + CRC32 against recorded values
 * (= lzh contents). Existing correct files are never overwritten (7').
 * NOTE: this file must not gain Hangul string literals (prebuild check2).
 */
#include <set>
#include <string>
#include <vector>
#include "mimpi_bundle.h"
#include "settings/kh_zip.h"

namespace mim {

/* tool ids known to this process (filled by the tools scan) */
inline std::set<std::string> & tool_ids() { static std::set<std::string> s; return s; }
inline bool is_tool_id(const std::string & id) { return tool_ids().count(id) != 0; }

inline std::string tools_dir(const std::string & exedir) { return exedir + "\\tools"; }
inline std::string mimpi_dir(const std::string & exedir) { return exedir + "\\tools\\mimpi"; }
inline std::string music_dir(const std::string & exedir) { return exedir + "\\music"; }

inline bool read_all(const std::string & p, std::vector<unsigned char> & o) {
    o.clear();
    FILE * f = fopen(p.c_str(), "rb");
    if (!f) return false;
    char b[16384];
    size_t n;
    while ((n = fread(b, 1, sizeof b, f)) > 0) o.insert(o.end(), b, b + n);
    fclose(f);
    return true;
}
inline bool write_all(const std::string & p, const unsigned char * d, size_t n) {
    FILE * f = fopen(p.c_str(), "wb");
    if (!f) return false;
    bool ok = (n == 0) || (fwrite(d, 1, n, f) == n);
    fclose(f);
    return ok;
}
inline bool path_exists(const std::string & p) {
    FILE * f = fopen(p.c_str(), "rb");
    if (f) fclose(f);
    return f != 0;
}
/* bundled file deploy: write once, never overwrite user files */
inline bool write_bundle_file(const std::string & dst, const unsigned char * d, size_t n) {
    if (path_exists(dst)) return true;
    return write_all(dst, d, n);
}

struct EnsureRes { int made; int kept; bool complete; std::string note; EnsureRes() : made(0), kept(0), complete(false) {} };

/* K-049 ensure/restore. is_restore=true: re-verify every file (missing,
 * size mismatch, or CRC mismatch -> rewrite from the bundle). Intact files
 * are left untouched (mtime preserved). Returns per-file counts. */
inline EnsureRes ensure(const std::string & exedir, bool is_restore) {
    EnsureRes r;
    const std::string td = tools_dir(exedir), md = mimpi_dir(exedir);
    plat::mkdir(td.c_str());
    plat::mkdir(md.c_str());
    plat::mkdir(music_dir(exedir).c_str());
    plat::mkdir((exedir + "\\soundfonts").c_str());
    if (!write_bundle_file(td + "\\mimpiv38.lzh", kMimpiLzh, kMimpiLzhSize))
        r.note += "lzh deploy fail; ";
    if (!write_bundle_file(td + "\\mimpi.zip", kMimpiZip, kMimpiZipSize))
        r.note += "zip deploy fail; ";
    static const char * names[3] = { "MIMPIV38.DOC", "V38.DOC", "MIMPIV3.EXE" };
    static const size_t sizes[3] = { kMimpiFile0Size, kMimpiFile1Size, kMimpiFile2Size };
    static const unsigned long crcs[3] = { kMimpiFile0Crc32, kMimpiFile1Crc32, kMimpiFile2Crc32 };
    zp::Zip z;
    std::string err;
    if (!zp::open(td + "\\mimpi.zip", z, &err)) {
        r.note += std::string("zip open: ") + err;
        return r;
    }
    for (int i = 0; i < 3; i++) {
        const std::string dst = md + "\\" + names[i];
        std::vector<unsigned char> cur;
        bool ok = false;
        if (read_all(dst, cur) && cur.size() == sizes[i] && !cur.empty()) {
            unsigned long c = zp::crc32_update(0, (const uint8_t *)&cur[0], cur.size());
            ok = (c == crcs[i]);
        }
        if (ok) { r.kept++; continue; }
        const zp::Entry * e = 0;
        for (size_t k = 0; k < z.e.size(); k++)
            if (z.e[k].name == names[i]) { e = &z.e[k]; break; }
        if (!e) { r.note += std::string("no entry ") + names[i] + "; "; continue; }
        std::vector<uint8_t> buf;
        std::string er;
        if (!zp::extract(z, *e, buf, er)) { r.note += std::string(names[i]) + ": " + er + "; "; continue; }
        if (!write_all(dst, buf.empty() ? 0 : &buf[0], buf.size())) { r.note += std::string(names[i]) + " write fail; "; continue; }
        r.made++;
    }
    const std::string gi = md + "\\game.ini";
    if (!path_exists(gi)) {
        static const char ini[] =
            "; MIMPI bundled tool (K-049, auto-generated). kind=tool: Tools tab.\r\n"
            "[game]\r\nid=mimpi\r\ntitle=MIMPI\r\nkind=tool\r\nautoexec=MIMPIV3\r\n";
        if (write_all(gi, (const unsigned char *)ini, sizeof(ini) - 1)) r.made++;
        else r.note += "game.ini write fail; ";
    }
    tool_ids().insert("mimpi");
    r.complete = (r.made + r.kept >= 3) && path_exists(gi);
    gh_log("MIMPI %s: dir=%s made=%d kept=%d complete=%d %s",
        is_restore ? "restore" : "ensure", md.c_str(), r.made, r.kept, r.complete ? 1 : 0, r.note.c_str());
    gh_log("MIMPI freeware (c) Onchuu/Saitou, bundled unchanged (see third_party/MIMPI).");
    return r;
}

} /* namespace mim */
