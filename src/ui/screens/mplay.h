#pragma once
/* screens/mplay.h -- K-089: S_MPLAY MIDI player screen (확정 시안).
 * 16:9 한 화면(논리 640x400 — 변환 캔버스에서 1920x1080·아래화면도 같은 코드):
 *  1 머리줄(y2): 왼쪽 「Kyuhachi X v… - MIDI PLAYER」(초록), 오른쪽 음원(SC-55/MT-32/CM-32L, 노랑)
 *  2 왼쪽 「채널」(y20 제목/y28 상자): 16채널 막대(초록→노랑→주황), 아래 번호 1~9·A~G 한 글자(10번=A 주황), 꺼진 채널 흐리게
 *  3 오른쪽 「파형」: 왼쪽 절반 오실로스코프(실제 신스 출력 탭) + 오른쪽 절반 스펙트럼(실제 출력 FFT, 120ms 캐시)
 *  4 가운데 트래커(y142 제목=곡 파일명/y150 상자): 16분음표 행 × 16채널(CH1…/10번 DRM), 현재 행 흰 바탕 반전, 위아래 지난/다가올 행
 *  5 아래 왼쪽 「폴더」(music 하위, .. 위로) + 아래 오른쪽 「곡 n/m」(번호·파일명·길이, 선택 반전)
 *  6 주황 테두리 한 줄(y346): 경과/전체·템포·반복 + 오른쪽 MT-32 액정(munt 표시 상태, GM이면 비움)
 *  7 맨 아래 노랑 조작 안내: ↑↓ 선택 A재생/정지 B뒤로 X채널끄기 Y반복 L/R이전·다음곡 SELECT음원 + 터치 동일
 * 조작(단일 고리 sel: 0..ns-1 곡, ns..ns+nf-1 폴더, ns+nf.. 채널):
 * ↑↓ = 고리 이동, ←→ = 다음/이전 칸 첫머리, A = 재생/정지·폴더들어가기·채널끄기,
 * B = 나가기, X = 채널끄기, Y = 반복, L/R = 이전·다음곡, SELECT = 음원 전환.
 * 터치: hits(줄 탭=이동+결정 — 손가락 규칙은 ui_env 그대로). 앱 기존 글꼴·색·칸·별·CRT 그대로(새 글꼴 없음).
 * 문자열 ko/en/ja (res+안드). 곡 파일명 일본어·한글 표시(items/fit 그대로).
 * K-093 아래 화면 하단판(d_mplay_lower): draw_panel_xf(아래 화면)일 때만 그린다(ov::g_panel_lower).
 * 폴더 5줄 + 곡 6줄 + 버튼 6개(재생/정지·이전·다음·반복·음원·뒤로). 그리기와 터치가 같은 Rect(hit id 1000~1005). */
#include "midi/kh_mplay.h"

/* .mid/.midi + K-090: .rcp/.r36/.g36/.mcp/.mmd 판정(K-088 uitest와 동일 + RCP 자매·MMD). */
static bool khmp_is_mid(const std::string &n) {
    const char *k = kh_rcpm_ext_kind(n.c_str());
    if (k && (!strcmp(k, "rcp") || !strcmp(k, "mmd"))) return true;
    size_t nn = n.size();
    if (nn > 4 && n[nn - 4] == '.') {
        char a = n[nn - 3], b = n[nn - 2], c0 = n[nn - 1];
        if ((a == 'm' || a == 'M') && (b == 'i' || b == 'I') && (c0 == 'd' || c0 == 'D'))
            return true;
    }
    if (nn > 5 && n[nn - 5] == '.') {
        char a = n[nn - 4], b = n[nn - 3], c0 = n[nn - 2], d = n[nn - 1];
        if ((a == 'm' || a == 'M') && (b == 'i' || b == 'I') &&
            (c0 == 'd' || c0 == 'D') && (d == 'i' || d == 'I'))
            return true;
    }
    return false;
}

