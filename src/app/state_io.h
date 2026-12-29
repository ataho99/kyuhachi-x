#include "kh_chmix.h"   /* M15c */
#include <cerrno>   /* t738: 진단 로그 errno */
#ifdef KH_USE_FLUIDSYNTH
#include "midi/kh_midi.h"   /* K-066: vol + backend 적용은 디스패처로 (GM은 같은 fluid 호출) */
#endif
#if defined(__ANDROID__)
#include <jni.h>   /* K-339 */
extern "C" void kha_set_icon_c(int which);   /* v076c 3852: android_ext.h 에서 정의 */
#endif
/* app/state_io.h -- S9a: dump helpers, save/load state, publish, apply settings, boost update. Moved unchanged from gensei_host.cpp lines 1400-1527 (as of t54s). Included in place; single translation unit. */
/* ------------------------------------------------------------------ events (called every emulated 1 ms tick) */
static void gh_dump_shot(unsigned int ms) {
    char p[1024];
    snprintf(p, sizeof(p), "%s\\shot_%s_%05u.png", gApp.outdir.c_str(), gApp.prof_.id, ms);
    if (gApp.fps_on && !ov::g_font_ok) gh_font_init(gApp.exedir);   /* K-411: without a window the UI font is not loaded */
    if (!gApp.fb.empty() && gApp.fps_on) { std::vector<uint32_t> v(gApp.fb.data(), gApp.fb.data() + (size_t)gApp.fbw * gApp.fbh); ov::Canvas oc = { v.data(), gApp.fbw, gApp.fbh }; gh_fps_draw(oc); gh_png(p, v.data(), gApp.fbw, gApp.fbh); }   /* K-410: the FPS line is in --shot pictures too when it is on */
    else if (!gApp.fb.empty()) gh_png(p, gApp.fb.data(), gApp.fbw, gApp.fbh); else gh_log("shot at %u ms: no frame yet", ms);
}
static uint32_t gh_crc(const uint8_t * p, size_t n) {
    uint32_t c = 0xFFFFFFFFu;
    for (size_t i = 0; i < n; i++) { c ^= p[i]; for (int k = 0; k < 8; k++) c = (c & 1u) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1); }
    return c ^ 0xFFFFFFFFu;
}
/* 저장 직전·로드 직후 상태 지문(설계서 §5 자동화): VRAM·GDC·본체 RAM·CPU */
static void gh_state_diag(const char * tag) {
    uint32_t c_vram = vga.mem.linear ? gh_crc(vga.mem.linear, (size_t)vga.mem.memsize) : 0;
    uint32_t c_gdc = gh_crc((const uint8_t *)&pc98_gdc[0], sizeof(pc98_gdc));
    std::vector<uint8_t> ram(0xA0000);
    for (unsigned i = 0; i < 0xA0000; i++) ram[i] = mem_readb((PhysPt)i);
    uint32_t c_ram = gh_crc(&ram[0], ram.size());
    gh_log("STATE-DIAG %s: vram_crc=%08x gdc_crc=%08x ram640_crc=%08x ticks=%u CS:IP=%04x:%04x AX=%04x SP=%04x FLAGS=%04x", tag, c_vram, c_gdc, c_ram, (unsigned)PIC_Ticks, SegValue(cs), (unsigned)reg_ip, (unsigned)reg_ax, (unsigned)reg_sp, (unsigned)reg_flags);
}
static void gh_dump_named(const char * tag, unsigned int ms) {
    char p[1024];
    snprintf(p, sizeof(p), "%s\\%s_%s_%05u.png", gApp.outdir.c_str(), tag, gApp.prof_.id, ms);
    if (!gApp.fb.empty()) gh_png(p, gApp.fb.data(), gApp.fbw, gApp.fbh); else gh_log("shot %s: no frame yet", tag);
}
/* r011: 저장 순간 화면(원본 640x400, 셰이더·확대 전)을 PNG 바이트로 — 상태 파일 THMB 항목에 넣는다 */
static void gh_png_wr(png_structp pp, png_bytep d, png_size_t n) { std::vector<uint8_t> * o = (std::vector<uint8_t> *)png_get_io_ptr(pp); o->insert(o->end(), d, d + n); }
static void gh_png_fl(png_structp) {}
static bool gh_png_mem(const uint32_t * fb, int w, int h, std::vector<uint8_t> & out) {
    out.clear();
    png_structp pp = png_create_write_struct(PNG_LIBPNG_VER_STRING, NULL, NULL, NULL);
    png_infop pi = png_create_info_struct(pp);
    if (setjmp(png_jmpbuf(pp))) { png_destroy_write_struct(&pp, &pi); out.clear(); return false; }
    png_set_write_fn(pp, &out, gh_png_wr, gh_png_fl);
    png_set_IHDR(pp, pi, w, h, 8, PNG_COLOR_TYPE_RGB, PNG_INTERLACE_NONE, PNG_COMPRESSION_TYPE_DEFAULT, PNG_FILTER_TYPE_DEFAULT);
    png_write_info(pp, pi);
    std::vector<unsigned char> row(w * 3);
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) { uint32_t v = fb[y * w + x]; row[x * 3] = (v >> 16) & 255; row[x * 3 + 1] = (v >> 8) & 255; row[x * 3 + 2] = v & 255; }
        png_write_row(pp, row.data());
    }
    png_write_end(pp, pi);
    png_destroy_write_struct(&pp, &pi);
    return true;
}
#include <zlib.h>
/* ---- 1b: 세이브 + 디스크 작업 사본 압축본. 상태 파일(slotNN.g98s) 옆 동반 파일 <상태>.dsk 에 작업 사본(쓰기 가능한 FD/HDD)의 zlib 압축본을 담는다.
   불러올 때 상태를 먼저 적용한 뒤 같은 핸들로 사본에 되써서 「디스크 내용 = 저장 시점」으로 맞춘다. 동반 파일이 없거나 짝이 안 맞으면 옛 방식(디스크는 지금 그대로). */
static bool gh_z_pack(const std::string & path, std::vector<uint8_t> & out, uint64_t & rawsz) {
    FILE * f = fopen(path.c_str(), "rb"); if (!f) return false;
    z_stream z; memset(&z, 0, sizeof z); if (deflateInit(&z, 1) != Z_OK) { fclose(f); return false; }
    std::vector<uint8_t> in(1 << 20), ob(1 << 20); rawsz = 0; bool ok = true; int fl = Z_NO_FLUSH;
    do {
        size_t n = fread(in.data(), 1, in.size(), f); rawsz += n; fl = n < in.size() ? Z_FINISH : Z_NO_FLUSH;
        z.next_in = in.data(); z.avail_in = (uInt)n;
        do { z.next_out = ob.data(); z.avail_out = (uInt)ob.size(); int r = deflate(&z, fl); if (r == Z_STREAM_ERROR) { ok = false; break; } out.insert(out.end(), ob.data(), ob.data() + (ob.size() - z.avail_out)); } while (z.avail_out == 0);
    } while (ok && fl != Z_FINISH);
    /* K-409: a short read ends the loop like the end of the file does; a cut-off disk would then be kept as a good pair and put back later */
    if (ok && (ferror(f) || fseeko64(f, 0, SEEK_END) != 0 || (uint64_t)ftello64(f) != rawsz)) { gh_log("DSK pack FAIL short read %llu of %s", (unsigned long long)rawsz, path.c_str()); ok = false; }
    deflateEnd(&z); fclose(f); return ok;
}
static bool gh_z_unpack(const uint8_t * p, size_t n, uint64_t rawsz, FILE * f) {
    z_stream z; memset(&z, 0, sizeof z); if (inflateInit(&z) != Z_OK) return false;
    std::vector<uint8_t> ob(1 << 20); z.next_in = (Bytef *)p; z.avail_in = (uInt)n; uint64_t tot = 0; errno = 0; bool ok = fseeko64(f, 0, SEEK_SET) == 0; if (!ok) gh_log("DSK unpack seek FAIL errno=%d fileno=%d f=%p", errno, fileno(f), (void *)f); int r = Z_OK;
    while (ok && r != Z_STREAM_END) {
        z.next_out = ob.data(); z.avail_out = (uInt)ob.size(); r = inflate(&z, Z_NO_FLUSH);
        if (r != Z_OK && r != Z_STREAM_END) { ok = false; break; }
        size_t g = ob.size() - z.avail_out; if (g && fwrite(ob.data(), 1, g, f) != g) { ok = false; break; } tot += g;
        if (r == Z_OK && g == 0 && z.avail_in == 0) { ok = false; break; }
    }
    inflateEnd(&z); fflush(f); bool res = ok && tot == rawsz;
    if (!res) gh_log("DSK unpack FAIL ok=%d zr=%d tot=%llu raw=%llu in_left=%u errno=%d ferror=%d", (int)ok, r, (unsigned long long)tot, (unsigned long long)rawsz, (unsigned)z.avail_in, errno, ferror(f));   /* t738 진단 */
    return res;
}
static uint32_t gh_state_tailcrc(const std::string & sp) {   /* 상태 파일 맨 끝 4바이트 = 전체 CRC32 (동반 파일과의 짝 확인용) */
    FILE * f = fopen(sp.c_str(), "rb"); if (!f) return 0; uint8_t b[4] = { 0, 0, 0, 0 }; if (fseeko64(f, -4, SEEK_END) == 0) { if (fread(b, 1, 4, f) != 4) b[0] = b[1] = b[2] = b[3] = 0; } fclose(f);
    return (uint32_t)b[0] | ((uint32_t)b[1] << 8) | ((uint32_t)b[2] << 16) | ((uint32_t)b[3] << 24);
}
static void gh_dp32(std::vector<uint8_t> & o, uint32_t v) { for (int i = 0; i < 4; i++) o.push_back((uint8_t)(v >> (i * 8))); }
static void gh_dp64(std::vector<uint8_t> & o, uint64_t v) { for (int i = 0; i < 8; i++) o.push_back((uint8_t)(v >> (i * 8))); }
static uint32_t gh_dg32(const uint8_t * p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }
static uint64_t gh_dg64(const uint8_t * p) { return (uint64_t)gh_dg32(p) | ((uint64_t)gh_dg32(p + 4) << 32); }
static const size_t GH_DSK_FAIL = (size_t)-1;
static void gh_ibm_sync(void); static void gh_ibm_reopen(void);   /* ibm_disk.h */
static size_t gh_dsk_save(const std::string & sp) {
    gh_ibm_sync();
      /* 돌려주는 값 = 동반 파일 바이트(0 = 꽂힌 디스크 없음, GH_DSK_FAIL = 못 씀: 앞 짝은 그대로 두고 부르는 쪽이 상태도 되돌린다) */
    std::string dp = sp + ".dsk";
    if (plat::exists(dp.c_str())) gh_copy_file(dp, dp + ".bak");   /* K-372: 상태 .bak과 짝이 맞게 앞 동반 파일도 .dsk.bak으로 남긴다 */
    else plat::remove_file((dp + ".bak").c_str());   /* 앞 짝이 없는데 옛 .dsk.bak이 남으면 새 .bak 상태와 어긋나므로 지운다 */
    std::vector<uint8_t> o; const char mg[4] = { 'G', '9', '8', 'D' }; o.insert(o.end(), mg, mg + 4); gh_dp32(o, 1); gh_dp32(o, gh_state_tailcrc(sp)); gh_dp32(o, 0);
    uint32_t cnt = 0;
    for (int d = 0; d < 4; d++) {
        if (gApp.disk_wp[d].empty() || !gApp.disk_fh[d]) continue;
        fflush(gApp.disk_fh[d]); std::vector<uint8_t> z; uint64_t raw = 0;
        if (!gh_z_pack(gApp.disk_wp[d], z, raw)) { gh_log("DSK pack FAIL drive %d %s", d, gApp.disk_wp[d].c_str()); return GH_DSK_FAIL; }   /* K-372: 새 짝을 못 만들면 옛 짝을 지운다 — 새 상태와 어긋난 짝이 남으면 불러올 때 엉뚱한 디스크를 되돌릴 수 있어서 */
        gh_dp32(o, (uint32_t)d); const std::string & nm = gApp.disk_nm[d]; o.push_back((uint8_t)(nm.size() & 255)); o.push_back((uint8_t)(nm.size() >> 8)); o.insert(o.end(), nm.begin(), nm.end());
        gh_dp64(o, raw); gh_dp64(o, (uint64_t)z.size()); o.insert(o.end(), z.begin(), z.end()); cnt++;
        gh_log("DSK drive %d %s raw=%llu zip=%llu", d, nm.c_str(), (unsigned long long)raw, (unsigned long long)z.size());
    }
    if (!cnt) { plat::remove_file(dp.c_str()); return 0; }   /* K-372: 디스크가 하나도 없으면 짝도 없어야 한다 (불러올 때 동반 파일 없음으로 취급) */
    for (int i = 0; i < 4; i++) o[12 + i] = (uint8_t)(cnt >> (i * 8));
    gh_dp32(o, gh_crc(o.data(), o.size()));
    std::string tmp = dp + ".tmp"; FILE * f = fopen(tmp.c_str(), "wb"); if (!f) return GH_DSK_FAIL;
    size_t w = fwrite(o.data(), 1, o.size(), f); if (fclose(f) != 0) w = 0; if (w != o.size()) { plat::remove_file(tmp.c_str()); return GH_DSK_FAIL; }
    if (!plat::replace_file(tmp, dp)) { plat::remove_file(tmp.c_str()); return GH_DSK_FAIL; }   /* K-372: 원자적 교체 — 지우고 옮기는 사이 꺼지지 않게 */
    return o.size();
}
static std::string gh_bn_(const std::string & s) { size_t p = s.find_last_of("/\\"); return p == std::string::npos ? s : s.substr(p + 1); }   /* t736: .dsk 복원도 파일명으로 맞춤 */
/* K-409: look at the disk part BEFORE the state is applied. If only the memory went back while the disks stayed new, the next in-game save would be written with an old file table and could ruin the disk.
 * 0 = no such file (older saves: opens as before), 1 = fine (kept in g_dsk_buf_), 2 = there but unreadable, damaged or of another save: do not open. */
