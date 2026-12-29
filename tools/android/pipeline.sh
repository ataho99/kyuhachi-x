#!/bin/bash
# K034b_and.sh -- K-033 안드 풀 재빌드 (libmain 새로 컴파일, K034 .o 재사용 0). 문구 교체 (작업본 res/strings 3종 + 동명 작업본 우선, 옛 andstage 사본 금지).
# K018s_and.sh 복사 기반. 차이점: gradle 스테이징에 KhDual.java·KhActivity(작업본/java)·assets 24·res 아이콘 13·매니페스트 alias 복원. 그 외 and_wraps cv()·K-018s(setnum+MIXFINAL) 유지.
#  ① TAG=K034b·VB=850, 산출 build/K034b_and + $KH_OUT (신규, 옛 .o 재사용 0)
#  ② and_wraps 11종을 t22 옛 동작(cv() 경유)으로 복원, and_main 진입 glue 복원(SDL_main 작업폴더·kh_args)
#  ③ gradle 스테이징용 CMakeLists 사본의 KH_VERSION_CODE는 작업본 정본(128) 그대로 사용
#  ② t137(zz19) all_t10 목록에서 67종 추가 컴파일 (S9 원 소스 pc98_lio 등 + GUI/midi) —
#     제외: freetype 9·vs/libpng 7·vs/zlib 2 (t11/pz와 중복) · vs/sdlnet/SDLnet.c (sdl2net과 중복)
#     · ethernet/softmodem (t137 미링크) · mpu401 (kh hook과 중복) · fluid_seq (fluid 정적lib과 중복위험)
#     · mic_input_win32 · SDL_timer (불필요, 링크 요구시 추가)
#  ③ gradle 스테이징용 CMakeLists 사본의 KH_VERSION_CODE만 56→128 (작업본 정본은 손대지 않음)
# 사용: bash K034b_and.sh <prep|fluid|coreA|coreB|extra|kh|t10|link|gradle|win|checks|all>
set -u
STAGE="${1:-all}"
SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
R="$SCRIPT_DIR"
W="${K015S2_W:?tools/build_and.sh 로 부를 것}"
B="$W/build/K034b_and"
TAG=K034b
VB=850
NDK="$KH_NDK"
BIN=$NDK/toolchains/llvm/prebuilt/linux-x86_64/bin
CXX28="$BIN/aarch64-linux-android28-clang++"
CC28="$BIN/aarch64-linux-android28-clang"
CXX21="$BIN/aarch64-linux-android21-clang"
NM="$BIN/llvm-nm"
ANA="$KH_DBX"
OLDAND="$B/anddata"   # tools/android/data 의 사본 (목록의 $ANA 따위를 아래에서 실제 경로로 폄)
T3SHIM="$OLDAND/t3/shim"
T6SHIM="$OLDAND/t6/shim6"
T6ZLIB="$KH_ZLIB"
T9="$OLDAND/t9"
T11="$OLDAND/t11"
T19="$OLDAND/t19"
T137="$OLDAND/t137"
SDLINC="$KH_SDL2/include"
PNGSRC="$KH_PNG"
FLUID_SRC="$W/../third_party/fluidsynth"
T7LIB="$KH_SDL2_LIBDIR"
ICONS="$W/tools/android/icons"
ANDTPL="$W/android/template"
ALOG="$R/K034b_and_out.txt"
exec >> >(tee -a "$ALOG") 2>&1
echo "== K034b $STAGE start $(date -Is) TAG=$TAG"
[ -f "$W/tools/android/data/t9/srcs_core.txt" ] || { echo "거부: tools/android/data 없음"; exit 2; }
mkdir -p "$OLDAND" && cp -r "$W/tools/android/data/." "$OLDAND/" || { echo "거부: 안드 데이터 복사 실패"; exit 2; }
sed -i -e "s|^\$ANA/|$ANA/|" -e "s|^\$PNGSRC/|$PNGSRC/|" -e "s|^\$T6ZLIB/|$T6ZLIB/|" -e "s|\$T7LIB|$T7LIB|" "$T9/srcs_core.txt" "$T9/srcs_extra.txt" "$T11/png_zlib_srcs.txt" "$T11/sdl_link.txt" "$T137/all_t10.lst"
[ -f "$W/CMakeLists.txt" ] || { echo "거부: 작업본 없음"; exit 2; }