inline void Ui::mplay_rescan(void) {
    /* mp_root(ACP 절대) + mp_rel(U8, '/' 구분) 아래를 env.list_dir로 읽는다. */
    std::string base = mp_root;
    if (!mp_rel.empty()) {
        std::string rel_acp = mp_rel;
        for (size_t i = 0; i < rel_acp.size(); i++) if (rel_acp[i] == '/') rel_acp[i] = '\\';
        rel_acp = plat::u8_to_acp(rel_acp);
        char sl = (base.find('/') != std::string::npos) ? '/' : '\\';
        if (!base.empty() && base[base.size() - 1] != '/' && base[base.size() - 1] != '\\')
            base += sl;
        base += rel_acp;
    }
    std::vector<std::string> dirs, paths, names;
    if (env.list_dir && !base.empty()) {
        char sl = (base.find('/') != std::string::npos) ? '/' : '\\';
        std::string pre = base;
        if (!pre.empty() && pre[pre.size() - 1] != '/' && pre[pre.size() - 1] != '\\')
            pre += sl;
        std::vector<FileItem> fs = env.list_dir(base);
        for (size_t i = 0; i < fs.size(); i++) {
            if (fs[i].dir) dirs.push_back(fs[i].name);
            else if (khmp_is_mid(fs[i].name)) {
                paths.push_back(pre + plat::u8_to_acp(fs[i].name));
                names.push_back(fs[i].name);
            }
        }
    }
    std::sort(dirs.begin(), dirs.end());
    for (size_t i = 0; i < names.size(); i++)
        for (size_t j = i + 1; j < names.size(); j++)
            if (names[j] < names[i]) {
                std::swap(names[i], names[j]); std::swap(paths[i], paths[j]);
            }
    khmp::set_browse(dirs, paths, names);
    mplay_scan();
}

inline void Ui::mplay_scan(void) {
    int ns = khmp::song_count();
    int nf = (mp_rel.empty() ? 0 : 1) + khmp::dir_count();
    mp_n = ns; mp_nd = nf;
    int total = ns + nf + 16;
    if (total < 16) total = 16;
    if (sel >= total) sel = total - 1;
    if (sel < 0) sel = 0;
    if (ns > 0) {
        int sc = (sel < ns) ? sel : -1;
        if (sc >= 0) {
            if (sc < mp_stop) mp_stop = sc;
            if (sc >= mp_stop + 3) mp_stop = sc - 2;
            if (mp_stop > ns - 3) mp_stop = ns - 3;
            if (mp_stop < 0) mp_stop = 0;
        }
    } else mp_stop = 0;
    if (nf > 0) {
        int fc = (sel >= ns && sel < ns + nf) ? sel - ns : 0;
        if (fc < mp_ftop) mp_ftop = fc;
        if (fc >= mp_ftop + 3) mp_ftop = fc - 2;
        if (mp_ftop > nf - 3) mp_ftop = nf - 3;
        if (mp_ftop < 0) mp_ftop = 0;
    } else mp_ftop = 0;
    if (sel >= ns + nf) mp_ch = sel - ns - nf;
    if (mp_ch < 0) mp_ch = 0; if (mp_ch > 15) mp_ch = 15;
}

