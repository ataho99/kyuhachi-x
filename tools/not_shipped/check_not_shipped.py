#!/usr/bin/env python3
"""Fail the build when something we decided not to ship is inside the finished files.
usage: check_not_shipped.py <file.exe|file.apk|file.zip|font.bmp|font.fnt> ...
Lists: not_shipped.tsv (what and why) and not_shipped_glyphs.tsv (hashes of glyph cells). Fonts are compared cell by cell, because changing one cell changes the file hash."""
import hashlib, os, sys, zipfile
H = os.path.dirname(os.path.abspath(__file__))
rows = [l.rstrip('\n').split('\t') for l in open(os.path.join(H, 'not_shipped.tsv'), encoding='utf-8') if l.strip() and l[0] != '#']
TEXT = [(r[1].encode(), int(r[2]), r[3], r[4]) for r in rows if r[0] == 'text']; GLY = {r[1]: (int(r[2]), r[3], r[4]) for r in rows if r[0] == 'glyph'}
REF = {}
for l in open(os.path.join(H, 'not_shipped_glyphs.tsv'), encoding='utf-8'):
    if l[0] != '#': s, k, b, h = l.split(); REF.setdefault((int(k), int(b)), []).append((h, s))
sha = lambda r: hashlib.sha1(b''.join(v.to_bytes(2, 'big') for v in r)).hexdigest()[:12]
def sjis(k, b):
    a = k + 0x20; s1 = ((a - 0x21) >> 1) + 0x81; s1 += 0x40 if s1 > 0x9f else 0; s2 = b + (0x1f if a & 1 else 0x7e); return s1 << 8 | (s2 + (1 if a & 1 and s2 >= 0x7f else 0))
def bmp_cells(d):   # anex86 sheet: 2048x2048, 1 bit, bottom up
    line = lambda y: d[62 + (2047 - y) * 256: 62 + (2048 - y) * 256]; inv = 0xffff if d[54:57] == b'\0\0\0' else 0
    for (k, b) in REF:
        if k: yield (k, b), [(line(b * 16 + y)[k * 2] << 8 | line(b * 16 + y)[k * 2 + 1]) ^ inv for y in range(16)]
        else: yield (k, b), [line(y)[b] ^ (inv & 0xff) for y in range(16)]
def fnt_cells(d):   # FONTX2
    if d[16] == 0:
        for (k, b) in REF:
            if k == 0: yield (k, b), list(d[17 + b * 16: 33 + b * 16])
        return
    B = [(d[18 + i * 4] | d[19 + i * 4] << 8, d[20 + i * 4] | d[21 + i * 4] << 8) for i in range(d[17])]; base = 18 + d[17] * 4
    for (k, b) in REF:
        if not k: continue
        c, o = sjis(k, b), 0
        for lo, hi in B:
            if lo <= c <= hi: r = d[base + (o + c - lo) * 32:][:32]; yield (k, b), [r[2 * y] << 8 | r[2 * y + 1] for y in range(16)]; break
            o += hi - lo + 1
bad = 0
def font(name, d, cells):
    global bad; n = {}
    for key, r in cells(d):
        h = sha(r)
        for v, s in REF[key]:
            if v == h: n[s] = n.get(s, 0) + 1
    for s, c in sorted(n.items()):
        if c > GLY[s][0]: bad += 1; print(f'NOT SHIPPED  {name}: {c} glyphs are the same as {s} ({GLY[s][1]}, {GLY[s][2]})')
def blob(name, d):
    global bad
    for w, m, why, day in TEXT:
        c = d.count(w)
        if c > m: bad += 1; print(f'NOT SHIPPED  {name}: "{w.decode()}" x{c} ({why}, {day})')
    p = d.find(b'FONTX2')
    while p >= 0:   # fonts built into the program
        t = d[p + 16: p + 17]; n = 4113 if t == b'\0' else 18 + d[p + 17] * 4 + 32 * sum((d[p + 20 + i * 4] | d[p + 21 + i * 4] << 8) - (d[p + 18 + i * 4] | d[p + 19 + i * 4] << 8) + 1 for i in range(d[p + 17])) if t == b'\1' else 0
        if 4000 < n < 600000 and p + n <= len(d): font(f'{name}@{p:#x}(built in)', d[p: p + n], fnt_cells)
        p = d.find(b'FONTX2', p + 6)
def one(name, d):
    if name.lower().endswith('.bmp') and len(d) == 524350: font(name, d, bmp_cells)
    elif d[:6] == b'FONTX2' and d[14:16] in (b'\x10\x10', b'\x08\x10'): font(name, d, fnt_cells)
    elif len(d) > 200000 or name.lower().endswith(('.exe', '.dll', '.so')): blob(name, d)
n = 0
for a in sys.argv[1:]:
    if zipfile.is_zipfile(a):
        z = zipfile.ZipFile(a)
        for i in z.infolist():
            if not i.is_dir(): one(os.path.basename(a) + ':' + i.filename, z.read(i)); n += 1
    else: one(os.path.basename(a), open(a, 'rb').read()); n += 1
print(f'check_not_shipped: {n} files, {bad} problems'); sys.exit(1 if bad else 0)
