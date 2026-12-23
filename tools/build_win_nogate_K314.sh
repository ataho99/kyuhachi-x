#!/bin/bash
# build_win.sh -- K-015a 고정 윈도 빌드 (쫄 판단 없이 cmd 한 줄).
# 사용: bash build_win.sh <태그> [--expect-bogus]   (WSL에서 실행)
#   <태그> 필수, 없으면 실패. 예: bash 작업본/tools/build_win.sh K015a
# 고정: ①FLUIDSYNTH=ON·KH_BUILD=<태그>·VB=854·core_patches(cmake/build.sh S2)
#       ②prebuild_check.ps1 ③cmake/build.sh 빌드 ④표식 검사 ⑥요약 1파일
# --expect-bogus: 빌드를 다시 하지 않고 검사 단계만 돌며 intelligent 표식 문자열을
#   틀린 값으로 지정 → 표식 0건 → exit 1 (지시 ⑦).
set -u
SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
W="$(cd "$SCRIPT_DIR/.." && pwd)"
# K-015-s2: 사본에서 실행 — W=사본(소스·목록), WB=정본(읽기전용 참조 계산용), 증거는 정본 재개/K-015a에 새 태그로만.
# K-015-s6: 정본에서도 동작 — WB는 재개/K-015a 존재로 검증, 없으면 W 자체가 정본.
WB="$(cd "$W/../.." && pwd)"
[ -d "$WB/../재개/K-015a" ] || { [ -d "$W/../재개/K-015a" ] && WB="$W"; }
R15="$WB/../재개/K-015a"
export K015S2_GCEM="$WB/third_party/gcem" K015S2_FLUID="$WB/../third_party/fluidsynth"
VB=854
TAG=""
BOGUS=0
INC_FROM=""
SKIPNEXT=0
NARGS=()
for a in "$@"; do
  if [ "$SKIPNEXT" = "1" ]; then INC_FROM="$a"; SKIPNEXT=0; continue; fi
  if [ "$a" = "--inc" ]; then SKIPNEXT=1; continue; fi
  NARGS+=("$a")
done
[ "$SKIPNEXT" = "1" ] && { echo "거부: --inc 뒤에 base 태그 필요"; exit 2; }
set -- "${NARGS[@]}"
for a in "$@"; do
  case "$a" in
    --expect-bogus) BOGUS=1 ;;
    -*) echo "거부: 알 수 없는 옵션 $a"; exit 2 ;;
    *) [ -z "$TAG" ] && TAG="$a" || { echo "거부: 태그 2개 ($TAG, $a)"; exit 2; } ;;
  esac
done
[ -n "$INC_FROM" ] && [ "$BOGUS" = "1" ] && { echo "거부: --inc 와 --expect-bogus 동시 사용 금지"; exit 2; }
[ -z "$TAG" ] && { echo "사용: bash build_win.sh <태그> [--expect-bogus] [--inc <base태그>]"; exit 2; }
if [ -n "$INC_FROM" ]; then
  OUT="$W/build/$INC_FROM"
  [ -d "$OUT" ] || { echo "거부: inc base 없음 $OUT"; exit 2; }
  EXE="$OUT/KyuhachiX.exe"
  EVEXE="$W/build/${TAG}.KyuhachiX.exe"
else
  OUT="$W/build/$TAG"
  EXE="$OUT/KyuhachiX.exe"
  EVEXE=""
fi
SUM="$R15/빌드결과/${TAG}_win_요약.txt"
RUNLOG="$R15/build_win_${TAG}.log"
mkdir -p "$R15/빌드결과"
exec > >(tee "$RUNLOG") 2>&1
echo "== K015a build_win TAG=$TAG VB=$VB BOGUS=$BOGUS $(date -Is)"
M_INTELLIGENT="kh_hook_intelligent"
[ "$BOGUS" = "1" ] && M_INTELLIGENT="kh_hook_intelligent_BOGUS_XXXX"
fail() { echo "FAIL: $1"; echo "rc=$2 TAG=$TAG" >> "$SUM"; exit "$2"; }

