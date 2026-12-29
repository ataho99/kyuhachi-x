/* app/ibm_disk.h -- IBM PC hard disks: the image itself is only read; every change goes to a small per-game file.
 * Delta file: 4096 byte header, block map (u32 per 4 KB block, 0 = not changed, n = n-th stored block), stored blocks. */
static unsigned gh_w98_io = 0;   /* counts disk reads and writes */
class KhDeltaDisk : public imageDisk {
public:
    enum : uint32_t { BLK = 4096, SPB = 8 };
    FILE * base; std::vector<uint32_t> map; uint32_t used = 0; uint64_t doff = 0, bsize; std::string sha; /* sha1 of the whole base image */ Uint32 last = 0; std::vector<uint8_t> tmp;
    KhDeltaDisk(FILE * b, FILE * d, const char * nm, uint64_t sz, const std::string & sha_) : imageDisk(d, nm, 1023, 16, 63, 512, true), base(b), bsize(sz), sha(sha_), tmp(BLK) {
        image_length = sz; LBA = sz / 512; diskSizeK = sz / 1024; }
    ~KhDeltaDisk() override { sync(); if (base) fclose(base); }
    static void p32(uint8_t * p, uint32_t v) { for (int i = 0; i < 4; i++) p[i] = (uint8_t)(v >> (8 * i)); }
    static uint32_t g32(const uint8_t * p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }
    void header() { uint8_t h[64]; memset(h, 0, sizeof h); memcpy(h, "KHDELTA2", 8); p32(h + 8, (uint32_t)bsize); p32(h + 12, (uint32_t)(bsize >> 32)); p32(h + 20, used); memcpy(h + 24, sha.data(), std::min<size_t>(40, sha.size())); fseeko64(diskimg, 0, SEEK_SET); fwrite(h, 1, 64, diskimg); }
    /* a new, empty change file: made whole under another name, then renamed. Only for a name that is certainly not there. */
    static bool make_file(const std::string & path, uint64_t sz, const std::string & sha) {
        const std::string t = path + ".new"; FILE * f = fopen(t.c_str(), "wb"); if (!f) return false; const uint32_t n = (uint32_t)((sz + BLK - 1) / BLK); std::vector<uint8_t> z((size_t)((BLK + (uint64_t)n * 4 + BLK - 1) / BLK * BLK), 0);
        memcpy(&z[0], "KHDELTA2", 8); p32(&z[8], (uint32_t)sz); p32(&z[12], (uint32_t)(sz >> 32)); memcpy(&z[24], sha.data(), std::min<size_t>(40, sha.size()));
        bool ok = fwrite(z.data(), 1, z.size(), f) == z.size(); if (fclose(f) != 0) ok = false; if (ok) ok = plat::move_file(t, path); if (!ok) plat::remove_file(t.c_str()); return ok; }
    int why = 0;   /* 1 = cannot be read as a change file, 2 = made for another image */
    bool open() {   /* also after a saved state has put an older delta file back */
        uint8_t h[64]; fflush(diskimg); fseeko64(diskimg, 0, SEEK_SET); why = 1; if (fread(h, 1, 64, diskimg) != 64 || memcmp(h, "KHDELTA2", 8)) return false;
        if (((uint64_t)g32(h + 12) << 32 | g32(h + 8)) != bsize || sha.size() != 40 || memcmp(h + 24, sha.data(), 40)) { why = 2; return false; }
        const uint32_t n = (uint32_t)((bsize + BLK - 1) / BLK); used = g32(h + 20); doff = (BLK + (uint64_t)n * 4 + BLK - 1) / BLK * BLK; std::vector<uint8_t> b((size_t)n * 4);
        fseeko64(diskimg, BLK, SEEK_SET); if (fread(b.data(), 1, b.size(), diskimg) != b.size()) return false;
        map.resize(n); uint32_t top = 0; for (uint32_t i = 0; i < n; i++) { map[i] = g32(&b[i * 4]); if (map[i] > top) top = map[i]; } if (top > used) used = top; why = 0; return true; }
    void sync() { if (diskimg) { header(); fflush(diskimg); } }
    Int13Status Read_AbsoluteSector(uint32_t s, void * data) override {
        if ((uint64_t)s * 512 + 512 > bsize) return Int13Status::SectorNotFound;
        gh_w98_io++; const uint32_t m = map[s / SPB]; FILE * f = m ? diskimg : base; const uint64_t o = m ? doff + (uint64_t)(m - 1) * BLK + (s % SPB) * 512u : (uint64_t)s * 512;
        fseeko64(f, (long long)o, SEEK_SET); return fread(data, 1, 512, f) == 512 ? Int13Status::NoError : Int13Status::ControllerFailure; }
    Int13Status Write_AbsoluteSector(uint32_t s, const void * data) override {
        if ((uint64_t)s * 512 + 512 > bsize) return Int13Status::SectorNotFound;
        gh_w98_io++; const uint32_t b = s / SPB; bool ok;
        if (map[b]) { fseeko64(diskimg, (long long)(doff + (uint64_t)(map[b] - 1) * BLK + (s % SPB) * 512u), SEEK_SET); ok = fwrite(data, 1, 512, diskimg) == 512; }
        else {
            memset(tmp.data(), 0, BLK); fseeko64(base, (long long)((uint64_t)b * BLK), SEEK_SET); size_t g = fread(tmp.data(), 1, BLK, base); (void)g; memcpy(&tmp[(s % SPB) * 512u], data, 512);
            fseeko64(diskimg, (long long)(doff + (uint64_t)used * BLK), SEEK_SET); ok = fwrite(tmp.data(), 1, BLK, diskimg) == BLK;
            if (ok) { map[b] = ++used; uint8_t q[4]; p32(q, map[b]); fseeko64(diskimg, (long long)(BLK + (uint64_t)b * 4), SEEK_SET); ok = fwrite(q, 1, 4, diskimg) == 4; } }
        const Uint32 now = SDL_GetTicks(); if (now - last > 500) { last = now; sync(); }
        return ok ? Int13Status::NoError : Int13Status::ControllerFailure; }
};
static KhDeltaDisk * gh_ibm_delta[4] = { NULL, NULL, NULL, NULL };   /* kept alive by gh_ibm_disk[] in boot.h */
static void gh_ibm_sync() { for (int i = 0; i < 4; i++) if (gh_ibm_delta[i]) gh_ibm_delta[i]->sync(); }
static void gh_ibm_reopen() { for (int i = 0; i < 4; i++) if (gh_ibm_delta[i]) { const bool ok = gh_ibm_delta[i]->open(); gh_log("IBM PC: disk %d change file read again: %s, %u blocks", i, ok ? "ok" : "FAIL", gh_ibm_delta[i]->used); } }