if [ "$STAGE" = prep ] || [ "$STAGE" = all ]; then
if [ -f "$B/.prep_done" ]; then echo "prep skip(.prep_done)"; else
mkdir -p "$B/obj" "$B/log" "$B/cfg" "$B/shim" "$B/core_gen"
cp "$OLDAND/t6/cfg6/config.h" "$B/cfg/config.h"
cp "$T6SHIM/kh_shim.h" "$B/shim/kh_shim.h"
cat >> "$B/shim/kh_shim.h" <<'EOF'
/* K-014b: 작업본 host가 쓰는 Bionic POSIX 2종 (프로젝트 unistd 스텁이 가림) */
int usleep(unsigned);
void _exit(int);
EOF
mkdir -p "$B/shim_compat/sys"
cat > "$B/shim_compat/sys/timeb.h" <<'EOF'
/* K-014b: Android(Bionic)에 없는 sys/timeb.h 대용 (옛 t19/shim_sys와 같은 최소형) */
#pragma once
#include <time.h>
#include <sys/time.h>
struct timeb { time_t time; unsigned short millitm; short timezone; short dstflag; };
static inline int ftime(struct timeb * t) { struct timeval tv; gettimeofday(&tv, 0); t->time = tv.tv_sec; t->millitm = (unsigned short)(tv.tv_usec / 1000); t->timezone = 0; t->dstflag = 0; return 0; }
EOF
cp "$T6SHIM/ttf_pre.h" "$B/shim/ttf_pre.h"
{ echo '#define GENSEI_BUILD_ID "r024K034b"'; } > "$B/cfg/gensei_build_id.h"
{ echo "/* kh_version.h -- K034b (작업본 CMakeLists와 같은 값, NDK용 사본) */"
  echo "#ifndef KH_VERSION"
  echo "#define KH_VERSION"
  echo "#define KH_VER_MAJOR 0"
  echo "#define KH_VER_MINOR 7"
  echo "#define KH_VER_PATCH 8"
  echo "#define KH_VER_BUILD $VB"
  echo "#define KH_BUILD \"K034b\""
  echo "#define KH_VER_BASE \"0.7.8\""
  echo "#define KH_VERSION \"0.7.8-K034b\""
  if [ -n "${KH_BUILD_TAG:-}" ]; then echo "#define KH_BUILD_TAG_STR \" $KH_BUILD_TAG\""; else echo "#define KH_BUILD_TAG_STR \"\""; fi   # K-367: 굽기 판 이름 (환경변수 KH_BUILD_TAG, 비면 없음)
  echo "#endif"
} > "$B/cfg/kh_version.h"
bash "$W/tools/apply_core_patches.sh" "$B/core_gen" || { echo "거부: 코어 패치 적용 실패"; exit 3; }
python3 "$R/mixfinal_patch.py" "$B/core_gen/mixer_P.cpp" || { if grep -q "MIXFINAL" "$B/core_gen/mixer_P.cpp"; then echo "mixfinal skip(이미 패치됨, 0012-mixfinal 정식 반영 유지)"; else echo "거부: MIXFINAL 후처리 실패"; exit 3; fi; }
# K-034b-0014: 생성 코어 overrun stderr → 안드 로그 (build-dir 적용, core_patches·원본 미수정)
python3 "$R/apply_0014.py" "$B/core_gen/mixer_P.cpp" || { echo "거부: 0014 적용 실패"; exit 3; }
# K-034b-①: fluid 로그 핸들러 삽입 사본 (작업본 src는 손대지 않음)
python3 "$R/make_fluidcopy.py" "$W/src/midi/kh_midi_fluid.cpp" "$B/kh_midi_fluid_K034b.cpp" || { echo "거부: fluid 사본 실패"; exit 3; }
echo "K034b marks: 0014=$(grep -c "K-034b-0014" "$B/core_gen/mixer_P.cpp") fluidlog=$(grep -c "fluid_set_log_function" "$B/kh_midi_fluid_K034b.cpp")"
cat > "$B/and_main.cpp" <<'EOF'
// K-014d: Android 진입 glue (옛 t22/kh_android_main.cpp SDL_main부 복원, 새로 작성 아님).
// wraps 본체는 and_wraps.cpp에 있다. g_base는 readlink 래퍼와 공유한다.
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
extern "C" {
const char * SDL_AndroidGetExternalStoragePath(void);
int main(int, char **);
FILE * __real_fopen(const char *, const char *);
char g_base[768] = "";
static char g_argbuf[3072];
static char * g_argv[64];
int SDL_main(int argc, char ** argv) {
    const char * e = SDL_AndroidGetExternalStoragePath();
    if (e && *e) { snprintf(g_base, sizeof g_base, "%s", e); mkdir(g_base, 0775); chdir(g_base); }
    char ap[900]; snprintf(ap, sizeof ap, "%s/kh_args.txt", g_base);
    FILE * f = g_base[0] ? __real_fopen(ap, "r") : 0;
    if (f) {
        int n = 0; size_t used = 0; char ln[512]; g_argv[n++] = argc > 0 ? argv[0] : (char *)"Kyuhachi";
        while (n < 62 && fgets(ln, sizeof ln, f)) {
            size_t l = strlen(ln); while (l && (ln[l - 1] == '\n' || ln[l - 1] == '\r' || ln[l - 1] == ' ')) ln[--l] = 0;
            if (!l || ln[0] == '#' || used + l + 1 > sizeof g_argbuf) continue;
            memcpy(g_argbuf + used, ln, l + 1); g_argv[n++] = g_argbuf + used; used += l + 1;
        }
        fclose(f); g_argv[n] = 0; return main(n, g_argv);
    }
    return main(argc, argv);
}
extern "C" unsigned int gensei_stub_counts[1] = { 0 };
extern "C" const char * const gensei_stub_names[1] = { 0 };
extern "C" const int gensei_stub_n = 0;
}
EOF
printf '#include <stdio.h>\n#include <stdint.h>\nextern "C" { int fseeko64(FILE*f,int64_t o,int w){return fseek(f,(long)o,w);} int64_t ftello64(FILE*f){return (int64_t)ftell(f);} }\n' > "$B/kh_seek64.cpp"
cat > "$B/and_wraps.cpp" <<'EOF'
// K-014d: --wrap 12종 중 flock 제외 11종의 실제 전달자 (옛 t22/kh_android_main.cpp 13-38 복원).
// 작업본 android/kh_flock.cpp는 flock 1종만 정의한다. 전부 cv() 경유: '\' -> '/'.
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#include <dirent.h>
extern "C" {
extern char g_base[768];
static const char * cv(const char * p, char * b, size_t n) { if (!p || !strchr(p, '\\')) return p; size_t i = 0; for (; p[i] && i + 1 < n; i++) b[i] = (p[i] == '\\') ? '/' : p[i]; b[i] = 0; return b; }
FILE *__real_fopen(const char *, const char *);
FILE *__wrap_fopen(const char *p, const char *m) { char b[1024]; return __real_fopen(cv(p, b, sizeof b), m); }
int __real_stat(const char *, struct stat *);
int __wrap_stat(const char *p, struct stat *s) { char b[1024]; return __real_stat(cv(p, b, sizeof b), s); }
int __real_lstat(const char *, struct stat *);
int __wrap_lstat(const char *p, struct stat *s) { char b[1024]; return __real_lstat(cv(p, b, sizeof b), s); }
int __real_access(const char *, int);
int __wrap_access(const char *p, int m) { char b[1024]; return __real_access(cv(p, b, sizeof b), m); }
int __real_mkdir(const char *, mode_t);
int __wrap_mkdir(const char *p, mode_t m) { char b[1024]; return __real_mkdir(cv(p, b, sizeof b), m); }
int __real_rmdir(const char *);
int __wrap_rmdir(const char *p) { char b[1024]; return __real_rmdir(cv(p, b, sizeof b)); }
int __real_unlink(const char *);
int __wrap_unlink(const char *p) { char b[1024]; return __real_unlink(cv(p, b, sizeof b)); }
int __real_rename(const char *, const char *);
int __wrap_rename(const char *a, const char *c) { char b[1024], d[1024]; return __real_rename(cv(a, b, sizeof b), cv(c, d, sizeof d)); }
DIR *__real_opendir(const char *);
DIR *__wrap_opendir(const char *p) { char b[1024]; return __real_opendir(cv(p, b, sizeof b)); }
int __real_chdir(const char *);
int __wrap_chdir(const char *p) { char b[1024]; return __real_chdir(cv(p, b, sizeof b)); }
ssize_t __real_readlink(const char *, char *, size_t);
ssize_t __wrap_readlink(const char *p, char *buf, size_t n) {
    if (p && g_base[0] && !strcmp(p, "/proc/self/exe")) { char t[900]; int l = snprintf(t, sizeof t, "%s/Kyuhachi", g_base); if (l < 0) l = 0; if ((size_t)l > n) l = (int)n; memcpy(buf, t, (size_t)l); return l; }
    return __real_readlink(p, buf, n);
}
}
EOF
{ echo "{ global: *; local:"; for s in glActiveTexture glBindTexture glBlendFunc glClear glClearColor glClearStencil glColor4f glColor4ub glDeleteTextures glDisable glDrawArrays glEnable glFinish glFlush glGenTextures glGetError glGetIntegerv glGetString glHint glLoadIdentity glMatrixMode glPixelStorei glPopMatrix glPushMatrix glReadPixels glScissor glShadeModel glStencilFunc glStencilOp glTexEnvi glTexImage2D glTexParameteri glTexSubImage2D glViewport iconv iconv_open iconv_close fseeko64 ftello64 _Unwind_Resume; do echo "  $s;"; done; echo "};"; } > "$B/kh_vs.map"
for s in glActiveTexture glBindTexture glBlendFunc glClear glClearColor glClearStencil glColor4f glColor4ub glDeleteTextures glDisable glDrawArrays glEnable glFinish glFlush glGenTextures glGetError glGetIntegerv glGetString glHint glLoadIdentity glMatrixMode glPixelStorei glPopMatrix glPushMatrix glReadPixels glScissor glShadeModel glStencilFunc glStencilOp glTexEnvi glTexImage2D glTexParameteri glTexSubImage2D glViewport iconv iconv_open iconv_close fseeko64 ftello64 _Unwind_Resume; do echo "$s"; done > "$B/gls.txt"
SNDINC=$(find "$ANA/src/hardware/snd_pc98" -type d | sed 's/^/-I/' | tr '\n' ' ')
echo "INC_BASE_START"
INC_BASE="-I$B/cfg -I$B/shim -I$T3SHIM -I$ANA/vs -I$ANA/include -I$ANA/src -I$ANA/src/hardware -I$ANA/src/hardware/snd -I$ANA/src/gui -I$ANA/src/libs -I$ANA/src/libs/gui_tk -I$ANA/src/cpu -I$ANA/src/aviwriter -I$ANA -I$SDLINC -I$PNGSRC -I$T6ZLIB -I$T6ZLIB/contrib/minizip -I$ANA/vs/freetype/include -I$ANA/vs/sdl2net $SNDINC -I$W/src -I$ANA/src/libs/mt32 -I$ANA/src/vs/sdlnet -I$ANA/src/vs/sdl2net"
echo "$INC_BASE" > "$B/inc_base.txt"
CORE_DEF="-D_GNU_SOURCE -DHAVE_STRCASECMP=1 -D_M_ARM64 -DC_SDL2=1 -DGH_DOSKERNEL -D_FILE_OFFSET_BITS=64 -include $B/shim/kh_shim.h"
echo "$CORE_DEF" > "$B/core_def.txt"
echo "INC_BASE_END"
# K-014c t10 추가 목록: t137 all_t10 첫토큰에서 제외 25종을 뺀 67종
awk '{print $1}' "$T137/all_t10.lst" | grep -a -v -e "vs/freetype/" -e "vs/libpng/" -e "vs/zlib/" -e "vs/sdlnet/SDLnet\.c$" -e "misc/ethernet\.cpp$" -e "serialport/softmodem\.cpp$" -e "hardware/mpu401\.cpp$" -e "fluidsynth/fluid_seq\.c$" -e "mic_input_win32\.cpp$" -e "sdl2/src/timer/SDL_timer\.c$" | sort > "$B/t10add.list"
wc -l "$B/t10add.list"
touch "$B/.prep_done"
fi
fi

if [ "$STAGE" = fluid ] || [ "$STAGE" = all ]; then
if [ -s "$B/libfluidsynth_global.a" ]; then echo "fluid skip(산출 있음)"; else
export http_proxy=http://127.0.0.1:9 https_proxy=http://127.0.0.1:9 HTTP_PROXY=http://127.0.0.1:9 HTTPS_PROXY=http://127.0.0.1:9 ALL_PROXY=http://127.0.0.1:9
FBUILD=$HOME/K034b_fluid_build
if [ -s "$FBUILD/src/libfluidsynth.a" ]; then echo "fluid build skip(산출 있음)"; else
rm -rf "$FBUILD"; mkdir -p "$FBUILD"
cmake -S "$FLUID_SRC" -B "$FBUILD" -G "Unix Makefiles" \
  -DCMAKE_TOOLCHAIN_FILE=$NDK/build/cmake/android.toolchain.cmake \
  -DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-21 \
  -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=OFF \
  -DCMAKE_POSITION_INDEPENDENT_CODE=ON \
  -DGCEM_INCLUDE_DIR="$W/third_party/gcem" \
  -DCMAKE_HAVE_LIBC_PTHREAD=1 \
  -DCMAKE_C_BYTE_ORDER=LITTLE_ENDIAN -DCMAKE_CXX_BYTE_ORDER=LITTLE_ENDIAN \
  -DFETCHCONTENT_FULLY_DISCONNECTED=ON -DFETCHCONTENT_UPDATES_DISCONNECTED=ON \
  -Denable-alsa=OFF -Denable-aufile=OFF -Denable-coreaudio=OFF -Denable-coremidi=OFF \
  -Denable-dart=OFF -Denable-dbus=OFF -Denable-dsound=OFF -Denable-framework=OFF \
  -Denable-ipv6=OFF -Denable-jack=OFF -Denable-kai=OFF -Denable-ladspa=OFF \
  -Denable-libsndfile=OFF -Denable-midishare=OFF -Denable-native-dls=OFF \
  -Denable-network=OFF -Denable-oboe=OFF -Denable-opensles=OFF -Denable-oss=OFF \
  -Denable-pipewire=OFF -Denable-portaudio=OFF -Denable-pulseaudio=OFF \
  -Denable-readline=OFF -Denable-sdl3=OFF -Denable-signalsmith=OFF -Denable-systemd=OFF \
  -Denable-openmp=OFF \
  -Denable-wasapi=OFF -Denable-waveout=OFF -Denable-winmidi=OFF 2>&1 | tail -n 6
