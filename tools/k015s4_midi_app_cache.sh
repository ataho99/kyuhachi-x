#!/bin/bash
# K-015-s4 libmidi + APP 캐시 공용 함수. s3 libcore 방식을 그대로 쓴다.
# MIDI: fluid .o = fluid src 해시+fluid rev, hook .o = hook 해시+fluid 해시+fluid rev (hook은 fluid 헤더 의존).
# APP: 파일 단위 (해시별 슬롯, 덮어쓰기 없음). 읽기전용 입력만 참조, 정본 수정 없음.
# 키 보관: $W/cache/midi_fluid|midi_hook|app_<safe>/<해시>.o (+ cache_key.txt manifest)
set -u

# fluid rev 대체값: third_party/fluidsynth/CMakeLists.txt sha (git dubious 회피, s1 설계 §3 fluid 입력 대응)
k015s4_fluidrev() {
  local WB="$1"
  local F="$WB/../third_party/fluidsynth/CMakeLists.txt"
  [ -f "$F" ] || { echo "거부: fluid CMakeLists 없음 $F" >&2; return 2; }
  sha256sum "$F" | cut -d' ' -f1 | cut -c1-16
}

k015s4_midihashes() {
  local W="$1" WB="$2"
  local FH HH FR
  FH=$(sha256sum "$W/src/midi/kh_midi_fluid.cpp" | cut -d' ' -f1 | cut -c1-16) || return 2
  HH=$(sha256sum "$W/src/kh_mpu401_hook.cpp" | cut -d' ' -f1 | cut -c1-16) || return 2
  FR=$(k015s4_fluidrev "$WB") || return 2
  echo "$FH $HH $FR"
}

# k015s4_midikey <W> <B> <WB> -> "fluidkey hookkey" (K-053 형식; 구 3인자 호출은 미사용)
k015s4_midikey() {
  local W="$1" B="$2" WB="$3" FH HH FR FHH HHH
  if [ -z "$WB" ]; then WB="$B"; B="."; fi
  read -r FH HH FR < <(k015s4_midihashes "$W" "$WB") || return 2
  read -r FHH HHH < <(k015s4_midi_hdrhashes "$W" "$B" "$WB") || return 2
  echo "${FH}_${FHH}_${FR} ${HH}_${HHH}_${FH}_${FR}"
}

k015s4_manifest() {
  local W="$1" WB="$2" out="$3" B="${4-}"
  local FH HH FR
  read -r FH HH FR < <(k015s4_midihashes "$W" "$WB") || return 2
  {
    echo "# K015s4 midi/app key manifest $(date -Is)"
    echo "fluidrev $FR $WB/../third_party/fluidsynth/CMakeLists.txt"
    echo "fluidsrc $FH src/midi/kh_midi_fluid.cpp $(sha256sum "$W/src/midi/kh_midi_fluid.cpp" | cut -d' ' -f1)"
    echo "hooksrc $HH src/kh_mpu401_hook.cpp $(sha256sum "$W/src/kh_mpu401_hook.cpp" | cut -d' ' -f1)"
    echo "keyfmt app=<srchash16>_<hdrhash16> fluid=<FH>_<FHH>_<FR> hook=<HH>_<HHH>_<FH>_<FR> (K-053)"
    echo "hdrexcl gensei_build_id.h kh_version.h (태그별 생성 헤더, 키에서 제외)"
    if [ -n "$B" ]; then
      local FHH HHH
      read -r FHH HHH < <(k015s4_midi_hdrhashes "$W" "$B" "$WB") || return 2
      echo "fluidhdr $FHH src/midi/kh_midi_fluid.cpp closure"
      echo "hookhdr $HHH src/kh_mpu401_hook.cpp closure"
    fi
  } > "$out"
}

# APP 대상 (안드): "relpath objname" 목록. B 생성 3종(and_main/kh_seek64/and_wraps)은 $B 기준.
K015S4_APP_AND="src/gensei_host.cpp gensei_host.cpp.o|src/pc98_savestate.cpp pc98_savestate.cpp.o|src/pc98_fm_state.cpp pc98_fm_state.cpp.o|android/kh_flock.cpp kh_flock.cpp.o"
K015S4_APP_AND_GEN="and_main.cpp and_main.cpp.o|kh_seek64.cpp kh_seek64.cpp.o|and_wraps.cpp and_wraps.cpp.o"

# win APP .obj 상대경로 (OUT 기준): "src-rel objrel"
K015S4_APP_WIN="src/gensei_host.cpp CMakeFiles/kh_host.dir/src/gensei_host.cpp.obj|src/pc98_savestate.cpp CMakeFiles/kh_savestate.dir/src/pc98_savestate.cpp.obj|src/pc98_fm_state.cpp CMakeFiles/kh_fmstate.dir/src/pc98_fm_state.cpp.obj|src/stubs_1_names.cpp CMakeFiles/kh_stubnames.dir/src/stubs_1_names.cpp.obj|src/stubs_1.asm stubs_1.obj"
K015S4_MIDI_WIN="src/midi/kh_midi_fluid.cpp CMakeFiles/kh_fluid.dir/src/midi/kh_midi_fluid.cpp.obj|src/kh_mpu401_hook.cpp CMakeFiles/kh_mpuhook.dir/src/kh_mpu401_hook.cpp.obj"

