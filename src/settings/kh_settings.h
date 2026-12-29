#pragma once
/* kh_settings.h -- S5: ui::Settings 구조체·옛 형식 변환(fx_*)·settings.ini 한 구역 읽기/쓰기(ini_put·ini_set). kh_ui.h 에서 코드 그대로 옮김, 네임스페이스 ui:: 유지(이름 정리는 S7) */
#include "app/kh_datadir.h"  /* K-171b: kh_user_has·kh_rom_pair (표시용 병합 판정) */
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <map>
#include <vector>
#include <algorithm>
namespace ui {
/* K-297: 배경 효과 기본 켬(bgfx=1)으로 되살림 — K-293 시험 스위치·헬퍼 제거. 저장 키는 bgfx2(아래 로드/저장 참조). */
/* ---- 설정 (전역 + 작품별 덮어쓰기) */
struct Settings {
    int ratio = 0;      /* 0 4:3  1 16:10  2 정수배 (멤버 기본값 0 = ratio 줄이 없는 기존 settings.ini 는 전처럼 4:3) */
    static int factory_ratio() { return 1; }   /* K-369: 출하 기본 비율 16:10 — 새로 까신 분(설정 파일 없음)과 「출하 시 설정」에만 쓴다. 모든 기본값 자리(로드·리셋·출하값 표시·초기 fit)가 이 한 곳에서 나온다 */
    int shader = 0;     /* t48c: 필터 0 sharp 2 nearest. 1 = 옛 crt 프리셋: 파일에서 읽을 때만 나오며 「sharp + 효과 켬」으로 바뀐다 */
    int curve = 0;      /* 0..10 → 곡면 0.00..0.10 */
    int scan = 0;      /* t48c: 주사선 0..10 (0 = 끔, 1..10 → 옛 SCANLINE 2+n) */       /* 0..10 */
    int mask = 0;      /* t48c: 마스크 0..10 (0 = 끔, n → 옛 CGWG n*0.05) */       /* 0 꺼짐 1 약 2 중 3 강 */
    int glow = 0;       /* t48c (#625): 빛 번짐 0..10 (0 = 끔) */
    int bleed = 0;      /* t48c: 이제 「RGB 번짐」 0..10 (컨버전스 어긋남 + 가로 번짐). 옛 「번짐」은 RGB 번짐 + 빛 번짐 같은 값으로 변환 */      /* t42(#311): 0..10 → 번짐(실물 RGB 모니터 결함: 컨버전스·가로 번짐·형광체 번짐) 0.0..1.0, 0 = 끔 */
    int bgm = 8;        /* 0..8 */
    int se = 8;         /* 0..8 */
    int vo = 8;         /* t831: 음성·PCM(PCM86·ADPCM) 0..8 - 옛 설정은 읽을 때 옛 se 값을 이어받는다 */
    int vol_fm = 100, vol_ssg = 100, vol_ssgv = 100;   /* M15c (#4998): 통로 입구 게인 0..100, 기본 100 */
    int vol_rhy = 100, vol_adp = 100, vol_p86 = 100, vol_cd = 100;   /* M15c: 리듬·ADPCM·PCM86·CD */
    int vol_midi = 100;   /* K-009: MIDI 통로 입구 게인 0..100, 기본 100 (게임별 masked, fbit 51) */
    unsigned ch_seen = 0;   /* M15c: 걸린 통로 마스크 bit0..6 (0 FM 1 SSG 2 SSG음성 3 리듬 4 ADPCM 5 PCM86 6 CD) + K-009 bit7 MIDI */
    int device = 0;     /* 0 기본 장치 */
    int midi_path = 0;    /* K-006: MIDI 경로 0=미지정·전역 따름 1=기본 GM 2=사용자 SF 3=ROM 음원 */
    int midi_synth = 0;   /* K-066: MIDI 음원 0=GM 1=MT-32 (게임별, fbit 52). 기본 GM. ROM 없으면 GM으로 폴백. K-083: 2=CM-32L 추가(1의 뜻 그대로). K-173: 3=외부 MIDI 장치 (윈도만, 안드에서는 GM 취급) */
    std::string midi_extdev;   /* K-173: 외부 MIDI 장치 선택 ("" = 기본 매퍼, "N" = N번 장치, 이름 부분일치도 됨, "delaysysex" 토큰 가능, 게임별 fbit 55). 윈도만 보이고 안드에서는 저장만 됨 */
    int midi_reverb = 2;   /* K-109: MIDI 리버브 0 끔 1 약 2 기본 3 강 (게임별, fbit 53). 기본 2 = 기존과 같은 소리 */
    int midi_chorus = 2;   /* K-109: MIDI 코러스 0 끔 1 약 2 기본 3 강 (게임별, fbit 54). 기본 2 = 기존과 같은 소리. munt에는 없음 */
    std::string midi_sf;   /* K-007: 게임별 선택 사운드폰트 파일명(빈칸 = 자동·목록 첫째). 저장 키 midi_sf, fbit 50 */
    int pad = 0;        /* 0 일본식 ○결정 */
    int bmult = 1;      /* 0..4 = x2 x3 x4 x6 x8 */
    int bmode = 2;      /* 0 홀드 1 토글 2 둘 다 */
    int boot = 0;       /* 0 켬 1 끔 */
    int bosd = 1;       /* 배속 표시(오른쪽 위 ▶▶) 0 끔 1 켬 */
    int fpsd = 0; int cpucore = 1; int fmresp = 0; /* zz15: FM 보드 응답 0 자동 1 항상 ff 2 상태값 (개별 비트 48) */   /* v076y: 작품별 CPU 코어 0 호환 1 빠름(개별 비트 31, ini 키 cpucore_game). 전역 값은 android.ini cpucore_android(ov::g_cpucore) */
    int cpuspd = 0;   /* t665: 0 표준 1 빠름 2 매우빠름 3 최대 */       /* FPS / speed display 0 off 1 on (ini key fpsdisp) */
    int stk_l = 1, stk_r = 2, dz_l = 0, dz_r = 0, stk_sp = 2;   /* #624: stick role 0 off 1 d-pad 2 mouse (K-144: left default d-pad, right default mouse); deadzone level 0 default .. 3 largest; mouse speed 1 slow .. 3 fast */
    int bgfx = 13, bgspd = 0, bgbri = 1;   /* K-422: the default is snow (13). kx-bg: menu background effect (global only): 0 off 1 stars 2 twinkle 3 warp 4 noise 5-12 bars,sine,liss,tunnel,rain,speed,plasma,moire / speed / brightness */
    int phos = 0;       /* t662 (#635): phosphor bundle: beam width (bits 0-1) | breathing << 4 | glow << 6 | persistence << 8 (3 bits, 0..5 = off/8/12/18/27/40 ms; #S1). Old files kept persistence in bits 2-3 (0..3 = off/40/90/160 ms) - phos_norm() moves it. 0 = all off */
    static int phos_norm(int v) {   /* #S1: clamp + move an old-format persistence (bits 2-3) to bits 8-10: old 40 -> 27 ms, old 90/160 -> 40 ms */
        v = v < 0 ? 0 : v > 2047 ? 2047 : v; int lg = (v >> 2) & 3;
        if (lg) { v &= ~(3 << 2); if (((v >> 8) & 7) == 0) v |= (lg == 1 ? 4 : 5) << 8; }
        return v;
    }
    int kbshader = 0;   /* t46z (#548): 화면 키보드·버튼·배속·OSD 에 셰이더 적용 0 안 함(기본) 1 적용 */
    int kbbtn = 1;      /* t46x: 화면 키보드 토글 버튼 표시 0 숨김 1 표시 */
#if defined(__ANDROID__)
    int ovbtn = 1;      /* t52f (#132): 오버레이 버튼 줄(메뉴·저장·불러오기·배속·키보드) 표시 0 숨김 1 표시 */
#else
    int ovbtn = 0;      /* t52f (#132): 윈도 기본 숨김, 안드 표시 유지 0 숨김 1 표시 */
#endif
    int ovpos_mode = 0;   /* E2R: 0 align 1 free */
    int ovpos_edge = 0;   /* E2R: 0 bottom 1 top 2 left 3 right */
    int ovpos_align = 0;  /* E2R: horiz 0 left 1 mid 2 right, vert 0 top 1 mid 2 bot */
    int ovpos_free = 0;   /* E2R: free pos 0..100 */
    int ovsize = 1;       /* t848: 오버레이 크기 0 작게 1 보통 2 크게 3 아주 크게 (전역 전용) */
    int ovalpha = 1;      /* t848: 오버레이 평소 진하기 0 연하게 1 보통 2 진하게 3 항상 진하게 (전역 전용) */
    int touchmode = 1;    /* t862a: 터치 모드 0 키보드 1 키보드+마우스 (t864: 새 설치 기본 = 키보드+마우스) */
    int touchui = -1;     /* K-420: 0 simple touch layout 1 the older ones; -1 = not decided yet (gh_ts_on) */
    int touchdir = 0;     /* t862a: 방향 입력(키보드 모드) 0 십자 1 아날로그 */
    int touchdir2 = 1;    /* t862b: 방향 입력(키보드+마우스 모드) — 기본 떠다니는 스틱 */
    int tstyle = 0;       /* K-422: 화면 단추 모양 0 테두리 1 글씨만 (전역 전용) */
    int touchbar = 1;     /* t860: 터치 키 표시 0 꺼짐 1 켜짐 (전역 전용, 패드 연결과 무관) */
    int tstick = 0, tmmode = 0, taccel = 1, tsens = 1, trclick = 0;   /* t862f: 스틱 조종 0 방향키 1 마우스 · 마우스 방식 0 트랙패드 1 길게 누름 · 가속 0 끔 1 약 2 강 · 감도 0~2 · 두 손가락 탭 우클릭 */
    int ovauto = 0;       /* t848: 패드 연결 시 오버레이 자동 숨김 0 끔 1 켬 (전역 전용) */
    int vpos = 0;         /* t848: 16:10 일 때 게임 화면 세로 위치 0 가운데 1 위 2 아래 (전역 전용) */
    int vofs = 0;         /* v076c #3841: 16:10 일 때 게임 화면 세로 이동(PC-98 도트 단위, -40 위 ~ +40 아래). 작품별 값 가능(비트 30) */
    int topctl = -1;      /* v076c #3851: 위 화면 조작 표시 -1 자동 0 끔 1 켬 (전역 전용) */
    int appicon = 0;      /* v076c #3852: 앱 아이콘 0 B(베이지·기본) 1 A(검정) — 안드로이드·전역 전용 */
    int padmode = 0;      /* v076k: 아래 화면 배치 전환 0 배치1 1 배치2(키보드 없음) — 안드로이드·전역 전용 (K-025: 1+kbswap 1 = 새 배치, 저장 키 그대로) */
    int kbswap = 0;       /* v076zq #4102-28/29: 키보드·트랙패드 위아래 0 키 위(트랙패드 아래, 기본) 1 트랙패드 위 */
    int dualscr = 1;      /* K-339: 화면 구성 1 듀얼(기본, 보조 화면에 조작판) 0 싱글(보조 화면을 안 씀 — 다른 앱이 쓸 수 있음) — 안드로이드·전역 전용 */
    int burnmin = 2;      /* K-367: 번인 방지 0 끔 1 1분 2 3분(기본) 3 10분 — 늘 전역(ini_put만, 작품 마스크 없음) */
    int burnsec_test = 0; /* K-367: 시험용 - 설정 화면에 안 보임. >0이면 burnmin 대신 이 초수를 쓴다 (settings.ini burnsec_test) */