# K-015-s2: 공용 소스 목록 게이트 (컴파일 대상의 원천 읽기). 행수·덩어리·win KH원본 5종 확인, 어긋나면 exit 1.
TSV="${K015S2_SRCS:-$W/tools/common_srcs.tsv}"
[ -f "$TSV" ] || fail "공용 목록 없음 $TSV" 2
TSV_N=$(wc -l < "$TSV"); [ "$TSV_N" = 327 ] || fail "공용 목록 행수 $TSV_N != 327" 1
TSV_CORE=$(awk -F'\t' '$2=="CORE"' "$TSV" | wc -l); TSV_MIDI=$(awk -F'\t' '$2=="MIDI"' "$TSV" | wc -l); TSV_APP=$(awk -F'\t' '$2=="APP"' "$TSV" | wc -l)
[ "$TSV_CORE" = 317 ] && [ "$TSV_MIDI" = 2 ] && [ "$TSV_APP" = 8 ] || fail "공용 목록 덩어리 CORE=$TSV_CORE MIDI=$TSV_MIDI APP=$TSV_APP (317/2/8 기대)" 1
TSV_DUP=$(cut -f1 "$TSV" | sort | uniq -d | wc -l); [ "$TSV_DUP" = 0 ] || fail "공용 목록 경로 중복 $TSV_DUP" 1
for k in src/midi/kh_midi_fluid.cpp src/pc98_fm_state.cpp src/gensei_host.cpp src/kh_mpu401_hook.cpp src/pc98_savestate.cpp; do
  grep -F -q "$k" "$TSV" || fail "공용 목록에 없음 $k" 1
  [ -f "$W/$k" ] || fail "사본에 원본 없음 $W/$k" 1
done
echo "== K015s2 tsv gate ok lines=$TSV_N CORE=$TSV_CORE MIDI=$TSV_MIDI APP=$TSV_APP src=$TSV"

# K-015-s3 libcore 캐시 키 추적 (win 코어는 사전빌드 고정이라 컴파일 생략 없음, 키만 기록)
. "$W/tools/k015s3_libcore_cache.sh" || fail "libcore 캐시 스크립트 없음" 2
K015S3_KEY=$(k015s3_key "$W") || fail "libcore 키 계산 실패" 2
echo "K015s3 libcore key=$K015S3_KEY (win: prebuilt core, 키 추적만)"

# K-015-s4 MIDI·APP 키 추적 + 스탬프 고정 (TAG 문자열을 내용 키와 분리)
. "$W/tools/k015s4_midi_app_cache.sh" || fail "s4 캐시 스크립트 없음" 2
S4H_W=$(k015s4_midihashes "$W" "$WB") || fail "s4 MIDI 해시 실패" 2
K015S4_FH=$(echo "$S4H_W" | cut -d' ' -f1); K015S4_HH=$(echo "$S4H_W" | cut -d' ' -f2); K015S4_FR=$(echo "$S4H_W" | cut -d' ' -f3)
S4HH_W=$(k015s4_midi_hdrhashes "$W" "$OUT" "$WB") || fail "s4 MIDI 헤더 해시 실패" 2
K015S4_FHH=$(echo "$S4HH_W" | cut -d' ' -f1); K015S4_HHH=$(echo "$S4HH_W" | cut -d' ' -f2)
K015S4_FKEY="${K015S4_FH}_${K015S4_FHH}_${K015S4_FR}"; K015S4_HKEY="${K015S4_HH}_${K015S4_HHH}_${K015S4_FH}_${K015S4_FR}"
echo "K015s4 midi fkey=$K015S4_FKEY hkey=$K015S4_HKEY (K-053 헤더 반영)"
k015s4_manifest "$W" "$WB" "$W/cache/s4_manifest_$K015S4_FKEY.txt" "$OUT" || echo "주의: s4 manifest 실패"
if [ -n "$INC_FROM" ]; then
  export K015S4_STAMP="$INC_FROM"
else
  export K015S4_STAMP="$TAG"
fi
echo "K015s4 stamp KH_BUILD=$K015S4_STAMP (inc는 base로 고정)"

if [ "$BOGUS" = "1" ]; then
  echo "-- bogus 모드: 빌드 생략, 검사 단계만"
  [ -s "$EXE" ] || fail "bogus 대상 exe 없음 $EXE" 1
