#pragma once
/* app/dfiles_host.h -- K-415: reads the working copies of a game's disks (saves\<game>\disk\) and takes files out of them. For taking out the images are opened for reading only; the original image is read once to tell which files the game changed.
 * Out: saves\<game>\files\<image>\<date-time>\... , a new folder every time, so nothing is ever written over. Names a phone or Windows cannot have are changed; _names.txt says what each was on the disk. */
#include "settings/kh_fat_put.h"
static std::vector<std::string> gh_df_images(int gi) {
    std::vector<std::string> out; if (gi < 0 || gi >= (int)gApp.ui_.games.size()) return out; const ui::UiGame & g = gApp.ui_.games[(size_t)gi]; if (g.id.empty() || g.machine == "pc88" || g.machine == "w98") return out;
    std::vector<std::string> fs; const std::string d = gApp.savedir + "\\" + g.id + "\\disk"; aw::list_dir(d, fs, NULL);
    for (auto & f : fs) { kfat::Vol v; if (aw::img_ext(f) && v.open(aw::join(d, f))) out.push_back(aw::join(d, f)); }
    {   /* K-421: right after "reset disks" there is no work copy yet, but files taken out of that disk may be waiting to go back in: show the original itself (it is only read; gh_df_put makes the work copy) */
        std::vector<std::string> xs, ds; aw::list_dir(gApp.savedir + "\\" + g.id + "\\files", xs, &ds); for (auto & n : ds) { if (g.imgdir.empty() || !aw::img_ext(n) || plat::exists((d + "\\" + n).c_str())) continue; kfat::Vol v; const std::string p = aw::join(g.imgdir, n); if (plat::absent(d + "\\" + n) && v.open(p)) out.push_back(p); } }
    std::sort(out.begin(), out.end()); return out;
}
/* the last line for this disk in origin.ini: the sha1 of the original the work copy was made from, and when (as a DOS date and time) */
static bool gh_df_base(const std::string & dir, const std::string & bn, std::string & sha, uint32_t & made) {
    bool hit = false; FILE * f = fopen((dir + "\\origin.ini").c_str(), "rb"); if (!f) return false; std::vector<char> b(4096);
    while (fgets(b.data(), (int)b.size(), f)) { std::vector<std::string> c(1); for (const char * p = b.data(); *p && *p != '\r' && *p != '\n'; p++) if (*p == '\t') c.push_back(std::string()); else c.back() += *p; if (c.size() < 5 || c[0] != bn) continue; const time_t t = (time_t)strtoll(c[4].c_str(), NULL, 10); const struct tm * m = t > 0 ? localtime(&t) : NULL; if (!m || m->tm_year < 80) continue;
        sha = c[3]; made = (uint32_t)((m->tm_year - 80) << 9 | (m->tm_mon + 1) << 5 | m->tm_mday) << 16 | (uint32_t)(m->tm_hour << 11 | m->tm_min << 5); hit = true; }
    fclose(f); return hit; }
static bool gh_df_can(int gi) {   /* asked at every drawing of the save list: kept for the game that was asked last */
    static std::string id_; static unsigned at_ = 0; static bool ok_ = false; const std::string id = gi >= 0 && gi < (int)gApp.ui_.games.size() ? gApp.ui_.games[(size_t)gi].id : std::string(); const unsigned now = SDL_GetTicks();
    if (id != id_ || !at_ || now - at_ > 5000u) { id_ = id; at_ = now ? now : 1; ok_ = !gh_df_images(gi).empty(); } return ok_; }
