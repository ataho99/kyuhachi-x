# 코어(ana 트리) 변경 기록 — 이 저장소 밖 소스의 패치 사본
순서대로 적용된 상태가 각 빌드의 코어다. 코어 원본은 `core_patches/` + DOSBOX_X.lock 기준.
| 파일 | 빌드 | 내용 |
|---|---|---|
| zz6_M15c_core.patch | v076zz6 (vc112) | SSG 볼륨 레지스터 PCM 음성 분류(psggen_voicerender), kh_ssgv_write |
| zz7_M20_core.patch | v076zz7 (vc113) | ssgv 채널 RMS·REGHIT ssgvV/ssgvG·SSGCLS·ADPREG 진단 |
| zz8_puchi.patch | v076zz8 (vc114) | psggenc.c case 8~10: break 가 puchi 앞에 있던 죽은 코드 복구(원판 동작) |
