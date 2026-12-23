#!/usr/bin/env python3
"""게임 폴더 + ES-DE gamelist.xml 에서 큐하치 추가 DB 를 뽑는다. (형식: docs/EXTRA_DB.md)

  python3 make_extra_db.py <게임 폴더> <gamelist.xml> [--out <폴더>] [--name pack.ini] [--dry]

나오는 것 (--out 을 안 주면 게임 폴더에 바로):
  <out>/db/<name>     게임마다 [game:…] 한 절 - 제목·제작사·연도·장르·소개 + 이미지 sha1
  <out>/_sha1.tsv     상대경로·크기·sha1·수정시각. 다음에 돌릴 때 안 바뀐 이미지는 다시 계산하지 않고, 앱도 이것을 쓴다.
이미지는 읽기만 한다. 실행 설정은 적지 않는다(직접 돌려 본 것만 사람이 따로 적는다).
"""
import argparse, hashlib, os, re, sys
import xml.etree.ElementTree as ET

IMG = {'.hdi', '.hdm', '.fdi', '.d88', '.nhd', '.nfd', '.dim', '.xdf', '.ccd', '.cue', '.iso', '.vhd', '.hdd'}
SKIP_DIR = re.compile(r'^(_|db$|\.)')
EMPTY = {'', '미확인', '-', '?', 'unknown'}


def sha1(p):
    h = hashlib.sha1()
    with open(p, 'rb') as f:
        for b in iter(lambda: f.read(1 << 22), b''):
            h.update(b)
    return h.hexdigest()


def one_line(s):
    return re.sub(r'\s+', ' ', s or '').strip()


def cut(s, cap):
    b = s.encode('utf-8')
    return s if len(b) <= cap else b[:cap - 3].decode('utf-8', 'ignore').rstrip() + '…'


def write(path, text):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    t = path + '.tmp'
    with open(t, 'w', encoding='utf-8', newline='\n') as f:
        f.write(text)
    os.replace(t, path)


def base_title(rel):
    """「이름 (KR-15차) (Disk A).hdm」 → 「이름 (KR-15차)」"""
    s = os.path.splitext(os.path.basename(rel))[0]
    return re.sub(r'\s*\((?:Disk\b[^)]*|Opening disk|Omake disk|HD Boot disk|User[^)]*)\)\s*$|\s+Disk [A-Z0-9]$', '', s, flags=re.I).strip().lower()


def clean_title(n):
    n = re.sub(r'(\s*\[[^\]\[]*\?\])+$', '', n)   # 끝의 「[…?]」 = 모음 관리용 표시
    return re.sub(r'\s+—\s+(?:디스크 [A-Z0-9]+|실행(?: 파일)?|원본 HD|[^—]*(?:부팅 디스크|이미지))$', '', n)   # 「— 부팅 디스크」 = 파일 역할(부제는 남긴다)


def patch_by(full):
    """이미지 옆 「이름_정보.txt」 의 「패치 제작자:」 — 모르면 빈칸. 끝의 괄호 설명은 뗀다"""
    p = os.path.join(full, os.path.basename(full.rstrip('/')) + '_정보.txt') if os.path.isdir(full) else os.path.splitext(full)[0] + '_정보.txt'
    if not os.path.exists(p) and os.path.isdir(full):
        c = [f for f in sorted(os.listdir(full)) if f.endswith('_정보.txt')]; p = os.path.join(full, c[0]) if len(c) == 1 else p
    if not os.path.exists(p) and os.path.dirname(full):
        p = os.path.join(os.path.dirname(full), re.sub(r'\s*\(?Disk [A-Z0-9]\)?$', '', os.path.splitext(os.path.basename(full))[0], flags=re.I) + '_정보.txt')
    if not os.path.exists(p): return ''
    for ln in open(p, encoding='utf-8-sig', errors='replace'):
        if ln.startswith('패치 제작자:'):
            s = re.sub(r'\s*\(.*$', '', one_line(ln.split(':', 1)[1])); return '' if s in EMPTY or s in ('미표기',) else s
    return ''


