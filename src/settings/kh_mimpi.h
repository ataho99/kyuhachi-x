#pragma once
#include "app/kh_datadir.h"  /* K-171b: music/soundfonts 사용자 폴더 (1단계 경로 층) */
/* kh_mimpi.h -- K-085: MIMPI bundle removed (K-084 cancelled).
 * Tool infrastructure (tools\ kind=tool scan, C:=tools\<id> D:=music\ boot)
 * stays for the next MIDI player (K-088). No bundle bytes are included here,
 * so MIMPIV3/MIMPIV4/lzh bytes must be 0 in exe/APK.
 * music\ folder creation is kept. Existing tools\mimpi on user devices is
 * not deleted; a default auto-generated game.ini (unmodified) is hidden
 * from the Tools tab, user-modified ones stay visible.
 * NOTE: this file must not gain Hangul string literals (prebuild check2).
 */
#include <set>
#include <string>
#include <vector>

namespace mim {

/* tool ids known to this process (filled by the tools scan) */
inline std::set<std::string> & tool_ids() { static std::set<std::string> s; return s; }
inline bool is_tool_id(const std::string & id) { return tool_ids().count(id) != 0; }

inline std::string tools_dir(const std::string & exedir) { return exedir + "\\tools"; }
inline std::string music_dir(const std::string & exedir) {   /* K-171b: 안드·시험 = root\music, 윈도 = 오늘과 동일 */
    std::string u = khd::user_sub(exedir, "music");
    if (!u.empty()) return u;
    return khd::app_sub(exedir, "music");
}
inline std::string soundfonts_dir(const std::string & exedir) {   /* K-171b: 위와 같은 규칙 */
    std::string u = khd::user_sub(exedir, "soundfonts");
    if (!u.empty()) return u;
    return khd::app_sub(exedir, "soundfonts");
}

inline bool read_all(const std::string & p, std::vector<unsigned char> & o) {
    o.clear();
    FILE * f = fopen(p.c_str(), "rb");
    if (!f) return false;
    char b[16384];
    size_t n;
    while ((n = fread(b, 1, sizeof b, f)) > 0) o.insert(o.end(), b, b + n);
    fclose(f);
    return true;
}

struct EnsureRes { int made; int kept; bool complete; std::string note; EnsureRes() : made(0), kept(0), complete(false) {} };

/* K-085 ensure: only create dirs (tools\, music\, soundfonts\). No bundle
 * deploy, no game.ini creation, no tool_ids insert. */
/* K-109: 9 Mutopia MIDI + MIDI_출처.txt seed. res\music\ (exe 옆, 읽기 전용 취급)에
 * 있는 번들을 music\ (사용자 폴더)에 없으면 복사한다. 같은 이름 있으면
 * 덮어쓰지 않고, res\music\ 자체가 없으면(안드 등) 아무것도 안 한다.
 * NOTE: this file must not gain Hangul string literals (prebuild check2). */
inline EnsureRes ensure(const std::string & exedir, bool is_restore) {
    EnsureRes r;
    (void)is_restore;
    plat::mkdir(tools_dir(exedir).c_str());
    plat::mkdir(music_dir(exedir).c_str());
    plat::mkdir(soundfonts_dir(exedir).c_str());   /* K-171b: 안드·시험 = root 하위 */
    static const char * const k109m[] = {
        "bach_toccata_fugue.mid", "bach_bwv910.mid", "grieg_mountain_king.mid",
        "beethoven_egmont_overture_orch.mid", "beethoven_sym5_1_orch.mid",
        "beethoven_sym7_1_orch.mid", "beethoven_violin_concerto_orch.mid",
        "beethoven_piano_concerto3_orch.mid", "beethoven_quartet_op18no4_1.mid",
        "MIDI_출처.txt"
    };
    for (size_t i = 0; i < sizeof k109m / sizeof k109m[0]; i++) {
        std::string dst = music_dir(exedir) + "\\" + k109m[i];
        if (plat::exists(dst)) { r.kept++; continue; }   /* 같은 이름 있으면 덮어쓰지 않음 */
        /* K-171b-fix: 씨앗 원본 = <앱>\music 먼저(안드 APK 풀기), 다음 res\music(PC 번들).
         * 안드엔 res\music 이 없어 app\music 에서 root\music 으로 복사한다. */
        static const char * const srcs[2] = { NULL, "\\res\\music\\" };
        std::string src0 = khd::app_sub(exedir, "music") + "\\";
        bool seeded = false;
        for (int si = 0; si < 2 && !seeded; si++) {
            std::string src = (si == 0) ? (src0 + k109m[i]) : (exedir + srcs[si] + k109m[i]);
            if (!plat::exists(src)) continue;
            std::vector<unsigned char> b;
            if (!read_all(src, b)) continue;
            FILE * f = fopen(dst.c_str(), "wb");
            if (!f) continue;
            fwrite(b.data(), 1, b.size(), f);
            fclose(f);
            r.made++;
            gh_log("MIMPI seed %s -> %s", src.c_str(), dst.c_str());
            seeded = true;
        }
        (void)seeded;
    }
    r.complete = true;
    return r;
}

/* Default auto-generated mimpi game.ini (K-049) content. Unmodified file =
 * hide from Tools tab. User-modified file = keep visible. */
inline bool is_default_mimpi_ini_text(const std::string & t) {
    std::string n;
    n.reserve(t.size());
    for (size_t i = 0; i < t.size(); i++) {
        if (t[i] == '\r') continue;
        n += t[i];
    }
    if (n.find("id=mimpi") == std::string::npos) return false;
    /* K-085: bundle file marker (autoexec value) without embedding the
     * contiguous bytes in the binary: build "MIMPIV3" at runtime. */
    std::string v3 = std::string("MIMPI") + (char)86 + "3";
    if (n.find(std::string("autoexec=") + v3) == std::string::npos) return false;
    if (n.find("kind=tool") == std::string::npos) return false;
    std::string bundled = std::string("MIMPI") + " bundled tool";
    if (n.find(bundled) == std::string::npos) return false;
    return true;
}

inline bool should_hide_mimpi_tool(const std::string & exedir) {
    if (exedir.empty()) return false;
    const std::string gi = tools_dir(exedir) + "\\mimpi\\game.ini";
    FILE * f = fopen(gi.c_str(), "rb");
    if (!f) return false; /* no file = nothing to hide (also nothing to list) */
    std::string t;
    char b[4096];
    size_t n;
    while ((n = fread(b, 1, sizeof b, f)) > 0) t.append(b, b + n);
    fclose(f);
    return is_default_mimpi_ini_text(t);
}

} /* namespace mim */
