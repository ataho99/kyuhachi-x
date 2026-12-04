# 코어(ana 트리) 변경 기록 — 이 저장소 밖 소스의 패치 사본
순서대로 적용된 상태가 각 빌드의 코어다. 코어 원본은 `core_patches/` + DOSBOX_X.lock 기준.
| 파일 | 빌드 | 내용 |
|---|---|---|
| zz6_M15c_core.patch | v076zz6 (vc112) | SSG 볼륨 레지스터 PCM 음성 분류(psggen_voicerender), kh_ssgv_write |
| zz7_M20_core.patch | v076zz7 (vc113) | ssgv 채널 RMS·REGHIT ssgvV/ssgvG·SSGCLS·ADPREG 진단 |
| zz8_puchi.patch | v076zz8 (vc114) | psggenc.c case 8~10: break 가 puchi 앞에 있던 죽은 코드 복구(원판 동작) |
| zz9_eve_probe.patch | v076zz9 (vc115) | EVE 진단: INTCNT(INT 08/60/7F AH별), 프로브 포트 F40~F47·A66E, PROBE sum 에 rw=R/W |
| zz10_eve_timer.patch | v076zz10 (vc116) | EVE 진단 2차: Z10 1초 타이머 줄(PIT0·IMR·IRQ0·INT08·CLI·IF), PROBE first/sec, IVT08 변화, 프로브 포트 0x71·0x77·0x02 |
| zz11_opn_timer.patch | v076zz11 (vc117) | OPN 타이머 진단: fmtimer.c 훅(레지스터 24~27·만료), pic.cpp IRQ별 수·슬레이브 imr, cpu.cpp 벡터별 진입 수, Z11 1초 줄 |
| zz12_allports.patch | v076zz12 (vc118) | 전 포트 진단: iohandler.cpp 진입점(IO_ReadB/W/D·IO_WriteB/W/D) 후크, Z12 first/chg/rd/segenter/segio/sec 줄 |
| zz13_memdump.patch | v076zz13 (vc119) | iohandler.cpp Z13 블록(kh_ztr·덤프·I/O 순번) + core_normal.cpp 루프 후크 |
| zz14_i18c.patch | v076zz14 (vc121) | board86.c 18c 읽기: 확장 꺼짐+opn.addr==0xff → 0xff (EVE 86 보드 검출) |
| zz15_fmresp.patch | v076zz15 (vc122) | board86.c 18c 읽기: kh_fmresp 0 자동 / 1 항상 ff / 2 상태값 (앱 설정 「FM 보드 응답」) |