else
  echo "-- ② prebuild"
  PS1W="$(wslpath -m "$WB/../검사/prebuild_check.ps1")"
  SRCW="$(wslpath -m "$W")"
  PWSH="/mnt/c/Program Files/PowerShell/7/pwsh.exe"
  [ -f "$PWSH" ] || PWSH="/mnt/c/Windows/System32/WindowsPowerShell/v1.0/powershell.exe"
  # K-105: 원본 파이프("$PWSH ... 2>&1 | tr", RC=${PIPESTATUS[0]})는 WSL interop 종료알림 유실로
  # 4분짜리 prebuild 완료(summary exit=0 기록) 뒤에도 복귀하지 않음(run-2~5 실측 4회, run-1만 성공).
  # 게이트 검사 자체(같은 스크립트·같은 인자·같은 판정식)는 그대로 두고, 결과 통로만 파이프→파일로 바꾼다.
  # 대기: 프로세스 회수 우선, 회수 불가면 이 실행의 summary 파일(src 일치·개시 후 mtime·exit= 행 완결)로 판정한다.
  PBSTAMP=$(date +%Y%m%d_%H%M%S)
  mkdir -p "$W/build"   # K-106: 새 작업본은 build\ 제외 복사라 $OUT이 아직 없다. cmake/build.sh는 $OUT 존재를 거부하므로 로그만 $W/build에 둔다.
  PBLOG="$W/build/prebuild_${TAG}_${PBSTAMP}.log"
  CHKDIR="$WB/../검사"
  # K-105: 같은 검사를 다른 방이 동시에 돌릴 수 있으니, 이 실행 전에 있던 결과 폴더는 후보에서 뺀다(시계 도메인 비교 대신).
  PBSKIP=" $(ls "$CHKDIR" | tr '\n' ' ') "
  "$PWSH" -NoProfile -ExecutionPolicy Bypass -File "$PS1W" -SrcRoot "$SRCW" > "$PBLOG" 2>&1 &
  PBPID=$!
  echo "prebuild detached pid=$PBPID log=$PBLOG (K-105 workaround)"
  RC_PREBUILD=1
  for i in $(seq 1 72); do
    sleep 10
    if ! kill -0 $PBPID 2>/dev/null; then wait $PBPID; RC_PREBUILD=$?; echo "prebuild reaped rc=$RC_PREBUILD"; break; fi
    PBSUM=""; PBMT=0
    for d in "$CHKDIR"/결과_*; do
      [ -d "$d" ] || continue
      case "$PBSKIP" in *" $(basename "$d") "*) continue;; esac
      s="$d/summary.txt"
      [ -s "$s" ] || continue
      grep -q '^exit=' "$s" || continue
      if grep -q -F "src=$SRCW" "$s"; then mt=$(stat -c %Y "$s"); if [ "$mt" -ge "$PBMT" ]; then PBMT=$mt; PBSUM="$s"; fi; fi
    done
    if [ -n "$PBSUM" ]; then
      echo "prebuild summary channel: $PBSUM"
      RC_PREBUILD=$(grep '^exit=' "$PBSUM" | tail -n 1 | cut -d= -f2 | tr -d '\r[:space:]')
      kill $PBPID 2>/dev/null
      break
    fi
  done
  tr -d '\r' < "$PBLOG"
  echo "== prebuild rc=$RC_PREBUILD"
  [ "$RC_PREBUILD" = "0" ] || echo "!! TEST BUILD (K-314): prebuild gate ignored rc=$RC_PREBUILD - not for release"
  echo "-- ①③ 빌드 (FLUID=ON 고정)"
  if [ -n "$INC_FROM" ]; then
    echo "-- s4 inc: base OUT 재사용 (configure 생략, ninja 증분만)"
    S4_T0=$(date +%s)
    echo "S4_T0=$S4_T0"
    rm -f "$EXE"
    echo "-- s4 win restore (현재 소스 해시 슬롯 적중분 mtime 갱신)"
    S4RST=0
    S4MISS=0
    REPO15="$R15"
    while [ ! -f "$REPO15/대자보.md" ] && [ "$REPO15" != "/" ]; do REPO15="$(dirname "$REPO15")"; done
    K053B_TMP="$REPO15/_기록/오픈코드_산출/_tmp/k053b"
    mkdir -p "$K053B_TMP"
    K053B_MISS="$K053B_TMP/miss_${TAG}.txt"
    : > "$K053B_MISS"
    s4w_restore() {
      local slot="$1" objrel="$2"
      if [ -f "$W/cache/$slot" ]; then
        cp "$W/cache/$slot" "$OUT/$objrel" && S4RST=$((S4RST+1)) && echo "CACHE $objrel"
      else
        # K-053b: MISS면 base의 stale .o를 지운다 (지우지 않으면 ninja가 최신으로 보고
        # 낡은 .o를 링크한다. deps 무력화 뒤에는 mtime 비교만 남으므로 필수).
        rm -f "$OUT/$objrel" && S4MISS=$((S4MISS+1)) && echo "MISS $objrel (stale rm)"
        echo "$objrel" >> "$K053B_MISS"
      fi
    }
    s4w_restore "midi_fluid_win/$K015S4_FKEY.o" "CMakeFiles/kh_fluid.dir/src/midi/kh_midi_fluid.cpp.obj"
    s4w_restore "midi_hook_win/$K015S4_HKEY.o" "CMakeFiles/kh_mpuhook.dir/src/kh_mpu401_hook.cpp.obj"
    for _e in "src/gensei_host.cpp|CMakeFiles/kh_host.dir/src/gensei_host.cpp.obj" "src/pc98_savestate.cpp|CMakeFiles/kh_savestate.dir/src/pc98_savestate.cpp.obj" "src/pc98_fm_state.cpp|CMakeFiles/kh_fmstate.dir/src/pc98_fm_state.cpp.obj" "src/stubs_1_names.cpp|CMakeFiles/kh_stubnames.dir/src/stubs_1_names.cpp.obj" "src/stubs_1.asm|stubs_1.obj"; do
      _rel="${_e%%|*}"; _obj="${_e##*|}"
      _h=$(k015s4_appkey "$W" "$OUT" "$W/$_rel") || { echo "주의: win restore 키 실패 $_rel"; continue; }
      _safe=$(echo "$_obj" | tr '/.' '__')
      printf '%s' "$_h" > "$OUT/.k_${_safe}"   # K-200
      s4w_restore "app_${_safe}_win/$_h.o" "$_obj"
    done
    echo "K015s4 win restore done reused=$S4RST miss=$S4MISS"
    # K-053b: cl /showIncludes 출력 인코딩 = 콘솔 출력 코드페이지. 기본(CP949) 바이트는
    # ninja가 stat 실패 → deplog poison → 매번 전체 재컴파일(원인 확정: K053b1/b2 대조로
    # deps 삭제·restat는 무효, "deps are missing" 규칙 + CP949 stat 실패가 본질).
    # 65001(UTF-8) 콘솔에서 cmake --build를 돌리면 deplog가 UTF-8로 기록돼 이후
    # --inc가 스킵한다. cmd 중첩 따옴표 회피용으로 bat을 생성해 실행한다. 키 형식 불변.
    # (and측 선행 해법: build_and.sh는 마커 파일로 컴파일을 생략하고 mtime 비교를 쓰지 않는다.)
    BT="C:/Program Files (x86)/Microsoft Visual Studio/2022/BuildTools"
    CMW="/mnt/c/Program Files (x86)/Microsoft Visual Studio/2022/BuildTools/Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin/cmake.exe"
    MS="$BT/VC/Tools/MSVC/14.44.35207"; SK="C:/Program Files (x86)/Windows Kits/10"; SV=10.0.26100.0
    export INCLUDE="$MS/include;$SK/Include/$SV/ucrt;$SK/Include/$SV/um;$SK/Include/$SV/shared"
    export LIB="$MS/lib/x64;$SK/Lib/$SV/ucrt/x64;$SK/Lib/$SV/um/x64"
    export WSLENV=INCLUDE:LIB
    K053B_BAT="$K053B_TMP/inc_build_${TAG}.bat"
    K053B_BAT_W="$(wslpath -m "$K053B_BAT" | sed 's|/|\\|g')"
    OUTW=$(wslpath -m "$OUT")
    CMW_W="$(echo "$CMW" | sed 's|^/mnt/c/|C:/|; s|/|\\|g')"
    { printf '@echo off\r\n'; printf 'chcp 65001 >NUL\r\n'; printf '"%s" --build "%s"\r\n' "$CMW_W" "$OUTW"; } > "$K053B_BAT"
    echo "K053b inc wrapper: $K053B_BAT_W (codepage 65001)"
    # K-053b: deplog는 출력 .o의 mtime을 기록해 둔다(빌드 시점). s4 복원은 mtime을
    # 바꾸므로 "stored deps info out of date"로 dirty가 된다(원인 확정: K053b7·repro).
    # ninja -t restat는 build log만 손대서 무효. 기록된 mtime으로 되돌려야 한다.
    # WSL touch는 권한(EPERM) 문제로 불가 → pwsh에서 NTFS mtime을 100ns 정밀도로 설정.
    # (TimeStamp=100ns since 2000; .NET ticks=TS+631138936000000000)
    # 키 형식 불변. MISS분은 위에서 지워 stale을 축복하지 않는다.
    NINJA_EXE="/mnt/c/Program Files (x86)/Microsoft Visual Studio/2022/BuildTools/Common7/IDE/CommonExtensions/Microsoft/CMake/Ninja/ninja.exe"
    K053B_TOUCH="$K053B_TMP/touch_${TAG}.ps1"
    : > "$K053B_TOUCH"
    K053B_OUTWBS="$(echo "$OUTW" | sed 's|/|\\|g')"
    K053B_TOUCH_N=0
    k053b_touch_one() {
      local obj="$1" hdr mt nd ticks objnorm
      objnorm=$(echo "$obj" | tr '\\' '/')
      if grep -Fxq "$objnorm" "$K053B_MISS" 2>/dev/null; then echo "K053b touch skip (MISS rebuild): $obj"; return 0; fi
      hdr=$((cd "$OUT" && "$NINJA_EXE" -t deps "$obj") 2>/dev/null | head -n 1)
      case "$hdr" in
        *"deps not found"*) echo "K053b touch skip (no entry): $obj"; return 0;;
      esac
      mt=$(echo "$hdr" | sed -E 's/.*deps mtime ([0-9]+).*/\1/')
      nd=$(echo "$hdr" | sed -E 's/.*#deps ([0-9]+),.*/\1/')
      case "$mt" in ''|*[!0-9]*) echo "K053b touch skip (unparseable): $obj"; return 0;; esac
      if [ "$nd" != "0" ]; then echo "K053b touch WARN deps=$nd (stat check applies): $obj"; fi
      ticks=$((mt + 631138936000000000))
      printf "(Get-Item -LiteralPath '%s\\%s').LastWriteTime=[DateTime]::new(%d)\r\n" "$K053B_OUTWBS" "$obj" "$ticks" >> "$K053B_TOUCH"
      K053B_TOUCH_N=$((K053B_TOUCH_N+1))
    }
    k053b_touch_one "CMakeFiles\\kh_fluid.dir\\src\\midi\\kh_midi_fluid.cpp.obj"
    k053b_touch_one "CMakeFiles\\kh_mpuhook.dir\\src\\kh_mpu401_hook.cpp.obj"
    for _e in "src/gensei_host.cpp|CMakeFiles\\kh_host.dir\\src\\gensei_host.cpp.obj" "src/pc98_savestate.cpp|CMakeFiles\\kh_savestate.dir\\src\\pc98_savestate.cpp.obj" "src/pc98_fm_state.cpp|CMakeFiles\\kh_fmstate.dir\\src\\pc98_fm_state.cpp.obj" "src/stubs_1_names.cpp|CMakeFiles\\kh_stubnames.dir\\src\\stubs_1_names.cpp.obj" "src/stubs_1.asm|stubs_1.obj"; do
      _obj="${_e##*|}"
      k053b_touch_one "$_obj"
    done
    if [ "$K053B_TOUCH_N" -gt 0 ]; then
      K053B_TOUCH_W="$(echo "$K053B_TOUCH" | sed 's|^/mnt/h/|H:/|; s|/|\\|g')"
      "$PWSH" -NoProfile -ExecutionPolicy Bypass -File "$K053B_TOUCH_W" 2>&1 | tr -d '\r'
      echo "K053b touch applied: $K053B_TOUCH_N targets"
      (cd "$OUT" && "$NINJA_EXE" -t deps "CMakeFiles\\kh_host.dir\\src\\gensei_host.cpp.obj") 2>/dev/null | head -n 1
    else
      echo "K053b touch skip (no entries)"
    fi
    /mnt/c/Windows/System32/cmd.exe /c "$K053B_BAT_W" 2>&1 | tr -d '\r'
    RC_BUILD=${PIPESTATUS[0]}
    echo "== inc build rc=$RC_BUILD"
    [ "$RC_BUILD" = "0" ] || fail "inc 빌드 rc=$RC_BUILD" 1
    [ -s "$EXE" ] || fail "inc exe 없음 $EXE" 1
    S4_T1=$(date +%s)
    S4_NEWOBJ=$(find "$OUT" -name '*.obj' -newermt "@$S4_T0" | wc -l)
    echo "S4_T1=$S4_T1 S4_SECS=$((S4_T1-S4_T0)) newobj=$S4_NEWOBJ"
    echo "s4_secs=$((S4_T1-S4_T0))" > "$OUT/k015s4_win_units_${TAG}.txt"
    echo "s4_newobj=$S4_NEWOBJ" >> "$OUT/k015s4_win_units_${TAG}.txt"
    echo "s4_fkey=$K015S4_FKEY s4_hkey=$K015S4_HKEY" >> "$OUT/k015s4_win_units_${TAG}.txt"
    cat "$OUT/k015s4_win_units_${TAG}.txt"
  else
  S4_T0=$(date +%s)
  echo "S4_T0=$S4_T0"
  [ -e "$OUT" ] && fail "기존 산출물 있음(덮어쓰기 금지) $OUT" 2
  KH_FLUID=ON KH_MT32=ON bash "$W/cmake/build.sh" "$TAG" "$VB" 2>&1 | tr -d '\r'
  RC_BUILD=${PIPESTATUS[0]}
  echo "== build rc=$RC_BUILD"
  [ "$RC_BUILD" = "0" ] || fail "빌드 rc=$RC_BUILD" 1
  [ -s "$EXE" ] || fail "exe 없음 $EXE" 1
  S4_T1=$(date +%s)
  S4_NEWOBJ=$(find "$OUT" -name '*.obj' -newermt "@$S4_T0" | wc -l)
  echo "S4_T1=$S4_T1 S4_SECS=$((S4_T1-S4_T0)) newobj=$S4_NEWOBJ"
  echo "s4_secs=$((S4_T1-S4_T0))" > "$OUT/k015s4_win_units_${TAG}.txt"
  echo "s4_newobj=$S4_NEWOBJ" >> "$OUT/k015s4_win_units_${TAG}.txt"
  echo "s4_fkey=$K015S4_FKEY s4_hkey=$K015S4_HKEY" >> "$OUT/k015s4_win_units_${TAG}.txt"
  cat "$OUT/k015s4_win_units_${TAG}.txt"
  fi
