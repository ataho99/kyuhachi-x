#!/usr/bin/env python3
# K-018s: build dir core_gen/mixer_P.cpp 에 최종 출력(신스 가산 뒤) 덤프 삽입.
# 사용: python3 mixfinal_patch.py <build/Kxxx/core_gen/mixer_P.cpp>
# - per-channel EndFrame 훅(0009)은 그대로, MIXER_CallBack 2곳(배속/ba + 정상 꼬리)에
#   신스 가산 뒤 stream 전체를 kh_wavdump_feed("MIXFINAL", ...)로 뜨게 한다.
# - core_patches/*.patch, 작업본 src는 손대지 않는다. 멱등성: MIXFINAL 있으면 거부.
import sys
p = sys.argv[1]
t = open(p, encoding="utf-8").read()
assert "MIXFINAL" not in t, "already patched"
sites = t.count("kh_fluid_render_add(fmono, (int)fm) != 0) break;")
assert sites == 2, "synth-add sites != 2: %d" % sites
lines = t.split("\n")
syn = [i for i, l in enumerate(lines) if "kh_fluid_render_add(fmono, (int)fm) != 0) break;" in l]
assert len(syn) == 2, "synth-add sites != 2: %d" % len(syn)
# 1) 배속 경로: 첫 synth 블록 뒤 첫 `            return;` 앞에 삽입
ba_anchor = "            return;"
bi = next(i for i in range(syn[0], len(lines)) if lines[i] == ba_anchor)
ba_block = [
    "            /* K-018s: 배속 경로 최종 출력(신스 가산 뒤) 덤프. */",
    "            { extern int kh_wavdump_on; extern void kh_wavdump_feed(const char * name, unsigned freq, unsigned len, const int16_t * lr);",
    "                if (kh_wavdump_on) { if ((Bitu)want > 0) kh_wavdump_feed(\"MIXFINAL\", (unsigned)mixer.freq, (unsigned)(Bitu)want, (const int16_t *)stream); } }",
]
lines[bi:bi] = ba_block
# 2) 정상 경로: 둘째 synth 블록 뒤 첫 `#endif` 뒤에 삽입(함수 본문 레벨)
ni = next(i for i in range(syn[1], len(lines)) if lines[i] == "#endif")
fin_block = [
    "    /* K-018s: 최종 출력(신스 가산 뒤) 덤프 — 채널별이 아닌 믹서 최종 stereo. */",
    "    { extern int kh_wavdump_on; extern void kh_wavdump_feed(const char * name, unsigned freq, unsigned len, const int16_t * lr);",
    "        if (kh_wavdump_on) { Bitu ff_ = (Bitu)len / MIXER_SSIZE; if (ff_ > 0) kh_wavdump_feed(\"MIXFINAL\", (unsigned)mixer.freq, (unsigned)ff_, (const int16_t *)stream); } }",
]
lines[ni + 1:ni + 1] = fin_block
open(p, "w", encoding="utf-8", newline="").write("\n".join(lines))
print("mixfinal patched: ba@%d fin@%d" % (bi, ni + 1))