echo "fluid configure rc=${PIPESTATUS[0]}"
cmake --build "$FBUILD" 2>&1 | tail -n 6
echo "fluid build rc=${PIPESTATUS[0]}"
fi
find "$FBUILD" -name "libfluidsynth.a" 2>/dev/null
FLUID_LIB_SRC=$(find "$FBUILD" -name "libfluidsynth.a" | head -1)
cp "$FLUID_LIB_SRC" "$B/libfluidsynth.a"
"$BIN/llvm-objcopy" --wildcard --globalize-symbol='fluid_*' --wildcard --globalize-symbol='new_fluid_*' --wildcard --globalize-symbol='delete_fluid_*' "$B/libfluidsynth.a" "$HOME/K034b_fluid_global.a" && cp "$HOME/K034b_fluid_global.a" "$B/libfluidsynth_global.a"
echo "fluid global sym: $("$NM" "$B/libfluidsynth_global.a" 2>/dev/null | grep -c ' T fluid_synth_')"
mkdir -p "$B/fluid_gen"; cp -r "$FBUILD/include/." "$B/fluid_gen/" 2>/dev/null
unset http_proxy https_proxy HTTP_PROXY HTTPS_PROXY ALL_PROXY
fi
fi

compile_core_one(){
  s=$1
  b=$(basename "$s")
  out="$B/obj/$b.o"
  if [ -s "$out" ]; then echo "SKIP $s"; return 0; fi
  case "$s" in *.c) CC="$CC28 -x c";; *) CC="$CXX28 -std=c++17 -x c++";; esac
  timeout 1200 $CC -c -fPIC -O3 -w -ferror-limit=0 -D_M_ARM64 $CORE_DEF $INC_BASE "$s" -o "$out" > "$B/log/$b.log" 2>&1
  echo "$? $s"
}
compile_extra_one(){
  s=$1
  b=$(basename "$s"); d=$(basename "$(dirname "$s")"); k="${d}__$b"
  out="$B/obj/$k.o"
  if [ -s "$out" ]; then echo "SKIP $s"; return 0; fi
  EXTRAFLAGS=""
  case "$s" in */gui/sdl_ttf.c) CC="$CXX28 -std=c++17 -x c++ -include $B/shim/ttf_pre.h";; *.c) CC="$CC28 -x c";; *) CC="$CXX28 -std=c++17 -x c++";; esac
  case "$s" in */cpu/core_dynrec.cpp) EXTRAFLAGS="-include sys/mman.h -DC_HAVE_MMAP=1 -DC_HAVE_MPROTECT=1";; esac
  timeout 1200 $CC -c -fPIC -O3 -w -ferror-limit=0 -D_M_ARM64 $CORE_DEF -Wno-register -DIOAPI_NO_64 $INC_BASE $EXTRAFLAGS "$s" -o "$out" > "$B/log/$k.log" 2>&1
  echo "$? $s"
}

if [ "$STAGE" = coreA ] || [ "$STAGE" = coreB ] || [ "$STAGE" = all ]; then
INC_BASE=$(cat "$B/inc_base.txt"); CORE_DEF=$(cat "$B/core_def.txt")
export B INC_BASE CORE_DEF CC28 CXX28
export -f compile_core_one
grep -v -e "hardware/vga_draw.cpp" -e "hardware/vga_pc98_cg.cpp" "$T9/srcs_core.txt" > "$B/core.list"
wc -l "$B/core.list"
if [ "$STAGE" = coreA ] || [ "$STAGE" = all ]; then
head -n 80 "$B/core.list" > "$B/coreA.list"
xargs -P 8 -I{} bash -c 'compile_core_one {}' < "$B/coreA.list" | sort -k2 > "$B/res_coreA.txt" || true
echo "coreA pass $(grep -c '^0 ' "$B/res_coreA.txt") / $(wc -l < "$B/res_coreA.txt") skip $(grep -c '^SKIP' "$B/res_coreA.txt")"
grep -v '^0 ' "$B/res_coreA.txt" | grep -v '^SKIP' | head -10
touch "$B/.coreA_done"
fi
if [ "$STAGE" = coreB ] || [ "$STAGE" = all ]; then
tail -n +81 "$B/core.list" > "$B/coreB.list"
xargs -P 8 -I{} bash -c 'compile_core_one {}' < "$B/coreB.list" | sort -k2 > "$B/res_coreB.txt" || true
echo "coreB pass $(grep -c '^0 ' "$B/res_coreB.txt") / $(wc -l < "$B/res_coreB.txt") skip $(grep -c '^SKIP' "$B/res_coreB.txt")"
grep -v '^0 ' "$B/res_coreB.txt" | grep -v '^SKIP' | head -10
timeout 1200 $CXX28 -std=c++17 -x c++ -c -fPIC -O3 -w -ferror-limit=0 -D_M_ARM64 $CORE_DEF $INC_BASE "$W/core_patch/vga_draw.cpp" -o "$B/obj/vga_draw.cpp.o" > "$B/log/vga_draw.cpp.log" 2>&1; echo "vga_draw rc=$?"
timeout 1200 $CXX28 -std=c++17 -x c++ -c -fPIC -O2 -w -ferror-limit=0 -D_M_ARM64 $CORE_DEF $INC_BASE "$W/core_patch/vga_pc98_cg.cpp" -o "$B/obj/vga_pc98_cg.cpp.o" > "$B/log/vga_pc98_cg.cpp.log" 2>&1; echo "vga_pc98_cg rc=$?"
touch "$B/.coreB_done"
fi
fi

