/* app/kh_dosgame.h -- K-409: machine=dos 게임을 켜는 데 쓰는 것. 원본 폴더는 C: 로 읽기만 하고, 바뀐 파일은 saves\<게임>\c 에 쌓는다(엔진의 overlay 드라이브). */
static bool gh_is_dosgame(const GProfile & p) { if (!KH_OTHER_MACHINES) return false;   /* K-421 */ auto m = p.kv.find("machine"), d = p.kv.find("dosdir"); return m != p.kv.end() && m->second == "dos" && d != p.kv.end() && !d->second.empty(); }
static std::string gh_kv(const GProfile & p, const char * k) { auto i = p.kv.find(k); return i == p.kv.end() ? std::string() : i->second; }
static std::string gh_dos_root(const GProfile & p) { return aw::sys_from_ini(gh_kv(p, "dosdir")); }
/* 실행할 파일(게임 폴더 기준). 차례: 사용자가 고른 것 > DB > 하나뿐인 것. "*" = DOS 프롬프트, 빈칸 = 물어봐야 한다 */
static std::string gh_dos_exe(const GProfile & p) {
    const std::string root = gh_dos_root(p); std::string v = aw::sys_from_ini(gh_kv(p, "dosexe")); if (v == "*") return v;
    if (v.size() > 2 && v[1] == ':') v = v.substr(2); while (!v.empty() && (v[0] == '\\' || v[0] == '/')) v.erase(0, 1);
    uint64_t sz = 0, mt = 0; if (!v.empty() && aw::file_stat(aw::join(root, v), sz, mt)) return v;
    const std::vector<aw::DosExe> l = aw::dos_scan(root);
    if (!v.empty() && v.find('\\') == std::string::npos) for (auto & x : l) if (aw::lower(aw::base_of(x.rel)) == aw::lower(v)) return x.rel;   /* DB 는 파일 이름만 적는다 */
    if (!v.empty()) gh_log("DOSGAME run file not found: %s", v.c_str());
    return aw::dos_only(l);
}
static bool gh_dos_name83(const std::string & s) {   /* 짧은 이름 그대로 cd 할 수 있는 폴더인가 */
    const size_t d = s.find('.'); const std::string b = s.substr(0, d), e = d == std::string::npos ? std::string() : s.substr(d + 1);
    if (b.empty() || b.size() > 8 || e.size() > 3 || e.find('.') != std::string::npos) return false;
    for (unsigned char c : s) if (c <= ' ' || c >= 0x7F || strchr("\"*+,/:;<=>?[\\]|", c)) return false; return true;
}
struct GDosRun { std::string root, over, cd, run; };   /* root = C: 로 올릴 원본, over = 바뀐 것을 쌓을 곳, cd = C: 안의 폴더, run = 명령 */
static GDosRun gh_dos_plan(const GProfile & p) {
    GDosRun r; const std::string exe = gh_dos_exe(p), base = gh_dos_root(p), sv = gApp.savedir + "\\" + std::string(p.id ? p.id : "x") + "\\c";
    std::vector<std::string> d; { size_t a = 0; for (;;) { const size_t b = exe.find('\\', a); if (b == std::string::npos) break; d.push_back(exe.substr(a, b - a)); a = b + 1; } }
    size_t k = 0; for (size_t i = 0; i < d.size(); i++) if (!gh_dos_name83(d[i])) k = i + 1;   /* 긴 이름 · 한글 폴더는 그 안을 C: 로 삼는다 */
    r.root = base; r.over = sv; for (size_t i = 0; i < k; i++) { r.root += "\\" + d[i]; r.over += "\\" + d[i]; }
    for (size_t i = k; i < d.size(); i++) r.cd += "\\" + d[i];
    if (!exe.empty() && exe != "*") { const std::string f = aw::base_of(exe), a = gh_kv(p, "dosargs"); r.run = (aw::lower(f).size() > 4 && aw::lower(f).compare(f.size() - 4, 4, ".bat") == 0 ? "call " : "") + f + (a.empty() ? "" : " " + a); }
    return r;
}
static void gh_mkdirs(const std::string & p) { for (size_t i = 3; i <= p.size(); i++) if (i == p.size() || p[i] == '\\' || p[i] == '/') plat::mkdir(p.substr(0, i).c_str()); }
#if defined(__ANDROID__)
#include <unistd.h>
#include <sys/stat.h>
#include <errno.h>
#endif
/* 안드로이드: 엔진의 overlay 드라이브는 폴더 경로도 도스 글자표로 바꾸려다 한글 경로를 못 찾는다(파일을 못 만든다). 앱 안쪽에 영문 이름의 바로가기를 두고 그것만 보여 준다 */
static std::string gh_dos_hostpath(std::string s, const char * alias) {
#if defined(__ANDROID__)
    for (auto & c : s) if (c == '\\') c = '/';
    const char * ip = SDL_AndroidGetInternalStoragePath(); if (plat::exists((gApp.savedir + "\\_noalias").c_str())) ip = NULL;   /* 시험: saves\_noalias 가 있으면 바로가기를 못 만든 것으로 친다 */
    if (ip && *ip) { const std::string l = std::string(ip) + "/" + alias; struct stat st; if (lstat(l.c_str(), &st) == 0 && S_ISLNK(st.st_mode)) unlink(l.c_str());
        if (symlink(s.c_str(), l.c_str()) == 0) return l; gh_log("DOSGAME alias %s failed errno=%d, using the real path", alias, errno); }
    for (unsigned char c : s) if (c >= 0x80) { gh_log("DOSGAME alias missing and the path is not ASCII: in-game saves would be lost"); gApp.note = phr_("dos_alias_fail"); for (const char * q : { ". ", "\xE3\x80\x82" }) { const size_t at_ = gApp.note.find(q); if (at_ != std::string::npos && at_ + strlen(q) < gApp.note.size()) { if (q[0] == 46) gApp.note[at_ + 1] = 10; else gApp.note.insert(at_ + 3, "\n"); break; } } gApp.note_until = SDL_GetTicks() + 20000u; break; }
#endif
    (void)alias; return s; }
