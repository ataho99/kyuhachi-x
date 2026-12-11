# K-015-s4 frag SAVE: t10 직후 (kh+MIDI+APP 완성 시점) MISS분을 해시 슬롯에 저장. HIT면 생략.
# 호출 시점 변수: $W(사본) $B(빌드dir). 키는 여기서 재계산(같은 셸 변수 공유 의존 금지).
# K-053: K-039c의 저장 skip을 걷어내고 헤더 반영 키로 교체 (restore와 동일 키).
[ -f "$W/tools/k015s4_midi_app_cache.sh" ] || { echo "거부: s4 캐시 스크립트 없음"; exit 3; }
. "$W/tools/k015s4_midi_app_cache.sh"
# K-015-s6: 정본 실행도 허용 — 파이프라인의 $WB 우선, 재개/K-015a 존재로 검증.
K015S4_WB="${WB:-$(cd "$W/../.." && pwd)}"
[ -d "$K015S4_WB/../재개/K-015a" ] || { [ -d "$W/../재개/K-015a" ] && K015S4_WB="$W"; }
S4H2=$(k015s4_midihashes "$W" "$K015S4_WB") || { echo "거부: s4 저장 해시 실패"; exit 3; }
S4HH2=$(k015s4_midi_hdrhashes "$W" "$B" "$K015S4_WB") || { echo "거부: s4 저장 헤더 해시 실패"; exit 3; }
K015S4_FKEY="$(echo "$S4H2" | cut -d' ' -f1)_$(echo "$S4HH2" | cut -d' ' -f1)_$(echo "$S4H2" | cut -d' ' -f3)"
K015S4_HKEY="$(echo "$S4H2" | cut -d' ' -f2)_$(echo "$S4HH2" | cut -d' ' -f2)_$(echo "$S4H2" | cut -d' ' -f1)_$(echo "$S4H2" | cut -d' ' -f3)"
if [ ! -f "$W/tools/k015s4_midi_app_cache.sh" ]; then echo "거부: s4 캐시 스크립트 없음"; exit 3; fi
S4SAVED=0
s4_save_one() {
  local slotdir="$1" obj="$2"
  if [ -f "$B/obj/$obj" ] && [ ! -f "$W/cache/$slotdir" ]; then
    mkdir -p "$(dirname "$W/cache/$slotdir")"
    cp "$B/obj/$obj" "$W/cache/$slotdir"
    S4SAVED=$((S4SAVED+1))
    echo "K015s4 save $obj -> $slotdir"
  fi
}
s4_save_one "midi_fluid_and/$K015S4_FKEY.o" "kh_midi_fluid.cpp.o"
s4_save_one "midi_hook_and/$K015S4_HKEY.o" "kh_mpu401_hook.cpp.o"
s4_app_save() {
  local rel="$1" obj="$2" src="$3"
  local safe key
  safe=$(echo "$obj" | tr '.' '_')
  key=$(k015s4_appkey "$W" "$B" "$src") || { echo "거부: s4 app 저장 키 실패 $src"; exit 3; }
  if [ -f "$B/.k_${safe}" ] && [ "$(cat "$B/.k_${safe}")" != "$key" ]; then echo "CACHE SKIP-SAVE $obj: 빌드 중 소스가 바뀜($(cat "$B/.k_${safe}") -> $key)" | tee -a "$B/k015s4_reuse.log"; return 0; fi   # K-200
  s4_save_one "app_${safe}_and/$key.o" "$obj"
}
s4_app_save "src/gensei_host.cpp" "gensei_host.cpp.o" "$W/src/gensei_host.cpp"
s4_app_save "src/pc98_savestate.cpp" "pc98_savestate.cpp.o" "$W/src/pc98_savestate.cpp"
s4_app_save "src/pc98_fm_state.cpp" "pc98_fm_state.cpp.o" "$W/src/pc98_fm_state.cpp"
s4_app_save "android/kh_flock.cpp" "kh_flock.cpp.o" "$W/android/kh_flock.cpp"
s4_app_save "B/and_main.cpp" "and_main.cpp.o" "$B/and_main.cpp"
s4_app_save "B/kh_seek64.cpp" "kh_seek64.cpp.o" "$B/kh_seek64.cpp"
s4_app_save "B/and_wraps.cpp" "and_wraps.cpp.o" "$B/and_wraps.cpp"
k015s4_manifest "$W" "$K015S4_WB" "$W/cache/s4_manifest_$K015S4_FKEY.txt" "$B" || echo "주의: s4 manifest 실패"
echo "K015s4 save done new=$S4SAVED fkey=$K015S4_FKEY hkey=$K015S4_HKEY" | tee "$B/k015s4_save.log"
# 컴파일 단위 집계 (kh 12 + stubs, CACHE vs 실제). 증거용.
{
  echo -n "kh_cache="
  grep -c '^CACHE' "$B/k015s4_reuse.log" 2>/dev/null || echo 0
  echo -n "kh_miss="
  grep -c '^MISS' "$B/k015s4_reuse.log" 2>/dev/null || echo 0
} > "$B/k015s4_compiled.txt"
cat "$B/k015s4_compiled.txt"
