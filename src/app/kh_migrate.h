#pragma once
/* kh_migrate.h -- K-171b step 3: existing-install migration into the user data folder.
 * Copies (never moves/deletes user originals) saves/<id> trees + user resource files
 * into <root>/..., verifies (count/size/sha), then renames <id>.tmp -> <id>.
 * Only after every copy verifies does the caller switch savedir + write the
 * android.ini migrated= mark LAST. Any failure keeps the old location for next boot.
 * Android-gating is done by callers (khd::android_branch / test env); everything here
 * is platform-neutral (plat:: + khd:: + prof::sha1) so PC diagnostic builds
 * (KH_TEST_ANDROID=1, KH_DATADIR) exercise the same code.
 * NOTE: ASCII literals only (same rule as kh_datadir.h).
 */
#include <string>
#include <vector>
#include <map>
#include <set>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <sys/stat.h>
#if !defined(_WIN32)
#include <sys/statvfs.h>
#endif
#include "app/kh_datadir.h"
#include "platform/plat_fs.h"
#include "settings/kh_prof.h"

namespace khm {

/* root-style subs migrated as resources (saves handled per-id). */
inline const char * const * res_subs(int & n) {
    static const char * const S[6] = { "soundfonts", "midi_roms", "rhythm", "disk-noises", "fonts", "music" };
    n = 6; return S;
}

/* Built-in files (android_ext.h kha_seed_assets T table dsts, normalized sub/rel).
 * These are unpacked from the APK and stay in the app folder; migration skips them.
 * KEEP IN SYNC with the T table (checked by _시험/K-171/check_builtin.py). */
inline const char * const * builtins(int & n) {
    static const char * const B[] = {
        "fonts/kyuhachi_font.bmp", "fonts/kyuhachi_font.fnt", "fonts/kyuhachi_font_sbcs.fnt",
        "fonts/shinonome16_jp.fnt",
        "fonts/menu/galmuri14.bmp", "fonts/menu/galmuri14b.bmp",
        "fonts/menu/galmuri11.bmp", "fonts/menu/galmuri11bold.bmp", "fonts/menu/galmurimono11.bmp",
        "fonts/menu/LICENSE_Galmuri_OFL.md",
        "fonts/menu/mg10.bmp", "fonts/menu/mg10b.bmp",
        "fonts/menu/mg12.bmp", "fonts/menu/mg12b.bmp",
        "fonts/menu/mg15.bmp", "fonts/menu/mg15b.bmp",
        "fonts/menu/OFL_MGalmuri.txt", "fonts/menu/README_MGalmuri.md",
        "fonts/kr_mg15.bmp", "fonts/kr_tangba_bold.bmp", "fonts/kr_maruminya.bmp", "fonts/jp_maruminya.bmp", "fonts/jp_default.bmp",
        "disk-noises/fdd_insert.wav", "disk-noises/fdd_eject.wav", "disk-noises/fdd_read.wav",
        "disk-noises/fdd_spin.wav",
        "disk-noises/hdd_spin.wav", "disk-noises/hdd_spinup.wav",
        "disk-noises/fdd_seek1.wav", "disk-noises/fdd_seek2.wav",
        "disk-noises/hdd_seek1.wav", "disk-noises/hdd_seek2.wav",
        "disk-noises/CREDITS.txt", "disk-noises/CREDITS_hdd.txt",
        "disk-noises/boot_click.wav", "disk-noises/boot_spinup.wav", "disk-noises/hum_loop.wav",
        "disk-noises/boot_noise.wav", "disk-noises/boot_beep.wav",
        "disk-noises/crt_on.wav", "disk-noises/crt_off.wav",
        "disk-noises/CREDITS_boot.txt",
        "music/bach_toccata_fugue.mid", "music/bach_bwv910.mid", "music/grieg_mountain_king.mid",
        "music/beethoven_egmont_overture_orch.mid", "music/beethoven_sym5_1_orch.mid",
        "music/beethoven_sym7_1_orch.mid", "music/beethoven_violin_concerto_orch.mid",
        "music/beethoven_piano_concerto3_orch.mid", "music/beethoven_quartet_op18no4_1.mid",
        "music/MIDI_출처.txt"
    };
    n = (int)(sizeof B / sizeof B[0]); return B;
}
inline bool is_builtin(const std::string & sub, const std::string & rel) {
    std::string k = sub + "/" + rel;
    int n = 0; const char * const * b = builtins(n);
    for (int i = 0; i < n; i++) if (k == b[i]) return true;
    return false;
}

inline std::string norm(const std::string & p) {
    std::string o = p;
    while (o.size() > 1 && (o.back() == '/' || o.back() == '\\')) o.pop_back();
    return o;
}
inline bool same_path(const std::string & a, const std::string & b) {
#if defined(_WIN32)
    /* K-171b-fix3: 구분자 표기(/ \)가 달라도 같은 폴더면 같게 본다. norm은 저장값(ini) 표기를 바꾸지 않으려 그대로. */
    std::string x = a, y = b;
    for (size_t i = 0; i < x.size(); i++) if (x[i] == '/') x[i] = '\\';
    for (size_t i = 0; i < y.size(); i++) if (y[i] == '/') y[i] = '\\';
    return norm(x) == norm(y);
#else
    return norm(a) == norm(b);
#endif
}
/* join with the platform separator of the base side (khd::ujoin rule). */
inline std::string fsjoin(const std::string & base, const std::string & rel) {
    std::string r = rel;
#if defined(_WIN32)
    for (size_t i = 0; i < r.size(); i++) if (r[i] == '/') r[i] = '\\';
#endif
    return khd::ujoin(base, r);
}
inline void mkdirs(const std::string & p) {
    for (size_t i = 0; i <= p.size(); i++) {
        if (i == p.size() || p[i] == '\\' || p[i] == '/') {
            std::string part = p.substr(0, i);
            if (part.empty() || part.back() == ':') continue;
            if (!plat::exists(part)) plat::mkdir(part);
        }
    }
}

struct File { std::string rel; uint64_t size; std::string sha; uint64_t mt; };

/* recursive scan; rel uses '/'. skips transient "*.tmp" files. */
inline bool scan_tree(const std::string & base, std::vector<File> & out, uint64_t & bytes, uint64_t & newest) {
    out.clear(); bytes = 0; newest = 0;
    std::vector<std::string> stack; stack.push_back("");
    while (!stack.empty()) {
        std::string rel = stack.back(); stack.pop_back();
        std::string dir = rel.empty() ? base : fsjoin(base, rel);
        std::vector<std::string> fs, ds;
        plat::list_dir_acp(dir, fs, &ds);
        for (size_t i = 0; i < ds.size(); i++) {
            if (ds[i] == "." || ds[i] == "..") continue;
            stack.push_back(rel.empty() ? ds[i] : rel + "/" + ds[i]);
        }
        for (size_t i = 0; i < fs.size(); i++) {
            if (fs[i] == "." || fs[i] == "..") continue;
            std::string r = rel.empty() ? fs[i] : rel + "/" + fs[i];
            if (r.size() > 4 && r.compare(r.size() - 4, 4, ".tmp") == 0) continue;   /* transient writer artifact */
            std::string fp = fsjoin(base, r);
            struct stat st; if (::stat(fp.c_str(), &st) != 0) return false;
            if ((st.st_mode & S_IFDIR) == S_IFDIR) continue;
            File f; f.rel = r; f.size = (uint64_t)st.st_size; f.mt = (uint64_t)st.st_mtime;
            /* K-171b-fix5: no hashing here - nobody reads f.sha, and it read every save before the first progress frame. copy_file_verify still compares sha per copied file. */
            out.push_back(f);
            bytes += f.size;
            if (f.mt > newest) newest = f.mt;
        }
    }
    for (size_t i = 1; i < out.size(); i++) {   /* deterministic order (logs + crash tests) */
        File t = out[i]; size_t j = i;
        while (j > 0 && out[j - 1].rel > t.rel) { out[j] = out[j - 1]; j--; }
        out[j] = t;
    }
    return true;
}

inline bool remove_tree(const std::string & p) {
    std::vector<std::string> fs, ds;
    plat::list_dir_acp(p, fs, &ds);
    bool ok = true;
    for (size_t i = 0; i < fs.size(); i++) {
        if (fs[i] == "." || fs[i] == "..") continue;
        if (!plat::remove_file(fsjoin(p, fs[i]))) ok = false;
    }
    for (size_t i = 0; i < ds.size(); i++) {
        if (ds[i] == "." || ds[i] == "..") continue;
        if (!remove_tree(fsjoin(p, ds[i]))) ok = false;
    }
    if (!plat::remove_dir(p)) ok = false;
    return ok;
}

/* test injection: KH_TEST_MIGCRASH=<files> aborts after N files, KH_TEST_MIGCRASHB=<bytes> aborts mid-file. */
inline long env_long(const char * name, long dflt) {
    const char * e = std::getenv(name);
    if (!e || !*e) return dflt;
    return atol(e);
}
inline bool copy_file_verify(const std::string & src, const std::string & dst, uint64_t src_size,
                             long crash_files_left, long crash_bytes_left, std::string & err,
                             std::function<void(uint64_t)> * wrote_cb = NULL) {
    if (crash_files_left == 0) { err = "test crash before file"; return false; }
    FILE * a = fopen(src.c_str(), "rb"); if (!a) { err = "open src"; return false; }
    FILE * b = fopen(dst.c_str(), "wb"); if (!b) { fclose(a); err = "open dst"; return false; }
    std::vector<char> buf(1 << 20); bool ok = true; uint64_t wrote = 0;
    for (;;) {
        size_t n = fread(buf.data(), 1, buf.size(), a);
        if (!n) break;
        if (crash_bytes_left >= 0 && wrote + n > (uint64_t)crash_bytes_left) {
            size_t part = (size_t)((uint64_t)crash_bytes_left - wrote);
            if (part && fwrite(buf.data(), 1, part, b) != part) ok = false;
            wrote += part; ok = false; err = "test crash mid-file";
            break;
        }
        if (fwrite(buf.data(), 1, n, b) != n) { ok = false; err = "write"; break; }
        wrote += n;
        if (wrote_cb && *wrote_cb) (*wrote_cb)(wrote);   /* K-171b-fix4: per-MB progress */
    }
    fclose(a);
    if (fclose(b) != 0) { ok = false; err = "close"; }
    if (!ok) return false;   /* partial dst left on purpose (crash simulation) */
    if (wrote != src_size) { plat::remove_file(dst); err = "size"; return false; }
    if (prof::sha1_file(dst) != prof::sha1_file(src)) { plat::remove_file(dst); err = "sha"; return false; }
    return true;
}

inline bool free_bytes(const std::string & dir, uint64_t & out) {
    const char * e = std::getenv("KH_TEST_MIGFREE");
    if (e && *e) { out = (uint64_t)atoll(e); return true; }
    std::string d = norm(dir);
    for (int i = 0; i < 16 && !d.empty() && !plat::exists(d); i++) {
        size_t p = d.find_last_of("\\/");
        if (p == std::string::npos) break;
        d = d.substr(0, p);
        if (!d.empty() && d.back() == ':') { d += "\\"; break; }
    }
    if (d.empty()) return false;
#if defined(_WIN32)
    ULARGE_INTEGER fa, tb, tf;
    if (!GetDiskFreeSpaceExA(d.c_str(), &fa, &tb, &tf)) return false;
    out = (uint64_t)fa.QuadPart; return true;
#else
    struct statvfs sv; if (statvfs(d.c_str(), &sv) != 0) return false;
    out = (uint64_t)sv.f_bavail * (uint64_t)sv.f_frsize; return true;
#endif
}

struct Cfg {
    long crash_after_files;   /* <0 = env/default; >=0 overrides KH_TEST_MIGCRASH */
    long crash_after_bytes;   /* <0 = env/default; >=0 overrides KH_TEST_MIGCRASHB */
    Cfg() : crash_after_files(-1), crash_after_bytes(-1) {}
};
struct Report {
    int rc;   /* 0 nothing-to-do, 1 migrated, -1 failed(keep old), -2 simulated crash */
    std::string err;
    std::vector<std::string> lines;
    int saves_copied, saves_skipped, saves_multi;
    int files_copied, files_skipped, files_builtin;
    uint64_t bytes_copied;
    std::string new_savedir;
    Report() : rc(0), saves_copied(0), saves_skipped(0), saves_multi(0),
               files_copied(0), files_skipped(0), files_builtin(0), bytes_copied(0) {}
};
typedef std::function<void(int, int, const std::string &)> ProgFn;
/* K-171b-fix4: per-buffer progress for the copy loop (draw a real frame + pump events).
 * (id, rel, item_i, item_n, file_wrote, file_size, all_done, all_total).
 * item_i/item_n are 1-based save counters (0/0 = resource phase). Platform-neutral:
 * drawing/pumping is the caller's job; this only reports bytes. */
typedef std::function<void(const std::string &, const std::string &, int, int,
                           uint64_t, uint64_t, uint64_t, uint64_t)> ChunkFn;

struct SaveItem { std::string id, src; std::vector<File> files; uint64_t bytes, newest; bool from_dst;
    SaveItem() : bytes(0), newest(0), from_dst(false) {} };

/* K-171b-fix3: 백업(<id>.prev…)·잔재(<id>.tmp)는 작품 id가 아니다. */
inline bool skip_id_name(const std::string & n) {
    if (n.size() > 4 && n.compare(n.size() - 4, 4, ".tmp") == 0) return true;
    if (n.find(".prev") != std::string::npos) return true;
    return false;
}

/* save_srcs: dirs each holding <id> subdirs. res_jobs: (src_subdir, dst_subdir) pairs. */
inline Report migrate(const std::string & appdir_in, const std::string & root_in,
                      const std::vector<std::string> & save_srcs,
                      const std::vector<std::pair<std::string, std::string> > & res_jobs,
                      const Cfg & cfg, ProgFn prog, ChunkFn chunk = ChunkFn()) {
    Report r;
    std::string appdir = norm(appdir_in), root = norm(root_in);
    if (root.empty()) { r.lines.push_back("no root (skip)"); return r; }
    std::string dst_saves = khd::ujoin(root, "saves");
    { char b[256]; snprintf(b, sizeof b, "start root=%s dst=%s", root.c_str(), dst_saves.c_str()); r.lines.push_back(b); }
    if (plat::exists(dst_saves)) {   /* stale <id>.tmp from a killed run: own artifact, drop it */
        std::vector<std::string> fs, ds; plat::list_dir_acp(dst_saves, fs, &ds);
        for (size_t i = 0; i < ds.size(); i++) {
            if (ds[i].size() > 4 && ds[i].compare(ds[i].size() - 4, 4, ".tmp") == 0) {
                bool ok = remove_tree(fsjoin(dst_saves, ds[i]));
                r.lines.push_back(std::string("stale tmp ") + (ok ? "removed " : "REMOVE-FAIL ") + ds[i]);
                if (!ok) { r.rc = -1; r.err = "stale tmp remove fail"; return r; }
            }
        }
    }
    /* per-id newest source. K-171b-fix3 ①: dst 자체가 원본이면(dst==옛 위치) dst 안의 id도
     * 후보에 넣고 id별로 최신을 비교한다. 밀린 옛 id는 다른 이름으로 보존한다. */
    std::map<std::string, std::vector<SaveItem> > by_id;
    std::set<std::string> seen_src;
    bool dst_is_src = false;
    for (size_t i = 0; i < save_srcs.size(); i++)
        if (same_path(norm(save_srcs[i]), dst_saves)) { dst_is_src = true; break; }
    for (size_t i = 0; i < save_srcs.size(); i++) {
        std::string s = norm(save_srcs[i]);
        if (s.empty() || !plat::exists(s)) continue;
        bool is_dst = same_path(s, dst_saves);
        if (!is_dst) {
            if (s == dst_saves || (s.size() > dst_saves.size() && s.compare(0, dst_saves.size(), dst_saves) == 0 &&
                (s[dst_saves.size()] == '/' || s[dst_saves.size()] == '\\'))) continue;   /* inside dst */
            if (dst_saves.size() > s.size() && dst_saves.compare(0, s.size(), s) == 0 &&
                (dst_saves[s.size()] == '/' || dst_saves[s.size()] == '\\')) continue;   /* dst inside src */
        } else if (!dst_is_src) continue;
        if (!seen_src.insert(s).second) continue;
        std::vector<std::string> fs, ds; plat::list_dir_acp(s, fs, &ds);
        for (size_t k = 0; k < ds.size(); k++) {
            if (ds[k] == "." || ds[k] == "..") continue;
            if (skip_id_name(ds[k])) continue;
            std::string iddir = fsjoin(s, ds[k]);
            struct stat st; if (::stat(iddir.c_str(), &st) != 0 || (st.st_mode & S_IFDIR) != S_IFDIR) continue;
            SaveItem it; it.id = ds[k]; it.src = s; it.from_dst = is_dst;
            if (!scan_tree(iddir, it.files, it.bytes, it.newest)) {
                r.rc = -1; r.err = "scan fail " + iddir; r.lines.push_back(r.err); return r;
            }
            if (it.files.empty()) continue;
            by_id[it.id].push_back(it);
        }
    }
    struct PlanItem { SaveItem it; bool replace; };   /* replace: dst에 옛 id가 있어 보존 뒤 복사 */
    std::vector<PlanItem> plan;
    for (std::map<std::string, std::vector<SaveItem> >::iterator bi = by_id.begin(); bi != by_id.end(); ++bi) {
        bool at_dst = plat::exists(fsjoin(dst_saves, bi->first));
        if (!dst_is_src) {   /* b3 그대로: 대상에 이미 <id>가 있으면 건드리지 않음 */
            if (at_dst) {
                r.saves_skipped++;
                char b[256]; snprintf(b, sizeof b, "skip saves/%s exists at dst", bi->first.c_str());
                r.lines.push_back(b); continue;
            }
            size_t pick = 0;
            for (size_t k = 1; k < bi->second.size(); k++)
                if (bi->second[k].newest > bi->second[pick].newest) pick = k;
            if (bi->second.size() > 1) {
                r.saves_multi++;
                for (size_t k = 0; k < bi->second.size(); k++) {
                    if (k == pick) continue;
                    r.lines.push_back(std::string("stay ") + bi->second[k].src + " (older " + bi->first + ")");
                }
            }
            PlanItem pi; pi.it = bi->second[pick]; pi.replace = false;
            plan.push_back(pi);
            continue;
        }
        /* K-171b-fix3 ①: 대상이 원본 위치면 id별로 최신 비교. dst가 최신이면 유지,
         * 바깥이 더 새로우면 옛 dst id는 다른 이름으로 보존하고 복사한다. */
        const SaveItem * own = NULL;
        size_t best = (size_t)-1;
        for (size_t k = 0; k < bi->second.size(); k++) {
            if (bi->second[k].from_dst) { own = &bi->second[k]; continue; }
            if (best == (size_t)-1 || bi->second[k].newest > bi->second[best].newest) best = k;
        }
        for (size_t k = 0; k < bi->second.size(); k++) {
            if (k == best || bi->second[k].from_dst) continue;
            r.lines.push_back(std::string("stay ") + bi->second[k].src + " (older " + bi->first + ")");
        }
        if (best != (size_t)-1 && bi->second.size() > 1) r.saves_multi++;
        uint64_t own_new = own ? own->newest : 0;
        if (best != (size_t)-1 && (!at_dst || bi->second[best].newest > own_new)) {
            PlanItem pi; pi.it = bi->second[best]; pi.replace = at_dst;
            plan.push_back(pi);
            if (at_dst) {
                char b[300]; snprintf(b, sizeof b, "replace saves/%s (dst older, preserve)", bi->first.c_str());
                r.lines.push_back(b);
            }
        } else {
            r.saves_skipped++;
            char b[256]; snprintf(b, sizeof b, "keep saves/%s (dst newest)", bi->first.c_str());
            r.lines.push_back(b);
        }
    }
    /* resources: missing-only, builtins excluded. */
    struct RF { std::string src, dst, sub, rel; uint64_t size, mt; };
    std::vector<RF> rplan;
    std::set<std::string> seen_job;
    std::map<std::string, size_t> dst_idx;   /* K-171b-fix2: 같은 목적지는 최신 1개만(먼저 깐 seed와 사용자 수정본이 다를 때 abort 방지) */
    for (size_t i = 0; i < res_jobs.size(); i++) {
        std::string ss = norm(res_jobs[i].first), dd = norm(res_jobs[i].second);
        if (ss.empty() || dd.empty() || same_path(ss, dd) || !plat::exists(ss)) continue;
        if (!seen_job.insert(ss + "\n" + dd).second) continue;
        size_t p = dd.find_last_of("\\/");
        std::string sub = (p == std::string::npos) ? dd : dd.substr(p + 1);
        std::vector<File> fs; uint64_t by = 0, nw = 0;
        if (!scan_tree(ss, fs, by, nw)) { r.rc = -1; r.err = "scan fail " + ss; r.lines.push_back(r.err); return r; }
        for (size_t k = 0; k < fs.size(); k++) {
            std::string rel = fs[k].rel;
            for (size_t q = 0; q < rel.size(); q++) if (rel[q] == '\\') rel[q] = '/';
            if (is_builtin(sub, rel)) { r.files_builtin++; continue; }
            if (plat::exists(fsjoin(dd, fs[k].rel))) { r.files_skipped++; continue; }
            RF x; x.src = fsjoin(ss, fs[k].rel); x.dst = fsjoin(dd, fs[k].rel);
            x.sub = sub; x.rel = rel; x.size = fs[k].size; x.mt = fs[k].mt;
            std::map<std::string, size_t>::iterator di = dst_idx.find(x.dst);
            if (di == dst_idx.end()) { dst_idx[x.dst] = rplan.size(); rplan.push_back(x); }
            else if (x.mt > rplan[di->second].mt) {
                r.lines.push_back(std::string("dup-older ") + rplan[di->second].src);
                r.files_skipped++;
                rplan[di->second] = x;
            } else {
                r.lines.push_back(std::string("dup-older ") + x.src);
                r.files_skipped++;
            }
        }
    }
    if (plan.empty() && rplan.empty()) {
        bool all0 = !by_id.empty();
        for (std::map<std::string, std::vector<SaveItem> >::iterator bi = by_id.begin(); bi != by_id.end(); ++bi)
            if (!plat::exists(fsjoin(dst_saves, bi->first))) { all0 = false; break; }
        bool dst_has0 = false;
        if (plat::exists(dst_saves)) {
            std::vector<std::string> efs, eds; plat::list_dir_acp(dst_saves, efs, &eds);
            dst_has0 = !efs.empty() || !eds.empty();
        }
        if (!all0 && !dst_has0) { r.lines.push_back("nothing to migrate"); return r; }
    }
    uint64_t need = 0;
    for (size_t i = 0; i < plan.size(); i++) need += plan[i].it.bytes;
    for (size_t i = 0; i < rplan.size(); i++) need += rplan[i].size;
    uint64_t free = 0;
    if (!free_bytes(root, free)) { r.rc = -1; r.err = "free space unknown"; r.lines.push_back(r.err); return r; }
    { char b[256]; snprintf(b, sizeof b, "space need=%llu free=%llu saves=%u resfiles=%u",
        (unsigned long long)need, (unsigned long long)free, (unsigned)plan.size(), (unsigned)rplan.size());
      r.lines.push_back(b); }
    if (free < need) { r.rc = -1; r.err = "no space"; r.lines.push_back(r.err); return r; }
    const uint64_t all_total = need;   /* K-171b-fix4: chunk progress denominator (saves + resources) */
    uint64_t all_done = 0;
    const bool has_chunk = (bool)chunk;
    long crash_files = cfg.crash_after_files >= 0 ? cfg.crash_after_files : env_long("KH_TEST_MIGCRASH", -1);
    long crash_bytes = cfg.crash_after_bytes >= 0 ? cfg.crash_after_bytes : env_long("KH_TEST_MIGCRASHB", -1);
    long copied = 0;
    mkdirs(dst_saves);
    /* K-171b-fix3 ②: 1단계 전부 모아(staged) 검증 뒤 2단계에서 한꺼번에 교체한다.
     * 중간 실패·강제 종료 뒤 옛 위치에서 더 플레이해도 재시도가 전부 다시 복사하므로
     * 그 사이 진행이 빠지지 않는다(옛 위치 원본은 손대지 않음). */
    for (size_t i = 0; i < plan.size(); i++) {
        if (prog) prog((int)i + 1, (int)plan.size(), plan[i].it.id);
        { char b[300]; snprintf(b, sizeof b, "stage %u/%u id=%s files=%u bytes=%llu from=%s",
            (unsigned)i + 1, (unsigned)plan.size(), plan[i].it.id.c_str(),
            (unsigned)plan[i].it.files.size(), (unsigned long long)plan[i].it.bytes, plan[i].it.src.c_str());
          r.lines.push_back(b); }
        std::string tmp = fsjoin(dst_saves, plan[i].it.id + ".tmp");
        std::string fin = fsjoin(dst_saves, plan[i].it.id);
        if (plat::exists(tmp) && !remove_tree(tmp)) { r.rc = -1; r.err = "tmp remove fail"; return r; }
        if (!plan[i].replace && plat::exists(fin)) { r.saves_skipped++; r.lines.push_back("skip late-exists " + plan[i].it.id); continue; }
        bool fail = false;
        for (size_t k = 0; k < plan[i].it.files.size() && !fail; k++) {
            std::string d = fsjoin(tmp, plan[i].it.files[k].rel);
            size_t p = d.find_last_of("\\/");
            if (p != std::string::npos) mkdirs(d.substr(0, p));
            std::string e;
            long bl = (crash_bytes >= 0 && copied == 0 && i == 0) ? crash_bytes : -1;
            long fl = (crash_files >= 0 && copied >= crash_files) ? 0 : 1;
            /* K-171b-fix4: per-buffer progress (id/rel, 1-based item counter, byte totals). */
            uint64_t fbase = all_done, fz = plan[i].it.files[k].size;
            std::string fid = plan[i].it.id, frel = plan[i].it.files[k].rel;
            int ii = (int)i + 1, nn = (int)plan.size();
            std::function<void(uint64_t)> wb;
            if (has_chunk) wb = [&](uint64_t w) { chunk(fid, frel, ii, nn, w, fz, fbase + w, all_total); };
            if (!copy_file_verify(fsjoin(plan[i].it.src + "/" + plan[i].it.id, plan[i].it.files[k].rel),
                                  d, plan[i].it.files[k].size, fl, bl, e, has_chunk ? &wb : NULL)) {
                fail = true; r.err = "copy fail " + plan[i].it.id + "/" + plan[i].it.files[k].rel + " (" + e + ")";
                r.lines.push_back(r.err);
            } else { copied++; r.bytes_copied += plan[i].it.files[k].size; all_done += plan[i].it.files[k].size; }
        }
        if (fail) { r.rc = (r.err.find("test crash") != std::string::npos) ? -2 : -1; return r; }
        { std::vector<File> vf; uint64_t vb = 0, vn = 0;
          if (!scan_tree(tmp, vf, vb, vn) || vf.size() != plan[i].it.files.size() || vb != plan[i].it.bytes) {
              r.rc = -1; r.err = "verify-stage fail " + plan[i].it.id; r.lines.push_back(r.err); return r; } }
        r.lines.push_back(std::string("staged saves/") + plan[i].it.id);
    }
    for (size_t i = 0; i < rplan.size(); i++) {
        size_t p = rplan[i].dst.find_last_of("\\/");
        if (p != std::string::npos) mkdirs(rplan[i].dst.substr(0, p));
        std::string e;
        long bl = (crash_bytes >= 0 && copied == 0 && plan.empty() && i == 0) ? crash_bytes : -1;
        long fl = (crash_files >= 0 && copied >= crash_files) ? 0 : 1;
        /* K-171b-fix4: resource phase reports item 0/0 (sub as id). */
        uint64_t fbase = all_done, fz = rplan[i].size;
        std::string fid = rplan[i].sub, frel = rplan[i].rel;
        std::function<void(uint64_t)> wb;
        if (has_chunk) wb = [&](uint64_t w) { chunk(fid, frel, 0, 0, w, fz, fbase + w, all_total); };
        if (!copy_file_verify(rplan[i].src, rplan[i].dst + ".tmp", rplan[i].size, fl, bl, e, has_chunk ? &wb : NULL) ||
            !plat::move_file(rplan[i].dst + ".tmp", rplan[i].dst)) {
            if (e.empty()) e = "rename";
            r.err = "copy fail " + rplan[i].sub + "/" + rplan[i].rel + " (" + e + ")";
            r.lines.push_back(r.err);
            r.rc = (r.err.find("test crash") != std::string::npos) ? -2 : -1;
            return r;
        }
        copied++; r.files_copied++; r.bytes_copied += rplan[i].size; all_done += rplan[i].size;
    }
    /* K-171b-fix3 ② 2단계: staged 전부를 한꺼번에 교체. replace면 옛 dst id를 먼저 보존. */
    for (size_t i = 0; i < plan.size(); i++) {
        std::string tmp = fsjoin(dst_saves, plan[i].it.id + ".tmp");
        std::string fin = fsjoin(dst_saves, plan[i].it.id);
        if (!plat::exists(tmp)) {
            if (plat::exists(fin)) continue;   /* 1단계에서 late-exists로 건너뜀(이미 집계) */
            r.rc = -1; r.err = "staged missing " + plan[i].it.id; r.lines.push_back(r.err); return r;
        }
        if (!plan[i].replace && plat::exists(fin)) {
            remove_tree(tmp);
            r.saves_skipped++; r.lines.push_back("skip late-exists " + plan[i].it.id); continue;
        }
        if (plan[i].replace && plat::exists(fin)) {   /* K-171b-fix3 ①: 밀린 옛 id는 다른 이름으로 보존 */
            std::string bk = fsjoin(dst_saves, plan[i].it.id + ".prev");
            for (int k = 1; plat::exists(bk) && k < 100; k++) {
                char nb[32]; snprintf(nb, sizeof nb, ".prev%d", k);
                bk = fsjoin(dst_saves, plan[i].it.id + nb);
            }
            if (plat::exists(bk) || !plat::move_file(fin, bk)) {
                r.rc = -1; r.err = "preserve fail " + plan[i].it.id; r.lines.push_back(r.err); return r;
            }
            size_t bs = bk.find_last_of("\\/");
            r.lines.push_back(std::string("preserved saves/") + plan[i].it.id + " -> " +
                              (bs == std::string::npos ? bk : bk.substr(bs + 1)));
        }
        if (!plat::move_file(tmp, fin)) { r.rc = -1; r.err = "rename fail " + plan[i].it.id; r.lines.push_back(r.err); return r; }
        { std::vector<File> vf; uint64_t vb = 0, vn = 0;
          if (!scan_tree(fin, vf, vb, vn) || vf.size() != plan[i].it.files.size() || vb != plan[i].it.bytes) {
              r.rc = -1; r.err = "verify fail " + plan[i].it.id; r.lines.push_back(r.err); return r; } }
        r.saves_copied++;
        r.lines.push_back(std::string("migrated saves/") + plan[i].it.id);
    }
    /* all verified: switch savedir once the new location holds every source id, then mark LAST.
     * (A retry after copies-but-no-switch finds nothing to copy yet still switches.)
     * K-171b-fix2 (F4): dest에 세이브가 있으면 그 폴더 우선 — 원본이 비어도 dest 내용을 읽도록 핀을 건다
     * (mark는 복사·완성이 있을 때만; 다음 부팅에 다시 봐도 멱등). */
    bool all_at_dest = !by_id.empty();
    for (std::map<std::string, std::vector<SaveItem> >::iterator bi = by_id.begin(); bi != by_id.end(); ++bi)
        if (!plat::exists(fsjoin(dst_saves, bi->first))) { all_at_dest = false; break; }
    bool dst_has = false;
    { std::vector<std::string> efs, eds; plat::list_dir_acp(dst_saves, efs, &eds);
      dst_has = !efs.empty() || !eds.empty(); }
    bool do_pin = (r.saves_copied > 0 || all_at_dest || dst_has);
    bool do_mark = (r.saves_copied > 0 || r.files_copied > 0 || all_at_dest);
    if (do_pin) {
        if (khd::save_ini_value(appdir, "savedir", dst_saves) != 0) {
            r.rc = -1; r.err = "savedir pin write fail"; r.lines.push_back(r.err); return r;
        }
        r.new_savedir = dst_saves;
        r.lines.push_back("savedir -> " + dst_saves);
    }
    if (!do_mark) { r.rc = 1; r.lines.push_back("pin only (dest has saves, no copies)"); return r; }
    if (khd::save_ini_value(appdir, "migrated", root) != 0) {
        r.rc = -1; r.err = "migrated mark write fail"; r.lines.push_back(r.err); return r;
    }
    r.lines.push_back("migrated=" + root);
    r.rc = 1;
    return r;
}

/* default source collection (runtime + PC diagnostic share this). */
inline void collect_default(const std::string & appdir, const std::string & root,
                            const std::string & gamefolder, const std::string & kha_base,
                            const std::string & pin, const std::string & old_root,
                            std::vector<std::string> & save_srcs,
                            std::vector<std::pair<std::string, std::string> > & res_jobs) {
    std::string dst = khd::ujoin(root, "saves");
    if (!gamefolder.empty()) save_srcs.push_back(khd::ujoin(gamefolder, "saves"));
    if (!kha_base.empty()) save_srcs.push_back(khd::ujoin(kha_base, "saves"));
    save_srcs.push_back(khd::app_sub(appdir, "saves"));
    if (!pin.empty()) save_srcs.push_back(pin);
    if (!old_root.empty()) save_srcs.push_back(khd::ujoin(old_root, "saves"));   /* K-171b-fix2: 이전 root 쪽 세이브도 원본(꽂힌 SD 재지정 때) */
    (void)dst;
    int ns = 0; const char * const * subs = res_subs(ns);
    for (int i = 0; i < ns; i++)
        res_jobs.push_back(std::make_pair(khd::app_sub(appdir, subs[i]), khd::ujoin(root, subs[i])));
    std::vector<std::string> bases;
    if (!kha_base.empty() && !same_path(kha_base, root)) bases.push_back(kha_base);
    if (!old_root.empty() && !same_path(old_root, root)) bases.push_back(old_root);
    for (size_t b = 0; b < bases.size(); b++)
        for (int i = 0; i < ns; i++)
            res_jobs.push_back(std::make_pair(khd::ujoin(bases[b], subs[i]), khd::ujoin(root, subs[i])));
}

} /* namespace khm */