static std::vector<uint8_t> g_dsk_buf_;
static int gh_dsk_check(const std::string & sp, const std::string & dsk = std::string()) {
    g_dsk_buf_.clear(); const std::string dp = dsk.empty() ? sp + ".dsk" : dsk; FILE * f = fopen(dp.c_str(), "rb");
    if (!f) { if (plat::absent(dp)) return 0; gh_log("DSKCHECK refuse: cannot read %s", dp.c_str()); return 2; }
    std::vector<uint8_t> b; { std::vector<uint8_t> t(1 << 20); for (;;) { size_t n = fread(t.data(), 1, t.size(), f); if (!n) break; b.insert(b.end(), t.begin(), t.begin() + n); } } const bool bad = ferror(f) != 0; fclose(f);
    if (bad || b.size() < 20 || memcmp(b.data(), "G98D", 4) != 0 || gh_dg32(&b[b.size() - 4]) != gh_crc(b.data(), b.size() - 4)) { gh_log("DSKCHECK refuse: damaged %s (%u bytes)", dp.c_str(), (unsigned)b.size()); return 2; }
    if (gh_dg32(&b[8]) != gh_state_tailcrc(sp)) { gh_log("DSKCHECK refuse: not the pair of this state %s", dp.c_str()); return 2; }
    g_dsk_buf_.swap(b); return 1;
}
/* K-413: is anything on the disks in use that the disks of this save (g_dsk_buf_) do not have? An in-game save is written into the disk image; loading an older state puts the old image back, and the in-game save is gone. */
static bool gh_z_same(const uint8_t * p, size_t n, uint64_t rawsz, FILE * f) {
    z_stream z; memset(&z, 0, sizeof z); if (inflateInit(&z) != Z_OK) return false;
    std::vector<uint8_t> a(1 << 20), b(1 << 20); z.next_in = (Bytef *)p; z.avail_in = (uInt)n; uint64_t tot = 0; bool same = fseeko64(f, 0, SEEK_SET) == 0; int r = Z_OK;
    while (same && r != Z_STREAM_END) { z.next_out = a.data(); z.avail_out = (uInt)a.size(); r = inflate(&z, Z_NO_FLUSH); if (r != Z_OK && r != Z_STREAM_END) { same = false; break; }
        const size_t g = a.size() - z.avail_out; if (r == Z_OK && g == 0) { same = false; break; } if (g && (fread(b.data(), 1, g, f) != g || memcmp(a.data(), b.data(), g) != 0)) same = false; tot += g; }
    inflateEnd(&z); return same && tot == rawsz;
}
static bool gh_dsk_differs(void) {
    const std::vector<uint8_t> & b = g_dsk_buf_; if (b.size() < 20) return false;
    gh_ibm_sync(); const uint32_t cnt = gh_dg32(&b[12]); size_t pos = 16; const size_t end = b.size() - 4;
    for (uint32_t k = 0; k < cnt; k++) {
        if (pos + 6 > end) return true; const uint32_t d = gh_dg32(&b[pos]); pos += 4; const size_t nl = (size_t)b[pos] | ((size_t)b[pos + 1] << 8); pos += 2;
        if (pos + nl + 16 > end) return true; const std::string nm((const char *)&b[pos], nl); pos += nl; const uint64_t raw = gh_dg64(&b[pos]), zs = gh_dg64(&b[pos + 8]); pos += 16; if (pos + zs > end) return true;
        if (d < 4 && gApp.disk_fh[d] && !gApp.disk_wp[d].empty()) { if (gh_bn_(gApp.disk_nm[d]) != gh_bn_(nm)) return true; fflush(gApp.disk_fh[d]); if (!gh_z_same(&b[pos], (size_t)zs, raw, gApp.disk_fh[d])) { gh_log("BEFORE drive %u differs from the save", d); return true; } }
        pos += (size_t)zs; }
    return false;
}
static bool gh_dsk_load(const std::string & sp) {   /* 상태 적용이 성공한 뒤 호출. 짝은 gh_dsk_check 가 이미 살펴 담아 두었다. 없으면 true(옛 저장) */
    if (g_dsk_buf_.empty()) return true;
    std::vector<uint8_t> b; b.swap(g_dsk_buf_);
    uint32_t cnt = gh_dg32(&b[12]); size_t pos = 16, end = b.size() - 4; bool all = true;
    for (uint32_t k = 0; k < cnt; k++) {
        if (pos + 6 > end) { all = false; break; } uint32_t d = gh_dg32(&b[pos]); pos += 4; size_t nl = (size_t)b[pos] | ((size_t)b[pos + 1] << 8); pos += 2;
        if (pos + nl + 16 > end) { all = false; break; } std::string nm((const char *)&b[pos], nl); pos += nl; uint64_t raw = gh_dg64(&b[pos]), zs = gh_dg64(&b[pos + 8]); pos += 16;
        if (pos + zs > end) { all = false; break; }
        if (d < 4 && gApp.disk_fh[d] && !gApp.disk_wp[d].empty() && gh_bn_(gApp.disk_nm[d]) == gh_bn_(nm)) {
            if (fileno(gApp.disk_fh[d]) < 0) { std::string rn = gApp.disk_nm[d]; bool ra = gh_attach((int)d, rn.c_str(), true); gh_log("DSK reattach drive %u %s %s (t740: 불러오기 중 디스크 핸들이 닫혀 있었음)", d, rn.c_str(), ra ? "OK" : "FAIL"); }   /* t740 */
            bool ok = gh_z_unpack(&b[pos], (size_t)zs, raw, gApp.disk_fh[d]); gh_log("DSK restore drive %u %s %s", d, nm.c_str(), ok ? "OK" : "FAIL"); if (!ok) all = false; }
        else if (d < 2 && gh_bn_(gApp.disk_nm[d]) != gh_bn_(nm) && gh_attach((int)d, gh_bn_(nm).c_str(), true)) {   /* t796: 디스크를 바꿔 끼운 채 저장 → 이어하기 때 저장된 디스크를 다시 끼운 뒤 쓰기 데이터 복원 */
            gh_log("DSK remount drive %u %s (resume: swapped in the disk from save time)", d, gh_bn_(nm).c_str());
            if (!gApp.disk_wp[d].empty()) { bool ok = gh_z_unpack(&b[pos], (size_t)zs, raw, gApp.disk_fh[d]); gh_log("DSK restore drive %u %s %s", d, nm.c_str(), ok ? "OK" : "FAIL"); if (!ok) all = false; } }
        else gh_log("DSK skip drive %u %s (no matching disk in that drive)", d, nm.c_str());
        pos += (size_t)zs;
    }
    return all;
}
/* t799: 슬롯 정보란용 — .dsk 머리의 드라이브 0·1 디스크 이름을 「A: …이름끝」 꼴 문자열로 (없으면 빈 문자열) */
static std::string gh_dsk_label(const char * dl, const std::string & nm0) {
    std::string n = gh_bn_(nm0); size_t dot = n.find_last_of('.'); if (dot != std::string::npos && n.size() - dot <= 5) n = n.substr(0, dot);
    if (n.size() > 32) { size_t cut = n.size() - 32; while (cut < n.size() && ((unsigned char)n[cut] & 0xC0) == 0x80) cut++; n = "..." + n.substr(cut); }
    return std::string(dl) + ": " + n; }
