# K-015-s2 frag PREP: 공용 소스 목록(common_srcs.tsv)이 컴파일 대상의 유일한 원천.
# T9/T11/T137 파일은 분류 기준일 뿐, 목록에 없는 행은 어떤 목록에도 들어가지 않는다.
TSV="${K015S2_SRCS:-$W/tools/common_srcs.tsv}"
[ -f "$TSV" ] || { echo "거부: 공용 목록 없음 $TSV"; exit 2; }
TSV_N=$(wc -l < "$TSV"); [ "$TSV_N" = 327 ] || { echo "거부: 공용 목록 327 아님 ($TSV_N)"; exit 3; }
C_CORE=$(awk -F'\t' '$2=="CORE"' "$TSV" | wc -l); C_MIDI=$(awk -F'\t' '$2=="MIDI"' "$TSV" | wc -l); C_APP=$(awk -F'\t' '$2=="APP"' "$TSV" | wc -l)
[ "$C_CORE" = 317 ] && [ "$C_MIDI" = 2 ] && [ "$C_APP" = 8 ] || { echo "거부: 덩어리 CORE=$C_CORE MIDI=$C_MIDI APP=$C_APP"; exit 3; }
[ "$(cut -f1 "$TSV" | sort | uniq -d | wc -l)" = 0 ] || { echo "거부: 목록 경로 중복"; exit 3; }
# K-397: 셋째 칸이 WIN 인 줄은 안드로이드에서 안 굽는다(RetroWave = AGPL-3.0+, 외부 보드 둘 = 라이선스 글 없음, gui_tk 와 opus.c = GPL-3.0+ 와 그것만 쓰는 opus 부품). 목록은 tsv 한 곳
awk -F'\t' '$3 != "WIN" && $3 != "NONE"' "$TSV" | sed -e "s|^\$ANA/|$ANA/|" -e "s|^\$W/|$W/|" -e "s|^\$B/|$B/|" -e "s|^\$PNGSRC/|$PNGSRC/|" -e "s|^\$T6ZLIB/|$T6ZLIB/|" | cut -f1 > "$B/k015s2_tsv_abs.txt"
# 문자열 대조용 정규화 (실제 컴파일에 쓰는 목록·경로 문자열은 원형 그대로 — pz__ 접두 등 레거시와 바이트 동일)
while IFS= read -r l; do case "$l" in /*) realpath -ms "$l";; *) printf '%s\n' "$l";; esac; done < "$B/k015s2_tsv_abs.txt" > "$B/k015s2_tsv_norm.txt"
for k in src/gensei_host.cpp src/pc98_savestate.cpp src/pc98_fm_state.cpp src/midi/kh_midi_fluid.cpp src/kh_mpu401_hook.cpp core_patch/vga_draw.cpp core_patch/vga_pc98_cg.cpp core_added/vga_pc98_state.cpp android/kh_flock.cpp; do
  grep -F -q "$k" "$TSV" || { echo "거부: tsv에 kh원본 없음 $k"; exit 3; }
  [ -f "$W/$k" ] || { echo "거부: 사본에 kh원본 없음 $W/$k"; exit 3; }
done
grep -F -x -f "$B/k015s2_tsv_norm.txt" "$T9/srcs_core.txt" | grep -v -e "hardware/vga_draw.cpp" -e "hardware/vga_pc98_cg.cpp" > "$B/k015s2_core.list"
[ "$(wc -l < "$B/k015s2_core.list")" = 126 ] || { echo "거부: tsv core 126 아님"; exit 3; }
# K-062d: drive_local host-dir bypass. $ANA 원본에 core_patches/0020만 적용한 shadow TU를
# 빌드dir에 만든다. 컴파일은 파이프라인 coreB 뒤 명시행(vga 방식, -I$ANA/src/dos)이 맡고,
# core 목록은 손대지 않는다(159행 유지, $ANA 원본도 그대로 컴파일된 뒤 shadow로 덮어씀).
K062D_SH="$B/shadow/dos/drive_local.cpp"
mkdir -p "$B/shadow/dos" || { echo "거부: K-062d shadow dir 실패"; exit 3; }
K062D_T=$(mktemp -d) || { echo "거부: K-062d tmp 실패"; exit 3; }
mkdir -p "$K062D_T/dos" && cp "$ANA/src/dos/drive_local.cpp" "$K062D_T/dos/drive_local.cpp" || { echo "거부: K-062d 원본 복사 실패"; exit 3; }
(cd "$K062D_T" && git apply -p1 --whitespace=nowarn "$W/core_patches/0020-hostdir-bypass.patch") || { echo "거부: K-062d 0020 적용 실패"; exit 3; }
cp "$K062D_T/dos/drive_local.cpp" "$K062D_SH" && rm -rf "$K062D_T" || { echo "거부: K-062d shadow 확정 실패"; exit 3; }
[ -s "$K062D_SH" ] || { echo "거부: K-062d shadow 없음"; exit 3; }
echo "K062d shadow ok $K062D_SH"
grep -F -x -f "$B/k015s2_tsv_norm.txt" "$T9/srcs_extra.txt" | grep -v -e "/ints/bios.cpp" -e "/hardware/mixer.cpp" > "$B/k015s2_extra.list"
[ "$(wc -l < "$B/k015s2_extra.list")" = 57 ] || { echo "거부: tsv extra 57 아님"; exit 3; }
grep -F -x -f "$B/k015s2_tsv_norm.txt" "$T11/png_zlib_srcs.txt" > "$B/k015s2_pz.list"
[ "$(wc -l < "$B/k015s2_pz.list")" = 25 ] || { echo "거부: tsv pz 25 아님"; exit 3; }
awk '{print $1}' "$T137/all_t10.lst" | grep -F -x -f "$B/k015s2_tsv_norm.txt" | grep -a -v -e "vs/freetype/" -e "vs/libpng/" -e "vs/zlib/" -e "vs/sdlnet/SDLnet\.c$" -e "misc/ethernet\.cpp$" -e "serialport/softmodem\.cpp$" -e "hardware/mpu401\.cpp$" -e "fluidsynth/fluid_seq\.c$" -e "mic_input_win32\.cpp$" -e "sdl2/src/timer/SDL_timer\.c$" | sort > "$B/t10add.list"
[ "$(wc -l < "$B/t10add.list")" = 55 ] || { echo "거부: tsv t10 55 아님"; exit 3; }
echo "K015s2 tsv gate ok core=159 extra=61 pz=25 t10=67 kh=9"
