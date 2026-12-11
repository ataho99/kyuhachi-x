# K-015-s4 frag RESTORE: prep 직후 MIDI 키 + APP 파일별 키로 적중 시 복원 (MISS면 그대로 컴파일).
# 호출 시점 변수: $W(사본) $B(빌드dir) $WB(작업본=갈아엎기/작업본). s3 restore 블록 뒤에 둔다.
# K-053: K-039c의 무조건 MISS를 걷어내고 헤더 반영 키로 교체.
#  APP 키 = <src .cpp sha16>_<헤더집합 sha16> (k015s4_appkey, TU 예외 없음)
#  MIDI 키 = fluid <FH>_<FHH>_<FR>, hook <HH>_<HHH>_<FH>_<FR> (기존 필드 순서 유지)
K015S4_CACHE_SH="$W/tools/k015s4_midi_app_cache.sh"
[ -f "$K015S4_CACHE_SH" ] || { echo "거부: s4 캐시 스크립트 없음 $K015S4_CACHE_SH"; exit 3; }
. "$K015S4_CACHE_SH"
# K-015-s6: 정본 실행도 허용 — 파이프라인의 $WB 우선, 재개/K-015a 존재로 검증.
K015S4_WB="${WB:-$(cd "$W/../.." && pwd)}"
[ -d "$K015S4_WB/../재개/K-015a" ] || { [ -d "$W/../재개/K-015a" ] && K015S4_WB="$W"; }
S4H=$(k015s4_midihashes "$W" "$K015S4_WB") || { echo "거부: s4 MIDI 해시 계산 실패"; exit 3; }
K015S4_FH=$(echo "$S4H" | cut -d' ' -f1); K015S4_HH=$(echo "$S4H" | cut -d' ' -f2); K015S4_FR=$(echo "$S4H" | cut -d' ' -f3)
S4HH=$(k015s4_midi_hdrhashes "$W" "$B" "$K015S4_WB") || { echo "거부: s4 MIDI 헤더 해시 실패"; exit 3; }
K015S4_FHH=$(echo "$S4HH" | cut -d' ' -f1); K015S4_HHH=$(echo "$S4HH" | cut -d' ' -f2)
K015S4_FKEY="${K015S4_FH}_${K015S4_FHH}_${K015S4_FR}"; K015S4_HKEY="${K015S4_HH}_${K015S4_HHH}_${K015S4_FH}_${K015S4_FR}"
echo "K015s4 midi fkey=$K015S4_FKEY hkey=$K015S4_HKEY"
rm -f "$B/.midi_fluid_hit" "$B/.midi_hook_hit" "$B"/.app_*_hit
: > "$B/k015s4_reuse.log"
# MIDI fluid (슬롯 _and: win COFF와 분리, s4에서 혼입 1건 확인 후 분리)
if [ -f "$W/cache/midi_fluid_and/$K015S4_FKEY.o" ]; then
  cp "$W/cache/midi_fluid_and/$K015S4_FKEY.o" "$B/obj/kh_midi_fluid.cpp.o"
  : > "$B/.midi_fluid_hit"
  echo "CACHE kh_midi_fluid (s4 midi hit fkey=$K015S4_FKEY)" | tee -a "$B/k015s4_reuse.log"
else
  echo "MISS kh_midi_fluid fkey=$K015S4_FKEY" | tee -a "$B/k015s4_reuse.log"
fi
# MIDI hook (fluid 의존: fluid 해시 포함 키, 슬롯 _and)
if [ -f "$W/cache/midi_hook_and/$K015S4_HKEY.o" ]; then
  cp "$W/cache/midi_hook_and/$K015S4_HKEY.o" "$B/obj/kh_mpu401_hook.cpp.o"
  : > "$B/.midi_hook_hit"
  echo "CACHE kh_mpu401_hook (s4 midi hit hkey=$K015S4_HKEY)" | tee -a "$B/k015s4_reuse.log"
else
  echo "MISS kh_mpu401_hook hkey=$K015S4_HKEY" | tee -a "$B/k015s4_reuse.log"
fi
# APP (W 원천 4종 + B 생성 3종) — K-053: 전 TU 동일 k015s4_appkey, 예외 분기 없음
s4_app_one() {
  local rel="$1" obj="$2" src="$3"
  local safe key
  safe=$(echo "$obj" | tr '.' '_')
  key=$(k015s4_appkey "$W" "$B" "$src") || { echo "거부: s4 app 키 실패 $src"; exit 3; }
  printf '%s' "$key" > "$B/.k_${safe}"   # K-200: 컴파일 전 키를 남겨 저장 때 대조
  if [ -f "$W/cache/app_${safe}_and/$key.o" ]; then
    cp "$W/cache/app_${safe}_and/$key.o" "$B/obj/$obj"
    : > "$B/.app_${safe}_hit"
    echo "CACHE $obj (s4 app hit $rel $key)" | tee -a "$B/k015s4_reuse.log"
  else
    echo "MISS $obj ($rel $key)" | tee -a "$B/k015s4_reuse.log"
  fi
}
s4_app_one "src/gensei_host.cpp" "gensei_host.cpp.o" "$W/src/gensei_host.cpp"
s4_app_one "src/pc98_savestate.cpp" "pc98_savestate.cpp.o" "$W/src/pc98_savestate.cpp"
s4_app_one "src/pc98_fm_state.cpp" "pc98_fm_state.cpp.o" "$W/src/pc98_fm_state.cpp"
s4_app_one "android/kh_flock.cpp" "kh_flock.cpp.o" "$W/android/kh_flock.cpp"
s4_app_one "B/and_main.cpp" "and_main.cpp.o" "$B/and_main.cpp"
s4_app_one "B/kh_seek64.cpp" "kh_seek64.cpp.o" "$B/kh_seek64.cpp"
s4_app_one "B/and_wraps.cpp" "and_wraps.cpp.o" "$B/and_wraps.cpp"
echo "K015s4 restore done reuse=$(grep -c '^CACHE' "$B/k015s4_reuse.log") miss=$(grep -c '^MISS' "$B/k015s4_reuse.log")"