inline void Ui::d_mplay(Canvas & c) {
    if (ov::g_panel_lower) { d_mplay_lower(c); return; }   /* K-093: 아래 화면 = 폴더·곡·버튼 하단판 */
    mplay_scan();
    int ns = khmp::song_count();
    int nf = (mp_rel.empty() ? 0 : 1) + khmp::dir_count();
    const bool fl = flat_on(c);   /* K-090: 두 플랫 모양 모두 상자 없이 */
    const bool arrow_ = (ov::g_helpdev == 2);   /* K-095: 터치일 때만 뒤로 화살표(화면 좌상). 제목·채널과 겹치지 않게 제목 x+48·채널 y+12·h-12 */
    const int xT_ = arrow_ ? 56 : 8;
    const int yC_ = arrow_ ? 40 : 28, hC_ = arrow_ ? 100 : 112;
    const int yW_ = arrow_ ? 40 : 28, hW_ = arrow_ ? 100 : 112;
    /* ---- 1 머리줄 ---- */
    { std::string L = std::string(KH_PRODUCT) + " " + build + " - " + T("midi_player");
      text(c, xT_, 2, fit(L, arrow_ ? 382 : 430), GR, K);
      const char *sn = khmp::g.synth == 2 ? "CM-32L" : khmp::g.synth == 1 ? "MT-32" : "SC-55";
      int sw = tw(sn); text(c, 632 - sw, 2, sn, YL, K); }
    /* ---- 2 왼쪽 채널 (K-097: 1~16 십진수, 칸 18px로 번호마다 양쪽 1px 틈. 막대 10px·번호 열 맞춤. 1자리 가운데, 2자리 16px+좌우 1px 틈) ---- */
    rbox(c, 8, yC_, 288, hC_, WH, T("mplay_ch"));
    for (int ch = 0; ch < 16; ch++) {
        int cx = 8 + ch * 18, gi = ns + nf + ch;
        bool is_sel = (sel == gi);
        bool muted = khmp::g.muted[ch];
        int v = khmp::g.vel[ch];
        { unsigned long long dt = (unsigned long long)khmp::g.last_ms[ch] > (unsigned long long)ts_ms ? 0ull : (unsigned long long)ts_ms - (unsigned long long)khmp::g.last_ms[ch];
          if (dt > 80) { v = v - (int)(dt / 12); if (v < 0) v = 0; } }
        int bh = v * 70 / 127;
        if (bh < 0) bh = 0; if (bh > 70) bh = 70;
        int yb = yC_ + 86;   /* 막대 바닥 (K-095: 화살표시 y+12) */
        int bx = cx + 4;   /* 막대 10px를 18px 칸 가운데 */
        c.rect(bx, yC_ + 16, 10, 70, K);
        if (!muted && bh > 0) {
            /* 아래부터 초록 28 → 노랑 28 → 주황 나머지 */
            int yy = yb;
            int h1 = bh > 28 ? 28 : bh; c.rect(bx, yy - h1, 10, h1, GR); yy -= h1;
            int h2 = (bh - h1) > 28 ? 28 : (bh - h1); if (h2 > 0) { c.rect(bx, yy - h2, 10, h2, YL); yy -= h2; }
            int h3 = bh - h1 - h2; if (h3 > 0) c.rect(bx, yy - h3, 10, h3, OR);
        } else {
            c.rect(bx, yC_ + 16, 10, 1, GY); c.rect(bx, yb - 1, 10, 1, GY);
        }
        char nb[8];
        snprintf(nb, sizeof nb, "%d", ch + 1);   /* K-095: 1~16 십진수 통일 (K-094 1~9A~G 대신) */
        /* 10번(인덱스 9) 주황. K-090 플랫: 반전 상자 대신 ▶+노랑 */
        uint32_t nc = muted ? GY : (ch == 9 ? OR : WH);
        const int ny_ = yC_ + 90;   /* 번호 y (K-095: 화살표시 y+12) */
        const int nx_ = (ch < 9) ? (cx + 5) : (cx + 1);   /* K-097: 1자리 8px 가운데, 2자리 16px+좌우 1px 틈(칸 18px). 막대(10px, +4)와 같은 칸 가운데 */
        if (is_sel && fl) { text(c, nx_ - 9, ny_, "▶", YL, K); text(c, nx_, ny_, nb, YL, K); }
        else if (is_sel) { c.rect(nx_ - 1, ny_ - 2, (ch < 9 ? 10 : 18), 20, WH); text(c, nx_, ny_, nb, K, WH); }
        else text(c, nx_, ny_, nb, nc, K);
        { Hit ht = { cx - 1, yC_ + 14, 18, hC_ - 18, gi, sel }; hits.push_back(ht); }
    }
    /* ---- 3 오른쪽 파형 (K-097: 채널 288px로 넓어져 파형 332px로. 스펙트럼 빈틈 없음) ---- */
    rbox(c, 300, yW_, 332, hW_, WH, T("mplay_wave"));   /* K-097: 채널 박스 +8px에 맞춰 +4 이동 */
    { int wpos = SDL_AtomicGet(&khmp::g.wav_wpos);
      int peak = khmp::wav_peak();
      /* 왼쪽 오실로스코프(실제 탭) */
      int sx = 304, sw = 108, sy = yW_ + 16, sh = 84, mid = sy + sh / 2;
      c.rect(sx, mid, sw, 1, peak > 0 ? GY : K);
      for (int px = 0; px < sw; px++) {
          int16_t s = khmp::g.wav_ring[(wpos - sw + px) & (khmp::st::WAVN - 1)];
          int y = mid - (int)s * (sh / 2 - 2) / 32768;
          if (y < sy) y = sy; if (y >= sy + sh) y = sy + sh - 1;
          c.set(sx + px, y, peak > 0 ? GR : GY);
      }
      /* 오른쪽 스펙트럼(실제 출력 FFT, 120ms 캐시) — K-094: 정지·끝·일시정지에서는 0(재생 중만). K-095: 막대 자리 빈틈 없음 */
      khmp::spec_update((unsigned)SDL_GetTicks());
      float mx = 0.0f;
      for (int i = 0; i < 64; i++) if (khmp::g.spec_mag[i] > mx) mx = khmp::g.spec_mag[i];
      const bool snd = khmp::g.playing && peak > 0;
      int bx = 420, bw = 8, bn = 24;
      for (int b = 0; b < bn; b++) {
          /* 낮은→높은 주파수(제곱 간격 64빈→24막대) */
          int i0 = (b * b * 64) / (bn * bn), i1 = ((b + 1) * (b + 1) * 64) / (bn * bn);
          if (i1 <= i0) i1 = i0 + 1; if (i0 < 0) i0 = 0; if (i1 > 64) i1 = 64;
          float m = 0.0f;
          for (int i = i0; i < i1; i++) if (khmp::g.spec_mag[i] > m) m = khmp::g.spec_mag[i];
          int h = (mx > 0.0f && snd) ? (int)(m / mx * 80.0f) : 0;
          if (h < 0) h = 0; if (h > 80) h = 80;
          int x = bx + b * bw;
          if (h > 0) {
              c.rect(x, sy + 82 - h, bw, h, YL);
              c.rect(x, sy + 82 - h, bw, 2, OR);
          } else c.rect(x, sy + 81, bw, 1, GY);
      }
    }
    /* ---- 4 가운데 트래커(제목=곡 파일명) ---- */
    int cur = khmp::song_cur();
    std::string fnm = (cur >= 0 && cur < ns) ? khmp::g.songs[(size_t)cur].name : std::string();
    rbox(c, 8, 150, 624, 112, WH, fnm.empty() ? T("midi_player") : fit(fnm, 600).c_str());
    { static const char *coll[16] = { "CH1", "CH2", "CH3", "CH4", "CH5", "CH6", "CH7", "CH8", "CH9", "DRM", "CH11", "CH12", "CH13", "CH14", "CH15", "CH16" };
      for (int ch = 0; ch < 16; ch++) text(c, 52 + ch * 36, 164, coll[ch], ch == 9 ? OR : CY, K);
      int trow = 0, rows = 0;
      const khmp::song *sp = (cur >= 0 && cur < ns) ? &khmp::g.songs[(size_t)cur] : NULL;
      if (sp && sp->ok && sp->trows > 0) {
          rows = sp->trows;
          unsigned long tk = khmp::tick_now();
          if (sp->tstep > 0) trow = (int)(tk / (unsigned long)sp->tstep);
      }
      for (int r = -2; r <= 2; r++) {
          int rr = (rows > 0) ? trow + r : r + 2;
          int y = 178 + (r + 2) * 16;
          bool is_cur = (r == 0);
          char rb[16]; snprintf(rb, sizeof rb, "%d", rr < 0 ? 0 : rr);
          /* K-090 플랫: 현재 행 반전 상자 대신 ▶+노랑 글자 */
          if (rows <= 0 || rr < 0 || rr >= rows) {
              if (is_cur && fl) { text(c, 6, y, "▶", YL, K); text(c, 16, y, rb, YL, K); for (int ch = 0; ch < 16; ch++) text(c, 52 + ch * 36, y, "--", YL, K); }
              else if (is_cur) { c.rect(14, y - 2, 612, 20, WH); text(c, 16, y, rb, K, WH); for (int ch = 0; ch < 16; ch++) text(c, 52 + ch * 36, y, "--", K, WH); }
              else { text(c, 16, y, rb, GY, K); for (int ch = 0; ch < 16; ch++) text(c, 52 + ch * 36, y, "--", GY, K); }
              continue;
          }
          if (is_cur && fl) text(c, 6, y, "▶", YL, K);
          else if (is_cur) c.rect(14, y - 2, 612, 20, WH);
          text(c, 16, y, rb, (is_cur && !fl) ? K : (is_cur ? YL : GY), (is_cur && !fl) ? WH : K);
          for (int ch = 0; ch < 16; ch++) {
              int8_t nn = sp->tgrid[(size_t)rr * 16 + (size_t)ch];
              const char *tx = (nn >= 0) ? khmp::note_name(nn) : "--";
              text(c, 52 + ch * 36, y, tx, (is_cur && !fl) ? K : (is_cur ? YL : (nn >= 0 ? WH : GY)), (is_cur && !fl) ? WH : K);
          }
      }
    }
    /* ---- 5 아래 왼쪽 폴더 + 아래 오른쪽 곡 (K-094: 상태줄·두 줄 도움말과 겹치지 않게 6px 위) ---- */
    rbox(c, 8, 266, 244, 72, WH, T("mplay_folder"));
    { std::vector<std::string> rows;
      if (!mp_rel.empty()) rows.push_back("..");
      for (int i = 0; i < khmp::dir_count(); i++) rows.push_back(khmp::dir_name(i) + "/");
      std::vector<std::string> vis;
      for (int i = mp_ftop; i < mp_ftop + 3 && i < (int)rows.size(); i++) vis.push_back(rows[(size_t)i]);
      if (rows.empty()) text(c, 20, 284, fit(ns > 0 ? T("mplay_no_subdirs") : T("mplay_no_songs"), 216), GY, K);   /* K-094: 곡 있으면 「하위 폴더 없음 », 칸 안 fit */
      else {
          items(c, 16, 284, 228, vis, sel, 18, NULL, ns + mp_ftop);
          if (mp_ftop > 0) text(c, 238, 268, "↑", CY, K);
          if (mp_ftop + 3 < (int)rows.size()) text(c, 238, 322, "↓", CY, K);
      }
    }
    { char cap[64]; snprintf(cap, sizeof cap, T("mplay_songcap"), (cur >= 0 && ns > 0) ? cur + 1 : 0, ns);
      rbox(c, 260, 266, 372, 72, WH, cap);
      std::vector<std::string> rows;
      for (int i = mp_stop; i < mp_stop + 3 && i < ns; i++) {
          char tb[40]; int du = (int)khmp::g.songs[(size_t)i].dur;
          snprintf(tb, sizeof tb, "%d ", i + 1);
          std::string r = tb + (khmp::g.songs[(size_t)i].ok ? khmp::g.songs[(size_t)i].name : std::string("! ") + khmp::g.songs[(size_t)i].name);
          char ln[16]; snprintf(ln, sizeof ln, " %02d:%02d", du / 60, du % 60);
          r += ln;
          /* K-090: 변환 표시(RCP/MMD/CM6없음 등). items()가 칸 밖을 자른다. */
          if (khmp::g.songs[(size_t)i].ok &&
              !khmp::g.songs[(size_t)i].conv.empty())
              r += " [" + khmp::g.songs[(size_t)i].conv + "]";
          if (i == cur) r = (khmp::g.playing ? "> " : "- ") + r;
          rows.push_back(r);
      }
      if (ns == 0) text(c, 272, 284, fit(T("mplay_no_songs"), 340), GY, K);   /* K-094: 칸 안 fit */
      else {
          items(c, 268, 284, 356, rows, sel, 18, NULL, mp_stop);
          if (mp_stop > 0) text(c, 618, 268, "↑", CY, K);
          if (mp_stop + 3 < ns) text(c, 618, 322, "↓", CY, K);
      }
    }
    /* ---- 6 주황 상태줄 (K-094: 두 줄 도움말과 6px 간격) ---- */
    rbox(c, 8, 340, 624, 22, OR, NULL);
    { int du = (cur >= 0 && cur < ns) ? (int)khmp::g.songs[(size_t)cur].dur : 0;
      int pe = (int)khmp::g.pos;
      if (pe < 0) pe = 0; if (du > 0 && pe > du) pe = du;
      double bpm = (cur >= 0 && cur < ns && khmp::g.songs[(size_t)cur].ok)
          ? kh_smf_bpm_at(khmp::g.songs[(size_t)cur].smf, khmp::g.pos) : 120.0;
      const char *rp = khmp::g.repeat == 2 ? T("mplay_rep_all") : khmp::g.repeat == 1 ? T("mplay_rep_one") : T("mplay_rep_off");
      char tb[160];
      snprintf(tb, sizeof tb, "%02d:%02d / %02d:%02d · %d BPM · %s: %s", pe / 60, pe % 60, du / 60, du % 60, (int)(bpm + 0.5), T("mplay_repeat"), rp);
      text(c, 16, 344, fit(tb, 370), WH, K);
      std::string lcd = khmp::lcd_text();
      if (!lcd.empty()) {
          int lw = tw(lcd);
          std::string l2 = lcd;
          if (lw > 224) { l2 = fit(lcd, 224); lw = tw(l2); }
          text(c, 624 - lw, 344, l2, YL, K);
      }
    }
    /* ---- 7 노랑 조작 안내 ---- */
    helpline(c, T("mplay_help"));
}

