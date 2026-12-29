/* kh_addwork.h -- r017 (#239 4번): 작품 추가 · 게임 폴더 자동 등록. 호스트(Windows)·시험 도구(Linux) 공용.
 * 흐름: 이미지 모음(Work) → 형식 판별(헤더) → sha1(캐시) → 게임 DB/NK DB 판정 → 구조 판정(prof::auto_profile) → games\<id>\game.ini 기록.
 * 경로는 "시스템 문자열"(Windows 에서는 ANSI) 그대로, 화면에 보이는 글(제목·판정)은 UTF-8. */
#pragma once
#include "settings/kh_machines.h"
#include <set>
#include <algorithm>
#include <cctype>
#include "settings/kh_prof.h"
#include "settings/kh_nkdb.h"
#include "settings/kh_stem.h"
#include "settings/kh_zip.h"
#include <sys/stat.h>
#include <set>
#include "platform/plat.h" /* S3: platform layer */

namespace aw {

inline std::string acp_to_u8(const std::string & s) { return plat::acp_to_u8(s); }
/* UTF-8 → 시스템(ANSI) 문자열. 현재 코드 페이지에 없는 글자가 있으면(손실) 짧은 이름(8.3, ASCII)으로 바꾼다. (본문: platform/plat_str.h) */
inline std::string u8_to_acp(const std::string & s) { return plat::u8_to_acp(s); }
/* 엄격한 UTF-8 검사 · 높은 바이트 유무 */
inline bool u8_valid(const std::string & s) {
    size_t i = 0, n = s.size();
    while (i < n) {
        unsigned char c = (unsigned char)s[i];
        if (c < 0x80) { i++; continue; }
        int k = (c >= 0xC2 && c <= 0xDF) ? 1 : ((c & 0xF0) == 0xE0) ? 2 : ((c & 0xF8) == 0xF0 && c <= 0xF4) ? 3 : -1;
        if (k < 0 || i + (size_t)k >= n) return false;
        for (int j = 1; j <= k; j++) if (((unsigned char)s[i + (size_t)j] & 0xC0) != 0x80) return false;
        i += (size_t)k + 1;
    }
    return true;
}
inline bool has_hi(const std::string & s) { for (unsigned char c : s) if (c >= 0x80) return true; return false; }
/* ini 의 경로·파일 이름(UTF-8) → 시스템 문자열. r017 이전 방식(시스템 바이트 그대로 기록)이면 그대로 둔다. */
inline std::string sys_from_ini(const std::string & v) { return (has_hi(v) && u8_valid(v)) ? u8_to_acp(v) : v; }

inline void list_dir(const std::string & dir, std::vector<std::string> & files, std::vector<std::string> * subs) {
    plat::list_dir_acp(dir, files, subs);
}
inline char sep() { return plat::sep(); }
inline std::string join(const std::string & a, const std::string & b) { if (a.empty()) return b; char c = a.back(); return (c == '\\' || c == '/') ? a + b : a + sep() + b; }
/* K-409: 옆 파일에 다 쓴 뒤 이름을 바꾼다. 쓰는 도중에 꺼지거나 자리가 모자라도 앞 파일이 그대로 남는다 */
inline bool close_into(FILE * f, const std::string & tmp, const std::string & dst) { bool ok = fflush(f) == 0 && ferror(f) == 0; if (fclose(f) != 0) ok = false; if (ok) ok = plat::replace_file(tmp, dst); if (!ok) plat::remove_file(tmp.c_str()); return ok; }
inline bool write_all(const std::string & path, const std::string & o) { const std::string tmp = path + ".tmp"; FILE * w = fopen(tmp.c_str(), "wb"); if (!w) return false; if (!o.empty() && fwrite(o.data(), 1, o.size(), w) != o.size()) { fclose(w); plat::remove_file(tmp.c_str()); return false; } return close_into(w, tmp, path); }
inline std::string base_of(const std::string & p) { size_t s = p.find_last_of("\\/"); return s == std::string::npos ? p : p.substr(s + 1); }
inline std::string dir_of(const std::string & p) { size_t s = p.find_last_of("\\/"); return s == std::string::npos ? std::string(".") : p.substr(0, s); }
inline bool file_stat(const std::string & p, uint64_t & size, uint64_t & mtime) {
    struct stat st; if (stat(p.c_str(), &st) != 0) return false; size = (uint64_t)st.st_size; mtime = (uint64_t)st.st_mtime; return true;
}
inline bool dir_exists(const std::string & p) { struct stat st; return stat(p.c_str(), &st) == 0 && (st.st_mode & S_IFDIR); }
inline bool make_dir(const std::string & p) { return plat::make_dir(p); }
inline std::string lower(std::string s) { for (auto & c : s) c = (char)tolower((unsigned char)c); return s; }
inline std::string hex64(uint64_t v) { char b[24]; snprintf(b, sizeof b, "%016llx", (unsigned long long)v); return b; }
inline uint64_t fnv(const std::string & s, uint64_t h = 1469598103934665603ull) { for (unsigned char c : s) { h ^= c; h *= 1099511628211ull; } return h; }

/* ---- sha1 캐시: 크기·수정시각이 같으면 다시 계산하지 않는다 (게임 폴더를 켤 때마다 훑어도 빠르게) */
struct ShaCache {
    std::map<std::string, std::string> m; bool dirty = false; std::string path; unsigned hits = 0, miss = 0;
    static std::string key(const std::string & p, uint64_t sz, uint64_t mt) { return p + "|" + std::to_string(sz) + "|" + std::to_string(mt); }
    void load(const std::string & f) {
        path = f; FILE * fp = fopen(f.c_str(), "rb"); if (!fp) return; char ln[4096];
        while (fgets(ln, sizeof ln, fp)) { std::string s = ln; while (!s.empty() && (s.back() == '\n' || s.back() == '\r')) s.pop_back(); size_t t = s.find('\t'); if (t == std::string::npos) continue; m[s.substr(t + 1)] = s.substr(0, t); }
        fclose(fp);
    }
    void save() {
        if (!dirty || path.empty()) return; const std::string tmp = path + ".tmp"; FILE * fp = fopen(tmp.c_str(), "wb"); if (!fp) return;   /* K-154: 임시 파일에 쓰고 바꿔치기 - 중간에 꺼도 안 깨짐 */
        for (auto & kv : m) fprintf(fp, "%s\t%s\n", kv.second.c_str(), kv.first.c_str());
        fclose(fp);
        if (std::rename(tmp.c_str(), path.c_str()) != 0) { std::remove(path.c_str()); if (std::rename(tmp.c_str(), path.c_str()) != 0) return; }
        dirty = false;
    }
    /* K-326: 게임 폴더의 _sha1.tsv (머리글에 상대경로·크기·sha1). 크기가 같고 이미지가 기록보다 새것이 아닐 때만 믿고, 아니면 직접 계산한다 */
    struct Hint { uint64_t sz, mt; std::string sha; };   /* mt = 그 기록 파일의 시각(K-330: 기록 파일이 여럿일 수 있다) */
    std::map<std::string, Hint> hint; unsigned hint_hits = 0;
    static std::string hnorm(std::string s) { for (auto & c : s) c = c == '\\' ? '/' : (char)tolower((unsigned char)c); return s; }
    int load_hint(const std::string & dir, bool add = false) {
        if (!add) hint.clear(); uint64_t hint_mt = 0; const std::string f = join(dir, "_sha1.tsv"); uint64_t fsz = 0; if (!file_stat(f, fsz, hint_mt) || fsz > (32u << 20)) return (int)hint.size();
        FILE * fp = fopen(f.c_str(), "rb"); if (!fp) return 0; char ln[4096]; int cp = -1, cs = -1, ch = -1; const std::string root = hnorm(join(dir, ""));
        while (fgets(ln, sizeof ln, fp)) {
            std::string s = ln; if (s.compare(0, 3, "\xEF\xBB\xBF") == 0) s.erase(0, 3); while (!s.empty() && (s.back() == '\n' || s.back() == '\r')) s.pop_back(); if (s.empty()) continue;
            std::vector<std::string> t; size_t a = 0; for (;;) { size_t b = s.find('\t', a); t.push_back(s.substr(a, b == std::string::npos ? b : b - a)); if (b == std::string::npos) break; a = b + 1; }
            if (cp < 0) { for (int i = 0; i < (int)t.size(); i++) { if (t[i] == "상대경로" || t[i] == "path") cp = i; else if (t[i] == "크기" || t[i] == "size") cs = i; else if (t[i] == "sha1") ch = i; } if (cp < 0 || cs < 0 || ch < 0) break; continue; }
            if ((int)t.size() <= std::max(cp, std::max(cs, ch))) continue; std::string h = t[ch]; if (!prof::XDb::sha_ok(h)) continue;
            { Hint hv; hv.sz = (uint64_t)strtoull(t[cs].c_str(), NULL, 10); hv.mt = hint_mt; hv.sha = h; hint[root + hnorm(u8_to_acp(t[cp]))] = hv; }
        }
        fclose(fp); return (int)hint.size();
    }
    std::string sha1(const std::string & p) {
        uint64_t sz = 0, mt = 0; if (!file_stat(p, sz, mt)) return std::string();
        std::string k = key(p, sz, mt); auto it = m.find(k); if (it != m.end()) { hits++; return it->second; }
        if (!hint.empty()) { auto hi = hint.find(hnorm(p)); if (hi != hint.end() && hi->second.sz == sz && mt <= hi->second.mt) { hint_hits++; m[k] = hi->second.sha; dirty = true; return hi->second.sha; } }
        std::string h = prof::sha1_file(p); miss++; if (!h.empty()) { m[k] = h; dirty = true; } return h;
    }
};

/* K-038a: game.ini·LISTBLK 행 캐시 (부팅 0~6.2초 구간, 2회차부터).
 * 키 = 파일 경로·크기·mtime (ShaCache 선례): game.ini + user.ini + 게임폴더 목록 + imgdir 목록 + srcdir 목록.
 * 캐시 파일은 앱 데이터(settings 옆) exedir\list_cache.tsv. 손상·버전 불일치·전역키 불일치 시 무시하고 재생성.
 * 값 = 목록 한 줄을 만드는 데 든 입력(행 스칼라·kv·ov·목록)과 stem 입력(disk/swap/imgdir). 실행 항목·변형 연결·
 * 제목 언어맞춤은 캐시 밖에서 그대로 다시 돈다(같은 입력 → 같은 출력, 바이트 동일). 로그 문자열은 영어만. */
struct ListCache {
    struct Rec {
        std::map<std::string, std::string> s;                        /* 스칼라 */
        std::map<std::string, std::vector<std::string> > v;          /* 목록 */
        std::map<std::string, std::map<std::string, std::string> > m;/* 맵 */
    };
    std::map<std::string, std::string> g;   /* 전역 키 */
    std::map<std::string, Rec> r;           /* id → 행 */
    bool dirty = false;
    static std::string esc(const std::string & s) {
        std::string o; for (unsigned char c : s) {
            if (c == '\\') o += "\\\\"; else if (c == '\t') o += "\\t";
            else if (c == '\n') o += "\\n"; else if (c == '\r') o += "\\r"; else o += (char)c; }
        return o;
    }
    static std::string unesc(const std::string & s) {
        std::string o; for (size_t i = 0; i < s.size();) {
            if (s[i] == '\\' && i + 1 < s.size()) {
                char n = s[i + 1];
                if (n == 't') o += '\t'; else if (n == 'n') o += '\n';
                else if (n == 'r') o += '\r'; else o += n; i += 2;
            } else o += s[i++];
        }
        return o;
    }
    static std::vector<std::string> splitab(const std::string & ln) {
        std::vector<std::string> v; size_t a = 0;
        for (;;) { size_t b = ln.find('\t', a); if (b == std::string::npos) { v.push_back(ln.substr(a)); break; } v.push_back(ln.substr(a, b - a)); a = b + 1; }
        return v;
    }
    /* 단일 파일 키: 크기:mtime, 없으면 missing: */
    static std::string fkey(const std::string & p) {
        uint64_t sz = 0, mt = 0; if (!file_stat(p, sz, mt)) return "missing:";
        return std::to_string((unsigned long long)sz) + ":" + std::to_string((unsigned long long)mt);
    }
    /* K-038d2: 매 부팅 재기록되는 파일용 키 — mtime 제외, 크기+내용 fnv. 내용이 바뀌면 키가 바뀌어 무효화 유지 */
    static std::string fkey_nomt(const std::string & p) {
        FILE * fp = fopen(p.c_str(), "rb"); if (!fp) return "missing:";
        uint64_t h = 1469598103934665603ull, sz = 0; char b[8192]; size_t n;
        while ((n = fread(b, 1, sizeof b, fp)) > 0) { sz += (uint64_t)n; for (size_t i = 0; i < n; i++) { h ^= (unsigned char)b[i]; h *= 1099511628211ull; } }
        fclose(fp);
        char o[48]; snprintf(o, sizeof o, "%llu:%016llx", (unsigned long long)sz, (unsigned long long)h); return o;
    }
    /* 폴더 파일 목록 키: 정렬된 이름:크기:mtime 의 fnv, 폴더 없으면 missing: */
    static std::string dirkey(const std::string & dir) {
        if (!dir_exists(dir)) return "missing:";
        std::vector<std::string> fs; list_dir(dir, fs, NULL); std::sort(fs.begin(), fs.end());
        uint64_t h = 1469598103934665603ull;
        auto mix = [&](const std::string & s) { for (unsigned char c : s) { h ^= c; h *= 1099511628211ull; } };
        for (auto & f : fs) { uint64_t sz = 0, mt = 0; file_stat(join(dir, f), sz, mt); mix(f); mix(":"); mix(std::to_string((unsigned long long)sz)); mix(":"); mix(std::to_string((unsigned long long)mt)); mix(";"); }
        return hex64(h);
    }
    void clear() { g.clear(); r.clear(); dirty = false; }
    bool load(const std::string & path, const std::map<std::string, std::string> & want_g, std::string * why = NULL) {
        clear();
        FILE * fp = fopen(path.c_str(), "rb"); if (!fp) { if (why) *why = "open-fail"; return false; }
        std::string all; char b[8192]; size_t n; while ((n = fread(b, 1, sizeof b, fp)) > 0) all.append(b, n); fclose(fp);
        std::map<std::string, std::string> lg; std::map<std::string, Rec> lr;
        std::string cur; bool in_game = false;
        std::string pv_name; size_t pv_need = 0; std::string pm_name; size_t pm_need = 0;
        size_t pos = 0; bool ok = true; size_t lineno = 0; std::string badtag;
        while (ok && pos <= all.size()) {
            size_t e = all.find('\n', pos); std::string ln = all.substr(pos, e == std::string::npos ? std::string::npos : e - pos); pos = e == std::string::npos ? all.size() + 1 : e + 1; lineno++;
            if (!ln.empty() && ln.back() == '\r') ln.pop_back();
            if (ln.empty() || ln[0] == '#') continue;
            std::vector<std::string> t = splitab(ln);
            if (pv_need > 0) {
                if (t.size() != 2 || t[0] != "-") { ok = false; break; }
                lr[cur].v[pv_name].push_back(unesc(t[1])); if (--pv_need == 0) pv_name.clear(); continue;
            }
            if (pm_need > 0) {
                if (t.size() != 3 || t[0] != "=") { ok = false; break; }
                lr[cur].m[pm_name][unesc(t[1])] = unesc(t[2]); if (--pm_need == 0) pm_name.clear(); continue;
            }
            if (t[0] == "G" && t.size() == 3 && !in_game) { lg[unesc(t[1])] = unesc(t[2]); }
            else if (t[0] == "GAME" && t.size() == 2 && !in_game) { cur = unesc(t[1]); if (cur.empty() || lr.count(cur)) { ok = false; break; } lr[cur] = Rec(); in_game = true; }
            else if (t[0] == "S" && t.size() == 3 && in_game) { lr[cur].s[unesc(t[1])] = unesc(t[2]); }
            else if (t[0] == "V" && t.size() == 3 && in_game) {
                size_t c = 0; for (auto & ch : t[2]) { if (ch < '0' || ch > '9') { ok = false; break; } c = c * 10 + (size_t)(ch - '0'); }
                if (!ok || c > 100000) { ok = false; break; }
                pv_name = unesc(t[1]); pv_need = c; lr[cur].v[pv_name].clear(); if (c == 0) pv_name.clear();
            }
            else if (t[0] == "M" && t.size() == 3 && in_game) {
                size_t c = 0; for (auto & ch : t[2]) { if (ch < '0' || ch > '9') { ok = false; break; } c = c * 10 + (size_t)(ch - '0'); }
                if (!ok || c > 100000) { ok = false; break; }
                pm_name = unesc(t[1]); pm_need = c; lr[cur].m[pm_name].clear(); if (c == 0) pm_name.clear();
            }
            else if (t[0] == "END" && t.size() == 1 && in_game) { in_game = false; cur.clear(); }
            else { ok = false; if (!t.empty()) badtag = t[0]; break; }
        }
        if (!ok || in_game || pv_need > 0 || pm_need > 0) { clear(); if (why) { char b[160]; snprintf(b, sizeof b, "parse-fail line=%u tag=%s ingame=%d pv=%u pm=%u bytes=%u", (unsigned)lineno, badtag.empty() ? "count" : badtag.c_str(), in_game ? 1 : 0, (unsigned)pv_need, (unsigned)pm_need, (unsigned)all.size()); *why = b; } return false; }
        if (lg != want_g) {
            clear();
            if (why) {
                std::string w = "globals-mismatch"; int n = 0;
                for (std::map<std::string, std::string>::const_iterator it = want_g.begin(); it != want_g.end(); ++it) { std::map<std::string, std::string>::const_iterator f = lg.find(it->first); std::string got = (f == lg.end()) ? "(absent)" : f->second; if (got != it->second) { if (n < 4) w += " [" + it->first + " want=" + it->second + " got=" + got + "]"; n++; } }
                for (std::map<std::string, std::string>::const_iterator it = lg.begin(); it != lg.end(); ++it) if (!want_g.count(it->first)) { if (n < 4) w += " [extra " + it->first + "=" + it->second + "]"; n++; }
                if (n > 4) { char b[64]; snprintf(b, sizeof b, " (+%d more)", n - 4); w += b; }
                *why = w;
            }
            return false;
        }   /* 전역키 불일치(DB·플래그·빌드·언어) = 전부 재계산 */
        if (why) { char b[64]; snprintf(b, sizeof b, "ok rows=%u", (unsigned)lr.size()); *why = b; }
        g = lg; r = lr; return true;
    }
    void save(const std::string & path) {
        if (!dirty) return;
        std::string tmp = path + ".tmp"; FILE * fp = fopen(tmp.c_str(), "wb"); if (!fp) return;
        { std::string h = "#KH-LISTCACHE v=1\n"; fwrite(h.data(), 1, h.size(), fp); }
        for (auto & kv : g) { std::string l = "G\t" + esc(kv.first) + "\t" + esc(kv.second) + "\n"; fwrite(l.data(), 1, l.size(), fp); }
        for (auto & ri : r) {
            std::string l = "GAME\t" + esc(ri.first) + "\n"; fwrite(l.data(), 1, l.size(), fp);
            for (auto & kv : ri.second.s) { l = "S\t" + esc(kv.first) + "\t" + esc(kv.second) + "\n"; fwrite(l.data(), 1, l.size(), fp); }
            for (auto & vv : ri.second.v) {
                l = "V\t" + esc(vv.first) + "\t" + std::to_string((unsigned long long)vv.second.size()) + "\n"; fwrite(l.data(), 1, l.size(), fp);
                for (auto & it : vv.second) { l = "-\t" + esc(it) + "\n"; fwrite(l.data(), 1, l.size(), fp); }
            }
            for (auto & mm : ri.second.m) {
                l = "M\t" + esc(mm.first) + "\t" + std::to_string((unsigned long long)mm.second.size()) + "\n"; fwrite(l.data(), 1, l.size(), fp);
                for (auto & kv : mm.second) { l = "=\t" + esc(kv.first) + "\t" + esc(kv.second) + "\n"; fwrite(l.data(), 1, l.size(), fp); }
            }
            fwrite("END\n", 1, 4, fp);
        }
        fclose(fp); remove(path.c_str()); rename(tmp.c_str(), path.c_str()); dirty = false;
    }
};

/* ---- 이미지 후보 확장자(형식 자체는 확장자가 아니라 파일 머리로 판별한다) */
inline bool img_ext(const std::string & name) {
    static const char * const E[] = { ".fdi", ".hdi", ".nhd", ".d88", ".d77", ".88d", ".98d", ".nfd", ".hdm", ".dup", ".xdf", ".dsk", ".fim", ".flp", ".img", ".ima", ".thd", ".vhd", ".td0", ".iso", ".cue", ".mdf", ".ccd", ".hdd", ".hdn", ".dim", ".tfd", ".fdd", ".bin", NULL };
    std::string l = lower(name); size_t d = l.find_last_of('.'); if (d == std::string::npos) return false; std::string e = l.substr(d);
    for (int i = 0; E[i]; i++) if (e == E[i]) return true; return false;
}
/* 이름에서 디스크 번호·괄호 묶음을 뺀 줄기 — 같은 작품의 여러 장을 묶는 키 */
/* K-184 #15: 끝에 붙은 구분자+한 글자(Disk A/B·-1·_2 등)도 뺀다. 구분자 없는 "game1"식은
 * 다른 작품일 수 있어(1942 등) 건드리지 않는다. 같은 폴더에 줄기가 여럿이면 나눠 등록한다. */
inline std::string stem_of(const std::string & name) {
    std::string s = nk::strip_name(name); std::string l = lower(s);
    static const char * const M[] = { " disk ", " disc ", " fd ", " side ", "_disk", "-disk", " disk", "_fd", "(disk", NULL };
    size_t cut = std::string::npos; for (int i = 0; M[i]; i++) { size_t p = l.rfind(M[i]); if (p != std::string::npos && p > 2 && p < cut) cut = p; }
    if (cut != std::string::npos) s = s.substr(0, cut);
    while (!s.empty() && (s.back() == ' ' || s.back() == '_' || s.back() == '-' || s.back() == '.')) s.pop_back();
    if (s.size() > 2) {   /* K-184: "name_A"·"name-1"·"name 2" → "name" (한 글자 A-D·1-9만) */
        char c = s.back(), q = s[s.size() - 2];
        bool tail = (c >= 'A' && c <= 'D') || (c >= 'a' && c <= 'd') || (c >= '1' && c <= '9');
        bool sep = (q == '_' || q == '-' || q == ' ');
        if (tail && sep) { s.resize(s.size() - 2); while (!s.empty() && (s.back() == ' ' || s.back() == '_' || s.back() == '-' || s.back() == '.')) s.pop_back(); }
    }
    size_t a = 0; while (a < s.size() && s[a] == ' ') a++; return s.substr(a);
}

/* K-411: the key that puts the disks of one game together. normkey keeps only a-z and 0-9, so every Korean or Japanese name became the same (empty) key and all those games were registered as one.
 * For names with letters outside ASCII those letters are part of the key too. Names with ASCII only keep the key they had. All of this works on UTF-8. */
inline std::string kana_hangul_join(const std::string & s) {   /* one spelling for names that some systems write in pieces: Hangul jamo -> syllable, kana + voiced mark -> one letter */
    std::vector<unsigned> v; for (size_t i = 0; i < s.size();) { const unsigned char c = (unsigned char)s[i]; unsigned u = c; int n = 1; if (c >= 0xF0) { u = c & 7; n = 4; } else if (c >= 0xE0) { u = c & 15; n = 3; } else if (c >= 0xC0) { u = c & 31; n = 2; }
        if (i + n > s.size()) n = 1, u = c; for (int k = 1; k < n; k++) u = (u << 6) | ((unsigned char)s[i + k] & 63); i += n;
        if (!v.empty()) { unsigned & b = v.back();
            if (u >= 0x1161 && u <= 0x1175 && b >= 0x1100 && b <= 0x1112) { b = 0xAC00 + ((b - 0x1100) * 21 + (u - 0x1161)) * 28; continue; }
            if (u >= 0x11A8 && u <= 0x11C2 && b >= 0xAC00 && b <= 0xD7A3 && (b - 0xAC00) % 28 == 0) { b += u - 0x11A7; continue; }
            if (u == 0x3099 && (b == 0x3046 || b == 0x30A6)) { b += 0x4E; continue; }
            if (u == 0x3099 && ((b >= 0x304B && b <= 0x307B) || (b >= 0x30AB && b <= 0x30DB))) { b += 1; continue; }
            if (u == 0x309A && ((b >= 0x306F && b <= 0x307B) || (b >= 0x30CF && b <= 0x30DB))) { b += 2; continue; } }
        v.push_back(u); }
    std::string o; for (unsigned u : v) { if (u < 0x80) o += (char)u; else if (u < 0x800) { o += (char)(0xC0 | (u >> 6)); o += (char)(0x80 | (u & 63)); } else if (u < 0x10000) { o += (char)(0xE0 | (u >> 12)); o += (char)(0x80 | ((u >> 6) & 63)); o += (char)(0x80 | (u & 63)); }
        else { o += (char)(0xF0 | (u >> 18)); o += (char)(0x80 | ((u >> 12) & 63)); o += (char)(0x80 | ((u >> 6) & 63)); o += (char)(0x80 | (u & 63)); } }
    return o;
}
/* one word that only tells which disk of the game it is: "A", "2", "1번", "시나리오", "ユーザー" ... */
inline const char * const * grp_roles() { static const char * const R[] = { "시스템", "시나리오", "게임", "데이터", "데이타", "유저", "사용자", "세이브", "오프닝", "엔딩", "프로그램", "그래픽", "음악", "사운드", "부트", "부팅", "기동", "시작", "메인", "맵", "이벤트",
    "サブ", "システム", "シナリオ", "ゲーム", "データー", "データ", "ユーザー", "ユーザ", "セーブ", "オープニング", "エンディング", "プログラム", "グラフィック", "ミュージック", "サウンド", "ブート", "起動", "メイン", "マップ", "イベント",
    "system", "scenario", "game", "data", "user", "save", "opening", "ending", "program", "graphic", "music", "sound", "boot", "main", "map", "event", NULL }; return R; }
inline bool grp_is_no(std::string t) {
    for (const char * a : { "제", "第" }) if (t.compare(0, 3, a) == 0) { t.erase(0, 3); break; }
    for (const char * z : { "번째", "枚目", "번", "호", "장", "番", "号" }) { const size_t n = strlen(z); if (t.size() > n && t.compare(t.size() - n, n, z) == 0) { t.resize(t.size() - n); break; } }
    if (t.size() == 1) return (t[0] >= 'a' && t[0] <= 'd') || (t[0] >= '0' && t[0] <= '9'); return t.size() == 2 && isdigit((unsigned char)t[0]) && isdigit((unsigned char)t[1]);
}
inline bool grp_is_role(std::string t) {
    if (grp_is_no(t)) return true;
    while (!t.empty()) { size_t best = 0; for (const char * const * r = grp_roles(); *r; r++) { const size_t n = strlen(*r); if (n > best && t.compare(0, n, *r) == 0) best = n; } if (!best) return grp_is_no(t); t.erase(0, best); }
    return true;
}
inline std::string grp_key_u8(const std::string & name, std::string * title = NULL) {   /* title: the name without the disk words, for names with letters outside ASCII */
    auto wide = [](const std::string & v) { for (unsigned char c : v) if (c >= 0x80) return true; return false; };
    std::string n = kana_hangul_join(name); { size_t p; while ((p = n.find("\xE3\x80\x80")) != std::string::npos) n.replace(p, 3, " "); }
    const std::string s0 = stem_of(n); if (!wide(s0)) { const std::string k = nk::normkey(s0); return k.empty() ? std::string("_") : k; }   /* letters outside ASCII only in the brackets: the same key as ever */
    const std::string l = lower(n), e = l.size() > 4 ? l.substr(l.size() - 4) : std::string(); std::string st = nk::strip_name(n);
    if (!(e == ".hdi" || e == ".nhd" || e == ".hdn" || e == ".thd" || e == ".hdd" || e == ".vhd")) {   /* a hard disk is a game of its own: "X 1.hdi" and "X 2.hdi" are part 1 and part 2 */
        std::vector<std::string> t; { std::string w; for (char c : st + " ") { if (c == ' ' || c == '_' || c == '-') { if (!w.empty()) t.push_back(w); w.clear(); } else w += c; } }
        static const char * const D[] = { "디스크", "디스켓", "플로피", "ディスク", "ディスケット", "フロッピー", "disk", "disc" }; int k = -1; size_t at = 0;
        for (int i = (int)t.size() - 1; i >= 0 && k < 0; i--) { const std::string w = lower(t[i]); size_t b = std::string::npos; for (const char * d : D) { const size_t p = w.find(d); if (p < b) b = p; } if (b != std::string::npos) { k = i; at = b; } }
        if (k >= 0) {
            std::vector<std::string> keep(t.begin(), t.begin() + k); std::string head = t[k].substr(0, at); for (bool go = true; go && !head.empty();) { go = false; size_t best = 0; const std::string h = lower(head); for (const char * const * r = grp_roles(); *r; r++) { const size_t m = strlen(*r); if (m > best && h.size() >= m && h.compare(h.size() - m, m, *r) == 0) best = m; } if (best) { head.resize(head.size() - best); go = true; } }
            /* once the number of the disk is known (or its role), a number before it is the part of the series: "X 1 disk 2" */
            size_t dl = 0; { const std::string w = lower(t[k]); for (const char * d : D) { const size_t m = strlen(d); if (m > dl && w.compare(at, m, d) == 0) dl = m; } }
            bool found = at + dl < t[k].size() || (k + 1 < (int)t.size() && grp_is_no(lower(t[k + 1]))) || (!head.empty() && grp_is_no(lower(head))) || head.size() != at;
            if (!head.empty() && !grp_is_no(lower(head))) keep.push_back(head);
            while (keep.size() > 1) { const std::string w = lower(keep.back()); if (grp_is_no(w)) { if (found) break; keep.pop_back(); found = true; } else if (grp_is_role(w)) { keep.pop_back(); found = true; } else break; }
            if (keep.empty() || (keep.size() == 1 && grp_is_role(lower(keep[0])))) return "_";   /* nothing but "system disk": no game name in it */
            t.swap(keep);
        } else while (t.size() > 1 && t.back().size() == 1 && ((t.back()[0] >= 'A' && t.back()[0] <= 'D') || (t.back()[0] >= 'a' && t.back()[0] <= 'd') || (t.back()[0] >= '1' && t.back()[0] <= '9'))) t.pop_back();
        st.clear(); for (auto & w : t) st += (st.empty() ? "" : " ") + w;
    }
    if (title) *title = st;
    std::string x; for (unsigned char c : st) if (c >= 0x80) x += (char)c; const std::string k = nk::normkey(st); return x.empty() ? (k.empty() ? std::string("_") : k) : k + "|" + x;
}
/* the keys of one folder that a player made for one game: do they begin alike (two letters)? Then it is one game whatever the disks are called */
inline bool grp_same_head(const std::vector<std::string> & keys) {
    std::string h; bool first = true; for (auto & k : keys) { if (k == "_") continue; const size_t p = k.find('|'); if (p == std::string::npos) return false; const std::string x = k.substr(p + 1); if (first) { h = x; first = false; } else { size_t i = 0; while (i < h.size() && i < x.size() && h[i] == x[i]) i++; h.resize(i); } }
    return !first && h.size() >= 6;   /* two letters of three bytes */
}
#include "settings/kh_dos.h"
struct Work { bool nsplit = false; /* K-411: told apart by letters outside ASCII */ bool dos = false; /* K-409: 도스 게임 폴더 */ std::string name, dir; std::vector<std::string> files; /* 파일 이름(폴더 제외) */ std::string zip; /* r018: zip 작품이면 zip 경로 (풀기 전까지 dir·files 는 비어 있음) */ bool xsplit = false; /* K-326: 추가 DB 를 보고 갈라낸 것 */ bool demo = false; /* K-362: PC-88 데모 디스크 묶음 — 본편과 따로 한 줄, 제목에 (Demo) */ };
inline bool is_zip(const std::string & name) { std::string l = lower(name); return l.size() > 4 && l.compare(l.size() - 4, 4, ".zip") == 0; }

/* 폴더를 훑어 작품 후보를 모은다. 한 폴더에 줄기가 다른 이미지가 여럿이면 줄기별로 나눈다. */
/* K-038f: saves 폴더(경로 어느 구간이든 이름이 saves, 대소문자 무시) 판별. 세이브용 디스크 사본이 게임으로 등록되는 것을 막는다. */
inline bool path_has_saves(const std::string & p) {
    for (size_t i = 0, n = p.size(); i < n;) {
        while (i < n && (p[i] == '\\' || p[i] == '/')) i++;
        size_t j = i;
        while (j < n && p[j] != '\\' && p[j] != '/') j++;
        if (j > i && (j - i) == 5 && lower(p.substr(i, 5)) == "saves") return true;
        i = j;
    }
    return false;
}
/* K-184 #15: 게임 폴더 바로 아래(재귀 첫 칸, root_split=true)에서는 이미지 6장 이하여도
 * 줄기가 다르면 나눈다. 하위 폴더(재귀)는 예전 규칙(6장 초과일 때만 나눔)을 유지해
 * 이미 폴더로 정리한 사용자의 등록·세이브 연결(sig·id)이 바뀌지 않게 한다. */
inline bool mach_dir(const std::string & n) { const std::string l = lower(n); return l == "pc98" || l == "pc-98" || l == "pc9801" || l == "pc9821" || l == "pc88" || l == "pc-88" || l == "pc8801"; }
inline void collect(const std::string & dir, int depth, std::vector<Work> & out, bool zips = true, bool root_split = false) {
    if (path_has_saves(dir)) return;   /* K-038f: saves 하위 전체를 게임 후보에서 뺀다 */
    std::vector<std::string> files, subs; list_dir(dir, files, &subs); std::sort(files.begin(), files.end()); std::sort(subs.begin(), subs.end());
    if (KH_OTHER_MACHINES && lower(base_of(dir)) == "dos") {   /* K-409: 바로 아래 폴더 하나 = 도스 게임 하나. 실행할 것이 없는 폴더는 앞처럼 이미지를 찾는다 */
        for (auto & s : subs) { if (dos_skip_dir(s)) continue; const std::string d = join(dir, s);
            if (!dos_scan(d).empty()) { Work w; w.dos = true; w.dir = d; w.name = s; out.push_back(w); } else if (depth > 0) collect(d, depth - 1, out, zips, false); }
        return; }
    if (zips) for (auto & f : files) if (is_zip(f)) { Work w; w.dir = dir; w.zip = join(dir, f); w.name = stem_of(f); if (w.name.empty()) w.name = f; out.push_back(w); }
    std::vector<std::string> imgs; for (auto & f : files) if (img_ext(f)) imgs.push_back(f);
    { const std::string db_ = lower(base_of(dir)); std::vector<std::string> kept_;
      for (auto & f : imgs) { const std::string pre = prof::hdd_app_prefix(f);
        if (!pre.empty()) { bool drop = (!db_.empty() && pre == db_);
          if (!drop) for (auto & o : imgs) { if (o == f) continue; const std::string st = lower(stem_of(o)); if (st == pre || st.rfind(pre + "-", 0) == 0 || st.rfind(pre + "_", 0) == 0) { drop = true; break; } }
          if (drop) continue; }
        kept_.push_back(f); }
      imgs.swap(kept_); }   /* K-393: 이 폴더의 게임이 만든 하드(<id>_hdd_N.hdi)는 작품 후보에서 뺀다 */
    if (!imgs.empty()) {
        std::map<std::string, std::vector<std::string> > grp; std::vector<std::string> order;
        bool has_disk_paren = false; for (auto & f : imgs) if (lower(f).find("(disk ") != std::string::npos) has_disk_paren = true;   /* K-359: PC-88 셋(Disk A/B + Demo)은 데모를 따로 묶는다 */
        bool demo_split = false, nsp_ = false;
        for (auto & f : imgs) { std::string k = grp_key_u8(acp_to_u8(f)); if (k.find('|') != std::string::npos) nsp_ = true;
            if (has_disk_paren) { std::string lf = lower(f); bool d88f = lf.size() > 4 && (lf.compare(lf.size() - 4, 4, ".d88") == 0 || lf.compare(lf.size() - 4, 4, ".d77") == 0 || lf.compare(lf.size() - 5, 5, ".88d") == 0);
                if (d88f && lf.find("demo") != std::string::npos) { k += "#demo"; demo_split = true; } }
            if (k.empty()) k = "_"; if (!grp.count(k)) order.push_back(k); grp[k].push_back(f); }
        if (nsp_ && !root_split && grp.size() > 1 && !demo_split && grp_same_head(order)) { grp.clear(); order.clear(); order.push_back("_"); grp["_"] = imgs; }   /* K-412 */
        if (grp.size() <= 1 || (!root_split && imgs.size() <= 6 && !demo_split)) { Work w; w.dir = dir; w.files = imgs; w.name = base_of(dir); if (root_split && mach_dir(w.name)) { w.name = stem_of(imgs[0]); if (w.name.empty()) w.name = imgs[0]; }   /* K-409: 하나뿐인 게임이 「pc98」 이라는 이름이 되지 않게 */ w.demo = demo_split; out.push_back(w); }   /* K-362: 하위 폴더에서도 데모가 갈라졌으면 한 작품으로 합치지 않는다 */
        else for (auto & k : order) { Work w; w.nsplit = nsp_; w.dir = dir; w.files = grp[k]; w.name = stem_of(grp[k][0]); if (k.find('|') != std::string::npos) { std::string ti_; grp_key_u8(acp_to_u8(grp[k][0]), &ti_); if (!ti_.empty()) w.name = u8_to_acp(ti_); } if (w.name.empty()) w.name = grp[k][0]; w.demo = k.size() >= 5 && k.compare(k.size() - 5, 5, "#demo") == 0; if (demo_split && !root_split) w.name = base_of(dir);   /* K-364: 하위 폴더(Ys I\)의 PC-88 셋은 제목을 폴더 이름으로 — 본편 「Ys I」, 데모는 뒤에서 (Demo) 접미 */ out.push_back(w); }   /* K-362 */
    }
    if (depth > 0) for (auto & s : subs) { if (!s.empty() && s[0] == '_') continue; if (lower(s) == "saves") continue; if (!imgs.empty() && (lower(s) == "alts" || lower(s) == "alt")) continue;   /* K-416: other dumps of the disks next to them (Neo Kobe archives), not another game */
        collect(join(dir, s), depth - 1, out, zips, mach_dir(s)); }   /* K-409: 기종 이름 폴더(roms\\pc98)는 게임 폴더 바로 아래와 같다 - 여섯 장 이하여도 서로 다른 게임이면 따로 */   /* K-038f: saves 폴더는 내려가지 않는다 */
}
/* 직접 고른 파일들(같은 폴더끼리 한 작품) */
inline void from_files(const std::vector<std::string> & paths, std::vector<Work> & out) {
    std::map<std::string, Work> m; std::vector<std::string> order;
    for (auto & p : paths) {
        if (is_zip(p)) { Work w; w.dir = dir_of(p); w.zip = p; w.name = stem_of(base_of(p)); if (w.name.empty()) w.name = base_of(p); out.push_back(w); continue; }
        std::string d = dir_of(p); if (!m.count(d)) { order.push_back(d); m[d].dir = d; } m[d].files.push_back(base_of(p));
    }
    for (auto & d : order) { Work w = m[d]; std::sort(w.files.begin(), w.files.end()); w.name = w.files.size() == 1 ? stem_of(w.files[0]) : stem_of(w.files[0]); if (w.name.empty()) w.name = base_of(d); out.push_back(w); }
}
inline std::string signature(const Work & w) {
    if (w.dos) return hex64(fnv("dos|" + lower(base_of(w.dir))));   /* K-409: 폴더 이름. 패치로 파일이 바뀌어도 같은 게임이다 */
    if (!w.zip.empty()) { uint64_t sz = 0, mt = 0; file_stat(w.zip, sz, mt); return hex64(fnv(lower(base_of(w.zip)) + ":" + std::to_string(sz) + ":" + std::to_string(mt))); }   /* zip 은 풀지 않고 이름·크기·시각으로 */
    std::vector<std::string> v; for (auto & f : w.files) { uint64_t sz = 0, mt = 0; file_stat(join(w.dir, f), sz, mt); v.push_back(f + ":" + std::to_string(sz) + ":" + std::to_string(mt)); }
    std::sort(v.begin(), v.end()); uint64_t h = fnv(w.dir); for (auto & s : v) h = fnv(s + ";", h); return hex64(h);
}

struct Ctx {
    std::string games_dir;
    const std::vector<prof::DbGame> * db = NULL;
    const nk::Db * nk = NULL;
    const stem::Table * stab = NULL;             /* #L6: 실행 파일 이름 줄기 점수표 */
    ShaCache * cache = NULL;
    std::map<std::string, std::string> reg;      /* sig → id (이미 등록된 것) */
    std::set<std::string> ids;                   /* 게임 폴더에 있는 id 들 */
    std::map<std::string, std::string> hashidx;  /* r019: 이미지 sha1 → 등록된 작품 id (주 이미지 + 함께 있는 이미지) */
    std::map<std::string, std::string> dbidx;    /* r019: DB 작품 id → 등록된 작품 id */
    std::map<std::string, std::string> nkidx;    /* r019: Neo Kobe gid → 등록된 작품 id */
    struct Pend { std::string dbid, label, sig; std::vector<std::string> sha; std::string company, year, msrc; };
    std::vector<Pend> pend;                      /* r019: 주 작품이 아직 없는 보조 이미지(주 작품이 등록되면 붙인다) */
    void (*on_dir)(const std::string &) = NULL;  /* r020: 작품 추가 때 작품 폴더를 알려 준다(공용 자원 가져오기) */
    void (*on_progress)(int done, int total, const std::string & name) = NULL;   /* K-154: 검색 진행 표시 */
    bool user_add = false;                       /* 사용자가 직접 고른 추가(파일·폴더) - 게임 폴더 자동 훑기는 false. true 이면 「목록에서 뺀」 작품을 같은 원본으로 다시 추가할 때 숨김을 푼다 */
    bool migrate = false;                        /* K-385: 판 바뀜 뒤 첫 훑기·목록 갱신 — auto=1 등록을 새로 깐 꼴로 맞춘다 */
    int unhid = 0;                               /* 숨김을 푼 작품 수 */
};
struct Result { enum St { ADDED, EXISTS, SKIP } st = SKIP; std::string id, title, note, grade, jshort, judge, block, metasrc, year, maker; };

/* games\*\game.ini 의 sig 를 모아 둔다 */
inline void index_registered(Ctx & c) {
    c.reg.clear(); c.ids.clear(); c.hashidx.clear(); c.dbidx.clear(); c.nkidx.clear(); std::vector<std::string> files, subs; list_dir(c.games_dir, files, &subs);
    for (auto & s : subs) {
        c.ids.insert(lower(s)); prof::Ini gi; if (!prof::ini_load(join(join(c.games_dir, s), "game.ini"), gi) || !gi.count("game")) continue;
        auto & g = gi["game"]; const std::string tgt = s;   /* K-038b: 자동 합치기 끔 — dup_of 기록이 있어도 무시(목록에 숨기지 않는다) */
        auto it = g.find("sig"); if (it != g.end() && !it->second.empty()) c.reg[it->second] = tgt;
        auto is = g.find("sigs"); if (is != g.end()) for (auto & x : prof::split_list(is->second)) if (!x.empty()) c.reg[x] = tgt;
        auto ih = g.find("sha1s"); if (ih != g.end()) for (auto & x : prof::split_list(ih->second)) if (x.size() == 40 && !c.hashidx.count(x)) c.hashidx[x] = tgt;
        auto id = g.find("dbid"); if (id != g.end() && !id->second.empty() && !c.dbidx.count(id->second)) c.dbidx[id->second] = tgt;
        auto ig = g.find("nk_gid"); if (ig != g.end() && !ig->second.empty() && !c.nkidx.count(ig->second)) c.nkidx[ig->second] = tgt;
    }
}
/* 한글 → 로마자(국어의 로마자 표기법, 소리 변화 없이 글자 그대로) */
inline std::string romanize(const std::string & u8) {
    static const char * const L[19] = { "g", "kk", "n", "d", "tt", "r", "m", "b", "pp", "s", "ss", "", "j", "jj", "ch", "k", "t", "p", "h" };
    static const char * const V[21] = { "a", "ae", "ya", "yae", "eo", "e", "yeo", "ye", "o", "wa", "wae", "oe", "yo", "u", "wo", "we", "wi", "yu", "eu", "ui", "i" };
    static const char * const T[28] = { "", "k", "kk", "k", "n", "n", "n", "t", "l", "k", "m", "p", "l", "l", "p", "l", "m", "p", "p", "t", "t", "ng", "t", "t", "k", "t", "p", "t" };
    std::string o; const unsigned char * p = (const unsigned char *)u8.c_str();
    while (*p) {
        uint32_t cp; int k;
        if (*p < 0x80) { cp = *p; k = 1; } else if ((*p & 0xE0) == 0xC0 && p[1]) { cp = ((*p & 0x1F) << 6) | (p[1] & 0x3F); k = 2; } else if ((*p & 0xF0) == 0xE0 && p[1] && p[2]) { cp = ((*p & 0x0F) << 12) | ((p[1] & 0x3F) << 6) | (p[2] & 0x3F); k = 3; } else { cp = '?'; k = 1; }
        p += k;
        if (cp >= 0xAC00 && cp <= 0xD7A3) { uint32_t s = cp - 0xAC00; o += L[s / 588]; o += V[(s % 588) / 28]; o += T[s % 28]; }
        else if (cp < 0x80 && isalnum((int)cp)) o += (char)tolower((int)cp);
        else o += '-';
    }
    return o;
}
/* 작품 id (games\<id>, logs\<id>, saves\<id> 폴더 이름): DB 작품 id → Neo Kobe gid → 제목 로마자. 소문자·숫자·'-' 만. */
inline std::string make_id(const std::string & dbid, const std::string & nkgid, const std::string & title, const std::string & sig, const std::set<std::string> & used) {
    std::string raw = !dbid.empty() ? dbid : !nkgid.empty() ? nkgid : romanize(title);
    std::string o; for (unsigned char ch : raw) { char c = (char)tolower(ch); if (isalnum((unsigned char)c) || c == '_') o += c; else if (c == '-' || c == ' ' || c == '.' || c == '(' || c == ')' || c == ',' || c == '\'') { if (!o.empty() && o.back() != '-') o += '-'; } }
    while (!o.empty() && o.back() == '-') o.pop_back();
    int alnum = 0; for (char ch : o) if (isalnum((unsigned char)ch)) alnum++;
    if (alnum < 3) o = "work-" + sig.substr(0, 8);
    if (o.size() > 56) { o = o.substr(0, 56); while (!o.empty() && o.back() == '-') o.pop_back(); }
    std::string id = o; int n = 2; while (used.count(lower(id))) { id = o + "-" + std::to_string(n++); }
    return id;
}

/* 이름 줄(제목)에 쓸 보기 좋은 이름: NK 제목 > 작업 이름. 이미 UTF-8 로 바꾼 문자열을 돌려준다. */
inline std::string pretty(const std::string & name_sys) { return acp_to_u8(name_sys); }

/* 실행 불가 사유(빈칸 = 실행 가능). kv = game.ini/DB 의 값. 호스트가 목록을 만들 때마다 계산 → 지원이 늘면 다시 등록하지 않아도 풀린다. */
inline bool & mouse_ok() { static bool v = false; return v; }   /* r020: run\res\flags.ini 의 mouse_support=1 (실조작 시험 통과 뒤 데이터로 켠다) */
inline std::set<std::string> & mouse_games() { static std::set<std::string> s; return s; }   /* t29 (#266): flags.ini mouse_support_games=nadia,ultra - 작품 폴더 id 또는 nk_gid 가 들어 있는 작품만 마우스 필수를 푼다(전역 mouse_support=1 과 별개) */
inline bool mouse_released(const std::map<std::string, std::string> & kv) {
    if (mouse_ok()) return true; auto f = [&](const char * k) -> bool { auto it = kv.find(k); if (it == kv.end() || it->second.empty()) return false; std::string v = it->second; for (auto & c : v) c = (char)tolower((unsigned char)c); return mouse_games().count(v) != 0; };
    return f("__id") || f("nk_gid");
}
inline std::string block_reason_raw(const prof::Profile & p, const std::map<std::string, std::string> & kv, bool * soft) {   /* 2d (#580): soft = 막지 않고 내장 DOS 프롬프트로 여는 사유 */
    auto g = [&](const char * k) -> std::string { auto it = kv.find(k); return it == kv.end() ? std::string() : it->second; };
    /* t48a (#615): 「마우스 필수」는 실행을 막는 사유에서 뺐다(마우스 지원됨). 화면에는 「장치: 마우스 필수」 표시만 남는다. */
    if (g("machine") == "dos") return "";   /* K-409: 폴더째 C: 로 올린다 */
    bool nodisk = true; for (auto & d : p.disk) if (!d.empty()) nodisk = false;
    if (nodisk && !g("cd").empty() && g("cd") != "-") return "";   /* t40: CD 이미지가 잡힌 작품 = 내장 DOS 로 D: 에 올려 실행 */
    if (p.install_required && nodisk) { if (soft) *soft = true; return khtr::tr("설치 전용 작품 (설치 단계 미지원)"); }
    if (g("curated") != "1") {
        std::string fl = "," + g("nk_flags") + ","; std::string md = g("nk_media");
        if (md == "CD" || md == "CDFD" || fl.find(",cd,") != std::string::npos) { if (nodisk) return khtr::tr("CD 작품 (CD 미지원)"); }
        bool hd = !p.disk[2].empty() || !p.disk[3].empty();
        if (fl.find(",inst,") != std::string::npos && !hd) { if (soft) *soft = true; return khtr::tr("하드 설치가 필요한 작품 (설치 단계 미지원)"); }
    }
    if (nodisk) { if (soft) *soft = true; return p.reason.empty() ? std::string(khtr::tr("부팅할 수 있는 디스크가 없음")) : p.reason; }
    return "";
}
inline std::string block_reason(const prof::Profile & p, const std::map<std::string, std::string> & kv) { bool s = false; std::string r = block_reason_raw(p, kv, &s); return s ? std::string() : r; }   /* 2d: 막는 사유(C2 CD 미지원 등)만 */
inline std::string dos_note(const prof::Profile & p, const std::map<std::string, std::string> & kv) { bool s = false; std::string r = block_reason_raw(p, kv, &s); return s ? r : std::string(); }   /* 2d: 막지 않고 DOS 프롬프트로 열 때 정보창에 보일 사유 */

/* r019: zip 안의 디스크 이미지 — 먼저 메모리로 풀어 sha1 을 구하고, 이미 등록된 해시면 디스크에 쓰지 않는다 (같은 이미지는 한 번만).
   새 이미지는 games\_zip\<첫 이미지 sha1 앞 12자>\ 에 푼다 (이름이 아니라 해시가 키 → 같은 zip 을 날짜만 바꿔 복사해도 한 벌).
   knownid 가 채워지면 = zip 안 이미지가 전부 이미 등록돼 있음(풀지 않음). */
/* r020 (#248): 우리가 만드는 파일 이름은 ASCII — 한글 등 비ASCII 바이트 연속은 _ 하나로 */
inline std::string ascii_safe(const std::string & s) { std::string o; bool pend = false; for (unsigned char ch : s) { if (ch >= 0x80) { if (!pend) { o += '_'; pend = true; } } else { o += (char)ch; pend = false; } } return o; }
inline bool unzip_images(Ctx & c, const std::string & zipfile, const std::string & sig, std::string & outdir, std::vector<std::string> & files, std::string & err, std::string * knownid = NULL) {
    (void)sig;
    zp::Zip z; if (!zp::open(zipfile, z, &err)) return false;
    std::vector<const zp::Entry *> im; for (auto & e : z.e) if (!e.isdir && img_ext(base_of(e.name)) && e.usize > 0) im.push_back(&e);
    if (im.empty()) { err = khtr::tr("zip 안에 디스크 이미지가 없음"); return false; }
    struct It { const zp::Entry * e; std::string bn, sha; std::vector<uint8_t> buf; bool known; };
    std::vector<It> its; std::set<std::string> used; size_t nknown = 0; std::string kid;
    for (auto * e : im) {
        It t; t.e = e; t.bn = ascii_safe(sys_from_ini(base_of(e->name))); std::string er;
        std::string key = lower(t.bn); int k = 2; while (used.count(key)) { size_t d = t.bn.find_last_of('.'); std::string b2 = d == std::string::npos ? t.bn : t.bn.substr(0, d), x = d == std::string::npos ? "" : t.bn.substr(d); t.bn = b2 + "_" + std::to_string(k++) + x; key = lower(t.bn); }
        used.insert(key);
        if (!zp::extract(z, *e, t.buf, er)) { err = e->name + ": " + er; return false; }
        prof::Sha1 s; if (!t.buf.empty()) s.add(&t.buf[0], t.buf.size()); t.sha = s.hex();
        auto h = c.hashidx.find(t.sha); t.known = h != c.hashidx.end(); if (t.known) { nknown++; kid = h->second; t.buf.clear(); t.buf.shrink_to_fit(); }
        its.push_back(std::move(t));
    }
    if (nknown == its.size()) { if (knownid) *knownid = kid; return true; }
    std::sort(its.begin(), its.end(), [](const It & a, const It & b) { return lower(a.bn) < lower(b.bn); });
    make_dir(c.games_dir); std::string zr = join(c.games_dir, "_zip"); make_dir(zr); outdir = join(zr, its[0].sha.substr(0, 12)); make_dir(outdir);
    for (auto & t : its) {
        std::string dst = join(outdir, t.bn); uint64_t sz = 0, mt = 0;
        if (file_stat(dst, sz, mt) && sz == t.e->usize) { files.push_back(t.bn); continue; }
        if (t.known) { std::vector<uint8_t> b2; std::string er; if (!zp::extract(z, *t.e, b2, er)) { err = er; return false; } t.buf.swap(b2); }   /* 일부만 새로운 zip: 같은 작품 폴더에 모아 둔다 */
        FILE * f = fopen(dst.c_str(), "wb"); if (!f) { err = khtr::tr("풀 폴더에 쓸 수 없음"); return false; }
        bool ok = t.buf.empty() || fwrite(t.buf.data(), 1, t.buf.size(), f) == t.buf.size(); fclose(f); if (!ok) { err = khtr::tr("쓰기 실패 (디스크 공간?)"); return false; }
        files.push_back(t.bn);
    }
    std::sort(files.begin(), files.end()); return true;
}

/* ---- r019: game.ini 의 [game] 구역 값을 고친다 (mode 0 = 없을 때만 넣음, 1 = 쉼표 목록에 더함, 2 = " | " 목록에 더함, 3 = 덮어씀) */
struct KVu { std::string k, v; int mode; };
inline bool ini_patch(const std::string & path, const std::vector<KVu> & ups) {
    FILE * f = fopen(path.c_str(), "rb"); if (!f) return false; std::string all; char b[4096]; size_t n; while ((n = fread(b, 1, sizeof b, f)) > 0) all.append(b, n); fclose(f);
    std::vector<std::string> L; { size_t p = 0; while (p <= all.size()) { size_t q = all.find('\n', p); if (q == std::string::npos) { if (p < all.size()) L.push_back(all.substr(p)); break; } L.push_back(all.substr(p, q - p)); p = q + 1; } }
    size_t gs = L.size(); for (size_t i = 0; i < L.size(); i++) { std::string t = L[i]; while (!t.empty() && (t.back() == '\r' || t.back() == ' ')) t.pop_back(); if (t == "[game]") { gs = i; break; } }
    if (gs == L.size()) { L.push_back("[game]"); }
    size_t ge = gs + 1; while (ge < L.size() && (L[ge].empty() || L[ge][0] != '[')) ge++;
    for (auto & u : ups) {
        size_t at = std::string::npos; for (size_t i = gs + 1; i < ge; i++) { size_t e = L[i].find('='); if (e != std::string::npos && L[i].compare(0, e, u.k) == 0 && e == u.k.size()) { at = i; break; } }
        if (at == std::string::npos) { L.insert(L.begin() + gs + 1, u.k + "=" + u.v); ge++; continue; }
        std::string cur = L[at].substr(u.k.size() + 1); while (!cur.empty() && (cur.back() == '\r')) cur.pop_back();
        if (u.mode == 0) { if (cur.empty()) L[at] = u.k + "=" + u.v; continue; }
        if (u.mode == 3) { L[at] = u.k + "=" + u.v; continue; }
        std::string sepv = u.mode == 1 ? "," : " | "; bool has = false;
        { size_t p = 0; while (p <= cur.size()) { size_t q = cur.find(sepv, p); std::string it = cur.substr(p, q == std::string::npos ? std::string::npos : q - p); if (it == u.v) has = true; if (q == std::string::npos) break; p = q + sepv.size(); } }
        if (!has) L[at] = u.k + "=" + (cur.empty() ? u.v : cur + sepv + u.v);
    }
    std::string o; for (auto & l : L) { o += l; o += '\n'; }
    return write_all(path, o);   /* K-409: 곧바로 덮으면 쓰는 도중에 꺼질 때 설정이 잘린다 */
}
/* DB 의 ignore 목록(보조 이미지) 에 있는 이미지만으로 된 묶음이면 그 DB 작품을 돌려준다 */
inline const prof::DbGame * db_by_ignore(const std::vector<prof::DbGame> * db, const std::vector<prof::ImgInfo> & imgs) {
    if (!db || imgs.empty()) return NULL;
    for (auto & d : *db) { auto it = d.g.find("ignore"); if (it == d.g.end()) continue; std::vector<std::string> L = prof::split_list(it->second); size_t m = 0;
        for (auto & i : imgs) for (auto & h : L) if (!i.sha1.empty() && i.sha1 == h) { m++; break; }
        if (m == imgs.size()) return &d; }
    return NULL;
}
inline std::string img_set_label(const std::string & title, const std::vector<prof::ImgInfo> & imgs) {
    bool hd = false; for (auto & i : imgs) if (i.fmt == prof::F_HDI || i.fmt == prof::F_NHD || i.fmt == prof::F_RAWHD || i.fmt == prof::F_VHD) hd = true;
    return title + " (" + (hd ? "HDD" : "FD") + (imgs.size() > 1 || !hd ? " " + std::to_string(imgs.size()) + khtr::tr("장") : std::string()) + ")";
}
/* 같은 작품의 다른 이미지를 이미 등록된 작품(tgt)에 「함께 있는 이미지」로 붙인다. 주 작품에 제작사·연도가 비어 있으면 상속 */
inline void attach_companion(Ctx & c, const std::string & tgt, const std::string & label, const std::string & sig, const std::vector<std::string> & sha, const std::string & company, const std::string & year, const std::string & msrc) {
    std::vector<KVu> u; u.push_back({ "more", label, 2 }); u.push_back({ "sigs", sig, 1 });
    for (auto & h : sha) { u.push_back({ "sha1s", h, 1 }); c.hashidx[h] = tgt; }
    if (!company.empty()) u.push_back({ "company", company, 0 }); if (!year.empty()) u.push_back({ "year", year, 0 }); if (!msrc.empty()) u.push_back({ "metasrc", msrc, 0 });
    ini_patch(join(join(c.games_dir, tgt), "game.ini"), u); c.reg[sig] = tgt;
}
/* 옛 등록(r018 이전)에서 생긴 같은 이미지 중복을 합친다: 해시 집합이 같은 자동 등록 작품은 먼저 등록된 것만 남기고 나머지는 games\_중복\ 로 옮긴다(지우지 않음) */
/* K-037: 증분 스킵 — game.ini·imgdir 의 크기·시각이 merge_sig= 와 같고 files= 가 있으면 dir·sha 재계산 없이 저장된 sha1s= 로 판정(결과 동일, 매 부팅 전수 재스캔 제거) */
inline std::string merge_sig_of(const std::string & gi, const std::string & imgdir) {
    uint64_t s1 = 0, m1 = 0, s2 = 0, m2 = 0; file_stat(gi, s1, m1); if (!imgdir.empty()) file_stat(imgdir, s2, m2);
    char b[96]; snprintf(b, sizeof b, "%llu:%llu:%llu:%llu", (unsigned long long)s1, (unsigned long long)m1, (unsigned long long)s2, (unsigned long long)m2); return b;
}
inline int merge_dups(Ctx & c, std::vector<std::string> * log) {
    /* K-038b: 자동 합치기 끔(슨상 「애초에 안 합치면 되잖어」) — dup 판정·dup_of 기록·merge_sig 기록 모두 하지 않는다 */
    (void)c; (void)log; return 0;
    std::vector<std::string> files, subs; list_dir(c.games_dir, files, &subs);
    std::sort(subs.begin(), subs.end(), [](const std::string & a, const std::string & b) { return a.size() != b.size() ? a.size() < b.size() : a < b; });
    std::map<std::string, std::string> first; int moved = 0; int skipped = 0;
    for (auto & s : subs) {
        if (s.empty() || s[0] == '_') continue; std::string gi = join(join(c.games_dir, s), "game.ini"); prof::Ini ini; if (!prof::ini_load(gi, ini) || !ini.count("game")) continue;
        auto & g = ini["game"]; if (g.count("dup_of")) continue; const bool isauto = g.count("auto") && g["auto"] == "1";   /* 1b-3: 이미 중복 표시한 작품은 건너뜀. t723: 직접 지정(auto≠1) 항목도 files= 는 채운다(중복 숨김은 자동 항목만) */
        std::string imgdir = sys_from_ini(g.count("imgdir") ? g["imgdir"] : std::string()); if (imgdir.empty() || !dir_exists(imgdir)) continue;
        {   /* K-037: 변한 게 없으면 sha 루프를 통째로 건너뛴다 — 저장된 sha1s= 로 first·dup 판정만 */
            bool has_files = g.count("files") != 0;
            auto itms = g.find("merge_sig");
            std::string sig = merge_sig_of(gi, imgdir);
            if (has_files && itms != g.end() && itms->second == sig) {
                std::set<std::string> hs; { const std::string & sv = g.count("sha1s") ? g["sha1s"] : std::string(); size_t p = 0; while (p <= sv.size()) { size_t q = sv.find(',', p); if (q == std::string::npos) q = sv.size(); if (q > p) hs.insert(sv.substr(p, q - p)); p = q + 1; } }
                if (!hs.empty()) {
                    if (isauto) {
                        std::string same; bool all = true; for (auto & h : hs) { auto it = first.find(h); if (it == first.end()) { all = false; break; } if (same.empty()) same = it->second; else if (same != it->second) { all = false; break; } }
                        if (all && !same.empty()) {
                            std::string src = g.count("srcdir") ? g["srcdir"] : std::string();
                            if (ini_patch(gi, { { "dup_of", same, 3 } })) { moved++; if (!src.empty()) ini_patch(join(join(c.games_dir, same), "game.ini"), { { "alt_src", src, 2 } }); if (log) log->push_back("중복 합침: " + s + " → " + same + " (목록에서만 숨김, 폴더는 그대로)"); }
                            skipped++; continue;
                        }
                        for (auto & h : hs) if (!first.count(h)) first[h] = s;
                    }
                    skipped++; continue;
                }
            }
            ini_patch(gi, { { "merge_sig", sig, 3 } });
        }
        std::vector<std::string> f2; list_dir(imgdir, f2, NULL); std::set<std::string> hs; std::vector<std::pair<std::string, std::string> > fh; for (auto & f : f2) if (img_ext(f)) { std::string h = c.cache ? c.cache->sha1(join(imgdir, f)) : prof::sha1_file(join(imgdir, f)); if (!h.empty()) { hs.insert(h); fh.push_back(std::make_pair(f, h)); } }
        if (hs.empty()) continue;
        if (!g.count("files") && g.count("sha1s")) {   /* kx-clean: 옛 항목에 files= (갱신 때 같은 작품을 알아보는 열쇠)를 한 번 채운다 - 기록된 sha1 에 맞는 이미지 이름만 */
            std::set<std::string> rec; { const std::string & sv = g["sha1s"]; size_t p = 0; while (p <= sv.size()) { size_t q = sv.find(',', p); if (q == std::string::npos) q = sv.size(); if (q > p) rec.insert(sv.substr(p, q - p)); p = q + 1; } }
            std::string fv; for (auto & x : fh) if (rec.count(x.second)) fv += (fv.empty() ? "" : ",") + acp_to_u8(x.first);
            if (!fv.empty()) ini_patch(gi, { { "files", fv, 3 } });
        }
        if (!isauto) continue;
        std::string same; bool all = true; for (auto & h : hs) { auto it = first.find(h); if (it == first.end()) { all = false; break; } if (same.empty()) same = it->second; else if (same != it->second) { all = false; break; } }
        if (all && !same.empty()) {
            /* 1b-3 (#510-4): 사용자 폴더는 옮기거나 이름을 바꾸지 않는다 — game.ini 에 dup_of 만 적어 목록에서 숨긴다 */
            std::string src = g.count("srcdir") ? g["srcdir"] : std::string();
            if (ini_patch(gi, { { "dup_of", same, 3 } })) {
                moved++; if (!src.empty()) ini_patch(join(join(c.games_dir, same), "game.ini"), { { "alt_src", src, 2 } });
                if (log) log->push_back("중복 합침: " + s + " → " + same + " (목록에서만 숨김, 폴더는 그대로)");
            }
            continue;
        }
        for (auto & h : hs) if (!first.count(h)) first[h] = s;
        if (g.count("sha1s") == 0) { std::string v; for (auto & h : hs) v += (v.empty() ? "" : ",") + h; ini_patch(gi, { { "sha1s", v, 3 } }); }
    }
    return moved;
}

/* kx-dedup: same srcdir + same image file set = patch update of the same work, not a new entry.
   key = srcdir (case/separator insensitive) + recognized image basenames (lower).
   new entries record files= at registration; legacy filename-style disk_* also match. id, title, saves, settings stay. */
inline std::string norm_path(const std::string & s) {
    std::string o; for (unsigned char ch : s) { char c = (char)tolower(ch); o += c == '/' ? '\\' : c; }
    while (o.size() > 1 && o.back() == '\\') o.pop_back(); return o;
}
inline std::string base_name_of(const std::string & p) {
    size_t s = p.find_last_of("\\/"); return s == std::string::npos ? p : p.substr(s + 1);
}
inline bool is_hex40(const std::string & v) {
    if (v.size() != 40) return false; for (unsigned char ch : v) if (!isxdigit(ch)) return false; return true;
}
inline std::string find_same_source(Ctx & c, const std::string & srcpath, const std::vector<prof::ImgInfo> & imgs, bool * partial = NULL) {
    if (partial) *partial = false; std::string part;   /* t723: 직접 지정(auto≠1) 항목은 이미지 한 장씩 들어오므로 이름이 항목 이름의 일부면 같은 작품 */
    std::set<std::string> want;
    for (auto & i : imgs) { std::string b = lower(acp_to_u8(i.base)); if (!b.empty()) want.insert(b); }
    if (want.empty()) return std::string();
    std::string ns = norm_path(acp_to_u8(srcpath));
    std::vector<std::string> files, subs; list_dir(c.games_dir, files, &subs);
    for (auto & s : subs) {
        if (s.empty() || s[0] == '_') continue;
        prof::Ini gi; if (!prof::ini_load(join(join(c.games_dir, s), "game.ini"), gi) || !gi.count("game")) continue;
        auto & g = gi["game"]; /* K-038b: dup_of 무시 — 숨김 표시가 있어도 같은 경로 판정에 포함한다 */
        auto it = g.find("srcdir"); if (it == g.end() || norm_path(it->second) != ns) continue;
        std::set<std::string> have; std::vector<std::map<std::string, std::string> *> secs; secs.push_back(&g);
        for (auto & sc : gi) if (sc.first.compare(0, 6, "entry:") == 0) secs.push_back(&sc.second);   /* t723: 직접 지정 항목은 디스크 이름이 [entry:…] 칸에 있다 */
        auto addv = [&](const std::string & v) {
            std::string b = lower(base_name_of(v));
            if (!b.empty() && b != "-" && !is_hex40(b)) have.insert(b);
        };
        static const char * const sk[] = { "disk_a", "disk_b", "disk_c", "disk_d", "cd" };
        for (auto * sp : secs) {
            auto & m = *sp;
            for (auto k : sk) { auto jt = m.find(k); if (jt != m.end()) addv(jt->second); }
            { auto jt = m.find("swap"); if (jt != m.end()) { size_t p = 0;
                while (p <= jt->second.size()) { size_t q = jt->second.find(',', p); if (q == std::string::npos) q = jt->second.size();
                    addv(jt->second.substr(p, q - p)); if (q == jt->second.size()) break; p = q + 1; } } }
            { auto jt = m.find("files"); if (jt != m.end()) { size_t p = 0;
                while (p <= jt->second.size()) { size_t q = jt->second.find(',', p); if (q == std::string::npos) q = jt->second.size();
                    addv(jt->second.substr(p, q - p)); if (q == jt->second.size()) break; p = q + 1; } } }
        }
        if (!have.empty() && have == want) return s;
        if (part.empty() && !have.empty() && !(g.count("auto") && g["auto"] == "1")) {
            bool sub = true; for (auto & n : want) if (!have.count(n)) { sub = false; break; }
            if (sub) part = s;
        }
    }
    if (!part.empty() && partial) *partial = true;
    return part;
}
/* kx-dedup: retire superseded zip extraction copies (games/_zip/<sha12>) whose images are all in oldshas.
   move to games/_zip/_old (never delete). keepdir (the fresh extraction) is skipped. */
inline void retire_zip_copies(Ctx & c, const std::string & keepdir, const std::vector<std::string> & oldshas) {
    if (oldshas.empty()) return;
    std::set<std::string> oldset(oldshas.begin(), oldshas.end());
    std::string zd = join(c.games_dir, "_zip");
    std::vector<std::string> zf, zs; list_dir(zd, zf, &zs);
    for (auto & z : zs) {
        if (z.empty() || z[0] == '_') continue;
        std::string zdir = join(zd, z); if (zdir == keepdir) continue;
        std::vector<std::string> zfl; list_dir(zdir, zfl, NULL);
        std::set<std::string> zh;
        for (auto & f : zfl) {
            if (!img_ext(f)) continue;
            std::string h = c.cache ? c.cache->sha1(join(zdir, f)) : prof::sha1_file(join(zdir, f));
            if (!h.empty()) zh.insert(h);
        }
        if (zh.empty()) continue;
        bool all = true; for (auto & h : zh) if (!oldset.count(h)) { all = false; break; }
        if (!all) continue;
        std::string od = join(zd, "_old"); make_dir(od);
        std::string dst = join(od, z); int k = 2;
        while (dir_exists(dst)) dst = join(od, z + "_" + std::to_string(k++));
        plat::move_file(zdir, dst);
    }
}

/* K-366: 디스크 안에 글자 "USER DISK" 가 있으면 그 드라이브를 유저 디스크 대상으로 적는다 */
inline bool aw_has_userdisk_text(const std::string & path)
{
    FILE * f = fopen(path.c_str(), "rb"); if (!f) return false;
    static const char pat[10] = { 'U','S','E','R',' ','D','I','S','K','\0' };
    std::vector<char> buf(1 << 20); std::string tail; bool found = false;
    for (;;) { size_t n = fread(buf.data(), 1, buf.size(), f); if (!n) break;
        std::string chunk = tail + std::string(buf.data(), n);
        if (chunk.find(pat, 0, 9) != std::string::npos) { found = true; break; }
        tail = chunk.size() > 8 ? chunk.substr(chunk.size() - 8) : chunk;
        if (ftell(f) > (long)(64 << 20)) break; }
    fclose(f); return found;
}
inline char aw_userdisk_letter(const Work & w, const prof::Profile & q)
{
    for (int i = 1; i >= 0; i--) { if (q.disk[i].empty()) continue; if (aw_has_userdisk_text(join(w.dir, q.disk[i]))) return i ? 'B' : 'A'; }
    return 0;
}
/* kx-clean: 등급 순서(작을수록 좋음). 갱신 때 기존 등급이 더 좋으면 낮추지 않는다. */
inline int grade_rank(const std::string & g) { return g.empty() || g == "-" ? 100 : (unsigned char)g[0]; }
/* K-385: sha1의 작품 묶음 키 — 추가 DB 묶음이 있으면 그 묶음, 없으면 기본 DB 작품 차례. 동급생 2처럼 추가 DB에 없는 해시도 기본 DB로 갈린다. */
inline std::string grp_of(Ctx & c, const std::string & h) {
    if (h.empty()) return std::string();
    const int g = prof::xdb().group(h); if (g) return "x" + std::to_string(g);
    if (c.db) for (size_t i = 0; i < c.db->size(); i++) for (auto & md : (*c.db)[i].media) if (md.second == h) return "d" + std::to_string(i);
    return std::string();
}
/* K-385: 마이그레이션 — 방금 쓴 game.ini를 번호 붙여 베낀다 (.bak, .bak1, ...). 베끼기 실패면 false (그 작품은 안 쓴다). */
inline bool migrate_backup_file(const std::string & gp) {
    FILE * t = fopen(gp.c_str(), "rb"); if (!t) return true; fclose(t);
    for (int n = 0; n < 100; n++) {
        std::string bk = gp + ".bak"; if (n) bk += std::to_string(n);
        FILE * e = fopen(bk.c_str(), "rb"); if (e) { fclose(e); continue; }
        FILE * in = fopen(gp.c_str(), "rb"); FILE * out = fopen(bk.c_str(), "wb");
        if (!in || !out) { if (in) fclose(in); if (out) fclose(out); return false; }
        char buf[8192]; size_t r; bool ok = true;
        while ((r = fread(buf, 1, sizeof buf, in)) > 0) if (fwrite(buf, 1, r, out) != r) { ok = false; break; }
        if (fclose(out) != 0) ok = false;
        fclose(in);
        return ok;
    }
    return false;
}
struct FreshInfo { prof::Profile q; nk::Result r; std::string title, year, maker, msrc, jshort, judge; bool curated = false; const nk::Game * g = NULL; };
inline FreshInfo fresh_info(Ctx & c, const Work & w, const std::vector<prof::ImgInfo> & imgs) {
    FreshInfo F; static const std::vector<prof::DbGame> none;
    khtr::raw() = true;
    F.q = prof::resolve("", imgs, c.db ? *c.db : none, w.name);
    F.curated = F.q.src == "DB";
    if (c.nk && c.nk->loaded) F.r = nk::match(*c.nk, imgs, w.name);
    khtr::raw() = false;
    F.title = pretty(w.name);
    if (F.curated && !F.q.title.empty()) F.title = F.q.title;
    F.g = (F.r.game >= 0 && (F.r.grade == 'A' || F.r.grade == 'B')) ? &c.nk->g[F.r.game] : NULL;
    if (F.g) {
        if (!F.curated) F.title = F.g->title;
        bool hy = F.g->year != "" && F.g->year != "-" && F.g->year != "????" && F.g->ysrc != "none", hm = F.g->maker != "" && F.g->maker != "-" && F.g->msrc != "none";
        if (hy) F.year = F.g->year; if (hm) F.maker = F.g->maker;
        if (hy) F.msrc = F.g->ysrc; if (hm && F.msrc.find(F.g->msrc) == std::string::npos) F.msrc += (F.msrc.empty() ? "" : ",") + F.g->msrc;
    }
    if (w.demo && lower(F.title).find("demo") == std::string::npos) F.title += " (Demo)";
    khtr::raw() = true;
    F.jshort = F.curated ? std::string(khtr::tr("확인됨 (DB 일치)")) : F.r.shortt;
    F.judge = F.curated ? khtr::fmt(khtr::tr("DB 일치 - %s"), (F.q.title.empty() ? F.q.reason : F.q.title).c_str()) : F.r.text;
    khtr::raw() = false;
    return F;
}
/* K-385: auto=1 등록을 새로 깐 꼴로 맞춘다. 사람이 더한 줄(관리 대상 아닌 열쇠·[entry:*])은 그대로 둔다.
 * keep_disks=true(묶인 줄)면 디스크 자리·sha1s·files는 지금 것을 그대로 두고 merged_keep=1을 붙인다. 바꿀 것이 없으면 파일도 .bak도 안 건드린다. */
inline bool migrate_patch(Ctx & c, const std::string & gp, const Work & w, const std::vector<prof::ImgInfo> & imgs, const std::string & sig, const std::string & srcpath, bool keep_disks) {
    prof::Ini gi; std::vector<std::string> order;
    if (!prof::ini_load(gp, gi, &order) || !gi.count("game") || gi["game"]["auto"] != "1") return true;
    if (!keep_disks) {   /* K-388: 부르는 쪽과 무관하게 이 등록이 묶인 줄이면 스스로 keep으로 바꾼다 — 두 번째 갱신에서 디스크가 빠지던 까닭 */
        auto & gm0 = gi["game"];
        if (gm0.count("merged_keep") && gm0["merged_keep"] == "1") keep_disks = true;   /* K-387: count로 읽는다 — 읽으면서 빈 열쇠를 만들면 안 묶인 줄에도 merged_keep= 가 적힌다 */
        else if (gm0.count("sha1s")) {
            std::set<std::string> imgsha;
            for (auto & i : imgs) if (!i.sha1.empty()) imgsha.insert(lower(i.sha1));
            for (auto & h : prof::split_list(gm0["sha1s"])) if (!h.empty() && !imgsha.count(lower(h))) { keep_disks = true; break; }
        }
    }
    FreshInfo F = fresh_info(c, w, imgs);
    const prof::Profile & q = F.q; const nk::Game * g = F.g;
    auto U = [](const std::string & s) { return acp_to_u8(s); };
    std::map<std::string, std::string> want;
    want["title"] = F.title; want["imgdir"] = U(w.dir); want["srcdir"] = U(srcpath);
    if (!keep_disks) want["sig"] = sig;   /* K-388: 묶인 줄의 sig·sigs는 글자 그대로 둔다 (파일 시각이 바뀌어도 줄이 흔들리지 않게) */
    if (!keep_disks) {
        std::string sv, fv;
        for (auto & i : imgs) if (!i.sha1.empty()) sv += (sv.empty() ? "" : ",") + i.sha1;
        for (auto & i : imgs) { std::string b = U(i.base); if (!b.empty()) fv += (fv.empty() ? "" : ",") + b; }
        if (!sv.empty()) want["sha1s"] = sv;
        if (!fv.empty()) want["files"] = fv;
        if (F.curated && !q.dbhit_id.empty()) want["dbid"] = q.dbhit_id;
        if (!F.curated) {
            static const char * const dk[4] = { "disk_a", "disk_b", "disk_c", "disk_d" };
            for (int i = 0; i < 4; i++) if (!q.disk[i].empty()) want[dk[i]] = U(q.disk[i]);
            want["boot_drive"] = std::string(1, q.bootletter);
            { auto mi = q.kv.find("machine"); if (mi != q.kv.end() && mi->second == "pc88") { want["machine"] = "pc88"; char ul = aw_userdisk_letter(w, q); if (ul) want["userdisk"] = std::string(1, ul); } }
            if (!q.swap.empty()) { std::string wv; for (size_t i = 0; i < q.swap.size(); i++) wv += (i ? "," : "") + U(q.swap[i]); want["swap"] = wv; }
            if (q.install_required) want["install_required"] = "1";
            { auto cdi = q.kv.find("cd"); if (cdi != q.kv.end() && !cdi->second.empty()) want["cd"] = U(cdi->second); }
        }
        if (!F.curated && g && F.r.grade == 'A') want["font_kind"] = "jp";
        { auto mi = q.kv.find("mouse"); if (!F.curated && mi != q.kv.end() && !mi->second.empty()) want["mouse"] = mi->second; }
    }
    if (!F.maker.empty()) want["company"] = F.maker;
    if (!F.year.empty()) want["year"] = F.year;
    if (!F.msrc.empty()) want["metasrc"] = F.msrc;
    if (g) { want["nk_gid"] = g->gid; want["nk_flags"] = g->flags; want["nk_media"] = g->media; }
    if (!F.curated && g && F.r.game >= 0 && (F.r.grade == 'B' || F.r.grade == 'C')) want["orig"] = c.nk->g[F.r.game].title;
    if (!keep_disks) {
        std::string bg0;
        if (!g && c.nk && c.nk->loaded) { if (nk::src_key_ok(nk::src_base(srcpath)) && nk::by_name(*c.nk, nk::src_base(srcpath), bg0) == 1) want["boot_gid"] = bg0; }
        if (!g && c.stab && c.stab->loaded) {
            if (!want.count("boot_gid") || want["boot_gid"].empty()) {   /* K-387: 없는 열쇠를 읽어 빈 값으로 만들지 않는다 */
                std::set<std::string> st; stem::work_stems(imgs, st); bool hd = false; for (auto & i : imgs) if (i.fmt == prof::F_HDI || i.fmt == prof::F_NHD || i.fmt == prof::F_RAWHD) hd = true;
                stem::Verdict v = stem::judge(*c.stab, st);
                if (v.autolink && !v.top.empty()) { want["boot_gid"] = stem::pick_gid(c.stab->g[v.top[0].g], hd); want["boot_how"] = "stem"; }
                else if (!v.top.empty()) want["stem_cand"] = stem::cand_pack(*c.stab, v, hd);
            }
            want["stem_done"] = "1";
        }
    }
    if (F.curated && !q.dbhit_title.empty()) want["dbhit"] = q.dbhit_title;
    want["grade"] = F.curated ? "A" : std::string(1, F.r.grade); want["jshort"] = F.jshort; want["judge"] = F.judge; want["auto_note"] = q.reason;
    if (F.curated) want["curated"] = "1";
    static const char * const MG[] = { "title", "imgdir", "srcdir", "sig", "sha1s", "files", "dbid", "disk_a", "disk_b", "disk_c", "disk_d", "boot_drive", "machine", "userdisk", "swap", "install_required", "cd", "font_kind", "mouse", "company", "year", "metasrc", "nk_gid", "nk_flags", "nk_media", "orig", "boot_gid", "boot_how", "stem_cand", "stem_done", "dbhit", "grade", "jshort", "judge", "auto_note", "curated" };
    auto & gm = gi["game"];
    std::map<std::string, std::string> ngm = gm;
    static const std::set<std::string> KEEPSET = { "disk_a", "disk_b", "disk_c", "disk_d", "cd", "swap", "boot_drive", "sha1s", "files", "boot_gid", "boot_how", "stem_cand" };
    static const std::set<std::string> PRESERVE = { "mouse", "stem_done", "dbid", "auto_note" };   /* K-388: 지금 줄에 있으면 그대로 둔다 (새로 깐 꼴에 없어도 지우지 않음) */
    for (const char * k : MG) {
        if (keep_disks && (KEEPSET.count(k) || !strcmp(k, "sig"))) continue;
        if (PRESERVE.count(k) && gm.count(k)) continue;
        auto iw = want.find(k);
        if (iw != want.end()) ngm[k] = iw->second; else ngm.erase(k);
    }
    {   /* K-388: 새로 깐 꼴에 없는 cd·userdisk가 지금 줄에 있고 파일이 있으면 남긴다 */
        for (const char * k : { "cd", "userdisk" }) {
            if (!ngm.count(k) && gm.count(k) && !gm[k].empty()) {
                bool keepit = true;
                if (!strcmp(k, "cd")) { uint64_t sz = 0, mt = 0; keepit = file_stat(join(w.dir, gm[k]), sz, mt) && sz > 0; }
                if (keepit) ngm[k] = gm[k];
            }
        }
    }
    if (!keep_disks) {   /* sigs 목록에 더한다 (없으면 새로) — K-388: 묶인 줄은 sigs도 그대로 */
        std::string cur = gm.count("sigs") ? gm["sigs"] : std::string();
        bool has = false; size_t p = 0;
        while (p <= cur.size()) { size_t q2 = cur.find(',', p); if (q2 == std::string::npos) q2 = cur.size(); if (cur.compare(p, q2 - p, sig) == 0) has = true; if (q2 >= cur.size()) break; p = q2 + 1; }
        if (!has) ngm["sigs"] = cur.empty() ? sig : cur + "," + sig;
    }
    if (keep_disks) ngm["merged_keep"] = "1";
    if (ngm == gm) return true;   /* 바뀔 것 없음 — 파일도 .bak도 안 건드린다 */
    if (!migrate_backup_file(gp)) return false;
    gi["game"] = ngm;
    if (std::find(order.begin(), order.end(), "game") == order.end()) order.insert(order.begin(), "game");
    return prof::ini_write(gp, gi, order, "; PC-98 PLAYER 자동 등록 (r019) -- 직접 고쳐도 됩니다. UTF-8. auto=1 은 자동 등록 표시.", false);
}
/* 한 작품을 등록(또는 이미 있으면 건너뜀). 이미지는 w.dir 의 w.files (zip 작품은 먼저 풀어서 같은 흐름으로). */
inline Result register_core(Ctx & c, const Work & w, const std::string & sig, const std::string & srcpath, bool dry) {
    Result R;
    std::vector<prof::ImgInfo> imgs; std::vector<std::string> skipped;
    for (auto & f : w.files) {
        std::string path = join(w.dir, f); prof::ImgInfo i = prof::probe(path);
        if (i.fmt == prof::F_UNKNOWN || i.fmt == prof::F_NOTIMG) { skipped.push_back(f); continue; }
        if (i.size < (96ull << 20)) i.sha1 = c.cache ? c.cache->sha1(path) : prof::sha1_file(path);
        prof::probe_boot(i); prof::fat_sig(i); imgs.push_back(i);
    }
    if (imgs.empty()) { R.st = Result::SKIP; bool q_ = false;
#if defined(_WIN32)
        for (auto & f : w.files) if (f.find('?') != std::string::npos) q_ = true;   /* K-412: Windows gives "?" for a letter that is not in its code page; the file cannot be opened by that name */
#endif
        R.note = q_ ? khtr::tr("이름에 이 PC 에서 못 읽는 글자가 있어 뺐습니다. 파일 이름을 바꿔 주세요") : khtr::tr("이미지 형식을 알 수 없음"); return R; }
    std::vector<std::string> shas; for (auto & i : imgs) if (!i.sha1.empty()) shas.push_back(i.sha1);
    bool xnew = false;   /* K-326: 추가 DB 가 다른 작품이라고 한 묶음 - 이미 있는 작품에 붙이지 않고 따로 등록 */
    std::string split_from_;   /* K-385: 묶인 줄에서 새로 낸 줄의 옛 id */
    if (w.xsplit || w.nsplit) {
        std::string kid; for (auto & i : imgs) { auto h = c.hashidx.find(i.sha1); if (!i.sha1.empty() && h != c.hashidx.end()) kid = h->second; }
        prof::Ini gi0; const std::string gp = join(join(c.games_dir, kid), "game.ini"); const std::string me = grp_of(c, imgs[0].sha1); bool mixed = false;
        if (!kid.empty() && prof::ini_load(gp, gi0) && gi0.count("game")) for (auto & h : prof::split_list(gi0["game"]["sha1s"])) { const std::string o = grp_of(c, h); if (!o.empty() && o != me && w.xsplit) mixed = true; }
        if (!mixed && w.nsplit && !kid.empty() && gi0.count("game")) { const std::string my = grp_key_u8(acp_to_u8(w.files[0])); for (auto & f : prof::split_list(gi0["game"]["files"])) if (!f.empty() && grp_key_u8(f) != my) mixed = true; }   /* K-411 */
        if (kid.empty()) xnew = w.xsplit;
        else if (mixed) {   /* K-385: 예전에 한 작품으로 묶여 등록된 줄은 나누지 않는다 — id·디스크 자리를 그대로 두고 제목·판정만 켜지는 디스크의 게임 것으로 맞추며 merged_keep=1을 붙인다. 나머지는 새 줄로 더한다 */
            auto & G = gi0["game"]; const std::string bid = G["dbid"]; if (G["auto"] != "1") { R.st = Result::EXISTS; R.id = kid; R.note = khtr::tr("이미 등록됨"); return R; }   /* 손으로 정한 항목은 건드리지 않는다 */
            const std::string bd = G["boot_drive"]; std::string own; if (!bd.empty()) own = G[std::string("disk_") + (char)tolower((unsigned char)bd[0])];
            for (const char * k : { "disk_a", "disk_b", "disk_c", "disk_d" }) if (own.empty()) own = G[k];
            bool mine = false; for (auto & i : imgs) if (lower(acp_to_u8(i.base)) == lower(own)) mine = true;   /* K-388: 주인은 켜지는 디스크만 본다 (dbid로 뒤집지 않는다) */
            if (!mine) {
                /* K-388: 이 묶음만 가진 줄(묶인 줄이 아닌 쪽)이 이미 있으면 그쪽이 이미 등록됨 — 폴더 순서에 기대지 않는다 (sig가 바뀌어 다시 와도 새 줄이 또 생기지 않게) */
                std::string own2;
                for (auto & cid : c.ids) {
                    if (cid == kid) continue;
                    prof::Ini ci; if (!prof::ini_load(join(join(c.games_dir, cid), "game.ini"), ci) || !ci.count("game")) continue;
                    std::set<std::string> cs; for (auto & h : prof::split_list(ci["game"]["sha1s"])) if (!h.empty()) cs.insert(lower(h));
                    bool all = true; for (auto & h : shas) if (!cs.count(lower(h))) { all = false; break; }
                    if (all && !shas.empty()) { own2 = cid; break; }
                }
                if (!own2.empty()) { R.st = Result::EXISTS; R.id = own2; R.note = khtr::tr("이미 등록됨"); c.reg[sig] = own2; return R; }
                xnew = true; split_from_ = kid;
            }
            else {
                R.st = Result::EXISTS; R.id = kid; R.note = khtr::tr("이미 등록됨"); if (dry) return R;
                migrate_patch(c, gp, w, imgs, sig, w.dir, true);   /* K-385: 묶인 줄 유지 — 디스크 자리·파일 목록은 안 건드리고 제목·판정만 켜지는 게임 것으로 */
                c.reg[sig] = kid; for (auto & h : shas) c.hashidx[h] = kid;
                for (auto & h : prof::split_list(G["sha1s"])) if (!h.empty()) c.hashidx[h] = kid;   /* 묶인 줄의 나머지 해시도 이 id로 남긴다 (다음 훑기에서 다시 갈라지지 않게) */
                return R;
            }
        }
    }
    if (!xnew) {   /* r019 (#247-1): 이미지가 전부 이미 등록된 해시면 같은 작품 - 처음 등록한 경로만 남긴다 */
        size_t nk_ = 0; std::string kid; for (auto & i : imgs) { auto h = c.hashidx.find(i.sha1); if (!i.sha1.empty() && h != c.hashidx.end()) { nk_++; kid = h->second; } }
        if (nk_ == imgs.size()) { R.st = Result::EXISTS; R.id = kid; R.note = std::string(khtr::tr("같은 이미지가 이미 등록됨")) + " → " + kid; if (!dry) { ini_patch(join(join(c.games_dir, kid), "game.ini"), { { "sigs", sig, 1 } }); c.reg[sig] = kid; if (c.migrate) migrate_patch(c, join(join(c.games_dir, kid), "game.ini"), w, imgs, sig, srcpath, false); } return R; }   /* K-385: 마이그레이션 때 auto=1은 새로 깐 꼴로 */
    }
    static const std::vector<prof::DbGame> none; khtr::raw() = true;   /* zz19 (5269): 저장할 판정 문구는 한글 원문 */
    prof::Profile q = prof::resolve("", imgs, c.db ? *c.db : none, w.name);
    bool curated = q.src == "DB";
    nk::Result r; if (c.nk && c.nk->loaded) r = nk::match(*c.nk, imgs, w.name);
    khtr::raw() = false;
    std::string title = pretty(w.name), year, maker, msrc, genre;
    const nk::Game * g = (r.game >= 0 && (r.grade == 'A' || r.grade == 'B')) ? &c.nk->g[r.game] : NULL;
    if (curated && !q.title.empty()) title = q.title;
    if (g) {
        if (!curated) title = g->title;
        bool hy = g->year != "" && g->year != "-" && g->year != "????" && g->ysrc != "none", hm = g->maker != "" && g->maker != "-" && g->msrc != "none";
        if (hy) year = g->year; if (hm) maker = g->maker;
        if (hy) msrc = g->ysrc; if (hm && msrc.find(g->msrc) == std::string::npos) msrc += (msrc.empty() ? "" : ",") + g->msrc;   /* 연도 출처 + 제작사 출처 */
    } else if (r.game >= 0 && r.grade == 'C') { /* 후보는 제목을 바꾸지 않는다 */ }
    if (w.demo && lower(title).find("demo") == std::string::npos) title += " (Demo)";   /* K-362: 파일 이름의 (Demo) 가 목록 제목에 보이게 */
    {   /* r019 (#247-1): 같은 작품의 다른 이미지(또는 DB ignore 에 오른 보조 이미지)는 새 작품으로 만들지 않고 주 작품에 붙인다 */
        const prof::DbGame * ig = curated ? NULL : db_by_ignore(c.db, imgs);
        std::string tgt; if (ig) { auto it = c.dbidx.find(ig->id); if (it != c.dbidx.end()) tgt = it->second; }
        else if (curated && !q.dbhit_id.empty()) { auto it = c.dbidx.find(q.dbhit_id); if (it != c.dbidx.end()) tgt = it->second; }
        else if (g) { auto it = c.nkidx.find(g->gid); if (it != c.nkidx.end()) tgt = it->second; }
        std::string lab = img_set_label(g ? g->title : pretty(w.name), imgs);
        if (!tgt.empty() && !xnew && !w.demo) {   /* K-362: 데모 묶음은 본편에 붙이지 않고 제 줄로 등록 */
            R.st = Result::EXISTS; R.id = tgt; R.note = khtr::fmt(khtr::tr("같은 작품의 다른 이미지 → %s 의 「함께 있는 이미지」로 붙임"), tgt.c_str());
            if (!dry) attach_companion(c, tgt, lab, sig, shas, maker, year, msrc);
            return R;
        }
        if (ig && !w.demo) {   /* 주 작품이 아직 없음: 주 작품을 등록할 때 붙인다 (이 묶음은 아직 등록된 것으로 치지 않아 다음 훑기에서도 다시 시도) */
            R.st = Result::EXISTS; R.id = ig->id; R.note = khtr::fmt(khtr::tr("보조 이미지 - 주 작품(%s)이 등록되면 붙음"), ig->id.c_str());
            if (!dry) { Ctx::Pend pd; pd.dbid = ig->id; pd.label = lab; pd.sig = sig; pd.sha = shas; pd.company = maker; pd.year = year; pd.msrc = msrc; c.pend.push_back(pd); }
            return R;
        }
    }
    khtr::raw() = true;
    std::string jshort = curated ? std::string(khtr::tr("확인됨 (DB 일치)")) : r.shortt, judge = curated ? khtr::fmt(khtr::tr("DB 일치 - %s"), (q.title.empty() ? q.reason : q.title).c_str()) : r.text;
    khtr::raw() = false;
    R.judge = judge; R.title = title; R.grade = curated ? "A" : std::string(1, r.grade); R.jshort = jshort; R.metasrc = msrc; R.year = year; R.maker = maker;
    {   /* kx-dedup: same srcdir + same file names = patch update. swap images in place, keep id. */
        bool part = false; std::string tgt = xnew ? std::string() : find_same_source(c, srcpath, imgs, &part);
        if (!tgt.empty() && part) {   /* t723: 직접 지정 항목의 이미지 한 장이 바뀐 것 - 해시·sig 만 보태고 손으로 정한 항목 설정(디스크 자리·제목·등급)은 건드리지 않는다 */
            R.st = Result::EXISTS; R.id = tgt;
            R.note = khtr::fmt(khtr::tr("같은 경로·같은 파일명 → %s 이미지 교체 (제목·세이브·설정 유지)"), tgt.c_str());
            if (dry) return R;
            std::vector<KVu> u; u.push_back({ "sig", sig, 3 });
            { std::string sv; for (auto & h : shas) sv += (sv.empty() ? "" : ",") + h; if (!sv.empty()) u.push_back({ "sha1s", sv, 1 }); }
            ini_patch(join(join(c.games_dir, tgt), "game.ini"), u);
            c.reg[sig] = tgt; for (auto & h : shas) c.hashidx[h] = tgt;
            return R;
        }
        if (!tgt.empty()) {
            R.st = Result::EXISTS; R.id = tgt;
            R.note = khtr::fmt(khtr::tr("같은 경로·같은 파일명 → %s 이미지 교체 (제목·세이브·설정 유지)"), tgt.c_str());
            if (dry) return R;
            std::string gi_path = join(join(c.games_dir, tgt), "game.ini");
            std::vector<std::string> oldshas; std::string old_grade, old_dbid;
            { prof::Ini gi0; if (prof::ini_load(gi_path, gi0) && gi0.count("game")) {
                { auto og = gi0["game"].find("grade"); if (og != gi0["game"].end()) old_grade = og->second;
                  auto od = gi0["game"].find("dbid"); if (od != gi0["game"].end()) old_dbid = od->second; }
                auto sh = gi0["game"].find("sha1s");
                if (sh != gi0["game"].end()) { size_t p = 0;
                    while (p <= sh->second.size()) { size_t q = sh->second.find(',', p);
                        if (q == std::string::npos) q = sh->second.size();
                        if (q > p) oldshas.push_back(sh->second.substr(p, q - p));
                        if (q == sh->second.size()) break; p = q + 1; } } } }
            std::set<std::string> oldset(oldshas.begin(), oldshas.end());
            std::vector<KVu> u; u.push_back({ "sig", sig, 3 });
            { auto mi88_ = q.kv.find("machine"); if (mi88_ != q.kv.end() && mi88_->second == "pc88") u.push_back({ "machine", "pc88", 0 }); }   /* K-359: 기존 자동 등록분에도 판별 결과를 남긴다 (수동 지정이 있으면 mode 0이라 안 덮음) */
            { auto mi88_ = q.kv.find("machine"); if (mi88_ != q.kv.end() && mi88_->second == "pc88") { char ul_ = aw_userdisk_letter(w, q); if (ul_) u.push_back({ "userdisk", std::string(1, ul_), 0 }); } }   /* K-366 */
            { std::string sv; for (auto & h : shas) if (!oldset.count(h)) sv += (sv.empty() ? "" : ",") + h;
                if (!sv.empty()) u.push_back({ "sha1s", sv, 1 }); }
            { std::string fv; for (auto & i : imgs) { std::string b = acp_to_u8(i.base);
                    if (!b.empty()) fv += (fv.empty() ? "" : ",") + b; }
                if (!fv.empty()) u.push_back({ "files", fv, 3 }); }
            u.push_back({ "imgdir", acp_to_u8(w.dir), 3 });   /* zip 작품: 새로 푼 사본 폴더로 (옛 사본은 아래에서 _old 로 옮겨지므로 안 바꾸면 이미지를 못 찾는다) */
            if (!old_dbid.empty() && c.db) {   /* DB 작품은 디스크 자리를 sha1 로 정한다 - 패치판은 sha1 이 달라 자리를 잃으므로, 안 맞는 자리 하나에 바뀐 이미지 하나면 이름으로 직접 잇는다 */
                const prof::DbGame * dg = NULL; for (auto & d : *c.db) if (d.id == old_dbid) { dg = &d; break; }
                if (dg) {
                    std::set<std::string> dbsha; for (auto & kv : dg->g) { if (kv.first.compare(0, 5, "disk_") == 0) { if (is_hex40(kv.second)) dbsha.insert(kv.second); }
                        else if (kv.first == "swap") { size_t p = 0; while (p <= kv.second.size()) { size_t q2 = kv.second.find(',', p); if (q2 == std::string::npos) q2 = kv.second.size(); if (is_hex40(kv.second.substr(p, q2 - p))) dbsha.insert(kv.second.substr(p, q2 - p)); if (q2 == kv.second.size()) break; p = q2 + 1; } } }
                    std::set<std::string> cur; for (auto & i : imgs) cur.insert(i.sha1);
                    std::vector<std::string> lost; for (const char * dk : { "disk_a", "disk_b", "disk_c", "disk_d" }) { auto it = dg->g.find(dk); if (it != dg->g.end() && is_hex40(it->second) && !cur.count(it->second)) lost.push_back(dk); }
                    std::vector<std::string> chg; for (auto & i : imgs) if (!dbsha.count(i.sha1)) chg.push_back(acp_to_u8(i.base));
                    if (lost.size() == 1 && chg.size() == 1) u.push_back({ lost[0], chg[0], 3 });
                }
            }
            R.block = block_reason(q, std::map<std::string, std::string>());
            { std::map<std::string, std::string> kv; if (g) { kv["nk_flags"] = g->flags; kv["nk_media"] = g->media; }
                if (curated) kv["curated"] = "1"; for (auto & k : q.kv) kv[k.first] = k.second; R.block = block_reason(q, kv); }
            if (old_grade.empty() || grade_rank(R.grade) <= grade_rank(old_grade)) {   /* 등급은 낮추지 않는다 - 새 판정이 같거나 더 높을 때만 판정 글도 바꾼다 */
                u.push_back({ "grade", R.grade, 3 }); u.push_back({ "jshort", jshort, 3 });
                u.push_back({ "judge", judge, 3 }); u.push_back({ "auto_note", q.reason, 3 });
            }
            if (!maker.empty()) u.push_back({ "company", maker, 0 });
            if (!year.empty()) u.push_back({ "year", year, 0 });
            if (!msrc.empty()) u.push_back({ "metasrc", msrc, 0 });
            if (curated && !q.dbhit_id.empty()) u.push_back({ "dbid", q.dbhit_id, 0 });
            if (g) { u.push_back({ "nk_gid", g->gid, 0 }); u.push_back({ "nk_flags", g->flags, 0 });
                u.push_back({ "nk_media", g->media, 0 }); }
            ini_patch(gi_path, u);   /* 목록 정리에서 뺀(tidy_hidden) 작품은 갱신돼도 숨김 그대로 - 게임 폴더 훑기가 켤 때마다 되살리지 않게 */
            if (c.migrate) migrate_patch(c, gi_path, w, imgs, sig, srcpath, false);   /* K-385 */
            if (is_zip(srcpath)) retire_zip_copies(c, w.dir, oldshas);
            c.reg[sig] = tgt; for (auto & h : shas) c.hashidx[h] = tgt;
            return R;
        }
    }
    bool inplace = false; std::string inplace_id_;   /* K-368: 게임 폴더 안 폴더는 제자리 등록 (새 폴더를 만들면 [자동] 폴더 항목과 두 벌이 된다). id 는 폴더 이름 그대로, game.ini 는 폴더 안에 */
    if (!w.demo && !xnew) {
        std::string wd_ = w.dir, gd_ = c.games_dir;
        for (auto & ch_ : wd_) if (ch_ == '\\') ch_ = '/';
        for (auto & ch_ : gd_) if (ch_ == '\\') ch_ = '/';
        while (wd_.size() > 1 && wd_.back() == '/') wd_.pop_back();
        while (gd_.size() > 1 && gd_.back() == '/') gd_.pop_back();
        size_t sl_ = wd_.find_last_of('/');
        if (sl_ != std::string::npos && lower(wd_.substr(0, sl_)) == lower(gd_)) {
            FILE * tf_ = fopen(join(w.dir, "game.ini").c_str(), "rb");
            if (!tf_) inplace = true; else fclose(tf_);
            if (inplace) { std::string fid_ = base_of(w.dir); if (!fid_.empty()) inplace_id_ = acp_to_u8(fid_); }
        }
    }
    std::string id = inplace ? inplace_id_ : make_id(w.demo ? std::string() : (curated ? q.dbhit_id : std::string()), w.demo ? std::string() : (g ? g->gid : std::string()), title, sig, c.ids);   /* K-362: 데모는 본편 id 를 받지 않고 제목에서 (ys-demo) */
    R.id = id;
    R.block = block_reason(q, std::map<std::string, std::string>());
    {   /* 등록 시점 판정에 쓸 kv (실행 불가는 목록을 만들 때 다시 계산) */
        std::map<std::string, std::string> kv; if (g) { kv["nk_flags"] = g->flags; kv["nk_media"] = g->media; } if (curated) kv["curated"] = "1";
        for (auto & k : q.kv) kv[k.first] = k.second; R.block = block_reason(q, kv);
    }
    if (dry) { R.st = Result::ADDED; R.note = R.block.empty() ? std::string(khtr::tr("등록 가능")) : std::string(khtr::tr("등록하되 실행 불가")) + ": " + R.block; return R; }
    std::string d = inplace ? w.dir : join(c.games_dir, id); make_dir(c.games_dir); if (!make_dir(d)) { R.st = Result::SKIP; R.note = khtr::tr("games 폴더에 쓸 수 없음"); return R; }   /* K-368: 제자리 등록은 폴더 자체에 game.ini */
    const std::string gi_final_ = join(d, "game.ini"), gi_tmp_ = gi_final_ + ".tmp"; FILE * f = fopen(gi_tmp_.c_str(), "wb"); if (!f) { R.st = Result::SKIP; R.note = khtr::tr("game.ini 를 쓸 수 없음"); return R; }
    auto U = [](const std::string & s) { return acp_to_u8(s); };   /* game.ini 는 UTF-8 (BOM 없음) */
    fprintf(f, "; PC-98 PLAYER 자동 등록 (r019) -- 직접 고쳐도 됩니다. UTF-8. auto=1 은 자동 등록 표시.\n[game]\nauto=1\ntitle=%s\nimgdir=%s\nsrcdir=%s\nsig=%s\n", title.c_str(), U(w.dir).c_str(), U(srcpath).c_str(), sig.c_str());
    { std::string sv; for (auto & h : shas) sv += (sv.empty() ? "" : ",") + h; if (!sv.empty()) fprintf(f, "sha1s=%s\n", sv.c_str()); }
    { std::string fv; for (auto & i : imgs) { std::string b = U(i.base); if (!b.empty()) fv += (fv.empty() ? "" : ",") + b; } if (!fv.empty()) fprintf(f, "files=%s\n", fv.c_str()); }   /* kx-dedup: update key */
    if (curated && !q.dbhit_id.empty()) fprintf(f, "dbid=%s\n", q.dbhit_id.c_str());
    if (!curated) {   /* DB 큐레이션 작품은 디스크 배치를 DB 가 정하므로 적지 않는다 */
        static const char * const dk[4] = { "disk_a", "disk_b", "disk_c", "disk_d" };
        for (int i = 0; i < 4; i++) if (!q.disk[i].empty()) fprintf(f, "%s=%s\n", dk[i], U(q.disk[i]).c_str());
        fprintf(f, "boot_drive=%c\n", q.bootletter);   /* K-001: 작품 부팅 드라이브 (settings boot_global 와 구분) */
        { auto mi88_ = q.kv.find("machine"); if (mi88_ != q.kv.end() && mi88_->second == "pc88") fprintf(f, "machine=pc88\n"); }   /* K-359: PC-88 자동 판별 결과를 적는다 */
        { auto mi88_ = q.kv.find("machine"); if (mi88_ != q.kv.end() && mi88_->second == "pc88") { char ul_ = aw_userdisk_letter(w, q); if (ul_) fprintf(f, "userdisk=%c\n", ul_); } }   /* K-366 */
        if (!q.swap.empty()) { fprintf(f, "swap="); for (size_t i = 0; i < q.swap.size(); i++) fprintf(f, "%s%s", i ? "," : "", U(q.swap[i]).c_str()); fprintf(f, "\n"); }
        if (q.install_required) fprintf(f, "install_required=1\n");
        { auto cdi = q.kv.find("cd"); if (cdi != q.kv.end() && !cdi->second.empty()) fprintf(f, "cd=%s\n", U(cdi->second).c_str()); }   /* t40: CD 자동 인식 */
    }
    if (!curated && g && r.grade == 'A') fprintf(f, "font_kind=jp\n");   /* r019 (#247-10): 롬셋과 해시가 같은 일본어 원판은 일본어 글꼴 */
    { auto mi_ = q.kv.find("mouse"); if (!curated && mi_ != q.kv.end() && !mi_->second.empty()) fprintf(f, "mouse=%s\n", mi_->second.c_str()); }   /* t864 (#2420): 새로 추가하는 작품의 마우스 항목 기본 = 필수 · K-354: 값은 resolve 기본값과 같게 (없으면 적지 않음) */
    if (!maker.empty()) fprintf(f, "company=%s\n", maker.c_str());
    if (!year.empty()) fprintf(f, "year=%s\n", year.c_str());
    if (!msrc.empty()) fprintf(f, "metasrc=%s\n", msrc.c_str());
    if (g) { fprintf(f, "nk_gid=%s\nnk_flags=%s\nnk_media=%s\n", g->gid.c_str(), g->flags.c_str(), g->media.c_str()); }
    if (!curated && r.game >= 0 && (r.grade == 'B' || r.grade == 'C')) fprintf(f, "orig=%s\n", c.nk->g[r.game].title.c_str());
    std::string bg0;
    if (!g && c.nk && c.nk->loaded) { if (nk::src_key_ok(nk::src_base(srcpath)) && nk::by_name(*c.nk, nk::src_base(srcpath), bg0) == 1) fprintf(f, "boot_gid=%s\n", bg0.c_str()); else bg0.clear(); }   /* #L5b: 원판 이름으로 표 항목이 정확히 1개일 때만 기동 줄용 boot_gid 기입(nk_gid 는 작품 합침에 쓰이므로 따로) */
    /* #L6: 순서 ① boot_gid(위 by_name) → ② sha1(nk_gid) → ③ 실행 파일 이름 줄기 점수. 확실하면(1위/2위 ≥ 2) boot_gid, 아니면 후보 3개를 stem_cand 로 남긴다. 실패는 조용히 「미확인」. */
    if (!g && c.stab && c.stab->loaded) {
        bool had = !bg0.empty();
        if (!had) {
            std::set<std::string> st; stem::work_stems(imgs, st); bool hd = false; for (auto & i : imgs) if (i.fmt == prof::F_HDI || i.fmt == prof::F_NHD || i.fmt == prof::F_RAWHD) hd = true;
            stem::Verdict v = stem::judge(*c.stab, st);
            if (v.autolink && !v.top.empty()) { fprintf(f, "boot_gid=%s\nboot_how=stem\n", stem::pick_gid(c.stab->g[v.top[0].g], hd).c_str()); }
            else if (!v.top.empty()) fprintf(f, "stem_cand=%s\n", stem::cand_pack(*c.stab, v, hd).c_str());
        }
        fprintf(f, "stem_done=1\n");
    }
    if (curated && !q.dbhit_title.empty()) fprintf(f, "dbhit=%s\n", q.dbhit_title.c_str());
    fprintf(f, "grade=%s\njshort=%s\njudge=%s\nauto_note=%s\n", R.grade.c_str(), jshort.c_str(), judge.c_str(), q.reason.c_str());
    if (!close_into(f, gi_tmp_, gi_final_)) { R.st = Result::SKIP; R.note = khtr::tr("game.ini 를 쓸 수 없음"); return R; }   /* K-409: 다 쓴 뒤 이름을 바꾼다 */
    if (!split_from_.empty()) ini_patch(join(d, "game.ini"), { { "split_from", split_from_, 0 } });   /* K-385: 묶인 줄에서 갈라진 새 줄의 옛 id */
    c.reg[sig] = id; c.ids.insert(lower(id));
    for (auto & h : shas) c.hashidx[h] = id; if (curated && !q.dbhit_id.empty()) c.dbidx[q.dbhit_id] = id; if (g) c.nkidx[g->gid] = id;
    if (curated && !q.dbhit_id.empty()) for (size_t pi = 0; pi < c.pend.size();) { if (c.pend[pi].dbid == q.dbhit_id) { auto & pd = c.pend[pi]; attach_companion(c, id, pd.label, pd.sig, pd.sha, pd.company, pd.year, pd.msrc); c.pend.erase(c.pend.begin() + pi); } else pi++; }
    R.st = Result::ADDED; R.note = R.block.empty() ? std::string(khtr::tr("등록함")) : std::string(khtr::tr("등록함 (실행 불가")) + ": " + R.block + ")"; return R;
}
inline Result register_work_in(Ctx & c, const Work & w, bool dry);
/* 같은 원본을 사용자가 다시 추가하면(= 같은 srcdir+이미지 이름 = 같은 작품) 목록 정리에서 뺀 표시(tidy_hidden)를 푼다 */
inline Result register_work(Ctx & c, const Work & w, bool dry = false) {
    Result R = register_work_in(c, w, dry);
    if (!dry && R.st == Result::ADDED && !R.id.empty() && w.zip.empty()) {   /* K-409: 꾸러미가 제 game.ini 에 제목을 적어 왔으면 그 제목으로 보여 준다(같은 게임의 두 버전이 한 이름으로 보이던 것). 사람이 바꾼 제목과 같은 칸이라 화면에서 고칠 수 있다 */
        prof::Ini pk; if (prof::ini_load(join(w.dir, "game.ini"), pk) && pk.count("game")) { auto & g = pk["game"]; if (g["auto"] != "1" && !g["title"].empty()) { prof::set_game_key(join(c.games_dir, R.id), "title_user", g["title"]); R.title = g["title"]; } } }
    if (!dry && c.user_add && R.st == Result::EXISTS && !R.id.empty()) {
        const std::string dir = join(c.games_dir, R.id); prof::Ini u;
        if (prof::ini_load(dir + "/user.ini", u) && u.count("game") && u["game"].count("tidy_hidden") && u["game"]["tidy_hidden"] == "1") {
            prof::set_game_key(dir, "tidy_hidden", ""); prof::set_game_key(dir, "merged_into", ""); c.unhid++;
            R.note += std::string(" · ") + khtr::tr("목록에서 뺐던 작품이라 다시 목록에 넣었습니다");
        }
    }
    return R;
}
/* K-409: 도스 게임 한 폴더를 등록한다. 이미 있으면 자리와 DB 짝만 맞춘다 */
inline Result register_dos(Ctx & c, const Work & w, bool dry) {
    Result R; const std::string sig = signature(w), u8dir = acp_to_u8(w.dir);
    const prof::XDb::DosEnt * de = prof::xdb().dos.empty() ? NULL : dos_match(w.dir, [&](const std::string & p) { return c.cache ? c.cache->sha1(p) : prof::sha1_file(p); });
    { auto it = c.reg.find(sig); if (it != c.reg.end()) { R.st = Result::EXISTS; R.id = it->second; R.note = khtr::tr("이미 등록됨");
        const std::string gp = join(join(c.games_dir, it->second), "game.ini"); prof::Ini gi; if (dry || !prof::ini_load(gp, gi) || !gi.count("game") || gi["game"]["auto"] != "1") return R;
        auto & g = gi["game"]; std::vector<KVu> up; const std::string old = sys_from_ini(g["dosdir"]);
        if (old != w.dir && !dir_exists(old)) { up.push_back({ "dosdir", u8dir, 3 }); up.push_back({ "srcdir", u8dir, 3 }); }   /* 폴더를 옮겼다 */
        if (g["dosid"] != (de ? de->id : std::string())) up.push_back({ "dosid", de ? de->id : std::string(), 3 });
        if (!up.empty()) ini_patch(gp, up); return R; } }
    R.title = acp_to_u8(w.name); R.id = make_id(de ? de->id : std::string(), std::string(), R.title, sig, c.ids); R.st = Result::ADDED; if (dry) { R.note = khtr::tr("등록 가능"); return R; }
    const std::string d = join(c.games_dir, R.id); make_dir(c.games_dir); if (!make_dir(d)) { R.st = Result::SKIP; R.note = khtr::tr("games 폴더에 쓸 수 없음"); return R; }
    const std::string gi_final_ = join(d, "game.ini"), gi_tmp_ = gi_final_ + ".tmp"; FILE * f = fopen(gi_tmp_.c_str(), "wb"); if (!f) { R.st = Result::SKIP; R.note = khtr::tr("game.ini 를 쓸 수 없음"); return R; }
    fprintf(f, "; Kyuhachi X 자동 등록 (도스) -- 직접 고쳐도 됩니다. UTF-8. auto=1 은 자동 등록 표시.\n[game]\nauto=1\ntitle=%s\nmachine=dos\ndosdir=%s\nsrcdir=%s\nsig=%s\nmouse=required\nstem_done=1\ngrade=-\n", R.title.c_str(), u8dir.c_str(), u8dir.c_str(), sig.c_str());
    if (de) fprintf(f, "dosid=%s\n", de->id.c_str());
    if (!close_into(f, gi_tmp_, gi_final_)) { R.st = Result::SKIP; R.note = khtr::tr("game.ini 를 쓸 수 없음"); return R; }
    c.reg[sig] = R.id; c.ids.insert(lower(R.id)); R.note = khtr::tr("등록함"); return R;
}
inline Result register_work_in(Ctx & c, const Work & w, bool dry) {
    if (!dry && c.on_dir) c.on_dir(w.dir);
    if (w.dos) return register_dos(c, w, dry);
    Result R; std::string sig = signature(w);
    { auto it = c.reg.find(sig); if (it != c.reg.end()) { R.st = Result::EXISTS; R.id = it->second; R.note = khtr::tr("이미 등록됨");
        if (!dry && c.migrate) {   /* K-385: sig로 이미 안다고 그냥 지나가면 auto=1 줄이 새로 깐 꼴로 안 맞춰진다 */
            std::vector<prof::ImgInfo> imgs;
            for (auto & f : w.files) { std::string path = join(w.dir, f); prof::ImgInfo i = prof::probe(path); if (i.fmt == prof::F_UNKNOWN || i.fmt == prof::F_NOTIMG) continue; if (i.size < (96ull << 20)) i.sha1 = c.cache ? c.cache->sha1(path) : prof::sha1_file(path); prof::probe_boot(i); prof::fat_sig(i); imgs.push_back(i); }
            if (!imgs.empty()) migrate_patch(c, join(join(c.games_dir, it->second), "game.ini"), w, imgs, sig, w.dir, false);
        }
        return R; } }
    {   /* K-393: 앱이 만든 하드(<등록 id>_hdd_N.hdi)는 게임으로 등록하지 않는다 — 섞여 있으면 빈 하드 해시를 sha1s에 넣지 않게 빼고, 그 파일만이면 건너뛴다 */
        Work wf = w; std::vector<std::string> keep; bool any_hdi = false;
        for (auto & f : wf.files) { const std::string pre = prof::hdd_app_prefix(f);
            bool drop = !pre.empty() && c.ids.count(pre);
            if (!pre.empty() && !drop) for (auto & o : wf.files) { if (o == f) continue; const std::string st = lower(stem_of(o)); if (st == pre || st.rfind(pre + "-", 0) == 0 || st.rfind(pre + "_", 0) == 0) { drop = true; break; } }
            if (drop) { any_hdi = true; continue; } keep.push_back(f); }   /* K-393: 같은 폴더/묶음의 게임이 만든 하드는 이 게임의 것으로 본다 */
        if (any_hdi) {
            if (keep.empty()) {
                bool same_folder = false;
                { std::vector<std::string> rf, rd; list_dir(w.dir, rf, &rd); for (auto & f : rf) if (img_ext(f) && prof::hdd_app_prefix(f).empty()) { same_folder = true; break; } }
                if (!same_folder) for (auto & cid : c.ids) { prof::Ini ci; if (!prof::ini_load(join(join(c.games_dir, cid), "game.ini"), ci) || !ci.count("game")) continue; auto ii = ci["game"].find("imgdir"); if (ii != ci["game"].end() && norm_path(sys_from_ini(ii->second)) == norm_path(sys_from_ini(w.dir))) { same_folder = true; break; } }
                if (same_folder) { R.st = Result::SKIP; R.note = khtr::tr("앱이 만든 설치 하드라 건너뜀"); return R; }
            } else wf.files = keep;
        }
        if (!w.zip.empty()) {
            Work w2 = wf; std::string err, ex; std::vector<std::string> fl;
            std::string kid; if (!unzip_images(c, w.zip, sig, ex, fl, err, &kid)) { R.st = Result::SKIP; R.note = "zip: " + err; return R; }
            if (!kid.empty()) { R.st = Result::EXISTS; R.id = kid; R.note = std::string(khtr::tr("zip 안 이미지가 이미 등록됨")) + " → " + kid; if (!dry) { ini_patch(join(join(c.games_dir, kid), "game.ini"), { { "sigs", sig, 1 } }); c.reg[sig] = kid; } return R; }
            std::vector<std::string> kf; for (auto & f : fl) { const std::string pre = prof::hdd_app_prefix(f); if (!pre.empty() && c.ids.count(pre)) continue; kf.push_back(f); }
            if (kf.empty()) { R.st = Result::SKIP; R.note = khtr::tr("앱이 만든 설치 하드라 건너뜀"); return R; }
            w2.dir = ex; w2.files = kf; w2.zip.clear();
            return register_core(c, w2, sig, w.zip, dry);
        }
        return register_core(c, wf, sig, wf.dir, dry);
    }
}

struct Summary { int added = 0, exists = 0, skipped = 0, blocked = 0; std::vector<std::string> lines; std::vector<std::string> added_ids, added_why; };   /* t44a (#494): 이번에 추가된 작품 id · 자동 판정 근거 한 줄 */
/* K-326: 이름 끝 숫자를 디스크 번호로 보고 묶은 것(「작품」+「작품 2」)을 추가 DB 로 가른다. 모든 이미지가 추가 DB 에 있고 작품이 둘 이상일 때만 */
inline void split_by_xdb(Ctx & c, const Work & w, std::vector<Work> & out) {
    if (w.dos || !c.cache || prof::xdb().by.empty() || !w.zip.empty() || w.files.size() < 2) { out.push_back(w); return; }
    std::vector<std::string> ord; std::map<std::string, Work> m; std::map<std::string, std::string> sg;
    for (auto & f : w.files) {
        const std::string p = join(w.dir, f); uint64_t sz = 0, mt = 0; if (!file_stat(p, sz, mt) || sz >= (96ull << 20)) { out.push_back(w); return; }
        const std::string h = c.cache->sha1(p); const std::string g = grp_of(c, h); if (g.empty()) { out.push_back(w); return; }
        if (!m.count(g)) { ord.push_back(g); m[g].dir = w.dir; m[g].xsplit = true; m[g].nsplit = w.nsplit; }
        m[g].files.push_back(f); sg[h] = g;
    }
    bool same = ord.size() < 2;
    /* K-385: 기본 DB의 same 판정으로 xdb 묶음을 합치지 않는다 — 동급생 1·2처럼 기본 DB 한 작품([[game] media에 두 작품 해시가 같이 든 것])에 두 게임을 적어 둔 경우도 추가 DB 묶음대로 갈라야 새로 깐 꼴과 같아진다. 한 작품의 디스크 여러 장은 같은 xdb 묶음이라 안 갈라진다. */
    if (same) { out.push_back(w); return; }
    for (auto & g : ord) { Work & n = m[g]; n.name = n.files.size() == 1 ? prof::trim(nk::strip_name(n.files[0])) : stem_of(n.files[0]); if (n.name.empty()) n.name = n.files[0]; out.push_back(n); }
}
inline void run_works(Ctx & c, const std::vector<Work> & ws0, Summary & S, bool dry = false) {
    std::vector<Work> ws; for (auto & w : ws0) split_by_xdb(c, w, ws);
    int k154_n = 0;
    for (auto & w : ws) {
        if (c.on_progress) c.on_progress(k154_n++, (int)ws.size(), pretty(w.name));
        Result r = register_work(c, w, dry);
        if (!dry && c.cache) c.cache->save();   /* K-154: 작품마다 저장 - 중간에 꺼도 다음에 이어서 */
        if (r.st == Result::ADDED) { S.added++; if (!r.block.empty()) S.blocked++; S.added_ids.push_back(r.id); S.added_why.push_back(r.note); } else if (r.st == Result::EXISTS) S.exists++; else S.skipped++;
        if ((r.st != Result::EXISTS || r.note.find("→") != std::string::npos) && S.lines.size() < 400) S.lines.push_back(std::string(r.st == Result::ADDED ? "+ " : "- ") + pretty(w.name) + "  " + (r.grade.empty() ? std::string() : r.grade + " ") + r.note);
    }
}

} /* namespace aw */
