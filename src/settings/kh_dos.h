/* kh_dos.h -- K-409: IBM PC 도스 게임. 디스크 이미지가 없는 폴더 하나가 게임 하나다.
 * 게임 폴더의 「dos」 바로 아래 폴더만 본다(exe 가 든 아무 폴더나 넣으면 윈도 프로그램이 섞인다). kh_addwork.h 안에서 include (namespace aw). */
#pragma once
struct DosExe { std::string rel; uint64_t size = 0; int cls = 0; };   /* rel = 게임 폴더 기준 경로('\\'). cls 0 = 배치 파일, 1 = exe · com, 2 = 설치 · 설정 */
/* 윈도에서 도스박스를 부르는 배치 파일인가 (한글판 묶음에 흔하다) */
inline bool dos_win_bat(const std::string & path) {
    FILE * f = fopen(path.c_str(), "rb"); if (!f) return true; char b[4097]; const size_t n = fread(b, 1, 4096, f); fclose(f); const std::string l = lower(std::string(b, n));
    return l.find("dosbox") != std::string::npos || l.find("%~dp0") != std::string::npos || l.find("chcp 65001") != std::string::npos; }
/* 실행 파일 머리: 0 = 도스(MZ 뿐이거나 LE/LX, com), 1 = 윈도(PE · NE), 2 = 못 읽음 */
inline int dos_exe_kind(const std::string & path) {
    FILE * f = fopen(path.c_str(), "rb"); if (!f) return 2;
    unsigned char h[64]; const size_t n = fread(h, 1, sizeof h, f); int r = 0;
    if (n == sizeof h && h[0] == 'M' && h[1] == 'Z' && (h[0x18] | (h[0x19] << 8)) >= 0x40) {
        const long at = (long)(h[0x3C] | (h[0x3D] << 8) | (h[0x3E] << 16) | ((unsigned)h[0x3F] << 24)); unsigned char s[2];
        if (at > 0 && fseek(f, at, SEEK_SET) == 0 && fread(s, 1, 2, f) == 2 && ((s[0] == 'P' && s[1] == 'E') || (s[0] == 'N' && s[1] == 'E'))) r = 1; }
    fclose(f); return n ? r : 2;
}
inline bool dos_skip_dir(const std::string & s) { const std::string l = lower(s); return l.empty() || l[0] == '.' || l[0] == '_' || l.find("dosbox") != std::string::npos || l == "saves" || l == "directx"; }
inline int dos_cls(const std::string & name) {   /* -1 = 게임이 아님 */
    const std::string l = lower(name); const size_t d = l.find_last_of('.'); if (d == std::string::npos) return -1;
    const std::string e = l.substr(d + 1), b = l.substr(0, d); if (e != "exe" && e != "com" && e != "bat") return -1;
    static const char * const NO[] = { "dos4gw", "dos32a", "cwsdpmi", "pmodew", "dosbox", "dosbox-x", "unins000", "uninst", "uninstal", "univbe", "uvconfig", "pkunzip", "unzip", "arj", "lha", "autorun" };
    for (const char * q : NO) if (b == q) return -1;
    static const char * const SET[] = { "install", "instal", "setup", "config", "setsound", "sndsetup", "setmain", "readme", "help", "catalog", "order", "register" };
    for (const char * q : SET) if (b.compare(0, strlen(q), q) == 0) return 2;
    return e == "bat" ? 0 : 1;
}
inline void dos_scan_in(const std::string & root, const std::string & rel, int depth, std::vector<DosExe> & out) {
    std::vector<std::string> fs, sb; list_dir(rel.empty() ? root : join(root, rel), fs, &sb);
    for (auto & f : fs) { const int k = dos_cls(f); if (k < 0) continue; const std::string r = rel.empty() ? f : rel + "\\" + f, p = join(root, r);
        DosExe x; x.rel = r; x.cls = k; uint64_t mt = 0; if (!file_stat(p, x.size, mt) || !x.size) continue;
        if (lower(f).compare(f.size() - 4, 4, ".exe") == 0 && dos_exe_kind(p) == 1) continue;   /* 윈도 프로그램 */
        if (lower(f).compare(f.size() - 4, 4, ".bat") == 0 && dos_win_bat(p)) continue;
        out.push_back(x); if (out.size() > 400) return; }
    if (depth > 0) for (auto & s : sb) if (!dos_skip_dir(s)) dos_scan_in(root, rel.empty() ? s : rel + "\\" + s, depth - 1, out);
}
/* 고르기 차례: 배치 파일 → exe · com → 설치 · 설정, 같은 갈래 안에서는 얕은 폴더 → 이름 */
inline std::vector<DosExe> dos_scan(const std::string & root) {
    std::vector<DosExe> v; dos_scan_in(root, std::string(), 2, v);
    auto dep = [](const std::string & s) { int n = 0; for (char c : s) if (c == '\\') n++; return n; };
    std::sort(v.begin(), v.end(), [&](const DosExe & a, const DosExe & b) { if (a.cls != b.cls) return a.cls < b.cls; const int x = dep(a.rel), y = dep(b.rel); if (x != y) return x < y; return lower(a.rel) < lower(b.rel); });
    return v;
}
/* 물어볼 것 없이 정해지는 실행 파일: 설치 · 설정을 뺀 것이 하나뿐일 때 */
inline std::string dos_only(const std::vector<DosExe> & v) { std::string r; int n = 0; for (auto & x : v) if (x.cls < 2) { if (!n++) r = x.rel; } return n == 1 ? r : std::string(); }
inline void dos_find_in(const std::string & root, const std::string & rel, const std::string & want, int depth, std::vector<std::string> & out) {
    std::vector<std::string> fs, sb; list_dir(rel.empty() ? root : join(root, rel), fs, &sb);
    for (auto & f : fs) if (lower(f) == want) out.push_back(join(rel.empty() ? root : join(root, rel), f));
    if (depth > 0) for (auto & s : sb) if (!dos_skip_dir(s)) dos_find_in(root, rel.empty() ? s : rel + "\\" + s, want, depth - 1, out);
}
/* DB 에서 이 폴더의 게임을 찾는다. 적힌 파일이 이름과 sha1 까지 다 맞아야 한다(엔진 실행 파일 하나로는 딴 게임과 섞인다) */
template <class Sha> inline const prof::XDb::DosEnt * dos_match(const std::string & root, Sha sha) {
    for (size_t ei = prof::xdb().dos.size(); ei-- > 0;) { auto & e = prof::xdb().dos[ei];   /* 뒤 파일이 이긴다 */
        bool all = !e.files.empty();
        for (auto & w : e.files) { std::vector<std::string> at; dos_find_in(root, std::string(), w.first, 2, at); bool one = false; for (auto & p : at) if (sha(p) == w.second) { one = true; break; } if (!one) { all = false; break; } }
        if (all) return &e; }
    return NULL;
}
