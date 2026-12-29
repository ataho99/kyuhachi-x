#!/bin/bash
# build_and.sh -- K-015a 고정 안드 빌드 (쫄 판단 없이 cmd 한 줄).
# 사용: bash build_and.sh <태그> [--expect-bogus]   (WSL에서 실행)
#   <태그> 필수, 없으면 실패. 예: bash 작업본/tools/build_and.sh K015a
# 고정: tools/android/pipeline.sh 를 부름(TAG 토큰만 치환한 사본 $KH_OUT/and_<태그>.sh 생성 후 all 1회).
#   바깥 재료 자리는 tools/paths.sh. VB=854, versionCode=153 (K-119).
# ⑤libmain 새 컴파일 확인(.o mtime ≥ 시작시각·SKIP 0)·compare_zz19 ⑥요약 1파일.
# --expect-bogus: 빌드를 다시 하지 않고 검사 단계만 돌며 intelligent 표식 문자열을
#   틀린 값으로 지정 → 표식 0건 → exit 1 (지시 ⑦).
# 설치 금지: adb·설치 명령 없음.
set -u
SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
W="$(cd "$SCRIPT_DIR/.." && pwd)"
WB="$W"
. "$SCRIPT_DIR/paths.sh"
mkdir -p "$KH_OUT" || exit 2
R15="$(cd "$KH_OUT" && pwd)"
R34="$W/tools/android"
for _k in KH_DBX KH_SDL2 KH_SDL2_LIBDIR KH_PNG KH_ZLIB KH_SDK KH_NDK; do [ -d "${!_k}" ] || { echo "거부: $_k 폴더 없음 (${!_k}) - docs/BUILD.md 와 tools/paths.sh 를 볼 것"; exit 2; }; done
export K015S2_W="$W" K015S2_SRCS="${K015S2_SRCS:-$W/tools/common_srcs.tsv}"
VB=854
TAG=""
BOGUS=0
for a in "$@"; do
  case "$a" in
    --expect-bogus) BOGUS=1 ;;
    -*) echo "거부: 알 수 없는 옵션 $a"; exit 2 ;;
    *) [ -z "$TAG" ] && TAG="$a" || { echo "거부: 태그 2개 ($TAG, $a)"; exit 2; } ;;
  esac
done
[ -z "$TAG" ] && { echo "사용: bash build_and.sh <태그> [--expect-bogus]"; exit 2; }
PIPE_SRC="$R34/pipeline.sh"
PIPE="$R15/and_${TAG}.sh"
B="$W/build/${TAG}_and"
LIB="$B/libmain.so"
APK="$R15/kyuhachi-${TAG}.apk"
SUM="$R15/빌드결과/${TAG}_and_요약.txt"
RUNLOG="$R15/build_and_${TAG}.log"
mkdir -p "$R15/빌드결과"
exec > >(tee "$RUNLOG") 2>&1
echo "== K015a build_and TAG=$TAG VB=$VB BOGUS=$BOGUS $(date -Is)"
M_INTELLIGENT="kh_hook_intelligent"
[ "$BOGUS" = "1" ] && M_INTELLIGENT="kh_hook_intelligent_BOGUS_XXXX"
fail() { echo "FAIL: $1"; echo "rc=$2 TAG=$TAG" >> "$SUM"; exit "$2"; }

# K-015-s2: 공용 소스 목록 라이트 게이트 (상세 그룹 게이트는 파이프라인 prep에서, 실패 시 exit 1)
TSV="${K015S2_SRCS:-$W/tools/common_srcs.tsv}"
[ -f "$TSV" ] || fail "공용 목록 없음 $TSV" 2
TSV_N=$(wc -l < "$TSV"); [ "$TSV_N" = 327 ] || fail "공용 목록 행수 $TSV_N != 327" 1
TSV_CORE=$(awk -F'\t' '$2=="CORE"' "$TSV" | wc -l); TSV_MIDI=$(awk -F'\t' '$2=="MIDI"' "$TSV" | wc -l); TSV_APP=$(awk -F'\t' '$2=="APP"' "$TSV" | wc -l)
[ "$TSV_CORE" = 317 ] && [ "$TSV_MIDI" = 2 ] && [ "$TSV_APP" = 8 ] || fail "공용 목록 덩어리 CORE=$TSV_CORE MIDI=$TSV_MIDI APP=$TSV_APP (317/2/8 기대)" 1
TSV_DUP=$(cut -f1 "$TSV" | sort | uniq -d | wc -l); [ "$TSV_DUP" = 0 ] || fail "공용 목록 경로 중복 $TSV_DUP" 1
for k in src/gensei_host.cpp src/pc98_savestate.cpp src/pc98_fm_state.cpp src/midi/kh_midi_fluid.cpp src/kh_mpu401_hook.cpp core_patch/vga_draw.cpp core_patch/vga_pc98_cg.cpp core_added/vga_pc98_state.cpp android/kh_flock.cpp; do
  grep -F -q "$k" "$TSV" || fail "공용 목록에 없음 $k" 1
  [ -f "$W/$k" ] || fail "사본에 원본 없음 $W/$k" 1
done
echo "== K015s2 tsv gate ok lines=$TSV_N CORE=$TSV_CORE MIDI=$TSV_MIDI APP=$TSV_APP src=$TSV"

if [ "$BOGUS" = "1" ]; then
  echo "-- bogus 모드: 빌드 생략, 검사 단계만"
  [ -s "$LIB" ] || fail "bogus 대상 libmain 없음 $LIB" 1
  [ -s "$APK" ] || fail "bogus 대상 APK 없음 $APK" 1
else
  echo "-- 파이프라인 사본 (tools/android/pipeline.sh, TAG 토큰만 치환)"
  [ -f "$PIPE_SRC" ] || fail "파이프라인 원본 없음 $PIPE_SRC" 2
  [ -e "$B" ] && fail "기존 산출물 있음(덮어쓰기 금지) $B" 2
  [ -e "$APK" ] && fail "기존 APK 있음(덮어쓰기 금지) $APK" 2
  for h in mixfinal_patch.py apply_0014.py make_fluidcopy.py; do
    cmp -s "$R34/$h" "$R15/$h" || cp "$R34/$h" "$R15/$h"
  done
  sed -e "s/K034b/${TAG}/g" -e "s/^VB=850\$/VB=${VB}/" "$PIPE_SRC" > "$PIPE"
  grep -q "^TAG=${TAG}$" "$PIPE" || fail "파이프라인 TAG 치환 실패" 2
  grep -q "^VB=${VB}$" "$PIPE" || fail "파이프라인 VB 치환 실패" 2
  echo "pipeline copy ok $(grep -c "$TAG" "$PIPE")곳 TAG 토큰"
  echo "-- 호환 심 (K034b 이후 정식 반영된 build-dir 패치 2종 스킵)"
  python3 - "$PIPE" <<'PYEOF'
import sys
p = sys.argv[1]
s = open(p, encoding="utf-8").read()
old1 = 'python3 "$R/apply_0014.py" "$B/core_gen/mixer_P.cpp" || { echo "거부: 0014 적용 실패"; exit 3; }'
new1 = 'python3 "$R/apply_0014.py" "$B/core_gen/mixer_P.cpp" || { if grep -q "K-034b-0014" "$B/core_gen/mixer_P.cpp"; then echo "0014 skip(이미 정식 반영: core_patches/0014)"; else echo "거부: 0014 적용 실패"; exit 3; fi; }'
assert s.count(old1) == 1, "0014 anchor x1 아님"
s = s.replace(old1, new1)
open(p, "w", encoding="utf-8", newline="").write(s)
print("shim 0014 ok")
PYEOF
  [ "$?" = "0" ] || fail "호환 심 0014 실패" 2
  python3 - "$PIPE" "$W" <<'PYEOF2'
