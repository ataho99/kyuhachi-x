/* app/boot.h -- S9a: image attach, disk reset, direct DOS kernel boot. Moved unchanged from gensei_host.cpp lines 1193-1399 (as of t54s). Included in place; single translation unit. */
/* ------------------------------------------------------------------ images + direct boot */
static bool g_open_ro_ = false;   /* K-409: the work copy could not be opened for writing */
static FILE * gh_open_rw(const std::string & path, uint64_t * size, bool rw = true) {
    FILE * f = rw ? fopen(path.c_str(), "rb+") : NULL; g_open_ro_ = false;
    if (!f) { f = fopen(path.c_str(), "rb"); if (f && rw) { g_open_ro_ = true; gh_log("image can only be read, in-game saves will not stay: %s", path.c_str()); } }
    if (!f) return NULL;
    fseeko64(f, 0, SEEK_END); *size = (uint64_t)ftello64(f); fseeko64(f, 0, SEEK_SET);
    return f;
}
/* t43h (#333): 원본 이미지는 절대 바뀌지 않는다 — 첫 실행 때 작품 저장폴더(저장폴더\<id>\disk\)에 작업 사본을 만들고 읽기·쓰기는 사본에만. 이후 실행은 사본 사용. 사본을 못 만들면 원본을 읽기 전용으로 연다. */
static bool gh_copy_file(const std::string & from, const std::string & to, bool over) {   /* over=false: 그 이름이 정말 없을 때만 놓는다 */
    FILE * a = fopen(from.c_str(), "rb"); if (!a) return false; FILE * b = fopen((to + ".tmp").c_str(), "wb"); if (!b) { fclose(a); return false; }
    std::vector<char> buf(1 << 20); bool ok = true; for (;;) { size_t n = fread(&buf[0], 1, buf.size(), a); if (!n) break; if (fwrite(&buf[0], 1, n, b) != n) { ok = false; break; } }
    if (ferror(a)) ok = false;   /* K-411: a read error is not the end of the file: a cut copy must not get the name of the whole one */
    fclose(a); if (fclose(b) != 0) ok = false; if (!ok) { plat::remove_file((to + ".tmp").c_str()); return false; }
    if (!over && !plat::absent(to)) { plat::remove_file((to + ".tmp").c_str()); return false; }
    return over ? plat::replace_file(to + ".tmp", to) : plat::move_file(to + ".tmp", to);
}
#if !defined(_WIN32)
#include <sys/statvfs.h>
#endif
#include <time.h>
static bool gh_free_bytes(const std::string & dir, uint64_t * out) {   /* 1b-2: free space of the volume holding dir */
#if defined(_WIN32)
    ULARGE_INTEGER fa, tb, tf; if (!GetDiskFreeSpaceExA(dir.c_str(), &fa, &tb, &tf)) return false; *out = (uint64_t)fa.QuadPart; return true;
#else
    std::string d = dir; for (size_t i = 0; i < d.size(); i++) if (d[i] == '\\') d[i] = '/';
    struct statvfs sv; if (statvfs(d.c_str(), &sv) != 0) return false; *out = (uint64_t)sv.f_bavail * (uint64_t)sv.f_frsize; return true;
#endif
}
static std::string gh_disk_dir(void) { return gApp.savedir + "\\" + std::string(gApp.prof_.id ? gApp.prof_.id : "x") + "\\disk"; }
/* 사본을 새로 만들었으면 앞에 적힌 CRC 는 버린다(옛 앱의 「디스크 처음으로」 는 이 파일을 모른다) */
static void gh_origin_forget(const std::string & base) {
    const std::string cf = gh_disk_dir() + "\\origin.crc"; std::string o; FILE * fp = fopen(cf.c_str(), "rb"); if (!fp) return; std::vector<char> b(4096); while (fgets(b.data(), (int)b.size(), fp)) { const std::string l = b.data(); if (l.compare(0, base.size() + 1, base + "\t") != 0) o += l; } fclose(fp); aw::write_all(cf, o);
}
static void gh_note_origin(void) { gApp.note = phr_("origin_changed"); gApp.note_until = SDL_GetTicks() + 20000u; }
/* K-409: 원본이 바뀐 것을 크기만으로 보면 같은 크기의 새 한글패치를 놓친다. 사본이 나온 원본의 CRC 를 disk\\origin.crc 에 적어 두고 켤 때 견준다(상태 머리 때문에 어차피 읽는 값이라 더 읽지 않는다).
 * 적힌 것이 없으면(옛 판에서 만든 사본) origin.ini 의 sha1 로 한 번 견주고 적는다. 바뀌었으면 알리기만 하고 사본은 안 건드린다. */
