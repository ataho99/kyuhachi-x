#!/bin/bash
# K-015-s3 libcore 캐시 공용 함수. 읽기전용 입력만 참조, 정본 수정 없음.
# 키 = DOSBOX_X.lock 내용 + core_patches/*.patch 전체 + core_patch 2종 + core_added/vga_pc98_state.cpp
# 보관 = $W/cache/libcore/<key16>/objs.tar (+ cache_key.txt)
# APP/MIDI 파일은 키에 넣지 않는다 (앱만 바꾸면 HIT 유지가 목적).
set -u

# k015s3_key <W> -> 16자리 hex 출력
# K-039: 환경변수 KH_SKIP_CORE_PATCHES(공백 구분 베이스네임)가 비어 있지 않으면 키에 반영(옛 libcore 재사용 금지).
# 비어 있을 때는 해시 입력이 기존과 바이트 동일 → 기존 캐시 오염 없음.
k015s3_key() {
  local W="$1"
  [ -f "$W/DOSBOX_X.lock" ] || { echo "거부: lock 없음 $W/DOSBOX_X.lock" >&2; return 2; }
  [ -f "$W/src/gensei_boostaud.h" ] || { echo "거부: 헤더 없음 $W/src/gensei_boostaud.h" >&2; return 2; }
  [ -f "$W/src/midi/kh_midi_fluid.h" ] || { echo "거부: 헤더 없음 $W/src/midi/kh_midi_fluid.h" >&2; return 2; }
  {
    sha256sum "$W/DOSBOX_X.lock" | cut -d' ' -f1
    for p in "$W"/core_patches/*.patch; do
      [ -f "$p" ] || continue
      sha256sum "$p" | cut -d' ' -f1
    done
    sha256sum "$W/core_patch/vga_draw.cpp" "$W/core_patch/vga_pc98_cg.cpp" "$W/core_added/vga_pc98_state.cpp" | cut -d' ' -f1
    # K-055: libcore 산출(core_gen/mixer_P.cpp)이 직접 포함하는 src 헤더 2종 (0007-mixer/0010-fluidmix 경유).
    # 패치 파일만 키에 넣으면 헤더 단독 변경이 HIT으로 남아 stale .o를 재사용하므로 내용 해시를 합친다.
    sha256sum "$W/src/gensei_boostaud.h" "$W/src/midi/kh_midi_fluid.h" | cut -d' ' -f1
    if [ -n "${KH_SKIP_CORE_PATCHES-}" ]; then echo "skip:${KH_SKIP_CORE_PATCHES}"; fi
  } | sha256sum | cut -c1-16
}

# k015s3_manifest <W> <출력파일> : 키 구성 요소별 해시 기록 (감사 추적용)
k015s3_manifest() {
  local W="$1" out="$2"
  {
    echo "# K015s3 libcore key manifest $(date -Is)"
    echo "lock $(sha256sum "$W/DOSBOX_X.lock" | cut -d' ' -f1) DOSBOX_X.lock"
    for p in "$W"/core_patches/*.patch; do
      [ -f "$p" ] || continue
      echo "patch $(sha256sum "$p" | cut -d' ' -f1) core_patches/$(basename "$p")"
    done
    echo "corepatch $(sha256sum "$W/core_patch/vga_draw.cpp" | cut -d' ' -f1) core_patch/vga_draw.cpp"
    echo "corepatch $(sha256sum "$W/core_patch/vga_pc98_cg.cpp" | cut -d' ' -f1) core_patch/vga_pc98_cg.cpp"
    echo "coreadded $(sha256sum "$W/core_added/vga_pc98_state.cpp" | cut -d' ' -f1) core_added/vga_pc98_state.cpp"
    echo "srchead $(sha256sum "$W/src/gensei_boostaud.h" | cut -d' ' -f1) src/gensei_boostaud.h"
    echo "srchead $(sha256sum "$W/src/midi/kh_midi_fluid.h" | cut -d' ' -f1) src/midi/kh_midi_fluid.h"
    if [ -n "${KH_SKIP_CORE_PATCHES-}" ]; then echo "skip ${KH_SKIP_CORE_PATCHES}"; fi   # K-039: 비어 있으면 skip 행 없음(기존 manifest와 동일)
  } > "$out"
}

# libcore 제외 10종 (APP 8 + MIDI 2). 나머지가 libcore 317.
K015S3_NONCORE="and_main.cpp.o and_wraps.cpp.o gensei_host.cpp.o kh_flock.cpp.o kh_seek64.cpp.o pc98_savestate.cpp.o pc98_fm_state.cpp.o stubs_gen.o kh_midi_fluid.cpp.o kh_mpu401_hook.cpp.o"

# k015s3_save <W> <B> <CACHEDIR> : libcore 317개 .o를 objs.tar로 저장 + manifest
k015s3_save() {
  local W="$1" B="$2" C="$3"
  mkdir -p "$C" || return 2
  local T; T=$(mktemp -d) || return 2
  local f base skip=0 kept=0
  for f in "$B"/obj/*.o; do
    [ -f "$f" ] || continue
    base=$(basename "$f")
    case "$base" in khm32__*) skip=$((skip+1)); continue;; esac # K-087: munt는 전용 content-key 캐시로 분리 (libcore 저장에서 제외, K-081 SKIP 재발 방지)
    case " $K015S3_NONCORE " in *" $base "*) skip=$((skip+1)); continue;; esac
    cp "$f" "$T/" && kept=$((kept+1))
  done
  [ "$kept" = 317 ] || { echo "경고: libcore 저장 $kept개 (기대 317, 제외 $skip)" >&2; }
  ( cd "$T" && tar -cf "$C/objs.tar" ./*.o ) || { rm -rf "$T"; return 2; }
  rm -rf "$T"
  k015s3_manifest "$W" "$C/cache_key.txt"
  echo "$kept" > "$C/objs.count"
  echo "K015s3 libcore cache SAVE key=$(basename "$C") objs=$kept"
}

# k015s3_restore <CACHEDIR> <B> : objs.tar를 $B/obj에 풀고 touch
k015s3_restore() {
  local C="$1" B="$2"
  [ -f "$C/objs.tar" ] || return 2
  mkdir -p "$B/obj" "$B/log" || return 2
  # NTFS(DrvFs)에서는 tar의 mtime/권한 복원이 거부되므로 --touch로 끄고 뒤에 touch로 맞춘다
  tar -x --touch --no-same-owner --no-same-permissions --no-overwrite-dir -f "$C/objs.tar" -C "$B/obj" || return 2
  touch "$B"/obj/*.o
  ls "$B"/obj/*.o | wc -l
}