if [ "$STAGE" = extra ] || [ "$STAGE" = all ]; then
INC_BASE=$(cat "$B/inc_base.txt"); CORE_DEF=$(cat "$B/core_def.txt")
export B INC_BASE CORE_DEF CC28 CXX28
export -f compile_extra_one
grep -v -e "/ints/bios.cpp" -e "/hardware/mixer.cpp" "$T9/srcs_extra.txt" > "$B/extra.list"
wc -l "$B/extra.list"
xargs -P 8 -I{} bash -c 'compile_extra_one {}' < "$B/extra.list" | sort -k2 > "$B/res_extra.txt" || true
echo "extra pass $(grep -c '^0 ' "$B/res_extra.txt") / $(wc -l < "$B/res_extra.txt") skip $(grep -c '^SKIP' "$B/res_extra.txt")"
grep -v '^0 ' "$B/res_extra.txt" | grep -v '^SKIP' | head -10
one_pz(){
  s=$1; b=$(basename "$s")
  case "$s" in $PNGSRC/*) k="png__$b";; $T6ZLIB/*) k="zlib__$b";; *) k="pz__$b";; esac
  out="$B/obj/$k.o"
  if [ -s "$out" ]; then echo "SKIP $s"; return 0; fi
  timeout 1200 $CC28 -x c -c -fPIC -O3 -w -ferror-limit=0 -D_M_ARM64 $CORE_DEF -Wno-register -DIOAPI_NO_64 $INC_BASE -I$PNGSRC -I$T6ZLIB "$s" -o "$out" > "$B/log/$k.log" 2>&1
  echo "$? $s"
}
export -f one_pz
export PNGSRC T6ZLIB
xargs -P 8 -I{} bash -c 'one_pz {}' < "$T11/png_zlib_srcs.txt" | sort -k2 > "$B/res_pz.txt" || true
echo "pz pass $(grep -c '^0 ' "$B/res_pz.txt") / $(wc -l < "$B/res_pz.txt") skip $(grep -c '^SKIP' "$B/res_pz.txt")"
grep -v '^0 ' "$B/res_pz.txt" | grep -v '^SKIP' | head -10
touch "$B/.extra_done"
fi

if [ "$STAGE" = kh ] || [ "$STAGE" = all ]; then
INC_BASE=$(cat "$B/inc_base.txt"); CORE_DEF=$(cat "$B/core_def.txt")
FLUID_INC="-I$FLUID_SRC/include -I$B/fluid_gen"
KH_INC_ALL="-I$W/src $FLUID_INC -I$SDLINC $INC_BASE -I$W/third_party/quasi88/src/LIBRETRO -I$W/third_party/quasi88/src/LIBRETRO/libretro-common/include"   # K-360: kh88_host.h 의 libretro.h
KH_DEF="$CORE_DEF -DKH_USE_FLUIDSYNTH"
echo "INC 작업본 잔존 체크용(옛 트리명): $(echo "$KH_INC_ALL $KH_DEF" | grep -c 'kyuhachi/')"
CINC=""
for d in agent aviwriter builtin cpu debug dos fpu gamelink gui hardware ints libs misc output platform shell tool; do CINC="$CINC -I$ANA/src/$d"; done
timeout 1200 $CXX28 -std=c++17 -x c++ -c -fPIC -O3 -w -ferror-limit=0 -D_M_ARM64 $KH_DEF $KH_INC_ALL "$W/src/gensei_host.cpp" -o "$B/obj/gensei_host.cpp.o" -include "$B/cfg/gensei_build_id.h" > "$B/log/gensei_host.cpp.log" 2>&1; echo "gensei_host rc=$?"
timeout 1200 $CXX28 -std=c++17 -x c++ -c -fPIC -O3 -w -ferror-limit=0 -D_M_ARM64 $CORE_DEF $INC_BASE "$W/src/pc98_savestate.cpp" -o "$B/obj/pc98_savestate.cpp.o" > "$B/log/pc98_savestate.cpp.log" 2>&1; echo "pc98_savestate rc=$?"
timeout 1200 $CXX28 -std=c++17 -x c++ -c -fPIC -O3 -w -ferror-limit=0 -D_M_ARM64 $CORE_DEF $INC_BASE "$W/src/pc98_fm_state.cpp" -o "$B/obj/pc98_fm_state.cpp.o" > "$B/log/pc98_fm_state.cpp.log" 2>&1; echo "pc98_fm_state rc=$?"
timeout 1200 $CXX28 -std=c++17 -x c++ -c -fPIC -O3 -w -ferror-limit=0 -D_M_ARM64 $CORE_DEF $INC_BASE $CINC -I"$B/shim_compat" "$B/core_gen/bios_B.cpp" -o "$B/obj/bios_B.cpp.o" > "$B/log/bios_B.cpp.log" 2>&1; echo "bios_B rc=$?"
timeout 1200 $CXX28 -std=c++17 -x c++ -c -fPIC -O3 -w -ferror-limit=0 -D_M_ARM64 $KH_DEF $KH_INC_ALL "$B/core_gen/mixer_P.cpp" -o "$B/obj/mixer_P.cpp.o" > "$B/log/mixer_P.cpp.log" 2>&1; echo "mixer_P rc=$?"
timeout 1200 $CXX28 -std=c++17 -x c++ -c -fPIC -O3 -w -ferror-limit=0 -D_M_ARM64 $KH_DEF $KH_INC_ALL "$B/kh_midi_fluid_K034b.cpp" -o "$B/obj/kh_midi_fluid.cpp.o" > "$B/log/kh_midi_fluid.cpp.log" 2>&1; echo "kh_midi_fluid rc=$?"
python3 - "$W/src/kh_mpu401_hook.cpp" "$B/kh_mpu401_hook_c.cpp" <<'PYEOFH'
# K-014c: 작업본 src는 손대지 않고 build dir 사본에서 MIDI_Init 심만 제거.
# ana gui/midi.cpp 실물이 MIDI_Init·MIDI_Available를 제공한다. 후크는 MPU401_Init
# (포트→fluid 경로)·POD 자리·IRQ 자리를 그대로 유지한다. Windows 빌드는 원본 그대로.
import sys
src = open(sys.argv[1], encoding="utf-8").read()
old = "void MIDI_Init() {\n    MPU401_Init(); /* single MIDI path: the MPU-401 hook above */\n}\n"
new = "/* K-014c: MIDI_Init 제거 — ana gui/midi.cpp 실물이 제공. MPU401_Init 경로는 유지. */\n"
assert src.count(old) == 1, "hook MIDI_Init block not found x1"
open(sys.argv[2], "w", encoding="utf-8", newline="").write(
    "/* K-014c build-dir copy of src/kh_mpu401_hook.cpp (MIDI_Init removed). */\n" + src.replace(old, new))
print("hook copy ok")
PYEOFH
timeout 1200 $CXX28 -std=c++17 -x c++ -c -fPIC -O3 -w -ferror-limit=0 -D_M_ARM64 $KH_DEF $KH_INC_ALL "$B/kh_mpu401_hook_c.cpp" -o "$B/obj/kh_mpu401_hook.cpp.o" > "$B/log/kh_mpu401_hook.cpp.log" 2>&1; echo "kh_mpu401_hook rc=$?"
timeout 1200 $CXX28 -std=c++17 -x c++ -c -fPIC -O3 -w -ferror-limit=0 -D_M_ARM64 $CORE_DEF $INC_BASE "$W/core_added/vga_pc98_state.cpp" -o "$B/obj/vga_pc98_state.cpp.o" > "$B/log/vga_pc98_state.cpp.log" 2>&1; echo "vga_pc98_state rc=$?"
timeout 600 "$CXX21" -c -fPIC -O2 -w "$W/android/kh_flock.cpp" -o "$B/obj/kh_flock.cpp.o" > "$B/log/kh_flock.cpp.log" 2>&1; echo "kh_flock rc=$?"
timeout 600 "$CXX21" -c -fPIC -O2 -w "$B/and_main.cpp" -o "$B/obj/and_main.cpp.o" > "$B/log/and_main.cpp.log" 2>&1; echo "and_main rc=$?"
timeout 600 "$CXX21" -c -fPIC -O2 -w "$B/kh_seek64.cpp" -o "$B/obj/kh_seek64.cpp.o" > "$B/log/kh_seek64.cpp.log" 2>&1; echo "kh_seek64 rc=$?"
timeout 600 "$CXX21" -c -fPIC -O2 -w "$B/and_wraps.cpp" -o "$B/obj/and_wraps.cpp.o" > "$B/log/and_wraps.cpp.log" 2>&1; echo "and_wraps rc=$?"
ls "$B/obj/"*.o | wc -l
touch "$B/.kh_done"
fi

if [ "$STAGE" = t10 ] || [ "$STAGE" = all ]; then
INC_BASE=$(cat "$B/inc_base.txt"); CORE_DEF=$(cat "$B/core_def.txt")
export B INC_BASE CORE_DEF CC28 CXX28
export -f compile_extra_one
wc -l "$B/t10add.list"
xargs -P 8 -I{} bash -c 'compile_extra_one {}' < "$B/t10add.list" | sort -k2 > "$B/res_t10.txt" || true
echo "t10 pass $(grep -c '^0 ' "$B/res_t10.txt") / $(wc -l < "$B/res_t10.txt") skip $(grep -c '^SKIP' "$B/res_t10.txt")"
grep -v '^0 ' "$B/res_t10.txt" | grep -v '^SKIP' | head -20
touch "$B/.t10_done"
fi

if [ "$STAGE" = link ] || [ "$STAGE" = all ]; then
: > "$B/dropped.txt"
: > "$B/undef_cur.txt"
: > "$B/stub_syms.txt"
python3 - "$B" "$T19/stubs19.tsv" "$T19/stubs19.S" "$BIN" <<'PYEOF'
import sys, re, subprocess
b, seed_tsv, seed_s, binpath = sys.argv[1:5]
undef_path = b + "/undef_cur.txt"
seed_data = set()
with open(seed_tsv, errors="replace") as f:
    f.readline()
    for line in f:
        p = line.rstrip("\n").split("\t")
        if len(p) >= 2 and p[1] == "data":
            seed_data.add(p[0])
big = set()
txt = open(seed_s, errors="replace").read()
for m in re.finditer(r"([A-Za-z_][\w.]*):\n\t\.zero 65536", txt):
    big.add(m.group(1))
syms = sorted(set(l.strip() for l in open(undef_path) if l.strip()))
try:
    gls = set(l.strip() for l in open(b + "/gls.txt") if l.strip())
    syms = sorted(set(syms) | gls)
except Exception:
    pass
try:
    drop = set(l.strip() for l in open("/tmp/K034b_stubdrop.txt") if l.strip())
    syms = [s for s in syms if s not in drop]
except Exception:
    pass
syms = [s for s in syms if s != "__dso_handle"]
mangled = [s for s in syms if s.startswith("_Z")]
dem = {}
if mangled:
    try:
        p = subprocess.run([binpath + "/llvm-cxxfilt"] + mangled, capture_output=True, text=True, timeout=120)
        for m, d in zip(mangled, p.stdout.splitlines()):
            dem[m] = d.strip() or m
    except Exception as e:
        print("cxxfilt fail %s" % e)
for s in syms:
    dem.setdefault(s, s)
rows = []
for s in syms:
    d = dem[s]
    if s in seed_data:
        kind = "data"
    elif s.startswith("_ZTV") or s.startswith("_ZTI") or s.startswith("_ZTS") or s.startswith("_ZTT"):
        kind = "data"
    elif d.startswith("vtable for") or d.startswith("typeinfo"):
        kind = "data"
    else:
        kind = "func"
    rows.append((s, kind, d))
with open(b + "/stubs_gen.tsv", "w") as f:
    f.write("symbol\tkind\tdemangled\n")
    for s, k, d in sorted(rows):
        f.write(s + "\t" + k + "\t" + d + "\n")
