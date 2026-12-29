#!/bin/bash
# 사용: cmake/build.sh <빌드명> <빌드번호>   — WSL 에서 BuildTools 의 Windows cmake·ninja·cl 을 부른다. 출력 작업본/build/<빌드명>/ (이미 있으면 거부: 덮어쓰지 않음)
# 선택 환경변수: KH_SRC_L/KH_SRC_W = 소스 폴더(WSL/Windows 표기, 기본 작업본) · KH_OUT = 출력 폴더 이름(기본 = 빌드명) · KH_FLUID=ON/OFF (기본 OFF) · KH_MT32=ON/OFF (기본 OFF, K-066)
# S2: 소스의 tools/apply_core_patches.sh 를 먼저 실행해 build\<출력>\core_gen\ 에 bios_B.cpp·mixer_P.cpp 를 만든다(재생성, 복사 우회 없음).
# K-013b: 실측 절차를 정식 경로로 병합 — 자동 받기 차단 3종(FETCHCONTENT 2개·프록시·GCEM sentinel), link.rsp CP949 변환. GCEM 원천은 작업본 third_party/gcem 고정 자리.
set -u
NAME=${1:?빌드명}; VB=${2:?빌드번호}
SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"; P="$(cd "$SCRIPT_DIR/.." && pwd)"; OUTN=${KH_OUT:-$NAME}
SRCL=${KH_SRC_L:-$P}; SRCW=${KH_SRC_W:-$(wslpath -m "$SRCL")}
OUTW=$(wslpath -m "$P/build/$OUTN")
FLUID=${KH_FLUID:-OFF}
MT32=${KH_MT32:-OFF}   # K-066
# K-012b: 자동 받기 차단 (gcem file(DOWNLOAD)도 FetchContent 플래그만으로는 안 막히므로 프록시+빈 GCEM 경로로 이중 차단)
export http_proxy=http://127.0.0.1:9 https_proxy=http://127.0.0.1:9 HTTP_PROXY=http://127.0.0.1:9 HTTPS_PROXY=http://127.0.0.1:9 ALL_PROXY=http://127.0.0.1:9
GCEM_FIXED="$P/third_party/gcem"
GCEM_SENTINEL="$P/build/$OUTN/gcem_block"; GCEM_SENTINEL_W=$(wslpath -m "$GCEM_SENTINEL")
[ -e "$P/build/$OUTN" ] && { echo "거부: build\\$OUTN 이미 있음"; exit 2; }
if [ -f "$SRCL/tools/apply_core_patches.sh" ]; then bash "$SRCL/tools/apply_core_patches.sh" "$P/build/$OUTN/core_gen" || { echo "거부: 코어 패치 적용 실패"; exit 3; }; fi
mkdir -p "$GCEM_SENTINEL"
if [ ! -f "$GCEM_SENTINEL/gcem.hpp" ]; then
  if [ -f "$GCEM_FIXED/gcem.hpp" ]; then cp "$GCEM_FIXED/gcem.hpp" "$GCEM_SENTINEL/gcem.hpp"; cp -r "$GCEM_FIXED/gcem_incl" "$GCEM_SENTINEL/gcem_incl"; echo "== gcem sentinel: third_party 고정 자리 복사 스테이징 (신규 다운로드 0)"; else echo "거부: gcem 고정 자리 원본 없음(다운로드 금지)"; exit 2; fi