/* Put one small file into the root directory of the first FAT16 partition (host side, before the guest starts). */
static bool gh_fat16_put(imageDisk * d, const char * nm11, const std::vector<uint8_t> & in) {
    uint8_t s[512]; auto rd = [&](uint32_t l, uint8_t * p) { return d->Read_AbsoluteSector(l, p) == Int13Status::NoError; }; auto wr = [&](uint32_t l, const uint8_t * p) { return d->Write_AbsoluteSector(l, p) == Int13Status::NoError; };
    if (!rd(0, s) || s[510] != 0x55) return false; const uint32_t p0 = KhDeltaDisk::g32(s + 0x1C6); const uint8_t ty = s[0x1C2];
    if (ty != 4 && ty != 6 && ty != 14) return false; if (!rd(p0, s)) return false;
    const uint32_t spc = s[13], res = s[14] | s[15] << 8, nf = s[16], nroot = s[17] | s[18] << 8, spf = s[22] | s[23] << 8; uint32_t tot = s[19] | s[20] << 8; if (!tot) tot = KhDeltaDisk::g32(s + 32);
    if ((s[11] | s[12] << 8) != 512 || !spc || !spf || !nf || !nroot) return false;
    const uint32_t fat0 = p0 + res, root = fat0 + nf * spf, data = root + nroot / 16, ncl = (tot - res - nf * spf - nroot / 16) / spc;
    std::vector<uint8_t> fat(spf * 512), dir(nroot * 32); for (uint32_t i = 0; i < spf; i++) if (!rd(fat0 + i, &fat[i * 512])) return false; for (uint32_t i = 0; i < nroot / 16; i++) if (!rd(root + i, &dir[i * 512])) return false;
    const std::vector<uint8_t> fat_old = fat; auto G = [&](uint32_t c) { return (uint32_t)(fat[c * 2] | fat[c * 2 + 1] << 8); }; auto P = [&](uint32_t c, uint32_t v) { fat[c * 2] = (uint8_t)v; fat[c * 2 + 1] = (uint8_t)(v >> 8); };
    int e = -1, fr = -1; for (uint32_t i = 0; i < nroot; i++) { const uint8_t * q = &dir[i * 32]; if (q[0] == 0) { if (fr < 0) fr = (int)i; break; } if (q[0] == 0xE5) { if (fr < 0) fr = (int)i; continue; } if (q[11] != 0x0F && !(q[11] & 0x18) && !memcmp(q, nm11, 11)) { e = (int)i; break; } }
    if (e < 0) e = fr; else for (uint32_t c = dir[e * 32 + 26] | dir[e * 32 + 27] << 8; c >= 2 && c < 0xFFF0 && c < ncl + 2;) { const uint32_t n = G(c); P(c, 0); c = n; }
    if (e < 0) return false;
    const uint32_t need = (uint32_t)((in.size() + spc * 512 - 1) / (spc * 512)); std::vector<uint32_t> ch; for (uint32_t c = 2; c < ncl + 2 && ch.size() < need; c++) if (G(c) == 0) ch.push_back(c); if (ch.size() < need) return false;
    for (size_t k = 0; k < ch.size(); k++) { P(ch[k], k + 1 < ch.size() ? ch[k + 1] : 0xFFFF); for (uint32_t j = 0; j < spc; j++) { memset(s, 0, 512); const size_t o = (k * spc + j) * 512; if (o < in.size()) memcpy(s, &in[o], std::min<size_t>(512, in.size() - o)); if (!wr(data + (ch[k] - 2) * spc + j, s)) return false; } }
    uint8_t * q = &dir[e * 32]; memset(q, 0, 32); memcpy(q, nm11, 11); q[11] = 0x20; q[24] = 0x21; q[25] = 0x28; if (!ch.empty()) { q[26] = (uint8_t)ch[0]; q[27] = (uint8_t)(ch[0] >> 8); } KhDeltaDisk::p32(q + 28, (uint32_t)in.size());
    for (uint32_t i = 0; i < spf; i++) if (memcmp(&fat[i * 512], &fat_old[i * 512], 512)) for (uint32_t f = 0; f < nf; f++) if (!wr(fat0 + f * spf + i, &fat[i * 512])) return false;
    return wr(root + e / 16, &dir[e / 16 * 512]);
}
static bool gh_fat16_clean(imageDisk * d) {   /* Windows sets this bit in FAT entry 1 when it was shut down properly */
    uint8_t s[512]; if (d->Read_AbsoluteSector(0, s) != Int13Status::NoError) return false; const uint32_t p0 = KhDeltaDisk::g32(s + 0x1C6); if (d->Read_AbsoluteSector(p0, s) != Int13Status::NoError) return false;
    const uint32_t res = s[14] | s[15] << 8; if (d->Read_AbsoluteSector(p0 + res, s) != Int13Status::NoError) return false; gh_log("w98: FAT[1]=%02x%02x", s[3], s[2]); return (s[3] & 0x80) != 0; }