import sys
p, w = sys.argv[1], sys.argv[2]
s = open(p, encoding="utf-8").read()
old2 = 'python3 "$R/make_fluidcopy.py" "$W/src/midi/kh_midi_fluid.cpp" "$B/kh_midi_fluid_K%s.cpp" || { echo "거부: fluid 사본 실패"; exit 3; }' % "TAGFIX"
lines = [l for l in s.split("\n") if "make_fluidcopy.py" in l]
assert len(lines) == 1, "fluid anchor x1 아님: %d" % len(lines)
new2 = '{ python3 %s || { if grep -q "kh_fluid_log_android" "$W/src/midi/kh_midi_fluid.cpp"; then cp "$W/src/midi/kh_midi_fluid.cpp" %s && echo "fluid copy skip(이미 정식 반영, plain copy)"; else echo "거부: fluid 사본 실패"; exit 3; fi; }; }' % (lines[0].split("||")[0].strip(), lines[0].split("||")[0].strip().split()[-1])
s = s.replace(lines[0], new2)
open(p, "w", encoding="utf-8", newline="").write(s)
print("shim fluid ok: " + new2[:80])
PYEOF2
  [ "$?" = "0" ] || fail "호환 심 fluid 실패" 2
  echo "-- K015s2 심 (공용 목록 원천 + 사본 W + 정본 참조)"
  python3 - "$PIPE" "$W" <<'PYEOF3'
import sys
p, w = sys.argv[1], sys.argv[2]
s = open(p, encoding="utf-8").read()
def rep(old, new, n=1):
    global s
    assert s.count(old) == n, "anchor x%d 아님: %s" % (n, old[:70])
    s = s.replace(old, new)
head = open(w + "/tools/k015s2_frag_head.sh", encoding="utf-8").read()
prep = open(w + "/tools/k015s2_frag_prep.sh", encoding="utf-8").read()
rep('W="${K015S2_W:?tools/build_and.sh 로 부를 것}"',
    'W="${K015S2_W:?tools/build_and.sh 로 부를 것}"\n' + head.rstrip("\n"))
rep('FLUID_SRC="$W/../third_party/fluidsynth"', 'FLUID_SRC="$WB/../third_party/fluidsynth"')
rep('-DGCEM_INCLUDE_DIR="$W/third_party/gcem"', '-DGCEM_INCLUDE_DIR="$WB/third_party/gcem"')
old_t10 = ('# K-014c t10 추가 목록: t137 all_t10 첫토큰에서 제외 25종을 뺀 67종\n'
    r'''awk '{print $1}' "$T137/all_t10.lst" | grep -a -v -e "vs/freetype/" -e "vs/libpng/" -e "vs/zlib/" -e "vs/sdlnet/SDLnet\.c$" -e "misc/ethernet\.cpp$" -e "serialport/softmodem\.cpp$" -e "hardware/mpu401\.cpp$" -e "fluidsynth/fluid_seq\.c$" -e "mic_input_win32\.cpp$" -e "sdl2/src/timer/SDL_timer\.c$" | sort > "$B/t10add.list"'''
    + '\nwc -l "$B/t10add.list"')
rep(old_t10, prep.rstrip("\n") + '\nwc -l "$B/t10add.list"')
rep('grep -v -e "hardware/vga_draw.cpp" -e "hardware/vga_pc98_cg.cpp" "$T9/srcs_core.txt" > "$B/core.list"',
    'cp "$B/k015s2_core.list" "$B/core.list"\n[ "$(wc -l < "$B/core.list")" = 126 ] || { echo "거부: core.list 126 아님"; exit 3; }')
rep('grep -v -e "/ints/bios.cpp" -e "/hardware/mixer.cpp" "$T9/srcs_extra.txt" > "$B/extra.list"',
    'cp "$B/k015s2_extra.list" "$B/extra.list"\n[ "$(wc -l < "$B/extra.list")" = 57 ] || { echo "거부: extra.list 57 아님"; exit 3; }')
rep('xargs -P 8 -I{} bash -c \'one_pz {}\' < "$T11/png_zlib_srcs.txt" | sort -k2 > "$B/res_pz.txt" || true',
    'xargs -P 8 -I{} bash -c \'one_pz {}\' < "$B/k015s2_pz.list" | sort -k2 > "$B/res_pz.txt" || true')
open(p, "w", encoding="utf-8", newline="").write(s)
print("shim K015s2 tsv ok")
PYEOF3
  [ "$?" = "0" ] || fail "K015s2 tsv 심 실패" 2
  echo "-- K015s3 libcore 캐시 심 (복원=prep후·저장=t10후·직접5종 가드)"
  python3 -I - "$PIPE" "$W" <<'PYEOF4'
import sys
p, w = sys.argv[1], sys.argv[2]
s = open(p, encoding="utf-8").read()
def rep(old, new, n=1):
    global s
    assert s.count(old) == n, "anchor x%d 아님: %s" % (n, old[:70])
    s = s.replace(old, new)
restore = open(w + "/tools/k015s3_frag_restore.sh", encoding="utf-8").read()
save = open(w + "/tools/k015s3_frag_save.sh", encoding="utf-8").read()
rep('touch "$B/.prep_done"', 'touch "$B/.prep_done"\n' + restore.rstrip("\n"))
rep('timeout 1200 $CXX28 -std=c++17 -x c++ -c -fPIC -O3 -w -ferror-limit=0 -D_M_ARM64 $CORE_DEF $INC_BASE "$W/core_patch/vga_draw.cpp" -o "$B/obj/vga_draw.cpp.o" > "$B/log/vga_draw.cpp.log" 2>&1; echo "vga_draw rc=$?"',
    'if [ -f "$B/.libcore_hit" ]; then echo "CACHE vga_draw (libcore hit, 컴파일 생략)"; else timeout 1200 $CXX28 -std=c++17 -x c++ -c -fPIC -O3 -w -ferror-limit=0 -D_M_ARM64 $CORE_DEF $INC_BASE "$W/core_patch/vga_draw.cpp" -o "$B/obj/vga_draw.cpp.o" > "$B/log/vga_draw.cpp.log" 2>&1; echo "vga_draw rc=$?"; fi')
rep('timeout 1200 $CXX28 -std=c++17 -x c++ -c -fPIC -O2 -w -ferror-limit=0 -D_M_ARM64 $CORE_DEF $INC_BASE "$W/core_patch/vga_pc98_cg.cpp" -o "$B/obj/vga_pc98_cg.cpp.o" > "$B/log/vga_pc98_cg.cpp.log" 2>&1; echo "vga_pc98_cg rc=$?"',
    'if [ -f "$B/.libcore_hit" ]; then echo "CACHE vga_pc98_cg (libcore hit, 컴파일 생략)"; else timeout 1200 $CXX28 -std=c++17 -x c++ -c -fPIC -O2 -w -ferror-limit=0 -D_M_ARM64 $CORE_DEF $INC_BASE "$W/core_patch/vga_pc98_cg.cpp" -o "$B/obj/vga_pc98_cg.cpp.o" > "$B/log/vga_pc98_cg.cpp.log" 2>&1; echo "vga_pc98_cg rc=$?"; fi')
rep('timeout 1200 $CXX28 -std=c++17 -x c++ -c -fPIC -O3 -w -ferror-limit=0 -D_M_ARM64 $CORE_DEF $INC_BASE $CINC -I"$B/shim_compat" "$B/core_gen/bios_B.cpp" -o "$B/obj/bios_B.cpp.o" > "$B/log/bios_B.cpp.log" 2>&1; echo "bios_B rc=$?"',
    'if [ -f "$B/.libcore_hit" ]; then echo "CACHE bios_B (libcore hit, 컴파일 생략)"; else timeout 1200 $CXX28 -std=c++17 -x c++ -c -fPIC -O3 -w -ferror-limit=0 -D_M_ARM64 $CORE_DEF $INC_BASE $CINC -I"$B/shim_compat" "$B/core_gen/bios_B.cpp" -o "$B/obj/bios_B.cpp.o" > "$B/log/bios_B.cpp.log" 2>&1; echo "bios_B rc=$?"; fi')