def main():
    a = argparse.ArgumentParser()
    a.add_argument('roms'); a.add_argument('gamelist'); a.add_argument('--out'); a.add_argument('--name', default='pack.ini'); a.add_argument('--dry', action='store_true')
    a = a.parse_args(); out = a.out or a.roms

    files = []
    for d, ds, fs in os.walk(a.roms):
        ds[:] = sorted(x for x in ds if not SKIP_DIR.match(x))
        for f in sorted(fs):
            if os.path.splitext(f)[1].lower() in IMG:
                files.append(os.path.relpath(os.path.join(d, f), a.roms).replace(os.sep, '/'))

    old = {}
    for base in {out, a.roms}:
        p = os.path.join(base, '_sha1.tsv')
        if os.path.exists(p):
            for ln in open(p, encoding='utf-8'):
                t = ln.rstrip('\n').split('\t')
                if len(t) >= 4 and t[0] != '상대경로':
                    old[t[0]] = t
    rows, calc = {}, 0
    for r in files:
        st = os.stat(os.path.join(a.roms, r)); o = old.get(r)
        if o and o[1] == str(st.st_size) and o[3] == str(int(st.st_mtime)):
            rows[r] = o[:4]
        else:
            rows[r] = [r, str(st.st_size), sha1(os.path.join(a.roms, r)), str(int(st.st_mtime))]; calc += 1

    games, missing = [], []
    claimed = {}
    for g in ET.parse(a.gamelist).getroot().iter('game'):
        t = lambda k, g=g: one_line(g.findtext(k))
        rel = re.sub(r'^\./', '', (g.findtext('path') or '').strip()); full = os.path.join(a.roms, rel)
        if not rel or not os.path.exists(full):
            missing.append(rel); continue
        sub = os.path.dirname(rel)
        if os.path.isdir(full):
            mine = [r for r in rows if r.startswith(rel.rstrip('/') + '/')]
        elif sub:
            mine = [r for r in rows if r.startswith(sub + '/')]
        else:
            key = base_title(rel); mine = [r for r in rows if '/' not in r and base_title(r) == key]
        if not mine:
            missing.append(rel + ' (이미지 없음)'); continue
        for r in mine:
            claimed.setdefault(r, []).append(rel)
        games.append((rel, t, mine))

    # 한 폴더를 여러 항목이 가리키거나 같은 이미지(부팅 디스크 등)가 여러 게임에 있으면 그 이미지는 누구 것인지 알 수 없다
    owners = {}
    for rel, t, mine in games:
        for r in mine:
            owners.setdefault(rows[r][2], set()).add(rel)
    shared = {h for h, s in owners.items() if len(s) > 1}

    o = ['; 큐하치 추가 DB - make_extra_db.py 가 만든 파일. 직접 고치지 말고 이름이 뒤인 파일을 따로 두세요(뒤 파일이 이김).', '']
    n, lost = 0, []
    for rel, t, mine in games:
        shas = []
        for r in mine:
            h = rows[r][2]
            if h not in shared and h not in shas:
                shas.append(h)
        if not shas or t('name') in EMPTY:
            lost.append(rel); continue
        n += 1
        o.append('[game:x_%s]' % shas[0][:12])
        o.append('title=' + cut(clean_title(t('name')), 300))
        comp = t('developer') if t('developer') not in EMPTY else t('publisher')
        if comp not in EMPTY: o.append('company=' + cut(comp, 300))
        if re.match(r'(19|20)\d\d', t('releasedate')): o.append('year=' + t('releasedate')[:4])
        if t('genre') not in EMPTY: o.append('genre=' + cut(t('genre'), 300))
        if t('khversion') not in EMPTY: o.append('patch=' + cut(t('khversion'), 300))
        pb = patch_by(os.path.join(a.roms, rel))
        if pb: o.append('patch_by=' + cut(pb, 300))
        if t('desc') not in EMPTY: o.append('desc=' + cut(t('desc'), 6000))
        o.append('media_img=' + ','.join(shas)); o.append('verified=0'); o.append('')

    print('이미지 %d (새로 계산 %d) · gamelist 항목 %d · DB %d · 여러 게임이 같이 쓰는 이미지 %d' % (len(rows), calc, len(games) + len(missing), n, len(shared)))
    for m in missing: print('  파일 없음:', m)
    for m in lost: print('  DB 에 못 넣음(이미지가 모두 공용이거나 이름 없음):', m)
    for r in rows:
        if r not in claimed: print('  gamelist 에 없는 이미지:', r)
    names = [x[6:] for x in o if x.startswith('title=')]
    if n > 3 and len(set(names)) < n * 0.8: sys.exit('제목이 너무 많이 겹침(%d 중 %d 가지) - 쓰지 않음' % (n, len(set(names))))
    if a.dry: return
    write(os.path.join(out, 'db', a.name), '\n'.join(o))
    write(os.path.join(out, '_sha1.tsv'), '상대경로\t크기\tsha1\t수정시각\n' + ''.join('\t'.join(v) + '\n' for v in rows.values()))
    print('씀:', os.path.join(out, 'db', a.name))


if __name__ == '__main__':
    main()