static void gh_dsk_names(const std::string & sp, std::string & la, std::string & lb) {
    std::string dp = sp + ".dsk"; FILE * f = fopen(dp.c_str(), "rb"); if (!f) return;
    std::vector<uint8_t> b; { std::vector<uint8_t> t(1 << 20); for (;;) { size_t n = fread(t.data(), 1, t.size(), f); if (!n) break; b.insert(b.end(), t.begin(), t.begin() + n); } } fclose(f);
    if (b.size() < 20 || memcmp(b.data(), "G98D", 4) != 0 || gh_dg32(&b[b.size() - 4]) != gh_crc(b.data(), b.size() - 4)) return;
    uint32_t cnt = gh_dg32(&b[12]); size_t pos = 16, end = b.size() - 4;
    for (uint32_t k = 0; k < cnt; k++) {
        if (pos + 6 > end) break; uint32_t d = gh_dg32(&b[pos]); pos += 4; size_t nl = (size_t)b[pos] | ((size_t)b[pos + 1] << 8); pos += 2;
        if (pos + nl + 16 > end) break; std::string nm((const char *)&b[pos], nl); pos += nl; uint64_t zs = gh_dg64(&b[pos + 8]); pos += 16;
        if (pos + zs > end) break;
        if (d == 0) la = gh_dsk_label("A", nm); else if (d == 1) lb = gh_dsk_label("B", nm);
        pos += (size_t)zs;
    }
}
/* K-409: a save is two files, the state (.g98s) and its disks (.dsk; DOS: .dos). The app can be killed between them (a phone clears it right after the home button, while a hard disk is still being packed):
 * a new state with the old disks was left, which is refused when loading. So:
 *   1. everything is written next to the old files as <state>.new, .new.dsk, .new.dos
 *   2. <state>.new.ok says "all of it is there" and names the parts
 *   3. the old files become .bak and the new ones take their names, one rename at a time
 *   4. .new.ok goes away
 * Killed before 2: the half is dropped, the old save was never touched. Killed after 2: the renames are finished later; every step can be repeated.
 * gh_pair_mx is held while saving, so that nobody takes a save that is being written for a half one. */
static std::mutex gh_pair_mx;
#define GH_PAIR_EXT ".dsk", ".dos", ".kx68"   /* every file that belongs to a state and is written by gh_do_save_ as <state> + this */
static void gh_pair_stop(int step) {   /* test only: KH_SAVESTOP=n ends the program at once at step n */
    static int n = -1; if (n < 0) { const char * e = getenv("KH_SAVESTOP"); n = e ? atoi(e) : 0; } if (n && n == step) { gh_log("SAVESTOP at step %d", step); fflush(gApp.log);
#if defined(_WIN32)
        TerminateProcess(GetCurrentProcess(), 9);
#else
        _exit(9);
#endif
    } }
static bool gh_dsk_of(const std::string & st, const std::string & dsk) {   /* cheap: only the mark that ties the two */
    FILE * f = fopen(dsk.c_str(), "rb"); if (!f) return false; uint8_t b[12]; const bool ok = fread(b, 1, 12, f) == 12 && memcmp(b, "G98D", 4) == 0; fclose(f);
    return ok && plat::exists(st.c_str()) && gh_dg32(b + 8) == gh_state_tailcrc(st);
}
static bool gh_pair_commit(const std::string & p, const std::string & parts) {   /* steps 3 and 4. Repeating it after a kill does only what is left */
    const std::string n = p + ".new"; int st = 4; const bool known = parts.compare(0, 5, "KHOK1") == 0;   /* not known: disks that are in place may be the new ones already, so they stay */
    for (const char * e : { GH_PAIR_EXT }) { const std::string c = p + e, m = n + e; const bool part = parts.find(e) != std::string::npos;
        if (part ? plat::exists(m.c_str()) : known && plat::exists(c.c_str())) { if (plat::exists(c.c_str()) && !plat::replace_file(c, c + ".bak")) return false; gh_pair_stop(st); }
        st++; if (part && plat::exists(m.c_str()) && !plat::replace_file(m, c)) return false; gh_pair_stop(st++); }
    if (plat::exists(n.c_str())) { if (plat::exists(p.c_str()) && !plat::replace_file(p, p + ".bak")) return false; gh_pair_stop(st); if (!plat::replace_file(n, p)) return false; }
    st++; gh_pair_stop(st); return plat::remove_file(n + ".ok");
}
static void gh_pair_finish_(const std::string & p, bool log) {   /* gh_pair_mx is held */
    const std::string n = p + ".new", k = n + ".ok";
    if (!plat::absent(k)) { std::string parts; FILE * f = fopen(k.c_str(), "rb"); if (!f) return;   /* there but not readable now: another time */
        char b[64]; const size_t g = fread(b, 1, sizeof b, f); const bool bad = ferror(f) != 0; fclose(f); if (bad) return; parts.assign(b, g);
        if (parts.compare(0, 5, "KHOK1") != 0 || parts.find('\n') == std::string::npos) { parts.clear(); for (const char * e : { GH_PAIR_EXT }) if (plat::exists((n + e).c_str())) parts += e; if (parts.empty() && gh_dsk_of(n, p + ".dsk")) parts = ".dsk"; }   /* the mark itself was cut off (power loss): it is only made when all is there, so go by what is there */
        const bool ok = gh_pair_commit(p, parts); if (log) gh_log("SAVE finish: %s was complete, put in place %s", n.c_str(), ok ? "OK" : "FAIL"); return; }
    for (const char * e : { "", GH_PAIR_EXT, ".okt" }) if (plat::exists((n + e).c_str())) { const bool ok = plat::remove_file(n + e); if (log) gh_log("SAVE finish: %s%s belongs to a save that was cut off, dropped %s (the earlier save was not touched)", n.c_str(), e, ok ? "OK" : "FAIL"); }
}
static void gh_pair_drop(const std::string & p) {   /* the slot is being deleted: a save that waits must not come back into it. The mark goes first */
    std::lock_guard<std::mutex> lk(gh_pair_mx); for (const char * e : { ".ok", ".okt", "", GH_PAIR_EXT }) plat::remove_file(p + ".new" + e);
}
static void gh_pair_finish(const std::string & p, bool log) {   /* log=false: called from the slot worker thread, which does not wait. Loading waits */
    if (log) { std::lock_guard<std::mutex> lk(gh_pair_mx); gh_pair_finish_(p, true); return; }
    std::unique_lock<std::mutex> lk(gh_pair_mx, std::try_to_lock); if (lk.owns_lock()) gh_pair_finish_(p, log);
}
/* A save that an older version left torn: the state and its disks are not of one save. If a neighbour fits, that one can be used. Nothing of the player's is moved: the torn files stay where they are
 * and a copy of the state is put aside as <state>.torn, because the next save goes over it. */
static bool gh_pair_back(const std::string & p, std::string & st, std::string & dsk) {
    const std::string S[3] = { p, p + ".bak", p + ".bak" }, D[3] = { p + ".dsk.bak", p + ".dsk", p + ".dsk.bak" }; int w = -1; for (int i = 0; i < 3 && w < 0; i++) if (gh_dsk_of(S[i], D[i])) w = i;
    if (w < 0) return false; st = S[w]; dsk = D[w];
    std::string t = p + ".torn"; bool have = false; for (int i = 2; plat::exists(t.c_str()) && i < 100; i++) { if (gh_state_tailcrc(t) == gh_state_tailcrc(p)) { have = true; break; } t = p + ".torn" + std::to_string(i); }
    const bool kept = have || plat::copy_file(p, t, true); gh_log("LOAD torn save: %s, using %s with %s (copy %s %s)", p.c_str(), st.c_str(), dsk.c_str(), t.c_str(), have ? "already there" : kept ? "made" : "FAILED"); return true;
}
static bool gh_do_save_(const std::string & path, bool test_extract); static bool gh_save_new_(const std::string & path, bool test_extract); static bool gh_save_put_(const std::string & path); static std::string gh_slot_file(int slot); static bool gh_copy_keep_time(const std::string & a, const std::string & b);
static bool gh_do_save(const std::string & path, bool test_extract) {
    if (gh_w98_nosave("SAVE")) return false;
    if (gh_w98_on()) gh_log("w98: save, disk quiet for %u ms", gh_w98_idle0 ? SDL_GetTicks() - gh_w98_idle0 : 0u);
    { const size_t sl = path.find_last_of("\\/"); if (sl != std::string::npos && sl > 0) plat::mkdir(path.substr(0, sl).c_str()); }   /* K-411: the folder of the slot may not be there yet (a file started directly) */
    if (kh88_active) return gh_do_save_(path, test_extract);   /* 88: the state is in .kh88, which is replaced in one step */
    std::lock_guard<std::mutex> lk(gh_pair_mx); return gh_save_new_(path, test_extract) && gh_save_put_(path);
}
static bool gh_save_new_(const std::string & path, bool test_extract) {   /* first half: everything is written as <state>.new; the save that is there is not touched. gh_pair_mx is held */
    gh_pair_finish_(path, true); const std::string n = path + ".new";
    if (!plat::absent(n + ".ok")) { gh_log("SAVE refused: the save before this one is still waiting to be put in place (%s.ok)", n.c_str()); return false; }   /* else the old mark would vouch for a half new save */
    if (gh_do_save_(n, test_extract)) return true;
    for (const char * e : { "", GH_PAIR_EXT }) plat::remove_file(n + e); return false;
}
static bool gh_save_put_(const std::string & path) {   /* second half: the new files take their places */
    const std::string n = path + ".new"; bool ok = true;
    { gh_pair_stop(2); std::string parts = "KHOK1"; for (const char * e : { GH_PAIR_EXT }) if (plat::exists((n + e).c_str())) parts += std::string(" ") + e; parts += " \n";
        const std::string t = n + ".okt"; FILE * f = fopen(t.c_str(), "wb"); ok = f && fwrite(parts.data(), 1, parts.size(), f) == parts.size(); if (f && fclose(f) != 0) ok = false; if (ok) ok = plat::replace_file(t, n + ".ok"); if (!ok) plat::remove_file(t);
        if (ok) { gh_pair_stop(3); ok = gh_pair_commit(path, parts); gh_log("SAVE commit %s%s %s", path.c_str(), parts.substr(5, parts.size() - 6).c_str(), ok ? "OK" : "FAIL (will be finished later)"); return ok; } }
    for (const char * e : { "", GH_PAIR_EXT }) plat::remove_file(n + e); return false;
}
static bool gh_do_save_(const std::string & path, bool test_extract) {
    gh_state_diag("before-save");
    std::vector<uint8_t> th;
    if (!gApp.fb.empty()) gh_png_mem(gApp.fb.data(), gApp.fbw, gApp.fbh, th);
    std::string err; const bool had_ = plat::exists(path.c_str());
    bool ok = PC98_SaveState_ToFile(path.c_str(), gApp.disks, err, &th);
    gh_log("SAVE %s -> %s %s (THMB %u bytes)", path.c_str(), ok ? "OK" : "FAIL", err.c_str(), (unsigned)th.size());
    bool pair_ = true; if (ok && kh88_active) { pair_ = kh88_state_save(path); gh_log("SAVE-KH88 %s -> %s", path.c_str(), pair_ ? "OK" : "FAIL"); }	/* K-359: companion file only; PC-98 state bytes unchanged */
    if (ok && gApp.dosgame) pair_ = gh_dos_pair_save(path);   /* K-409 */
    if (ok && !kh88_active) gh_pair_stop(1);
    size_t zb = 0; if (ok && pair_ && !kh88_active) { zb = gh_dsk_save(path); if (zb == GH_DSK_FAIL) { zb = 0; pair_ = false; } }
    if (ok && !pair_) {   /* K-409: the state was written but its pair was not (disk full ...). A state without its own pair is refused later, so put the previous save back and say that this one failed. */
        const bool back_ = had_ && plat::exists((path + ".bak").c_str()) && plat::replace_file(path + ".bak", path); if (!had_) plat::remove_file(path.c_str());
        gh_log("SAVE pair FAIL %s: %s", path.c_str(), back_ ? "previous save put back" : had_ ? "previous save could not be put back" : "new state removed"); ok = false; }
    if (ok) { plat::FileInfo fi; unsigned long sb = plat::stat_file(path, fi) ? (unsigned long)fi.size_lo : 0ul; gh_log("SAVE-SIZE state=%lu dsk=%zu total=%lu bytes", sb, zb, sb + (unsigned long)zb); }
    gh_state_diag("after-save");
    if (ok) {
        std::vector<uint8_t> back; std::string e2;
        bool r = PC98_SaveState_ReadThumb(path.c_str(), back, e2);
        gh_log("THUMB readback %s size=%u same=%d %s", r ? "OK" : "FAIL", (unsigned)back.size(), (int)(back == th), e2.c_str());
        if (test_extract && r && !back.empty()) {
            std::string tp = gApp.outdir + "\\thumb_extracted_" + gApp.prof_.id + ".png";
            FILE * f = fopen(tp.c_str(), "wb"); if (f) { fwrite(back.data(), 1, back.size(), f); fclose(f); }
        }
    }
    return ok;
}
/* t799 + K-384: 상태 로드 전에 .dsk 머리의 디스크 이름을 읽어 저장 당시 디스크로 맞춘다 — 코어의 disk image mismatch 검사 통과용.
 * K-384: 비어 있던 드라이브도, 그 파일이 이미지 폴더나 작업 사본 폴더에 실제로 있을 때만 꽂는다. 이름·드라이브 차례를 저장 때와 같게
 * gApp.disks·disk_ix를 드라이브 순으로 맞춘다. 파일이 없으면 꽂지 않고 한 줄만 남긴다(묻는 창·오류 창 없음). 더 꽂은 것은 불러오기가 실패하면 도로 뺀다. */
