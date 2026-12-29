#pragma once
/* screens/tags.h -- t822: 줄 꼬리표 도우미. 출하값 판정(값이 Settings 기본값과 같은가) · 예외 N작품(전역 줄을 따로 쓰는 작품 수). */
inline bool kh_factory_row(bool screen_page, int id, const Settings & s) {
    const Settings d;
    if (screen_page) {
        switch (id) { case 1: return s.ratio == Settings::factory_ratio(); case 2: return s.shader == d.shader; case 3: return s.scan == d.scan; case 4: return s.mask == d.mask;   /* K-369: 비율 출하값 */
                      case 5: return s.bleed == d.bleed; case 6: return s.glow == d.glow; case 7: return s.curve == d.curve; case 16: return s.vpos == d.vpos; case 17: return s.vofs == d.vofs; case 18: return s.bosd == d.bosd; case 20: return s.backpos == d.backpos; case 21: return s.menuflat == d.menuflat; case 22: return s.menu_ar == d.menu_ar; case 23: return s.dualscr == d.dualscr; case 24: return s.burnmin == d.burnmin; default: return false; }   /* K-092: 21 모양 · K-103: 22 메뉴 화면비 · K-367: 24 번인 방지 */
    }
    switch (id) {
    case 1: return s.bgm == d.bgm;   case 2: return s.se == d.se;   case 36: return s.vo == d.vo;
    case 70: return s.vol_fm == d.vol_fm;   case 71: return s.vol_ssg == d.vol_ssg;   case 72: return s.vol_ssgv == d.vol_ssgv;
    case 73: return s.vol_rhy == d.vol_rhy;   case 74: return s.vol_adp == d.vol_adp;   case 75: return s.vol_p86 == d.vol_p86;
    case 76: return s.vol_cd == d.vol_cd;   case 80: return s.vol_midi == d.vol_midi;   /* K-009 */   case 78: return s.fmresp == d.fmresp;   /* zz15 */   /* M15c */   case 79: return s.midi_sf == d.midi_sf;   /* K-007 */   case 82: return s.midi_synth == d.midi_synth;   /* K-071: 82행 */   case 83: return s.midi_reverb == d.midi_reverb;   /* K-109: 83행 */   case 84: return s.midi_chorus == d.midi_chorus;   /* K-109: 84행 */   case 85: return s.midi_extdev == d.midi_extdev;   /* K-173: 85행 */
    case 5: return s.bmult == d.bmult;   case 6: return s.bmode == d.bmode;   case 7: return s.bsound == d.bsound;
    case 8: return s.boot == d.boot;   case 9: return s.bosd == d.bosd;   case 10: return s.ovbtn == d.ovbtn;
    case 16: return s.dsnd == d.dsnd;   case 17: return s.dvol == d.dvol;   case 18: return s.cpuspd == d.cpuspd;
    case 19: return s.pwrseq == d.pwrseq;   case 20: return s.hddhum == d.hddhum;   case 21: return s.hvol == d.hvol;
    case 22: return s.ovpos_mode == d.ovpos_mode;   case 23: return s.ovpos_edge == d.ovpos_edge;
    case 24: return s.ovpos_align == d.ovpos_align;   case 25: return s.ovpos_free == d.ovpos_free;
    case 26: return s.mclick == d.mclick;   case 48: return s.ovsize == d.ovsize;   case 49: return s.ovalpha == d.ovalpha;   case 50: return s.ovauto == d.ovauto;   case 67: return s.topctl == d.topctl;   case 68: return s.appicon == d.appicon;   case 69: return s.padlayout == d.padlayout;   case 52: return s.touchbar == d.touchbar && s.tstyle == d.tstyle;   case 53: return s.touchmode == d.touchmode;   case 54: return s.touchdir == d.touchdir && s.touchdir2 == d.touchdir2;
    case 29: return s.touchfx == d.touchfx;   case 30: return s.tfxsz == d.tfxsz;   case 31: return s.tfxmouse == d.tfxmouse;
    case 32: return s.tmouse == d.tmouse;   case 33: return s.backpos == d.backpos;
    case 34: return s.vibe == d.vibe;   case 35: return s.vibe_pct == d.vibe_pct;
    default: return false; }
}