fi
BT="C:/Program Files (x86)/Microsoft Visual Studio/2022/BuildTools"; MS="$BT/VC/Tools/MSVC/14.44.35207"; SK="C:/Program Files (x86)/Windows Kits/10"; SV=10.0.26100.0
CMW="/mnt/c/Program Files (x86)/Microsoft Visual Studio/2022/BuildTools/Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin/cmake.exe"
NJ="$BT/Common7/IDE/CommonExtensions/Microsoft/CMake/Ninja/ninja.exe"
export INCLUDE="$MS/include;$SK/Include/$SV/ucrt;$SK/Include/$SV/um;$SK/Include/$SV/shared"
export LIB="$MS/lib/x64;$SK/Lib/$SV/ucrt/x64;$SK/Lib/$SV/um/x64"
export WSLENV=INCLUDE:LIB
"$CMW" -S "$SRCW" -B "$OUTW" -G Ninja "-DCMAKE_MAKE_PROGRAM=$NJ" "-DCMAKE_CXX_COMPILER=$MS/bin/Hostx64/x64/cl.exe" "-DCMAKE_LINKER=$MS/bin/Hostx64/x64/link.exe" "-DCMAKE_RC_COMPILER=$SK/bin/$SV/x64/rc.exe" "-DCMAKE_MT=$SK/bin/$SV/x64/mt.exe" -DCMAKE_BUILD_TYPE=Release -DKH_BUILD="$NAME" -DKH_VER_BUILD="$VB" -DKH_BUILD_TAG="${KH_BUILD_TAG:-}" -DKH_USE_FLUIDSYNTH="$FLUID" -DKH_USE_MT32="$MT32" -DFETCHCONTENT_FULLY_DISCONNECTED=ON -DFETCHCONTENT_UPDATES_DISCONNECTED=ON "-DGCEM_INCLUDE_DIR=$GCEM_SENTINEL_W" 2>&1 | tr -d '\r'
echo "== configure rc=${PIPESTATUS[0]}"
# K-011c: link.rsp CP949 변환 (configure가 UTF-8로 재생성, link.exe는 한글 경로를 CP949로 읽음 — 빌드 산출물만 변환, 소스 무변경)
if [ -f "$P/build/$OUTN/link.rsp" ]; then
  cp "$P/build/$OUTN/link.rsp" "$P/build/$OUTN/link.rsp.utf8"
  iconv -f UTF-8 -t CP949 "$P/build/$OUTN/link.rsp.utf8" > "$P/build/$OUTN/link.rsp.cp949" || { echo "거부: link.rsp CP949 변환 실패"; exit 5; }
  mv "$P/build/$OUTN/link.rsp.cp949" "$P/build/$OUTN/link.rsp"
  echo "== link.rsp CP949 변환 완료"
fi
"$CMW" --build "$OUTW" 2>&1 | tr -d '\r'
echo "== build rc=${PIPESTATUS[0]}"
ls -l "$P/build/$OUTN/KyuhachiX.exe" 2>&1
mkdir -p "$P/build/$OUTN" && cp "$SRCL/res/strings/"strings_*.txt "$P/build/$OUTN/" 2>/dev/null; echo "== strings copied from res/strings: $(ls "$P/build/$OUTN"/strings_*.txt 2>/dev/null | wc -l) files"
# K-060b C: 메뉴 지도 자동 생성 + 문자열 대조 (문구표에 없는 메뉴 문구가 있으면 빌드 실패)
if [ -f "$SRCL/tools/gen_menu_map.py" ]; then mkdir -p "$P/docs"; python3 "$SRCL/tools/gen_menu_map.py" "$SRCL/src" "$SRCL/res/strings/strings_ko.txt" "$P/docs/menu_map.tsv" "$P/build/$OUTN/menu_map.tsv" || { echo "거부: 메뉴 지도 생성/문자열 대조 실패"; exit 6; }; cp "$P/build/$OUTN/menu_map.tsv" "$P/docs/menu_map.tsv"; echo "== menu_map.tsv 갱신 ($P/docs/menu_map.tsv)"; else echo "주의: gen_menu_map.py 없음(지도 생략)"; fi
# 회귀 방지: hanacd 기능 소스가 있으면 exe 에 장착 문구가 있어야 한다(별도 워크트리 수정이 병합 때 되돌려진 사건, 2026-11-16)
if grep -q cdguest "$SRCL/src/app/main_setup.h" 2>/dev/null; then LC_ALL=C grep -a -q 'cd 를 게스트 IDE CD 장치로 장착' "$P/build/$OUTN/KyuhachiX.exe" || { echo "거부: hanacd 장착 문자열이 exe 에 없음(회귀)"; exit 4; }; fi
# K-399: things we decided not to ship (tools/not_shipped/not_shipped.tsv) must not be in the finished program or the fonts beside it
python3 "$SRCL/tools/not_shipped/check_not_shipped.py" "$P/build/$OUTN/KyuhachiX.exe" "$SRCL/res/fonts/"*.bmp "$SRCL/res/fonts/"*.fnt || { echo "거부: 싣지 않기로 한 것이 들어 있음"; exit 5; }
[ -s "$P/build/$OUTN/KyuhachiX.exe" ]   # exit status = exe exists (the strings copy above must not hide a failed build)
