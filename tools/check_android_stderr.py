#!/usr/bin/env python3
# check_android_stderr.py -- K-038f: src 하위에서 안드 가드 밖 stderr/stdout 직접 호출 검사.
# K-093b: #ifdef/#ifndef 중 __ANDROID__ 미언급 조건문은 apos=None(허용 근거 아님).
# 용법: python3 check_android_stderr.py <src디렉토리> [-v]
#   fprintf(stderr|stdout), fputs(...stderr|stdout), fwrite(...stderr|stdout),
#   perror(, printf( 직접 호출 중 #ifdef __ANDROID__ 가드 밖(또는 #else 안이 아닌 곳)에
#   있는 것이 있으면 목록을 찍고 exit 1, 없으면 exit 0.
#   허용(화이트리스트): src/app/main_setup.h 의 TITLETEST 1줄(--titletest CLI, 안드 도달 불가, K-038e).
#   build_and.sh K-038f 단계에서 호출한다. 가짜 입력 시험: saves 제외와 무관한 작은
#   사본 디렉토리에 가드 밖 fprintf 1줄을 넣고 돌리면 exit 1 이어야 한다.
import os
import re
import sys

PATS = [
    ("fprintf(stderr|stdout)", re.compile(r"fprintf\s*\(\s*(stderr|stdout)\b")),
    ("fputs(stderr|stdout)", re.compile(r"fputs\s*\([^,()]*,\s*(stderr|stdout)\s*\)")),
    ("fwrite(stderr|stdout)", re.compile(r"fwrite\s*\([^;]*\b(stderr|stdout)\b")),
    ("perror(", re.compile(r"(?<![A-Za-z0-9_:])perror\s*\(")),
    ("printf(", re.compile(r"(?<![A-Za-z0-9_:])printf\s*\(")),
    ("puts(", re.compile(r"(?<![A-Za-z0-9_:])puts\s*\(")),   # K-045: fputs 와 겹치지 않게 단어 경계
    ("fputc(stderr|stdout)", re.compile(r"(?<![A-Za-z0-9_:])fputc\s*\([^;]*,\s*(stderr|stdout)\s*\)")),   # K-039b: 일반 FILE* 제외, stderr/stdout만
    ("putc(stderr|stdout)", re.compile(r"(?<![A-Za-z0-9_:])putc\s*\([^;]*,\s*(stderr|stdout)\s*\)")),   # K-039b: 일반 FILE* 제외, stderr/stdout만
    ("std::cerr", re.compile(r"std\s*::\s*cerr\b")),   # K-045
    ("std::cout", re.compile(r"std\s*::\s*cout\b")),   # K-045
    ("std::clog", re.compile(r"std\s*::\s*clog\b")),   # K-045
]
DIR_RE = re.compile(r"^\s*#\s*(ifdef|ifndef|if|elif|else|endif)\b(.*)$")
NEG_RE = re.compile(r"!\s*defined\s*\(\s*__ANDROID__\s*\)|!\s*__ANDROID__|__ANDROID__\s*==\s*0")


def strip_strings(s):
    # "..." 리터럴 안의 패턴 오탐 방지 (이스케이프 처리, 문자 리터럴은 한 줄이라 충분)
    out = []
    i = 0
    n = len(s)
    while i < n:
        c = s[i]
        if c == '"':
            out.append(' ')
            i += 1
            while i < n and s[i] != '"':
                if s[i] == "\\" and i + 1 < n:
                    i += 2
                else:
                    i += 1
            if i < n:
                i += 1
        else:
            out.append(c)
            i += 1
    return "".join(out)