static const char * gh_w98_t(const char * ko, const char * en, const char * ja) { return gApp.ui_.lang == 1 ? en : gApp.ui_.lang == 2 ? ja : ko; }
/* First start on this machine: Windows meets our devices once (asks to restart), then it is restarted properly by itself; the change file of that moment
 * is kept as saves\\_w98\\<sha1 of the base>.khd and COPIED for every new game. The player sees one line of text, not the windows. */
static int gh_w98_prep = 0; static unsigned gh_w98_t0 = 0, gh_w98_key = 0, gh_w98_up = 0, gh_w98_no = 0; static bool gh_w98_seen = false, gh_w98_hide = false; static std::string gh_w98_pend;
static bool gh_w98_on() { return KH_OTHER_MACHINES /* K-421 */ && !IS_PC98_ARCH && gApp.prof_.kv.count("w98") && gApp.prof_.kv["w98"] == "1"; }
static std::string gh_w98_first(const std::string & sha) { return gApp.savedir + "\\_w98\\" + sha + ".khd"; }
/* Windows 98 start values, written new at every start: screen, DirectDraw/Direct3D, MIDI device, volumes. Our own text. */
static std::string gh_w98_reg(bool prep) {
    auto kv = [&](const char * k, const char * d) { return gApp.prof_.kv.count(k) && !gApp.prof_.kv[k].empty() ? gApp.prof_.kv[k] : std::string(d); };
    int w = 640, h = 480, b = 16; sscanf(kv("w98_screen", "640x480x16").c_str(), "%dx%dx%d", &w, &h, &b); char t[256]; std::string o = "REGEDIT4\r\n\r\n";
    snprintf(t, sizeof t, "[HKEY_LOCAL_MACHINE\\Config\\0001\\Display\\Settings]\r\n\"BitsPerPixel\"=\"%d\"\r\n\"Resolution\"=\"%d,%d\"\r\n\r\n", b, w, h); o += t;
    o += "[HKEY_LOCAL_MACHINE\\Software\\Microsoft\\DirectDraw]\r\n\"EmulationOnly\"=dword:0000000" + std::string(kv("w98_ddraw", "1") == "0" ? "1" : "0") + "\r\n\r\n";
    o += "[HKEY_LOCAL_MACHINE\\Software\\Microsoft\\Direct3D\\Drivers]\r\n\"SoftwareOnly\"=dword:0000000" + std::string(kv("w98_d3d", "1") == "0" ? "1" : "0") + "\r\n\r\n";
    o += std::string("[HKEY_CURRENT_USER\\SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Multimedia\\MIDIMap]\r\n\"CurrentInstrument\"=\"") + (kv("w98_midi", "fm") == "mpu" ? "Roland MPU-401" : "Creative Music Synth [220]") + "\"\r\n\"UseScheme\"=dword:00000000\r\n\r\n";
    o += "[HKEY_LOCAL_MACHINE\\System\\CurrentControlSet\\Services\\Class\\MEDIA\\0000\\Setting]\r\n"; int v[4] = { 255, 255, 255, 128 }; sscanf(kv("w98_vol", "255,255,255,128").c_str(), "%d,%d,%d,%d", &v[0], &v[1], &v[2], &v[3]);
    static const char * const N[4] = { "MasterVolume", "VoiceVolume", "FMVolume", "CDVolume" }; for (int i = 0; i < 4; i++) { const unsigned x = (unsigned)v[i] & 255u; snprintf(t, sizeof t, "\"%s\"=hex:%02x,%02x,%02x,%02x\r\n", N[i], x, x, x, x); o += t; }
    if (prep) o += "\r\n[HKEY_LOCAL_MACHINE\\Software\\Microsoft\\Windows\\CurrentVersion\\RunOnce]\r\n\"khprep\"=\"rundll32.exe shell32.dll,SHExitWindowsEx 2\"\r\n";
    return o;
}
static void gh_w98_put(imageDisk * img) {   /* C:\\DX.REG and, for the game itself, C:\\GAME.REG */
    const std::string r = gh_w98_reg(gh_w98_prep != 0); std::vector<uint8_t> v(r.begin(), r.end()); gh_log("w98: C:/DX.REG %s%s", gh_fat16_put(img, "DX      REG", v) ? "written" : "FAIL", gh_w98_prep ? " (first start)" : "");
    const std::string gr = gApp.prof_.kv.count("w98_reg") ? gApp.prof_.kv["w98_reg"] : std::string();
    if (!gr.empty() && !gh_w98_prep) { std::vector<uint8_t> w; const bool ok = gh_read_all(gApp.imgdir + "\\" + gr, w) && gh_fat16_put(img, "GAME    REG", w); gh_log("w98: C:/GAME.REG <- %s %s", gr.c_str(), ok ? "written" : "FAIL"); }
}
static void gh_w98_on_reset() {   /* called at every guest reset, disks already synced */
    gh_w98_up = 0; gh_w98_seen = false; if (!gh_w98_on() || !gh_ibm_delta[2]) return; KhDeltaDisk * k = gh_ibm_delta[2]; if (!gh_w98_prep) { gh_w98_put(k); k->sync(); return; }
    if (gh_w98_prep == 1) { gh_w98_prep = 2; gh_log("w98 first start: devices met, second round"); return; }
    const bool clean = gh_fat16_clean(k); bool kept = false;
    if (clean) { plat::mkdir((gApp.savedir + "\\_w98").c_str()); k->sync(); kept = gh_copy_file(gApp.disk_wp[2], gh_w98_first(k->sha)); }
    gh_w98_prep = 0; gh_w98_hide = false; gApp.osd.clear(); gApp.osd_until = 0; gh_w98_put(k); k->sync();
    gh_log("w98 first start done in %u ms: clean=%d kept=%d", SDL_GetTicks() - gh_w98_t0, clean ? 1 : 0, kept ? 1 : 0);
}
uint32_t Keyb_ig_status(); static bool gh_do_load(const std::string & path);
static unsigned gh_w98_idle0 = 0;   /* since when no disk sector was read or written. NEVER read guest ports from here: IO_ReadB checks the running guest's I/O rights and, in a DOS box, throws a fault into Windows (blue screen 0D at 0028:C00015E1) */
static bool gh_w98_ready() { const unsigned n = SDL_GetTicks(); return !gh_w98_prep && gh_w98_up && n - gh_w98_up >= 10000u && gh_w98_idle0 && n - gh_w98_idle0 >= 3000u; }   /* Windows has had its mouse driver running for a while */
static void gh_w98_tick(unsigned now) {
    if (!gh_w98_on()) return;
    const bool rep = (Keyb_ig_status() >> 21) & 1u; if (rep && !gh_w98_up) { gh_w98_up = now ? now : 1u; gh_log("w98: Windows mouse driver on"); } else if (!rep && gh_w98_up) gh_w98_up = 0;
    if (gh_w98_up && !gh_w98_prep && now - gh_w98_up >= 10000u) gh_w98_seen = true;
    { static unsigned w_ = 0; const bool busy = gh_w98_io != w_; w_ = gh_w98_io; if (busy) gh_w98_idle0 = 0; else if (!gh_w98_idle0) gh_w98_idle0 = now ? now : 1u; }
    if (!(vga.misc_output & 1u) && io_writehandlers[0][0x3C2]) {   /* Now and then Windows, while starting, leaves the video chip at its monochrome ports; ten seconds later its S3 driver finds "no card" and falls back to 16 colours, so the game refuses to start. Put it back. The handler is called directly: no guest rights are checked. */
        gh_log("w98: video ports were monochrome (%02x), put back to colour", (unsigned)vga.misc_output); io_writehandlers[0][0x3C2](0x3C2, 0x63, 1); }
    if (CPU_CycleMax < 20000) { static bool told_ = false; if (!told_ && !CPU_CycleAutoAdjust) { told_ = true; gh_log("w98: chosen speed %lld is too low for Windows, 20000 used", (long long)CPU_CycleMax); } CPU_CycleMax = 20000; }   /* Windows runs its timer at 1000 Hz; when "max" falls to a few hundred cycles the ticks pile up and it dies (blue screen 0D at 0028:C00015E1). Better slow than dead. */
    static unsigned cyc = 0; if (now - cyc >= 5000u) { cyc = now; gh_log("w98 cyc max=%lld auto=%d ticks=%lu", (long long)CPU_CycleMax, CPU_CycleAutoAdjust ? 1 : 0, (unsigned long)PIC_Ticks); }
    if (gh_w98_prep) {
        if (!gh_w98_t0) gh_w98_t0 = now ? now : 1u;
        gApp.osd = gh_w98_t("윈도98 준비 중 (첫 번만, 1~2분)", "Preparing Windows 98 (1-2 min, once)", "Windows 98 準備中 (初回のみ・1~2分)"); gApp.osd_until = now + 2000u;
        if (now - gh_w98_key >= 3000u) { gh_w98_key = now; gh_kb_addkey(KBD_enter, true); } else if (now - gh_w98_key >= 150u && now - gh_w98_key < 400u) gh_kb_addkey(KBD_enter, false);
        if (now - gh_w98_t0 > 300000u) { gh_log("w98 first start: gave up after 300 s"); gh_w98_prep = 0; gh_w98_hide = false; } }
    if (!gh_w98_pend.empty()) { if (gh_w98_ready()) { std::string p; p.swap(gh_w98_pend); gh_w98_hide = false; const bool ok = gh_do_load(p); gh_log("w98: waiting load done %s", ok ? "OK" : "FAIL"); if (!ok) gh_osd(gh_w98_t("저장을 열지 못했습니다", "Could not open the save", "セーブを開けませんでした"), 4000); }
        else { gApp.osd = (now / 3000u) & 1u ? gh_w98_t("지금 끄셔도 저장은 그대로입니다", "Safe to quit: your save is kept", "今終了してもセーブは残ります") : gh_w98_t("윈도98이 뜬 뒤에 이어집니다…", "Resuming once Windows 98 is up…", "Windows 98 の起動後に再開します…"); gApp.osd_until = now + 2000u; } }
    if (gh_w98_no) { if (now - gh_w98_no < 4000u) { gApp.osd = gh_w98_t("윈도98이 뜬 뒤에 저장하세요", "Save once Windows 98 is up", "Windows 98 起動後にセーブ可能"); gApp.osd_until = now + 500u; } else gh_w98_no = 0; }
}
/* Windows is not up yet (or a save is still waiting to be opened): what would be saved now is a half-started Windows, and it would replace the place the player left. No save of any kind, and say why. */
static bool gh_w98_starting() { return gh_w98_on() && (!gh_w98_seen || !gh_w98_pend.empty()); }
static bool gh_w98_nosave(const char * who) {
    if (!gh_w98_starting()) return false;
    gh_w98_no = SDL_GetTicks(); if (!gh_w98_no) gh_w98_no = 1; gh_log("%s skipped: Windows 98 is still starting%s, the earlier save is kept", who, gh_w98_pend.empty() ? "" : " (a save waits to be opened)"); return true; }
static bool gh_w98_defer(const std::string & path) {   /* a save opened before Windows is up would leave the disk and mouse parts asleep */
    if (!gh_w98_on() || gh_w98_ready()) return false; gh_w98_pend = path; gh_w98_hide = !getenv("KH_W98_SHOW"); gh_log("w98: load waits for Windows: %s", path.c_str()); return true; }
bool gh_w98_hidden(void) { return gh_w98_hide; }