rep('timeout 1200 $CXX28 -std=c++17 -x c++ -c -fPIC -O3 -w -ferror-limit=0 -D_M_ARM64 $KH_DEF $KH_INC_ALL "$B/core_gen/mixer_P.cpp" -o "$B/obj/mixer_P.cpp.o" > "$B/log/mixer_P.cpp.log" 2>&1; echo "mixer_P rc=$?"',
    'if [ -f "$B/.libcore_hit" ]; then echo "CACHE mixer_P (libcore hit, 컴파일 생략)"; else timeout 1200 $CXX28 -std=c++17 -x c++ -c -fPIC -O3 -w -ferror-limit=0 -D_M_ARM64 $KH_DEF $KH_INC_ALL "$B/core_gen/mixer_P.cpp" -o "$B/obj/mixer_P.cpp.o" > "$B/log/mixer_P.cpp.log" 2>&1; echo "mixer_P rc=$?"; fi')
rep('timeout 1200 $CXX28 -std=c++17 -x c++ -c -fPIC -O3 -w -ferror-limit=0 -D_M_ARM64 $CORE_DEF $INC_BASE "$W/core_added/vga_pc98_state.cpp" -o "$B/obj/vga_pc98_state.cpp.o" > "$B/log/vga_pc98_state.cpp.log" 2>&1; echo "vga_pc98_state rc=$?"',
    'if [ -f "$B/.libcore_hit" ]; then echo "CACHE vga_pc98_state (libcore hit, 컴파일 생략)"; else timeout 1200 $CXX28 -std=c++17 -x c++ -c -fPIC -O3 -w -ferror-limit=0 -D_M_ARM64 $CORE_DEF $INC_BASE "$W/core_added/vga_pc98_state.cpp" -o "$B/obj/vga_pc98_state.cpp.o" > "$B/log/vga_pc98_state.cpp.log" 2>&1; echo "vga_pc98_state rc=$?"; fi')
rep('touch "$B/.t10_done"', 'touch "$B/.t10_done"\n' + save.rstrip("\n"))
open(p, "w", encoding="utf-8", newline="").write(s)
print("shim K015s3 cache ok")
PYEOF4
  [ "$?" = "0" ] || fail "K015s3 cache 심 실패" 2
  echo "-- K015s4 libmidi·APP 캐시 심 (복원=s3뒤·저장=s3뒤·kh 9종 가드)"
  python3 -I - "$PIPE" "$W" "$TAG" <<'PYEOF5'
import sys
p, w, TAG = sys.argv[1], sys.argv[2], sys.argv[3]
s = open(p, encoding="utf-8").read()
def rep(old, new, n=1):
    global s
    assert s.count(old) == n, "anchor x%d 아님: %s" % (n, old[:70])
    s = s.replace(old, new)
restore = open(w + "/tools/k015s4_frag_restore.sh", encoding="utf-8").read()
save = open(w + "/tools/k015s4_frag_save.sh", encoding="utf-8").read()
rep('echo "K015s3 libcore key=$K015S3_KEY"',
    'echo "K015s3 libcore key=$K015S3_KEY"\n' + restore.rstrip("\n"))
rep('cat "$B/k015s3_libcore_compiled.txt"',
    'cat "$B/k015s3_libcore_compiled.txt"\n' + save.rstrip("\n"))
rep('"r024%s"' % TAG, '"r024K015s4"')
def guard(flag, line):
    return 'if [ -f "$B/%s" ]; then echo "CACHE %s (s4 hit, 컴파일 생략)"; else %s; fi' % (flag, flag, line)
rep('timeout 1200 $CXX28 -std=c++17 -x c++ -c -fPIC -O3 -w -ferror-limit=0 -D_M_ARM64 $KH_DEF $KH_INC_ALL "$W/src/gensei_host.cpp" -o "$B/obj/gensei_host.cpp.o" -include "$B/cfg/gensei_build_id.h" > "$B/log/gensei_host.cpp.log" 2>&1; echo "gensei_host rc=$?"',
    guard(".app_gensei_host_cpp_o_hit", 'timeout 1200 $CXX28 -std=c++17 -x c++ -c -fPIC -O3 -w -ferror-limit=0 -D_M_ARM64 $KH_DEF $KH_INC_ALL "$W/src/gensei_host.cpp" -o "$B/obj/gensei_host.cpp.o" -include "$B/cfg/gensei_build_id.h" > "$B/log/gensei_host.cpp.log" 2>&1; echo "gensei_host rc=$?"'))
rep('timeout 1200 $CXX28 -std=c++17 -x c++ -c -fPIC -O3 -w -ferror-limit=0 -D_M_ARM64 $CORE_DEF $INC_BASE "$W/src/pc98_savestate.cpp" -o "$B/obj/pc98_savestate.cpp.o" > "$B/log/pc98_savestate.cpp.log" 2>&1; echo "pc98_savestate rc=$?"',
    guard(".app_pc98_savestate_cpp_o_hit", 'timeout 1200 $CXX28 -std=c++17 -x c++ -c -fPIC -O3 -w -ferror-limit=0 -D_M_ARM64 $CORE_DEF $INC_BASE "$W/src/pc98_savestate.cpp" -o "$B/obj/pc98_savestate.cpp.o" > "$B/log/pc98_savestate.cpp.log" 2>&1; echo "pc98_savestate rc=$?"'))
rep('timeout 1200 $CXX28 -std=c++17 -x c++ -c -fPIC -O3 -w -ferror-limit=0 -D_M_ARM64 $CORE_DEF $INC_BASE "$W/src/pc98_fm_state.cpp" -o "$B/obj/pc98_fm_state.cpp.o" > "$B/log/pc98_fm_state.cpp.log" 2>&1; echo "pc98_fm_state rc=$?"',
    guard(".app_pc98_fm_state_cpp_o_hit", 'timeout 1200 $CXX28 -std=c++17 -x c++ -c -fPIC -O3 -w -ferror-limit=0 -D_M_ARM64 $CORE_DEF $INC_BASE "$W/src/pc98_fm_state.cpp" -o "$B/obj/pc98_fm_state.cpp.o" > "$B/log/pc98_fm_state.cpp.log" 2>&1; echo "pc98_fm_state rc=$?"'))
FLUIDC = '"$B/kh_midi_fluid_%s.cpp"' % TAG
rep('timeout 1200 $CXX28 -std=c++17 -x c++ -c -fPIC -O3 -w -ferror-limit=0 -D_M_ARM64 $KH_DEF $KH_INC_ALL %s -o "$B/obj/kh_midi_fluid.cpp.o" > "$B/log/kh_midi_fluid.cpp.log" 2>&1; echo "kh_midi_fluid rc=$?"' % FLUIDC,
    guard(".midi_fluid_hit", 'timeout 1200 $CXX28 -std=c++17 -x c++ -c -fPIC -O3 -w -ferror-limit=0 -D_M_ARM64 $KH_DEF $KH_INC_ALL %s -o "$B/obj/kh_midi_fluid.cpp.o" > "$B/log/kh_midi_fluid.cpp.log" 2>&1; echo "kh_midi_fluid rc=$?"' % FLUIDC))
rep('timeout 1200 $CXX28 -std=c++17 -x c++ -c -fPIC -O3 -w -ferror-limit=0 -D_M_ARM64 $KH_DEF $KH_INC_ALL "$B/kh_mpu401_hook_c.cpp" -o "$B/obj/kh_mpu401_hook.cpp.o" > "$B/log/kh_mpu401_hook.cpp.log" 2>&1; echo "kh_mpu401_hook rc=$?"',
    guard(".midi_hook_hit", 'timeout 1200 $CXX28 -std=c++17 -x c++ -c -fPIC -O3 -w -ferror-limit=0 -D_M_ARM64 $KH_DEF $KH_INC_ALL "$B/kh_mpu401_hook_c.cpp" -o "$B/obj/kh_mpu401_hook.cpp.o" > "$B/log/kh_mpu401_hook.cpp.log" 2>&1; echo "kh_mpu401_hook rc=$?"'))