def check_file(path):
    """[(행, 종류, 원문)] 중 가드 밖(허용 분기 아님) 목록."""
    hits = []
    try:
        with open(path, "r", encoding="utf-8", errors="replace") as f:
            lines = f.readlines()
    except OSError:
        return hits
    # 스택 원소: {"apos": True|False|None, "branch": "if"|"else"}
    # apos: 이 조건문의 #if 쪽이 __ANDROID__ 정의 때 참인가 (언급 없으면 None)
    # 허용 = 어느 층이든 (apos True + branch else) 또는 (apos False + branch if)
    stack = []
    in_block = False  # K-093b: /* */ 블록 주석 안은 코드가 아님(줄을 넘을 수 있음)
    for ln, raw in enumerate(lines, 1):
        m = DIR_RE.match(raw)
        if m:
            kw, expr = m.group(1), m.group(2)
            if kw == "ifdef":
                # K-093b: __ANDROID__를 언급하지 않는 조건문은 안드 판별 근거가 아님(None).
                # (이전에는 #ifdef FOO를 apos=False로 쌓아 그 안 전체를 「안드 밖」으로 허용해
                # kh_midi.cpp의 #ifdef KH_USE_FLUIDSYNTH 안 fprintf 3건을 놓쳤다.)
                stack.append({"apos": (True if "__ANDROID__" in expr else None), "branch": "if"})
            elif kw == "ifndef":
                stack.append({"apos": (False if "__ANDROID__" in expr else None), "branch": "if"})
            elif kw == "if":
                if "__ANDROID__" in expr:
                    stack.append({"apos": not NEG_RE.search(expr), "branch": "if"})
                else:
                    stack.append({"apos": None, "branch": "if"})
            elif kw in ("elif", "else"):
                if stack:
                    if kw == "else":
                        stack[-1]["branch"] = "else"
                    elif "__ANDROID__" in expr:
                        stack[-1]["apos"] = not NEG_RE.search(expr)
                        stack[-1]["branch"] = "if"
                    else:
                        # #elif 비안드 조건: 앞 조건이 안드언급이면 이 분기는 안드에서 안 탐
                        if stack[-1]["apos"] is not None:
                            stack[-1]["branch"] = "else"
                        else:
                            stack[-1]["branch"] = "if"
            elif kw == "endif":
                if stack:
                    stack.pop()
            continue
        allowed = any(
            (lv["apos"] is True and lv["branch"] == "else")
            or (lv["apos"] is False and lv["branch"] == "if")
            for lv in stack
        )
        if allowed:
            continue
        code = strip_strings(raw)
        # K-093b: 블록 주석 제거 (문자열 제거 뒤라 주석처럼 보이는 문자열은 이미 공백).
        # // 분할보다 먼저 해야 /* ... // ... */ 안의 //에 속지 않는다.
        if in_block:
            e = code.find("*/")
            if e < 0:
                continue  # 주석 안 한 줄 전체 스킵 (#ifdef 줄도 없으니 스택 영향 없음)
            code = code[e + 2:]
            in_block = False
        while True:
            s = code.find("/*")
            if s < 0:
                break
            e = code.find("*/", s + 2)
            if e < 0:
                code = code[:s]
                in_block = True
                break
            code = code[:s] + " " + code[e + 2:]
        code = code.split("//")[0]
        for name, rx in PATS:
            mm = rx.search(code)
            if mm:
                hits.append((ln, name, raw.rstrip("\n")))
                break
    return hits


def main():
    verbose = "-v" in sys.argv[1:]
    args = [a for a in sys.argv[1:] if not a.startswith("-")]
    if not args:
        print("사용: check_android_stderr.py <src디렉토리> [-v]")
        return 2
    root = args[0]
    total = 0
    bad = []
    for dp, _, fns in os.walk(root):
        for fn in sorted(fns):
            if not (fn.endswith(".h") or fn.endswith(".cpp") or fn.endswith(".c")):
                continue
            p = os.path.join(dp, fn)
            for ln, kind, text in check_file(p):
                total += 1
                rel = os.path.relpath(p, root).replace(os.sep, "/")
                # 화이트리스트: main_setup.h TITLETEST 1줄 (K-038e 안드 도달 불가 판정)
                if rel == "app/main_setup.h" and "TITLETEST" in text and kind == "printf(":
                    if verbose:
                        print("ALLOW(whitelist) %s:%d [%s] %s" % (rel, ln, kind, text.strip()))
                    continue
                bad.append((rel, ln, kind, text.strip()))
    for rel, ln, kind, text in bad:
        print("GUARD-OUT %s:%d [%s] %s" % (rel, ln, kind, text))
    print("stderr-guard: hits=%d bad=%d whitelist=%d" % (total, len(bad), total - len(bad)))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
