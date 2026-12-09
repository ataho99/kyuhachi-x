#!/usr/bin/env python3
# K-055: 생성 파이프라인(and_<TAG>.sh)에 FluidSynth prebuilt 고정 + K055MARK 계측 삽입.
# 사용: python3 -I k015s5_patch_fluid.py <PIPE> <W>
#  <W> = 사본 작업본 (fluid_opts.txt·k015s5_fluid_prebuilt.sh·prebuilt/ 기준)
# 실패 시 exit 2 (build_and.sh가 FAIL 처리). 성공 시 변경 요약을 stdout에.
import sys
import re

pipe, W = sys.argv[1], sys.argv[2]
s = open(pipe, encoding="utf-8").read()
n0 = len(s)


def rep(old, new, n=1):
    global s
    c = s.count(old)
    assert c == n, "anchor x%d 아님(x%d): %s" % (n, c, old[:90])
    s = s.replace(old, new)


# ---- 1. cmake 옵션 블록을 fluid_opts.txt 정본으로 교체 ----
opts = []
for ln in open(W + "/tools/fluid_opts.txt", encoding="utf-8"):
    ln = ln.strip()
    if not ln or ln.startswith("#"):
        continue
    assert ln.startswith("-D") and " " not in ln.split("=")[0], "opts 형식 위반: %s" % ln
    opts.append(ln)
assert len(opts) == 42, "opts 42개 기대, 실제 %d" % len(opts)

m = re.search(r'cmake -S "\$FLUID_SRC" -B "\$FBUILD" -G "Unix Makefiles" \\\n(.*?) -Denable-winmidi=OFF',
              s, re.S)
assert m, "cmake 옵션 블록 anchor 없음"
old_block_opts = re.findall(r'-D\S+', m.group(1) + " -Denable-winmidi=OFF")
norm = lambda t: t.replace('"', '')
assert sorted(map(norm, old_block_opts)) == sorted(map(norm, opts)), \
    "opts/템플릿 불일치: %s" % (set(map(norm, old_block_opts)) ^ set(map(norm, opts)))
new_block = 'cmake -S "$FLUID_SRC" -B "$FBUILD" -G "Unix Makefiles" \\\n'
for i, o in enumerate(opts):
    tail = " \\" if i < len(opts) - 1 else " 2>&1 | tail -n 6"
    new_block += "  " + o + tail + "\n"
new_block = new_block.rstrip("\n")
old_full = m.group(0)
# old 끝줄에는 ' 2>&1 | tail -n 6' 접미사가 붙어 있음 -> new도 동일 형태이므로 통째 교체
old_with_tail = old_full + " 2>&1 | tail -n 6"
assert s.count(old_with_tail) == 1, "cmake 블록 전체 anchor x1 아님"
s = s.replace(old_with_tail, new_block)

# ---- 2. fluid 블록을 prebuilt 래핑 ----
preblock = '''# K-055 prebuilt 고정: 해시 = fluid 소스 + fluid_opts + NDK 버전. HIT면 복사만, MISS면 원본 빌드 후 보관.
. "$W/tools/k015s5_fluid_prebuilt.sh"
K055_FLUID_HASH=$(k015s5_fluid_hash "$W" "$NDK") || { echo "거부: fluid 해시 계산 실패"; exit 3; }
K055_FLUID_PRE="$W/prebuilt/fluidsynth/$K055_FLUID_HASH"
echo "fluid prebuilt hash=$K055_FLUID_HASH"
k015s5_fluid_materials "$W" "$NDK" | sed 's/^/fluid material: /'
K055_FLUID_HIT=0
if [ -s "$K055_FLUID_PRE/libfluidsynth_global.a" ] && [ -f "$K055_FLUID_PRE/build_info.txt" ]; then
  cp "$K055_FLUID_PRE/libfluidsynth_global.a" "$B/libfluidsynth_global.a"
  mkdir -p "$B/fluid_gen"; cp -r "$K055_FLUID_PRE/include/." "$B/fluid_gen/" 2>/dev/null
  echo "fluid prebuilt HIT hash=$K055_FLUID_HASH (configure+build 생략)"
  echo "fluid global sym: $("$NM" "$B/libfluidsynth_global.a" 2>/dev/null | grep -c ' T fluid_synth_')"
  echo "K055MARK $(date +%s) sec=s3_end"
  echo "K055MARK $(date +%s) sec=s4_end"
  K055_FLUID_HIT=1
fi
if [ "$K055_FLUID_HIT" = "1" ]; then echo "fluid prebuilt HIT committed hash=$K055_FLUID_HASH"; elif [ -s "$B/libfluidsynth_global.a" ]; then echo "fluid skip(산출 있음)"; else'''
rep('if [ -s "$B/libfluidsynth_global.a" ]; then echo "fluid skip(산출 있음)"; else',
    preblock)