static void gh_origin_check(const std::string & name, const std::string & orig, uint32_t crc) {
    std::string base = name; { const size_t p = base.find_last_of("\\/"); if (p != std::string::npos) base = base.substr(p + 1); } const std::string dd = gh_disk_dir(), cf = dd + "\\origin.crc";
    auto last = [&](const std::string & f, int col) { std::string r; if (FILE * fp = fopen(f.c_str(), "rb")) { std::vector<char> b(4096); while (fgets(b.data(), (int)b.size(), fp)) { std::vector<std::string> c; std::string l = b.data(); while (!l.empty() && (l.back() == '\n' || l.back() == '\r')) l.pop_back(); for (size_t a = 0;;) { const size_t e = l.find('\t', a); c.push_back(l.substr(a, e == std::string::npos ? e : e - a)); if (e == std::string::npos) break; a = e + 1; } if ((int)c.size() > col && c[0] == base) r = c[col]; } fclose(fp); } return r; };
    char h[16]; snprintf(h, sizeof h, "%08x", crc); const std::string was = last(cf, 1); bool changed = false;
    if (was != h) {   /* 다르면 origin.ini 의 sha1 로 한 번 더 본다: 옛 앱에서 「디스크 처음으로」 를 누르고 새로 베낀 사본이면 이쪽이 맞다 */
        const std::string s = last(dd + "\\origin.ini", 3); changed = s.empty() ? !was.empty() : gApp.shacache.sha1(orig) != s;
        if (!changed) if (FILE * o = fopen(cf.c_str(), "ab")) { fprintf(o, "%s\t%s\n", base.c_str(), h); fclose(o); } }
    if (changed) { gh_log("origin content differs from the one the work copy came from (kept copy): %s crc=%s was=%s", orig.c_str(), h, was.c_str()); gh_note_origin(); }
}
static std::string gh_workpath(const std::string & name) {
    std::string orig = gApp.imgdir + "\\" + name, dd = gh_disk_dir(); std::string base = name; { size_t p = base.find_last_of("\\/"); if (p != std::string::npos) base = base.substr(p + 1); }
    std::string wp = dd + "\\" + base;
    plat::FileInfo ao, aw; bool hasorig = plat::stat_file(orig, ao), hascopy = plat::stat_file(wp, aw);
    if (hascopy) {   /* t601 (#544·#557): 사본 우선 - 원본이 없어도·바뀌어도 사본 그대로 구동하고 자동 재복사(= 게임 안 세이브 덮어쓰기)는 하지 않는다. 바뀜은 안내만 */
        if (hasorig && (aw.size_hi != ao.size_hi || aw.size_lo != ao.size_lo)) { gh_log("origin size differs from work copy (kept copy): %s", orig.c_str()); gh_note_origin(); }
        if (!hasorig && plat::absent(orig)) {   /* K-409: 넣어 둔 파일이 없어도 하던 저장이니 사본으로 켠다. 말은 해 준다: 새 파일을 다른 이름으로 넣은 분은 옛것이 켜진 줄 모른다 */
            std::string o_; plat::find_a(orig.substr(0, orig.find_last_of("\\/")) + "\\*", [&](const plat::DirEnt & fd) { std::string n = fd.name, e = n.size() > 4 ? n.substr(n.size() - 4) : std::string(); for (auto & ch : e) ch = (char)tolower((unsigned char)ch);
                if (!fd.is_dir && std::string(".hdi.hdm.d88.fdi.nhd.hdn.fdd.nfd.thd.vhd").find(e.empty() ? "?" : e) != std::string::npos) { bool in_ = false; for (int i = 0; i < 4; i++) if (aw::base_of(gApp.disk_nm[i]) == n) in_ = true; if (!in_ && o_.size() < 60) o_ += (o_.empty() ? "" : ", ") + aw::acp_to_u8(n); } return true; });
            gh_log("origin file is gone, running from the kept copy: %s other=%s", orig.c_str(), o_.c_str());
            gApp.note = std::string(phr_("origin_gone")) + " (" + aw::acp_to_u8(base) + ")" + (o_.empty() ? std::string() : "\n" + std::string(phr_("origin_other")) + " " + o_); gApp.note_until = SDL_GetTicks() + 12000u; }
        return wp;
    }
    if (!plat::absent(wp)) { gh_log("work copy is there but cannot be looked at, not made again: %s", wp.c_str()); return wp; }   /* K-409: 권한이나 카드 탓에 못 보는 것을 「없음」 으로 보고 새로 만들면 게임 안 저장을 덮는다. 여는 쪽이 못 연다고 알리고 멈춘다 */
    if (!hasorig) return orig;   /* 사본도 원본도 없음 → 여는 쪽이 「원본 이미지가 없습니다」 안내 */
    plat::mkdir(gApp.savedir.c_str()); plat::mkdir((gApp.savedir + "\\" + std::string(gApp.prof_.id ? gApp.prof_.id : "x")).c_str()); plat::mkdir(dd.c_str());
    { uint64_t fb = 0, need = (((uint64_t)ao.size_hi << 32) | ao.size_lo) + (1ull << 20);   /* 1b-2: space check before copying */
      if (gh_free_bytes(dd, &fb) && fb < need) { gh_log("work copy skipped: free=%llu need=%llu -> original read-only: %s", (unsigned long long)fb, (unsigned long long)need, orig.c_str()); gApp.note = phr_("저장 공간이 부족해 작업 사본을 만들 수 없습니다 (원본을 읽기 전용으로 엽니다)"); gApp.note_until = SDL_GetTicks() + 20000u; return orig; } }
    {   /* K-385: 갈라진 새 줄 — 묶인 옛 id의 saves\<옛 id>\disk 에 같은 파일이 있으면 원본 대신 그것을 베낀다 (옛것은 그대로) */
        auto sf_ = gApp.prof_.kv.find("split_from");
        if (sf_ != gApp.prof_.kv.end() && !sf_->second.empty()) {
            const std::string alt = gApp.savedir + "\\" + sf_->second + "\\disk\\" + base;
            plat::FileInfo af;
            if (plat::stat_file(alt, af) && af.size_hi == ao.size_hi && af.size_lo == ao.size_lo && gh_copy_file(alt, wp, false)) { gh_log("work copy from split source: %s", alt.c_str());
                bool st_ = false; for (const char * q : { "auto", "quick", "slot01", "slot02", "slot03" }) if (plat::exists((gApp.savedir + "\\" + sf_->second + "\\" + q + ".g98s").c_str())) st_ = true;
                if (st_) { std::string ti_ = sf_->second; for (auto & g_ : gApp.ui_.games) if (g_.id == ti_) ti_ = g_.title; std::string m_ = phr_("split_states"); const size_t k_ = m_.find("{T}"); if (k_ != std::string::npos) m_.replace(k_, 3, ti_); gApp.note = m_; gApp.note_until = SDL_GetTicks() + 12000u; }   /* K-412: once, when the disk copy of the new row is made */
                return wp; }
        }
    }
    if (!gh_copy_file(orig, wp, false)) { gh_log("work copy failed -> opening original read-only: %s", orig.c_str()); gApp.note = phr_("ro_nosave"); gApp.note_until = SDL_GetTicks() + 20000u; return orig; }
    gh_log("work copy made: %s", wp.c_str()); gh_origin_forget(base);
    { FILE * oi = fopen((dd + "\\origin.ini").c_str(), "ab"); if (oi) { fprintf(oi, "%s\t%s\t%llu\t%s\t%lld\n", base.c_str(), orig.c_str(), (unsigned long long)(((uint64_t)ao.size_hi << 32) | ao.size_lo), prof::sha1_file(orig).c_str(), (long long)time(NULL)); fclose(oi); } }   /* t601: 이미지별 원본 경로·크기 기록 */
    return wp;
}
static int gh_reset_disks(const std::string & id) {   /* 「원본 디스크로 초기화」: 작품 저장폴더의 디스크 작업 사본을 지운다(다음 실행 때 원본에서 다시 만든다) */
    std::string dd = gApp.savedir + "\\" + id + "\\disk"; int n = 0; std::vector<std::string> names;
    plat::find_a(dd + "\\*", [&](const plat::DirEnt & fd) { if (fd.is_dir) return true; std::string nm = fd.name; if (nm == "origin.ini" || nm == "origin.crc" || (nm.size() > 4 && nm.compare(nm.size() - 4, 4, ".bak") == 0)) return true; { std::string low_ = nm; for (auto & c_: low_) c_ = (char)tolower((unsigned char)c_); if (low_ == "user.d88") return true; }   /* K-366: PC-88 유저 디스크(저장본)는 초기화로 지우지 않는다 */ names.push_back(nm); return true; });
    for (auto & nm : names) {   /* t601 (#544): 직전 사본 1개는 .bak 로 남긴다(이전 .bak 는 덮어씀). 옮기지 못하면 그냥 지운다 */
        std::string f = dd + "\\" + nm, b = f + ".bak"; plat::remove_file(b);
        if (plat::move_file(f, b) || plat::remove_file(f)) n++; }
    {   /* K-409: 도스 게임은 바뀐 파일이 saves\<id>\c 에 쌓인다. 지우지 않고 c_앞1, 2, … 로 이름만 바꾼다 */
        const std::string c = gApp.savedir + "\\" + id + "\\c";
        if (plat::exists(c.c_str())) for (int i = 1; i < 1000; i++) { const std::string b = c + "_old" + std::to_string(i); if (plat::exists(b.c_str())) continue; if (plat::move_file(c, b)) { n++; gh_log("reset dos files: %s -> %s", c.c_str(), b.c_str()); } break; } }
    plat::remove_file(dd + "\\origin.ini"); plat::remove_file(dd + "\\origin.crc"); gh_log("reset disks: %s copies=%d (previous kept as .bak)", id.c_str(), n); return n;
}
#include "ibm_disk.h"
static imageDisk * gh_ibm_disk[4] = { NULL, NULL, NULL, NULL };   /* IBM PC: our own reference, because the BIOS POST empties imageDiskList */
static bool gh_read_all(const std::string & p, std::vector<uint8_t> & out);
static bool gh_surely_absent(const std::string & p) { if (plat::exists(p.c_str())) return false; errno = 0; FILE * f = fopen(p.c_str(), "rb"); if (f) { fclose(f); return false; } return errno == ENOENT; }   /* "cannot open" is not "not there" */
static bool gh_ibm_attach_hd(int idx, const char * name) {   /* IBM PC hard disk = read-only image + change file saves\\<id>\\disk\\<name>.khd */
    if (gh_w98_on() && !gh_w98_here()) { gh_log("ERROR: w98 is not ready on this device"); gh_human(gh_w98_t("윈도98 게임은 이 기기에서 아직 준비 중입니다.", "Windows 98 games are not ready on this device yet.", "Windows 98 のゲームは、この機器ではまだ準備中です。")); return false; }
    const std::string orig = name[0] && name[1] == ':' ? std::string(name) : gApp.imgdir + "\\" + name; std::string bn = name; { size_t sl = bn.find_last_of("\\/"); if (sl != std::string::npos) bn = bn.substr(sl + 1); }
    uint64_t sz = 0; FILE * b = gh_open_rw(orig, &sz, false); if (!b || sz < 1024 * 1024) { if (b) fclose(b); gh_log("ERROR: cannot open image %s", orig.c_str()); gh_human(std::string(phr_("게임 디스크 이미지 파일을 열 수 없습니다.\n파일: ")) + aw::acp_to_u8(orig)); return false; }
    const unsigned th_ = SDL_GetTicks(); const std::string sha = gApp.shacache.sha1(orig); gh_log("image sha1 %s (%u ms) %s", sha.c_str(), SDL_GetTicks() - th_, orig.c_str()); if (sha.size() != 40) { fclose(b); return false; }   /* whole image; kept by path, size and time, so a moved image is read once more */
    const std::string sid = gApp.prof_.id ? gApp.prof_.id : "x", d1 = gApp.savedir + "\\" + sid, dd = d1 + "\\disk", dp = dd + "\\" + bn + ".khd"; plat::mkdir(gApp.savedir.c_str()); plat::mkdir(d1.c_str()); plat::mkdir(dd.c_str());
    const bool made = gh_surely_absent(dp); bool copied = false;
    auto stop_ = [&](const char * what, const std::string & txt, const std::string & path) { gh_log("ERROR: %s: %s", what, path.c_str()); gh_human(txt + aw::acp_to_u8(path)); fclose(b); return false; };
    static const char * const BUSY[3] = { "이 게임의 저장 파일을 지금 열 수 없어 켜지 않았습니다. 저장은 그대로 있습니다.\n다른 프로그램(백신, 동기화, 복사)이 쓰는 중일 수 있습니다. 잠시 뒤 다시 켜 주세요.\n파일: ",
        "This game's save file cannot be opened right now, so the game was not started. Your save is untouched.\nAnother program (antivirus, sync, copying) may be using it. Please try again in a moment.\nFile: ",
        "このゲームのセーブファイルを今は開けないため、起動しませんでした。セーブはそのまま残っています。\n他のプログラム(ウイルス対策・同期・コピー)が使用中かもしれません。しばらくしてからもう一度起動してください。\nファイル: " };
    static const char * const FIRST[3] = { "윈도98 준비 파일을 읽지 못해 켜지 않았습니다. 잠시 뒤 다시 켜 주세요.\n계속 이러면 아래 파일을 다른 곳으로 옮기고 켜세요. 준비를 처음부터 다시 합니다(다른 게임의 저장은 그대로입니다).\n파일: ",
        "The Windows 98 preparation file could not be read, so the game was not started. Please try again in a moment.\nIf this keeps happening, move the file below elsewhere; the preparation is then done again (saves of other games are not affected).\nFile: ",
        "Windows 98 の準備ファイルを読めないため、起動しませんでした。しばらくしてからもう一度起動してください。\n続く場合は下のファイルを別の場所へ移してください。準備を最初からやり直します(他のゲームのセーブには影響しません)。\nファイル: " };
    auto tr = [](const char * const * t) { return std::string(gh_w98_t(t[0], t[1], t[2])); };
    if (made && idx == 2 && gh_w98_on()) {
        const std::string fp = gh_w98_first(sha);
        if (!gh_surely_absent(fp)) { copied = gh_copy_file(fp, dp); gh_log("w98: first-start file copied for this game: %s", copied ? "ok" : "FAIL"); if (!copied) return stop_("first-start file unreadable", tr(FIRST), fp); }
        else { gh_w98_prep = 1; gh_w98_t0 = 0; gh_w98_hide = !getenv("KH_W98_SHOW"); gh_log("w98: first start on this machine"); } }
    if (made && !copied && !KhDeltaDisk::make_file(dp, sz, sha)) return stop_("cannot make change file", tr(BUSY), dp);
    FILE * f = NULL; for (int t_ = 0; t_ < 5 && !f; t_++) { f = fopen(dp.c_str(), "rb+"); if (!f) SDL_Delay(200); }   /* never "wb+" here: that would empty a save another program holds for a moment */
    if (!f) return stop_("change file is there but cannot be opened", tr(BUSY), dp);
    KhDeltaDisk * k = new KhDeltaDisk(b, f, bn.c_str(), sz, sha); k->Addref();
    if (!k->open() && (k->why == 1 || copied)) {   /* not readable as ours: leave it alone (a copy made just now is only a copy) */
        k->diskimg = NULL; k->base = NULL; fclose(f); k->Release(); if (copied) plat::remove_file(dp.c_str()); return copied ? stop_("first-start file damaged", tr(FIRST), gh_w98_first(sha)) : stop_("change file unreadable", tr(BUSY), dp); }
    if (k->why == 2) { gh_log("ERROR: change file %s belongs to another image", dp.c_str()); k->diskimg = NULL; fclose(f); k->Release(); gh_human(std::string(gh_w98_t("이 게임은 다른 디스크 이미지로 하던 것이라 열지 않았습니다. 하던 내용은 그대로 있습니다.\n이어서 하려면: 앞에 쓰던 이미지를 제자리에 다시 두세요.\n새 이미지로 처음부터 하려면: 게임 메뉴의 「원본 디스크로 초기화」를 누르세요.\n이미지: ",
        "This game was played with a different disk image, so it was not opened. Your progress is still there.\nTo continue: put the image you used before back in its place.\nTo start over with the new image: choose the disk reset in the game menu.\nImage: ",
        "このゲームは別のディスクイメージで遊んでいたため、開きませんでした。進行状況はそのまま残っています。\n続ける場合:前に使っていたイメージを元の場所に戻してください。\n新しいイメージで最初から遊ぶ場合:ゲームメニューからディスクを初期化してください。\nイメージ: ")) + aw::acp_to_u8(orig)); return false; }
    imageDisk * img = k; uint8_t mb[512]; const bool part = img->Read_AbsoluteSector(0, mb) == Int13Status::NoError && mb[510] == 0x55 && mb[511] == 0xAA && (mb[0x1C2] || mb[0x1D2]);
    img->cylinders = 0; if (part) img->Set_GeometryForHardDisk();
    if (img->cylinders == 0) { uint32_t hh = 16; const uint64_t n = sz / 512u; while (hh < 255 && n / (63ull * hh) > 1023) hh = hh >= 128 ? 255 : hh * 2; const uint64_t c = n / (63ull * hh); img->Set_Geometry(hh, (uint32_t)(c > 1023 ? 1023 : c), 63, 512); }
    img->image_length = sz;
    gh_log("image[%d] %s: size=%llu CHS=%u/%u/%u read-only base + %s (%s, %u blocks)", idx, orig.c_str(), (unsigned long long)sz, img->cylinders, img->heads, img->sectors, dp.c_str(), made ? "new" : "kept", k->used);
    if (idx == 2 && gh_w98_on()) { gh_w98_put(img); k->sync(); }
    Pc98StateDisk d; d.name = bn; d.size = sz; d.crc32 = (uint32_t)strtoul(sha.substr(0, 8).c_str(), NULL, 16); gApp.disk_ix[idx] = (int)gApp.disks.size(); gApp.disks.push_back(d);
    imageDiskList[idx] = img; img->Addref(); imageDiskChange[idx] = true; gh_ibm_disk[idx] = img; gh_ibm_delta[idx] = k;
    gApp.disk_fh[idx] = f; gApp.disk_wp[idx] = dp; gApp.disk_nm[idx] = bn;
    return true;
}
static bool gh_attach(int idx, const char * name, bool replace = false) {
    if (!IS_PC98_ARCH && idx >= 2 && idx < 4 && !replace) return gh_ibm_attach_hd(idx, name);
    std::string orig_path = gApp.imgdir + "\\" + name, path = gh_workpath(name); bool iscopy = path != orig_path;   /* t43h: 쓰기는 작업 사본에만 */
    uint64_t sz = 0;
    FILE * f = gh_open_rw(path, &sz, iscopy);
    if (f && (g_open_ro_ || !iscopy) && (!gApp.note_until || gApp.note.empty() || gApp.note == phr_("바뀐 파일을 반영했습니다"))) { gApp.note = phr_("disk_ro"); gApp.note_until = SDL_GetTicks() + 15000u; }   /* K-409 */
    if (f && sz == 0) { fclose(f); f = NULL; gh_log("image is empty (0 bytes): %s", path.c_str()); if (iscopy) plat::remove_file(path); }   /* K-332c: 빈 파일은 못 여는 것으로 본다(그대로 부팅하면 검은 화면에 섬). 빈 작업 사본은 치워 다음에 원본에서 다시 만들게 */
    if (!f) { gh_log("ERROR: cannot open image %s", path.c_str());
        if (!replace) gh_human(std::string(phr_("게임 디스크 이미지 파일을 열 수 없습니다.\n파일: ")) + aw::acp_to_u8(std::string(name)) + phr_("\n찾은 곳: ") + aw::acp_to_u8(gApp.imgdir) + phr_("\n파일이 없거나 옮겨졌을 수 있습니다.\n작품 추가 > 게임 폴더 지정에서 게임이 든 폴더를 다시 골라 주세요."));
        else { gh_human(std::string(phr_("교체할 디스크 파일을 열 수 없습니다: ")) + aw::acp_to_u8(std::string(name)) + phr_("\n(찾은 곳: ") + aw::acp_to_u8(gApp.imgdir) + ")"); gh_msgbox(gApp.errmsg.c_str()); }
        return false; }
    imageDisk * img; { prof::ImgInfo pi = prof::probe(path); uint32_t szk = (uint32_t)(sz / 1024ull);   /* r017: 클래스는 확장자가 아니라 파일 머리로 고른다 */
        if (pi.fmt == prof::F_D88) { img = new imageDiskD88(f, name, szk, false); gh_log("image[%d] class=D88 (header)", idx); }
        else if (pi.fmt == prof::F_NFD0 || pi.fmt == prof::F_NFD1) { img = new imageDiskNFD(f, name, szk, false, pi.fmt == prof::F_NFD1 ? 1u : 0u); gh_log("image[%d] class=NFD r%d (header)", idx, pi.fmt == prof::F_NFD1 ? 1 : 0); }
        else img = new imageDisk(f, name, sz, sz > 2880ull * 1024ull); }
    if (!IS_PC98_ARCH && idx >= 2) {   /* IBM PC raw hard disk image: shape from its partition, or from its size when still blank */
        uint8_t mb_[512]; bool part_ = img->Read_AbsoluteSector(0, mb_) == Int13Status::NoError && mb_[510] == 0x55 && mb_[511] == 0xAA && (mb_[0x1C2] || mb_[0x1D2]);
        if (part_) img->Set_GeometryForHardDisk();
        if (!part_ || img->cylinders == 0 || img->heads == 0 || img->sectors == 0) { uint32_t hd_ = 16; const uint64_t n_ = sz / 512u; while (hd_ < 255 && n_ / (63ull * hd_) > 1023) hd_ = hd_ >= 128 ? 255 : hd_ * 2; uint64_t cy_ = n_ / (63ull * hd_); img->Set_Geometry(hd_, (uint32_t)(cy_ > 1023 ? 1023 : cy_), 63, 512); } }
    uint32_t h, c, s, ss; img->Get_Geometry(&h, &c, &s, &ss);
    gh_log("image[%d] %s: size=%llu CHS=%u/%u/%u ss=%u", idx, name, (unsigned long long)sz, c, h, s, ss);
    { /* 스테이트 헤더용 디스크 정보: 부팅 직전(수정 전) 내용 CRC32 */
        Pc98StateDisk d; d.name = name; d.size = sz; d.crc32 = 0xFFFFFFFFu;
        static uint32_t tab[256]; static bool ti = false;
        if (!ti) { for (uint32_t i = 0; i < 256; i++) { uint32_t cc = i; for (int k = 0; k < 8; k++) cc = (cc & 1u) ? (0xEDB88320u ^ (cc >> 1)) : (cc >> 1); tab[i] = cc; } ti = true; }
        std::vector<uint8_t> buf(1 << 20);
        FILE * fc = iscopy ? fopen(orig_path.c_str(), "rb") : f; if (!fc) fc = f;   /* 스테이트 헤더 CRC 는 원본 기준(사본이 바뀌어도 같은 값) */
        fseeko64(fc, 0, SEEK_SET);
        for (;;) { size_t n = fread(&buf[0], 1, buf.size(), fc); if (!n) break; for (size_t i = 0; i < n; i++) d.crc32 = tab[(d.crc32 ^ buf[i]) & 0xFFu] ^ (d.crc32 >> 8); }
        d.crc32 ^= 0xFFFFFFFFu; const bool from_orig_ = fc != f; if (fc != f) fclose(fc); if (iscopy && from_orig_) gh_origin_check(name, orig_path, d.crc32); fseeko64(f, 0, SEEK_SET);
        if (replace && idx >= 0 && idx < 4 && gApp.disk_ix[idx] >= 0 && gApp.disk_ix[idx] < (int)gApp.disks.size()) gApp.disks[gApp.disk_ix[idx]] = d; else { if (idx >= 0 && idx < 4) gApp.disk_ix[idx] = (int)gApp.disks.size(); gApp.disks.push_back(d); }
        gh_log("image[%d] crc32=%08x", idx, d.crc32);
    }
    imageDiskList[idx] = img; imageDiskChange[idx] = true; img->Addref();
    if (!IS_PC98_ARCH && idx >= 0 && idx < 4) { if (gh_ibm_disk[idx]) gh_ibm_disk[idx]->Release(); gh_ibm_disk[idx] = img; img->Addref(); }
    if (idx >= 0 && idx < 4) { gApp.disk_fh[idx] = f; gApp.disk_wp[idx] = iscopy ? path : std::string(); gApp.disk_nm[idx] = name; gh_log("attach[%d] fh=%p wp=%s", idx, (void *)f, gApp.disk_wp[idx].c_str()); }   /* 1b */
    if (idx <= 1) FDC_AssignINT13Disk((unsigned char)idx);
    if (idx <= 1 && replace) dsn::media(idx);   /* 641: swap = eject + insert sound */
    else {
        signed char ide_index = -1; bool slave = false;
        IDE_Auto(ide_index, slave);
        IDE_Hard_Disk_Attach(ide_index, slave, (unsigned char)idx);
        updateDPT();
    }
    return true;
}

