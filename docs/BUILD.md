# Building Kyuhachi X

> This page lists everything a build reads and where it comes from.
> The Android build has been tested from a fresh checkout; the Windows build has not.

No BIOS, ROM, font dump, disk image or game is needed to build, and none is included.

## 1. What to download

| What | Exact version | Where | Used by |
|---|---|---|---|
| DOSBox-X | commit `b6abbd5980a885f5f310a4088c59a8688d1b116c` | https://github.com/joncampbell123/dosbox-x | both |
| SDL2 (Android) | 2.32.10, `SDL2-2.32.10.tar.gz`, sha256 `5f5993c530f084535c65a6879e9b26ad441169b3e25d789d83287040a9ca5165` | https://github.com/libsdl-org/SDL/releases | Android |
| SDL2, zlib, libpng (Windows) | the copies inside DOSBox-X `vs/` | same DOSBox-X commit | Windows |
| libpng (Android) | 1.6.43 | https://www.libpng.org/pub/png/libpng.html | Android |
| zlib (Android) | 1.3.1 | https://zlib.net/ | Android |
| FluidSynth | 2.6.3 development tree, commit `7bca18c4d2a50d4a9fbde54e906e0ff3219455c0` | https://github.com/FluidSynth/fluidsynth | both |
| munt (libmt32emu) | 2.8.6, commit `f5b968c4faf180c7e687346a4e0ad426eee5f2af` | https://github.com/munt/munt | both |
| gcem | already in `third_party/gcem` | - | both |
| Android NDK | 27.2.12479018 | Android SDK manager | Android |
| Android SDK platform | 35 | Android SDK manager | Android |
| Gradle / Android Gradle plugin | 8.5 / 8.1.1 | fetched by the Gradle wrapper | Android |
| JDK | 21 (the one we use) | any OpenJDK build | Android |
| Visual Studio 2022 Build Tools | MSVC 14.44.35207, Windows SDK 10.0.26100.0, with its CMake and Ninja | Microsoft | Windows |

FluidSynth and munt go next to the repository folder: `../third_party/fluidsynth`, `../third_party/munt`.

## 2. Prepare the DOSBox-X source

Our changes to DOSBox-X are in two layers.

1. `third_party/patches/dosbox-x_b6abbd5_kyuhachi.patch` - 25 changed files and 2 new files, applied to the DOSBox-X tree itself:

   ```
   git clone -c core.autocrlf=false https://github.com/joncampbell123/dosbox-x.git
   cd dosbox-x
   git checkout b6abbd5980a885f5f310a4088c59a8688d1b116c
   git apply --whitespace=nowarn <this repo>/third_party/patches/dosbox-x_b6abbd5_kyuhachi.patch
   ```

2. `core_patches/*.patch` - applied by `tools/apply_core_patches.sh` to a temporary copy during the build. Do not apply these by hand.

`tools/apply_core_patches.sh` first compares 12 source files with `DOSBOX_X.lock`. Those checksums were taken from a tree with **CRLF** line endings: with the files as they come from git, 11 of the 12 do not match even though the text is identical. Convert those 11 to CRLF (`unix2dos`) after applying the patch. Set `KH_DBX` to your DOSBox-X tree (see section 3).

## 3. Android

`tools/build_and.sh <TAG>` (Linux or WSL) builds the native library and the APK. The link step fills unresolved functions with empty stubs, so the script stops if one of our own functions (`kh…`, `gh…`, `k###…`) ends up among them; the list is `build/<TAG>_and/stub_syms.txt`.

Public/release builds leave `KH_BUILD_TAG` empty (internal test builds may set it, e.g. `K367`, to show the build name next to the version). The same variable works for the Windows build (`cmake/build.sh`).

Tell it where the downloads are. By default it looks in `../third_party` next to the repository:

| Setting | Default | What |
|---|---|---|
| `KH_DBX` | `../third_party/dosbox-x` | DOSBox-X tree from section 2 |
| `KH_SDL2` | `../third_party/SDL2-2.32.10` | SDL2 source |
| `KH_SDL2_LIBDIR` | `../third_party/SDL2-android-arm64` | folder with your `libSDL2.so` for arm64-v8a, built from that source |
| `KH_PNG` | `../third_party/libpng-1.6.43` | libpng source, with its `pnglibconf.h` |
| `KH_ZLIB` | `../third_party/zlib-1.3.1` | zlib source |
| `KH_SDK`, `KH_NDK` | `$ANDROID_HOME`, `$KH_SDK/ndk/27.2.12479018` | Android SDK and NDK |
| `KH_OUT` | `build/out_and` | where the APK and logs go |

Set them in the environment or in `tools/paths.local.sh` (not tracked by git); `tools/paths.sh` has the full list. FluidSynth and munt are always read from `../third_party`.

Our own build material is in `tools/android`:

| Path | What it is | Origin |
|---|---|---|
| `pipeline.sh` | the build steps; `build_and.sh` makes an adjusted copy and runs it | ours |
| `mixfinal_patch.py`, `apply_0014.py`, `make_fluidcopy.py` | helper scripts | ours |
| `data/t3`, `data/t6/shim6` | POSIX, CD-ROM and `ftime()` declarations for Android | ours |
| `data/t6/cfg6/config.h` | DOSBox-X configuration | DOSBox-X `vs/config.h` with 5 switches changed and an arm64 block added |
| `data/t9`, `data/t11`, `data/t137` | source lists and the SDL2 link line | generated |
| `data/t19` | empty stand-ins for parts left out of the Android build | generated |
| `icons` | launcher icons and colours | ours |

`KH_EXTRA_ASSETS` may point to a folder with six files that the official APK contains but this repository does not: `fonts/jp_default.bmp`, `fonts/jp_maruminya.bmp`, `fonts/kr_maruminya.bmp` (optional game fonts), `gamedb_nk_boot.tsv`, `gamedb_nk_stem.tsv` and `library_meta.tsv` (extra title lists). Without them the build finishes and the app uses its other fonts and lists.

The APK is signed with your own debug key, so it cannot be installed over the official release. Uninstalling the official app deletes its data; back up your saves first.

## 4. Windows

`tools/build_win_nogate_K314.sh <TAG>` (run from WSL, calls MSVC, CMake and Ninja).

The Windows build does not compile the whole emulator core. It links 174 object files and 3 libraries listed with checksums in `third_party/prebuilt.lock`:

| Group | Count | How it was made |
|---|---|---|
| DOSBox-X objects | 148 | DOSBox-X Visual Studio project, `Release SDL2`, x64 |
| Core objects with our changes | 15 | files changed by the patch in section 2, plus `core_added/win/kh_pic_stub.c`. `board86.c` is compiled without its `#define KH_ZZDIAG 1` line |
| State and menu objects | 11 | `core_added/` (including `core_added/win/fmtimer_C.c`), `legacy/save_src/`, `legacy/ydbx/`, and DOSBox-X `src/gui/menu.cpp` |
| SDL2, zlib, libpng | 3 libraries | same Visual Studio project |

Their paths are fixed in `cmake/prebuilt_objs.cmake` and `CMakeLists.txt`, and must be changed to match your machine. Objects you compile yourself will not have the same checksums as ours.

## 5. Still missing here

- fixed local paths in the CMake files (Windows)
- a Windows build from a fresh checkout

Both build scripts finish by running `tools/scrub_paths.py`, which blanks your own folder names (compilers store them in assertion messages) without changing the size or the code.

Version: `KH_VER_BASE` and `KH_VERSION_CODE` in `CMakeLists.txt` (the build writes `kh_version.h` from them).
