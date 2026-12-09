#!/bin/bash
# K-055 FluidSynth prebuilt 고정. 읽기전용 입력만 참조.
# 해시 재료 3종 (지시서 정의 그대로):
#  ① FluidSynth 소스 버전(내용) = $W/../third_party/fluidsynth/CMakeLists.txt 전체 sha256
#  ② configure 옵션            = $W/tools/fluid_opts.txt 전체 sha256
#  ③ 툴체인(NDK) 버전          = $NDK/source.properties 의 Pkg.Revision
# 보관: $W/prebuilt/fluidsynth/<hash16>/ (libfluidsynth_global.a + include/ + build_info.txt)
set -u

# k015s5_fluid_materials <W> <NDK> : 재료 원문을 "이름 값" 3줄로 출력
k015s5_fluid_materials() {
  local W="$1" NDK="$2"
  local FC="$W/../third_party/fluidsynth/CMakeLists.txt"
  local OP="$W/tools/fluid_opts.txt"
  [ -f "$FC" ] || { echo "거부: fluid CMakeLists 없음 $FC" >&2; return 2; }
  [ -f "$OP" ] || { echo "거부: fluid_opts 없음 $OP" >&2; return 2; }
  [ -f "$NDK/source.properties" ] || { echo "거부: NDK source.properties 없음" >&2; return 2; }
  local fcsrc optsha ndkver
  fcsrc=$(sha256sum "$FC" | cut -d' ' -f1) || return 2
  optsha=$(sha256sum "$OP" | cut -d' ' -f1) || return 2
  ndkver=$(grep -a '^Pkg.Revision' "$NDK/source.properties" | cut -d= -f2 | tr -d ' \r') || return 2
  [ -n "$ndkver" ] || { echo "거부: NDK revision 빈 값" >&2; return 2; }
  echo "fluidsrc $fcsrc"
  echo "fluidopts $optsha"
  echo "ndk $ndkver"
}

# k015s5_fluid_hash <W> <NDK> : 16자리 hex 출력
k015s5_fluid_hash() {
  k015s5_fluid_materials "$1" "$2" | sha256sum | cut -c1-16
}

# k015s5_fluid_manifest <W> <NDK> <out> : 재료별 해시 기록 (감사 추적용)
k015s5_fluid_manifest() {
  local W="$1" NDK="$2" out="$3"
  {
    echo "# K055 fluid prebuilt hash manifest $(date -Is)"
    echo "fluidsrc $(sha256sum "$W/../third_party/fluidsynth/CMakeLists.txt" | cut -d' ' -f1) third_party/fluidsynth/CMakeLists.txt"
    echo "fluidopts $(sha256sum "$W/tools/fluid_opts.txt" | cut -d' ' -f1) tools/fluid_opts.txt"
    echo "ndk $(grep -a '^Pkg.Revision' "$NDK/source.properties" | cut -d= -f2 | tr -d ' \r') $NDK/source.properties"
  } > "$out"
}