static std::string gh_df_safe(const std::string & s);
static std::string gh_df_dir(int gi);
static void gh_df_list(int gi, std::vector<ui::DfRow> & out) {
    out.clear(); const unsigned t0 = SDL_GetTicks(); const ui::UiGame & g = gApp.ui_.games[(size_t)gi];
    for (auto & p : gh_df_images(gi)) { kfat::Vol v, o; std::vector<kfat::Ent> L, M; if (!v.open(p) || !v.list(L)) continue; const std::string bn = aw::base_of(p); std::map<std::string, const kfat::Ent *> om;
        const bool has = !g.imgdir.empty() && o.open(aw::join(g.imgdir, bn)) && o.list(M); if (has) for (auto & e : M) om[e.path] = &e;
        std::string bsha; uint32_t bmade = 0; int repl = -1; const std::string op = aw::join(g.imgdir, bn);   /* repl: the original is another one now than the work copy came from (a new patch was laid over it) */
        for (auto & e : L) { if (e.dir) continue; ui::DfRow r; r.path = e.path; r.disk = bn; r.img = p; r.size = e.size; char b[32]; snprintf(b, sizeof b, "%04d-%02d-%02d %02d:%02d", 1980 + (e.date >> 9), (e.date >> 5) & 15, e.date & 31, e.time >> 11, (e.time >> 5) & 63); r.when = b; r.known = has;
            if (has) { auto it = om.find(e.path); if (it == om.end() || it->second->size != e.size || it->second->date != e.date || it->second->time != e.time) r.changed = true;
                else if (e.size && e.size <= (4u << 20)) { std::vector<uint8_t> a, c; if (v.read(e, a) && o.read(*it->second, c) && a != c) r.changed = true; }
                if (r.changed) { if (repl < 0) repl = gh_df_base(gh_df_dir(gi), bn, bsha, bmade) && !bsha.empty() && gApp.shacache.sha1(op) != bsha ? 1 : 0; if (repl == 1 && it != om.end() && ((uint32_t)e.date << 16 | e.time) < bmade) { r.changed = false; r.older = true; } } }   /* written before the work copy was made: not the game's doing but the earlier original's. Putting it back would undo the new one. A file the new original does not have at all is always offered: it is most likely a save, and the date can be wrong (0.8.3) */
            out.push_back(r); }
        {   /* K-421: taken out before and no longer on the disk (after a reset): a line of its own, so that it can be put back */
            std::set<std::string> have; for (auto & e : L) have.insert(e.path); std::map<std::string, ui::DfRow> miss; const std::string a = gApp.savedir + "\\" + g.id + "\\files\\" + gh_df_safe(bn); std::vector<std::string> fs, ds; aw::list_dir(a, fs, &ds); std::sort(ds.begin(), ds.end());
            for (auto & d : ds) if (FILE * f = fopen((a + "\\" + d + "\\_names.txt").c_str(), "rb")) { char b[2048]; while (fgets(b, sizeof b, f)) { std::string l = b; while (!l.empty() && (l.back() == '\n' || l.back() == '\r')) l.pop_back(); const size_t x = l.find('\t'), y = x == std::string::npos ? x : l.find('\t', x + 1), z = y == std::string::npos ? y : l.find('\t', y + 1); if (z == std::string::npos) continue;
                    ui::DfRow r; r.path = l.substr(x + 1, y - x - 1); const size_t q = r.path.rfind('/'); if (have.count(r.path) || (q != std::string::npos && !have.count(r.path.substr(0, q)))) continue; r.disk = bn; r.img = p; r.size = (uint32_t)strtoul(l.c_str() + y + 1, NULL, 10); r.when = l.substr(z + 1); r.known = has; r.gone = true; miss[r.path] = r; } fclose(f); }
            for (auto & m : miss) out.push_back(m.second); } }
    std::stable_sort(out.begin(), out.end(), [](const ui::DfRow & a, const ui::DfRow & b) { if (a.changed != b.changed) return a.changed; if (a.gone != b.gone) return a.gone; if (a.known != b.known) return !a.known; if (!a.known && a.when != b.when) return a.when > b.when;   /* no original to compare with: newest first, saves come up */
        return a.disk != b.disk ? a.disk < b.disk : a.path < b.path; });
    gh_log("DFILES %s: %d files, %u ms", g.id.c_str(), (int)out.size(), SDL_GetTicks() - t0);
}
static std::string gh_df_safe(const std::string & s) {   /* one part of a path */
    std::string u; for (char c : s.substr(0, s.find('.'))) u += (char)toupper((unsigned char)c); static const char * const R[] = { "CON", "PRN", "AUX", "NUL", "COM1", "COM2", "COM3", "COM4", "COM5", "COM6", "COM7", "COM8", "COM9", "LPT1", "LPT2", "LPT3", "LPT4", "LPT5", "LPT6", "LPT7", "LPT8", "LPT9", "" };
    std::string o = s; for (const char * r : R) if (u == r) { o = "_" + o; break; } while (!o.empty() && (o.back() == '.' || o.back() == ' ')) o.back() = '_'; return o.empty() || o == "_names.txt" ? "_" + o : o; }