static void gh_bda_dump(const char * tag) {
    if (!gApp.bda) return;
    char p[1024]; snprintf(p, sizeof(p), "%s\\bda_%s.bin", gApp.outdir.c_str(), tag);
    FILE * f = fopen(p, "wb"); if (!f) { gh_log("bda dump: cannot open %s", p); return; }
    for (unsigned a = 0; a < 0x600; a++) { unsigned char b = mem_readb((PhysPt)a); fwrite(&b, 1, 1, f); }
    fclose(f); gh_log("bda dump: %s (0x000-0x5FF)", p);
}

/* t36cd: 내장 DOS 부팅 — sdlmain.cpp 의 VM_Boot_DOSBox_Kernel() 중 "dos_kernel_disabled" 분기를 그대로 옮긴 것(마우스·메뉴 항목 제외) */
bool MEM_unmap_physmem(Bitu start,Bitu end);   /* K-188 */
static bool gh_boot_dos_kernel() {
    void DOS_Startup(Section *); void DRIVES_Startup(Section *); void DOS_InitClock(); void DOS_KeyboardLayout_Startup(Section *); void XMS_Startup(Section *); void EMS_Startup(Section *);
    void SHELL_MessagesInit(); void CONFIGSHELL_Init(); void CONFIGSHELL_Run(); void SHELL_Init(); void AUTOEXEC_Startup(Section *); void MSCDEX_Startup(Section *); void SHELL_Run();
    void update_pc98_function_row(unsigned char setting, bool force_redraw);
    gh_log("DOS boot: 내장 DOS 커널 시작 (cd=%s)", gApp.prof_.cd.c_str());
    { extern uint8_t MOUSE_IRQ; MOUSE_IRQ = (gApp.mirq12 || !IS_PC98_ARCH) ? 12 : 13; }
    Init_MemHandles();
    DispatchVMEvent(VM_EVENT_DOS_BOOT);
    dos_kernel_disabled = false;
    DOS_Startup(NULL);
    DRIVES_Startup(NULL);
    if (IS_PC98_ARCH) update_pc98_function_row(1, false);
    DispatchVMEvent(VM_EVENT_DOS_INIT_KERNEL_READY);
    DOS_InitClock();
    DOS_KeyboardLayout_Startup(NULL);
    if (!IS_PC98_ARCH) { void MOUSE_Startup(Section *); MOUSE_Startup(NULL); }   /* IBM PC: INT 33h + PS/2 */
    XMS_Startup(NULL);
    EMS_Startup(NULL);
    SHELL_MessagesInit();
    CONFIGSHELL_Init();
    CONFIGSHELL_Run();
    DispatchVMEvent(VM_EVENT_DOS_INIT_CONFIG_SYS_DONE);
    SHELL_Init();
    DispatchVMEvent(VM_EVENT_DOS_INIT_SHELL_READY);
    AUTOEXEC_Startup(NULL);
    MSCDEX_Startup(NULL);
    DispatchVMEvent(VM_EVENT_DOS_INIT_AUTOEXEC_BAT_DONE);
    DispatchVMEvent(VM_EVENT_DOS_INIT_AT_PROMPT);
    gApp.boot_tick = SDL_GetTicks(); if (!gApp.boot_tick) gApp.boot_tick = 1; gApp.pic0 = PIC_Ticks;
    if (!gApp.headless) { int cg_ = gApp.cur_game; std::string o_; if (cg_ >= 0 && cg_ < (int)gApp.ui_.games.size()) for (auto & kv_ : gApp.ui_.games[cg_].ov) o_ += kv_.first + "=" + kv_.second + " "; gh_log("APPLYDIAG id=%s has_t=%d ov[%s] g.scan=%d glow=%d curve=%d", (cg_ >= 0 && cg_ < (int)gApp.ui_.games.size()) ? gApp.ui_.games[cg_].id.c_str() : "-", (int)(cg_ >= 0 && cg_ < (int)ui::Ui::MAXG && gApp.ui_.has_t[cg_]), o_.c_str(), gApp.ui_.g.scan, gApp.ui_.g.glow, gApp.ui_.g.curve); } gh_apply_settings(gApp.ui_.effective(gApp.cur_game), true);
    gh_log("DOS boot: 프롬프트 도달 - 셸 실행");
    SHELL_Run();
    gh_log("DOS boot: 셸 종료");
    GH_QUITSET();
    return true;
}

