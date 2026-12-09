#!/bin/bash
# K-087 munt content-keyed cache (TAG 무관 $W/cache/munt_and).
# K-081 재발 방지: 옛 .o 존재(SKIP)만으로 재사용하지 않는다.
#   키 = <src sha16>_<hdr sha16>_<def8> 가 같은 .o만 재사용, 다르면 컴파일.
# 대상 30종 = W 2종(src/midi/kh_midi.cpp, src/midi/kh_midi_mt32.cpp)
#           + third_party/munt 28종. res_munt.txt에는 SKIP 줄을 쓰지 않는다.
set -u

# K-015-s4와 같은 제외 목록 (태그 따라 바뀌는 생성 헤더는 키에서 제외).
K087_HDREXCL="gensei_build_id.h kh_version.h"

# k087_hdrhash <W> <B> <MUNT_SRC> <srcfile> -> 16hex 헤더집합 해시.
# "..."만 재귀 추적. 탐색 순서: 포함자 dir → $W/src → $W/android → $B/cfg
# → $B/gen → $B → $W → $MUNT_SRC. 못 찾으면 외부 취급하고 무시.
k087_hdrhash() {
  local W="$1" B="$2" MUNT_SRC="$3" src="$4"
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
      case " $K087_HDREXCL " in *" $base "*) continue;; esac
      cand=""
      for r in "$(dirname "$cur")" "$W/src" "$W/android" "$B/cfg" "$B/gen" "$B" "$W" "$MUNT_SRC"; do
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

# k087_muntkey <W> <B> <MUNT_SRC> <KH_DEF> <CONFIG_H> <srcfile> -> "<src>_<hdr>_<def>"
# k087_muntkey: def = sha(태그경로 정규화 KH_DEF + -include 내용 + config.h) 앞 8자리.
# $B 절대경로(TAG 포함)는 문자열에서 빼고, 대신 -include 대상(kh_shim.h)
# 내용을 해시에 넣어 깃발 실효는 유지한다.
k087_muntkey() {
  local W="$1" B="$2" MUNT_SRC="$3" KH_DEF="$4" CONFIG_H="$5" src="$6"
  local H HH NORM INCH DH inc
  H=$(sha256sum "$src" | cut -d' ' -f1 | cut -c1-16) || return 2
  HH=$(k087_hdrhash "$W" "$B" "$MUNT_SRC" "$src") || return 2
  NORM=$(printf '%s' "$KH_DEF" | sed "s|$B|\$B|g")
  INCH=""
  for inc in $(printf '%s' "$KH_DEF" | grep -o -e '-include [^ ]*' | cut -d' ' -f2); do
    [ -f "$inc" ] || { echo "거부: -include 찾을 수 없음 $inc" >&2; return 3; }
    INCH="$INCH$(sha256sum "$inc" | cut -d' ' -f1)"
  done
  DH=$( { printf '%s' "$NORM"; printf '%s' "$INCH"; sha256sum "$CONFIG_H" | cut -d' ' -f1; } | sha256sum | cut -c1-8) || return 2
  echo "${H}_${HH}_${DH}"
}

# k087_munt_build <W> <B> <MUNT_SRC> <MUNT_LIST> <KH_DEF> <KH_INC_ALL> <CXX28>
# $B/res_munt.txt: "0 <src>"(새 컴파일) 또는 "CACHE <src>"(키 적중), 30줄.
# $B/k087_munt_reuse.log: "CACHE/MISS <base> key=<key> <src>".
k087_munt_build() {
  local W="$1" B="$2" MUNT_SRC="$3" MUNT_LIST="$4" KH_DEF="$5" KH_INC_ALL="$6" CXX28="$7"
  local CONFIG_H="$B/mt32_gen/config.h"
  [ -f "$CONFIG_H" ] || { echo "거부: mt32 config 없음 $CONFIG_H"; return 3; }
  mkdir -p "$W/cache/munt_and" "$B/obj" "$B/log" || return 2
  local tmp; tmp=$(mktemp -d) || return 2
  local todo="$tmp/todo.txt" res="$tmp/res.txt"
  : > "$todo"; : > "$res"
  : > "$B/k087_munt_reuse.log"
  local src b key slot
  while read -r src b; do
    [ -n "$src" ] || continue
    key=$(k087_muntkey "$W" "$B" "$MUNT_SRC" "$KH_DEF" "$CONFIG_H" "$src") || { echo "거부: munt 키 실패 $src"; rm -rf "$tmp"; return 3; }
    slot="$W/cache/munt_and/${b}_${key}.o"
    if [ -f "$slot" ]; then
      cp "$slot" "$B/obj/$b.o" || { echo "거부: munt 복원 실패 $b"; rm -rf "$tmp"; return 3; }
      echo "CACHE $src" >> "$res"
      echo "CACHE $b key=$key $src" >> "$B/k087_munt_reuse.log"
    else
      echo "$src $b $key" >> "$todo"
      echo "MISS $b key=$key $src" >> "$B/k087_munt_reuse.log"
    fi
  done < "$MUNT_LIST"
  if [ -s "$todo" ]; then
    k087_compile_one() {
      src="$1"; b="$2"; key="$3"
      out="$B/obj/$b.o"
      timeout 1200 $CXX28 -std=c++17 -x c++ -c -fPIC -O3 -w -ferror-limit=0 -D_M_ARM64 $KH_DEF -I$B/mt32_gen -I$MUNT_SRC $KH_INC_ALL "$src" -o "$out" > "$B/log/$b.log" 2>&1
      rc=$?
      if [ "$rc" = "0" ] && [ -s "$out" ]; then
        cp "$out" "$W/cache/munt_and/${b}_${key}.o" || { echo "거부: munt 저장 실패 $b"; return 3; }
      fi
      echo "$rc $src"
    }
    export -f k087_compile_one
    export B KH_DEF KH_INC_ALL MUNT_SRC CXX28 W
    xargs -P 4 -n 3 bash -c 'k087_compile_one "$@"' _ < "$todo" >> "$res" || true
  fi
  sort -k2 "$res" > "$B/res_munt.txt"
  rm -rf "$tmp"
  {
    echo "# K087 munt manifest $(date -Is)"
    echo "keyfmt <src16>_<hdr16>_<def8> (src+include+flags, TAG경로 정규화)"
    echo "def $(grep -o -e 'key=[^ ]*' "$B/k087_munt_reuse.log" | head -1 | rev | cut -d_ -f1 | rev) KH_DEF(NORM)+-include+config.h"
    echo "config $(sha256sum "$CONFIG_H" | cut -d' ' -f1) mt32_gen/config.h"
    echo "muntsrc $(sha256sum "$MUNT_SRC/c_interface/c_interface.cpp" | cut -c1-16) c_interface.cpp head"
    cat "$B/k087_munt_reuse.log"
  } > "$B/k087_munt_manifest.txt"
  local nbad
  nbad=$(grep -v -e '^0 ' -e '^CACHE' "$B/res_munt.txt" | wc -l)
  [ "$nbad" = "0" ] || { echo "거부: munt 미완성 ${nbad}줄"; grep -v -e '^0 ' -e '^CACHE' "$B/res_munt.txt" | head; return 3; }
  [ "$(wc -l < "$B/res_munt.txt")" = "30" ] || { echo "거부: munt 30줄 아님"; return 3; }
  echo "k087 munt ok fresh=$(grep -c '^0 ' "$B/res_munt.txt") cache=$(grep -c '^CACHE' "$B/res_munt.txt")"
}
