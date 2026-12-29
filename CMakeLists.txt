# Kyuhachi — S1/S2: 저장소에서 바로 빌드 (MSVC · 미리 빌드 obj). 옛 스크립트(legacy/work_*/dbx_host_*.sh)는 병행 보존.
# 사용: cmake/build.sh <빌드명> <빌드번호>   (예: cmake/build.sh t54a 62)  — 출력 = build\<빌드명>\
cmake_minimum_required(VERSION 3.20)
if(NOT KH_BUILD)
  message(FATAL_ERROR "KH_BUILD (빌드명, 예 t54a) 와 KH_VER_BUILD (번호) 를 -D 로 주세요")
endif()
project(kyuhachi LANGUAGES CXX)
set(CMAKE_CXX_FLAGS "")            # 옛 빌드와 같은 옵션만 쓴다(CMake 기본 /GR /D_WINDOWS 등 제외)
set(CMAKE_CXX_FLAGS_RELEASE "")
set(CMAKE_CXX_FLAGS_DEBUG "")
set(CMAKE_CXX_FLAGS_RELWITHDEBINFO "")
set(CMAKE_CXX_FLAGS_MINSIZEREL "")
set(CMAKE_MSVC_RUNTIME_LIBRARY "")
include(${CMAKE_SOURCE_DIR}/cmake/prebuilt_objs.cmake)   # KH_PRE_A/MENU/S9/PAGING/D/LIBS (third_party/prebuilt.lock 과 같은 목록)

set(KH_MSVC   "C:/Program Files (x86)/Microsoft Visual Studio/2022/BuildTools/VC/Tools/MSVC/14.44.35207" CACHE PATH "")
set(KH_SDK    "C:/Program Files (x86)/Windows Kits/10" CACHE PATH "")
set(KH_SDKV   "10.0.26100.0" CACHE STRING "")
set(KH_LINK   "${KH_MSVC}/bin/Hostx64/x64/link.exe")
set(KH_ML64   "${KH_MSVC}/bin/Hostx64/x64/ml64.exe")
set(KH_RC     "${KH_SDK}/bin/${KH_SDKV}/x64/rc.exe")
set(GEN "${CMAKE_BINARY_DIR}/gen")
set(SRC "${CMAKE_SOURCE_DIR}/src")
set(ANA "Y:/dbx_ws/ana/src/vs")
set(R4  "Y:/dbx_ws/r004b/src/src")

# K-004: Android versionCode 단일 원천 (gradle이 읽음)
set(KH_VERSION_CODE 175)
# K-367: 굽기 판 이름 (예: -DKH_BUILD_TAG=K367). 비우면 버전 표시가 지금과 똑같다. 공개 빌드는 비운다.
set(KH_BUILD_TAG "" CACHE STRING "build tag shown next to version (empty = none)")
if(KH_BUILD_TAG)
  set(KH_BUILD_TAG_STR " ${KH_BUILD_TAG}")
else()
  set(KH_BUILD_TAG_STR "")