# ===== K-053: 헤더 반영 키 (B안: TU별 따옴표 include 재귀 추적) =====
# A안(-MD·의존 파일)은 TU별 컴파일러 호출 + 강제 include(-include·/FI) + 생성 헤더 순서
# 처리가 필요해 탈락. B안은 순수 셸(grep/sed/sha256sum)로 결정적·빠름.
# 제외 목록: 태그 따라 바뀌는 생성 헤더. 키에 넣으면 태그마다 전부 MISS라 캐시가 무용지물.
#  - B/cfg/gensei_build_id.h (and, -include 강제 포함) / GEN/gensei_build_id.h (win, /FI 강제 포함)
#  - B/cfg/kh_version.h (and) / GEN/kh_version.h (win, src/ui/kh_ui.h가 "kh_version.h"로 포함)
K015S4_HDREXCL="gensei_build_id.h kh_version.h"

# k015s4_hdrhash <W> <B> <srcfile> -> 16hex 헤더집합 해시. 헤더 0개면 0000000000000000 (stubs쌍).
# 추적 루트(순서대로): 포함자 dir → $W/src → $W/android → $B/cfg → $B/gen → $B → $W
# "..."만 추적. 어디서도 못 찾으면 외부(DOSBox-X ANA 계열, DOSBOX_X.lock 커버) 취급하고 무시.
k015s4_hdrhash() {
  local W="$1" B="$2" src="$3"
  local T; T=$(mktemp -d) || return 2
  local queue="$T/q" seen="$T/seen" files="$T/files"
  : > "$queue"; : > "$seen"; : > "$files"
  printf '%s\n' "$src" >> "$queue"; printf '%s\n' "$src" >> "$seen"
  local cur inc cand r base n=0
  while [ -s "$queue" ] && [ "$n" -lt 2000 ]; do
    n=$((n+1))
    cur=$(head -n 1 "$queue"); tail -n +2 "$queue" > "$T/q2"; mv "$T/q2" "$queue"
    [ -f "$cur" ] || continue
    grep -E '^[[:space:]]*#[[:space:]]*include[[:space:]]*"' "$cur" 2>/dev/null | sed -E 's/^[^"]*"([^"]+)".*/\1/' | sort -u > "$T/incs" || true
    while IFS= read -r inc; do
      [ -n "$inc" ] || continue
      base=$(basename "$inc")
      case " $K015S4_HDREXCL " in *" $base "*) continue;; esac
      cand=""
      for r in "$(dirname "$cur")" "$W/src" "$W/android" "$B/cfg" "$B/gen" "$B" "$W"; do
        if [ -f "$r/$inc" ]; then cand="$r/$inc"; break; fi
      done
      [ -n "$cand" ] || continue
      cand="$(cd "$(dirname "$cand")" 2>/dev/null && pwd)/$(basename "$cand")" || continue
      if ! grep -Fxq "$cand" "$seen" 2>/dev/null; then
        printf '%s\n' "$cand" >> "$seen"; printf '%s\n' "$cand" >> "$queue"; printf '%s\n' "$cand" >> "$files"
      fi
    done < "$T/incs"
  done
  if [ -s "$files" ]; then
    sort -u "$files" | while IFS= read -r f; do sha256sum "$f"; done | cut -d' ' -f1 | sha256sum | cut -c1-16
  else
    echo "0000000000000000"
  fi
  rm -rf "$T"
}

# k015s4_appkey <W> <B> <srcfile> -> "<srchash16>_<hdrhash16>" (기존 .cpp 해시 앞에 둬 manifest 판독 유지)
k015s4_appkey() {
  local W="$1" B="$2" src="$3" H HH
  H=$(sha256sum "$src" | cut -d' ' -f1 | cut -c1-16) || return 2
  HH=$(k015s4_hdrhash "$W" "$B" "$src") || return 2
  local V; V=$(grep -m1 "^#define KH_VER_BASE" "$W/CMakeLists.txt" | grep -o "[0-9]\+\.[0-9]\+\.[0-9]\+" | head -1)   # K-165: 버전이 바뀌면 캐시를 쓰지 않는다
  local TG; TG=$(printf '%s' "${KH_BUILD_TAG:-none}" | tr -c 'A-Za-z0-9' '_')   # K-380: 판 이름(KH_BUILD_TAG_STR)이 바뀌면 캐시를 쓰지 않는다 (옛 태그가 .o에 남던 문제)
  echo "${H}_${HH}_v${V}_${TG}"
}

# k015s4_midi_hdrhashes <W> <B> <WB> -> "<FHH> <HHH>"
#  fluid closure: W/src/midi/kh_midi_fluid.cpp, hook closure: W/src/kh_mpu401_hook.cpp
#  (B 사본 kh_midi_fluid_TAG.cpp·kh_mpu401_hook_c.cpp는 W 원천의 결정적 변환이라 W 기준이면 충분)
k015s4_midi_hdrhashes() {
  local W="$1" B="$2" WB="$3" FHH HHH
  FHH=$(k015s4_hdrhash "$W" "$B" "$W/src/midi/kh_midi_fluid.cpp") || return 2
  HHH=$(k015s4_hdrhash "$W" "$B" "$W/src/kh_mpu401_hook.cpp") || return 2
  echo "$FHH $HHH"
}
