#!/bin/bash
# S2: DOSBox-X 원본(DOSBOX_X.lock 의 sha256 과 일치해야 함)에 core_patches/*.patch 를 적용해 컴파일용 사본을 만든다.
# 사용: tools/apply_core_patches.sh <출력폴더>   (환경변수 KH_DBX_SRC = 원본 src 폴더, 기본 $KH_DBX/src, tools/paths.sh)
# 출력: bios_B.cpp (= ints/bios.cpp + 패치) · mixer_P.cpp (= hardware/mixer.cpp + 패치). 나머지 패치는 --check 만(미리 빌드한 obj 가 쓰는 파일).
R=$(cd "$(dirname "$0")/.." && pwd); LOCK=$R/DOSBOX_X.lock; OUT=${1:?출력폴더}; [ -n "${KH_DBX_SRC:-}${KH_DBX:-}" ] || . "$R/tools/paths.sh"; ORIG=${KH_DBX_SRC:-$KH_DBX/src}
[ -f "$LOCK" ] || { echo "apply_core: DOSBOX_X.lock 없음"; exit 2; }
T=$(mktemp -d) || exit 2; trap 'rm -rf "$T"' EXIT
bad=0; n=0
while read -r sha rel; do case "$sha" in \#*|"") continue;; esac
  n=$((n+1)); f="$ORIG/$rel"; [ -f "$f" ] || { echo "apply_core: 원본 없음 $rel"; bad=1; continue; }
  got=$(sha256sum "$f" | cut -c1-64); [ "$got" = "$sha" ] || { echo "apply_core: sha 불일치 $rel (lock ${sha:0:12} / 실제 ${got:0:12})"; bad=1; continue; }
  mkdir -p "$T/$(dirname "$rel")"; cp "$f" "$T/$rel"; done < "$LOCK"
[ $bad = 0 ] || exit 3
cd "$T" || exit 2
cd "$T" || exit 2
SKIP="${KH_SKIP_CORE_PATCHES-}"; [ -n "$SKIP" ] && echo "apply_core: skip 집합 [$SKIP]"   # K-039: 공백 구분 베이스네임. 비어 있으면 기존과 완전히 동일하게 전부 적용
np=0; ns=0; sklist=""
for p in "$R"/core_patches/*.patch; do [ -f "$p" ] || continue; b="$(basename "$p")"
  case " $SKIP " in *" $b "*) echo "apply_core: 건너뜀 $b"; ns=$((ns+1)); sklist="$sklist $b"; continue;; esac   # K-039: 파일 삭제·이동 없이 목록에서만 제외
  np=$((np+1))
  git apply --check -p1 --whitespace=nowarn "$p" 2>&1 || { echo "apply_core: --check 실패 $b"; exit 4; }
  git apply -p1 --whitespace=nowarn "$p" || { echo "apply_core: 적용 실패 $b"; exit 4; }; done
mkdir -p "$OUT" && cp "$T/ints/bios.cpp" "$OUT/bios_B.cpp" && cp "$T/hardware/mixer.cpp" "$OUT/mixer_P.cpp" || exit 5
echo "apply_core: 원본 $n개 sha 일치 · 패치 적용 ${np}개 · 건너뜀 ${ns}개${sklist} · bios_B.cpp $(sha256sum "$OUT/bios_B.cpp" | cut -c1-12) mixer_P.cpp $(sha256sum "$OUT/mixer_P.cpp" | cut -c1-12)"
# K-062d: localDrive basedir bypass TU (= dos/drive_local.cpp + 0020). win/android both compile this instead of the prebuilt/$ANA original.
mkdir -p "$OUT" && cp "$T/dos/drive_local.cpp" "$OUT/drive_local_K062d.cpp" || exit 5
echo "apply_core: drive_local_K062d.cpp $(sha256sum "$OUT/drive_local_K062d.cpp" | cut -c1-12)"
# K-093b: E_Exit + DEBUG_ShowMsg 안드 로그 패치 사본 (0021). 안드 파이프라인이 core/extra 목록의 원본 대신 이 사본을 컴파일한다.
# (디렉터리镜像 유지가 필수: debug_gui.cpp의 같은-dir 인클루드 debug_mcp.h/debug_inc.h가 따로 -I에 없으므로 flat 복사는 컴파일 실패한다.)
mkdir -p "$OUT/misc" "$OUT/debug" "$OUT/hardware" || exit 5
cp "$T/hardware/adlib.cpp" "$OUT/hardware/adlib.cpp" || exit 5   # K-397: 0022 (안드만 컴파일)
mkdir -p "$OUT/dos" && cp "$T/dos/dos_programs.cpp" "$OUT/dos/dos_programs.cpp" && cp "$ORIG"/dos/*.h "$OUT/dos/" || exit 5   # K-398: 0023 (두 앱). 옆 머리글(drives.h 따위)이 없으면 안드에서 안 구워짐
cp "$T/misc/support.cpp" "$OUT/misc/support.cpp" || exit 5
cp "$T/debug/debug_gui.cpp" "$OUT/debug/debug_gui.cpp" || exit 5
cp "$ORIG/debug/debug_mcp.h" "$OUT/debug/debug_mcp.h" || exit 5
cp "$ORIG/debug/debug_inc.h" "$OUT/debug/debug_inc.h" || exit 5
echo "apply_core: misc/support.cpp $(sha256sum "$OUT/misc/support.cpp" | cut -c1-12) debug/debug_gui.cpp $(sha256sum "$OUT/debug/debug_gui.cpp" | cut -c1-12)"