static std::string gh_df_get(int gi, const std::vector<ui::DfRow> & rows, const std::vector<int> & pick) {
    const std::string root = gApp.savedir + "\\" + gApp.ui_.games[(size_t)gi].id + "\\files"; plat::LocalTime t = plat::local_now(); char ts[32]; snprintf(ts, sizeof ts, "%04d%02d%02d-%02d%02d%02d", t.year, t.month, t.day, t.hour, t.minute, t.second);
    int ok = 0, bad = 0; std::string first; std::map<std::string, std::string> made; plat::mkdir(root.c_str());
    for (int i : pick) { const ui::DfRow & r = rows[(size_t)i]; auto it = made.find(r.img);
        if (it == made.end()) { const std::string a = root + "\\" + gh_df_safe(r.disk); plat::mkdir(a.c_str()); std::string d = a + "\\" + ts; for (int n = 2; plat::exists(d.c_str()) && n < 100; n++) d = a + "\\" + ts + "-" + std::to_string(n); plat::mkdir(d.c_str()); it = made.insert(std::make_pair(r.img, d)).first; if (first.empty()) first = d; }
        kfat::Vol v; std::vector<kfat::Ent> L; std::vector<uint8_t> b; bool got = false; if (v.open(r.img) && v.list(L)) for (auto & e : L) if (!e.dir && e.path == r.path) { got = v.read(e, b); break; }
        std::string d = it->second, rel; size_t s = 0; for (;;) { const size_t q = r.path.find('/', s); const std::string part = gh_df_safe(r.path.substr(s, q == std::string::npos ? std::string::npos : q - s)); rel += (rel.empty() ? "" : "\\") + part; if (q == std::string::npos) break; d = it->second + "\\" + rel; plat::mkdir(d.c_str()); s = q + 1; }
        const std::string to = it->second + "\\" + rel; if (got) { FILE * f = fopen(to.c_str(), "wb"); got = f && (b.empty() || fwrite(b.data(), 1, b.size(), f) == b.size()); if (f && fclose(f) != 0) got = false; if (!got) plat::remove_file(to.c_str()); }
        if (got) { ok++; if (FILE * f = fopen((it->second + "\\_names.txt").c_str(), "ab")) { std::string l = rel; for (auto & c : l) if (c == '\\') c = '/'; fprintf(f, "%s\t%s\t%u\t%s\r\n", l.c_str(), r.path.c_str(), r.size, r.when.c_str()); fclose(f); } } else bad++; }
    gh_log("DFILES out ok=%d bad=%d -> %s", ok, bad, first.c_str()); std::string m = phr_(bad ? "df_part" : "df_done"); auto rep = [&](const char * k, const std::string & v) { const size_t q = m.find(k); if (q != std::string::npos) m.replace(q, 3, v); };
    std::string sh = first; const size_t q = sh.find(gApp.savedir); if (q == 0) sh = "saves" + sh.substr(gApp.savedir.size()); rep("{N}", std::to_string(ok)); rep("{B}", std::to_string(bad)); rep("{P}", aw::acp_to_u8(sh)); return m;
}
static void gh_pair_stop(int step);   /* state_io.h, test only: 21~25 = the steps of a put */
/* K-416: putting in. disk\_put\ holds: new\ (being made), prev\ (the disk before the last put), first\ (before the very first), mark (a put was made and no state was opened since) */
static std::string gh_df_dir(int gi) { return gApp.savedir + "\\" + gApp.ui_.games[(size_t)gi].id + "\\disk"; }
static void gh_df_vers(int gi, const ui::DfRow & r, std::vector<ui::DfPut> & out) {
    out.clear(); std::vector<uint8_t> now_; { kfat::Vol v; kfat::Ent e; uint64_t at = 0; if (v.open(r.img) && kfat::find_at(v, r.path, e, at)) v.read(e, now_); }
    const std::string a = gApp.savedir + "\\" + gApp.ui_.games[(size_t)gi].id + "\\files\\" + gh_df_safe(r.disk); std::vector<std::string> fs, ds; aw::list_dir(a, fs, &ds); std::sort(ds.begin(), ds.end()); std::reverse(ds.begin(), ds.end());
    for (auto & d : ds) { FILE * f = fopen((a + "\\" + d + "\\_names.txt").c_str(), "rb"); if (!f) continue; char b[2048]; ui::DfPut one; bool hit = false; std::vector<std::pair<std::string, std::string>> all; while (fgets(b, sizeof b, f)) { std::string l = b; while (!l.empty() && (l.back() == '\n' || l.back() == '\r')) l.pop_back(); const size_t p = l.find('\t'), q = p == std::string::npos ? p : l.find('\t', p + 1), z = q == std::string::npos ? q : l.find('\t', q + 1); if (z == std::string::npos) continue; const std::string on = l.substr(p + 1, q - p - 1);
            std::string rel = l.substr(0, p); if (rel.find("..") != std::string::npos) continue; for (auto & c : rel) if (c == '/') c = '\\'; { const std::string pf = a + "\\" + d + "\\" + rel; if (plat::exists(pf.c_str())) all.push_back(std::make_pair(pf, on)); } if (on != r.path || hit) continue; ui::DfPut x; x.file = a + "\\" + d + "\\" + rel; plat::FileInfo fi; if (!plat::stat_file(x.file, fi)) continue; x.label = d; x.size = fi.size_lo; x.when = l.substr(z + 1); if (x.size == now_.size()) { std::vector<uint8_t> w(x.size); FILE * g = fopen(x.file.c_str(), "rb"); x.same = g && (w.empty() || fread(w.data(), 1, w.size(), g) == w.size()) && w == now_; if (g) fclose(g); } one = x; hit = true; } fclose(f); if (!hit) continue;
        one.n = (int)all.size(); if (one.n > 1) { ui::DfPut s = one; s.kind = 3; s.same = false; s.set = all; out.push_back(s); } out.push_back(one); }   /* a save can be several files: all of that time first */
    for (int k = 1; k <= 2; k++) { ui::DfPut x; x.kind = k; x.file = gh_df_dir(gi) + "\\_put\\" + (k == 1 ? "prev" : "first") + "\\" + r.disk; if (plat::exists(x.file.c_str())) out.push_back(x); }
}
static bool gh_df_copy(const std::string & a, const std::string & b) {   /* copied under another name, compared, then renamed: a half copy never has the real name */
    const std::string t = b + ".tmp"; if (plat::copy_file(a, t, true)) { const std::string x = prof::sha1_file(a), y = prof::sha1_file(t); if (!x.empty() && x == y && plat::replace_file(t, b)) return true; } plat::remove_file(t.c_str()); return false; }