funcs = [r for r in rows if r[1] == "func"]
datas = [r for r in rows if r[1] == "data"]
with open(b + "/stubs_gen.S", "w") as f:
    f.write("\t.arch armv8-a\n\t.text\n")
    for s, k, d in sorted(funcs):
        f.write("\t.globl %s\n\t.type %s,@function\n%s:\n\tmov x0, #0\n\tret\n" % (s, s, s))
    f.write("\t.bss\n\t.align 4\n")
    for s, k, d in sorted(datas):
        sz = 65536 if s in big else 4096
        f.write("\t.globl %s\n\t.type %s,@object\n\t.size %s, %d\n%s:\n\t.zero %d\n" % (s, s, s, sz, s, sz))
print("stubgen func=%d data=%d" % (len(funcs), len(datas)))
PYEOF
SDLLIB=$(cat $T11/sdl_link.txt)
if [ -s "$B/stubs_gen.S" ]; then
  "$CC28" -x assembler -c -fPIC "$B/stubs_gen.S" -o "$B/obj/stubs_gen.o" > "$B/log/stubs_gen.log" 2>&1
  echo "stubs asm rc=$? syms $("$NM" --defined-only --extern-only "$B/obj/stubs_gen.o" 2>/dev/null | wc -l)"
fi
# K-399: remove() is left out on purpose. user.ini and the settings are saved as "remove(old); rename(tmp, old)": with '\\' paths the remove does nothing here and rename replaces the file in one step,
# so a crash in between cannot lose the settings. Code that really has to delete a file must call plat::remove_file (unlink is wrapped).
WR=""; for f in fopen stat lstat access mkdir rmdir unlink rename opendir chdir readlink flock; do WR="$WR -Wl,--wrap=$f"; done
UNW=$NDK/toolchains/llvm/prebuilt/linux-x86_64/lib/clang/18/lib/linux/aarch64/libunwind.a
LIBCXX_STATIC=$NDK/toolchains/llvm/prebuilt/linux-x86_64/sysroot/usr/lib/aarch64-linux-android/libc++_static.a
LIBCXXABI_STATIC=$NDK/toolchains/llvm/prebuilt/linux-x86_64/sysroot/usr/lib/aarch64-linux-android/libc++abi.a
ls -l "$LIBCXX_STATIC" "$LIBCXXABI_STATIC"
ls -l "$UNW"
FLUID_LIB="$B/libfluidsynth_global.a"
echo "fluid lib: $FLUID_LIB ($(stat -c %s "$FLUID_LIB" 2>/dev/null))"
HAVE_STUBS=0
if [ -s "$B/obj/stubs_gen.o" ]; then HAVE_STUBS=1; fi
ITER=0
LINKRC=1
PREVSIG=""
while [ $ITER -lt 20 ]; do
ITER=$((ITER+1))
ls "$B/obj/"*.o | grep -v "stubs_gen.o" | grep -v -F -f "$B/dropped.txt" | sort > "$B/linkobjs_final.list" || true
echo "link iter $ITER objs $(wc -l < "$B/linkobjs_final.list") dropped $(wc -l < "$B/dropped.txt")"
STUBOBJ=""
if [ $HAVE_STUBS = 1 ]; then
  "$CC28" -x assembler -c -fPIC "$B/stubs_gen.S" -o "$B/obj/stubs_gen.o" > "$B/log/stubs_gen.log" 2>&1
  echo "stubs asm rc=$? syms $("$NM" --defined-only --extern-only "$B/obj/stubs_gen.o" 2>/dev/null | wc -l)"
  STUBOBJ="$B/obj/stubs_gen.o"
fi
"$CXX21" -shared -static-libstdc++ -o "$B/libmain.so" $(tr '\n' ' ' < "$B/linkobjs_final.list") "$FLUID_LIB" "$LIBCXX_STATIC" "$LIBCXXABI_STATIC" $STUBOBJ -llog -lm -ldl $SDLLIB "$UNW" -Wl,--exclude-libs,libunwind.a -Wl,--version-script="$B/kh_vs.map" -Wl,--no-undefined -Wl,--no-demangle -Wl,--error-limit,0 -Wl,-z,max-page-size=16384 $WR > "$B/link.out" 2> "$B/link.err"; LINKRC=$?
echo "link iter $ITER rc=$LINKRC"
if [ $LINKRC = 0 ]; then break; fi
grep -oE "duplicate symbol: [^ ]+" "$B/link.err" | sed 's/.*duplicate symbol: //' | sort -u > "$B/dup_cur.txt" || true
grep -oE "undefined symbol: [^ ]+" "$B/link.err" | sed 's/.*undefined symbol: //' | sort -u > "$B/undef_cur.txt" || true
echo "dup $(wc -l < "$B/dup_cur.txt") undef $(wc -l < "$B/undef_cur.txt")"
SIG="$(cat "$B/dup_cur.txt" "$B/undef_cur.txt" 2>/dev/null | sha256sum | cut -c1-16)"
if [ "$SIG" = "$PREVSIG" ] && [ $ITER -ge 2 ]; then echo "동일 에러 반복 -> 중단"; break; fi
PREVSIG="$SIG"
head -4 "$B/link.err" | cut -c1-220
if [ -s "$B/dup_cur.txt" ]; then
python3 - "$B/link.err" "$B/dup_cur.txt" "$B/dropped.txt" "$B/obj/stubs_gen.o" <<'PYEOF2'
import sys, re
errf, dupf, dropf, stubobj = sys.argv[1:5]
dups = [l.strip() for l in open(dupf) if l.strip()]
lines = open(errf, errors="replace").read().splitlines()
definers = {}
cur = None
for ln in lines:
    m = re.search(r"duplicate symbol: (\S+)", ln)
    if m:
        cur = m.group(1); definers.setdefault(cur, []); continue
    if cur is not None:
        m2 = re.search(r"(\S+\.o)(?::|\(|\s)", ln)
        if m2 and ".o" in ln:
            definers[cur].append(m2.group(1))
        else:
            m3 = re.search(r"defined at (\S+)", ln)
            if m3 and (".a:" in m3.group(1) or ".a(" in m3.group(1) or ".so" in m3.group(1)):
                definers[cur].append(m3.group(1))
            elif ln.startswith("ld.lld:"):
                cur = None
drop = set(l.strip() for l in open(dropf) if l.strip())
dropnew = []
stubdrop = []
for s in dups:
    ds = sorted(set(definers.get(s, [])))
    host = [o for o in ds if o.endswith("gensei_host.cpp.o")]
    if host:
        for o in ds:
            if o != host[0] and o != stubobj and o not in drop:
                dropnew.append(o)
    elif stubobj in ds and any(not o.endswith("stubs_gen.o") for o in ds):
        stubdrop.append(s)
    savs = [o for o in ds if o.endswith("pc98_savestate.cpp.o")]
    if savs:
        for o in ds:
            if o != savs[0] and o not in drop and o.endswith("misc__savestates.cpp.o"):
                dropnew.append(o)
    ttf = [o for o in ds if o.endswith("gui__sdl_ttf.c.o") or o.endswith("output__output_ttf.cpp.o")]
    if ttf:
        for o in ds:
            if o not in drop and (o.endswith("gui__sdl_ttf.c.o") or o.endswith("output__output_ttf.cpp.o")):
                dropnew.append(o)
    cdrom = [o for o in ds if o.endswith("cdrom_image.cpp.o")]
    if cdrom:
        for o in ds:
            if o != cdrom[0] and o not in drop and (o.endswith("decoders__opus.c.o") or o.endswith("decompress__zstd_decompress.c.o")):
                dropnew.append(o)
    save = [o for o in ds if o.endswith("misc__savestates.cpp.o")]
    if save:
        for o in ds:
            if o != save[0] and o not in drop and (o.endswith("minizip__zip.c.o") or o.endswith("minizip__unzip.c.o") or o.endswith("minizip__ioapi.c.o")):
                dropnew.append(o)
    if s == "SDL_main":   # K-353: 안드 진입점은 and_main 글루 - DOSBox sdlmain 본체는 버린다 (GFX_* 중복이 없을 때 남던 것)
        for o in ds:
            if o not in drop and o.endswith("gui__sdlmain.cpp.o"):
                dropnew.append(o)
with open(dropf, "a") as f:
    for o in sorted(set(dropnew)):
        f.write(o + "\n")
old_drop = set()
try:
    old_drop = set(l.strip() for l in open("/tmp/K034b_stubdrop.txt") if l.strip())
except Exception:
    pass
with open("/tmp/K034b_stubdrop.txt", "w") as f:
    for s in sorted(set(stubdrop) | old_drop):
        f.write(s + "\n")
print("dropnew=%d stubdrop=%d" % (len(set(dropnew)), len(set(stubdrop))))
for s in dups[:12]:
    print("DUP %s <- %s" % (s, ",".join(x.split("/")[-1] for x in definers.get(s, [])[:4])))
PYEOF2
fi
if [ -s /tmp/K034b_stubdrop.txt ]; then
  grep -v -F -f /tmp/K034b_stubdrop.txt "$B/undef_cur.txt" > "$B/undef_tmp.txt" || true
  mv "$B/undef_tmp.txt" "$B/undef_cur.txt"
fi
if [ ! -s "$B/undef_cur.txt" ] && [ ! -s "$B/dup_cur.txt" ]; then echo "link 에러 파싱 불가"; head -10 "$B/link.err" | cut -c1-220; break; fi
if [ -s "$B/undef_cur.txt" ] || [ -s /tmp/K034b_stubdrop.txt ]; then
python3 - "$B" "$T19/stubs19.tsv" "$T19/stubs19.S" "$BIN" <<'PYEOF3'
import sys, re, subprocess
b, seed_tsv, seed_s, binpath = sys.argv[1:5]
prev = b + "/stub_syms.txt"
old = set()
try:
    old = set(l.strip() for l in open(prev) if l.strip())