rep('timeout 600 "$CXX21" -c -fPIC -O2 -w "$W/android/kh_flock.cpp" -o "$B/obj/kh_flock.cpp.o" > "$B/log/kh_flock.cpp.log" 2>&1; echo "kh_flock rc=$?"',
    guard(".app_kh_flock_cpp_o_hit", 'timeout 600 "$CXX21" -c -fPIC -O2 -w "$W/android/kh_flock.cpp" -o "$B/obj/kh_flock.cpp.o" > "$B/log/kh_flock.cpp.log" 2>&1; echo "kh_flock rc=$?"'))
rep('timeout 600 "$CXX21" -c -fPIC -O2 -w "$B/and_main.cpp" -o "$B/obj/and_main.cpp.o" > "$B/log/and_main.cpp.log" 2>&1; echo "and_main rc=$?"',
    guard(".app_and_main_cpp_o_hit", 'timeout 600 "$CXX21" -c -fPIC -O2 -w "$B/and_main.cpp" -o "$B/obj/and_main.cpp.o" > "$B/log/and_main.cpp.log" 2>&1; echo "and_main rc=$?"'))
rep('timeout 600 "$CXX21" -c -fPIC -O2 -w "$B/kh_seek64.cpp" -o "$B/obj/kh_seek64.cpp.o" > "$B/log/kh_seek64.cpp.log" 2>&1; echo "kh_seek64 rc=$?"',
    guard(".app_kh_seek64_cpp_o_hit", 'timeout 600 "$CXX21" -c -fPIC -O2 -w "$B/kh_seek64.cpp" -o "$B/obj/kh_seek64.cpp.o" > "$B/log/kh_seek64.cpp.log" 2>&1; echo "kh_seek64 rc=$?"'))
rep('timeout 600 "$CXX21" -c -fPIC -O2 -w "$B/and_wraps.cpp" -o "$B/obj/and_wraps.cpp.o" > "$B/log/and_wraps.cpp.log" 2>&1; echo "and_wraps rc=$?"',
    guard(".app_and_wraps_cpp_o_hit", 'timeout 600 "$CXX21" -c -fPIC -O2 -w "$B/and_wraps.cpp" -o "$B/obj/and_wraps.cpp.o" > "$B/log/and_wraps.cpp.log" 2>&1; echo "and_wraps rc=$?"'))
open(p, "w", encoding="utf-8", newline="").write(s)
print("shim K015s4 midi/app ok")
PYEOF5
  [ "$?" = "0" ] || fail "K015s4 cache 심 실패" 2
  echo "-- K-062d shadow drive_local 심 (0020 bypass, coreB 뒤 명시 컴파일)"
  python3 -I - "$PIPE" <<'PYEOF6'
import sys
p = sys.argv[1]
s = open(p, encoding="utf-8").read()
def rep(old, new, n=1):
    global s
    assert s.count(old) == n, "anchor x%d 아님: %s" % (n, old[:70])
    s = s.replace(old, new)
block = ('echo "-- K-062d shadow drive_local (0020 bypass, $ANA TU 대신)";\n'
 'timeout 1200 $CXX28 -std=c++17 -x c++ -c -fPIC -O3 -w -ferror-limit=0 -D_M_ARM64 $CORE_DEF $INC_BASE -I$ANA/src/dos "$K062D_SH" -o "$B/obj/drive_local.cpp.o" > "$B/log/drive_local.cpp.log" 2>&1; echo "K062d drive_local rc=$?";\n'
 '[ -s "$B/obj/drive_local.cpp.o" ] || { echo "거부: K062d shadow obj 없음"; exit 3; }')
rep('touch "$B/.coreB_done"', block + '\ntouch "$B/.coreB_done"')
open(p, "w", encoding="utf-8", newline="").write(s)
print("shim K062d shadow ok")
PYEOF6
  [ "$?" = "0" ] || fail "K062d shadow 심 실패" 2
  echo "-- K-130 core mirrors (INT D9h/21h PCM HLE: cpu.cpp, pc98_fm.cpp) 심"
  python3 -I - "$PIPE" <<'PYEOF_K130'
import sys
p = sys.argv[1]
s = open(p, encoding="utf-8").read()
anchor = 'touch "$B/.coreB_done"'
assert s.count(anchor) == 1, "anchor x%d: coreB_done" % s.count(anchor)
cmd = 'timeout 1200 $CXX28 -std=c++17 -x c++ -c -fPIC -O3 -w -ferror-limit=0 -D_M_ARM64 $CORE_DEF $INC_BASE -I$ANA/src/hardware -I$ANA/src/cpu -I$ANA/include'
block = ('echo "-- K-130 core mirrors";\n'
 + cmd + ' "$W/core_mirror/cpu_K128.cpp" -o "$B/obj/cpu.cpp.o" > "$B/log/cpu.cpp.log" 2>&1; echo "K130 cpu rc=$?";\n'
 + cmd + ' "$W/core_mirror/hardware/pc98_fm_K127.cpp" -o "$B/obj/pc98_fm.cpp.o" > "$B/log/pc98_fm.cpp.log" 2>&1; echo "K130 pc98_fm rc=$?";\n'
 + 'grep -a -q "HOST AVSHOOK" "$B/obj/pc98_fm.cpp.o" || { echo "거부: K130 pc98_fm 미러 obj 아님"; exit 3; };\n'
 + cmd + ' "$W/core_mirror/hardware/ide_K118.cpp" -o "$B/obj/ide.cpp.o" > "$B/log/ide.cpp.log" 2>&1; echo "K408 ide rc=$?";\n'
 + 'grep -a -q "ide after load" "$B/obj/ide.cpp.o" || { echo "거부: K408 ide 미러 obj 아님"; exit 3; };\n')
s = s.replace(anchor, block + anchor)
open(p, "w", encoding="utf-8", newline="").write(s)
print("shim K130 mirrors ok")
PYEOF_K130
  [ "$?" = "0" ] || fail "K130 mirror 심 실패" 2
  echo "-- K-087 munt 심 (MT-32 static + dispatcher, content-keyed cache; 구 K-073 심 정식 승격)"
  python3 -I - "$PIPE" <<'PYEOF7'
import sys
p = sys.argv[1]
s = open(p, encoding="utf-8").read()
def rep(old, new, n=1):
    global s
    assert s.count(old) == n, "anchor x%d 아님: %s" % (n, old[:70])
    s = s.replace(old, new)
rep('KH_DEF="$CORE_DEF -DKH_USE_FLUIDSYNTH"',
    'KH_DEF="$CORE_DEF -DKH_USE_FLUIDSYNTH -DKH_USE_MT32"  # K-087: munt (정식, 구 K-073 심 승격)')