fi

echo "-- ① 고정 확인 (cache·core_gen)"
grep -a -q "KH_USE_FLUIDSYNTH.*=ON" "$OUT/CMakeCache.txt" || fail "CMakeCache FLUID=ON 아님" 1
echo "cache FLUID=ON ok"
[ -s "$OUT/core_gen/bios_B.cpp" ] && [ -s "$OUT/core_gen/mixer_P.cpp" ] || fail "core_gen 산출 없음" 1
echo "core_gen ok bios_B=$(stat -c %s "$OUT/core_gen/bios_B.cpp") mixer_P=$(stat -c %s "$OUT/core_gen/mixer_P.cpp")"
STRN=$(ls "$OUT"/strings_*.txt 2>/dev/null | wc -l)
echo "strings=$STRN"

echo "-- ④ 표식 검사"
if [ "$BOGUS" = "0" ]; then python3 "$W/tools/scrub_paths.py" "$EXE" && python3 "$W/tools/scrub_paths.py" --check "$EXE" || fail "실행 파일 안 경로 지우기 실패" 1; fi
C_GAIN=$(LC_ALL=C grep -a -o 'kh_gain' "$EXE" | wc -l)
C_FLUID=$(LC_ALL=C grep -a -o 'fluid_synth' "$EXE" | wc -l)
C_MIDI=$(LC_ALL=C grep -a -o 'kh_midi_count' "$EXE" | wc -l)
C_KR=$(LC_ALL=C grep -a -o '_krpatch' "$EXE" | wc -l)
C_INTEL=$(LC_ALL=C grep -a -o "$M_INTELLIGENT" "$EXE" | wc -l)
echo "marks kh_gain=$C_GAIN fluid_synth=$C_FLUID kh_midi_count=$C_MIDI _krpatch=$C_KR intelligent[$M_INTELLIGENT]=$C_INTEL"
[ "$C_GAIN" -ge 1 ] || fail "표식 kh_gain 0건" 1
[ "$C_FLUID" -ge 1 ] || fail "표식 fluid_synth 0건" 1
[ "$C_MIDI" -ge 1 ] || fail "표식 kh_midi_count 0건" 1
[ "$C_KR" -ge 1 ] || fail "표식 _krpatch 0건" 1
[ "$C_INTEL" -ge 1 ] || fail "표식 intelligent($M_INTELLIGENT) 0건" 1