/* K-093: 하단 버튼 hit id base + 지오메트리(그리기·터치·검사 공통). */
static const int K93_LB_ID = 1000;
static const int K93_LB_N = 6;
static bool k93_lb_rect(int i, int & x, int & y, int & w, int & h) {
    if (i < 0 || i >= K93_LB_N) return false;
    const int bw = 97, bh = 52, gap = 8, by = 292;
    x = 8 + i * (bw + gap); y = by; w = bw; h = bh;
    return true;
}

inline void Ui::d_mplay_lower(Canvas & c) {
    mplay_scan();
    int ns = khmp::song_count();
    int nf = (mp_rel.empty() ? 0 : 1) + khmp::dir_count();
    int cur = khmp::song_cur();
    /* ---- 머리줄(한 화면과 동일) ---- */
    { std::string L = std::string(KH_PRODUCT) + " " + build + " - " + T("midi_player");
      text(c, 8, 2, fit(L, 430), GR, K);
      const char *sn = khmp::g.synth == 2 ? "CM-32L" : khmp::g.synth == 1 ? "MT-32" : "SC-55";
      int sw = tw(sn); text(c, 632 - sw, 2, sn, YL, K); }
    /* ---- 폴더 5줄 ---- */
    rbox(c, 8, 26, 624, 118, WH, T("mplay_folder"));
    { std::vector<std::string> rows;
      if (!mp_rel.empty()) rows.push_back("..");
      for (int i = 0; i < khmp::dir_count(); i++) rows.push_back(khmp::dir_name(i) + "/");
      if (rows.empty()) text(c, 20, 70, fit(ns > 0 ? T("mplay_no_subdirs") : T("mplay_no_songs"), 592), GY, K);   /* K-094: 곡 있으면 「하위 폴더 없음 », 칸 안 fit */
      else {
          std::vector<std::string> vis;
          for (int i = mp_ftop; i < mp_ftop + 5 && i < (int)rows.size(); i++) vis.push_back(rows[(size_t)i]);
          items(c, 16, 44, 608, vis, sel, 18, NULL, ns + mp_ftop);
          if (mp_ftop > 0) text(c, 618, 28, "↑", CY, K);
          if (mp_ftop + 5 < (int)rows.size()) text(c, 618, 126, "↓", CY, K);
      }
    }
    /* ---- 곡 6줄 ---- */
    { char cap[64]; snprintf(cap, sizeof cap, T("mplay_songcap"), (cur >= 0 && ns > 0) ? cur + 1 : 0, ns);
      rbox(c, 8, 150, 624, 130, WH, cap);
      std::vector<std::string> rows;
      for (int i = mp_stop; i < mp_stop + 6 && i < ns; i++) {
          char tb[40]; int du = (int)khmp::g.songs[(size_t)i].dur;
          snprintf(tb, sizeof tb, "%d ", i + 1);
          std::string r = tb + (khmp::g.songs[(size_t)i].ok ? khmp::g.songs[(size_t)i].name : std::string("! ") + khmp::g.songs[(size_t)i].name);
          char ln[16]; snprintf(ln, sizeof ln, " %02d:%02d", du / 60, du % 60);
          r += ln;
          if (khmp::g.songs[(size_t)i].ok &&
              !khmp::g.songs[(size_t)i].conv.empty())
              r += " [" + khmp::g.songs[(size_t)i].conv + "]";
          if (i == cur) r = (khmp::g.playing ? "> " : "- ") + r;
          rows.push_back(r);
      }
      if (ns == 0) text(c, 20, 200, fit(T("mplay_no_songs"), 592), GY, K);   /* K-094: 칸 안 fit */
      else {
          items(c, 16, 168, 608, rows, sel, 18, NULL, mp_stop);
          if (mp_stop > 0) text(c, 618, 152, "↑", CY, K);
          if (mp_stop + 6 < ns) text(c, 618, 262, "↓", CY, K);
      }
    }
    /* ---- 버튼 6개(재생/정지·이전·다음·반복·음원·뒤로) ---- */
    { std::string labs[6];
      labs[0] = khmp::g.playing ? T("mplay_pause") : T("mplay_play");
      labs[1] = T("mplay_b_prev"); labs[2] = T("mplay_b_next");
      labs[3] = T("mplay_repeat"); labs[4] = T("mplay_synth"); labs[5] = T("mplay_b_back");
      for (int i = 0; i < K93_LB_N; i++) {
          int bx, by, bw, bh; k93_lb_rect(i, bx, by, bw, bh);
          { Hit ht = { bx, by, bw, bh, K93_LB_ID + i, sel }; hits.push_back(ht); }
          if (!flat_on(c)) {
              c.rect(bx, by, bw, 1, WH); c.rect(bx, by + bh - 1, bw, 1, WH);
              c.rect(bx, by, 1, bh, WH); c.rect(bx + bw - 1, by, 1, bh, WH);
          }
          int lw = tw(labs[i]);
          int lx = bx + (bw - lw) / 2; if (lx < bx + 2) lx = bx + 2;
          text(c, lx, by + (bh - 16) / 2, fit(labs[i], bw - 4), YL, K);
      }
    }
}