munt = '''echo "-- K-087 munt (MT-32 static + dispatcher, content-keyed cache, TAG 무관)";
MUNT_SRC="$WB/../third_party/munt/mt32emu/src";
[ -f "$MUNT_SRC/c_interface/c_interface.cpp" ] || { echo "거부: munt 원본 없음 $MUNT_SRC"; exit 3; };
mkdir -p "$B/mt32_gen";
cat > "$B/mt32_gen/config.h" <<'MTEOF'
#ifndef MT32EMU_CONFIG_H
#define MT32EMU_CONFIG_H
#define MT32EMU_VERSION "2.8.6"
#define MT32EMU_VERSION_MAJOR 2
#define MT32EMU_VERSION_MINOR 8
#define MT32EMU_VERSION_PATCH 6
#define MT32EMU_EXPORTS_TYPE 3
#define MT32EMU_WITH_VERSION_TAGGING 0
#if MT32EMU_WITH_VERSION_TAGGING
#define MT32EMU_RUNTIME_VERSION_CHECK 0
#else
#undef MT32EMU_RUNTIME_VERSION_CHECK
#endif
#endif
MTEOF
[ -s "$B/mt32_gen/config.h" ] || { echo "거부: mt32 config 생성 실패"; exit 3; };
[ -f "$W/tools/k087_munt_cache.sh" ] || { echo "거부: munt 캐시 스크립트 없음 $W/tools/k087_munt_cache.sh"; exit 3; };
. "$W/tools/k087_munt_cache.sh";
MUNT_LIST="$B/munt_list.txt";
{ echo "$W/src/midi/kh_midi.cpp khm32__kh_midi.cpp";
  echo "$W/src/midi/kh_midi_mt32.cpp khm32__kh_midi_mt32.cpp";
  for f in Analog BReverbModel Display File FileStream LA32FloatWaveGenerator LA32Ramp LA32WaveGenerator MidiStreamParser Part Partial PartialManager Poly ROMInfo SampleRateConverter Synth Tables TVA TVF TVP; do echo "$MUNT_SRC/$f.cpp khm32__$f.cpp"; done;
  echo "$MUNT_SRC/sha1/sha1.cpp khm32__sha1.cpp";
  for f in FIRResampler SincResampler IIR2xResampler LinearResampler ResamplerModel; do echo "$MUNT_SRC/srchelper/srctools/src/$f.cpp khm32__$f.cpp"; done;
  echo "$MUNT_SRC/srchelper/InternalResampler.cpp khm32__InternalResampler.cpp";
  echo "$MUNT_SRC/c_interface/c_interface.cpp khm32__c_interface.cpp"; } > "$MUNT_LIST";
[ "$(wc -l < "$MUNT_LIST")" = "30" ] || { echo "거부: munt 목록 30 아님"; exit 3; };
k087_munt_build "$W" "$B" "$MUNT_SRC" "$MUNT_LIST" "$KH_DEF" "$KH_INC_ALL" "$CXX28" || { echo "거부: munt 컴파일 실패"; exit 3; };
echo "munt done fresh=$(grep -c '^0 ' "$B/res_munt.txt" || true) cache=$(grep -c '^CACHE' "$B/res_munt.txt" || true) total=$(wc -l < "$B/res_munt.txt")"'''
rep('touch "$B/.kh_done"', munt + '\ntouch "$B/.kh_done"')
dropseed = '''for _m73 in mt32__Analog.cpp.o mt32__BReverbModel.cpp.o mt32__Display.cpp.o mt32__Part.cpp.o mt32__Partial.cpp.o mt32__PartialManager.cpp.o mt32__Poly.cpp.o mt32__ROMInfo.cpp.o mt32__Synth.cpp.o mt32__TVA.cpp.o c_interface__c_interface.cpp.o; do echo "$_m73" >> "$B/dropped.txt"; done
echo "K087 drop-seed bundled-mt32 $(wc -l < "$B/dropped.txt")"'''
rep(': > "$B/dropped.txt"', ': > "$B/dropped.txt"\n' + dropseed)
open(p, "w", encoding="utf-8", newline="").write(s)
print("shim K087 munt ok")
PYEOF7
  [ "$?" = "0" ] || fail "K087 munt 심 실패" 2
  echo "-- K-087 gamedb 심 (템플릿 직접 스테이징; 구 K-073 심 정식 승격)"
  python3 -I - "$PIPE" <<'PYEOF8'
import sys
p = sys.argv[1]
s = open(p, encoding="utf-8").read()
old = 'cp "$W/android/template/app/src/main/assets/kha/gamedb_nk.tsv" "$B/build/andstage/app/src/main/assets/kha/gamedb_nk.tsv"'
assert s.count(old) == 1, "gamedb_nk anchor x1 아님"
new = ('# K-087: gamedb.ini는 템플릿에서 직접 (andstage 구 사본 대체, 구 K-073 심 승격)\n'
 'cp "$W/android/template/app/src/main/assets/kha/gamedb.ini" "$B/build/andstage/app/src/main/assets/kha/gamedb.ini"\n'
 'cp "$W/android/template/app/src/main/assets/kha/gamedb_ko.ini" "$B/build/andstage/app/src/main/assets/kha/gamedb_ko.ini"   # K-347\n'
 'echo "gamedb staged $(md5sum "$B/build/andstage/app/src/main/assets/kha/gamedb.ini" | cut -c1-8) WB-template $(md5sum "$W/android/template/app/src/main/assets/kha/gamedb.ini" | cut -c1-8)"\n'
 + old)
s = s.replace(old, new)
open(p, "w", encoding="utf-8", newline="").write(s)
print("shim K087 gamedb ok")
PYEOF8
  [ "$?" = "0" ] || fail "K087 gamedb 심 실패" 2
  echo "-- K-348 cdrom_image(K-316)·adpcm(K-333) 미러 심 (libcore 캐시 뒤에 덮어써 캐시와 상관없이 들어감)"
  python3 -I - "$PIPE" <<'PYEOFK348'
import sys
p = sys.argv[1]
s = open(p, encoding="utf-8").read()
a = '  echo "K015s3 libcore cache MISS key=$K015S3_KEY saved"\nfi\n'
assert s.count(a) == 1, "libcore cache anchor x1 아님"
blk = r'''echo "-- K-316 cdrom_image mirror (폴리 CD-DA 종료 뒤 0x42 에러 우회, TOC 식별)";
timeout 1200 $CXX28 -std=c++17 -x c++ -c -fPIC -O3 -w -ferror-limit=0 -D_M_ARM64 $CORE_DEF $INC_BASE -I$ANA/src/dos "$W/core_mirror/dos/cdrom_image_K316.cpp" -o "$B/obj/cdrom_image.cpp.o" > "$B/log/cdrom_image.cpp.log" 2>&1; echo "${TAG:-K348} cdrom_image rc=$?";
grep -a -q "KH CDDA end-err workaround active" "$B/obj/cdrom_image.cpp.o" && grep -a -q "KH CCD skip reset active" "$B/obj/cdrom_image.cpp.o" || { echo "거부: ${TAG:-K348} cdrom_image 미러 obj 아님(skip reset 표식 없음)"; exit 3; };
if [ -f "$W/core_mirror/hardware/snd_pc98/sound/adpcmc_K333.c" ]; then   # K-333: 작업 사본에 미러가 있을 때만(옛 사본은 그대로)
echo "-- K-333 adpcm mirrors (libcore 캐시 저장 뒤에 덮어씀)";
for n in adpcmc adpcmg; do timeout 600 $CC28 -x c -c -fPIC -O3 -w -ferror-limit=0 -D_M_ARM64 $CORE_DEF $INC_BASE $SNDINC "$W/core_mirror/hardware/snd_pc98/sound/${n}_K333.c" -o "$B/obj/$n.c.o" > "$B/log/${n}_K333.log" 2>&1; echo "K333 $n rc=$?"; done
grep -a -q kh_adpcm_da_acc "$B/obj/adpcmc.c.o" && grep -a -q kh_adpcm_da_acc "$B/obj/adpcmg.c.o" || { echo "거부: K333 adpcm 미러 obj 아님"; head -5 "$B/log/adpcmc_K333.log" "$B/log/adpcmg_K333.log"; exit 3; }
fi
'''
s = s.replace(a, a + blk)
open(p, "w", encoding="utf-8", newline="").write(s)
print("shim K348 mirrors ok")
PYEOFK348
  [ "$?" = "0" ] || fail "K348 미러 심 실패" 2
  echo "-- K-093b E_Exit swap 심 (core_gen 패치 사본을 목록에 교체, 0021)"
  python3 -I - "$PIPE" <<'PYEOF9'
import sys
p = sys.argv[1]
s = open(p, encoding="utf-8").read()
def rep(old, new, n=1):
    global s
    assert s.count(old) == n, "anchor x%d 아님: %s" % (n, old[:70])
    s = s.replace(old, new)