static std::vector<int> g_dsk_added_;
static std::vector<std::pair<int, std::string>> g_dsk_swapped_;   /* K-385: 바꿔 끼운 드라이브 -> 앞 디스크명 */
static std::vector<Pc98StateDisk> g_dsk_disks_bak_;
static int g_dsk_ix_bak_[4] = { -1, -1, -1, -1 };
static void gh_dsk_preattach_rollback(void);   /* K-385: 도중 멈춤·불러오기 실패 공용 되돌리기 */
static bool gh_dsk_file_present(const std::string & nm) {
    const std::string bn = gh_bn_(nm);
    for (const std::string & dir : { gApp.imgdir, gh_disk_dir() }) {
        plat::FileInfo fi;
        if (plat::stat_file(dir + "\\" + bn, fi) && fi.size_lo > 0) return true;
    }
    return false;
}
static void gh_dsk_preattach(const std::string & sp, const std::string & dsk) {   /* dsk empty: the one next to the state */
    g_dsk_added_.clear(); g_dsk_swapped_.clear();
    std::string dp = dsk.empty() ? sp + ".dsk" : dsk; FILE * f = fopen(dp.c_str(), "rb"); if (!f) return;
    std::vector<uint8_t> b; { std::vector<uint8_t> t(1 << 20); for (;;) { size_t n = fread(t.data(), 1, t.size(), f); if (!n) break; b.insert(b.end(), t.begin(), t.begin() + n); } } fclose(f);
    if (b.size() < 20 || memcmp(b.data(), "G98D", 4) != 0 || gh_dg32(&b[b.size() - 4]) != gh_crc(b.data(), b.size() - 4)) return;
    if (gh_dg32(&b[8]) != gh_state_tailcrc(sp)) return;
    struct Ent { uint32_t d; std::string nm; };
    std::vector<Ent> ents;
    uint32_t cnt = gh_dg32(&b[12]); size_t pos = 16, end = b.size() - 4;
    for (uint32_t k = 0; k < cnt; k++) {
        if (pos + 6 > end) break; uint32_t d = gh_dg32(&b[pos]); pos += 4; size_t nl = (size_t)b[pos] | ((size_t)b[pos + 1] << 8); pos += 2;
        if (pos + nl + 16 > end) break; std::string nm((const char *)&b[pos], nl); pos += nl; uint64_t zs = gh_dg64(&b[pos + 8]); pos += 16;
        if (pos + zs > end) break;
        if (d < 4) ents.push_back({ d, nm });
        pos += (size_t)zs;
    }
    if (ents.empty()) return;
    for (auto & e : ents) {   /* K-386: C·D에 이미 다른 하드가 꽂혀 있으면 아무것도 건드리지 않고 거절한다 (바꿔 끼우면 하던 게임의 하드가 바뀐다) */
        if (e.d >= 2 && gApp.disk_fh[e.d] && gh_bn_(gApp.disk_nm[e.d]) != gh_bn_(e.nm)) { gh_log("DSK preattach drive %u %s: 다른 하드(%s)가 꽂혀 있어 거절 (K-386)", e.d, gh_bn_(e.nm).c_str(), gh_bn_(gApp.disk_nm[e.d]).c_str()); return; }
    }
    g_dsk_disks_bak_ = gApp.disks;
    for (int i = 0; i < 4; i++) g_dsk_ix_bak_[i] = gApp.disk_ix[i];
    for (auto & e : ents) {
        const int d = (int)e.d;
        const std::string bn = gh_bn_(e.nm);
        if (gApp.disk_fh[d] && gh_bn_(gApp.disk_nm[d]) == bn) continue;
        if (!gh_dsk_file_present(e.nm)) { gh_log("DSK preattach drive %u %s: 파일 없음 (꽂지 않음, 지금까지 꽂은 것도 되돌림)", d, bn.c_str()); gh_dsk_preattach_rollback(); return; }   /* K-385 */
        const bool was_empty = gApp.disk_fh[d] == NULL;
        const std::string old_nm = gApp.disk_nm[d];
        bool ok = gh_attach(d, bn.c_str(), true);
        gh_log("DSK preattach drive %u %s %s (K-384: saved disk attach before state load)", d, bn.c_str(), ok ? "OK" : "FAIL");
        if (!ok) { gh_dsk_preattach_rollback(); return; }
        if (was_empty) g_dsk_added_.push_back(d);
        else g_dsk_swapped_.push_back({ d, old_nm });
    }
    /* 저장 때 차례대로 gApp.disks를 다시 세운다 (드라이브 순) */
    std::vector<Pc98StateDisk> nd;
    for (auto & e : ents) {
        const int d = (int)e.d;
        if (gApp.disk_ix[d] < 0 || gApp.disk_ix[d] >= (int)gApp.disks.size()) { gh_dsk_preattach_rollback(); return; }
        nd.push_back(gApp.disks[gApp.disk_ix[d]]);
    }
    if (nd.size() != ents.size()) { gh_dsk_preattach_rollback(); return; }
    gApp.disks = nd;
    for (int i = 0; i < 4; i++) gApp.disk_ix[i] = -1;
    for (size_t i = 0; i < ents.size(); i++) gApp.disk_ix[ents[i].d] = (int)i;
}
static void gh_dsk_preattach_rollback(void) {   /* K-384 + K-385: 더 꽂은 것은 빼고, 바꿔 끼운 것은 앞 디스크로 되돌린 뒤 목록을 원래대로 */
    for (int d : g_dsk_added_) {
        if (d < 0 || d >= 4) continue;
        if (d >= 2) IDE_Hard_Disk_Detach(d);
        if (imageDiskList[d]) { imageDiskList[d]->Release(); imageDiskList[d] = NULL; }
        if (gApp.disk_fh[d]) { fclose(gApp.disk_fh[d]); gApp.disk_fh[d] = NULL; }
        gApp.disk_nm[d].clear(); gApp.disk_wp[d].clear();
    }
    for (auto & sw : g_dsk_swapped_) gh_attach(sw.first, gh_bn_(sw.second).c_str(), true);
    if (!g_dsk_added_.empty() || !g_dsk_swapped_.empty()) { gApp.disks = g_dsk_disks_bak_; for (int i = 0; i < 4; i++) gApp.disk_ix[i] = g_dsk_ix_bak_[i]; }
    g_dsk_added_.clear(); g_dsk_swapped_.clear();
}
/* zz5 M13 (#4972): 로드 뒤 보드 재연결·바깥 설정 재적용용 전방선언(정의는 아래 gh_apply_volume/gh_apply_settings) */
extern "C" void fmboard_bind(void);
extern "C" void kh_avs_after_load(void);   /* K-402: pc98_fm_K127.cpp */
void kh_ide_after_load(void);   /* K-408: ide_K118.cpp */
static void gh_apply_volume(const ui::Settings & s);
/* K-348: 메뉴에서 바꾼 값은 0.6초 안에 settings.ini 에 적는다(전에는 게임 시작·정상 종료 때만 → 「저장함」 이 떠도 앱이 정리되면 사라짐). */
static void gh_set_flush(ui::Ui & U) {
    static unsigned t0 = 0; if (!U.dirty || gApp.headless) { t0 = 0; return; }
    const unsigned now = SDL_GetTicks(); if (!t0) { t0 = now ? now : 1; return; }
    if (now - t0 < 600u) return;
    t0 = 0; ui::settings_save(U, gApp.cfgpath); U.dirty = false; U.save_now = false; gh_log("K348 settings flush scr=%d", (int)U.scr);
}
static void gh_apply_settings(const ui::Settings & s, bool vol);
static std::string g_load_why_;   /* K-409: 불러오기를 거절한 까닭. 비면 보통 실패 글 */
static std::string gh_load_fail_msg(const char * def) { std::string s = g_load_why_.empty() ? std::string(def) : g_load_why_; return s; }
static std::set<std::string> g_auto_refused_;   /* K-409: 이번에 켠 동안 못 불러온 자동 칸. 나갈 때 덮기 앞에 남겨 둔다 */
static bool gh_do_load_(const std::string & path);
static std::set<std::string> g_auto_own_;   /* K-421: automatic saves that belong to this run (a save of that game was opened, or it was written by this run), by name of the slot; see gh_auto_older */
static bool gh_is_autoslot(const std::string & p) { static const std::string e = "\\auto.g98s"; return p.size() > e.size() && p.compare(p.size() - e.size(), e.size(), e) == 0; }
/* K-413: put the kept place (written as <before>.new) into its slot after a load.
 * before.g98s = just before the last load. before2.g98s = the place before that one: opening the same save again and again (a boss) must not push out the place the player really wants back, so it is replaced only when it is more than an hour old.
 * A failed load may have changed half of the machine: the kept place is then the only good copy, so it is put there too. */