/* K-093: 하단 버튼 동작. 터치·검사 토큰이 같은 함수로 들어간다. */
inline bool Ui::mplay_lower_act(int id) {
    mplay_scan();
    int ns = khmp::song_count();
    int nf = (mp_rel.empty() ? 0 : 1) + khmp::dir_count();
    int total = ns + nf + 16;
    if (total < 16) total = 16;
    auto norm = [&]() {
        if (sel < 0) sel = 0;
        if (sel >= total) sel = total - 1;
        if (ns > 0 && sel < ns) {
            if (sel < mp_stop) mp_stop = sel;
            if (sel >= mp_stop + 3) mp_stop = sel - 2;
            if (mp_stop > ns - 3) mp_stop = ns - 3;
            if (mp_stop < 0) mp_stop = 0;
        }
        if (nf > 0 && sel >= ns && sel < ns + nf) {
            int fc = sel - ns;
            if (fc < mp_ftop) mp_ftop = fc;
            if (fc >= mp_ftop + 3) mp_ftop = fc - 2;
            if (mp_ftop > nf - 3) mp_ftop = nf - 3;
            if (mp_ftop < 0) mp_ftop = 0;
        }
        if (sel >= ns + nf) mp_ch = sel - ns - nf;
    };
    switch (id) {
    case 0: {   /* 재생/정지: 지금 곡 줄의 A와 동일 */
        if (ns <= 0) return true;
        int t = (sel < ns) ? sel : khmp::song_cur();
        if (t < 0 || t >= ns) t = 0;
        if (khmp::g.playing && khmp::song_cur() == t) khmp::stop();
        else if (!khmp::g.playing && khmp::g.paused && khmp::song_cur() == t) khmp::pause_toggle();
        else khmp::play_at(t);
        sel = t; norm(); return true; }
    case 1:   /* 이전 곡 */
        if (ns > 0) { khmp::next_song(-1); int cc = khmp::song_cur(); if (cc >= 0) sel = cc; norm(); }
        return true;
    case 2:   /* 다음 곡 */
        if (ns > 0) { khmp::next_song(1); int cc = khmp::song_cur(); if (cc >= 0) sel = cc; norm(); }
        return true;
    case 3: khmp::cycle_repeat(); return true;   /* 반복 */
    case 4: khmp::switch_synth((khmp::g.synth + 1) % 3); return true;   /* 음원 */
    case 5: {   /* 뒤로: B와 동일(도구 탭으로) */
        khmp::exit();
        tab = TAB_TOOL;
        int keep = cur;
        rebuild_vis(keep);
        int gi = -1;
        for (size_t i = 0; i < games.size(); i++)
            if (games[i].id == "midplay") { gi = (int)i; break; }
        int pk = 0;
        for (size_t i = 0; i < vis.size(); i++)
            if (vis[i] == gi) { pk = (int)i; break; }
        cur = gi; pick = pk;
        go(S_PICK, pk);
        return true; }
    }
    return false;
}

