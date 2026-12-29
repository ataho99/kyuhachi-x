/* settings/kh_fat.h -- K-415: the files inside a disk image (FAT12/16): list, read, and take out. Read only: an image is never opened for writing here.
 * .hdi = header, NEC partition table (second sector, 32 bytes a line), FAT volume · .fdi = header, volume · .hdm/.xdf/.dup/.2hd/.tfd = the volume itself. .d88 and disks with a layout of their own are not read (open() says no). */
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
namespace kfat {
struct Ent { std::string path; uint32_t cl = 0, size = 0; uint16_t date = 0, time = 0; uint8_t attr = 0; bool dir = false; };   /* path: "A/B.C", letters outside plain ASCII as %XX (the disk does not say which code page it is) */
inline uint32_t r16(const uint8_t * p) { return p[0] | p[1] << 8; }
inline uint32_t r32(const uint8_t * p) { return r16(p) | r16(p + 2) << 16; }
struct Vol {
    FILE * f = NULL; uint64_t base = 0, len = 0, fat0 = 0, root0 = 0, data0 = 0; uint32_t bps = 0, spc = 0, rsv = 0, nfat = 0, nroot = 0, spf = 0, ncl = 0; bool f16 = false; std::vector<uint8_t> fat;
    Vol() {} ~Vol() { close(); } Vol(const Vol &) = delete; Vol & operator=(const Vol &) = delete;
    void close() { if (f) fclose(f); f = NULL; fat.clear(); }
    bool rd(uint64_t off, void * p, size_t n) const { if (!f || off + n > len) return false;
#if defined(_WIN32)
        if (_fseeki64(f, (long long)off, SEEK_SET) != 0) return false;
#else
        if (fseeko(f, (off_t)off, SEEK_SET) != 0) return false;
#endif
        return fread(p, 1, n, f) == n; }
    bool vol(uint64_t at) {
        uint8_t b[64]; if (!rd(at, b, 64)) return false; bps = r16(b + 11); spc = b[13]; rsv = r16(b + 14); nfat = b[16]; nroot = r16(b + 17); uint32_t ts = r16(b + 19); if (!ts) ts = r32(b + 32); spf = r16(b + 22);
        if ((bps != 256 && bps != 512 && bps != 1024 && bps != 2048) || !spc || (spc & (spc - 1)) || !rsv || rsv > 64 || nfat < 1 || nfat > 2 || nroot < 16 || nroot > 4096 || !spf || spf > 1024) return false;
        base = at; fat0 = at + (uint64_t)rsv * bps; root0 = fat0 + (uint64_t)nfat * spf * bps; data0 = root0 + (((uint64_t)nroot * 32 + bps - 1) / bps) * bps; if (data0 >= len) return false;
        const uint64_t tot = ts ? (uint64_t)ts * bps : len - at, ds = tot > data0 - at ? tot - (data0 - at) : 0; ncl = (uint32_t)(ds / ((uint64_t)bps * spc)); if (!ncl) return false; f16 = ncl >= 4085;
        fat.resize((size_t)spf * bps); return rd(fat0, fat.data(), fat.size()); }
    bool open(const std::string & p) {
        close(); f = fopen(p.c_str(), "rb"); if (!f) return false;
#if defined(_WIN32)
        _fseeki64(f, 0, SEEK_END); len = (uint64_t)_ftelli64(f);
#else
        fseeko(f, 0, SEEK_END); len = (uint64_t)ftello(f);
#endif
        std::string e = p.size() > 4 ? p.substr(p.size() - 4) : std::string(); for (auto & c : e) if (c >= 'A' && c <= 'Z') c = (char)(c + 32);
        uint8_t h[32]; bool ok = false;
        if (e == ".hdi" && rd(0, h, 32)) { const uint32_t hs = r32(h + 8), ss = r32(h + 16), sp = r32(h + 20), hd = r32(h + 24); std::vector<uint8_t> t(512);
            if (hs >= 32 && hs <= 65536 && (ss == 256 || ss == 512 || ss == 1024) && sp && sp < 256 && hd && hd < 256 && rd((uint64_t)hs + ss, t.data(), t.size()))
                for (int i = 0; i < 16 && !ok; i++) { const uint8_t * q = &t[(size_t)i * 32]; if (!(q[0] & 0x7F)) continue; ok = vol(hs + (((uint64_t)r16(q + 10) * hd + q[9]) * sp + q[8]) * ss) && rootok(); }
            if (!ok) ok = vol(hs) && rootok(); }
        else if (e == ".fdi" && rd(0, h, 32)) ok = vol(r32(h + 8)) && rootok();
        else if (e == ".hdm" || e == ".xdf" || e == ".dup" || e == ".2hd" || e == ".tfd") ok = vol(0) && rootok();
        if (!ok) close(); return ok; }
    bool rootok() { std::vector<Ent> v; return list(v, 1) && !v.empty(); }
    uint32_t next(uint32_t c) const { if (f16) { const size_t o = (size_t)c * 2; return o + 1 < fat.size() ? r16(&fat[o]) : 0xFFFF; } const size_t o = (size_t)c + c / 2; if (o + 1 >= fat.size()) return 0xFFFF; const uint32_t w = r16(&fat[o]), x = c & 1 ? w >> 4 : w & 0xFFF; return x >= 0xFF0 ? 0xFF00 | (x & 0xFF) : x; }
    bool chain(uint32_t c, uint64_t want, std::vector<uint8_t> & out) const {   /* want 0 = to the end (folders) */
        const size_t cs = (size_t)bps * spc; out.clear(); uint32_t n = 0; while (c >= 2 && c < ncl + 2 && n++ <= ncl) { if (want && out.size() >= want) break; const size_t o = out.size(); out.resize(o + cs); if (!rd(data0 + (uint64_t)(c - 2) * cs, &out[o], cs)) return false; c = next(c); }
        if (n > ncl) return false; if (want) { if (out.size() < want) return false; out.resize((size_t)want); } return true; }
    static std::string nm(const uint8_t * e) { std::string a((const char *)e, 8), x((const char *)e + 8, 3); if ((unsigned char)a[0] == 0x05) a[0] = (char)0xE5; while (!a.empty() && a.back() == ' ') a.pop_back(); while (!x.empty() && x.back() == ' ') x.pop_back(); if (!x.empty()) a += "." + x;
        std::string o; for (unsigned char c : a) { if (c <= 0x20 || c > 0x7E || strchr("%/\\:*?\"<>|", c)) { char b[8]; snprintf(b, sizeof b, "%%%02X", c); o += b; } else o += (char)c; } return o; }
    bool walk(const std::vector<uint8_t> & d, const std::string & pre, int depth, std::vector<Ent> & out) const {
        for (size_t i = 0; i + 32 <= d.size(); i += 32) { const uint8_t * e = &d[i]; if (!e[0]) break; if (e[0] == 0xE5 || (e[11] & 0x0F) == 0x0F || (e[11] & 0x08)) continue; if (e[0] == '.') continue;
            bool bad = false; for (int k = 0; k < 11; k++) if (e[k] < 0x20 && !(k == 0 && e[k] == 0x05)) bad = true; if (bad) { if (depth == 0) return false; continue; }
            Ent x; x.path = pre + nm(e); x.cl = r16(e + 26); x.size = r32(e + 28); x.time = (uint16_t)r16(e + 22); x.date = (uint16_t)r16(e + 24); x.attr = e[11]; x.dir = (e[11] & 0x10) != 0; out.push_back(x); if (out.size() > 20000) return false;
            if (x.dir && depth + 1 < maxd) { std::vector<uint8_t> s; if (chain(x.cl, 0, s) && !walk(s, x.path + "/", depth + 1, out)) return false; } }
        return true; }
    mutable int maxd = 1;
    bool list(std::vector<Ent> & out, int depth = 12) const { out.clear(); maxd = depth; std::vector<uint8_t> d((size_t)nroot * 32); return rd(root0, d.data(), d.size()) && walk(d, "", 0, out); }
    bool read(const Ent & e, std::vector<uint8_t> & out) const { out.clear(); return !e.dir && (!e.size || chain(e.cl, e.size, out)); }
};
}
