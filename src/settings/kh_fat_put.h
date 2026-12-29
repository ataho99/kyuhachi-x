/* settings/kh_fat_put.h -- K-416: put one file back into a disk image (FAT12/16). Works on a COPY that the caller made; the caller swaps it in only when this says "".
 * A file that is already there is replaced; one that is not is made anew when its folder is there and has a free line (K-421: many games make their save file themselves, so a disk that was reset has none). No deleting, no new folders, nothing hidden, none of the files DOS starts from. A read-only or system file is written like any other and keeps those marks (K-421). Everything is checked before the first write and read back after the last one. */
#pragma once
#include "settings/kh_fat.h"
#include <set>
namespace kfat {
inline bool wr_(FILE * f, uint64_t off, const void * p, size_t n) {
#if defined(_WIN32)
    return _fseeki64(f, (long long)off, SEEK_SET) == 0 && fwrite(p, 1, n, f) == n;
#else
    return fseeko(f, (off_t)off, SEEK_SET) == 0 && fwrite(p, 1, n, f) == n;
#endif
}
inline bool clusters(const Vol & v, uint32_t c, std::vector<uint32_t> & out) {   /* the whole chain; false = loops, leaves the disk, or does not end properly */
    out.clear(); std::set<uint32_t> seen; while (true) { if (c < 2 || c >= v.ncl + 2 || !seen.insert(c).second) return false; out.push_back(c); c = v.next(c); if (c >= 0xFFF8) return true; } }
inline bool find_at(const Vol & v, const std::string & path, Ent & e, uint64_t & at) {   /* the 32 bytes of the entry, as a place in the file */
    const uint64_t cs = (uint64_t)v.bps * v.spc; std::vector<uint64_t> bl; for (uint32_t i = 0; i < v.nroot; i++) bl.push_back(v.root0 + (uint64_t)i * 32); size_t s = 0;
    for (;;) { const size_t q = path.find('/', s); const std::string part = path.substr(s, q == std::string::npos ? std::string::npos : q - s); bool hit = false; uint8_t d[32];
        for (uint64_t o : bl) { if (!v.rd(o, d, 32)) return false; if (!d[0]) break; if (d[0] == 0xE5 || (d[11] & 0x0F) == 0x0F || (d[11] & 0x08) || d[0] == '.') continue; if (Vol::nm(d) == part) { hit = true; at = o; break; } }
        if (!hit) return false; e.path = path; e.cl = r16(d + 26); e.size = r32(d + 28); e.time = (uint16_t)r16(d + 22); e.date = (uint16_t)r16(d + 24); e.attr = d[11]; e.dir = (d[11] & 0x10) != 0;
        if (q == std::string::npos) return !e.dir; if (!e.dir) return false; std::vector<uint32_t> ch; if (!clusters(v, e.cl, ch)) return false; bl.clear(); for (uint32_t c : ch) for (uint64_t o = 0; o < cs; o += 32) bl.push_back(v.data0 + (uint64_t)(c - 2) * cs + o); s = q + 1; } }
inline void fat_set(const Vol & v, std::vector<uint8_t> & t, uint32_t c, uint32_t x) {
    if (v.f16) { t[c * 2] = (uint8_t)x; t[c * 2 + 1] = (uint8_t)(x >> 8); return; } const size_t o = c + c / 2; x &= 0xFFF;
    if (c & 1) { t[o] = (uint8_t)((t[o] & 0x0F) | (x << 4)); t[o + 1] = (uint8_t)(x >> 4); } else { t[o] = (uint8_t)x; t[o + 1] = (uint8_t)((t[o + 1] & 0xF0) | (x >> 8)); } }
inline bool dos_file(const std::string & path) {   /* what the disk starts from: must stay where it is */
    std::string u = path; for (auto & c : u) c = (char)toupper((unsigned char)c); for (const char * n : { "IO.SYS", "MSDOS.SYS", "IBMBIO.COM", "IBMDOS.COM", "COMMAND.COM" }) if (u == n) return true; return false; }
/* the 11 letters of a name on the disk, from what Vol::nm() made of them (%XX = one byte) */
inline bool raw83(const std::string & part, uint8_t * o) {
    memset(o, ' ', 11); const size_t dot = part.rfind('.'); int n[2] = { 0, 0 };
    for (size_t i = 0; i < part.size(); i++) { if (i == dot) continue; const int w = dot != std::string::npos && i > dot; unsigned c = (unsigned char)part[i]; if (c == '%') { unsigned h = 0; if (i + 2 >= part.size() || sscanf(part.substr(i + 1, 2).c_str(), "%2X", &h) != 1) return false; c = h; i += 2; }
        if (c < 0x20 || (c >= 'a' && c <= 'z') || n[w] >= (w ? 3 : 8)) return false; o[(w ? 8 : 0) + n[w]++] = (uint8_t)c; }
    if (!n[0]) return false; if (o[0] == 0xE5) o[0] = 0x05; return o[0] != ' ' && Vol::nm(o) == part; }
/* the first free line of the folder that path is in. clr = the line behind it when that one has to be marked as the end */
inline bool slot_new(const Vol & v, const std::string & path, uint64_t & at, uint64_t & clr) {
    const uint64_t cs = (uint64_t)v.bps * v.spc; std::vector<uint64_t> bl; for (uint32_t i = 0; i < v.nroot; i++) bl.push_back(v.root0 + (uint64_t)i * 32); size_t s = 0; uint8_t d[32]; clr = 0;
    for (size_t q; (q = path.find('/', s)) != std::string::npos; s = q + 1) { const std::string part = path.substr(s, q - s); uint32_t cl = 0;
        for (uint64_t o : bl) { if (!v.rd(o, d, 32)) return false; if (!d[0]) break; if (d[0] != 0xE5 && (d[11] & 0x18) == 0x10 && d[0] != '.' && Vol::nm(d) == part) { cl = r16(d + 26); break; } }
        std::vector<uint32_t> ch; if (!cl || !clusters(v, cl, ch)) return false; bl.clear(); for (uint32_t c : ch) for (uint64_t o = 0; o < cs; o += 32) bl.push_back(v.data0 + (uint64_t)(c - 2) * cs + o); }
    for (size_t i = 0; i < bl.size(); i++) { if (!v.rd(bl[i], d, 32)) return false; if (d[0] && d[0] != 0xE5) continue; at = bl[i]; if (!d[0] && i + 1 < bl.size()) clr = bl[i + 1]; return true; }
    return false; }
/* "" = done and read back. Else a short reason: open fat find attr chain full write verify */
inline std::string put(const std::string & img, const std::string & path, const std::vector<uint8_t> & data, uint16_t date, uint16_t time) {
    std::vector<Ent> before; Ent e; uint64_t at = 0; std::vector<uint32_t> ch; std::vector<uint8_t> t; uint64_t fat0, data0; uint32_t bps, spc, spf, nfat; const uint32_t EOCX = 0xFFFF; std::vector<uint32_t> use; bool mk = false; uint64_t clr = 0; uint8_t nd[32] = { 0 };
    {   Vol v; if (!v.open(img) || !v.list(before)) return "open"; bps = v.bps; spc = v.spc; spf = v.spf; nfat = v.nfat; fat0 = v.fat0; data0 = v.data0; t = v.fat;
        if (((uint64_t)(v.ncl + 2) * (v.f16 ? 4 : 3) + 1) / 2 > t.size()) return "fat";   /* a table too short for the disk */
        for (uint32_t k = 1; k < nfat; k++) { std::vector<uint8_t> u(t.size()); if (!v.rd(fat0 + (uint64_t)k * spf * bps, u.data(), u.size()) || u != t) return "fat"; }   /* the two tables already disagree: hands off */
        if (!find_at(v, path, e, at)) { const size_t q = path.rfind('/'); for (auto & o : before) if (o.path == path) return "find"; if (!raw83(path.substr(q == std::string::npos ? 0 : q + 1), nd) || !slot_new(v, path, at, clr)) return "find"; nd[11] = 0x20; e = Ent(); e.path = path; e.attr = 0x20; mk = true; }
        if ((e.attr & 0x02) || dos_file(path)) return "attr";   /* K-421: read-only and system alone are fine: a game can save into such a file (Dinosaur, Korean, hard disk), and only what is in the file is written, never its attributes */
        const uint64_t cs = (uint64_t)bps * spc; if (e.size || e.cl) { if (!clusters(v, e.cl, ch) || (uint64_t)ch.size() * cs < e.size) return "chain"; }
        {   std::set<uint32_t> mine(ch.begin(), ch.end()); for (auto & o : before) { if (o.path == path || !o.cl) continue; std::vector<uint32_t> c2; if (!clusters(v, o.cl, c2) || (!o.dir && (uint64_t)c2.size() * cs < o.size)) return "chain";   /* also catches a table read with the wrong width (12 / 16 bits) */ for (uint32_t c : c2) if (mine.count(c)) return "chain"; } }   /* shared with another file, or another chain is broken */
        const size_t need = (size_t)((data.size() + cs - 1) / cs); use = ch; if (use.size() > need) use.resize(need);
        for (uint32_t c = 2; use.size() < need && c < v.ncl + 2; c++) if (v.next(c) == 0) use.push_back(c);
        if (use.size() < need) return "full";
        for (uint32_t c : ch) fat_set(v, t, c, 0); for (size_t i = 0; i < use.size(); i++) fat_set(v, t, use[i], i + 1 < use.size() ? use[i + 1] : EOCX);
    }
    {   FILE * f = fopen(img.c_str(), "r+b"); if (!f) return "write"; const size_t cs = (size_t)bps * spc; bool ok = true; std::vector<uint8_t> b(cs); uint8_t d[32];
        for (size_t i = 0; ok && i < use.size(); i++) { const size_t o = i * cs, n = data.size() - o < cs ? data.size() - o : cs; std::fill(b.begin(), b.end(), (uint8_t)0); memcpy(b.data(), data.data() + o, n); ok = wr_(f, data0 + (uint64_t)(use[i] - 2) * cs, b.data(), cs); }
        for (uint32_t k = 0; ok && k < nfat; k++) ok = wr_(f, fat0 + (uint64_t)k * spf * bps, t.data(), t.size());
        const uint32_t c0 = use.empty() ? 0 : use[0], n = (uint32_t)data.size(); d[22] = (uint8_t)time; d[23] = (uint8_t)(time >> 8); d[24] = (uint8_t)date; d[25] = (uint8_t)(date >> 8); d[26] = (uint8_t)c0; d[27] = (uint8_t)(c0 >> 8); for (int i = 0; i < 4; i++) d[28 + i] = (uint8_t)(n >> (8 * i));
        if (mk) { const uint8_t z[32] = { 0 }; ok = ok && (!clr || wr_(f, clr, z, 32)) && wr_(f, at, nd, 22); }
        ok = ok && wr_(f, at + 22, d + 22, 10) && fflush(f) == 0; if (fclose(f) != 0) ok = false; if (!ok) return "write"; }
    {   Vol v; std::vector<Ent> after; std::vector<uint8_t> b; if (!v.open(img) || !v.list(after) || after.size() != before.size() + (mk ? 1 : 0)) return "verify"; if (mk) { size_t i = 0; while (i < before.size() && after[i].path == before[i].path) i++; if (after[i].path != path) return "verify"; before.insert(before.begin() + (long)i, e); }   /* the new line, where it came out */
        for (uint32_t k = 0; k < nfat; k++) { std::vector<uint8_t> u(t.size()); if (!v.rd(fat0 + (uint64_t)k * spf * bps, u.data(), u.size()) || u != t) return "verify"; }
        std::set<uint32_t> all; for (size_t i = 0; i < after.size(); i++) { const Ent & a = after[i], & o = before[i]; if (a.path != o.path || a.attr != o.attr) return "verify"; const bool me = a.path == path; if (!me && (a.cl != o.cl || a.size != o.size || a.date != o.date || a.time != o.time)) return "verify";
            if (me && (a.size != data.size() || !v.read(a, b) || b != data)) return "verify"; if (a.cl) { std::vector<uint32_t> c; if (!clusters(v, a.cl, c)) return "verify"; for (uint32_t x : c) if (!all.insert(x).second) return "verify"; } } }
    return std::string();
}
}