/* K-093: 하단 버튼 탭. 그린 Rect와 같은 Hit로만 동작한다. */
inline bool Ui::mplay_tap(int vx, int vy) {
    int id = mplay_hit_at(vx, vy);
    if (id < 0) return false;
    return mplay_lower_act(id);
}

/* K-093: 탭 위치의 하단 버튼 번호(없으면 -1). 동작 없이 지오메트리만 본다. */
inline int Ui::mplay_hit_at(int vx, int vy) {
    for (int h = (int)hits.size() - 1; h >= 0; h--) {
        const Hit & t = hits[h];
        if (t.i < K93_LB_ID || t.i >= K93_LB_ID + K93_LB_N) continue;
        if (vx >= t.x && vx < t.x + t.w && vy >= t.y && vy < t.y + t.h)
            return t.i - K93_LB_ID;
    }
    return -1;
}

inline void Ui::k_mplay(UKey k, Act & a) {
    (void)a;
    mplay_scan();
    int ns = khmp::song_count();
    int nf = (mp_rel.empty() ? 0 : 1) + khmp::dir_count();
    int total = ns + nf + 16;
    if (total < 16) total = 16;
    auto norm = [&]() {
        if (sel < 0) sel = 0;
        if (sel >= total) sel = total - 1;
        if (ns > 0 && sel < ns) {
            if (sel < mp_stop) mp_stop = sel;
            if (sel >= mp_stop + 3) mp_stop = sel - 2;
            if (mp_stop > ns - 3) mp_stop = ns - 3;
            if (mp_stop < 0) mp_stop = 0;
        }
        if (nf > 0 && sel >= ns && sel < ns + nf) {
            int fc = sel - ns;
            if (fc < mp_ftop) mp_ftop = fc;
            if (fc >= mp_ftop + 3) mp_ftop = fc - 2;
            if (mp_ftop > nf - 3) mp_ftop = nf - 3;
            if (mp_ftop < 0) mp_ftop = 0;
        }
        if (sel >= ns + nf) mp_ch = sel - ns - nf;
    };
    /* 다음 칸 첫머리(←→ 칸 건너뛰기용) */
    auto boxnext = [&](int dir) {
        int cur0 = (sel < ns) ? 0 : (sel < ns + nf) ? 1 : 2;
        int nz = (cur0 + dir + 3) % 3;
        for (int t = 0; t < 3; t++) {
            int cnt = (nz == 0) ? ns : (nz == 1) ? nf : 16;
            if (cnt > 0) break;
            nz = (nz + dir + 3) % 3;
        }
        if (nz == 0) sel = 0;
        else if (nz == 1) sel = ns;
        else sel = ns + nf + (mp_ch >= 0 && mp_ch < 16 ? mp_ch : 0);
        norm();
    };
    if (k == UK_UP) { sel = (sel + total - 1) % total; norm(); return; }
    if (k == UK_DOWN) { sel = (sel + 1) % total; norm(); return; }
    if (k == UK_LEFT) { boxnext(2); return; }
    if (k == UK_RIGHT) { boxnext(1); return; }
    if (k == UK_TRI) { khmp::cycle_repeat(); return; }   /* Y: 반복 */
    if (k == UK_L) {   /* L: 이전 곡 */
        if (ns > 0) { khmp::next_song(-1); int cc = khmp::song_cur(); if (cc >= 0) sel = cc; norm(); }
        return;
    }
    if (k == UK_R) {   /* R: 다음 곡 */
        if (ns > 0) { khmp::next_song(1); int cc = khmp::song_cur(); if (cc >= 0) sel = cc; norm(); }
        return;
    }
    if (k == UK_SELECT) { khmp::switch_synth((khmp::g.synth + 1) % 3); return; }   /* SELECT: 음원 */
    if (k == UK_SQ) { khmp::toggle_mute(mp_ch); return; }   /* X: 채널 끄기 */
    if (k == UK_OK) {   /* A: 재생/정지·폴더들어가기·채널끄기 */
        if (sel < ns) {
            if (khmp::g.playing && khmp::song_cur() == sel) khmp::stop();
            else if (!khmp::g.playing && khmp::g.paused && khmp::song_cur() == sel) khmp::pause_toggle();
            else khmp::play_at(sel);
            return;
        }
        if (sel < ns + nf) {
            int fi = sel - ns;
            if (!mp_rel.empty() && fi == 0) {
                size_t p = mp_rel.rfind('/');
                mp_rel = (p == std::string::npos) ? std::string() : mp_rel.substr(0, p);
            } else {
                int di = fi - (mp_rel.empty() ? 0 : 1);
                if (di >= 0 && di < khmp::dir_count()) {
                    if (!mp_rel.empty()) mp_rel += "/";
                    mp_rel += khmp::dir_name(di);
                } else return;
            }
            mplay_rescan();
            sel = 0; norm();
            return;
        }
        khmp::toggle_mute(sel - ns - nf);
        return;
    }
    if (k == UK_CANCEL) {
        khmp::exit();
        tab = TAB_TOOL;
        int keep = cur;
        rebuild_vis(keep);
        int gi = -1;
        for (size_t i = 0; i < games.size(); i++)
            if (games[i].id == "midplay") { gi = (int)i; break; }
        int pk = 0;
        for (size_t i = 0; i < vis.size(); i++)
            if (vis[i] == gi) { pk = (int)i; break; }
        cur = gi; pick = pk;
        go(S_PICK, pk);
        return;
    }
}