static std::string gh_dos_conf(const GProfile & p, int cpuspd) {   /* 처음 값: 빠르기 6000 · SB16 · SVGA */
    static const char * const SP[5] = { "fixed 6000", "fixed 12000", "fixed 25000", "max", "fixed 3000" };
    std::string sp = gh_kv(p, "pc_speed"), sd = gh_kv(p, "pc_sound"), vd = gh_kv(p, "pc_video"), c;
    std::string cy = SP[cpuspd < 0 || cpuspd > 4 ? 0 : cpuspd]; if (cpuspd < 0 && !sp.empty()) { bool num = true; for (char ch : sp) if (ch < '0' || ch > '9') num = false; if (num) cy = "fixed " + sp; else if (sp == "max") cy = "max"; }   /* cpuspd = 이 작품에서 고른 빠르기, -1 = 안 골랐음(DB → 6000). 전역 빠르기는 PC-98 의 것이라 도스에 옮기지 않는다 */
    static const char * const VO[] = { "svga_s3", "vgaonly", "ega", "cga", "tandy" }; bool ok = false; for (const char * q : VO) if (vd == q) ok = true; if (!ok) vd = "svga_s3";
    static const char * const SO[] = { "sb16", "sbpro2", "sbpro1", "sb2", "sb1", "none" }; ok = false; for (const char * q : SO) if (sd == q) ok = true; if (!ok) sd = "sb16";
    c = "[dosbox]\nmachine=" + vd + "\nmemsize=16\nfastbioslogo=true\nstartbanner=false\n[cpu]\ncycles=" + cy + "\n[sblaster]\nsbtype=" + sd + "\nsbbase=220\nirq=7\ndma=1\nhdma=5\noplmode=auto\n";
    return c;
}
static void gh_dos_note_hidden(const GDosRun & r);
static std::string gh_dos_autoexec(const GProfile & p) {
    kbt::g_dos = true;
    const GDosRun r = gh_dos_plan(p); gh_mkdirs(r.over);
    std::string ae = "mount c \"" + gh_dos_hostpath(r.root, "dosc") + "\"\nmount c \"" + gh_dos_hostpath(r.over, "doso") + "\" -t overlay\n";
    if (!p.cd.empty()) ae += "imgmount d \"" + p.cd + "\" -t iso\n";
    ae += "c:\n"; if (!r.cd.empty()) ae += "cd " + r.cd + "\n"; if (!r.run.empty()) ae += r.run + "\n";
    gh_log("DOSGAME C:=%s, changes in %s, run=[%s]", r.root.c_str(), r.over.c_str(), r.run.c_str()); gh_dos_note_hidden(r); return ae;
}
/* 이어하기를 불러도 되는 때: C: 로 옮겨 갔고(= mount 둘이 끝남) 셸이 아닌 프로그램이 0.1초 넘게 돌고 있을 때. 그 앞에 부르면 상태 안의 옛 폴더로 다시 붙고 시작 명령이 섞인다.
 * 프롬프트로 켠 때는 도는 프로그램이 없으므로 C: 로 옮긴 뒤 3초. 25초가 지나면 그냥 부른다. */