    int padlayout = 0;    /* v076e: 아래 화면 배치 0 트랙패드 있음(기본) 1 없음 — 안드로이드·전역 전용 (ini 키 padlayout_ui) */
    int cpage = 0;        /* K-095: C 두 판 중 보이는 판 0=1판 1=2판 (전역, ini 키 cpage) */
    int padbtn = 2;     // virtual pad in the side bands: 0 off, 1 on, 2 auto (on with a touch screen and no real pad)
    int bsound = 2;     /* r017 배속 중 소리: 0 끔 1 빠르게(음높이 상승) 2 음높이 유지 */
    int dsnd = 2;       /* #641: disk drive sound 0 off 1 seek only 2 on (t798: 슨상 결정 2026-11-14 - 기본 켬) */
    int dvol = 1;       /* #641: disk sound volume 0..8 (K-045: 기본 4→1, 새 설치·초기화에만 반영) */
    int pwrseq = 2;   /* t807: 0 끔 1 짧게 2 길게(기본 길게 - 슨상 2026-11-15) */
    int hddhum = 1;   /* t673: 0 끔 1 게임 중만 2 메뉴 포함(기본 1) */
    int hvol = 2;     /* t667: 0..8(기본 2, K-045: 3→2, 새 설치·초기화에만 반영) */
    int vibe = 1;   /* t794: 진동 0 끔 1 켬(전역 전용, ini 키 vibe_menu) */
    int vibe_pct = 100;   /* t798: 진동 세기 20..300 %(기본 100 = 지금 세기, 전역 전용) */
    int zzdiag = 0;   /* v076zz14: 진단 로그 0 끔(기본) 1 켬(전역 전용, 설정>진단 화면에서 바꿈) */
    int mclick = 1;   /* E1R: 0 끔 1 켬(기본 켬, 전역 전용) */
    int touchfx = 1;   /* kx-touch: 터치 표시 0 끔 1 도트(기본 켬, 전역 전용) */
    int backpos = 0;   /* kx-touch: 뒤로 화살표 위치 0 좌상 1 우상 2 좌하 3 우하 4 숨김(전역 전용) */
    int tfxsz = 0;     /* kx-touch: 터치 표시 크기 0 작게 1 크게 */
    int tfxmouse = 0;  /* kx-touch: 윈도 마우스 클릭에도 표시 0 끔(기본) 1 켬 */
    int tmouse = 0;    /* kx-touch: 게임 마우스 터치 방식 0 트랙패드(기본) 1 절대 위치 */
    int shim = 2;       /* build 7: menu text shimmer 0 off 1 per letter 2 per dot (global only) */
    int menuflat = 0;   /* K-092: 메뉴 모양 0 기본(테두리·칸·버튼 상자 있음) 1 플랫(글자+화살표만). K-092b: 2 플랫(가운데)(한 덩어리 화면 중앙) (전역 전용) */
    int menu_ar = 0;    /* K-103: 메뉴 화면비 0 16:10 정본(정사각 픽셀, 가로 누르기 없음) 1 4:3판(가로 1/1.2 누름). 전역 전용. 게임 화면 비율 ratio(kh_settings.h:12)와 다름 — ratio는 게임 그림 비율만 정하고 메뉴 판은 이 값이 정한다. 기본 0 */
    int shim_amp = 4, shim_spd = 3, shim_glow = 6, shim_col = 0;   /* strength 1..10, speed 1..10, glow 0..10, color 0 green 1 amber 2 white 3 cyan */
    bool lmode = false, lseen = false; int l_sh = 0, l_scan = 5, l_mask = 1, l_bleed = 0, l_curve = 4;   /* t48c: 옛 형식(fx=1 표지 없음) 파일을 읽는 동안만 쓰는 칸. 끝나면 fx_finish 가 새 칸으로 옮긴다 */
    float curve_f() const { return curve * 0.01f; }
    float glow_f() const { return glow * 0.1f; }
    int ph_beam() const { return phos & 3; }  int ph_pers() const { return (phos >> 8) & 7; }  int ph_breath() const { return (phos >> 4) & 3; }  int ph_glow() const { return (phos >> 6) & 3; }
    float bleed_f() const { return bleed * 0.1f; }
    float scan_f() const { return scan / 10.0f; }
    float mask_f() const { return (mask < 0 ? 0 : mask > 10 ? 10 : mask) * 0.05f; }   /* t48c: 옛 마스크 1/2/3 = 0.15/0.3/0.5 = 새 3/6/10 단계 */
    int boost_x() const { static const int x[5] = { 2, 3, 4, 6, 8 }; return x[bmult < 0 ? 0 : bmult > 4 ? 4 : bmult]; }
    int bs_gain256() const { return boost_x() >= 3 ? 205 : 256; }   /* x3 이상은 조금 낮춤(-2 dB) */
    float se_gain() const { return se / 8.0f; }
    float vo_gain() const { return vo / 8.0f; }
    float bgm_gain() const { return bgm / 8.0f; }
};
/* t48c (#639 ①): 옛 설정(shader=1 crt 프리셋 + scan/mask/bleed) → 새 설정(필터 + 효과). 같은 그림이 나오게 옮긴다 */
static inline int fx_mask_leg(int m) { static const int t[4] = { 0, 3, 6, 10 }; return t[m < 0 ? 0 : m > 3 ? 3 : m]; }
inline void fx_begin(Settings & s) { s.lmode = true; s.lseen = false; s.l_sh = 0; s.l_scan = 5; s.l_mask = 1; s.l_bleed = 0; s.l_curve = 4; }
inline void fx_finish(Settings & s) {
    if (!s.lmode) return; s.lmode = false; if (!s.lseen) return; s.lseen = false;
    if (s.l_sh == 1) { s.shader = 0; s.scan = s.l_scan < 1 ? 1 : s.l_scan; s.mask = fx_mask_leg(s.l_mask); s.bleed = s.l_bleed; s.glow = s.l_bleed; s.curve = s.l_curve; }   /* 옛 번짐 = RGB 번짐 + 빛 번짐 같은 값(가장자리 가중 컨버전스 포함, 화소 동일) */
    else { s.shader = (s.l_sh == 2) ? 2 : 0; s.scan = 0; s.mask = 0; s.bleed = 0; s.glow = 0; s.curve = 0; }   /* 옛 sharp/nearest 에서는 효과가 안 먹었다 */
}

/* ---- 설정 파일 (settings.ini) -- 전역 [global] + 작품별 [id] */
static void ini_put(FILE * f, const Settings & s) {
    fprintf(f, "fx=1\nratio=%d\nshader=%d\ncurve=%d\nbleed=%d\nglow=%d\nscan=%d\nmask=%d\nbgm=%d\nse=%d\ndevice=%d\npad=%d\nbmult=%d\nbmode=%d\nboot_global=%d\nbosd=%d\nbsound=%d\nkbbtn=%d\nkbshader=%d\novbtn=%d\npadbtn=%d\n", s.ratio, (((s.shader == 2 || s.shader == 3) ? s.shader : 0)), s.curve, s.bleed, s.glow, s.scan, s.mask, s.bgm, s.se, s.device, s.pad, s.bmult, s.bmode, s.boot, s.bosd, s.bsound, s.kbbtn, s.kbshader, s.ovbtn, s.padbtn);
    fprintf(f, "shim=%d\nshim_amp=%d\nshim_spd=%d\nshim_glow=%d\nshim_col=%d\n", s.shim, s.shim_amp, s.shim_spd, s.shim_glow, s.shim_col);
    fprintf(f, "menuflat=%d\n", s.menuflat);   /* K-092: 메뉴 모양(전역 전용) */
    fprintf(f, "menu_ar=%d\n", s.menu_ar);   /* K-103: 메뉴 화면비 0 16:10 / 1 4:3 (전역 전용, 기본 0) */
    fprintf(f, "sk_l=%d\nsk_r=%d\ndz_l=%d\ndz_r=%d\nsk_sp=%d\n", s.stk_l, s.stk_r, s.dz_l, s.dz_r, s.stk_sp);
    fprintf(f, "phos=%d\n", s.phos);
    fprintf(f, "bgfx3=%d\nbgspd=%d\nbgbri=%d\n", s.bgfx, s.bgspd, s.bgbri);   /* K-297: 저장 키 bgfx2 (0.8.1 강제 0 저장값 이관) */
    fprintf(f, "dsnd=%d\ndvol=%d\n", s.dsnd, s.dvol);
    fprintf(f, "pwrseq=%d\nhddhum=%d\nhvol=%d\n", s.pwrseq, s.hddhum, s.hvol);   /* t667 */
    fprintf(f, "vibe_menu=%d\n", s.vibe);   /* t794 (K-001: settings.ini vibe_menu, android.ini vibe_android 와 구분) */
    fprintf(f, "vibe_pct=%d\n", s.vibe_pct);   /* t798 */
    fprintf(f, "zzdiag=%d\n", s.zzdiag);   /* v076zz14 */
    fprintf(f, "vo=%d\n", s.vo);
    fprintf(f, "vol_fm=%d\nvol_ssg=%d\nvol_ssgv=%d\nvol_rhy=%d\nvol_adp=%d\nvol_p86=%d\nvol_cd=%d\nvol_midi=%d\n", s.vol_fm, s.vol_ssg, s.vol_ssgv, s.vol_rhy, s.vol_adp, s.vol_p86, s.vol_cd, s.vol_midi); fprintf(f, "fmresp=%d\n", s.fmresp);   /* M15c / zz15 */   /* t831: 음성·PCM (se 바로 뒤가 아니어도 읽을 때 se→vo 복사 뒤에 덮어쓴다) */   /* K-009: vol_midi */
    fprintf(f, "mclick=%d\n", s.mclick);   /* E1R */
    fprintf(f, "touchfx=%d\ntfxsz=%d\ntfxmouse=%d\ntmouse=%d\n", s.touchfx, s.tfxsz, s.tfxmouse, s.tmouse);   /* kx-touch */
    fprintf(f, "backpos=%d\n", s.backpos);   /* kx-touch */
    fprintf(f, "cpuspd=%d\n", s.cpuspd);   /* t665 */
    fprintf(f, "ovpos_mode=%d\novpos_edge=%d\n", s.ovpos_mode, s.ovpos_edge);   /* E2R */
    fprintf(f, "ovpos_align=%d\novpos_free=%d\n", s.ovpos_align, s.ovpos_free);   /* E2R */
    fprintf(f, "ovsize=%d\novalpha=%d\novauto=%d\nvpos=%d\n", s.ovsize, s.ovalpha, s.ovauto, s.vpos);   /* t848 */
    fprintf(f, "vofs=%d\ntopctl=%d\nappicon=%d\npadlayout_ui=%d\npadmode=%d\nkbswap=%d\ndualscr=%d\n", s.vofs, s.topctl, s.appicon, s.padlayout, s.padmode, s.kbswap, s.dualscr);   /* v076c (K-001: settings.ini padlayout_ui, android.ini padlayout_android 와 구분) */
    fprintf(f, "burnmin=%d\n", s.burnmin);   /* K-367: 번인 방지 (전역 전용) */
    if (s.burnsec_test > 0) fprintf(f, "burnsec_test=%d\n", s.burnsec_test);   /* K-367: 시험용 초 단위 - 켜졌을 때만 남긴다 */
    fprintf(f, "cpage=%d\n", s.cpage);   /* K-095: C 판 상태 */
    fprintf(f, "touchbar=%d\ntstyle=%d\n", s.touchbar, s.tstyle);   /* t860 */
    if (s.touchui >= 0) fprintf(f, "touchui=%d\n", s.touchui);
    fprintf(f, "touchmode=%d\n", s.touchmode); fprintf(f, "touchdir=%d\n", s.touchdir); fprintf(f, "touchdir2=%d\n", s.touchdir2); fprintf(f, "tstick=%d\n", s.tstick); fprintf(f, "tmmode=%d\n", s.tmmode); fprintf(f, "taccel=%d\n", s.taccel); fprintf(f, "tsens=%d\n", s.tsens); fprintf(f, "trclick=%d\n", s.trclick);   /* t862a/b */
    fprintf(f, "fpsdisp=%d\n", s.fpsd ? 1 : 0);   /* 0 도 쓴다: 작품 구역은 전역 값을 먼저 복사하므로 줄이 없으면 전역 켬이 새어 든다 */
    fprintf(f, "midi_path=%d\n", s.midi_path);   /* K-006: MIDI 경로 0 따름 1 기본GM 2 사용자SF 3 ROM음원 */
    fprintf(f, "midi_synth=%d\n", s.midi_synth);   /* K-066: MIDI 음원 0 GM 1 MT-32 (기본 GM). K-083: 2 CM-32L. K-173: 3 외부(윈도만) */
    if (!s.midi_extdev.empty()) fprintf(f, "midi_extdev=%s\n", s.midi_extdev.c_str());   /* K-173: 빈칸이면 줄 없음(기본 매퍼) */
    fprintf(f, "midi_reverb=%d\n", s.midi_reverb);   /* K-109: MIDI 리버브 0..3 (기본 2) */
    fprintf(f, "midi_chorus=%d\n", s.midi_chorus);   /* K-109: MIDI 코러스 0..3 (기본 2) */
    if (!s.midi_sf.empty()) fprintf(f, "midi_sf=%s\n", s.midi_sf.c_str());   /* K-007: 빈칸이면 줄 없음(자동) */
}
static void ini_put_masked(FILE * f, const Settings & s, unsigned long long m) {   /* #587: 작품 구역에는 바꾼 줄만 쓴다 (비트 = Ui::fbit_of 순서) */
    if (m & (1u << 0)) fprintf(f, "ratio=%d\n", s.ratio);
    if (m & (1u << 1)) fprintf(f, "shader=%d\n", ((s.shader == 2 || s.shader == 3) ? s.shader : 0));
    if (m & (1u << 2)) fprintf(f, "curve=%d\n", s.curve);
    if (m & (1u << 3)) fprintf(f, "bleed=%d\n", s.bleed);
    if (m & (1u << 4)) fprintf(f, "glow=%d\n", s.glow);
    if (m & (1u << 5)) fprintf(f, "scan=%d\n", s.scan);
    if (m & (1u << 6)) fprintf(f, "mask=%d\n", s.mask);
    if (m & (1u << 7)) fprintf(f, "bgm=%d\n", s.bgm);
    if (m & (1u << 8)) fprintf(f, "se=%d\n", s.se);
    if (m & (1u << 29)) fprintf(f, "vo=%d\n", s.vo);
    if (m & (1ull << 40)) fprintf(f, "vol_fm=%d\n", s.vol_fm);
    if (m & (1ull << 41)) fprintf(f, "vol_ssg=%d\n", s.vol_ssg);
    if (m & (1ull << 42)) fprintf(f, "vol_ssgv=%d\n", s.vol_ssgv); if (m & (1ull << 48)) fprintf(f, "fmresp=%d\n", s.fmresp);
    if (m & (1ull << 43)) fprintf(f, "vol_rhy=%d\n", s.vol_rhy);
    if (m & (1ull << 44)) fprintf(f, "vol_adp=%d\n", s.vol_adp);
    if (m & (1ull << 45)) fprintf(f, "vol_p86=%d\n", s.vol_p86);
    if (m & (1ull << 46)) fprintf(f, "vol_cd=%d\n", s.vol_cd);
    if (m & (1ull << 51)) fprintf(f, "vol_midi=%d\n", s.vol_midi);   /* K-009: 게임별 MIDI 게인 (fbit 51) */
    if (m & (1ull << 47)) fprintf(f, "ch_seen=%d\n", (int)s.ch_seen);   /* M15c */   /* t831 */
    if (m & (1ull << 56)) fprintf(f, "tmouse=%d\n", s.tmouse);   /* K-241: 터치 방식 작품별 */
    if (m & (1u << 9)) fprintf(f, "pad=%d\n", s.pad);
    if (m & (1u << 10)) fprintf(f, "bmult=%d\n", s.bmult);
    if (m & (1u << 11)) fprintf(f, "bmode=%d\n", s.bmode);
    if (m & (1u << 12)) fprintf(f, "boot_global=%d\n", s.boot);   /* K-001: settings 작품구역 부팅연출 (작품 boot_drive 와 구분) */
    if (m & (1u << 13)) fprintf(f, "bosd=%d\n", s.bosd);
    if (m & (1u << 14)) fprintf(f, "bsound=%d\n", s.bsound);
    if (m & (1u << 15)) fprintf(f, "ovbtn=%d\n", s.ovbtn);
    if (m & (1u << 17)) fprintf(f, "sk_l=%d\n", s.stk_l);
    if (m & (1u << 18)) fprintf(f, "sk_r=%d\n", s.stk_r);
    if (m & (1u << 19)) fprintf(f, "dz_l=%d\n", s.dz_l);
    if (m & (1u << 20)) fprintf(f, "dz_r=%d\n", s.dz_r);
    if (m & (1u << 21)) fprintf(f, "sk_sp=%d\n", s.stk_sp);
    if (m & (1u << 22)) fprintf(f, "phos=%d\n", s.phos);   /* t662 (#635) */
    if (m & (1u << 23)) fprintf(f, "dsnd=%d\n", s.dsnd);   /* #641 */
    if (m & (1u << 24)) fprintf(f, "dvol=%d\n", s.dvol);
    if (m & (1u << 26)) fprintf(f, "pwrseq=%d\n", s.pwrseq);
    if (m & (1u << 27)) fprintf(f, "hddhum=%d\n", s.hddhum);
    if (m & (1u << 28)) fprintf(f, "hvol=%d\n", s.hvol);
    if (m & (1u << 16)) fprintf(f, "fpsdisp=%d\n", s.fpsd ? 1 : 0);
    if (m & (1u << 25)) fprintf(f, "cpuspd=%d\n", s.cpuspd); if (m & (1u << 31)) fprintf(f, "cpucore_game=%d\n", s.cpucore);   /* 0 도 쓴다 (T252) (K-001: settings 작품구역 작품별, android.ini cpucore_android(전역) 와 구분) */
    if (m & (1u << 30)) fprintf(f, "vofs=%d\n", s.vofs); if (m & (1ull << 32)) fprintf(f, "ovpos_mode=%d\n", s.ovpos_mode ? 1 : 0); if (m & (1ull << 33)) fprintf(f, "ovpos_edge=%d\n", s.ovpos_edge); if (m & (1ull << 34)) fprintf(f, "ovpos_align=%d\n", s.ovpos_align); if (m & (1ull << 35)) fprintf(f, "ovpos_free=%d\n", s.ovpos_free); if (m & (1ull << 36)) fprintf(f, "ovsize=%d\n", s.ovsize); if (m & (1ull << 37)) fprintf(f, "ovalpha=%d\n", s.ovalpha); if (m & (1ull << 38)) fprintf(f, "ovauto=%d\n", s.ovauto ? 1 : 0); if (m & (1ull << 39)) fprintf(f, "vpos=%d\n", s.vpos);   /* v076z: 0 도 쓴다 */   /* v076c #3841: 0 도 쓴다(전역이 0 이 아닐 때 이 작품만 0) */
    if (m & (1ull << 49)) fprintf(f, "midi_path=%d\n", s.midi_path);   /* K-006: 작품별 MIDI 경로 (fbit 49) */
    if (m & (1ull << 52)) fprintf(f, "midi_synth=%d\n", s.midi_synth);   /* K-066: 작품별 MIDI 음원 (fbit 52) */
    if (m & (1ull << 55)) { if (!s.midi_extdev.empty()) fprintf(f, "midi_extdev=%s\n", s.midi_extdev.c_str()); else fprintf(f, "midi_extdev=\n"); }   /* K-173: 작품별 외부 장치 (fbit 55, 빈칸 = 기본 매퍼) */
    if (m & (1ull << 53)) fprintf(f, "midi_reverb=%d\n", s.midi_reverb);   /* K-109: 작품별 MIDI 리버브 (fbit 53) */
    if (m & (1ull << 54)) fprintf(f, "midi_chorus=%d\n", s.midi_chorus);   /* K-109: 작품별 MIDI 코러스 (fbit 54) */
    if (m & (1ull << 50)) { if (!s.midi_sf.empty()) fprintf(f, "midi_sf=%s\n", s.midi_sf.c_str()); else fprintf(f, "midi_sf=\n"); }   /* K-007: 작품별 선택 파일명 (fbit 50, 빈칸 = 자동) */
}
static inline int midi_synth_parse(const std::string & v) {   /* K-066b: gamedb [override] 칸 값. "mt32"|"mt-32"|"gm" + 0/1 숫자. 기본 GM(0). K-083: "cm32l"|"cm-32l"|2 추가(0..2). K-173: "ext"|"external"|3 추가(0..3, 안드에서는 Begin 때 GM 취급). */
    std::string t; for (char c : v) { if (c == ' ' || c == '\t') continue; t += (char)tolower((unsigned char)c); }
    if (t == "mt32" || t == "mt-32") return 1;
    if (t == "cm32l" || t == "cm-32l") return 2;
    if (t == "gm") return 0;
    if (t == "ext" || t == "external") return 3;
    int n = atoi(t.c_str());
#ifdef _WIN32   /* K-173: 외부 선택은 윈도만 저장, 안드에서는 2로 깎음 */
    return n < 0 ? 0 : n > 3 ? 3 : n;
#else
    return n < 0 ? 0 : n > 2 ? 2 : n;
#endif
}
/* K-173: midi_extdev 문자열 정리 (앞뒤 공백·제어문자 제거, 96자). */
static inline std::string midi_extdev_norm(const std::string & v) {
    size_t b = 0; while (b < v.size() && (unsigned char)v[b] <= 0x20) b++;
    size_t e = v.size(); while (e > b && (unsigned char)v[e - 1] <= 0x20) e--;
    std::string t = v.substr(b, e - b);
    std::string o;
    for (size_t i = 0; i < t.size() && o.size() < 96; i++) {
        unsigned char c = t[i];
        if (c < 0x20 || c == 0x7F) continue;
        o += (char)c;
    }
    return o;
}
static bool ini_set(Settings & s, const std::string & k, int v) {   if (k == "fmresp") { s.fmresp = v < 0 ? 0 : v > 2 ? 2 : v; return true; }   if (k == "midi_path") { s.midi_path = v < 0 ? 0 : v > 3 ? 3 : v; return true; }   /* K-006 */   if (k == "midi_synth") {
#ifdef _WIN32   /* K-173: 0 GM 1 MT-32 2 CM-32L 3 외부. 안드는 2까지 */
        s.midi_synth = v < 0 ? 0 : v > 3 ? 3 : v; return true;
#else
        s.midi_synth = v < 0 ? 0 : v > 2 ? 2 : v; return true;
#endif
    }   /* K-066: 0 GM 1 MT-32. K-083: 2 CM-32L 추가, 기존 0/1 그대로. */
    if (k == "midi_reverb") { s.midi_reverb = v < 0 ? 0 : v > 3 ? 3 : v; return true; }   /* K-109 */   if (k == "midi_chorus") { s.midi_chorus = v < 0 ? 0 : v > 3 ? 3 : v; return true; }   /* K-109 */   if (k == "cpucore_game" || k == "cpucore") { s.cpucore = v ? 1 : 0; return true; }   /* K-001: cpucore = 옛 이름 호환 읽기 */
    if (k == "bgfx") { return true; }   /* K-297: 0.8.1 강제 0 저장값은 무시(기본 켬으로 올리기 위한 이관) — 새 키 bgfx2만 읽음 */
    if (k == "bgfx2") { s.bgfx = v == 1 ? 13 : v < 0 ? 0 : v > 13 ? 13 : v; return true; }   /* K-297 · K-422: 0.8.2 wrote its default (1 stars) here for everybody: read once as the new default. Any other choice and off stay */
    if (k == "bgfx3") { s.bgfx = v < 0 ? 0 : v > 13 ? 13 : v; return true; }
    if (k == "bgspd") { s.bgspd = v < 0 ? 0 : v > 2 ? 2 : v; return true; }
    if (k == "bgbri") { s.bgbri = v < 0 ? 0 : v > 2 ? 2 : v; return true; }
    if (k == "phos") { s.phos = Settings::phos_norm(v); return true; }   /* t662 (#635), #S1: 옛 잔광 칸 이전 */
    if (k == "dsnd") { s.dsnd = v < 0 ? 0 : v > 2 ? 2 : v; return true; }   /* #641 */
    if (k == "dvol") { s.dvol = v < 0 ? 0 : v > 8 ? 8 : v; return true; }
    if (k == "pwrseq") { s.pwrseq = v < 0 ? 0 : v > 2 ? 2 : v; return true; }
    if (k == "hddhum") { s.hddhum = v < 0 ? 0 : v > 2 ? 2 : v; return true; }
    if (k == "hvol") { s.hvol = v < 0 ? 0 : v > 8 ? 8 : v; return true; }
    if (k == "vibe_menu" || k == "vibe") { s.vibe = v ? 1 : 0; return true; }   /* t794 (K-001: vibe = 옛 이름 호환 읽기) */
    if (k == "vol_fm") { s.vol_fm = v < 0 ? 0 : v > 100 ? 100 : v; return true; }   /* M15c */
    if (k == "vol_ssg") { s.vol_ssg = v < 0 ? 0 : v > 100 ? 100 : v; return true; }
    if (k == "vol_ssgv") { s.vol_ssgv = v < 0 ? 0 : v > 100 ? 100 : v; return true; }
    if (k == "vol_rhy") { s.vol_rhy = v < 0 ? 0 : v > 100 ? 100 : v; return true; }
    if (k == "vol_adp") { s.vol_adp = v < 0 ? 0 : v > 100 ? 100 : v; return true; }
    if (k == "vol_p86") { s.vol_p86 = v < 0 ? 0 : v > 100 ? 100 : v; return true; }
    if (k == "vol_cd") { s.vol_cd = v < 0 ? 0 : v > 100 ? 100 : v; return true; }
    if (k == "vol_midi") { s.vol_midi = v < 0 ? 0 : v > 100 ? 100 : v; return true; }   /* K-009 */
    if (k == "ch_seen") { s.ch_seen = (unsigned)(v < 0 ? 0 : v > 255 ? 255 : v); return true; }   /* K-009: bit7 MIDI 포함 0..255 (M15c 0..127 확장) */
    if (k == "vibe_pct") { s.vibe_pct = v < 20 ? 20 : v > 300 ? 300 : v; return true; }   /* t798 */
    if (k == "zzdiag") { s.zzdiag = v ? 1 : 0; return true; }   /* v076zz14 */
    if (k == "mclick") { s.mclick = v ? 1 : 0; return true; }   /* E1R */
    if (k == "touchfx") { s.touchfx = v < 0 ? 0 : v > 3 ? 3 : v; return true; }   /* kx-touch */
    if (k == "backpos") { s.backpos = v < 0 ? 0 : v > 4 ? 4 : v; return true; }   /* kx-touch */
    if (k == "tfxsz") { s.tfxsz = v < 0 ? 0 : v > 1 ? 1 : v; return true; }
    if (k == "tfxmouse") { s.tfxmouse = v < 0 ? 0 : v > 1 ? 1 : v; return true; }
    if (k == "tmouse") { s.tmouse = v < 0 ? 0 : v > 1 ? 1 : v; return true; }
    if (k == "shim") { s.shim = v < 0 ? 0 : v > 2 ? 2 : v; return true; }   /* build 7: menu text shimmer keys (before the long chain) */
    if (k == "shim_amp") { s.shim_amp = v < 1 ? 1 : v > 10 ? 10 : v; return true; }
    if (k == "shim_spd") { s.shim_spd = v < 1 ? 1 : v > 10 ? 10 : v; return true; }
    if (k == "shim_glow") { s.shim_glow = v < 0 ? 0 : v > 10 ? 10 : v; return true; }
    if (k == "shim_col") { s.shim_col = v < 0 ? 0 : v > 3 ? 3 : v; return true; }
    if (k == "menuflat") { s.menuflat = v < 0 ? 0 : v > 2 ? 2 : v; return true; }   /* K-092: 메뉴 모양 0 기본 1 플랫. K-092b: 2 플랫(가운데) 추가 */
    if (k == "menu_ar") { s.menu_ar = v ? 1 : 0; return true; }   /* K-103: 메뉴 화면비 0 16:10 / 1 4:3 (전역 전용, 기본 0) */
    if (k == "sk_l") { s.stk_l = v < 0 ? 0 : v > 2 ? 2 : v; return true; }   /* #624 */
    if (k == "sk_r") { s.stk_r = v < 0 ? 0 : v > 2 ? 2 : v; return true; }
    if (k == "sk_sp") { s.stk_sp = v < 1 ? 1 : v > 3 ? 3 : v; return true; }
    if (k == "dz_l") { s.dz_l = v < 0 ? 0 : v > 3 ? 3 : v; return true; }
    if (k == "dz_r") { s.dz_r = v < 0 ? 0 : v > 3 ? 3 : v; return true; }
    if (k == "fx") { s.lmode = false; }   /* t48c: 새 형식 표지. 이 구역의 화면 키는 새 범위로 읽는다 */
    else if (s.lmode && (k == "shader" || k == "curve" || k == "bleed" || k == "scan" || k == "mask")) { s.lseen = true; if (k == "shader") s.l_sh = v; else if (k == "curve") s.l_curve = v < 0 ? 0 : v > 10 ? 10 : v; else if (k == "bleed") s.l_bleed = v < 0 ? 0 : v > 10 ? 10 : v; else if (k == "scan") s.l_scan = v < 0 ? 0 : v > 10 ? 10 : v; else s.l_mask = v < 0 ? 0 : v > 3 ? 3 : v; }   /* 옛 형식: 구역이 끝날 때 fx_finish 가 옮긴다 */
    else if (k == "ratio") s.ratio = v; else if (k == "shader") s.shader = (v == 2 || v == 3) ? v : 0; else if (k == "curve") s.curve = v < 0 ? 0 : v > 10 ? 10 : v; else if (k == "bleed") s.bleed = v < 0 ? 0 : v > 10 ? 10 : v; else if (k == "glow") s.glow = v < 0 ? 0 : v > 10 ? 10 : v; else if (k == "scan") s.scan = v < 0 ? 0 : v > 10 ? 10 : v; else if (k == "mask") s.mask = v < 0 ? 0 : v > 10 ? 10 : v;
    else if (k == "bgm") s.bgm = v; else if (k == "se") { s.se = v; s.vo = v; /* t831: 옛 파일 - vo 가 없으면 옛 se 를 이어받는다. vo= 줄이 뒤에 오면 덮어쓴다 */ } else if (k == "vo") s.vo = v < 0 ? 0 : v > 8 ? 8 : v; else if (k == "device") s.device = v; else if (k == "pad") s.pad = v; else if (k == "bmult") s.bmult = v; else if (k == "bmode") s.bmode = v; else if (k == "boot_global" || k == "boot") s.boot = v;   /* K-001: boot = 옛 이름 호환 읽기(작품 boot_drive 와 다름) */ else if (k == "bosd") s.bosd = v; else if (k == "bsound") s.bsound = v; else if (k == "kbbtn") s.kbbtn = v < 0 ? 0 : v > 1 ? 1 : v; else if (k == "ovbtn") s.ovbtn = v < 0 ? 0 : v > 1 ? 1 : v; else if (k == "padbtn") s.padbtn = v < 0 ? 0 : v > 2 ? 2 : v; else if (k == "kbshader") s.kbshader = v < 0 ? 0 : v > 1 ? 1 : v; else if (k == "fpsdisp") s.fpsd = v ? 1 : 0;
    else if (k == "cpuspd") s.cpuspd = v < 0 ? 0 : v > 4 ? 3 : v;   /* K-409: 4 = 도스의 3000 */
    if (k == "ovpos_mode") { s.ovpos_mode = v ? 1 : 0; return true; }   /* E2R */
    if (k == "ovpos_edge") { s.ovpos_edge = v < 0 ? 0 : v > 3 ? 3 : v; return true; }   /* E2R */
    if (k == "ovpos_align") { s.ovpos_align = v < 0 ? 0 : v > 2 ? 2 : v; return true; }   /* E2R */
    if (k == "ovpos_free") { s.ovpos_free = v < 0 ? 0 : v > 100 ? 100 : v; return true; }   /* E2R */
    if (k == "ovsize") { s.ovsize = v < 0 ? 0 : v > 3 ? 3 : v; return true; }   /* t848 */
    if (k == "ovalpha") { s.ovalpha = v < 0 ? 0 : v > 3 ? 3 : v; return true; }
    if (k == "ovauto") { s.ovauto = v ? 1 : 0; return true; }
    if (k == "tstyle") { s.tstyle = v == 1 ? 1 : 0; return true; }
    if (k == "touchbar") { s.touchbar = v ? 1 : 0; return true; }   /* t860 */
    if (k == "touchmode") { s.touchmode = v ? 1 : 0; return true; }   /* t862a */
    if (k == "touchui") { s.touchui = v ? 1 : 0; return true; }   /* K-420 */
    if (k == "touchdir") { s.touchdir = v ? 1 : 0; return true; }
    if (k == "touchdir2") { s.touchdir2 = v ? 1 : 0; return true; }
    if (k == "tstick") { s.tstick = v ? 1 : 0; return true; }   /* t862f */
    if (k == "tmmode") { s.tmmode = v ? 1 : 0; return true; }
    if (k == "taccel") { s.taccel = v < 0 ? 0 : v > 2 ? 2 : v; return true; }
    if (k == "tsens") { s.tsens = v < 0 ? 0 : v > 2 ? 2 : v; return true; }
    if (k == "trclick") { s.trclick = v ? 1 : 0; return true; }
    if (k == "vpos") { s.vpos = v < 0 ? 0 : v > 2 ? 2 : v; return true; }
    if (k == "vofs") { s.vofs = v < -40 ? -40 : v > 40 ? 40 : v; return true; }   /* v076c #3841 */
    if (k == "topctl") { s.topctl = v < 0 ? -1 : v > 0 ? 1 : 0; return true; }   /* v076c #3851 */
    if (k == "appicon") { s.appicon = v ? 1 : 0; return true; }   /* v076c 3852 */
    if (k == "dualscr") { s.dualscr = v ? 1 : 0; return true; }   /* K-339 */
    if (k == "burnmin") { s.burnmin = v < 0 ? 0 : v > 3 ? 3 : v; return true; }   /* K-367 */
    if (k == "burnsec_test") { s.burnsec_test = v < 0 ? 0 : v > 3600 ? 3600 : v; return true; }   /* K-367: 시험용 */
    if (k == "padlayout_ui" || k == "padlayout") { s.padlayout = v ? 1 : 0; return true; }   /* K-001: padlayout = 옛 이름 호환 읽기(android padlayout_android 와 다름) */
    if (k == "kbswap") { s.kbswap = v ? 1 : 0; return true; }   /* v076zq */
    if (k == "padmode") { s.padmode = (v >= 1 && v <= 2) ? (int)v : 0; return true; }   /* v076k */   /* v076e */
    if (k == "cpage") { s.cpage = v ? 1 : 0; return true; }   /* K-095 */
    return false;
    return true;
}

/* ---- K-006: MIDI 자동 선택 (발성 호출 없음 — 파일 존재만 본다) ----
 * 값 정의: 0=미지정·전역 따름(자동) 1=기본 GM 자리 2=사용자 사운드폰트 3=진짜 음원(ROM).
 * 순서: 3 -> ROM 폴더(mt32·cm32l·sc55mk2 대표 파일) 존재 확인 -> 2 -> soundfonts 폴더의
 * .sf2/.sf3(실측: Roland.SC-55.sf2·SC-55.sf2) 존재 확인 -> 1. 폴더·파일은 참조만 한다.
 * 참조 실측 위치: <공유 SOUNDFONT 루트>\midi_roms\{mt32,cm32l,sc55mk2},
 * <공유 SOUNDFONT 루트>\soundfonts\ (저장소 안 복사 금지). 엔진 연동(S3·S5·S6)은 손대지 않는다. */
inline bool midi_file_ok(const std::string & p) { FILE * f = fopen(p.c_str(), "rb"); if (f) { fclose(f); return true; } return false; }
inline std::string midi_join(const std::string & d, const std::string & n) {
    if (d.empty() || n.empty()) return std::string();
    std::string o = d; if (o[o.size() - 1] != '/' && o[o.size() - 1] != '\\') o += '/'; o += n; return o;
}
inline bool midi_has_rom(const std::string & romdir) {   /* 3 경로 있음 = 셋 중 하나라도 */
    if (romdir.empty()) return false;
    if (midi_file_ok(midi_join(romdir, "mt32/MT32_CONTROL.ROM"))) return true;
    if (midi_file_ok(midi_join(romdir, "cm32l/CM32L_CONTROL.ROM"))) return true;
    if (midi_file_ok(midi_join(romdir, "sc55mk2/rom1.bin"))) return true;
    return false;
}
inline bool midi_has_mt32(const std::string & romdir) {   /* K-083: MT-32값 표시용. CONTROL+PCM 두 개 다 있어야 함 */
    if (romdir.empty()) return false;
    if (!midi_file_ok(midi_join(romdir, "mt32/MT32_CONTROL.ROM"))) return false;
    if (!midi_file_ok(midi_join(romdir, "mt32/MT32_PCM.ROM"))) return false;
    return true;
}
inline bool midi_has_cm32l(const std::string & romdir) {   /* K-083: CM-32L값 표시용. CONTROL+PCM 두 개 다 있어야 함 */
    if (romdir.empty()) return false;
    if (!midi_file_ok(midi_join(romdir, "cm32l/CM32L_CONTROL.ROM"))) return false;
    if (!midi_file_ok(midi_join(romdir, "cm32l/CM32L_PCM.ROM"))) return false;
    return true;
}
inline bool midi_has_sf(const std::string & sfdir) {   /* 2 경로 있음 = 둘 중 하나라도 */
    if (sfdir.empty()) return false;
    if (midi_file_ok(midi_join(sfdir, "Roland.SC-55.sf2"))) return true;
    if (midi_file_ok(midi_join(sfdir, "SC-55.sf2"))) return true;
    return false;
}
inline int midi_resolve(int setting, bool has_rom, bool has_sf) {   /* 3->2->1 폴백. 0=자동 */
    if (setting == 3) { if (has_rom) return 3; if (has_sf) return 2; return 1; }
    if (setting == 2) { if (has_sf) return 2; return 1; }
    if (setting == 1) return 1;
    if (has_rom) return 3; if (has_sf) return 2; return 1;
}
inline int midi_resolve_dirs(int setting, const std::string & romdir, const std::string & sfdir) {
    return midi_resolve(setting, midi_has_rom(romdir), midi_has_sf(sfdir));
}

/* ---- K-007: 사용자 사운드폰트 목록 + 게임별 선택 파일명 (S4. 엔진 연동 없음) ----
 * 목록: soundfonts 폴더의 .sf2/.sf3 (K-006 midi_has_sf 존재 확인과 같은 폴더, 저장소 안 복사).
 * 저장: settings.ini 전역/작품구역 키 midi_sf (K-006 midi_path masked 흐름, fbit 50). */
inline bool midi_is_sf_name(const std::string & n) {
    size_t d = n.find_last_of('.'); if (d == std::string::npos || d + 1 >= n.size()) return false;
    std::string e = n.substr(d + 1); for (auto & c : e) c = (char)tolower((unsigned char)c);
    return e == "sf2" || e == "sf3";
}
inline std::string midi_sf_base(const std::string & v) {   /* 앞뒤 공백·폴더 부분 제거, 64자 */
    size_t b = 0; while (b < v.size() && (unsigned char)v[b] <= 0x20) b++;
    size_t e = v.size(); while (e > b && (unsigned char)v[e - 1] <= 0x20) e--;
    std::string t = v.substr(b, e - b);
    size_t d = t.find_last_of("/\\:"); if (d != std::string::npos) t = t.substr(d + 1);
    if (t.size() > 64) t = t.substr(0, 64);
    return t;
}
inline void midi_sf_names(std::vector<std::string> & io) {   /* .sf2/.sf3만 남기고 정렬 */
    std::vector<std::string> o;
    for (auto & n : io) if (midi_is_sf_name(n)) o.push_back(n);
    std::sort(o.begin(), o.end()); io.swap(o);
}
inline std::string midi_sf_step_name(const std::vector<std::string> & opts, const std::string & cur, int d) {   /* 0=자동(빈칸)+목록 순환 */
    const int n = (int)opts.size() + 1; int idx = 0;
    for (size_t i = 0; i < opts.size(); i++) if (opts[i] == cur) idx = (int)i + 1;
    idx = (idx + (d >= 0 ? 1 : -1) + n) % n;
    return idx == 0 ? std::string() : opts[(size_t)idx - 1];
}
static bool ini_set_str(Settings & s, const std::string & k, const std::string & v) {   /* K-007: 문자열 키 */
    if (k == "midi_synth") { s.midi_synth = midi_synth_parse(v); return true; }   /* K-066b: settings.ini 에도 mt32|cm32l|gm 허용(저장은 숫자). K-083: 0..2. K-173: ext 허용 */
    if (k == "midi_extdev") { s.midi_extdev = midi_extdev_norm(v); return true; }   /* K-173 */
    if (k != "midi_sf") return false;
    std::string b = midi_sf_base(v);
    if (!b.empty() && !midi_is_sf_name(b)) return false;
    s.midi_sf = b; return true;
}
/* ---- K-009: MPU-401 열림 신호 자리 (틀 1개) ----
 * MPU-401 실체는 아직 빈 틀(K-008 kh_midi_fluid.h)이라 감지 로직을 지어내지 않는다.
 * 실제 MPU-401 구현(S3 이후)이 게임의 MIDI 통로 사용을 확인하면 이 함수 1개를
 * 호출해 ch_seen bit7을 세운다. 호출자 없음(지금은 자리만). */
inline void ch_seen_midi_mark(Settings & s) { s.ch_seen |= (1u << 7); }

/* ---- K-171b 1단계: 사용자층 병합 목록 판정 (안드·PC 시험에서만 true 가능).
 * 표시용(ROM/SF 있음 안내). 엔진의 실제 선택은 midi 번역 단위에서 한다.
 * E_ 는 Ui::Env (list_dir 만 쓴다). 윈도 제품(user_active 꺼짐)에서는 항상 false. */
template <class E_> inline bool kh_user_has(const E_ & env, const char * dir, const char * a, const char * b) {
    if (!khd::user_active() || !env.list_dir) return false;
    std::vector<std::string> names;
    { auto fs = env.list_dir(dir);
      for (size_t i = 0; i < fs.size(); i++) if (!fs[i].dir) names.push_back(fs[i].name); }
    bool ha = false, hb = (b == NULL || b[0] == '\0');
    for (size_t i = 0; i < names.size(); i++) {
        if (names[i] == a) ha = true;
        if (b && b[0] && names[i] == b) hb = true;
    }
    return ha && hb;
}
/* ROM 쌍(둘 다 있어야 함). legacy(오늘과 같은 상대경로 fopen)가 있으면 true. */
template <class E_> inline bool kh_rom_pair(const E_ & env, bool legacy, const char * sub, const char * a, const char * b) {
    if (legacy) return true;
    return kh_user_has(env, (std::string("midi_roms/") + sub).c_str(), a, b);
}
/* SF 하나라도(목록에 .sf2/.sf3). legacy는 호출부가 OR 한다. */
template <class E_> inline bool kh_user_has_sf(const E_ & env) {
    if (!khd::user_active() || !env.list_dir) return false;
    auto fs = env.list_dir("soundfonts");
    for (size_t i = 0; i < fs.size(); i++) if (!fs[i].dir && midi_is_sf_name(fs[i].name)) return true;
    return false;
}

} /* namespace ui */