install = '''echo "K055MARK $(date +%s) sec=s4_end"
# K-055: MISS 빌드 산출을 prebuilt에 보관 (다음 TAG부터 HIT)
mkdir -p "$K055_FLUID_PRE/include"
cp "$B/libfluidsynth_global.a" "$K055_FLUID_PRE/libfluidsynth_global.a"
cp -r "$B/fluid_gen/." "$K055_FLUID_PRE/include/" 2>/dev/null
k015s5_fluid_manifest "$W" "$NDK" "$K055_FLUID_PRE/build_info.txt"
{ echo "built $(date -Is) TAG=$TAG"; echo "lib $(sha256sum "$K055_FLUID_PRE/libfluidsynth_global.a" | cut -d' ' -f1)"; } >> "$K055_FLUID_PRE/build_info.txt"
echo "fluid prebuilt MISS hash=$K055_FLUID_HASH -> build+install (다음 빌드부터 HIT)"
unset http_proxy https_proxy HTTP_PROXY HTTPS_PROXY ALL_PROXY'''
rep('unset http_proxy https_proxy HTTP_PROXY HTTPS_PROXY ALL_PROXY', install)

# ---- 3. K055MARK 계측 (K-058과 같은 경계) ----
rep('touch "$B/.prep_done"',
    'touch "$B/.prep_done"\necho "K055MARK $(date +%s) sec=s1_end"')
rep('echo "K015s3 libcore cache HIT key=$K015S3_KEY objs=$K015S3_NRES" | tee "$B/k015s3_reuse.log"',
    'echo "K015s3 libcore cache HIT key=$K015S3_KEY objs=$K015S3_NRES" | tee "$B/k015s3_reuse.log"\necho "K055MARK $(date +%s) sec=s2_end"')
rep('echo "K015s3 libcore cache MISS key=$K015S3_KEY" | tee "$B/k015s3_miss.log"',
    'echo "K015s3 libcore cache MISS key=$K015S3_KEY" | tee "$B/k015s3_miss.log"\necho "K055MARK $(date +%s) sec=s2_end"')
rep('echo "fluid configure rc=${PIPESTATUS[0]}"',
    'echo "fluid configure rc=${PIPESTATUS[0]}"\necho "K055MARK $(date +%s) sec=s3_end"')
rep('cat "$B/k015s4_compiled.txt"',
    'cat "$B/k015s4_compiled.txt"\necho "K055MARK $(date +%s) sec=s5_end"')
rep('echo "link final rc=$LINKRC"',
    'echo "link final rc=$LINKRC"\necho "K055MARK $(date +%s) sec=s6_end"')
rep('grep -a "KH_VERSION_CODE\\|KH_VER_BASE" "$B/CMakeLists.txt"',
    'grep -a "KH_VERSION_CODE\\|KH_VER_BASE" "$B/CMakeLists.txt"\necho "K055MARK $(date +%s) sec=s7_end"')
rep('echo "gradle rc=$?"',
    'echo "gradle rc=$?"\necho "K055MARK $(date +%s) sec=s8_end"')

open(pipe, "w", encoding="utf-8", newline="").write(s)
print("K055 fluid patch ok: %d -> %d bytes, K055MARK=%d" % (n0, len(s), s.count("K055MARK")))