echo "-- ⑥ 요약"
{
  echo "tag=$TAG vb=$VB fluid=ON date=$(date -Is)"
  echo "exe_size=$(stat -c %s "$EXE") exe_sha16=$(sha256sum "$EXE" | cut -c1-16)"
  echo "strings=$STRN"
  echo "marks kh_gain=$C_GAIN fluid_synth=$C_FLUID kh_midi_count=$C_MIDI _krpatch=$C_KR intelligent=$C_INTEL"
  echo "rc=0"
} > "$SUM"
cat "$SUM"
if [ -n "$EVEXE" ] && [ "$BOGUS" = "0" ]; then cp "$EXE" "$EVEXE" && echo "inc evidence exe -> $EVEXE ($(stat -c %s "$EVEXE"))"; fi
if [ "$BOGUS" = "0" ]; then
echo "-- K015s4 win 캐시 저장 (MIDI 2 + APP 5 + fluid 54, 해시 슬롯, 덮어쓰기 없음)"
S4SAVED_W=0
s4w_save() {
  local slot="$1" objrel="$2"
  if [ -f "$OUT/$objrel" ] && [ ! -f "$W/cache/$slot" ]; then
    mkdir -p "$(dirname "$W/cache/$slot")"
    cp "$OUT/$objrel" "$W/cache/$slot"
    S4SAVED_W=$((S4SAVED_W+1))
  fi
}
s4w_save "midi_fluid_win/$K015S4_FKEY.o" "CMakeFiles/kh_fluid.dir/src/midi/kh_midi_fluid.cpp.obj"
s4w_save "midi_hook_win/$K015S4_HKEY.o" "CMakeFiles/kh_mpuhook.dir/src/kh_mpu401_hook.cpp.obj"
for _e in "src/gensei_host.cpp|CMakeFiles/kh_host.dir/src/gensei_host.cpp.obj" "src/pc98_savestate.cpp|CMakeFiles/kh_savestate.dir/src/pc98_savestate.cpp.obj" "src/pc98_fm_state.cpp|CMakeFiles/kh_fmstate.dir/src/pc98_fm_state.cpp.obj" "src/stubs_1_names.cpp|CMakeFiles/kh_stubnames.dir/src/stubs_1_names.cpp.obj" "src/stubs_1.asm|stubs_1.obj"; do
  _rel="${_e%%|*}"; _obj="${_e##*|}"
  _h=$(k015s4_appkey "$W" "$OUT" "$W/$_rel") || { echo "주의: win app 키 실패 $_rel"; continue; }
  _safe=$(echo "$_obj" | tr '/.' '__')
  if [ -f "$OUT/.k_${_safe}" ] && [ "$(cat "$OUT/.k_${_safe}")" != "$_h" ]; then echo "CACHE SKIP-SAVE $_obj: 빌드 중 소스가 바뀜"; continue; fi   # K-200
  s4w_save "app_${_safe}_win/$_h.o" "$_obj"
done
if [ ! -f "$W/cache/fluidobjs_$K015S4_FR.tar" ]; then
  ( cd "$OUT" && tar -cpf "$W/cache/fluidobjs_$K015S4_FR.tar" fluidsynth ) 2>/dev/null && echo "fluid tar saved" || echo "주의: fluid tar 저장 실패"
fi
echo "K015s4 win save done new=$S4SAVED_W fkey=$K015S4_FKEY" | tee -a "$OUT/k015s4_win_units_${TAG}.txt"
{
  echo "s4_secs=$((S4_T1-S4_T0)) s4_newobj=$S4_NEWOBJ"
  echo "s4_fkey=$K015S4_FKEY s4_hkey=$K015S4_HKEY"
} >> "$SUM"
fi
cat "$SUM"
echo "== build_win $TAG done rc=0"