static void gh_before_put(const std::string & bf, const std::string & opened, bool loaded) {
    std::lock_guard<std::mutex> lk(gh_pair_mx); const std::string b2 = bf.substr(0, bf.size() - 5) + "2.g98s"; std::string to = bf; bool put = false;
    if (!loaded && opened == bf) {   /* the slot being opened stays as it is */
        to = b2; bool mv = true; gh_pair_finish_(b2, true); for (const char * e : { GH_PAIR_EXT, "" }) if (plat::exists((bf + ".new" + e).c_str()) && !plat::replace_file(bf + ".new" + e, b2 + ".new" + e)) mv = false; put = mv && gh_save_put_(b2);
    } else {
        plat::FileInfo f1, f2; const bool h1 = plat::stat_file(bf, f1), h2 = plat::stat_file(b2, f2);
        if (h1 && (opened == b2 ? loaded : !h2 || f1.mtime_ft > f2.mtime_ft + 36000000000ull)) {   /* copied, not moved: cut off at any moment one of the two is whole */
            gh_pair_finish_(b2, true); bool cp = true; for (const char * e : { GH_PAIR_EXT, "" }) if (plat::exists((bf + e).c_str()) && !gh_copy_keep_time(bf + e, b2 + ".new" + e)) cp = false;
            if (cp) cp = gh_save_put_(b2); else for (const char * e : { "", GH_PAIR_EXT }) plat::remove_file(b2 + ".new" + e); gh_log("BEFORE older place -> %s %s", b2.c_str(), cp ? "OK" : "FAIL"); }
        put = gh_save_put_(bf); }
    gh_log("BEFORE put %s %s (load %s)", to.c_str(), put ? "OK" : "FAIL", loaded ? "OK" : "FAIL");
    const char * m = put ? loaded ? "before_kept" : "before_halt" : "before_lost";
    if (loaded && put && !gApp.note.empty() && gApp.note_until) return;   /* something else to say is more important */
    gApp.note = phr_(m); gApp.note_until = SDL_GetTicks() + (put ? 9000u : 15000u);
}
static void gh_font_after_load();   /* main_core.h, K-420 */
static bool gh_do_load(const std::string & path) {
    if (gh_w98_defer(path)) return true;
    const bool ok = gh_do_load_(path); if (ok && gApp.cur_game >= 0 && gApp.cur_game < (int)gApp.ui_.games.size()) g_auto_own_.insert(gh_slot_n(gApp.cur_game, 0));
    if (gh_is_autoslot(path)) { if (ok) g_auto_refused_.erase(path); else if (plat::exists(path.c_str())) { g_auto_refused_.insert(path); gh_log("AUTOKEEP mark: %s could not be loaded, will be kept before the next autosave", path.c_str()); } }
    return ok;
}
static bool gh_do_load_(const std::string & path) {
    gh_state_diag("before-load"); g_load_why_.clear(); if (!kh88_active) gh_pair_finish(path, true);
    if (gApp.dosgame) { std::string w_; const int c_ = gh_dos_pair_check(path, w_);
        if (c_ == 3) { g_load_why_ = std::string(phr_("dsk_bad")) + "\n" + phr_("dos_state_keep"); return false; }
        if (c_ == 2) { g_load_why_ = std::string(phr_("dos_state_changed")) + " (" + aw::base_of(w_) + ")\n" + phr_("dos_state_keep"); return false; }
        if (c_ == 1) { gApp.note = phr_("dos_state_time"); gApp.note_until = SDL_GetTicks() + 8000u; } }
    if (kh88_active) {	/* K-359: 88 save <-> PC-98 save cross-load is refused both ways */
        if (!kh88_state_check(path)) { gh_log("LOAD-KH88 reject: no valid kh88 companion for %s", path.c_str()); gh_osd(phr_("PC-88 저장 상태가 아닙니다"), 3000); return false; }
    } else if (kh88_companion_exists(path)) {
        gh_log("LOAD-KH88 reject: pc88 save loaded in PC-98 mode %s", path.c_str()); gh_osd(phr_("PC-88 저장 상태는 PC-98 작품에서 불러올 수 없습니다"), 3000); return false;
    }
    int dc_ = 0; if (!kh88_active) dc_ = gh_dsk_check(path);
    std::string sf_ = path, df_;   /* the state file that is read, and its disks */
    if (dc_ == 2 && gh_pair_back(path, sf_, df_)) { dc_ = gh_dsk_check(sf_, df_); if (dc_ == 1) { gApp.note = phr_("dsk_prev"); gApp.note_until = SDL_GetTicks() + 12000u; } }
    if (dc_ == 2) { g_load_why_ = std::string(phr_("dsk_bad")) + "\n" + phr_("dos_state_keep"); return false; }   /* K-409 */
    {   /* K-416: a file was put into a disk and no state was opened since. 「이어하기」 (the menu, a frontend, start-with-resume) would take the disk back and the file with it: refuse once and say so, the game then starts with the new disk */
        const std::string mk_ = gh_disk_dir() + "\\_put\\mark"; if (!kh88_active && plat::exists(mk_.c_str())) { const bool df_ = dc_ == 1 && gh_dsk_differs(); plat::remove_file(mk_.c_str()); if (df_) { gh_log("DFPUT mark: load refused once"); g_load_why_ = phr_("dfp_keep"); return false; } } }
    std::string bf_;   /* K-413: the place left by this load, kept as 「불러오기 전」. Written now, put in place only when the load worked: that slot itself may be the one being opened */
    if (!kh88_active && dc_ == 1 && gh_dsk_differs()) {
        const unsigned t0_ = SDL_GetTicks(); static unsigned fail_ = 0; bf_ = path; const size_t q_ = bf_.find_last_of("\\/"); bf_ = (gApp.cur_game >= 0 && gApp.cur_game < (int)gApp.ui_.games.size()) ? gh_slot_n(gApp.cur_game, 5) : (q_ == std::string::npos ? std::string() : bf_.substr(0, q_ + 1)) + gh_slot_file(5);
        { const size_t s_ = bf_.find_last_of("\\/"); if (s_ != std::string::npos) plat::mkdir(bf_.substr(0, s_).c_str()); }
        std::vector<uint8_t> hold_; hold_.swap(g_dsk_buf_); bool w_; { std::lock_guard<std::mutex> lk(gh_pair_mx); w_ = gh_save_new_(bf_, false); } hold_.swap(g_dsk_buf_);
        gh_log("BEFORE keep %s %s %u ms", bf_.c_str(), w_ ? "OK" : "FAIL", SDL_GetTicks() - t0_);
        if (!w_) { bf_.clear(); if (!fail_ || SDL_GetTicks() - fail_ > 20000u) { fail_ = SDL_GetTicks(); if (!fail_) fail_ = 1; g_load_why_ = phr_("before_fail"); return false; } }   /* the second try opens it anyway */
    }
    if (!kh88_active) gh_dsk_preattach(sf_, df_);
    std::string err;
    bool ok;
    if (kh88_active) {	/* K-359: the PC-98 guest is asleep (sti;hlt;jmp) — restoring its saved state only risks the resume crash seen in tests; the 88 engine state below is the real payload. The .g98s file is still written/read in the same format. */
        FILE * vf_ = fopen(path.c_str(), "rb"); ok = vf_ != NULL; if (vf_) fclose(vf_);
        if (!ok) err = "state file missing";
        gh_log("LOAD-KH88 skip guest restore (sleeping guest), file %s", ok ? "OK" : "MISSING");
    } else ok = PC98_SaveState_FromFile(sf_.c_str(), gApp.disks, err);
    if (ok && !IS_PC98_ARCH) { void PAGING_ClearTLB(void); PAGING_ClearTLB(); vga.draw.width = 0; VGA_SetupHandlers(); VGA_SetupDrawing(0); }   /* IBM PC: the loaded vga.draw already holds the saved size, so VGA_SetupDrawing sees "no change" and never tells the host the new picture size. Forget the size once. */
    gh_log("LOAD %s <- %s %s", path.c_str(), ok ? "OK" : "FAIL", err.c_str());
    if (!bf_.empty()) gh_before_put(bf_, path, ok);
    if (!kh88_active) { if (ok) { g_dsk_added_.clear(); g_dsk_swapped_.clear(); } else gh_dsk_preattach_rollback(); }   /* K-384 + K-385 */
    if (ok) {   /* zz5 M13 (#4972): v3 로더는 보드·레지스터를 저장값으로 덮지만 I/O 바인딩·바깥 볼륨/설정은 안 건드림 → 저장 보드 기준 재연결 + 현재 설정 재적용 */
        fmboard_bind(); gh_log("LOAD-POST fmboard_bind");
        gh_font_after_load();
        if (!kh88_active) kh_avs_after_load();   /* K-402: 이어한 뒤에도 음성 드라이버를 계속 대신한다 (폴리스너츠가 다음 음성에서 멈추던 것) */
        if (!kh88_active) kh_ide_after_load();   /* K-408: CD 가 도는 순간에 이어하면 드라이브가 영영 「바쁨」 이던 것 */
        const ui::Settings es_ = gApp.ui_.effective(gApp.cur_game); gh_apply_volume(es_); gh_apply_settings(es_, false); gh_log("LOAD-POST apply volume+settings");
    }
    if (ok && kh88_active) { bool ok88 = kh88_state_apply(path); gh_log("LOAD-KH88 %s", ok88 ? "OK" : "FAIL"); if (!ok88) { gh_osd(phr_("PC-88 상태 복원에 실패했습니다"), 3000); return false; } }
    if (ok && !kh88_active) { bool dk = gh_dsk_load(path); gh_ibm_reopen(); gh_log("LOAD-DSK %s", dk ? "OK" : "SKIP/FAIL"); if (!dk) { gApp.note = phr_("dsk_half"); gApp.note_until = SDL_GetTicks() + 15000u; } }
    { std::vector<uint8_t> e_; g_dsk_buf_.swap(e_); }
    pwr::to_hum();   /* B: load cancels seq */
    gh_state_diag("after-load");
    gApp.next_key = (unsigned)gApp.prof_.keys.size();   /* 자동 키 중단: 저장 시점 이후는 상태 그대로 */
    gApp.pic0 = PIC_Ticks;
    kha_ld_diag("load");
    return ok;
}
/* K-411: a file started directly (from a frontend, not registered) has two names: prof_.id (the file name, where its disk copy is) and the list id "direct-...", which the menu uses for its slots.
 * The quick key wrote under the first and the menu looked under the second. Now everything is written under the list id. Saves made before stay where they are: they are only read.
 *   old_id  = the list id older versions made. Two files of one folder could get the same one (letters other than a-z 0-9 were dropped), so a save there is taken only when its disks have this file's name.
 *   file_id = the folder of the old quick saves. */