endif()
# ---- 빌드 이름에서 만드는 헤더 (옛 빌드: kh_version.h · gensei_build_id.h)
math(EXPR KH_VER_BUILD_N "${KH_VER_BUILD}")
file(WRITE ${GEN}/kh_version.h.tmp "/* kh_version.h -- single source of the version (ASCII only: also read by rc.exe).
 * Used by: window title, about screen, boot screen, top-right label, exe VERSIONINFO, README, zip name.
 * Not changeable from strings.txt. Display = KH_VER_DISP (no tag); internal KH_VERSION keeps + \"-\" + build. E1R */
#ifndef KH_VERSION_H
#define KH_VERSION_H
#define KH_VER_MAJOR 0
#define KH_VER_MINOR 8
#define KH_VER_PATCH 3
#define KH_VER_BUILD ${KH_VER_BUILD_N}
#define KH_BUILD \"${KH_BUILD}\"
#define KH_VER_BASE \"0.8.3\"   /* E1R: display base, no tag */
#define KH_VERSION \"0.8.3\"   /* release: no build tag */
#define KH_BUILD_TAG_STR \"${KH_BUILD_TAG_STR}\"   /* K-367: 굽기 판 이름 접미("" 또는 " K367" 꼴) */
#endif
")
file(WRITE ${GEN}/gensei_build_id.h.tmp "#define GENSEI_BUILD_ID \"r024${KH_BUILD}\"\n")
configure_file(${GEN}/kh_version.h.tmp ${GEN}/kh_version.h COPYONLY)
configure_file(${GEN}/gensei_build_id.h.tmp ${GEN}/gensei_build_id.h COPYONLY)

# ---- 컴파일 옵션 (cl_host.rsp · cl9.rsp 와 같은 것. MSVC 표준 include 는 환경변수 INCLUDE 로 받는다)
set(KH_CL /nologo /W3 /EHsc /MT /O2 /Zi /FS /Zc:wchar_t /Zc:forScope /Zc:inline /fp:precise /GS /Gd /FC /utf-8
          /DWIN32 /D__WIN32__ /D_CRT_SECURE_NO_WARNINGS /D_FILE_OFFSET_BITS=64 /DC_SDL2=1 /D_MBCS)
set(KH_INC_BASE
  ${GEN} ${SRC}
  ${ANA}/pcap ${ANA} ${ANA}/.. ${ANA}/../include ${ANA}/../src ${ANA}/../src/aviwriter
  ${ANA}/../src/hardware/snd_pc98/cbus ${ANA}/../src/hardware/snd_pc98/common ${ANA}/../src/hardware/snd_pc98/generic
  ${ANA}/../src/hardware/snd_pc98/sound ${ANA}/../src/hardware/snd_pc98/x11 ${ANA}/../src/hardware/snd_pc98/sound/getsnd
  ${ANA}/../src/libs/mt32 ${ANA}/libpdcurses ${ANA}/zlib ${ANA}/libpng ${ANA}/freetype/include ${ANA}/sdl2/include ${ANA}/sdlnet)
set(KH_INC_CORE ${R4}/agent ${R4}/aviwriter ${R4}/builtin ${R4}/cpu ${R4}/debug ${R4}/dos ${R4}/fpu ${R4}/gamelink ${R4}/gui
  ${R4}/hardware ${R4}/ints ${R4}/libs ${R4}/misc ${R4}/output ${R4}/platform ${R4}/shell ${R4}/tool)
set(KH_FI /FI${GEN}/gensei_build_id.h)

# S2: bios·mixer 는 DOSBox-X 원본 + core_patches 로 build\<이름>\core_gen\ 에 만들어진 것을 쓴다(없으면 S1 방식: src/ 의 사본)
set(KH_CORE_GEN "${CMAKE_BINARY_DIR}/core_gen")
if(EXISTS "${CMAKE_SOURCE_DIR}/DOSBOX_X.lock")
  foreach(f bios_B.cpp mixer_P.cpp)
    if(NOT EXISTS "${KH_CORE_GEN}/${f}")
      message(FATAL_ERROR "core_gen/${f} 없음 — cmake/build.sh 로 빌드하세요(tools/apply_core_patches.sh 먼저 실행)")
    endif()
  endforeach()
  set(KH_BIOS_SRC "${KH_CORE_GEN}/bios_B.cpp")
  set(KH_MIXER_SRC "${KH_CORE_GEN}/mixer_P.cpp")
else()
  set(KH_BIOS_SRC "${SRC}/bios_B.cpp")
  set(KH_MIXER_SRC "${SRC}/mixer_P.cpp")
endif()

function(kh_obj name file)   # 한 소스 = 한 OBJECT 타깃(링크 순서를 이름으로 고정)
  add_library(${name} OBJECT ${file})
  target_compile_options(${name} PRIVATE ${KH_CL} ${ARGN})
endfunction()
kh_obj(kh_host      ${SRC}/gensei_host.cpp     /bigobj /DGH_DOSKERNEL ${KH_FI})
kh_obj(kh_bios      ${KH_BIOS_SRC})
kh_obj(kh_savestate ${SRC}/pc98_savestate.cpp  ${KH_FI})
kh_obj(kh_fmstate   ${SRC}/pc98_fm_state.cpp)
kh_obj(kh_mixer     ${KH_MIXER_SRC})
kh_obj(kh_dosprg    ${KH_CORE_GEN}/dos/dos_programs.cpp)   # K-398: 0023 without the IBM PC only DOS programs (prebuilt dos_programs.obj replaces)
kh_obj(kh_dlocal    ${KH_CORE_GEN}/drive_local_K062d.cpp)   # K-062d: 0020 host-dir bypass (prebuilt drive_local.obj replaces)
kh_obj(kh_p86io     ${CMAKE_SOURCE_DIR}/core_mirror/hardware/snd_pc98/cbus/pcm86io_K117.cpp)   # K-117: pcm86io HOST P86 확장 계측 (prebuilt pcm86io.obj replaces, 재생 동작 불변·KH_P86LOG=1 일 때만 로그)
kh_obj(kh_ide       ${CMAKE_SOURCE_DIR}/core_mirror/hardware/ide_K118.cpp)   # K-118: ide HOST IDE 계측 (prebuilt ide.obj replaces, 동작 불변·KH_P86LOG=1 일 때만 로그)
kh_obj(kh_bd        ${CMAKE_SOURCE_DIR}/core_mirror/ints/bios_disk_K118.cpp)   # K-118: bios_disk HOST BD 계측 (prebuilt bios_disk.obj replaces, 동작 불변·KH_P86LOG=1 일 때만 로그)
kh_obj(kh_pic       ${CMAKE_SOURCE_DIR}/core_mirror/hardware/pic_K119.cpp)   # K-119: pic HOST IRQ (s9_pic.obj replaces)
kh_obj(kh_fm        ${CMAKE_SOURCE_DIR}/core_mirror/hardware/pc98_fm_K127.cpp)   # K-127: INT D9h HLE switches/trace (pc98_fm.obj replaces)
kh_obj(kh_cpu       ${CMAKE_SOURCE_DIR}/core_mirror/cpu_K128.cpp)   # K-128: INT D9h/21h hook (cpu.obj replaces)
kh_obj(kh_io        ${CMAKE_SOURCE_DIR}/core_mirror/hardware/io_K119.cpp)   # K-119: io HOST IO (iohandler.obj replaces)
kh_obj(kh_cdimg     ${CMAKE_SOURCE_DIR}/core_mirror/dos/cdrom_image_K316.cpp)   # K-316: cdrom_image.obj replaces (폴리 CD-DA 종료 뒤 0x42 에러 우회를 게스트 부팅에서도)
enable_language(C)   # K-333: snd_pc98 원본이 C 라 C 로 컴파일(동작을 미리 구운 obj 와 같게)
kh_obj(kh_adpc      ${CMAKE_SOURCE_DIR}/core_mirror/hardware/snd_pc98/sound/adpcmc_K333.c)   # K-333: YM2608 ADPCM D/A direct output (adpcmc.obj replaces)
kh_obj(kh_adpg      ${CMAKE_SOURCE_DIR}/core_mirror/hardware/snd_pc98/sound/adpcmg_K333.c)   # K-333: same (adpcmg.obj replaces)
foreach(t kh_host)
  target_include_directories(${t} PRIVATE ${KH_INC_BASE})
endforeach()
foreach(t kh_bios kh_savestate kh_fmstate kh_mixer kh_dlocal kh_dosprg kh_p86io kh_ide kh_bd kh_pic kh_io kh_fm kh_cpu kh_cdimg kh_adpc kh_adpg)
  target_include_directories(${t} PRIVATE ${KH_INC_BASE} ${KH_INC_CORE})
endforeach()
target_include_directories(kh_cpu PRIVATE ${ANA}/../src/cpu)
# K-127: keep link order, swap only the pc98_fm entry (whichever prebuilt list holds it).
set(KH_K127_HIT 0)
foreach(lst KH_PRE_A KH_PRE_MENU KH_PRE_S9 KH_PRE_PAGING KH_PRE_D KH_PRE_LIBS)
  set(_new "")
  foreach(o ${${lst}})
    if(o MATCHES "[_/\\\\]pc98_fm\\.obj$")
      list(APPEND _new "$<TARGET_OBJECTS:kh_fm>")
      math(EXPR KH_K127_HIT "${KH_K127_HIT}+1")
    elseif(o MATCHES "[_/\\\\]cpu\\.obj$")
      list(APPEND _new "$<TARGET_OBJECTS:kh_cpu>")
      math(EXPR KH_K127_HIT "${KH_K127_HIT}+1")
    else()
      list(APPEND _new "${o}")
    endif()
  endforeach()
  set(${lst} "${_new}")
endforeach()
if(NOT KH_K127_HIT EQUAL 2)
  message(FATAL_ERROR "K-127: expected exactly one pc98_fm.obj in prebuilt lists, found ${KH_K127_HIT}")
endif()
# K-118: keep link order, swap only the ide/bios_disk entries (K-062d precedent).
set(KH_PRE_A_K118 "")
foreach(o ${KH_PRE_A})
  if(o MATCHES "ide\\.obj$")
    list(APPEND KH_PRE_A_K118 "$<TARGET_OBJECTS:kh_ide>")
  elseif(o MATCHES "bios_disk\\.obj$")
    list(APPEND KH_PRE_A_K118 "$<TARGET_OBJECTS:kh_bd>")
  elseif(o MATCHES "adpcmc\\.obj$")
    list(APPEND KH_PRE_A_K118 "$<TARGET_OBJECTS:kh_adpc>")
  elseif(o MATCHES "adpcmg\\.obj$")
    list(APPEND KH_PRE_A_K118 "$<TARGET_OBJECTS:kh_adpg>")
  elseif(o MATCHES "iohandler\\.obj$")
    list(APPEND KH_PRE_A_K118 "$<TARGET_OBJECTS:kh_io>")
  else()
    list(APPEND KH_PRE_A_K118 "${o}")
  endif()
endforeach()
# K-117: keep link order, swap only the pcm86io entry (K-062d precedent).
set(KH_PRE_S9_K116 "")
foreach(o ${KH_PRE_S9})
  if(o MATCHES "pcm86io\\.obj$")
    list(APPEND KH_PRE_S9_K116 "$<TARGET_OBJECTS:kh_p86io>")
  elseif(o MATCHES "s9_pic\\.obj$")
    list(APPEND KH_PRE_S9_K116 "$<TARGET_OBJECTS:kh_pic>")
  else()
    list(APPEND KH_PRE_S9_K116 "${o}")
  endif()
endforeach()
# K-062d: keep link order, swap only the drive_local entry.
set(KH_PRE_D_K062D "")
foreach(o ${KH_PRE_D})
  if(o MATCHES "drive_local\\.obj$")
    list(APPEND KH_PRE_D_K062D "$<TARGET_OBJECTS:kh_dlocal>")
  elseif(o MATCHES "dos_programs\\.obj$")
    list(APPEND KH_PRE_D_K062D "$<TARGET_OBJECTS:kh_dosprg>")
  elseif(o MATCHES "cdrom_image\\.obj$")
    list(APPEND KH_PRE_D_K062D "$<TARGET_OBJECTS:kh_cdimg>")
  else()
    list(APPEND KH_PRE_D_K062D "${o}")
  endif()
endforeach()
kh_obj(kh_pcshim ${SRC}/ibmpc_shim.cpp)
kh_obj(kh_pcs3 ${SRC}/ibmpc_vga_s3.cpp)
kh_obj(kh_pcxga ${SRC}/ibmpc_vga_xga.cpp)
target_include_directories(kh_pcs3 PRIVATE ${KH_INC_BASE} ${KH_INC_CORE})
target_include_directories(kh_pcxga PRIVATE ${KH_INC_BASE} ${KH_INC_CORE})
kh_obj(kh_adlib ${KH_CORE_GEN}/hardware/adlib.cpp)   # IBM PC sound
target_include_directories(kh_adlib PRIVATE ${KH_INC_BASE} ${KH_INC_CORE})
add_library(kh_stubnames OBJECT ${SRC}/stubs_1_names.cpp)
target_compile_options(kh_stubnames PRIVATE /nologo /MT /EHsc)

# ---- 어셈블러 스텁(고정 stubs_1) · 리소스(VERSIONINFO)
add_custom_command(OUTPUT ${CMAKE_BINARY_DIR}/stubs_1.obj
  COMMAND "${KH_ML64}" /nologo /c /Fo${CMAKE_BINARY_DIR}/stubs_1.obj ${SRC}/stubs_1.asm
  DEPENDS ${SRC}/stubs_1.asm VERBATIM)
add_custom_command(OUTPUT ${CMAKE_BINARY_DIR}/kyuhachi.res
  COMMAND "${KH_RC}" /nologo /I${KH_SDK}/Include/${KH_SDKV}/um /I${KH_SDK}/Include/${KH_SDKV}/shared /I${GEN} /I${SRC} /fo ${CMAKE_BINARY_DIR}/kyuhachi.res ${SRC}/kyuhachi.rc
  DEPENDS ${SRC}/kyuhachi.rc ${SRC}/kyuhachi.ico ${GEN}/kh_version.h VERBATIM)

# ---- 링크 (옛 스크립트와 같은 순서: 미리 빌드 목록 → host → menu → s9 → s17(bios·savestate·fmstate) → paging → mixer → 나머지 → stubs → 라이브러리 → res)
file(READ ${SRC}/stubs_1.altrsp KH_ALT)
set(KH_LIBS_SYS opengl32.lib kernel32.lib user32.lib advapi32.lib shell32.lib ole32.lib oleaut32.lib winmm.lib ws2_32.lib gdi32.lib imm32.lib setupapi.lib version.lib iphlpapi.lib uuid.lib comdlg32.lib dbghelp.lib shlwapi.lib)
set(KH_RSP "/nologo\n\"/LIBPATH:${KH_MSVC}/lib/x64\"\n\"/LIBPATH:${KH_SDK}/Lib/${KH_SDKV}/ucrt/x64\"\n\"/LIBPATH:${KH_SDK}/Lib/${KH_SDKV}/um/x64\"\n/MACHINE:X64\n/DEBUG\n/STACK:8388608\n/SUBSYSTEM:WINDOWS\n/ENTRY:mainCRTStartup\n\"/OUT:${CMAKE_BINARY_DIR}/KyuhachiX.exe\"\n")
foreach(o ${KH_PRE_A_K118})
  string(APPEND KH_RSP "\"${o}\"\n")
endforeach()
string(APPEND KH_RSP "\"$<TARGET_OBJECTS:kh_host>\"\n")
foreach(o ${KH_PRE_MENU} ${KH_PRE_S9_K116})
  string(APPEND KH_RSP "\"${o}\"\n")
endforeach()
string(APPEND KH_RSP "\"$<TARGET_OBJECTS:kh_bios>\"\n\"$<TARGET_OBJECTS:kh_savestate>\"\n\"$<TARGET_OBJECTS:kh_fmstate>\"\n")
foreach(o ${KH_PRE_PAGING})
  string(APPEND KH_RSP "\"${o}\"\n")
endforeach()
string(APPEND KH_RSP "\"$<TARGET_OBJECTS:kh_mixer>\"\n")
foreach(o ${KH_PRE_D_K062D})
  string(APPEND KH_RSP "\"${o}\"\n")
endforeach()
foreach(o ${KH_PRE_PC})
  string(APPEND KH_RSP "\"${o}\"\n")
endforeach()
string(APPEND KH_RSP "\"$<TARGET_OBJECTS:kh_adlib>\"\n\"$<TARGET_OBJECTS:kh_pcshim>\"\n\"$<TARGET_OBJECTS:kh_pcs3>\"\n\"$<TARGET_OBJECTS:kh_pcxga>\"\n")
string(APPEND KH_RSP "\"${CMAKE_BINARY_DIR}/stubs_1.obj\"\n\"$<TARGET_OBJECTS:kh_stubnames>\"\n")
string(APPEND KH_RSP "${KH_ALT}\n")
foreach(o ${KH_PRE_LIBS})
  string(APPEND KH_RSP "\"${o}\"\n")
endforeach()
foreach(o ${KH_LIBS_SYS})
  string(APPEND KH_RSP "${o}\n")
endforeach()
string(APPEND KH_RSP "\"${CMAKE_BINARY_DIR}/kyuhachi.res\"\n")
# K-008b: FluidSynth hookup, static, Windows MSVC + Android NDK. Default OFF.
# ON: builds third_party/fluidsynth as a static lib (read only, never copied),
# compiles src/midi/kh_midi_fluid.cpp with KH_USE_FLUIDSYNTH, and links both
# into KyuhachiX.exe. OFF (default): zero change to the existing build.
# Android NDK: the same block applies under android.toolchain.cmake
# (static archive + PIC below); OpenSLES/Oboe stay OFF, synth only, PCM flows
# through the app mixer in a later step.
option(KH_USE_FLUIDSYNTH "Wire MPU-401 MIDI bytes into FluidSynth (S4 soundfont)" OFF)
if(KH_USE_FLUIDSYNTH)
  set(KH_FLUID_DIR "${CMAKE_SOURCE_DIR}/../third_party/fluidsynth" CACHE PATH "FluidSynth checkout (read only)")
  if(NOT EXISTS "${KH_FLUID_DIR}/CMakeLists.txt")
    message(FATAL_ERROR "KH_USE_FLUIDSYNTH=ON but FluidSynth checkout is missing: ${KH_FLUID_DIR}")
  endif()
  # Static direction, synth core only: every optional driver that would pull
  # an external library stays OFF, so no extra download is ever required.
  # SF3 (ogg) needs libsndfile, so it stays unloadable until that dep exists.
  set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
  set(enable-alsa OFF CACHE BOOL "" FORCE)
  set(enable-aufile OFF CACHE BOOL "" FORCE)
  set(enable-coreaudio OFF CACHE BOOL "" FORCE)
  set(enable-coremidi OFF CACHE BOOL "" FORCE)
  set(enable-dart OFF CACHE BOOL "" FORCE)
  set(enable-dbus OFF CACHE BOOL "" FORCE)
  set(enable-dsound OFF CACHE BOOL "" FORCE)
  set(enable-framework OFF CACHE BOOL "" FORCE)
  set(enable-ipv6 OFF CACHE BOOL "" FORCE)
  set(enable-jack OFF CACHE BOOL "" FORCE)
  set(enable-kai OFF CACHE BOOL "" FORCE)
  set(enable-ladspa OFF CACHE BOOL "" FORCE)
  set(enable-libsndfile OFF CACHE BOOL "" FORCE)
  set(enable-midishare OFF CACHE BOOL "" FORCE)
  set(enable-native-dls OFF CACHE BOOL "" FORCE)
  set(enable-network OFF CACHE BOOL "" FORCE)
  set(enable-oboe OFF CACHE BOOL "" FORCE)
  set(enable-opensles OFF CACHE BOOL "" FORCE)
  set(enable-oss OFF CACHE BOOL "" FORCE)
  set(enable-pipewire OFF CACHE BOOL "" FORCE)
  set(enable-portaudio OFF CACHE BOOL "" FORCE)
  set(enable-pulseaudio OFF CACHE BOOL "" FORCE)
  set(enable-readline OFF CACHE BOOL "" FORCE)
  set(enable-sdl3 OFF CACHE BOOL "" FORCE)
  set(enable-signalsmith OFF CACHE BOOL "" FORCE)
  set(enable-systemd OFF CACHE BOOL "" FORCE)
  set(enable-wasapi OFF CACHE BOOL "" FORCE)
  set(enable-waveout OFF CACHE BOOL "" FORCE)
  set(enable-winmidi OFF CACHE BOOL "" FORCE)
  if(ANDROID)
    # A static archive linked into a shared object needs PIC.
    set(CMAKE_POSITION_INDEPENDENT_CODE ON CACHE BOOL "" FORCE)
  endif()
  add_subdirectory("${KH_FLUID_DIR}" "${CMAKE_BINARY_DIR}/fluidsynth" EXCLUDE_FROM_ALL)
  kh_obj(kh_fluid ${SRC}/midi/kh_midi_fluid.cpp)
  target_compile_definitions(kh_fluid PRIVATE KH_USE_FLUIDSYNTH)
  target_compile_definitions(kh_host PRIVATE KH_USE_FLUIDSYNTH)  # K-011: devinit MPU401_Init() 가드용 (OFF 영향 0)
  kh_obj(kh_mpuhook ${SRC}/kh_mpu401_hook.cpp)  # K-011: MPU-401 포트 → kh_midi_fluid
  target_compile_definitions(kh_mpuhook PRIVATE KH_USE_FLUIDSYNTH)
  if(WIN32)   # K-173: 실기 MIDI 출력 백엔드 (winmm.lib는 기존 KH_LIBS_SYS에 있음)
    kh_obj(kh_win32 ${SRC}/midi/kh_midi_win32.cpp)
    target_compile_definitions(kh_win32 PRIVATE KH_USE_FLUIDSYNTH)
    target_include_directories(kh_win32 PRIVATE ${KH_INC_BASE})
    string(APPEND KH_RSP "\"$<TARGET_OBJECTS:kh_win32>\"\n")
  endif()
  target_compile_definitions(kh_mixer PRIVATE KH_USE_FLUIDSYNTH)  # K-011c: core mixer output fluid add (OFF 영향 0)
  target_include_directories(kh_mpuhook PRIVATE "${KH_FLUID_DIR}/include" "${CMAKE_BINARY_DIR}/fluidsynth/include" ${KH_INC_BASE})  # K-011: K-012 교훈, fluid 먼저
  # Umbrella fluidsynth.h + version.h are
  # generated into the binary include dir by its own CMake step (K-011c).
  target_include_directories(kh_fluid PRIVATE "${KH_FLUID_DIR}/include" "${CMAKE_BINARY_DIR}/fluidsynth/include" ${KH_INC_BASE})  # K-011: K-012 원인 수정 — Y: 낡은 헤더보다 작업본 third_party가 먼저
  string(APPEND KH_RSP "\"$<TARGET_OBJECTS:kh_fluid>\"\n")
  string(APPEND KH_RSP "\"$<TARGET_OBJECTS:kh_mpuhook>\"\n")  # K-011
  # K-066: libfluidsynth + kh_midi dispatcher appended in the blocks below.
else()
  set(KH_FLUID_DEPS "")
endif()
# K-066: MT-32 backend (munt libmt32emu, static, internal resampler only).
# Read-only checkout at ../third_party/munt, never copied into the repo.
# Needs KH_USE_FLUIDSYNTH (the dispatcher rides the existing MIDI gate).
# OFF (default): zero change to the existing build.
option(KH_USE_MT32 "Add MT-32/CM-32L backend via munt (test ROMs stay outside the repo)" OFF)
set(KH_MT32_DEPS "")
if(KH_USE_MT32 AND NOT KH_USE_FLUIDSYNTH)
  message(WARNING "KH_USE_MT32 needs KH_USE_FLUIDSYNTH; MT-32 switched off")
  set(KH_USE_MT32 OFF)
endif()
if(KH_USE_MT32)
  set(KH_MUNT_DIR "${CMAKE_SOURCE_DIR}/../third_party/munt" CACHE PATH "munt checkout (read only)")
  if(NOT EXISTS "${KH_MUNT_DIR}/mt32emu/src/c_interface/c_interface.cpp")
    message(FATAL_ERROR "KH_USE_MT32=ON but munt checkout is missing: ${KH_MUNT_DIR}")
  endif()
  # libmt32emu static config (mirrors upstream defaults: C+C++ API, internal
  # resampler, no version tagging). Version numbers must match
  # ../third_party/munt/mt32emu/cmake/project_data.cmake (2.8.6 verified).
  file(WRITE "${CMAKE_BINARY_DIR}/mt32emu_gen/config.h"
    "#ifndef MT32EMU_CONFIG_H\n"
    "#define MT32EMU_CONFIG_H\n"
    "#define MT32EMU_VERSION \"2.8.6\"\n"
    "#define MT32EMU_VERSION_MAJOR 2\n"
    "#define MT32EMU_VERSION_MINOR 8\n"
    "#define MT32EMU_VERSION_PATCH 6\n"
    "#define MT32EMU_EXPORTS_TYPE 3\n"
    "/* static build: MT32EMU_SHARED undefined */\n"
    "#define MT32EMU_WITH_VERSION_TAGGING 0\n"
    "#if MT32EMU_WITH_VERSION_TAGGING\n"
    "#  ifndef MT32EMU_RUNTIME_VERSION_CHECK\n"
    "#    define MT32EMU_RUNTIME_VERSION_CHECK 0\n"
    "#  endif\n"
    "#else\n"
    "#  undef MT32EMU_RUNTIME_VERSION_CHECK\n"
    "#endif\n"
    "#endif\n")
  set(KH_MUNT_SRC "${KH_MUNT_DIR}/mt32emu/src")
  set(KH_MT32_SRCS
    ${SRC}/midi/kh_midi_mt32.cpp
    ${KH_MUNT_SRC}/Analog.cpp ${KH_MUNT_SRC}/BReverbModel.cpp ${KH_MUNT_SRC}/Display.cpp
    ${KH_MUNT_SRC}/File.cpp ${KH_MUNT_SRC}/FileStream.cpp ${KH_MUNT_SRC}/LA32FloatWaveGenerator.cpp
    ${KH_MUNT_SRC}/LA32Ramp.cpp ${KH_MUNT_SRC}/LA32WaveGenerator.cpp ${KH_MUNT_SRC}/MidiStreamParser.cpp
    ${KH_MUNT_SRC}/Part.cpp ${KH_MUNT_SRC}/Partial.cpp ${KH_MUNT_SRC}/PartialManager.cpp
    ${KH_MUNT_SRC}/Poly.cpp ${KH_MUNT_SRC}/ROMInfo.cpp ${KH_MUNT_SRC}/SampleRateConverter.cpp
    ${KH_MUNT_SRC}/Synth.cpp ${KH_MUNT_SRC}/Tables.cpp ${KH_MUNT_SRC}/TVA.cpp
    ${KH_MUNT_SRC}/TVF.cpp ${KH_MUNT_SRC}/TVP.cpp ${KH_MUNT_SRC}/sha1/sha1.cpp
    ${KH_MUNT_SRC}/srchelper/srctools/src/FIRResampler.cpp ${KH_MUNT_SRC}/srchelper/srctools/src/SincResampler.cpp
    ${KH_MUNT_SRC}/srchelper/srctools/src/IIR2xResampler.cpp ${KH_MUNT_SRC}/srchelper/srctools/src/LinearResampler.cpp
    ${KH_MUNT_SRC}/srchelper/srctools/src/ResamplerModel.cpp ${KH_MUNT_SRC}/srchelper/InternalResampler.cpp
    ${KH_MUNT_SRC}/c_interface/c_interface.cpp)
  # K-066: OBJECT 리스트를 통째로 인용하면 link가 깨지므로 STATIC 1개로 (libfluidsynth와 같은 패턴)
  add_library(kh_mt32 STATIC ${KH_MT32_SRCS})
  target_compile_options(kh_mt32 PRIVATE ${KH_CL})
  target_compile_definitions(kh_mt32 PRIVATE KH_USE_MT32)
  if(ANDROID)
    target_compile_options(kh_mt32 PRIVATE -fPIC)
  endif()
  # munt headers first (K-011 lesson: Y:/ana bundled libs/mt32 headers are older shape),
  # then this repo, then the generated config.h dir.
  target_include_directories(kh_mt32 PRIVATE "${CMAKE_BINARY_DIR}/mt32emu_gen" "${KH_MUNT_SRC}" ${KH_INC_BASE})
  target_compile_definitions(kh_host PRIVATE KH_USE_MT32)  # K-066: uitest MT-32 tokens
  target_compile_definitions(kh_mixer PRIVATE KH_USE_MT32)  # K-066: mixer_P.cpp dispatcher decls
  target_compile_definitions(kh_mpuhook PRIVATE KH_USE_MT32)  # K-066: hook routes via dispatcher
  string(APPEND KH_RSP "\"$<TARGET_FILE:kh_mt32>\"\n")
  set(KH_MT32_DEPS kh_mt32)
endif()
# K-066: dispatcher (MPU hook output -> one backend). Compiled with the fluid
# gate; without KH_USE_MT32 it is GM-only and adds one branch around the
# unchanged fluid calls.
if(KH_USE_FLUIDSYNTH)
  kh_obj(kh_midi ${SRC}/midi/kh_midi.cpp)
  target_compile_definitions(kh_midi PRIVATE KH_USE_FLUIDSYNTH)
  if(KH_USE_MT32)
    target_compile_definitions(kh_midi PRIVATE KH_USE_MT32)
  endif()
  target_include_directories(kh_midi PRIVATE "${KH_FLUID_DIR}/include" "${CMAKE_BINARY_DIR}/fluidsynth/include" ${KH_INC_BASE})
  string(APPEND KH_RSP "\"$<TARGET_OBJECTS:kh_midi>\"\n")
  string(APPEND KH_RSP "\"$<TARGET_FILE:libfluidsynth>\"\n")
  set(KH_FLUID_DEPS kh_fluid kh_mpuhook kh_midi libfluidsynth)
endif()
# K-358: PC88 engine kh88.dll (QUASI88-libretro checkout in third_party/quasi88).
# snddrv (MAME) and fmgen are NOT compiled/linked: xmame_* lives in
# kh88_snd_stub.c (empty bodies) and guest chip writes go to the host via
# kh88_set_opn_out/kh88_set_beep_out (see third_party/quasi88/src/LIBRETRO/kh88_api.h).
set(KH88_DEPS "")
if(WIN32)
  set(KH88_DIR "${CMAKE_SOURCE_DIR}/third_party/quasi88")
  set(KH88_LC "${KH88_DIR}/src/LIBRETRO/libretro-common")
  set(KH88_SRCS
    ${KH88_DIR}/src/quasi88.c ${KH88_DIR}/src/emu.c ${KH88_DIR}/src/memory.c
    ${KH88_DIR}/src/status.c ${KH88_DIR}/src/getconf.c ${KH88_DIR}/src/pc88main.c
    ${KH88_DIR}/src/pcg8100.c ${KH88_DIR}/src/crtcdmac.c ${KH88_DIR}/src/soundbd.c
    ${KH88_DIR}/src/pio.c ${KH88_DIR}/src/screen.c ${KH88_DIR}/src/intr.c
    ${KH88_DIR}/src/pc88sub.c ${KH88_DIR}/src/fdc.c ${KH88_DIR}/src/image.c
    ${KH88_DIR}/src/monitor.c ${KH88_DIR}/src/menu.c ${KH88_DIR}/src/menu-screen.c
    ${KH88_DIR}/src/q8tk.c ${KH88_DIR}/src/q8tk-glib.c ${KH88_DIR}/src/suspend.c
    ${KH88_DIR}/src/keyboard.c ${KH88_DIR}/src/romaji.c ${KH88_DIR}/src/pause.c
    ${KH88_DIR}/src/z80.c ${KH88_DIR}/src/z80-debug.c ${KH88_DIR}/src/snapshot.c
    ${KH88_DIR}/src/screen-16bpp.c ${KH88_DIR}/src/screen-snapshot.c
    ${KH88_DIR}/src/utf16.c
    ${KH88_DIR}/src/MINI/event.c ${KH88_DIR}/src/MINI/wait.c
    ${KH88_DIR}/src/LIBRETRO/graph.c ${KH88_DIR}/src/LIBRETRO/main.c
    ${KH88_DIR}/src/LIBRETRO/disks.c ${KH88_DIR}/src/LIBRETRO/libretro.c
    ${KH88_DIR}/src/LIBRETRO/file-op.c ${KH88_DIR}/src/LIBRETRO/kh88_api.c
    ${KH88_DIR}/src/LIBRETRO/kh88_snd_stub.c
    ${KH88_LC}/compat/fopen_utf8.c ${KH88_LC}/compat/compat_strcasestr.c
    ${KH88_LC}/compat/compat_posix_string.c ${KH88_LC}/compat/compat_strl.c
    ${KH88_LC}/encodings/encoding_utf.c
    ${KH88_LC}/file/file_path.c ${KH88_LC}/file/file_path_io.c ${KH88_LC}/file/retro_dirent.c
    ${KH88_LC}/streams/file_stream.c
    ${KH88_LC}/string/rstrtod.c ${KH88_LC}/string/stdstring.c
    ${KH88_LC}/time/rtime.c ${KH88_LC}/vfs/vfs_implementation.c)
  add_library(kh88 SHARED ${KH88_SRCS})
  target_compile_definitions(kh88 PRIVATE QUASI88_MINI CLIB_DECL= USE_SOUND=1 KH88_BUILD_DLL __LIBRETRO__ "ROM_DIR=\"\"" "DISK_DIR=\"\"" "TAPE_DIR=\"\"")
  target_compile_options(kh88 PRIVATE /nologo /O2 /MT /W3 /utf-8 /FIstdint.h /wd4996 /wd4244 /wd4267 /wd4018 /wd4101 /wd4146 /wd4305 /wd4477 /wd4819)
  target_include_directories(kh88 PRIVATE ${KH88_DIR}/src ${KH88_DIR}/src/LIBRETRO ${KH88_LC}/include ${KH88_LC}/include/compat ${KH88_LC}/include/encodings ${KH88_LC}/include/file ${KH88_LC}/include/streams ${KH88_LC}/include/string ${KH88_LC}/include/vfs)
  target_include_directories(kh_host PRIVATE ${KH88_LC}/include)   # K-358: libretro.h for kh88_host.h
  string(APPEND KH_RSP "\"$<TARGET_LINKER_FILE:kh88>\"\n")
  set(KH88_DEPS kh88)
endif()
file(GENERATE OUTPUT ${CMAKE_BINARY_DIR}/link.rsp CONTENT "${KH_RSP}")

add_custom_command(OUTPUT ${CMAKE_BINARY_DIR}/KyuhachiX.exe
  COMMAND "${KH_LINK}" @${CMAKE_BINARY_DIR}/link.rsp
  DEPENDS kh_adlib kh_pcshim kh_pcs3 kh_pcxga kh_host kh_bios kh_savestate kh_fmstate kh_mixer kh_stubnames ${KH_FLUID_DEPS} ${KH_MT32_DEPS} ${KH88_DEPS} ${CMAKE_BINARY_DIR}/stubs_1.obj ${CMAKE_BINARY_DIR}/kyuhachi.res ${CMAKE_BINARY_DIR}/link.rsp
  VERBATIM)
add_custom_target(kyuhachi ALL DEPENDS ${CMAKE_BINARY_DIR}/KyuhachiX.exe)