static bool gh_dos_resume_ready(unsigned since) {
    static unsigned tc = 0, tp = 0; if (since < 400) { tc = tp = 0; } if (since > 25000) return true;
    if (!Drives[2] || DOS_GetDefaultDrive() != 2) { tc = tp = 0; return false; }
    if (!tc) tc = since; const uint16_t p = dos.psp(); const bool prog = p && DOS_PSP(p).GetParent() != p;
    if (!prog) tp = 0; else if (!tp) tp = since; const bool ok = (tp && since - tp >= 100) || since - tc >= 3000;
    if (ok) { gh_log("DOSGAME resume ready at %u ms (%s)", since, tp ? "program running" : "prompt"); tc = tp = 0; } return ok;
}
/* ---- 상태 저장의 짝 <상태>.dos: 저장할 때의 원본 폴더(이름 · 크기 · 고친 때)와 실행한 파일의 sha1.
 * 불러올 때 실행 파일이 바뀌었거나, 있던 파일이 없거나 크기가 다르면 거절한다(메모리에 남은 것과 어긋난다). 고친 때만 다르면 알리고 연다.
 * saves\\<게임>\\c 에 같은 이름이 있는 파일은 게임이 원본에서 안 읽으므로 견주지 않는다. c 는 되돌리지 않는다 - 나중에 한 게임 안 저장이 사라지지 않게. */