anchor = 'cp "$B/k015s2_core.list" "$B/core.list"\n[ "$(wc -l < "$B/core.list")" = 126 ] || { echo "거부: core.list 126 아님"; exit 3; }'
swap = anchor + '\n' + '\n'.join([
'echo "-- K-093b E_Exit swap (0021 패치 사본 컴파일, dir镜像)";',
'grep -q "misc/support.cpp$" "$B/k015s2_core.list" || { echo "거부: support.cpp 없음"; exit 3; };',
'sed -i "s|.*misc/support.cpp|$B/core_gen/misc/support.cpp|" "$B/k015s2_core.list";',
'grep -q "dos/dos_programs.cpp$" "$B/k015s2_core.list" || { echo "거부: dos_programs.cpp 없음"; exit 3; };',
'sed -i "s|.*dos/dos_programs.cpp|$B/core_gen/dos/dos_programs.cpp|" "$B/k015s2_core.list";',   # K-398: 0023
'grep -q "debug/debug_gui.cpp$" "$B/k015s2_extra.list" || { echo "거부: debug_gui.cpp 없음"; exit 3; };',
'sed -i "s|.*debug/debug_gui.cpp|$B/core_gen/debug/debug_gui.cpp|" "$B/k015s2_extra.list";',
'grep -q "hardware/adlib.cpp$" "$B/k015s2_extra.list" || { echo "거부: adlib.cpp 없음"; exit 3; };',
'sed -i "s|.*hardware/adlib.cpp|$B/core_gen/hardware/adlib.cpp|" "$B/k015s2_extra.list";',   # K-397: 0022
'cp "$B/k015s2_core.list" "$B/core.list";',
'cp "$B/k015s2_extra.list" "$B/extra.list";',
'echo "k093b swap core_gen=$(grep -h -c core_gen "$B/core.list" "$B/extra.list" | paste -sd+)";'])
rep(anchor, swap)
open(p, "w", encoding="utf-8", newline="").write(s)
print("shim K093b eexit ok")
PYEOF9
  [ "$?" = "0" ] || fail "K093b E_Exit 심 실패" 2
  echo "-- K109 music 스테이징 심 (Mutopia 9곡 + MIDI_출처.txt, 템플릿 직접)"
  python3 -I - "$PIPE" <<'PYEOFK109'
import sys
p = sys.argv[1]
s = open(p, encoding="utf-8").read()
old = 'cp "$W/res/shaders/"* "$B/build/andstage/app/src/main/assets/kha/shaders/"'
assert s.count(old) == 1, "music anchor x1 아님"
new = (old + '\n'
 'mkdir -p "$B/build/andstage/app/src/main/assets/kha/music"\n'
 'cp "$W/android/template/app/src/main/assets/kha/music/"*.mid "$B/build/andstage/app/src/main/assets/kha/music/"\n'
 'cp "$W/android/template/app/src/main/assets/kha/music/MIDI_출처.txt" "$B/build/andstage/app/src/main/assets/kha/music/"\n'
 'echo "music staged $(ls "$B/build/andstage/app/src/main/assets/kha/music" | wc -l) files (기대 10)"\n'
 '[ "$(ls "$B/build/andstage/app/src/main/assets/kha/music" | wc -l)" = "10" ] || { echo "거부: music 10개 아님"; exit 3; }\n'
 'if [ -d "$B/build/andstage/app/src/main/assets/kha/rhythm" ]; then mv "$B/build/andstage/app/src/main/assets/kha/rhythm" "$B/build/andstage_rhythm_removed_$(date +%H%M%S)"; fi\n'   # K-137: YM2608 rhythm samples are not shipped
 'mkdir -p "$B/build/andstage/app/src/main/assets/licenses"\n'
 'cp "$W/licenses/"* "$B/build/andstage/app/src/main/assets/licenses/"\n'
 'cp "$W/LICENSE" "$W/NOTICE.md" "$B/build/andstage/app/src/main/assets/licenses/"\n'
 'if ! grep -q "KH_OTHER_MACHINES = true" "$W/src/settings/kh_machines.h"; then (cd "$B/build/andstage/app/src/main/assets/licenses" && rm -f PC88Behavior_LICENSE_MIT.txt QUASI88_LICENSE_BSD-3-Clause.txt && grep -v "^| QUASI88-libretro\\|^| PC88Behavior compatible ROM" "$W/NOTICE.md" > NOTICE.md); fi')   # K-397: 앱 안에 GPL 글과 NOTICE
s = s.replace(old, new)
open(p, "w", encoding="utf-8", newline="").write(s)
print("shim K109 music ok")
PYEOFK109
  [ "$?" = "0" ] || fail "K109 music 심 실패" 2
echo "-- K146 런처 아이콘 심 (별칭이 있으면 KhActivity 의 LAUNCHER 제거)"
python3 -I - "$PIPE" <<'PYEOFK146'
import sys
p = sys.argv[1]
s = open(p, encoding="utf-8").read()
anchor = "# K-033: Nori fallback (VIEW 타입"
assert s.count(anchor) == 1, "icon anchor x1 아님"
step = ("""python3 -I - "$B/build/andstage/app/src/main/AndroidManifest.xml" <<'PYEOFICO'
import re, sys
p = sys.argv[1]
s = open(p, encoding="utf-8").read()
a = s.index('<activity android:name="KhActivity"'); b = s.index('</activity>', a)
blk, n = re.subn(r'[ \\t]*<category android:name="android\\.intent\\.category\\.LAUNCHER"\\s*/>\\r?\\n', '', s[a:b])
s = s[:a] + blk + s[b:]
assert 'android:name=".IconB"' in s and s.count('android.intent.category.LAUNCHER') == 2, "launcher entries != 2 (IconA, IconB)"
open(p, "w", encoding="utf-8", newline="").write(s)
print("manifest KhActivity launcher removed", n)
PYEOFICO
[ "$?" = "0" ] || { echo "거부: 런처 아이콘 정리 실패"; exit 3; }
""")
s = s.replace(anchor, step + anchor)
open(p, "w", encoding="utf-8", newline="").write(s)
print("shim K146 icon ok")
PYEOFK146
[ "$?" = "0" ] || fail "K146 icon 심 실패" 2
echo "-- K164 안드 버전 심 (kh_version.h 를 CMakeLists 값으로)"
python3 -I - "$PIPE" "$W/CMakeLists.txt" <<'PYEOFK164'
import re, sys
p, cm = sys.argv[1], sys.argv[2]
c = open(cm, encoding="utf-8").read()
patch = re.search(r'^#define KH_VER_PATCH (\d+)', c, re.M).group(1)
base = re.search(r'^#define KH_VER_BASE \\"([0-9.]+)\\"', c, re.M).group(1)
s = open(p, encoding="utf-8").read()
for pat, new in ((r'echo "#define KH_VER_PATCH \d+"', 'echo "#define KH_VER_PATCH %s"' % patch),
                 (r'echo "#define KH_VER_BASE \\"[0-9.]+\\""', 'echo "#define KH_VER_BASE \\"%s\\""' % base),
                 (r'echo "#define KH_VERSION \\"[0-9.]+-[A-Za-z0-9_]+\\""', 'echo "#define KH_VERSION \\"%s\\""' % base)):
    s, n = re.subn(pat, lambda m, new=new: new, s)
    assert n == 1, ("version line x1 아님", pat, n)
