#!/usr/bin/env python3
"""Blank the build machine's folder names inside a finished binary.

Compilers store source file names (__FILE__, .pdb name) as absolute paths. This replaces the part in front of
the project folder with "./././" of the same length, so sizes, offsets and code stay the same.
Usage: scrub_paths.py [--check] FILE...    --check only counts; exit 1 if any path is left.
"""
import re, sys

EXT = r"(?:cpp|cxx|cc|c|hpp|hxx|h|inc|S|asm|pdb)"
KEEP = re.compile(r"[\\/](?:dosbox-x|SDL|fluidsynth|munt|src|include|core_gen|core_mirror|core_added|core_patch|shadow|vs)[\\/]")
CH = {1: rb"[\x20-\x21\x23-\x3b\x3d\x40-\x7b\x7d-\x7e\x80-\xff]", 2: rb"(?:[\x20-\x21\x23-\x3b\x3d\x40-\x7b\x7d-\x7e]\x00|[\x00-\xff][\x01-\xd7])"}


def wide(s, n):
    return s.encode("ascii") if n == 1 else s.encode("utf-16-le")


def pattern(n):
    c = CH[n]
    alt = lambda xs: b"(?:" + b"|".join(re.escape(wide(x, n)) for x in xs) + b")"
    drive = rb"[A-Za-z]:[\\/]" if n == 1 else rb"[A-Za-z]\x00:\x00[\\/]\x00"
    dot = re.escape(wide(".", n))
    ext = alt("cpp cxx cc c hpp hxx h inc S asm pdb".split())
    end = rb"(?![A-Za-z0-9_])" if n == 1 else rb"(?![A-Za-z0-9_]\x00)"
    return re.compile(b"(?:" + alt(["/home/", "/Users/", "/mnt/", "/root/"]) + b"|" + drive + b")" + c + rb"{3,300}?" + dot + ext + end, re.S)


def scrub(data, n, write):
    found = []
    enc = "latin-1" if n == 1 else "utf-16-le"
    for m in pattern(n).finditer(bytes(data)):
        t = m.group().decode(enc, "replace")
        if re.match(r"[A-Za-z]:", t) and len(re.findall(r"[\\/]", t)) < 3:
            continue                                    # a DOS path such as A:\FILE.C, not ours
        k = KEEP.search(t)
        cut = k.start() if k else max(t.rfind("/"), t.rfind("\\"))
        sep = "\\" if "\\" in t[:4] else "/"
        fill = (("." + sep) * cut)[:cut]
        if cut % 2:
            fill = "." + sep + sep + fill[: cut - 3] if cut >= 3 else sep * cut
        assert len(fill) == cut
        found.append(t)
        if write:
            b = wide(fill, n)
            data[m.start() : m.start() + len(b)] = b
    return found


def main():
    args = sys.argv[1:]
    check = "--check" in args
    left = 0
    for path in [a for a in args if a != "--check"]:
        data = bytearray(open(path, "rb").read())
        size = len(data)
        f = scrub(data, 1, not check) + scrub(data, 2, not check)
        assert len(data) == size
        if not check and f:
            open(path, "r+b").write(data)
        left += len(f)
        print("scrub_paths:", path.replace("\\", "/").split("/")[-1], "found" if check else "blanked", len(f))
        if check:
            for t in f[:5]:
                print("  ", t.encode("ascii", "replace").decode()[:200])
    return 1 if check and left else 0


sys.exit(main())