except Exception:
    pass
new = set(l.strip() for l in open(b + "/undef_cur.txt") if l.strip())
drop = set()
try:
    drop = set(l.strip() for l in open("/tmp/K034b_stubdrop.txt") if l.strip())
except Exception:
    pass
syms = sorted((old | new) - drop - set(["__dso_handle"]))
try:
    gls = set(l.strip() for l in open(b + "/gls.txt") if l.strip())
    syms = sorted((set(syms) | gls) - drop - set(["__dso_handle"]))
except Exception:
    pass
with open(prev, "w") as f:
    for s in syms:
        f.write(s + "\n")
with open(b + "/undef_cur.txt", "w") as f:
    for s in syms:
        f.write(s + "\n")
print("stubs cumulative=%d" % len(syms))
PYEOF3
python3 - "$B" "$T19/stubs19.tsv" "$T19/stubs19.S" "$BIN" <<'PYEOF4'
import sys, re, subprocess
b, seed_tsv, seed_s, binpath = sys.argv[1:5]
undef_path = b + "/undef_cur.txt"
seed_data = set()
with open(seed_tsv, errors="replace") as f:
    f.readline()
    for line in f:
        p = line.rstrip("\n").split("\t")
        if len(p) >= 2 and p[1] == "data":
            seed_data.add(p[0])
big = set()
txt = open(seed_s, errors="replace").read()
for m in re.finditer(r"([A-Za-z_][\w.]*):\n\t\.zero 65536", txt):
    big.add(m.group(1))
syms = sorted(set(l.strip() for l in open(undef_path) if l.strip()))
try:
    gls = set(l.strip() for l in open(b + "/gls.txt") if l.strip())
    syms = sorted(set(syms) | gls)
except Exception:
    pass
try:
    drop = set(l.strip() for l in open("/tmp/K034b_stubdrop.txt") if l.strip())
    syms = [s for s in syms if s not in drop]
except Exception:
    pass
syms = [s for s in syms if s != "__dso_handle"]
mangled = [s for s in syms if s.startswith("_Z")]
dem = {}
if mangled:
    try:
        p = subprocess.run([binpath + "/llvm-cxxfilt"] + mangled, capture_output=True, text=True, timeout=120)
        for m, d in zip(mangled, p.stdout.splitlines()):
            dem[m] = d.strip() or m
    except Exception as e:
        print("cxxfilt fail %s" % e)
for s in syms:
    dem.setdefault(s, s)
rows = []
for s in syms:
    d = dem[s]
    if s in seed_data:
        kind = "data"
    elif s.startswith("_ZTV") or s.startswith("_ZTI") or s.startswith("_ZTS") or s.startswith("_ZTT"):
        kind = "data"
    elif d.startswith("vtable for") or d.startswith("typeinfo"):
        kind = "data"
    else:
        kind = "func"
    rows.append((s, kind, d))
with open(b + "/stubs_gen.tsv", "w") as f:
    f.write("symbol\tkind\tdemangled\n")
    for s, k, d in sorted(rows):
        f.write(s + "\t" + k + "\t" + d + "\n")
funcs = [r for r in rows if r[1] == "func"]
datas = [r for r in rows if r[1] == "data"]
with open(b + "/stubs_gen.S", "w") as f:
    f.write("\t.arch armv8-a\n\t.text\n")
    for s, k, d in sorted(funcs):
        f.write("\t.globl %s\n\t.type %s,@function\n%s:\n\tmov x0, #0\n\tret\n" % (s, s, s))
    f.write("\t.bss\n\t.align 4\n")
    for s, k, d in sorted(datas):
        sz = 65536 if s in big else 4096
        f.write("\t.globl %s\n\t.type %s,@object\n\t.size %s, %d\n%s:\n\t.zero %d\n" % (s, s, s, sz, s, sz))
print("stubgen func=%d data=%d" % (len(funcs), len(datas)))
PYEOF4
HAVE_STUBS=1
fi
done
echo "link final rc=$LINKRC"
[ -s "$B/libmain.so" ] || { echo "no libmain"; head -8 "$B/link.err" | cut -c1-220; echo FAIL; exit 1; }
echo "fluid sym: $("$NM" -D --defined-only "$B/libmain.so" | grep -a -c "fluid_synth_")"
"$NM" -D --defined-only "$B/libmain.so" | grep -a "fluid_synth_new" | head -3
readelf -d "$B/libmain.so" | grep -a NEEDED | tr '\n' ' '; echo
echo "export gated: $("$NM" -D --defined-only "$B/libmain.so" | grep -a -E ' (gl[A-Z][A-Za-z0-9]*|iconv|iconv_open|iconv_close|fseeko64|ftello64|_Unwind_Resume)$' | wc -l) / SDL_main: $("$NM" -D --defined-only "$B/libmain.so" | grep -a -c SDL_main)"
fi

