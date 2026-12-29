#pragma once
#include "ui/screens/center.h"
/* screens/dfiles.h -- K-415: the files inside the game's disks (S_DFILES). Opened from the last row of 「세이브 관리」 while no game runs. Taking out only reads. Putting in (□) works on a copy of the disk that replaces the old one when it was read back well (dfiles_host.h). */
inline void Ui::df_open() {
    df_sub = false; df_puts.clear(); df_rows.clear(); df_msg.clear(); df_nchg = 0; if (env.df_list) env.df_list(cur, df_rows); for (auto & r : df_rows) if (r.changed) df_nchg++;
    df_unk = false; for (auto & r : df_rows) if (!r.known) df_unk = true;
    df_multi = false; for (auto & r : df_rows) if (r.disk != df_rows[0].disk) df_multi = true; go(S_DFILES, 0); }
inline std::vector<std::string> Ui::df_text(std::vector<uint32_t> * col) const {
    std::vector<std::string> r; char b[40]; snprintf(b, sizeof b, " (%d)", df_nchg); r.push_back(std::string(phr_("df_all")) + b); if (col) col->push_back(df_nchg ? YL : GY);
    for (auto & x : df_rows) { r.push_back(std::string(x.changed ? "\xE2\x97\x86 " : x.gone ? "- " : x.known ? "  " : "? ") + x.path); if (col) col->push_back(x.changed ? YL : x.gone ? GY : CY); }
    return r; }
