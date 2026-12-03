#pragma once
/* M15c (지시 #4998): 통로 입구 게인·걸림 API. 정의는 코어 hardware/pc98_fm.cpp (C 링키지). */
#ifdef __cplusplus
extern "C" {
#endif
void kh_ch_wr(int ch);
int kh_ch_hit(int ch);
int kh_ch_gain_get(int ch);
void kh_ch_gain_set(int ch, int v);
void kh_ch_reset(void);
int kh_ch_peak_get(int ch);
void kh_reghit_get(unsigned o[5]);
void kh_ssgv_vg_get(unsigned o[2]);
void kh_ssgv_ch_get(unsigned vv[3], unsigned gg[3]);
void kh_adpreg_dump(void);
void kh_ssgcls_dump(void);
void kh_ssgv_vg_get(unsigned o[2]);
void kh_ssgv_ch_get(unsigned vv[3], unsigned gg[3]);
void kh_adpreg_dump(void);
void kh_ssgcls_dump(void);
#ifdef __cplusplus
}
#endif
/* 통로 7개 (코어 sound.h KH_CH_* 와 값 일치 — 어긋나면 게인이 엉뚱한 통로에 걸린다. 이중 포함 대비 가드) */
#ifndef KH_CH_FM
enum { KH_CH_FM = 0, KH_CH_SSG = 1, KH_CH_SSGV = 2, KH_CH_RHY = 3, KH_CH_ADP = 4, KH_CH_P86 = 5, KH_CH_CD = 6, KH_CHN = 7 };
#endif
/* ch_seen 저장용 ovm 비트 */
enum { KH_CHSEEN_BIT = 47 };
