#!/usr/bin/env python3
# apply_0014.py -- build dir core_gen/mixer_P.cpp 에 0014 적용 (CRLF/LF 모두 처리).
# 사용: python3 apply_0014.py <build/K034b_and/core_gen/mixer_P.cpp>
# - 작업본 core_patches·원본은 손대지 않는다. 멱등성: K-034b-0014 있으면 거부.
import sys
p = sys.argv[1]
t = open(p, encoding="utf-8", newline="").read()
assert "K-034b-0014" not in t, "already patched"
nl = "\r\n" if "\r\n" in t else "\n"
old_inc = ('#include "midi.h"' + nl + nl + '#define MIXER_SSIZE 4')
assert t.count(old_inc) == 1, "inc anchor x1 아님: %d" % t.count(old_inc)
new_inc = ('#include "midi.h"' + nl + nl
           + '#if defined(__ANDROID__)' + nl
           + '#include <android/log.h>  /* K-034b-0014: overrun 경고를 안드 로그로 */' + nl
           + '#endif' + nl + nl
           + '#define MIXER_SSIZE 4')
t = t.replace(old_inc, new_inc)
old_ov = ('    if (msbuffer_o >= 2048) {' + nl
          + '        fprintf(stderr,"WARNING: addSample overrun (immediate)\\n");' + nl
          + '        return;' + nl + '    }')
assert t.count(old_ov) == 1, "overrun anchor x1 아님: %d" % t.count(old_ov)
new_ov = ('    if (msbuffer_o >= 2048) {' + nl
          + '#if defined(__ANDROID__)' + nl
          + '        __android_log_print(ANDROID_LOG_WARN, "kh", "WARNING: addSample overrun (immediate)");  /* K-034b-0014: 안드 stderr는 null FILE*라 FORTIFY abort */' + nl
          + '#else' + nl
          + '        fprintf(stderr,"WARNING: addSample overrun (immediate)\\n");' + nl
          + '#endif' + nl
          + '        return;' + nl + '    }')
t = t.replace(old_ov, new_ov)
open(p, "w", encoding="utf-8", newline="").write(t)
print("0014 applied: inc+overrun")