static std::string gh_df_n(std::string s, int n) { const size_t q = s.find("{N}"); if (q != std::string::npos) s.replace(q, 3, std::to_string(n)); return s; }
static std::string gh_df_put(int gi, const ui::DfRow & r0, const ui::DfPut & p) {
    ui::DfRow r = r0; if (gApp.boot_tick && gApp.ui_.in_game) return std::string();
    {   const std::string dd = gh_df_dir(gi), wp = aw::join(dd, r.disk); if (r.img != wp) {   /* K-421: the list was made from the original: make the work copy first, the same way as a start does (gh_workpath) */
            plat::mkdir(gApp.savedir.c_str()); plat::mkdir((gApp.savedir + "\\" + gApp.ui_.games[(size_t)gi].id).c_str()); plat::mkdir(dd.c_str()); plat::FileInfo fi; if (!plat::absent(wp) || !plat::stat_file(r.img, fi) || !gh_df_copy(r.img, wp)) return phr_("dfp_space");
            if (FILE * oi = fopen((dd + "\\origin.ini").c_str(), "ab")) { fprintf(oi, "%s\t%s\t%llu\t%s\t%lld\n", r.disk.c_str(), r.img.c_str(), (unsigned long long)(((uint64_t)fi.size_hi << 32) | fi.size_lo), prof::sha1_file(r.img).c_str(), (long long)time(NULL)); fclose(oi); } gh_log("DFPUT work copy made: %s", wp.c_str()); r.img = wp; } }
    if (gApp.boot_tick && gApp.ui_.in_game) return std::string(); const std::string pd = gh_df_dir(gi) + "\\_put", nw = pd + "\\new\\" + r.disk, pv = pd + "\\prev\\" + r.disk, fs = pd + "\\first\\" + r.disk;
    plat::mkdir(pd.c_str()); for (const char * d : { "new", "prev", "first" }) plat::mkdir((pd + "\\" + d).c_str()); std::string why;
    if (p.kind == 1 || p.kind == 2) { if (!gh_df_copy(p.file, nw)) why = "copy"; }
    else if (p.kind == 3) {   /* every file into the one copy; the disk is swapped once, so it is all of them or none */
        const plat::LocalTime t = plat::local_now(); const uint16_t fd = (uint16_t)((t.year - 1980) << 9 | t.month << 5 | t.day), ft = (uint16_t)(t.hour << 11 | t.minute << 5 | t.second / 2); if (!gh_df_copy(r.img, nw)) why = "copy";
        for (auto & s : p.set) { if (!why.empty()) break; std::vector<uint8_t> b, w(1 << 16); FILE * f = fopen(s.first.c_str(), "rb"); if (!f) { why = "read"; break; } size_t n; while ((n = fread(w.data(), 1, w.size(), f)) > 0 && b.size() < (64u << 20)) b.insert(b.end(), w.begin(), w.begin() + n); if (ferror(f)) why = "read"; fclose(f);
            if (why.empty()) { why = kfat::put(nw, s.second, b, fd, ft); gh_log("DFPUT set %s : %u -> %s", s.second.c_str(), (unsigned)b.size(), why.empty() ? "OK" : why.c_str()); } } }
    else { std::vector<uint8_t> b; FILE * f = fopen(p.file.c_str(), "rb"); bool ok = f != NULL; if (f) { std::vector<uint8_t> t(1 << 16); size_t n; while ((n = fread(t.data(), 1, t.size(), f)) > 0 && b.size() < (64u << 20)) b.insert(b.end(), t.begin(), t.begin() + n); if (ferror(f)) ok = false; fclose(f); }
        const plat::LocalTime t = plat::local_now(); const uint16_t fd = (uint16_t)((t.year - 1980) << 9 | t.month << 5 | t.day), ft = (uint16_t)(t.hour << 11 | t.minute << 5 | t.second / 2);
        if (!ok) why = "read"; else if (!gh_df_copy(r.img, nw)) why = "copy"; else why = kfat::put(nw, r.path, b, fd, ft); }
    if (why.empty()) gh_pair_stop(21);
    if (why.empty() && !plat::exists(fs.c_str()) && !gh_df_copy(r.img, fs)) why = "keep";
    if (why.empty()) { gh_pair_stop(22); const std::string t = pv + ".next"; if (!gh_df_copy(r.img, t)) why = "keep"; else if (FILE * m = fopen((pd + "\\mark").c_str(), "wb")) { fclose(m); gh_pair_stop(23); if (!plat::replace_file(nw, r.img)) why = "swap"; else if (gh_pair_stop(24), !plat::replace_file(t, pv)) gh_log("DFPUT prev not renamed"); } else why = "keep"; if (!why.empty()) plat::remove_file(t.c_str()); }
    if (!why.empty()) plat::remove_file(nw.c_str()); gh_log("DFPUT kind=%d %s : %s -> %s", p.kind, r.disk.c_str(), r.path.c_str(), why.empty() ? "OK" : why.c_str());
    if (why.empty()) return p.kind == 3 ? gh_df_n(phr_("dfp_okset"), (int)p.set.size()) : std::string(phr_(p.kind ? "dfp_back" : "dfp_ok")) + (p.kind == 0 && p.n > 1 ? " " + gh_df_n(phr_("dfp_more"), p.n - 1) : std::string()); std::string m = phr_(why == "full" ? "dfp_full" : why == "copy" || why == "keep" || why == "swap" || why == "read" ? "dfp_space" : why == "attr" ? "dfp_attr" : why == "find" ? "dfp_gone" : "dfp_bad"); return m;
}
