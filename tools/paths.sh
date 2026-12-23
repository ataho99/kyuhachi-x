# Where the build finds things that are not in this repository (see docs/BUILD.md).
# Set these in the environment, or put them in tools/paths.local.sh (not tracked by git).
_khp="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
[ -f "$_khp/paths.local.sh" ] && . "$_khp/paths.local.sh"
KH_DEPS="${KH_DEPS:-$_khp/../../third_party}"
export KH_DBX="${KH_DBX:-$KH_DEPS/dosbox-x}"                    # DOSBox-X b6abbd5 + our patch
export KH_SDL2="${KH_SDL2:-$KH_DEPS/SDL2-2.32.10}"              # SDL2 source (headers)
export KH_SDL2_LIBDIR="${KH_SDL2_LIBDIR:-$KH_DEPS/SDL2-android-arm64}"   # folder with libSDL2.so for arm64-v8a
export KH_PNG="${KH_PNG:-$KH_DEPS/libpng-1.6.43}"
export KH_ZLIB="${KH_ZLIB:-$KH_DEPS/zlib-1.3.1}"
export KH_SDK="${KH_SDK:-${ANDROID_HOME:-$HOME/Android/Sdk}}"
export KH_NDK="${KH_NDK:-$KH_SDK/ndk/27.2.12479018}"
export KH_GRADLE_ARGS="${KH_GRADLE_ARGS:-}"                     # e.g. --offline
export KH_OUT="${KH_OUT:-$_khp/../build/out_and}"               # APK and logs
export KH_EXTRA_ASSETS="${KH_EXTRA_ASSETS:-}"                   # optional files that are not in this repository (docs/BUILD.md)
export KH_COMPARE="${KH_COMPARE:-}"                             # optional extra check script, called with the APK path
for _k in KH_DBX KH_SDL2 KH_SDL2_LIBDIR KH_PNG KH_ZLIB; do [ -d "${!_k}" ] && export "$_k=$(cd "${!_k}" && pwd)"; done
unset _khp _k