static std::string df_n_(std::string s, int n) { const size_t q = s.find("{N}"); if (q != std::string::npos) s.replace(q, 3, std::to_string(n)); return s; }
inline const char * Ui::df_warn(const DfRow & x, const DfPut & p) { return p.kind || x.gone ? "" : p.same ? phr_("dfp_same") : p.when < x.when ? phr_("dfp_newer") : p.when == x.when ? phr_("dfp_diff") : ""; }
inline void Ui::d_dfput(Canvas & c) {   /* the list of what can be put in for one file */
    const DfRow & x = df_rows[(size_t)df_cur]; auto kb = [](uint32_t n) { char b[32]; if (n < 1024) snprintf(b, sizeof b, "%u B", n); else snprintf(b, sizeof b, "%u.%u KB", n / 1024, n % 1024 * 10 / 1024); return std::string(b); };
    std::vector<std::string> r; for (auto & p : df_puts) r.push_back(p.kind == 1 ? std::string(phr_("dfp_prev")) : p.kind == 2 ? std::string(phr_("dfp_first")) : p.kind == 3 ? df_n_(phr_("dfp_all"), p.n) + "  " + p.label : p.label);
    const DfPut & p = df_puts[(size_t)(sel < (int)df_puts.size() ? sel : 0)]; const std::string on_ = x.gone ? std::string(phr_("dfp_absent")) : x.when + "  " + kb(x.size), w0 = std::string(phr_("dfp_disk")) + "  " + on_;
    const std::string warn = p.kind == 3 ? std::string(phr_("dfp_set")) : p.kind ? std::string(phr_("dfp_lose")) : p.n > 1 ? df_n_(phr_("dfp_more"), p.n - 1) : std::string(df_warn(x, p));
    if (pb_on(c, in_game)) { std::vector<PBRow> v; for (size_t i = 0; i < r.size(); i++) { PBRow w; w.a = r[i]; w.b = df_puts[i].kind ? std::string() : df_puts[i].when + "  " + kb(df_puts[i].size); v.push_back(w); } std::vector<std::string> hd; hd.push_back(phr_("dfp_title")); std::vector<std::string> ft; ft.push_back(warn.empty() ? w0 : warn); pb_draw(*this, c, v, sel, hd, ft); return; }
    titlebar(c, phr_("dfp_title")); rbox(c, 16, 24, 288, 296, WH, phr_("dfp_title")); rowlist(c, 40, 46, 250, 11, r, sel, 24);
    rbox(c, 320, 24, 304, 296, WH, phr_("인포메이션")); int yy = 48; auto ln = [&](const std::string & s, uint32_t cc) { if (s.empty()) return; text(c, 336, yy, fit(s, 276), cc, K); yy += 24; }; ln(fit_tail(x.path, 276), WH); yy += 6; ln(phr_("dfp_disk"), WH); ln("  " + on_, CY); if (!p.kind) { yy += 6; ln(phr_("dfp_file"), WH); ln("  " + p.when + "  " + kb(p.size), CY); } else if (p.kind == 3) { yy += 6; ln(phr_("dfp_file"), WH); ln("  " + p.label, CY); } yy += 8; for (auto & w_ : wrap_words(warn, 276)) ln(w_, YL); if (p.kind == 3) { yy += 4; const int room = (300 - yy) / 24, n = (int)p.set.size(); for (int i = 0; i < n && i < room; i++) ln(i == room - 1 && n > room ? df_n_(phr_("dfp_etc"), n - i) : "  " + p.set[(size_t)i].second, CY); }   /* what goes in */
    desc(c, 328, 44, { std::string(phr_(p.kind == 1 || p.kind == 2 ? "dfp_qback" : "dfp_desc")) }, -1, phr_("dfp_help")); helpline(c, phr_("dfp_help"));
}
inline void Ui::d_dfiles(Canvas & c) {
    if (df_sub) { d_dfput(c); return; }
    const UiGame * gm = game(); std::vector<uint32_t> col; std::vector<std::string> r = df_text(&col); const DfRow * x = sel > 0 && sel <= (int)df_rows.size() ? &df_rows[(size_t)sel - 1] : NULL;
    auto kb = [](uint32_t n) { char b[32]; if (n < 1024) snprintf(b, sizeof b, "%u B", n); else snprintf(b, sizeof b, "%u.%u KB", n / 1024, n % 1024 * 10 / 1024); return std::string(b); };
    if (pb_on(c, in_game)) { std::vector<PBRow> v; for (size_t i = 0; i < r.size(); i++) { PBRow w; w.a = r[i]; w.b = i ? df_rows[i - 1].when + "  " + kb(df_rows[i - 1].size) : std::string(phr_("df_all2")); w.dim = i == 0 && !df_nchg; v.push_back(w); }
        std::vector<std::string> hd; hd.push_back(phr_("df_title")); std::vector<std::string> ft; if (!df_msg.empty()) ft.push_back(df_msg); pb_draw(*this, c, v, sel, hd, ft); return; }
    titlebar(c, phr_("df_title")); rbox(c, 16, 24, 336, 296, WH, gm ? ttl_suf(*gm, phr_("df_title"), 300).c_str() : phr_("df_title")); rowlist(c, 40, 46, 300, 11, r, sel, 24, &col);
    rbox(c, 368, 24, 256, 296, WH, phr_("인포메이션")); int yy = 48; auto ln = [&](const std::string & s, uint32_t cc) { text(c, 384, yy, fit(s, 228), cc, K); yy += 22; };
    if (x) { ln(fit_tail(x->path, 228), WH); ln(kb(x->size), CY); ln(x->when, CY); if (df_multi) ln(fit_tail(x->disk, 228), CY); yy += 8; if (x->gone) { for (auto & w_ : wrap_words(phr_("df_gone"), 228)) ln(w_, YL); } else if (x->older) { for (auto & w_ : wrap_words(phr_("df_older"), 228)) ln(w_, YL); } else ln(phr_(x->changed ? "df_changed" : x->known ? "df_same" : "df_unk1"), x->changed ? YL : GY); }
    else { ln(phr_("df_all"), YL); ln(phr_("df_all2"), WH); }
    desc(c, 328, 44, { df_msg.empty() ? std::string(phr_(df_unk ? "df_unk" : "df_desc")) : df_msg }, -1, phr_("df_help")); helpline(c, phr_("df_help"));
}
inline void Ui::k_dfiles(UKey k, Act &) {
    if (df_sub) { if (k == UK_CANCEL) { df_sub = false; sel = df_cur + 1; return; } if (k != UK_OK || sel >= (int)df_puts.size()) return; const DfPut & p = df_puts[(size_t)sel]; const DfRow & x = df_rows[(size_t)df_cur];
        auto kb = [](uint32_t n) { char b[32]; if (n < 1024) snprintf(b, sizeof b, "%u B", n); else snprintf(b, sizeof b, "%u.%u KB", n / 1024, n % 1024 * 10 / 1024); return std::string(b); };
        if (p.kind == 3) yn_open(S_DFILES, YN_DFPUT, df_n_(phr_("dfp_all"), p.n) + "  " + p.label, phr_("dfp_set"), phr_("dfp_q"), sel);
        else if (p.kind) yn_open(S_DFILES, YN_DFPUT, phr_(p.kind == 1 ? "dfp_prev" : "dfp_first"), phr_("dfp_lose"), phr_("dfp_q"), sel);
        else yn_open(S_DFILES, YN_DFPUT, std::string(phr_("dfp_disk")) + "  " + (x.gone ? std::string(phr_("dfp_absent")) : x.when + "  " + kb(x.size)), std::string(phr_("dfp_file")) + "  " + p.when + "  " + kb(p.size), std::string(df_warn(x, p)) + (df_warn(x, p)[0] ? " " : "") + (p.n > 1 ? df_n_(phr_("dfp_more"), p.n - 1) + " " : std::string()) + phr_("dfp_q"), sel);
        return; }
    if (k == UK_OK && sel > 0 && sel <= (int)df_rows.size() && df_rows[(size_t)sel - 1].gone) k = UK_SQ;   /* there is nothing on the disk to take out */
    if (k == UK_SQ && sel > 0 && sel <= (int)df_rows.size()) { df_cur = sel - 1; df_puts.clear(); if (env.df_vers) env.df_vers(cur, df_rows[(size_t)df_cur], df_puts); if (df_puts.empty()) df_msg = phr_("dfp_none"); else { df_sub = true; sel = 0; } return; }
    if (k == UK_SQ && sel == 0) { df_msg = phr_("dfp_pick"); return; }   /* K-420: say what to do instead of nothing */
    if (k == UK_LEFT || k == UK_RIGHT) { const int n = (int)df_rows.size() + 1; sel = clampi(sel + (k == UK_LEFT ? -10 : 10), 0, n - 1); return; }
    if (k == UK_CANCEL) { go(S_SAVE, 0); slotsel = sv_rows() - 1; return; }
    if (k != UK_OK && k != UK_TRI) return; std::vector<int> v;
    if (k == UK_TRI || sel == 0) { for (size_t i = 0; i < df_rows.size(); i++) if (df_rows[i].changed) v.push_back((int)i); } else v.push_back(sel - 1);
    df_msg = v.empty() ? std::string(phr_(df_unk ? "df_unk" : "df_none")) : env.df_get ? env.df_get(cur, df_rows, v) : std::string();
    if (k == UK_TRI || sel == 0) { int n = 0; for (auto & r : df_rows) if (r.older) n++; if (n) { std::string t = v.empty() ? std::string() : df_msg.substr(0, df_msg.find(": ")); if (!t.empty()) t += '.'; df_msg = t + (t.empty() ? "" : " ") + df_n_(phr_("df_older_n"), n) + " " + phr_("df_older_ask"); } }   /* say what "all" left out */
}