/* BOOT (PC-98 branch) re-done without the DOS kernel; called from cb_bios_boot__func */
bool VM_Boot_DOSBox_Kernel() {
    if (gApp.dosmode) return gh_boot_dos_kernel();
    int drive = gApp.prof_.bootletter;
    int di = drive - 'A';
    gh_log("direct boot: drive %c", drive);
    gh_bda_dump(gApp.boot_n > 1 ? "pre2" : "pre");
    /* PC-98 bus mouse tick IRQ: core sets MOUSE_IRQ=13 in MOUSE_OnReset(), which this host never runs -> it stayed 12 (FM board) */
    { extern uint8_t MOUSE_IRQ; MOUSE_IRQ = gApp.mirq12 ? 12 : 13; }
    /* t32: INT 18h 감싸기는 BIOS 리셋(포트 F0h, 약 2초) 뒤에 한다 — t31 은 리셋이 콜백 영역을 다시 써서 감싼 것이 사라졌다 */
    /* official DOSBox-X boots from inside its DOS kernel; the XMS driver has already taken all extended memory (BDA 0401h = 0), so games see no extended RAM */
    if (gApp.ext0) mem_writeb(0x401, 0x00);   /* t28: no longer needed - root cause was MOUSE_IRQ (t27); kept only as --ext0 test option */
    if (!IS_PC98_ARCH) {   /* IBM PC: put the same disks back after POST, hard disks also on IDE */
        for (int i_ = 0; i_ < 4; i_++) if (gh_ibm_disk[i_]) {
            if (!imageDiskList[i_]) { imageDiskList[i_] = gh_ibm_disk[i_]; gh_ibm_disk[i_]->Addref(); }
            if (i_ < 2) FDC_AssignINT13Disk((unsigned char)i_);
            else { signed char ix_ = -1; bool sl_ = false; IDE_Auto(ix_, sl_); IDE_Hard_Disk_Attach(ix_, sl_, (unsigned char)i_); gh_log("boot: hard disk %d on IDE %d%c", i_, (int)ix_ + 1, sl_ ? 's' : 'm'); } }
        updateDPT(); }
    if (di < 0 || di >= MAX_DISK_IMAGES || !imageDiskList[di]) { gh_log("ERROR: no image on boot drive"); gApp.bootfail = std::string("!none:");   /* K-337 */ gh_human(phr_("부팅할 디스크가 연결되어 있지 않습니다.\n작품 폴더 game.ini 의 disk_a / boot 줄을 확인해 주세요.")); gh_msgbox(gApp.errmsg.c_str()); GH_QUITSET(); return true; }
    if (!IS_PC98_ARCH) {   /* IBM PC boot: one 512 byte sector at 0000:7C00, DL = BIOS drive */
        uint8_t bs_[512]; memset(bs_, 0, sizeof bs_); imageDisk * im_ = imageDiskList[di];
        if (im_->Read_Sector(0, 0, 1, bs_) != Int13Status::NoError || bs_[510] != 0x55 || bs_[511] != 0xAA) { gh_log("ERROR: IBM boot sector bad (%02x %02x)", bs_[510], bs_[511]); gApp.bootfail = std::string("!bad:") + (gApp.prof_.disk[di] ? gApp.prof_.disk[di] : ""); GH_QUITSET(); return true; }
        MEM_BlockWrite(0x7C00, bs_, 512); DispatchVMEvent(VM_EVENT_GUEST_OS_BOOT);
        SegSet16(cs, 0); SegSet16(ds, 0); SegSet16(es, 0); SegSet16(ss, 0x30); reg_eip = 0x7C00; reg_esp = 0x100;
        reg_eax = 0; reg_ebx = 0x7C00; reg_ecx = 1; reg_edx = di < 2 ? (unsigned)di : 0x80u + (unsigned)(di - 2); reg_esi = 0; reg_edi = 0; reg_ebp = 0;
        for (int k_ = 0; k_ < 4; k_++) imageDiskChange[k_] = false;   /* else the first INT 13h read says "disk changed" */
        bootguest = false; bootdrive = di; gApp.boot_tick = SDL_GetTicks(); if (!gApp.boot_tick) gApp.boot_tick = 1; gApp.pic0 = PIC_Ticks; gh_log("boot: IBM PC boot DL=%02x", (unsigned)reg_edx); return true;
    }
    bootSector bootarea;
    memset(&bootarea, 0, sizeof(bootarea));
    imageDisk * img = imageDiskList[di];
    unsigned int bootsize = img->getSectSize();
    bool has_read = false, sect128 = false;
    imageDiskChange[di] = false;
    if (drive < 'C') {
        if (img->Read_Sector(0, 0, 1, (uint8_t *)&bootarea, 128) == Int13Status::NoError && img->Read_Sector(0, 0, 2, (uint8_t *)&bootarea + 128, 128) == Int13Status::NoError &&
            img->Read_Sector(0, 0, 3, (uint8_t *)&bootarea + 256, 128) == Int13Status::NoError && img->Read_Sector(0, 0, 4, (uint8_t *)&bootarea + 384, 128) == Int13Status::NoError) {
            gh_log("boot: 128 byte/sector track0"); has_read = true; bootsize = 512; sect128 = true;
        }
        if (!has_read && img->Read_Sector(0, 0, 1, (uint8_t *)&bootarea, 256) == Int13Status::NoError && img->Read_Sector(0, 0, 2, (uint8_t *)&bootarea + 256, 256) == Int13Status::NoError &&
            img->Read_Sector(0, 0, 3, (uint8_t *)&bootarea + 512, 256) == Int13Status::NoError && img->Read_Sector(0, 0, 4, (uint8_t *)&bootarea + 768, 256) == Int13Status::NoError) {
            gh_log("boot: 256 byte/sector track0"); has_read = true; bootsize = 1024; sect128 = true;
        }
    }
    unsigned int max_seg = std::min((unsigned int)(MEM_ConventionalPages() * (4096u / 16u)), 0xC000u);
    unsigned int load_seg = std::min(max_seg, 0x2000u) - (bootsize / 16u);
    Bitu stack_seg = 0x0030;
    if ((stack_seg + 0x20) > max_seg) stack_seg = max_seg - 0x20;
    if (!has_read) {
        if (img->Read_Sector(0, 0, 1, (uint8_t *)&bootarea) != Int13Status::NoError) { gh_log("ERROR: boot sector read failed"); gApp.bootfail = std::string("!bad:") + ((di >= 0 && di < 4 && gApp.prof_.disk[di]) ? gApp.prof_.disk[di] : "");   /* K-337 */ gh_human(phr_("첫 디스크의 부트 섹터를 읽지 못했습니다.\n이미지 파일이 손상됐거나 지원하지 않는 형식일 수 있습니다.")); gh_msgbox(gApp.errmsg.c_str()); GH_QUITSET(); return true; }
    }
    if (bootarea.rawdata[0] == 0 && bootarea.rawdata[1] == 0) { gh_log("ERROR: boot sector empty"); { uint32_t kh_h = 0, kh_c = 0, kh_s = 0, kh_ss = 0; img->Get_Geometry(&kh_h, &kh_c, &kh_s, &kh_ss); gApp.bootfail = std::string((kh_c == 0 || kh_h == 0 || kh_s == 0) ? "!bad:" : "!empty:") + ((di >= 0 && di < 4 && gApp.prof_.disk[di]) ? gApp.prof_.disk[di] : ""); gh_log("K337 boot sector empty: CHS=%u/%u/%u -> %s", kh_c, kh_h, kh_s, gApp.bootfail.c_str()); }   /* K-337: 기하를 못 읽은 이미지(머리 깨짐·잘림)와 진짜 데이터 디스크를 가름 */ gh_human(phr_("첫 디스크의 부트 영역이 비어 있습니다.\n부팅 디스크가 아닌 이미지(데이터 디스크)를 첫 칸에 넣었을 수 있습니다.")); gh_msgbox(gApp.errmsg.c_str()); GH_QUITSET(); return true; }

    if (drive == 'A' || drive == 'B') FDC_AssignINT13Disk((unsigned char)(drive - 'A'));
    GetDMAChannel(2)->tcount = true;
    GetDMAChannel(3)->tcount = true;

    MEM_BlockWrite((PhysPt)(load_seg << 4u), bootarea.rawdata, bootsize);
    gh_log("boot: loaded %u bytes at %04x:0000 (stack_seg=%04x)", bootsize, load_seg, (unsigned)stack_seg);
    DispatchVMEvent(VM_EVENT_GUEST_OS_BOOT);
    /* K-188 (#12): 게스트 OS 부팅 때 D0000-DFFFF 가 ROM 으로 남으면(RemoveEMSPageFrame) NEC EMM386 /UMB 가 UMB 를 0KB 로 잡는다.
     * 실기처럼 빈 영역으로 둔다. 시험용 끄기: 환경변수 KH_UMB=0 */
    {
        const char * ue = getenv("KH_UMB");
        const bool on = !(ue && !strcmp(ue, "0"));
        const bool ok = on && MEM_unmap_physmem(0xD0000, 0xDFFFF);
        gh_log("UMB window D0000-DFFFF %s", ok ? "open" : "kept");
    }

    SegSet16(cs, (uint16_t)load_seg);
    SegSet16(ds, 0x0000);
    SegSet16(es, (uint16_t)load_seg);
    reg_ip = 0; reg_ebx = 0x200; reg_esp = 0xD8;
    SegSet16(ss, (uint16_t)stack_seg);
    reg_esi = (uint32_t)load_seg; reg_ecx = 0x200; reg_ebp = 0; reg_eax = 0x30; reg_edx = 0x1;
    reg_edi = gApp.di0 ? 0x0000u : 0xFFFEu;   /* official log: first IPL INT 1Bh shows DI=FFFE */

    if (gApp.boot400) { reg_eax = 0x4200; reg_ecx = 0xC000; CALLBACK_RunRealInt(0x18); }   /* 640x400 (old r020 behaviour, --boot400) */
    else { reg_eax = 0x4200; reg_ecx = 0x8000; CALLBACK_RunRealInt(0x18); }   /* 640x200 = official DOSBox-X default (pc98_640x200) */
    reg_eax = 0x4100; CALLBACK_RunRealInt(0x18);                    /* hide graphics */
    CPU_Push16((uint16_t)(BIOS_bootfail_code_offset >> 4));
    CPU_Push16(BIOS_bootfail_code_offset & 0xF);
    for (unsigned int i = 0; i < 80 * 25 * 2; i += 2) { mem_writew((PhysPt)(0xA0000 + i), 0x0000); mem_writew((PhysPt)(0xA2000 + i), 0x00E1); }
    PC98_show_cursor(false);

    uint32_t heads, cyls, sects, ssize;
    img->Get_Geometry(&heads, &cyls, &sects, &ssize);
    uint8_t F2HD_MODE = 0; uint16_t disk_equip = 0, disk_equip_144 = 0; uint8_t scsi_equip = 0;
    for (int i = 0; i < 2; i++) if (imageDiskList[i]) { disk_equip |= (0x0111u << i); disk_equip_144 |= (1u << i); F2HD_MODE |= (0x11u << i); }
    for (int i = 0; i < 2; i++) if (imageDiskList[i + 2]) {
        scsi_equip |= (1u << i);
        uint16_t m = 0x460u + ((uint16_t)i * 4u);
        mem_writeb(m + 0u, sects); mem_writeb(m + 1u, heads);
        mem_writew(m + 2u, (cyls & 0xFFFu) + (ssize == 512u ? 0x1000u : 0u) + (ssize == 1024u ? 0x2000u : 0) + 0x8000u);
    }
    mem_writew(0x55C, disk_equip); mem_writew(0x5AE, disk_equip_144); mem_writeb(0x482, scsi_equip);
    mem_writeb(0x488, 0); mem_writeb(0x493, F2HD_MODE); mem_writeb(0x5CA, 0);
    if (drive >= 'C') mem_writeb(0x584, 0xA0 + (drive - 'C'));
    else if ((ssize == 1024 && heads == 2 && cyls == 77 && sects == 8) || sect128) mem_writeb(0x584, 0x90 + (drive - 65));
    else if (ssize == 512 && heads == 2 && cyls == 80 && sects == 18) mem_writeb(0x584, 0x30 + (drive - 65));
    else { gh_log("boot: unknown floppy type, guessing"); mem_writeb(0x584, (ssize < 1024 ? 0x30 : 0x90) + (drive - 65)); }

    bootguest = false;
    bootdrive = drive - 65;
    if (!(gApp.boot_n > 1 && gApp.inwin_testfail == "noboot")) {   /* t51a: 시험 주입 noboot = 두 번째 부팅의 「도달 신호」 를 일부러 내지 않는다 */
        gApp.boot_tick = SDL_GetTicks();
        if (!gApp.boot_tick) gApp.boot_tick = 1;
    }
    gApp.pic0 = PIC_Ticks;
    if (gApp.boot_n > 1) gh_log("INWIN 부팅 신호 n=%d (전환 뒤 %u ms)", gApp.boot_n, SDL_GetTicks() - gApp.inwin_t0);
    if (!gApp.headless) { int cg_ = gApp.cur_game; std::string o_; if (cg_ >= 0 && cg_ < (int)gApp.ui_.games.size()) for (auto & kv_ : gApp.ui_.games[cg_].ov) o_ += kv_.first + "=" + kv_.second + " "; gh_log("APPLYDIAG id=%s has_t=%d ov[%s] g.scan=%d glow=%d curve=%d", (cg_ >= 0 && cg_ < (int)gApp.ui_.games.size()) ? gApp.ui_.games[cg_].id.c_str() : "-", (int)(cg_ >= 0 && cg_ < (int)ui::Ui::MAXG && gApp.ui_.has_t[cg_]), o_.c_str(), gApp.ui_.g.scan, gApp.ui_.g.glow, gApp.ui_.g.curve); } gh_apply_settings(gApp.ui_.effective(gApp.cur_game), true);
    gh_log("boot: CS:IP=%04x:%04x SS:SP=%04x:%04x", SegValue(cs), (unsigned)reg_ip, SegValue(ss), (unsigned)reg_sp);
    gh_bda_dump(gApp.boot_n > 1 ? "post2" : "post");
    gh_log("boot: regs AX=%04X BX=%04X CX=%04X DX=%04X SI=%04X DI=%04X BP=%04X boot400=%d", (unsigned)reg_ax, (unsigned)reg_bx, (unsigned)reg_cx, (unsigned)reg_dx, (unsigned)reg_si, (unsigned)reg_di, (unsigned)reg_bp, (int)gApp.boot400);
    return true;
}

