# 소스 지도 (빌드마다 갱신)
- 앱: `src/app/*.h`(메인·메뉴·아래 화면·진단 로그), `src/input/*.h`, `src/pc98_fm_state.cpp`(FM 상태 저장)
- 코어 보강: `core_added/`(상태 저장 v3), `core_patches/`(DOSBox-X 패치 시리즈), `core_patch/`(vga 대체 파일)
- 코어 변경 기록(저장소 밖 ana 트리): `docs/core_changes/`
- 진단판: KH_ZZDIAG 가 켜진 빌드는 로그에 CHRMS/REGHIT/SSGCLS/ADPREG/CHSEEN 을 찍는다
## 빌드 이력(dev)
| 빌드 | vc | 비고 |
|---|---|---|
| v076zz6 | 112 | M15c: SSG 음성 분류 |
| v076zz7 | 113 | M20: ssgv 진단 |
| v076zz8 | 114 | puchi 복원 (apk sha256 ee8a300e8f4da335…1334) |
