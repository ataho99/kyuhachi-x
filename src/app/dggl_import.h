/* app/dggl_import.h -- read a Doogie launcher (DGGL) Windows 98 game folder as it is and write OUR game.ini for it (games\dggl_<name>\game.ini).
 * Nothing in the launcher folder is written, moved or copied: images are opened read-only from there and changes go to saves\<id>\disk. */
static std::string g_dggl_cli;
static bool gh_dggl_lines(const std::string & p, std::vector<std::string> & out) {
    std::vector<uint8_t> b; out.clear(); if (!gh_read_all(p, b)) return false; std::string l; b.push_back('\n');
    for (uint8_t c : b) { if (c == '\n' || c == '\r') { while (!l.empty() && l.back() == ' ') l.pop_back(); if (!l.empty()) out.push_back(l); l.clear(); } else l += (char)c; } return true; }
static bool gh_dggl_import(std::string dir, std::string & id, std::string & err) {
    while (!dir.empty() && (dir.back() == '\\' || dir.back() == '/')) dir.pop_back(); size_t sl = dir.find_last_of("\\/"); const std::string name = sl == std::string::npos ? dir : dir.substr(sl + 1);
    std::vector<std::string> L; std::map<std::string, std::string> v;
    if (!gh_dggl_lines(dir + "\\DosBox\\edit.conf", L)) { err = "no DosBox\\edit.conf"; return false; }
    gh_log("dggl: %s %s", name.c_str(), L.empty() ? "-" : L[0].c_str());
    for (auto & l : L) { size_t a = l.find('|'), b = a == std::string::npos ? a : l.find('|', a + 1); if (b != std::string::npos) v[l.substr(0, b)] = l.substr(b + 1); }   /* "section|item" -> value */
    if (v["0|0"].compare(0, 3, "W98") != 0) { err = "not a Windows 98 game (launcher runner = " + (v["0|0"].empty() ? std::string("default") : v["0|0"]) + ")"; return false; }
    if (!gh_dggl_lines(dir + "\\DosBox\\autoexec.conf", L) || L.empty() || !plat::exists((dir + "\\" + L[0]).c_str())) { err = "no game image named in DosBox\\autoexec.conf"; return false; }
    const std::string img = L[0]; std::string cd; for (const char * pat : { "\\DosBox\\CD\\*.cue", "\\DosBox\\CD\\*.iso" }) if (cd.empty()) plat::find_a(dir + pat, [&](const plat::DirEnt & e) { if (!e.is_dir && cd.empty()) cd = "DosBox\\CD\\" + e.name; return true; });
    std::string title = name; if (gh_dggl_lines(dir + "\\DosBox\\info.txt", L) && !L.empty()) { title = L[0].substr(0, L[0].find('\x03')); if (title.empty()) title = name; }   /* Korean name, 03h, English name */
    auto g = [&](const char * k, const char * d) { auto it = v.find(k); return it == v.end() || it->second.empty() ? std::string(d) : it->second; }; auto tf = [&](const char * k) { return std::string(g(k, "true") == "false" ? "0" : "1"); };
    std::string scr = g("1|1", "640x16"); { size_t x = scr.find('x'); const int w = atoi(scr.c_str()); const int h = w == 640 ? 480 : w == 800 ? 600 : w == 1024 ? 768 : w == 1152 ? 864 : w == 1280 ? 1024 : w == 1600 ? 1200 : 0; std::string bpp = x == std::string::npos ? "16" : scr.substr(x + 1); if (bpp == "32") bpp = "16"; /* 32 bit loses red in this S3 emulation */ scr = h ? std::to_string(w) + "x" + std::to_string(h) + "x" + bpp : std::string("640x480x16"); }
    id = "dggl_"; for (char c : name) id += isalnum((unsigned char)c) || c == '_' || c == '-' ? c : '_';
    const std::string gd = gApp.exedir + "\\games\\" + id, ini = gd + "\\game.ini"; if (plat::exists(ini.c_str())) { gh_log("dggl: %s kept as it is", ini.c_str()); return true; }
    std::string o = "[game]\r\nstem_done=1\r\ntitle=" + aw::acp_to_u8(title) + "\r\nlang=ko\r\nimgdir=" + aw::acp_to_u8(dir) + "\r\ndisk_c=" + aw::acp_to_u8(gApp.exedir) + "\\win98\\Win98.img\r\ndisk_d=" + aw::acp_to_u8(img) + "\r\n" + (cd.empty() ? std::string() : "cd=" + aw::acp_to_u8(dir + "\\" + cd) + "\r\n") + "mouse=required\r\nboot_drive=C\r\nw98=1\r\n";
    if (plat::exists((dir + "\\DG_9xOpt\\000\\Game.reg").c_str())) o += "w98_reg=DG_9xOpt\\000\\Game.reg\r\n";
    o += "w98_screen=" + scr + "\r\nw98_ddraw=" + tf("1|2") + "\r\nw98_d3d=" + tf("1|3") + "\r\nw98_midi=" + (g("1|5", "SBFM") == "MPU401" ? "mpu" : "fm") + "\r\nw98_vol=" + g("1|6", "255") + "," + g("1|7", "255") + "," + g("1|8", "255") + "," + g("1|9", "128") + "\r\n";
    o += "extra=[dosbox]|machine=svga_s3|memsize=" + g("7|3", "64") + "|[cpu]|core=" + g("8|0", "dynamic") + "|cputype=" + g("8|1", "pentium") + "|cycles=" + g("8|2", "max") + "|use dynamic core with paging on=true|[sblaster]|sbtype=sb16|irq=5\r\n[override]\r\n";
    plat::mkdir((gApp.exedir + "\\games").c_str()); plat::mkdir(gd.c_str()); FILE * f = fopen(ini.c_str(), "wb"); if (!f) { err = "cannot write " + ini; return false; } fwrite(o.data(), 1, o.size(), f); fclose(f); gh_log("dggl: wrote %s", ini.c_str()); return true;
}