struct GhOldPlace { std::string old_id, file_id; };
static std::map<std::string, GhOldPlace> g_old_place; static std::mutex g_old_place_mx;   /* the slot worker reads it too */
static void gh_old_place(const std::string & id, const std::string & old_id, const std::string & file_id) { std::lock_guard<std::mutex> lk(g_old_place_mx); GhOldPlace o; o.old_id = old_id; o.file_id = file_id; g_old_place[id] = o; }
static int gh_dsk_has(const std::string & dsk, const std::string & nm) {   /* 1 a disk of this name is in it · 0 it is of another file · -1 it cannot be told */
    FILE * f = fopen(dsk.c_str(), "rb"); if (!f) return -1; uint8_t h[16]; bool told = false, has = false;
    if (fread(h, 1, 16, f) == 16 && memcmp(h, "G98D", 4) == 0) for (uint32_t k = 0, n = gh_dg32(h + 12); k < n && k < 64; k++) { uint8_t e[6], z[16]; if (fread(e, 1, 6, f) != 6) break;
        std::string s((size_t)e[4] | ((size_t)e[5] << 8), '\0'); if (s.empty() || fread(&s[0], 1, s.size(), f) != s.size() || fread(z, 1, 16, f) != 16) break;
        const size_t q = s.find_last_of("\\/"); if (q != std::string::npos) s = s.substr(q + 1); told = true; if (s == nm) { has = true; break; } if (fseek(f, (long)gh_dg64(z + 8), SEEK_CUR) != 0) break; }
    fclose(f); return has ? 1 : told ? 0 : -1;
}
static std::string gh_slot_file(int slot) { char b[32]; if (slot == 0) return "auto.g98s"; if (slot == 1) return "quick.g98s"; if (slot == 5) return "before.g98s"; if (slot == 6) return "before2.g98s"; /* K-413 */ snprintf(b, sizeof b, "slot%02d.g98s", slot > 6 ? slot - 3 : slot - 1); return b; }
/* whose is the state in the old list place? 1 ours · 0 of another file · -1 cannot be told (PC-98: loading still refuses it when the disks differ) · -2 cannot be told and loading would not notice either (PC-88, DOS): not shown */
static int gh_old_owner(const std::string & q, const std::string & file_id) {
    if (plat::exists((q + ".kh88").c_str()) || plat::exists((q + ".dos").c_str()) || plat::exists((q + ".kx68").c_str())) return -2;
    std::string x = file_id.size() > 4 ? file_id.substr(file_id.size() - 4) : std::string(); for (auto & c : x) if (c >= 'A' && c <= 'Z') c = (char)(c + 32);
    static const char * const raw[] = { ".hdi", ".hdn", ".nhd", ".thd", ".vhd", ".fdi", ".d88", ".d98", ".88d", ".98d", ".d77", ".xdf", ".hdm", ".dup", ".2hd", ".tfd", ".fdd", ".nfd", ".img", ".ima", ".fim", ".flp" }; bool one = false; for (const char * e : raw) if (x == e) one = true;
    if (!one) return -1;   /* zip, m3u, cue, ccd and so on: the disks have other names than the file that was started */
    return gh_dsk_has(q + ".dsk", file_id);
}
/* the file to READ for a slot: the new place when something is there (dates are not asked: copying a folder changes them), else the newer of the old places. Writing always uses gh_slot_n / gh_slot_path */
static std::string gh_slot_read(const std::string & savedir, const std::string & id, int slot, bool * unsure = NULL) {
    if (unsure) *unsure = false; const std::string fn = "\\" + gh_slot_file(slot), p = savedir + "\\" + id + fn; if (id.compare(0, 7, "direct-") != 0) return p;
    GhOldPlace o; { std::lock_guard<std::mutex> lk(g_old_place_mx); auto it = g_old_place.find(id); if (it == g_old_place.end()) return p; o = it->second; }
    if (!plat::absent(p) || !plat::absent(p + ".new.ok")) return p;
    std::string best; unsigned long long bt = 0; plat::FileInfo fi;
    if (!o.old_id.empty() && o.old_id != id) { const std::string q = savedir + "\\" + o.old_id + fn; if (plat::stat_file(q, fi)) { const int w = gh_old_owner(q, o.file_id); if (w == 1 || w == -1) { best = q; bt = fi.mtime_ft; if (unsure) *unsure = w != 1; } } }
    if (slot == 1 && !o.file_id.empty()) { const std::string q = savedir + "\\" + o.file_id + fn; if (plat::stat_file(q, fi) && (best.empty() || fi.mtime_ft > bt)) { best = q; if (unsure) *unsure = false; } }
    return best.empty() ? p : best;
}
/* a save in the old place that is not shown because nobody can tell whose it is: say once that the file is still there (until this game has a save of its own) */
static void gh_old_hidden_note(const std::string & savedir, const std::string & id) {
    GhOldPlace o; { std::lock_guard<std::mutex> lk(g_old_place_mx); auto it = g_old_place.find(id); if (it == g_old_place.end()) return; o = it->second; } if (o.old_id.empty() || o.old_id == id) return;
    bool own = false, hid = false; for (int i = 0; i < 5; i++) { if (plat::exists((savedir + "\\" + id + "\\" + gh_slot_file(i)).c_str())) own = true; const std::string q = savedir + "\\" + o.old_id + "\\" + gh_slot_file(i); if (plat::exists(q.c_str()) && gh_old_owner(q, o.file_id) == -2) { hid = true; gh_log("OLDPLACE not shown, owner unknown: %s", q.c_str()); } }
    if (hid && !own) { gApp.note = phr_("oldsave_hidden"); gApp.note_until = SDL_GetTicks() + 15000u; }
}
static std::string gh_slot_path(bool load = false) {   /* 1b: F5/F9·화면 버튼 = 퀵 슬롯 */
    plat::mkdir((gApp.savedir).c_str());
    std::string id = gApp.prof_.id;
    if (gApp.cur_game >= 0 && gApp.cur_game < (int)gApp.ui_.games.size() && gApp.ui_.games[gApp.cur_game].id.compare(0, 7, "direct-") == 0) { id = gApp.ui_.games[gApp.cur_game].id; if (load) return gh_slot_read(gApp.savedir, id, 1); }
    std::string d = gApp.savedir + "\\" + id; plat::mkdir(d.c_str());
    return d + "\\quick.g98s";
}
/* ===================================================================== r012: 설정 적용·배속·키보드·화면 게시·게임 중 메뉴·부팅 연출 */
static std::string gh_slot_n(int gi, int slot /*1b: 0 자동 · 1 퀵 · 2~4 일반 1~3 (옛 slot01~03 = 일반 1~3 그대로, 옛 04~08 은 숨김)*/) {
    return gApp.savedir + "\\" + gApp.ui_.games[gi].id + "\\" + gh_slot_file(slot);
}
static std::string gh_slot_r(int gi, int slot) { return gh_slot_read(gApp.savedir, gApp.ui_.games[gi].id, slot); }   /* K-411: the one to read or delete */
#if !defined(_WIN32)
#include <utime.h>
#endif
static bool gh_copy_keep_time(const std::string & a, const std::string & b) {   /* 고친 때까지 같게: 「마지막 저장」 고르기가 이 사본을 새것으로 보지 않게 */
    const std::string t = b + ".tmp"; if (!plat::copy_file(a, t, false)) { plat::remove_file(t.c_str()); return false; }
#if !defined(_WIN32)
    struct stat st; if (stat(a.c_str(), &st) == 0) { struct utimbuf ub; ub.actime = st.st_mtime; ub.modtime = st.st_mtime; std::string tp = t; for (auto & ch : tp) if (ch == '\\') ch = '/'; utime(tp.c_str(), &ub); }
#endif
    if (plat::exists(b.c_str())) { plat::remove_file(t.c_str()); return false; }
    return plat::move_file(t, b);
}
/* K-409: 이어하기를 거절당한 자동 저장을 나갈 때의 자동 저장이 덮던 것. 덮기 앞에 상태와 짝을 빈 일반 칸(없으면 auto_keepN)에 베껴 둔다. false = 못 베낌(덮지 말 것) */
static bool gh_autokeep(const std::string & au) {
    if (!g_auto_refused_.count(au)) return true;
    if (!plat::exists(au.c_str())) { g_auto_refused_.erase(au); return true; }
    std::string to; for (int s = 2; s < 5 && to.empty(); s++) { const std::string p = gh_slot_n(gApp.cur_game, s); if (!plat::exists(p.c_str())) to = p; }
    for (int n = 1; n < 100 && to.empty(); n++) { const std::string p = au.substr(0, au.size() - 5) + "_keep" + std::to_string(n) + ".g98s"; if (!plat::exists(p.c_str())) to = p; }
    if (to.empty()) { gApp.note = phr_("autokeep_fail"); gApp.note_until = SDL_GetTicks() + 15000u; return false; }
    static const char * const ext[] = { ".dsk", ".kh88", ".dos", "" }; bool ok = true;   /* 상태는 마지막에: 짝이 덜 온 칸이 보이지 않게 */
    for (const char * x : ext) { if (!plat::exists((au + x).c_str())) { if (*x) plat::remove_file((to + x).c_str()); continue; } if (*x) plat::remove_file((to + x).c_str()); if (!gh_copy_keep_time(au + x, to + x)) { ok = false; break; } }
    if (ok) g_auto_refused_.erase(au);
    {   /* 나간 뒤 메뉴에서 어디에 두었는지 알린다 */
        std::string m = phr_(!ok ? "autokeep_fail" : to.find("\\slot0") != std::string::npos ? "autokeep_slot" : "autokeep_full"); const size_t q = m.find("{S}");
        if (q != std::string::npos) { std::string nm = phr_("일반 "); if (m.compare(0, 3, "\xE9\x96\x8B") == 0) while (!nm.empty() && nm.back() == ' ') nm.pop_back();   /* 일본어는 붙여 쓴다(빈칸에서 줄이 갈라지지 않게) */ m.replace(q, 3, nm + to[to.size() - 6]); }
        gApp.note = m; gApp.note_until = SDL_GetTicks() + 15000u; }
    gh_log("AUTOKEEP %s -> %s %s", au.c_str(), to.c_str(), ok ? "OK" : "FAIL"); return ok;
}
/* K-421: the automatic save of an earlier day. Since K-409 leaving with the home button saves too, so a game started afresh (a frontend, or the phone had closed the app) and left at its title screen
 * put the title screen over the place the player really wants back. As long as nothing was opened in this run it is copied into 「불러오기 전」 once before it is saved over, and being taken out of the app (home button, window X) in the first three minutes of play does not save at all.
 * 「메인 메뉴로」 and 「끝내기」 always save: the player was told so. */