open(p, "w", encoding="utf-8", newline="").write(s)
print("shim K164 version ok", base, patch)
PYEOFK164
[ "$?" = "0" ] || fail "K164 version 심 실패" 2
  echo "-- K055 fluid prebuilt 심 (해시 고정 + K055MARK)"
  python3 -I "$W/tools/k015s5_patch_fluid.py" "$PIPE" "$W"
  [ "$?" = "0" ] || fail "K055 fluid 심 실패" 2
  echo "-- 안드 풀빌드 (all 1회)"
  # K-015-s6: T0는 NTFS 시계로 — WSL date는 NTFS보다 수십 초 앞서 복원 .o가 T0보다 "늙어" 보여 MISS 판정이 흔들림(s2·g). 방금 만든 PIPE의 mtime을 기준(NTFS 도메인)으로 쓴다.
  T0=$(stat -c %Y "$PIPE")
  echo "T0=$T0 (stat $PIPE)"
  # K-409: ccache. 판마다 엔진을 처음부터 다시 컴파일하던 것(20분). 판 이름이 든 build/<TAG>_and 가 -I/-include/#include 에 들어가면 하나도 안 맞으므로,
  # WSL 안의 늘 같은 이름(cur)을 그 폴더로 이어 두고 파이프라인에는 그 이름만 보여 준다. 헤더 내용까지 견주므로 헤더만 고쳐도 쓰는 파일은 다시 컴파일된다. 끄기: KH_NOCCACHE=1
  if [ -z "${KH_NOCCACHE:-}" ] && command -v ccache >/dev/null; then
    KC="$HOME/kh_ccache"; mkdir -p "$KC/bin" "$KC/dir" "$B"; exec 9>"$KC/lock"
    if flock -n 9; then
      export CCACHE_DIR="$KC/dir" CCACHE_MAXSIZE=4G CCACHE_COMPILERCHECK=content CCACHE_SLOPPINESS= CCACHE_LOGFILE= ; ln -sfn "$B" "$KC/cur"
      RB=$(grep -m1 '^NDK=' "$PIPE" | cut -d= -f2- | tr -d '"'); eval "RB=$RB"; RB="$RB/toolchains/llvm/prebuilt/linux-x86_64/bin"
      printf '#!/bin/sh\nexec ccache "%s/clang++" --target=aarch64-linux-android28 "$@"\n' "$RB" > "$KC/bin/cxx28"
      printf '#!/bin/sh\nexec ccache "%s/clang" --target=aarch64-linux-android28 "$@"\n' "$RB" > "$KC/bin/cc28"
      printf '#!/bin/sh\nexec ccache "%s/clang" --target=aarch64-linux-android21 "$@"\n' "$RB" > "$KC/bin/cxx21"; chmod +x "$KC"/bin/*
      sed -i -e "s|^B=\"\$W/build/${TAG}_and\"\$|B=\"$KC/cur\"|" -e "s|^CXX28=.*|CXX28=\"$KC/bin/cxx28\"|" -e "s|^CC28=.*|CC28=\"$KC/bin/cc28\"|" -e "s|^CXX21=.*|CXX21=\"$KC/bin/cxx21\"|" -e "s|xargs -P 8 |xargs -P 12 |" "$PIPE" 2>/dev/null
      grep -q "^B=\"$KC/cur\"" "$PIPE" && grep -q "^CXX28=\"$KC/bin/cxx28\"" "$PIPE" || fail "ccache 심 실패" 2
      ccache -z >/dev/null; echo "ccache on: $(ccache -V | head -1) dir=$KC/dir"
    else echo "ccache 건너뜀: 다른 굽기가 쓰는 중"; fi
  fi
  bash "$PIPE" all 2>&1 | tr -d '\r'
  RC_BUILD=${PIPESTATUS[0]}
  [ -n "${CCACHE_DIR:-}" ] && { ccache -s 2>/dev/null | grep -iE 'hits|misses|size' | tr '\n' ' '; echo; }
  echo "== pipeline rc=$RC_BUILD"
  [ "$RC_BUILD" = "0" ] || fail "파이프라인 rc=$RC_BUILD" 1
  T1=$(stat -c %Y "$B" 2>/dev/null || date +%s)
  echo "T1=$T1 S4_SECS=$((T1-T0))"
  [ -s "$LIB" ] || fail "libmain 없음 $LIB" 1
  [ -s "$APK" ] || fail "APK 없음 $APK" 1

  echo "-- ⑤ 새 컴파일 확인 (MISS면 .o mtime ≥ T0·SKIP 0, HIT면 키 적중+libcore 0)"
  # K-408: 링크 도구가 없는 함수를 빈 껍데기로 채우므로, 우리 함수가 거기 끼면 고침이 조용히 빠진다
  if grep -E '^_Z[0-9]+(kh|gh|k[0-9])|^(kh|gh)_' "$B/stub_syms.txt"; then fail "우리 함수가 빈 껍데기로 채워짐(위 이름)" 1; fi
  ONEW=$(find "$B/obj" -name '*.o' -newermt "@$T0" | wc -l)
  OALL=$(ls "$B/obj/"*.o 2>/dev/null | wc -l)
  echo "obj new=$ONEW all=$OALL"
  [ "$OALL" -gt 0 ] || fail ".o 없음" 1
  # K-398: 못 구운 파일은 껍데기로 채워져 조용히 지나간다. 실패한 것이 있거나 개수가 다르면 여기서 멈춘다
  NBAD=$(grep -hE '^[1-9][0-9]* /' "$B"/res_*.txt 2>/dev/null | tee /dev/stderr | wc -l)
  [ "$NBAD" = 0 ] || fail "못 구운 파일 $NBAD개 (위 줄)" 1
  [ "$OALL" = "308" ] || fail ".o $OALL개 (기대 308)" 1
  # WSL 시계가 NTFS보다 수십 초 앞서(touch 복원본이 T0보다 늙어 보임, s2 기지) HIT 때는 mtime 비교를 쓰지 않는다
  NSKIP=$(grep -h '^SKIP' "$B"/res_*.txt 2>/dev/null | wc -l)
  echo "SKIP=$NSKIP"
  if [ -f "$B/.libcore_hit" ]; then
    echo "-- K015s3 cache-HIT 경로: libcore는 SKIP(재사용), APP/MIDI는 새 컴파일"
    [ "$OALL" = "308" ] || fail "캐시 적중인데 .o $OALL개 (기대 308=278+munt30, K-397: WIN 줄 16 · K-398: NONE 줄 33 뺌)" 1
    [ "$ONEW" = "308" ] || echo "주의: 새 .o $ONEW개 (기대 308, mtime 판정은 참고만)"
    NCORE0=$(grep -h '^0 ' "$B"/res_coreA.txt "$B"/res_coreB.txt "$B"/res_extra.txt "$B"/res_pz.txt "$B"/res_t10.txt 2>/dev/null | wc -l)
    echo "libcore compiled=$NCORE0 (기대 0)"
    [ "$NCORE0" = "0" ] || fail "캐시 적중인데 libcore 컴파일 $NCORE0건" 1
    NREUSE=$(cat "$B/k015s3_reuse.log" 2>/dev/null | wc -l)
    echo "reuse log lines=$NREUSE (기대 1)"
    [ "$NREUSE" = "1" ] || fail "재사용 로그 1줄 아님 ($NREUSE)" 1
  else
    [ "$ONEW" = "$OALL" ] || fail "옛 .o 재사용 의심 new=$ONEW all=$OALL" 1
    [ "$NSKIP" = "0" ] || fail "SKIP 재사용 $NSKIP건" 1
  fi
  [ "$LIB" -nt "$PIPE" ] || fail "libmain이 빌드 시작보다 오래됨" 1
  echo "fresh compile ok"
  echo "-- K087 munt 단위 집계 (fresh + cache = 30, SKIP 금지)"
  MUNTF=$(grep -c '^0 ' "$B/res_munt.txt" 2>/dev/null || true)
  MUNTC=$(grep -c '^CACHE' "$B/res_munt.txt" 2>/dev/null || true)
  MUNTN=$(grep -c -e '^0 ' -e '^CACHE' "$B/res_munt.txt" 2>/dev/null || true)
  echo "munt units fresh=$MUNTF cache=$MUNTC valid=$MUNTN"
  [ "$MUNTN" = "30" ] || fail "munt 30줄 아님 (valid=$MUNTN)" 1
  [ "$((MUNTF + MUNTC))" = "30" ] || fail "munt fresh+cache 30 아님" 1
  [ "$(grep -c '^SKIP' "$B/res_munt.txt" 2>/dev/null || true)" = "0" ] || fail "munt SKIP 재사용 있음 (K-081 재발)" 1
  {
    echo "munt_fresh=$MUNTF munt_cache=$MUNTC"
  } > "$B/k087_munt_units.txt"
  cat "$B/k087_munt_units.txt"
  echo "-- K015s4 증분 단위 집계 (libcore res + 직접5 + kh 9)"
  S4CACHE=$(grep -h '^CACHE' "$B/k015s4_reuse.log" 2>/dev/null | wc -l)
  S4MISS=$(grep -h '^MISS' "$B/k015s4_reuse.log" 2>/dev/null | wc -l)
  S4LIBCORE=$(grep -h '^0 ' "$B"/res_coreA.txt "$B"/res_coreB.txt "$B"/res_extra.txt "$B"/res_pz.txt "$B"/res_t10.txt 2>/dev/null | wc -l)
  S4DIRECT=$(grep -E '^(vga_draw|vga_pc98_cg|bios_B|mixer_P|vga_pc98_state) rc=0' "$RUNLOG" | wc -l)
  S4KH9=$(grep -E '^(gensei_host|pc98_savestate|pc98_fm_state|kh_midi_fluid|kh_mpu401_hook|kh_flock|and_main|kh_seek64|and_wraps) rc=0' "$RUNLOG" | wc -l)
  echo "s4 units libcore_res=$S4LIBCORE libcore_direct=$S4DIRECT kh9=$S4KH9 reuse_cache=$S4CACHE reuse_miss=$S4MISS"
  [ "$((S4CACHE + S4MISS))" = "9" ] || fail "s4 재사용 로그 9줄 아님 (cache=$S4CACHE miss=$S4MISS)" 1
  {
    echo "s4_secs=$((T1-T0))"
    echo "s4_libcore_res=$S4LIBCORE s4_libcore_direct=$S4DIRECT s4_kh9=$S4KH9 s4_cache=$S4CACHE s4_miss=$S4MISS"
  } > "$B/k015s4_units.txt"
  cat "$B/k015s4_units.txt"
fi

echo "-- versionCode 153 확인 (설치 금지)"
AAPT=$(ls "$KH_SDK"/build-tools/*/aapt2 2>/dev/null | tail -1)
[ -n "$AAPT" ] || fail "aapt2 없음" 2
VCODE=$("$AAPT" dump badging "$APK" 2>/dev/null | grep -a -o "versionCode='[0-9]*'" | head -1)
echo "apk $VCODE"
WANT=$(grep -a -o "KH_VERSION_CODE [0-9]*" "$W/CMakeLists.txt" | head -1 | grep -o "[0-9]*$")
[ "$VCODE" = "versionCode='$WANT'" ] || fail "versionCode $WANT 아님 ($VCODE)" 1