static void gh_dos_walk(const std::string & root, const std::string & rel, int depth, std::vector<std::string> & out) {
    std::vector<std::string> fs, sb; aw::list_dir(rel.empty() ? root : aw::join(root, rel), fs, &sb);
    for (auto & f : fs) { if (out.size() >= 20000) return; out.push_back(rel.empty() ? f : rel + "\\" + f); }
    if (depth > 0) for (auto & s : sb) if (!s.empty() && s[0] != '.') gh_dos_walk(root, rel.empty() ? s : rel + "\\" + s, depth - 1, out);
}
static bool gh_dos_overlaid(const std::set<std::string> & ov, const std::string & rel) { return ov.count(aw::lower(rel)) != 0; }
static std::set<std::string> gh_dos_overset(const std::string & over) { std::vector<std::string> v; if (aw::dir_exists(over)) gh_dos_walk(over, std::string(), 8, v); std::set<std::string> s; for (auto & x : v) { std::string l = aw::lower(x); const size_t at = l.find(".dboverlay_"); if (at != std::string::npos && l.size() > at + 15) l.erase(at, 15);   /* .DBOVERLAY_DEL_<이름> = 게임이 지운 것 */ s.insert(l); } return s; }
static bool gh_copy_file(const std::string & from, const std::string & to, bool over = true);
static bool gh_dos_pair_save(const std::string & sp) {
    const unsigned t0 = SDL_GetTicks(); const GDosRun r = gh_dos_plan(gApp.prof_); std::vector<std::string> v; gh_dos_walk(r.root, std::string(), 8, v);
    std::string o = "KHDOS1\n"; { const std::string x = gh_dos_exe(gApp.prof_); if (!x.empty() && x != "*") { const std::string f = aw::base_of(x), rel = r.cd.empty() ? f : r.cd.substr(1) + "\\" + f; o += "exe\t" + gApp.shacache.sha1(aw::join(r.root, rel)) + "\t" + aw::acp_to_u8(rel) + "\n"; } }
    for (auto & f : v) { uint64_t sz = 0, mt = 0; if (aw::file_stat(aw::join(r.root, f), sz, mt)) o += "f\t" + std::to_string(sz) + "\t" + std::to_string(mt) + "\t" + aw::acp_to_u8(f) + "\n"; }
    { int n = 0; std::string s; for (Bitu i = 0; i < DOS_FILES; i++) if (Files && Files[i] && Files[i]->IsOpen() && (Files[i]->flags & 3) != OPEN_READ && !(Files[i]->GetInformation() & 0x80)) { n++; if (s.size() < 300) s += (s.empty() ? "" : ", ") + std::string(Files[i]->GetName() ? Files[i]->GetName() : "?"); }
      if (n) gh_log("DOSPAIR note: %d file(s) open for writing at save time: %s", n, s.c_str()); }   /* 쓰던 중의 상태는 saves\\c 와 어긋날 수 있다 */
    if (plat::exists((sp + ".dos").c_str())) gh_copy_file(sp + ".dos", sp + ".dos.bak"); else plat::remove_file((sp + ".dos.bak").c_str());   /* 상태 .bak 과 짝 */
    const std::string p = sp + ".dos", t = p + ".tmp"; FILE * w = fopen(t.c_str(), "wb"); bool ok = w && fwrite(o.data(), 1, o.size(), w) == o.size(); if (w && fclose(w) != 0) ok = false;
    if (ok) ok = plat::replace_file(t, p); gh_log("DOSPAIR save %s files=%d %ums %s", p.c_str(), (int)v.size(), SDL_GetTicks() - t0, ok ? "OK" : "FAIL"); if (!ok) plat::remove_file(t.c_str()); return ok;
}
/* 0 = 그대로, 1 = 고친 때만 다름(연다), 2 = 거절(why = 까닭이 된 파일), 3 = 짝이 있는데 못 읽음: 거절 */
static int gh_dos_pair_check(const std::string & sp, std::string & why) {
    const std::string p = sp + ".dos"; FILE * f = fopen(p.c_str(), "rb"); if (!f) { if (!plat::absent(p)) { gh_log("DOSPAIR refuse: cannot read %s", p.c_str()); return 3; } gh_log("DOSPAIR none for %s", sp.c_str()); return 0; }
    std::string all; char b[8192]; size_t n; while ((n = fread(b, 1, sizeof b, f)) > 0) all.append(b, n); const bool bad = ferror(f) != 0; fclose(f); if (bad || all.compare(0, 7, "KHDOS1\n") != 0) { gh_log("DOSPAIR refuse: damaged %s", p.c_str()); return 3; }
    const GDosRun r = gh_dos_plan(gApp.prof_); const std::set<std::string> ov = gh_dos_overset(r.over); int res = 0, hid = 0; std::string hidn;
    size_t a = 7; while (a < all.size()) { size_t e = all.find('\n', a); if (e == std::string::npos) e = all.size(); std::vector<std::string> c; { size_t x = a; for (;;) { size_t y = all.find('\t', x); if (y == std::string::npos || y > e) { c.push_back(all.substr(x, e - x)); break; } c.push_back(all.substr(x, y - x)); x = y + 1; } } a = e + 1;
        if (c[0] == "exe" && c.size() == 3) { const std::string rel = aw::u8_to_acp(c[2]); if (gh_dos_overlaid(ov, rel)) continue; const std::string h = gApp.shacache.sha1(aw::join(r.root, rel)); if (h != c[1]) { why = c[2]; gh_log("DOSPAIR refuse: run file changed %s", why.c_str()); return 2; } }
        else if (c[0] == "f" && c.size() == 4) { const std::string rel = aw::u8_to_acp(c[3]); uint64_t sz = 0, mt = 0; const bool have = aw::file_stat(aw::join(r.root, rel), sz, mt); const bool diff = !have || std::to_string(sz) != c[1];
            if (gh_dos_overlaid(ov, rel)) { if (diff || std::to_string(mt) != c[2]) { hid++; if (hidn.size() < 200) hidn += (hidn.empty() ? "" : ", ") + c[3]; } continue; }
            if (diff) { why = c[3]; gh_log("DOSPAIR refuse: %s %s", have ? "size changed" : "missing", why.c_str()); return 2; }
            if (std::to_string(mt) != c[2]) { res = 1; if (why.empty()) why = c[3]; } } }
    if (hid) gh_log("DOSPAIR %d changed file(s) hidden by the game's own copies: %s", hid, hidn.c_str());
    if (res == 1) gh_log("DOSPAIR time stamps differ (first %s), opened", why.c_str()); return res;
}
/* 켤 때: 원본에도 있고 saves 쪽에도 있는 파일을 적어 둔다(새 패치가 가려지는 때를 찾기 쉽게) */
static void gh_dos_note_hidden(const GDosRun & r) {
    const std::set<std::string> ov = gh_dos_overset(r.over); int n = 0; std::string s; for (auto & x : ov) { uint64_t a = 0, b = 0; if (aw::file_stat(aw::join(r.root, x), a, b)) { n++; if (s.size() < 400) s += (s.empty() ? "" : ", ") + x; } }
    gh_log("DOSGAME changed files kept in saves: %d, of them %d hide an original: %s", (int)ov.size(), n, s.c_str());
}