static bool gh_auto_older() {
    if (kh88_active || gApp.cur_game < 0 || gApp.cur_game >= (int)gApp.ui_.games.size()) return false; const std::string au = gh_slot_n(gApp.cur_game, 0);
    return !g_auto_own_.count(au) && !g_auto_refused_.count(au) && plat::exists(au.c_str());
}
static bool gh_auto_hold() { return gh_auto_older() && PIC_Ticks - gApp.pon_pic < 180000u; }   /* time of the game itself: a pause or the time in the background does not count */
static bool gh_auto_to_before() {
    const std::string au = gh_slot_n(gApp.cur_game, 0), bf = gh_slot_n(gApp.cur_game, 5), b2 = bf.substr(0, bf.size() - 5) + "2.g98s"; plat::FileInfo f1, f2; const bool h1 = plat::stat_file(bf, f1), h2 = plat::stat_file(b2, f2);
    const bool gone = h1 && h2 && !(f1.mtime_ft > f2.mtime_ft + 36000000000ull);   /* the same rule as gh_before_put: what is in the slot now will not be moved on */
    bool cp = true; { std::lock_guard<std::mutex> lk(gh_pair_mx); gh_pair_finish_(au, true); gh_pair_finish_(bf, true); for (const char * e : { GH_PAIR_EXT, "" }) if (plat::exists((au + e).c_str()) && !gh_copy_keep_time(au + e, bf + ".new" + e)) cp = false; if (!cp) for (const char * e : { "", GH_PAIR_EXT }) plat::remove_file(bf + ".new" + e); }
    if (!cp) { gh_log("AUTO older place could not be kept: no automatic save"); gApp.note = phr_("auto_move_fail"); gApp.note_until = SDL_GetTicks() + 15000u; return false; }
    gApp.note.clear(); gh_before_put(bf, "", true); const bool ok = plat::exists(bf.c_str()) && !plat::exists((bf + ".new").c_str());
    gApp.note = phr_(ok ? "auto_moved" : "auto_move_fail"); if (ok && gone) gApp.note += std::string("\n") + phr_("auto_moved_gone"); gApp.note_until = SDL_GetTicks() + 15000u; gh_log("AUTO older place -> %s %s%s", bf.c_str(), ok ? "OK" : "FAIL", gone ? " (what was there is gone)" : ""); return ok;
}
static void gh_autosave(void) {   /* 1b: 「메인 메뉴로」·「끝내기」 때 자동 슬롯에 저장 */
    if (!gApp.boot_tick || gApp.cur_game < 0 || gApp.cur_game >= (int)gApp.ui_.games.size()) return;
    if (gApp.resume_slot) { gh_log("AUTOSAVE skipped: before resume load (t798 - keeps the pre-load state out of the auto slot)"); return; }
    if (gh_w98_nosave("AUTOSAVE")) return;
    plat::mkdir(gApp.savedir.c_str()); plat::mkdir((gApp.savedir + "\\" + gApp.ui_.games[gApp.cur_game].id).c_str());
    if (gh_auto_older() && !gh_auto_to_before()) return;
    if (!gh_autokeep(gh_slot_n(gApp.cur_game, 0))) { gh_log("AUTOSAVE skipped: refused state could not be kept"); return; }
    bool ok = gh_do_save(gh_slot_n(gApp.cur_game, 0), false); if (ok) g_auto_own_.insert(gh_slot_n(gApp.cur_game, 0)); gh_log("AUTOSAVE %s", ok ? "OK" : "FAIL");
}
/* K-409: leaving without the menu (window X, Alt+F4, the phone's home button) keeps the place too, like 「메인 메뉴로」 and 「끝내기」. Not while the game is still starting: a blank screen must not replace a real save. */
static void gh_autosave_leave(const char * why) {
    static unsigned last_ = 0; const unsigned now = SDL_GetTicks();
    if (gApp.headless || !gApp.boot_tick || gApp.quit || now - gApp.boot_tick < 5000u) { gh_log("AUTOSAVE-LEAVE skipped (%s) up=%u", why, gApp.boot_tick ? now - gApp.boot_tick : 0u); return; }
    if (last_ && now - last_ < 15000u && strncmp(why, "window", 6) != 0) { gh_log("AUTOSAVE-LEAVE skipped (%s): saved %u ms ago", why, now - last_); return; }
    if (gh_auto_hold()) { static bool said_ = false; gh_log("AUTOSAVE-LEAVE held (%s): %u ms of play, the earlier one stays", why, (unsigned)(PIC_Ticks - gApp.pon_pic)); gh_play_commit(); if (!said_) { said_ = true; gApp.note = phr_("auto_held"); gApp.note_until = SDL_GetTicks() + 9000u; } return; }   /* last_ stays: nothing was saved */
    gh_autosave(); last_ = SDL_GetTicks(); if (!last_) last_ = 1; gh_play_commit(); gh_log("AUTOSAVE-LEAVE (%s) %u ms", why, SDL_GetTicks() - now);
}
static void gh_publish(const uint32_t * px, int w, int h) {
#if defined(__ANDROID__)
    /* Android software path (no GL): draw the menu/boot canvas into the 4:3 outer frame; touch/keys come through the normal SDL events */
    if (!gApp.headless && !gApp.use_gl && gApp.ren && gApp.win) {
        static SDL_Texture * mt = NULL; static int mw = 0, mh = 0;
        if (!mt || mw != w || mh != h) { if (mt) SDL_DestroyTexture(mt); mt = SDL_CreateTexture(gApp.ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, w, h); mw = w; mh = h; }
        if (mt) { SDL_UpdateTexture(mt, NULL, px, w * 4); SDL_RenderSetLogicalSize(gApp.ren, w, w * 3 / 4); SDL_RenderClear(gApp.ren); SDL_Rect d; d.x = 0; d.w = w; if (gh_fit_eff() == FIT_1610) { d.h = h; d.y = (w * 3 / 4 - h) / 2; } else { d.y = 0; d.h = w * 3 / 4; } SDL_RenderCopy(gApp.ren, mt, NULL, &d); SDL_RenderPresent(gApp.ren); }
        return;
    }
#endif
    if (gApp.headless || !gApp.use_gl || !gApp.fb_mtx) return;
    SDL_LockMutex(gApp.fb_mtx);
    gApp.pub.assign(px, px + (size_t)w * h); gApp.pub_w = w; gApp.pub_h = h; gApp.pub_new = true; gh_ovl_off();
    SDL_UnlockMutex(gApp.fb_mtx);
}
/* t35 (#270): 볼륨 재배정. 믹서 채널 「PC-98」(FM 보드 전체)은 1.0 고정, BGM 슬라이더 = FM·SSG·리듬 부품 볼륨, SE 슬라이더 = ADPCM·PCM86 부품 볼륨 + 스피커 계열 채널.
   부품 볼륨은 코어 np2 사운드 setter(0~128, 기본 128 = 슬라이더 8/8). 「FM」 채널은 코어에 없어 예전 BGM 슬라이더는 무효였다. */
extern "C" { void opngen_setvol(unsigned vol); void psggen_setvol(unsigned vol); void rhythm_setvol(unsigned vol); void rhythm_update(void * rhy);
              void adpcm_setvol(unsigned vol); void adpcm_update(void * ad); void pcm86gen_setvol(unsigned vol); extern char rhythm[]; extern char adpcm[]; }