echo "-- ④ 표식 검사 (libmain + APK 내장 lib)"
C_GAIN=$(LC_ALL=C grep -a -o 'kh_gain' "$LIB" | wc -l)
C_FLUID=$(LC_ALL=C grep -a -o 'fluid_synth' "$LIB" | wc -l)
C_MIDI=$(LC_ALL=C grep -a -o 'kh_midi_count' "$LIB" | wc -l)
C_MT32=$(LC_ALL=C grep -a -o 'MT32Emu' "$LIB" | wc -l)
C_KR=$(LC_ALL=C grep -a -o '_krpatch' "$LIB" | wc -l)
C_INTEL=$(LC_ALL=C grep -a -o "$M_INTELLIGENT" "$LIB" | wc -l)
echo "lib marks kh_gain=$C_GAIN fluid_synth=$C_FLUID kh_midi_count=$C_MIDI mt32=$C_MT32 _krpatch=$C_KR intelligent[$M_INTELLIGENT]=$C_INTEL"
TMPD=$(mktemp -d /tmp/k015a_apk.XXXXXX)
trap 'rm -rf "$TMPD"' EXIT
unzip -o -q "$APK" 'lib/arm64-v8a/libmain.so' -d "$TMPD" 2>/dev/null
APKLIB="$TMPD/lib/arm64-v8a/libmain.so"
[ -s "$APKLIB" ] || fail "APK 내 libmain 없음" 1
A_INTEL=$(LC_ALL=C grep -a -o "$M_INTELLIGENT" "$APKLIB" | wc -l)
A_MT32=$(LC_ALL=C grep -a -o 'MT32Emu' "$APKLIB" | wc -l)
A_GAIN=$(LC_ALL=C grep -a -o 'kh_gain' "$APKLIB" | wc -l)
echo "apk-lib marks kh_gain=$A_GAIN intelligent=$A_INTEL mt32=$A_MT32"
[ "$C_GAIN" -ge 1 ] || fail "표식 kh_gain 0건" 1
[ "$C_FLUID" -ge 1 ] || fail "표식 fluid_synth 0건" 1
[ "$C_MIDI" -ge 1 ] || fail "표식 kh_midi_count 0건" 1
[ "$C_MT32" -ge 1 ] || fail "표식 MT32Emu 0건 (munt 미링크)" 1
[ "$C_KR" -ge 1 ] || fail "표식 _krpatch 0건" 1
[ "$C_INTEL" -ge 1 ] || fail "표식 intelligent($M_INTELLIGENT) 0건" 1
[ "$A_INTEL" -ge 1 ] || fail "APK 내 intelligent 0건" 1
[ "$A_MT32" -ge 1 ] || fail "APK 내 MT32Emu 0건 (munt 미포함)" 1

if [ "$BOGUS" = "1" ]; then
  echo "-- bogus 모드: compare 생략"
else
  echo "-- K-038f 안드 가드 밖 stderr/stdout 직접 호출 검사"
[ -f "$W/tools/check_android_stderr.py" ] || fail "stderr 검사 스크립트 없음 $W/tools/check_android_stderr.py" 2
python3 "$W/tools/check_android_stderr.py" "$W/src" 2>&1 | tr -d '\r'
RC_STDERR=${PIPESTATUS[0]}
echo "== stderr-guard rc=$RC_STDERR"
[ "$RC_STDERR" = "0" ] || fail "가드 밖 stderr/stdout 직접 호출 있음" 1

echo "-- ⑤ compare_zz19"
  RC_CMP=0; if [ -n "$KH_COMPARE" ]; then bash "$KH_COMPARE" "$APK" 2>&1 | tr -d '\r'; RC_CMP=${PIPESTATUS[0]}; else echo "compare 생략(KH_COMPARE 없음)"; fi
  echo "== compare rc=$RC_CMP"
  [ "$RC_CMP" = "0" ] || fail "compare rc=$RC_CMP" 1
fi

# K-399: things we decided not to ship must not be in the finished APK
python3 "$W/tools/not_shipped/check_not_shipped.py" "$APK" || { echo "거부: 싣지 않기로 한 것이 APK 에 들어 있음"; exit 5; }

echo "-- ⑥ 요약"
{
  echo "tag=$TAG vb=$VB versionCode=153 date=$(date -Is)"
  echo "apk_size=$(stat -c %s "$APK") apk_sha16=$(sha256sum "$APK" | cut -c1-16)"
  echo "lib_size=$(stat -c %s "$LIB") lib_sha16=$(sha256sum "$LIB" | cut -c1-16)"
  if [ "$BOGUS" = "1" ]; then echo "obj=BOGUS-skip"; else echo "obj_new=$ONEW obj_all=$OALL skip=$NSKIP"; fi
    echo "munt fresh=${MUNTF:-bogus} cache=${MUNTC:-bogus} (res_munt.txt, SKIP 금지)"
  echo "lib_marks kh_gain=$C_GAIN fluid_synth=$C_FLUID kh_midi_count=$C_MIDI mt32=$C_MT32 _krpatch=$C_KR intelligent=$C_INTEL"
  echo "apk_lib_marks kh_gain=$A_GAIN intelligent=$A_INTEL mt32=$A_MT32"
  echo "rc=0"
} > "$SUM"
cat "$SUM"
echo "== build_and $TAG done rc=0"
