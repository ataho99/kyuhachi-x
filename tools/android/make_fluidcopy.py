#!/usr/bin/env python3
# make_fluidcopy.py -- 작업본 src/midi/kh_midi_fluid.cpp 를 build dir 사본으로 복사하며
# K-034b fluid_set_log_function 삽입 (작업본 src는 손대지 않음).
# 사용: python3 make_fluidcopy.py <작업본src> <build출력cpp>
import sys
src, dst = sys.argv[1], sys.argv[2]
t = open(src, encoding="utf-8", newline="").read()
assert "K-034b" not in t, "src에 이미 K-034b 있음 (작업본 오염 의심)"
nl = "\r\n" if "\r\n" in t else "\n"
a1 = ("/* g_set/g_synth를 rate로 (재)생성. rate 0이면 sample-rate 미지정(기본값). */" + nl
      + "int synth_create(unsigned rate) {")
assert t.count(a1) == 1, "synth_create anchor x1 아님: %d" % t.count(a1)
func = ("#if defined(__ANDROID__)" + nl
        + "/* K-034b: FluidSynth 기본 로그 핸들러를 안드 로그로 (안드 stderr는 null FILE*라 FORTIFY abort)." + nl
        + " * SC-55.sf2 로드 때 invalid sample loops 경고가 기본 핸들러(stderr)로 가면 죽을 수 있음. */" + nl
        + "static void kh_fluid_log_android(int level, const char *message, void *data) {" + nl
        + "    (void)data;" + nl
        + "    int prio;" + nl
        + "    if (level == FLUID_PANIC) { prio = ANDROID_LOG_FATAL; }" + nl
        + "    else if (level == FLUID_ERR) { prio = ANDROID_LOG_ERROR; }" + nl
        + "    else if (level == FLUID_WARN) { prio = ANDROID_LOG_WARN; }" + nl
        + "    else if (level == FLUID_INFO) { prio = ANDROID_LOG_INFO; }" + nl
        + "    else { prio = ANDROID_LOG_DEBUG; }" + nl
        + '    __android_log_print(prio, "kh_fluid", "%s", message ? message : "");' + nl
        + "}" + nl
        + "#endif" + nl + nl)
t = t.replace(a1, func + a1)
a2 = "    g_set = new_fluid_settings();"
assert t.count(a2) == 1, "new_fluid_settings anchor x1 아님: %d" % t.count(a2)
calls = ("#if defined(__ANDROID__)" + nl
         + "    /* K-034b: 기본 stderr 로그를 안드 로그로 돌린다 (synth 생성 전 1회, 재호출 무해). */" + nl
         + "    fluid_set_log_function(FLUID_PANIC, kh_fluid_log_android, NULL);" + nl
         + "    fluid_set_log_function(FLUID_ERR, kh_fluid_log_android, NULL);" + nl
         + "    fluid_set_log_function(FLUID_WARN, kh_fluid_log_android, NULL);" + nl
         + "    fluid_set_log_function(FLUID_INFO, kh_fluid_log_android, NULL);" + nl
         + "    fluid_set_log_function(FLUID_DBG, kh_fluid_log_android, NULL);" + nl
         + "#endif" + nl)
t = t.replace(a2, calls + a2)
head = ("/* K-034b build-dir copy of src/midi/kh_midi_fluid.cpp " + nl
        + " * (fluid_set_log_function 삽입. 작업본 src 원본은 그대로). */" + nl)
open(dst, "w", encoding="utf-8", newline="").write(head + t)
print("fluidcopy ok")