if [ "$STAGE" = kh88 ] || [ "$STAGE" = all ]; then
echo "-- K-360 kh88 (QUASI88 libretro arm64, snddrv/fmgen 제외, 소스 목록은 윈도 CMakeLists와 같게)"
KH88D="$W/third_party/quasi88"; KH88LC="$KH88D/src/LIBRETRO/libretro-common"
mkdir -p "$B/kh88obj" "$B/log"
cat > "$B/kh88_vs.map" <<'EOF'
{ global: retro_*; kh88_*; local: *; };
EOF
KH88_SRCS="$KH88D/src/quasi88.c $KH88D/src/emu.c $KH88D/src/memory.c $KH88D/src/status.c $KH88D/src/getconf.c $KH88D/src/pc88main.c $KH88D/src/pcg8100.c $KH88D/src/crtcdmac.c $KH88D/src/soundbd.c $KH88D/src/pio.c $KH88D/src/screen.c $KH88D/src/intr.c $KH88D/src/pc88sub.c $KH88D/src/fdc.c $KH88D/src/image.c $KH88D/src/monitor.c $KH88D/src/menu.c $KH88D/src/menu-screen.c $KH88D/src/q8tk.c $KH88D/src/q8tk-glib.c $KH88D/src/suspend.c $KH88D/src/keyboard.c $KH88D/src/romaji.c $KH88D/src/pause.c $KH88D/src/z80.c $KH88D/src/z80-debug.c $KH88D/src/snapshot.c $KH88D/src/screen-16bpp.c $KH88D/src/screen-snapshot.c $KH88D/src/utf16.c $KH88D/src/MINI/event.c $KH88D/src/MINI/wait.c $KH88D/src/LIBRETRO/graph.c $KH88D/src/LIBRETRO/main.c $KH88D/src/LIBRETRO/disks.c $KH88D/src/LIBRETRO/libretro.c $KH88D/src/LIBRETRO/file-op.c $KH88D/src/LIBRETRO/kh88_api.c $KH88D/src/LIBRETRO/kh88_snd_stub.c $KH88LC/compat/fopen_utf8.c $KH88LC/compat/compat_strcasestr.c $KH88LC/compat/compat_posix_string.c $KH88LC/compat/compat_strl.c $KH88LC/encodings/encoding_utf.c $KH88LC/file/file_path.c $KH88LC/file/file_path_io.c $KH88LC/file/retro_dirent.c $KH88LC/streams/file_stream.c $KH88LC/string/rstrtod.c $KH88LC/string/stdstring.c $KH88LC/time/rtime.c $KH88LC/vfs/vfs_implementation.c"
echo "kh88 srcs: $(echo $KH88_SRCS | wc -w) files (snddrv/fmgen should be 0: $(echo $KH88_SRCS | grep -c 'snddrv\\|fmgen'))"
kh88_one() {
  local f="$1"
  local o="$B/kh88obj/$(basename "$f" .c).o"
  timeout 600 $CC28 -x c -c -fPIC -O2 -w -ferror-limit=0 -D_GNU_SOURCE -D_M_ARM64 -DQUASI88_MINI -DCLIB_DECL= -DUSE_SOUND=1 -DKH88_BUILD_DLL -D__LIBRETRO__ -DROM_DIR=\"\" -DDISK_DIR=\"\" -DTAPE_DIR=\"\" -I"$KH88D/src" -I"$KH88D/src/LIBRETRO" -I"$KH88LC/include" -I"$KH88LC/include/compat" -I"$KH88LC/include/encodings" -I"$KH88LC/include/file" -I"$KH88LC/include/streams" -I"$KH88LC/include/string" -I"$KH88LC/include/vfs" "$f" -o "$o" > "$B/log/kh88_$(basename "$f" .c).log" 2>&1 || { echo "kh88 FAIL $f"; return 1; }
}
export -f kh88_one; export B CC28 KH88D KH88LC
for f in $KH88_SRCS; do echo "$f"; done | xargs -P 8 -I{} bash -c 'kh88_one {}' || { echo "거부: kh88 컴파일 실패"; exit 3; }
echo "kh88 objs $(ls "$B/kh88obj/"*.o | wc -l)"
"$CC28" -shared -o "$B/libkh88.so" "$B"/kh88obj/*.o -llog -lm -ldl -Wl,--version-script="$B/kh88_vs.map" -Wl,--no-undefined -Wl,-z,max-page-size=16384 > "$B/log/kh88_link.out" 2> "$B/log/kh88_link.err"; echo "kh88 link rc=$?"   # K-360: 링크는 API28 드라이버로 (21이면 stderr 심볼이 없다)
[ -s "$B/libkh88.so" ] || { echo "거부: libkh88 없음"; head -8 "$B/log/kh88_link.err"; exit 3; }
echo "kh88 exports: $("$NM" -D --defined-only "$B/libkh88.so" | grep -a -cE ' (retro_|kh88_)') / snddrv-fmgen-syms: $("$NM" -D --defined-only "$B/libkh88.so" | grep -ac 'snddrv\\|fmgen' || true)"
fi

if [ "$STAGE" = gradle ] || [ "$STAGE" = all ]; then
if [ -s "$R/kyuhachi-K034b.apk" ]; then echo "gradle skip(APK 있음)"; else
rm -rf "$B/build/andstage"; mkdir -p "$B/build/andstage"
cp -r "$ANDTPL/app" "$B/build/andstage/app"
cp "$ANDTPL/build.gradle" "$ANDTPL/settings.gradle" "$ANDTPL/gradle.properties" "$B/build/andstage/"
echo "sdk.dir=$KH_SDK" > "$B/build/andstage/local.properties"
cp -r "$ANDTPL/gradle" "$B/build/andstage/gradle"
cp "$ANDTPL/gradlew" "$ANDTPL/gradlew.bat" "$B/build/andstage/"
mkdir -p "$B/build/andstage/app/src/main/jniLibs/arm64-v8a"
cat > "$B/build/andstage/app/jni/CMakeLists.txt" <<'EOF'
cmake_minimum_required(VERSION 3.6)
project(GAME)
# K-014c: SDL 소스 빌드 없음. libmain.so·libSDL2.so는 jniLibs prebuilt로 패키징한다.
EOF
cp "$B/libmain.so" "$B/build/andstage/app/src/main/jniLibs/arm64-v8a/libmain.so"
if [ -s "$B/libkh88.so" ] && grep -q "KH_OTHER_MACHINES = true" "$W/src/settings/kh_machines.h"; then cp "$B/libkh88.so" "$B/build/andstage/app/src/main/jniLibs/arm64-v8a/libkh88.so"; echo "libkh88 staged $(stat -c %s "$B/libkh88.so")"; fi   # K-360
cp "$T7LIB/libSDL2.so" "$B/build/andstage/app/src/main/jniLibs/arm64-v8a/libSDL2.so"
python3 "$W/tools/scrub_paths.py" "$B/build/andstage/app/src/main/jniLibs/arm64-v8a/"lib*.so && python3 "$W/tools/scrub_paths.py" --check "$B/build/andstage/app/src/main/jniLibs/arm64-v8a/"lib*.so || { echo "거부: 라이브러리 안 경로 지우기 실패"; exit 3; }
ls -l "$B/build/andstage/app/src/main/jniLibs/arm64-v8a/"
mkdir -p "$B/build/andstage/app/src/main/res/drawable-nodpi"
cp "$ICONS/drawable-nodpi/ic_launcher_foreground.png" "$B/build/andstage/app/src/main/res/drawable-nodpi/"
for d in mdpi hdpi xhdpi xxhdpi xxxhdpi; do mkdir -p "$B/build/andstage/app/src/main/res/mipmap-$d"; cp "$ICONS/mipmap-$d/ic_launcher.png" "$ICONS/mipmap-$d/ic_launcher_round.png" "$B/build/andstage/app/src/main/res/mipmap-$d/"; done
# K-014f: 문구 3종은 작업본 res/strings에서 직접 (옛 andstage·restore_src 사본 금지). 동명 파일은 작업본 우선.
# java 2종: KhDual.java(dex 6종 생성: KhDual·Pres·$1·$2·Pres$1·Pres$2) + KhActivity(작업본/java, khDual_ 호출·뒤로가기·진동 유지, zz19 dex 대조됨).
cp "$W/java/KhDual.java" "$B/build/andstage/app/src/main/java/org/libsdl/app/KhDual.java"
cp "$W/java/KhActivity.java" "$B/build/andstage/app/src/main/java/org/libsdl/app/KhActivity.java"
cp "$W/java/KhDbBridge.java" "$B/build/andstage/app/src/main/java/org/libsdl/app/KhDbBridge.java"   # K-369
cp "$W/java/KhDbEditActivity.java" "$B/build/andstage/app/src/main/java/org/libsdl/app/KhDbEditActivity.java"   # K-371 public 액티비티
# K-033: Nori fallback -- VIEW 그대로 + MAIN이어도 getData() 있으면 같은 경로로 직행 (K-032 패치, staged 직접 적용).
python3 - "$B/build/andstage/app/src/main/java/org/libsdl/app/KhActivity.java" <<'PYEOFK2'
import sys
p = sys.argv[1]
s = open(p, encoding="utf-8").read()
old = '        if (!android.content.Intent.ACTION_VIEW.equals(it.getAction())) return;\n'
assert s.count(old) == 1, "khFeIntent anchor not unique: %d" % s.count(old)
new = ('        // K-033: Nori fallback -- VIEW 그대로 + MAIN이어도 getData() 있으면 같은 경로로 직행 (VIEW 처리와 동일)\n'
       '        String khAct_ = it.getAction();\n'
       '        boolean khIsView_ = android.content.Intent.ACTION_VIEW.equals(khAct_);\n'
       '        boolean khIsMainData_ = android.content.Intent.ACTION_MAIN.equals(khAct_) && it.getData() != null;\n'
       '        if (!khIsView_ && !khIsMainData_) return;\n')
open(p, "w", encoding="utf-8", newline="").write(s.replace(old, new))
print("khactivity K034b patched ok")
PYEOFK2
echo "java KhDual $(grep -c 'class KhDual' "$B/build/andstage/app/src/main/java/org/libsdl/app/KhDual.java") KhActivity-khDual $(grep -c 'khDual_' "$B/build/andstage/app/src/main/java/org/libsdl/app/KhActivity.java") K034b-mainData $(grep -c 'khIsMainData_' "$B/build/andstage/app/src/main/java/org/libsdl/app/KhActivity.java")"
# strings 3종: 작업본 res/strings -> staged (옛 사본 금지, 덮어쓰기).
cp "$W/res/strings/strings_ko.txt" "$W/res/strings/strings_en.txt" "$W/res/strings/strings_ja.txt" "$B/build/andstage/app/src/main/assets/kha/"
if grep -q "KH_OTHER_MACHINES = true" "$W/src/settings/kh_machines.h"; then mkdir -p "$B/build/andstage/app/src/main/assets/kha/pc88"; cp "$W/res/pc88/"*.ROM "$W/res/pc88/known.ini" "$B/build/andstage/app/src/main/assets/kha/pc88/"; echo "pc88 roms staged $(ls "$B/build/andstage/app/src/main/assets/kha/pc88" | wc -l) files"; else echo "pc88: not released, no files packed (K-421)"; fi   # K-360/K-366
mkdir -p "$B/build/andstage/app/src/main/assets/kha/tools"; cp "$W/res/tools/db_editor.html" "$B/build/andstage/app/src/main/assets/kha/tools/db_editor.html"; echo "db_editor staged $(stat -c %s "$B/build/andstage/app/src/main/assets/kha/tools/db_editor.html")"   # K-352
echo "strings from WB res $(sha256sum "$W/res/strings/strings_ko.txt" | cut -c1-16) staged $(sha256sum "$B/build/andstage/app/src/main/assets/kha/strings_ko.txt" | cut -c1-16)"
# K-033: gamedb_nk.tsv staging (WB template d3e348d0 overwrite, base andstage old copy replace)
cp "$W/android/template/app/src/main/assets/kha/gamedb_nk.tsv" "$B/build/andstage/app/src/main/assets/kha/gamedb_nk.tsv"
echo "gamedb_nk staged $(md5sum "$B/build/andstage/app/src/main/assets/kha/gamedb_nk.tsv" | cut -c1-8) WB-template $(md5sum "$W/android/template/app/src/main/assets/kha/gamedb_nk.tsv" | cut -c1-8)"

# 동명 파일 작업본 우선: dsn 17 + fonts 3 + shaders 2 덮어쓰기 + 작업본에만 있는 것 추가.
cp "$W/res/disk-noises/"* "$B/build/andstage/app/src/main/assets/kha/dsn/"
cp "$W/res/fonts/kyuhachi_font.bmp" "$W/res/fonts/kyuhachi_font.fnt" "$W/res/fonts/kyuhachi_font_sbcs.fnt" "$W/res/fonts/kr_mg15.bmp" "$W/res/fonts/kr_tangba_bold.bmp" "$B/build/andstage/app/src/main/assets/kha/fonts/"
mkdir -p "$B/build/andstage/app/src/main/assets/kha/fonts/menu"
cp "$W/res/fonts/menu/"* "$B/build/andstage/app/src/main/assets/kha/fonts/menu/"
cp "$W/res/shaders/"* "$B/build/andstage/app/src/main/assets/kha/shaders/"
echo "same-name replace done dsn=$(ls "$B/build/andstage/app/src/main/assets/kha/dsn" | wc -l) fonts=$(ls "$B/build/andstage/app/src/main/assets/kha/fonts" | wc -l) menu=$(ls "$B/build/andstage/app/src/main/assets/kha/fonts/menu" | wc -l)"
# 꼭 있어야 하는 메뉴 글꼴 3종은 템플릿에 있음. 아래 6종은 저장소에 없는 선택 자료(KH_EXTRA_ASSETS 폴더에서, 없으면 빼고 굽음).
for f in fonts/menu/galmuri11.bmp fonts/menu/galmuri11bold.bmp fonts/menu/galmurimono11.bmp; do [ -s "$B/build/andstage/app/src/main/assets/kha/$f" ] || { echo "거부: 메뉴 글꼴 없음 $f"; exit 3; }; done
for f in fonts/jp_default.bmp fonts/jp_maruminya.bmp fonts/kr_maruminya.bmp gamedb_nk_boot.tsv gamedb_nk_stem.tsv library_meta.tsv; do
  if [ -n "$KH_EXTRA_ASSETS" ]; then cp "$KH_EXTRA_ASSETS/$f" "$B/build/andstage/app/src/main/assets/kha/$f" || { echo "거부: 추가 자료 없음 $f"; exit 3; }; echo "extra $f"; else echo "extra 없이 굽음 $f"; fi
done
echo "assets staged-kha $(find "$B/build/andstage/app/src/main/assets/kha" -type f | wc -l)"
# res 아이콘 13종 (A 계열): t13_app 원본에서 직접 (restore_src 경유 금지). drawable-nodpi 1 + anydpi 2 + dpi 10.
cp "$ICONS/drawable-nodpi/ic_launcher_a_foreground.png" "$B/build/andstage/app/src/main/res/drawable-nodpi/"
mkdir -p "$B/build/andstage/app/src/main/res/mipmap-anydpi-v26"
cp "$ICONS/mipmap-anydpi-v26/ic_launcher_a.xml" "$ICONS/mipmap-anydpi-v26/ic_launcher_a_round.xml" "$B/build/andstage/app/src/main/res/mipmap-anydpi-v26/"
for d in mdpi hdpi xhdpi xxhdpi xxxhdpi; do mkdir -p "$B/build/andstage/app/src/main/res/mipmap-$d"; cp "$ICONS/mipmap-$d/ic_launcher_a.png" "$ICONS/mipmap-$d/ic_launcher_a_round.png" "$B/build/andstage/app/src/main/res/mipmap-$d/"; done
echo "res A icons $(find "$B/build/andstage/app/src/main/res" -name 'ic_launcher_a*' | wc -l)"
# K-014f: A 적응형 아이콘이 참조하는 @color/ic_launcher_a_bg (t13_app res/values/ic_colors.xml)도 함께 넣는다.
cp "$ICONS/values/ic_colors.xml" "$B/build/andstage/app/src/main/res/values/ic_colors.xml"
echo "res colors $(ls "$B/build/andstage/app/src/main/res/values/")"
# manifest alias 2종 (IconA·IconB): staged manifest에 없으면 t13_app 블록 삽입 (0.7.8 본문 유지, alias만 추가).
python3 - "$B/build/andstage/app/src/main/AndroidManifest.xml" <<'PYEOFM'
import sys
p = sys.argv[1]
s = open(p, encoding="utf-8").read()
if "activity-alias" in s:
    print("manifest alias already present")
else:
    alias = '''        <!-- K-033: v076c #3852 아이콘 B(기본)/A — zz19(t13_app) 블록 복원 -->
        <activity-alias android:name=".IconB" android:targetActivity="KhActivity" android:enabled="true" android:exported="true"
            android:icon="@mipmap/ic_launcher" android:roundIcon="@mipmap/ic_launcher_round" android:label="@string/app_name">
            <intent-filter>
                <action android:name="android.intent.action.MAIN" />
                <category android:name="android.intent.category.LAUNCHER" />
            </intent-filter>
        </activity-alias>
        <activity-alias android:name=".IconA" android:targetActivity="KhActivity" android:enabled="false" android:exported="true"
            android:icon="@mipmap/ic_launcher_a" android:roundIcon="@mipmap/ic_launcher_a_round" android:label="@string/app_name">
            <intent-filter>
                <action android:name="android.intent.action.MAIN" />
                <category android:name="android.intent.category.LAUNCHER" />
            </intent-filter>
        </activity-alias>
'''
    s = s.replace("    </application>", alias + "    </application>")
    open(p, "w", encoding="utf-8", newline="").write(s)
    print("manifest alias inserted 2")
PYEOFM
# K-033: Nori fallback (VIEW 타입 미지정 매칭) -- staged manifest에 mimeType */* 추가 (K-032와 동일).
python3 - "$B/build/andstage/app/src/main/AndroidManifest.xml" <<'PYEOFK'
import sys
p = sys.argv[1]
s = open(p, encoding="utf-8").read()
if 'K-033: Nori fallback' in s:
    print("staged manifest K350 mime already in template (skip)")
    sys.exit(0)