extern "C" int kh_fmresp;   /* zz15: 코어 board86.c — FM 보드 응답 0 자동 1 항상 ff 2 상태값 */
static float gh_cda_gain = 1.0f;   /* t831: CD-DA(「CDAUDIO」 채널) 배율 = BGM 슬라이더 */
static void gh_apply_volume(const ui::Settings & s) {
    static const char * const se_names[] = { "SPKR", "PCSPEAKER", "PCM", "SB", NULL };
    static int last_b = -1, last_s = -1, last_v = -1;
    { float wg_ = 1.0f; if (kh_wavdump_volume(&wg_)) { gh_cda_gain = wg_; return; } }   /* t832: 파형 덤프 중에는 슬라이더 대신 볼륨 고정 */
    MixerChannel * m = MIXER_FindChannel("PC-98"); if (m) m->SetVolume(1.0f, 1.0f);
    for (int i = 0; se_names[i]; i++) { MixerChannel * d = MIXER_FindChannel(se_names[i]); if (d) { float v = s.se_gain(); d->SetVolume(v, v); } }
    gh_cda_gain = s.bgm_gain() * (s.vol_cd / 100.0f);   /* M15c: CD = BGM × 통로 게인 (기본 100 = 기존과 동일) */ { MixerChannel * cda = MIXER_FindChannel("CDAUDIO"); if (cda) cda->SetVolume(gh_cda_gain, gh_cda_gain); }   /* 채널은 첫 재생 때 생기므로 gfx_events 가 주기적으로 다시 건다 */   /* t831: CD-DA(오디오 트랙)는 음악 - BGM 슬라이더에 연결(이전엔 어느 슬라이더에도 안 묶였음) */
    unsigned nb = (unsigned)(s.bgm_gain() * 128.0f + 0.5f), ns = (unsigned)(s.se_gain() * 128.0f + 0.5f), nv = (unsigned)(s.vo_gain() * 128.0f + 0.5f);   /* t831: ADPCM·PCM86 은 음성·PCM(vo) 슬라이더 */
    opngen_setvol(nb); psggen_setvol(nb); rhythm_setvol(nb); rhythm_update(rhythm);
    {   /* M15c (#4998): 통로 입구 게인 (섞이기 전, 기본 100 = 기존 동작과 동일) */
      kh_ch_gain_set(KH_CH_FM, s.vol_fm); kh_ch_gain_set(KH_CH_SSG, s.vol_ssg); kh_ch_gain_set(KH_CH_SSGV, s.vol_ssgv);
      kh_ch_gain_set(KH_CH_RHY, s.vol_rhy); kh_ch_gain_set(KH_CH_ADP, s.vol_adp); kh_ch_gain_set(KH_CH_P86, s.vol_p86);
      kh_ch_gain_set(KH_CH_CD, s.vol_cd); kh_fmresp = s.fmresp;
#ifdef KH_USE_FLUIDSYNTH
      kh_midi_vol_set(s.vol_midi);   /* K-011b: K-009 게임별 MIDI 게인 0..100 (기본 100 = 기존과 동일, 양쪽 백엔드) */
      kh_midi_fx_set(s.midi_reverb, s.midi_chorus);   /* K-109: 게임별 리버브/코러스 (기본 2,2 = 기존과 동일, 양쪽 백엔드·munt는 리버브만) */
#if defined(_WIN32)   /* K-173: 외부 장치 선택 전달 (다음 Begin 때 읽음) */
      kh_midi_ext_set_device(s.midi_extdev.c_str());
#endif
      kh_midi_apply_game(s.midi_synth);   /* K-066: 게임별 MIDI 음원 (GM 기본, MT-32/CM-32L은 ROM 있을 때만 전환). K-083: 0/1/2, K-075 잠금 경로 유지. K-173: 3 외부 */
      { /* K-078: MT-32 선택 확인용. 요청값·결과·ROM 폴백 문구·ready — 값이 바뀔 때만 게임 로그 1줄. K-173: 외부 폴백 문구도 같이 */
        static int k78_req = -9, k78_cur = -9, k78_rdy = -9;
        static char k78_note[256] = { 0 };
        static char k78_open[768] = { 0 };
        int cur = kh_midi_current();
        int rdy = kh_midi_ready_sel();
        const char *nn = kh_midi_no_rom_note();
#if defined(_WIN32)   /* K-173 */
        if (!nn) nn = kh_midi_ext_note();
#endif
        char nb[256];
        snprintf(nb, sizeof nb, "%s", nn ? nn : "-");
        if (s.midi_synth != k78_req || cur != k78_cur || rdy != k78_rdy || strcmp(nb, k78_note) != 0) {
          k78_req = s.midi_synth; k78_cur = cur; k78_rdy = rdy;
          snprintf(k78_note, sizeof k78_note, "%s", nb);
          gh_log("K078 apply req=%d cur=%d ready=%d note=%s", s.midi_synth, cur, rdy, nb);
        }
#ifdef KH_USE_MT32
        { const char *oi = kh_mt32_last_open_info();   /* K-078 (나): 열기 성공 요약 게임 로그 복사 */
          if (oi && oi[0] && strcmp(oi, k78_open) != 0) {
            snprintf(k78_open, sizeof k78_open, "%s", oi);
            gh_log("K078 mt32open %s", oi); } }
#endif
      }
#endif
      }   /* CD 실효 게인은 아래 CDAUDIO SetVolume 경로 */
    adpcm_setvol(nv); adpcm_update(adpcm); pcm86gen_setvol(nv);
    if (s.bgm != last_b || s.se != last_s || s.vo != last_v) { last_b = s.bgm; last_s = s.se; last_v = s.vo; gh_log("VOLUME parts: bgm=%d -> fm/ssg/rhythm=%u(+CD-DA) | se=%d(%u) -> spk | vo=%d -> adpcm/pcm86=%u | ch fm/ssg/ssgv/rhy/adp/p86/cd=%d,%d,%d,%d,%d,%d,%d | PC-98 ch=%p(1.0) SPKR=%p", s.bgm, nb, s.se, ns, s.vo, nv, s.vol_fm, s.vol_ssg, s.vol_ssgv, s.vol_rhy, s.vol_adp, s.vol_p86, s.vol_cd, (void *)m, (void *)MIXER_FindChannel("SPKR")); }
}
#if defined(__ANDROID__)
static void gh_dual_want(int on) {   /* K-339: 보조 화면 조작판을 띄울지를 자바(KhActivity.khDualWant)로. 값이 바뀔 때만 */
    static int last_ = -1; if (last_ == on) return;
    JNIEnv * env = (JNIEnv *)SDL_AndroidGetJNIEnv(); jobject act = (jobject)SDL_AndroidGetActivity(); if (!env || !act) return;
    jclass ac = env->GetObjectClass(act); jmethodID m = ac ? env->GetMethodID(ac, "khDualWant", "(Z)V") : NULL;
    if (!m) { env->ExceptionClear(); gh_log("K339 khDualWant 없음"); } else { env->CallVoidMethod(act, m, on ? JNI_TRUE : JNI_FALSE); if (env->ExceptionCheck()) env->ExceptionClear(); const bool off_ = last_ == 1 && !on; last_ = on; gh_log("K339 dualscr=%d", on);
        if (on && gApp.osd == gApp.note && !gApp.note.empty()) { gApp.note_until = 0; gh_osd("", 0); }   /* 듀얼로 되돌리면 안내를 바로 지움 */
        if (off_) { gApp.note = T("패드가 안 먹으면 위 화면을 누르거나, 초점 모드를 위 화면에 잠그세요."); gApp.note_until = SDL_GetTicks() + 6000u; gh_osd(gApp.note, 6000); } }   /* K-340: 싱글로 바꾼 그때만 안내(켤 때는 안 뜸) */
    if (ac) env->DeleteLocalRef(ac); env->DeleteLocalRef(act);
}
#endif
static void gh_apply_settings(const ui::Settings & s, bool vol) {
#if defined(__ANDROID__)
    gh_dual_want(gApp.ui_.g.dualscr);   /* K-339: 전역 값만 */
#endif
#ifdef KH_USE_FLUIDSYNTH
    kh_midi_fx_set(s.midi_reverb, s.midi_chorus);   /* K-109: 메뉴에서도 값 바꾸자마자 열린 신스에 (boot_tick과 무관). 게임 시작·음원 전환·곡 전환은 Begin 때 저장값이 다시 걸린다 */
#endif
    kh_stk_set(s.stk_l, s.stk_r, s.dz_l, s.dz_r, s.stk_sp);   /* #619/#620/#624 */
    kbov::apply_pos(s.ovpos_mode, s.ovpos_edge, s.ovpos_align, s.ovpos_free);   /* E2R */
    kbov::g_ov_size = s.ovsize; kbov::g_ov_alpha = s.ovalpha; ovs::theme(s.shim ? ov::SHIM_TINT[s.shim_col & 3] : 0xFFFFFFu, s.tstyle, s.ovalpha); ov::g_bstyle = s.tstyle; kbov::g_ov_auto = s.ovauto != 0; kbov::g_dirty = true; gApp.vpos = s.vpos; gApp.vofs = s.vofs; kbov::g_topctl = s.topctl; kbov::g_padlayout = s.padlayout; kbov::g_padmode = s.padmode; kbov::g_kbswap = s.kbswap; kbov::g_cpage = s.cpage;
    if (kbov::g_k39_used) kbov::k39_apply();   /* K-039: 배치 버튼을 쓴 뒤엔 설정 다시 읽기(볼륨 등)도 세션의 k39 배치를 유지(저장 없음) */
#if defined(__ANDROID__)
    { static int ai_last_ = -1; const int ai_ = gApp.ui_.g.appicon; if (ai_last_ != ai_) { ai_last_ = ai_; kha_set_icon_c(ai_); } }   /* v076c 3852 */
#endif   /* t848 · v076c #3841 */
    gApp.bosd_on = s.bosd != 0; gApp.fps_on = s.fpsd != 0; kbov::g_btn_on = kbov::g_cli_btn >= 0 ? kbov::g_cli_btn != 0 : s.kbbtn != 0; kbov::g_ov_on = kbov::g_cli_ov >= 0 ? kbov::g_cli_ov != 0 : s.ovbtn != 0; vpad::g_mode = vpad::g_cli >= 0 ? vpad::g_cli : s.padbtn; gh_tmouse_eff = s.tmouse; gApp.kbshader = gApp.cli_kbsh >= 0 ? gApp.cli_kbsh : (s.kbshader != 0 ? 1 : 0);
    gApp.fit = gApp.menu43 ? (s.menu_ar == 1 ? (int)FIT_43 : (int)FIT_1610) : s.ratio;   /* K-103: 시작 메뉴 화면비도 메뉴 화면비(menu_ar) 따름. 게임 화면 비율(ratio)은 게임 시작 때만 적용 */ { bool fxany = s.scan > 0 || s.mask > 0 || s.bleed > 0 || s.glow > 0 || s.curve > 0 || s.phos != 0; gApp.shader = fxany ? SH_CRT : (s.shader == 2 ? SH_NEAREST : SH_SHARP); gApp.nearv = (s.shader == 2) ? 1.0f : 0.0f; gApp.sharpv = 0.0f;   /* t856: sharper 삭제 */   /* t48c: 효과가 하나라도 켜져 있으면 효과 셰이더(밑 그림은 uNear), 아니면 sharp/nearest 셰이더 */
      static int lfx = -1; int kfx = (s.scan << 0) | (s.mask << 4) | (s.bleed << 8) | (s.glow << 12) | (s.curve << 16) | ((s.shader == 2 ? 1 : s.shader == 3 ? 2 : 0) << 20); kfx ^= (int)((unsigned)s.phos * 2654435761u); if (kfx != lfx)   /* #S1: phos 가 12비트가 되어 << 21 이 int 를 넘으므로 해시로 */ { lfx = kfx; gh_log("FX filter=%s scan=%d mask=%d rgb=%d glow=%d curve=%d -> shader=%d phos=%d", s.shader == 2 ? "nearest" : s.shader == 3 ? "sharper" : "sharp", s.scan, s.mask, s.bleed, s.glow, s.curve, (int)gApp.shader, s.phos); } }
    { static int lk = -1; if (lk != (int)gApp.kbshader) { lk = (int)gApp.kbshader; gh_log("KBSHADER %d (0=오버레이 평면 합성, 1=셰이더 적용) cli=%d", (int)gApp.kbshader, gApp.cli_kbsh); } }
    gApp.curve = s.curve_f(); gApp.scanv = s.scan > 0 ? 2.0f + (float)s.scan : 0.0f; gApp.maskv = s.mask_f(); gApp.bleedv = s.bleed_f(); gApp.glowv = s.glow_f();
    { static const float bvt[4] = { 0.0f, 0.4f, 0.7f, 1.0f }, rvt[4] = { 0.0f, 0.015f, 0.025f, 0.04f }, gvt[4] = { 0.0f, 0.15f, 0.3f, 0.5f }; static const int pmt[6] = { 0, 8, 12, 18, 27, 40 };   /* #S1: 잔광 τ(ms) 끔+5단(×1.5 등비). 옛 0/40/90/160 */
      gApp.beamv = bvt[s.ph_beam()]; gApp.persms = pmt[s.ph_pers()]; gApp.breathv = rvt[s.ph_breath()]; gApp.glowpv = gvt[s.ph_glow()]; }   /* t662 (#635) */
    if (vol && gApp.boot_tick) gh_apply_volume(s);
    if (gApp.boot_tick) dsn::apply(s.dsnd, s.dvol, gApp.dsnd_override, gApp.exedir, gApp.dsn_log, gApp.dsn_wav, gApp.dsn_test);   /* 641, K-171b: disk-noises user→app */
    if (gApp.boot_tick) pwr::apply(s.pwrseq, s.hddhum, s.hvol, gApp.exedir);   /* B, K-171b */
}
/* ---- 배속 */
static void gh_boost_update(void) {
    const ui::Settings s = gApp.ui_.effective(gApp.cur_game);
    bool want = !gApp.menu_open && !pwr::active() && ((gApp.boost_hold && s.bmode != 1) || (gApp.boost_tog && s.bmode != 0));
    if (want == gApp.boost_on) return;
    gApp.boost_on = want;
#if defined(_WIN32) && defined(KH_USE_FLUIDSYNTH)
    kh_midi_all_notes_off();   /* K-173: 배속 껐다 켰다 할 때 음 걸림 없게 (mute는 기존 경로 그대로) */
#endif
    emulator_speed = want ? 100u * (unsigned)s.boost_x() : 100u;
    { int bs = gApp.bsound_override >= 0 ? gApp.bsound_override : s.bsound;   /* r017: 0 끔(무음) · 1 빠르게 · 2 음높이 유지 */
      if (want && bs != 0) { gensei_ba_calls = gensei_ba_under = gensei_ba_drops = 0; gensei_ba_sumsq = 0; gensei_ba_n = 0; gensei_ba_xq = s.boost_x() * 100; gensei_ba_gain = s.bs_gain256(); gensei_ba_mode = bs; try { MENU_mute(false); } catch (...) {} }
      else { gensei_ba_mode = 0; try { MENU_mute(want); } catch (...) { gh_log("WARN: MENU_mute threw"); } }
      if (want) gh_log("BOOSTSOUND mode=%d x=%d gain=%d/256", bs, s.boost_x(), s.bs_gain256()); else gh_log("BOOSTSOUND off (calls=%u under=%u drops=%u rho=%.2f rms=%.1f)", gensei_ba_calls, gensei_ba_under, gensei_ba_drops, gensei_ba_rho, gensei_ba_n ? sqrt(gensei_ba_sumsq / (double)gensei_ba_n) : 0.0); }
    gApp.boost_xv = s.boost_x(); gApp.bosd_on = s.bosd != 0; gApp.fps_on = s.fpsd != 0; kbov::g_btn_on = kbov::g_cli_btn >= 0 ? kbov::g_cli_btn != 0 : s.kbbtn != 0; kbov::g_ov_on = kbov::g_cli_ov >= 0 ? kbov::g_cli_ov != 0 : s.ovbtn != 0; vpad::g_mode = vpad::g_cli >= 0 ? vpad::g_cli : s.padbtn; gh_tmouse_eff = s.tmouse; gApp.kbshader = gApp.cli_kbsh >= 0 ? gApp.cli_kbsh : (s.kbshader != 0 ? 1 : 0);
    gh_log("BOOST %s x%d wall=%u game=%u", want ? "on" : "off", s.boost_x(), gApp.boot_tick ? SDL_GetTicks() - gApp.boot_tick : 0u, (unsigned)(PIC_Ticks - gApp.pic0));
}