old = '                <data android:scheme="file" />\n                <data android:scheme="content" />\n'
assert s.count(old) == 1, "staged manifest anchor not unique: %d" % s.count(old)
new = ('                <data android:scheme="file" />\n'
       '                <data android:scheme="content" />\n'
       '                <!-- K-033: Nori fallback (VIEW 타입 미지정 매칭) -->\n'
       '                <data android:mimeType="*/*" />\n')
s = s.replace(old, new)
open(p, "w", encoding="utf-8", newline="").write(s)
print("staged manifest K034b mime added")
PYEOFK
grep -n "mimeType" "$B/build/andstage/app/src/main/AndroidManifest.xml"
cp "$W/CMakeLists.txt" "$B/CMakeLists.txt"
sed -i 's/set(KH_VERSION_CODE 56)/set(KH_VERSION_CODE 128)/' "$B/CMakeLists.txt"
grep -a "KH_VERSION_CODE\|KH_VER_BASE" "$B/CMakeLists.txt"
rm -rf "$HOME/K034b_out"; mkdir -p "$HOME/K034b_out"
env -C "$B/build/andstage" bash ./gradlew assembleDebug $KH_GRADLE_ARGS -Pkh.outdir="$HOME/K034b_out" > "$B/gradle.log" 2>&1; echo "gradle rc=$?"
OUT="$HOME/K034b_out/app/outputs/apk/debug/app-debug.apk"; [ -s "$OUT" ] || { echo "no APK"; tail -8 "$B/gradle.log" | cut -c1-220; echo FAIL; exit 1; }
cp "$OUT" "$R/kyuhachi-K034b.apk"; echo "APK sha16 $(sha256sum "$R/kyuhachi-K034b.apk" | cut -c1-16) size $(stat -c %s "$R/kyuhachi-K034b.apk")"
AAPT=$(ls "$KH_SDK"/build-tools/*/aapt2 | tail -1); "$AAPT" dump badging "$R/kyuhachi-K034b.apk" | grep -a -E '^package|application-label:'
unzip -l "$R/kyuhachi-K034b.apk" | grep -a -E 'libmain|libSDL' | awk '{print $4}' | tr '\n' ' '; echo
rm -rf "$B/chk"; mkdir -p "$B/chk"; unzip -q -o "$R/kyuhachi-K034b.apk" "lib/arm64-v8a/*" -d "$B/chk" 2>/dev/null
"$NM" -D --defined-only "$B/chk/lib/arm64-v8a/libmain.so" | grep -a -c "fluid_synth_"
"$NM" -D --defined-only "$B/chk/lib/arm64-v8a/libmain.so" | grep -a "fluid_synth_new" | head -3
fi
fi

if [ "$STAGE" = win ] || [ "$STAGE" = all ]; then
echo "win skip(K-034b: 윈도 재빌드 없음 — K034/K034_off 기존 exe로 헤드리스 회귀만)"
fi

if [ "$STAGE" = checks ] || [ "$STAGE" = all ]; then
{
echo "== K034 checks $(date -Is)"
echo "-- link .o 수"
wc -l "$B/linkobjs_final.list"
echo "-- 가장 오래된 mtime 5"
find "$B/obj" -name '*.o' -printf '%T+ %p\n' | sort | head -5
echo "-- 옛 and 경로 (expect 0)"
grep -c "build/and/" "$B/linkobjs_final.list" || true
echo "-- MPU401_Init 호출 .o"
for f in "$B"/obj/*.o; do if "$NM" "$f" 2>/dev/null | grep -qa " U .*MPU401_Init"; then echo "$f"; fi; done | head -5
echo "-- kh_fluid_render_add 호출 믹서 .o"
"$NM" "$B/obj/mixer_P.cpp.o" 2>/dev/null | grep -a "kh_fluid_render_add"
echo "-- t10 추가 .o 수"
grep -c -E "gui_tk|pc98_lio|disney|mt32__Display|SDLnet" "$B/linkobjs_final.list" || true
echo "-- prebuild: pwsh에서 별도 실행"
} | tee "$R/CHECKS.txt"
fi
echo "== K034b $STAGE done $(date -Is)"
echo DONE
