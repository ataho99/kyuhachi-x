#!/usr/bin/env python3
# tools/gen_menu_map.py -- K-060b C: docs/menu_map.tsv 자동 생성.
# 빌드 때 소스에서 화면·항목·들어오는/나가는 경로·조건·파일:행을 뽑는다.
# 첫 칸 = 트리 번호(1, 1.2, 1.2.3 …, 게임 중 G·하단 패널 P·화면 위 버튼 O, 메뉴 순서대로).
# 「(이하 같음)」 없이 칸마다 값. 색인·번호 안정화 규칙·참조 줄은 만들지 않는다.
# 이전 지도와 다르면 바뀐 줄을 표준출력에 남긴다. 문자열 표에 없는 메뉴 문구가 있으면 exit 1.
# 자동으로 못 뽑는 칸은 「미추출」로 두고 개수를 센다.
# 항목 = 문자열 표 키(합성 표시 "  >" 등은 붙되 대조는 원키로).
import io, os, re, sys
from collections import deque

SRC = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'src')
STRINGS = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'res', 'strings', 'strings_ko.txt')
PREV = sys.argv[3] if len(sys.argv) > 3 and not sys.argv[3].startswith('--') else os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'docs', 'menu_map.tsv')
OUT = sys.argv[4] if len(sys.argv) > 4 and not sys.argv[4].startswith('--') else os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'docs', 'menu_map.tsv')
FAIL_TEST = '--fail-test' in sys.argv  # 문자열 검사 실패 경로 확인용 (없는 키를 일부러 넣어 실패)

MI = 0
def mi():
    global MI
    MI += 1
    return '미추출'

def read(p):
    with io.open(p, 'r', encoding='utf-8', errors='replace') as f:
        return f.read().replace('\r\n', '\n')

def split_top(s):
    parts, depth, cur, instr, esc = [], 0, '', False, False
    for ch in s:
        if instr:
            cur += ch
            if esc:
                esc = False
            elif ch == '\\':
                esc = True
            elif ch == '"':
                instr = False
        else:
            if ch == '"':
                instr = True
                cur += ch
            elif ch in '([{':
                depth += 1
                cur += ch
            elif ch in ')]}':
                depth -= 1
                cur += ch
            elif ch == ',' and depth == 0:
                parts.append(cur)
                cur = ''
            else:
                cur += ch
    parts.append(cur)
    return parts

KEYCALL = r'(?:phr_\(|T\()\s*("(?:[^"\\]|\\.)*")\s*\)'
def key_of(call):
    m = re.match(r'^(?:phr_\(|T\()\s*("(?:[^"\\]|\\.)*")\s*\)$', call, re.S)
    if not m:
        return None
    return m.group(1)[1:-1].replace('\\"', '"')

def entry_label(entry):
    # -> (표시문구, 대조키|None)
    e = entry.strip()
    k = key_of(e)
    if k is not None:
        return k, k
    m = re.match(r'^("(?:[^"\\]|\\.)*")$', e, re.S)
    if m:
        t = m.group(1)[1:-1].replace('\\"', '"')
        if t == '':
            return mi(), None
        return t, None
    return mi(), None

def balanced(seg, i):
    depth, instr, esc = 0, False, False
    while i < len(seg):
        ch = seg[i]
        if instr:
            if esc:
                esc = False
            elif ch == '\\':
                esc = True
            elif ch == '"':
                instr = False
        else:
            if ch == '"':
                instr = True
            elif ch == '{':
                depth += 1
            elif ch == '}':
                depth -= 1
                if depth == 0:
                    return i
        i += 1
    return len(seg)

def call_args(db, fn):
    out = []
    for mm in re.finditer(r'\b' + fn + r'\(', db):
        i, depth, instr, esc = mm.end(), 1, False, False
        while i < len(db) and depth:
            ch = db[i]
            if instr:
                if esc:
                    esc = False
                elif ch == '\\':
                    esc = True
                elif ch == '"':
                    instr = False
            else:
                if ch == '"':
                    instr = True
                elif ch == '(':
                    depth += 1
                elif ch == ')':
                    depth -= 1
            i += 1
        out.append(db[mm.end():i - 1])
    return out

# ---- 화면 목록 (Scr enum 순서 = 메뉴 순서) ----
types_p = os.path.join(SRC, 'ui', 'kh_ui_types.h')
m = re.search(r'enum Scr \{(.*?)\};', read(types_p), re.S)
screens = [re.sub(r'\s*/\*.*?\*/', '', s).strip() for s in m.group(1).split(',')]
screens = [s for s in screens if s.startswith('S_')]
SCRN = set(screens)

scr_file = {}
scr_dir = os.path.join(SRC, 'ui', 'screens')
for s in screens:
    cand = os.path.join(scr_dir, s[2:].lower() + '.h')
    if os.path.isfile(cand):
        scr_file[s] = cand
for s, f in [('S_GKB', 'set.h'), ('S_KEYS', 'keys.h'), ('S_TOUCH', 'touch.h')]:
    p = os.path.join(scr_dir, f)
    if s not in scr_file and os.path.isfile(p):
        scr_file[s] = p

# ---- CONF/SCREEN id 전체 (kh_ui.h rowids()/pg_leaf()) ----
khui = read(os.path.join(SRC, 'ui', 'kh_ui.h'))
rm = re.search(r'std::vector<int> rowids\(Scr sc\) const \{(.*)', khui, re.S)
rodbody = rm.group(1) if rm else ''
sm = re.search(r'if \(sc == S_SCREEN\) \{', rodbody)
SCREEN_IDS, CONF_IDS = [], []
sbody2 = ''
if sm:
    sstart = sm.end() - 1
    send = balanced(rodbody, sstart)
    sbody2 = rodbody[sstart:send]
    for mm in re.finditer(r'push_back\((\d+)\)', sbody2):
        if int(mm.group(1)) not in SCREEN_IDS:
            SCREEN_IDS.append(int(mm.group(1)))
    rest = rodbody[:sstart] + rodbody[send:]
else:
    rest = rodbody
for mm in re.finditer(r'push_back\((\d+)\)', rest):
    if int(mm.group(1)) not in CONF_IDS:
        CONF_IDS.append(int(mm.group(1)))

def expand_loops(seg, ids):
    for mm in re.finditer(r'for\s*\(\s*int\s+(\w+)\s*=\s*(\d+)\s*;\s*\1\s*(<=|<)\s*(\d+)[^;]*;[^)]*\)\s*\{', seg):
        var, a, op, b = mm.group(1), int(mm.group(2)), mm.group(3), int(mm.group(4))
        hi = b if op == '<=' else b - 1
        end = balanced(seg, mm.end() - 1)
        loopb = seg[mm.end():end]
        for pb in re.finditer(r'push_back\(([^)]+)\)', loopb):
            ex = pb.group(1).strip()
            if ex == var:
                for v in range(a, hi + 1):
                    if v not in ids:
                        ids.append(v)
            else:
                mk = re.match(r'(\d+)\s*\+\s*' + var + r'$', ex)
                if mk:
                    for v in range(int(mk.group(1)) + a, int(mk.group(1)) + hi + 1):
                        if v not in ids:
                            ids.append(v)
expand_loops(rest, CONF_IDS)
expand_loops(sbody2, SCREEN_IDS)
for fn2 in ('pg_leaf', 'pg_rowids'):
    for mm in re.finditer(r'vector<int> ' + fn2 + r'\(.*?\)(.*?)(?=\n    std::vector<int> |\n    void |\n    bool )', khui, re.S):
        for q in re.finditer(r'(?<![\w"])\d+(?![\w"])', mm.group(1)):
            v = int(q.group(0))
            if v < 82 and v not in CONF_IDS:
                CONF_IDS.append(v)
SCREEN_IDS.sort()
CONF_IDS.sort()

# ---- 문자열 표 ----
keys = set()
for ln in read(STRINGS).split('\n'):
    if not ln or ln.startswith('#') or '=' not in ln:
        continue
    keys.add(ln.split('=', 1)[0])
if FAIL_TEST:
    keys.discard('pad_assign')

# ---- 화면별 항목 추출 ----
def ids_global(s):
    return SCREEN_IDS if s == 'S_SCREEN' else CONF_IDS
rows = []  # (screen, label, checkkey|None, kind, cond, src)
for s in screens:
    f = scr_file.get(s)
    if not f:
        rows.append((s, mi(), None, 'pseudo', mi(), mi()))
        continue
    body = read(f)
    rel = os.path.relpath(f, os.path.join(SRC, '..')).replace(os.sep, '/')
    fl = body.find('void Ui::d_')
    ln = body.count('\n', 0, fl) + 1 if fl >= 0 else 1
    ref = '%s:%d' % (rel, ln)
    disp = {}
    for mm in re.finditer(r'id == (\d+) \? (?:std::string\()?' + KEYCALL, body):
        disp[int(mm.group(1))] = mm.group(2)[1:-1].replace('\\"', '"')
    dm2 = re.search(r'void Ui::d_\w+\(Canvas & c\) \{(.*)', body, re.S)
    dbody = dm2.group(1) if dm2 else ''
    if s == 'S_CONF':
        nm = re.search(r'const std::string nm\[\d+\] = \{(.*?)\};', body, re.S)
        ents = split_top(nm.group(1)) if nm else []
        for i in ids_global(s):
            if i < len(ents):
                e = ents[i].strip()
                mc = re.match(r'^std::string\((' + KEYCALL + r')\)\s*\+\s*".*"\s*$', e)
                if mc:
                    base = mc.group(2)[1:-1].replace('\\"', '"')
                    lab, ck = base + '  >', base
                else:
                    first = re.search(KEYCALL, e)
                    if first and not re.match(r'^(?:phr_\(|T\()', e):
                        base = first.group(1)[1:-1].replace('\\"', '"')
                        lab, ck = base, base
                    else:
                        lab, ck = entry_label(e)
            else:
                lab, ck = mi(), None
            if lab == '미추출' and i in disp:
                lab, ck = disp[i], disp[i]
            rows.append((s, lab, ck, 'conf-id%d' % i, mi(), ref))
    elif s == 'S_SCREEN':
        nm = re.search(r'const std::string nm\[\d+\] = \{(.*?)\};', body, re.S)
        ents = split_top(nm.group(1)) if nm else []
        for i in ids_global(s):
            if i < len(ents):
                e = ents[i].strip()
                mc = re.match(r'^std::string\((' + KEYCALL + r')\)\s*\+\s*".*"\s*$', e)
                if mc:
                    base = mc.group(2)[1:-1].replace('\\"', '"')
                    lab, ck = base + '  >', base
                else:
                    lab, ck = entry_label(e)
            else:
                lab, ck = mi(), None
            if lab == '미추출' and i in disp:
                lab, ck = disp[i], disp[i]
            rows.append((s, lab, ck, 'screen-id%d' % i, mi(), ref))
    else:
        vecs = {}
        for mm in re.finditer(r'std::vector<std::string>\s+(\w+)\s*=\s*\{(.*?)\};', dbody, re.S):
            vecs[mm.group(1)] = mm.group(2)
        for mm in re.finditer(r'std::string\s+(\w+)\s*\[(\d+)\]\s*=\s*\{(.*?)\};', dbody, re.S):
            vecs[mm.group(1)] = mm.group(3)
        for mm in re.finditer(r'const char\s*\*\s*(\w+)\s*\[\]\s*=\s*\{(.*?)\};', dbody, re.S):
            vecs[mm.group(1)] = mm.group(2)
        used = set()
        assigned_from = {}
        for mm in re.finditer(r'(\w+)\[[^\]]*\]\s*=\s*(\w+)\s*\[', dbody):
            assigned_from[mm.group(1)] = mm.group(2)
        names_in_calls = set()
        for fn in ('items', 'rowlist', 'choices', 'choicesd', 'pb_read', 'text'):
            for args in call_args(dbody, fn):
                for tok in re.findall(r'[A-Za-z_]\w*', args):
                    names_in_calls.add(tok)
        for v in vecs:
            if v in names_in_calls:
                used.add(v)
        more = True
        while more:
            more = False
            for lhs, rhs in assigned_from.items():
                if (lhs in used or lhs in names_in_calls) and rhs in vecs and rhs not in used:
                    used.add(rhs)
                    more = True
        titles = []
        for mm in re.finditer(r'titlebar\(c,\s*((?:phr_\(|T\().*?\)\s*)\)', dbody):
            titles.append(mm.group(1))
        for mm in re.finditer(r'rbox\(c,[^;]*?,\s*((?:phr_\(|T\().*?\)|"[^"]*")\s*\)', dbody):
            titles.append(mm.group(1))
        n = 0
        seen_title = set()
        for t in titles:
            lab, ck = entry_label(t)
            if lab == '미추출' or lab in seen_title:
                continue
            seen_title.add(lab)
            rows.append((s, lab, ck, 'title', mi(), ref))
            n += 1
        for v in vecs:
            if v not in used:
                continue
            for ent in split_top(vecs[v]):
                e = ent.strip()
                if not e:
                    continue
                mc = re.match(r'^std::string\((' + KEYCALL + r')\)(.*)$', e, re.S)
                if mc:
                    base = mc.group(2)[1:-1].replace('\\"', '"')
                    lab, ck = base, base
                else:
                    lab, ck = entry_label(e)
                if lab == '미추출' or lab.strip() in ('', '  >'):
                    continue
                rows.append((s, lab, ck, 'label', mi(), ref))
                n += 1
        if n == 0:
            rows.append((s, mi(), None, 'label', mi(), ref))

# ---- 나가는/들어오는 경로 ----
outs = {s: [] for s in screens}
for s in screens:
    f = scr_file.get(s)
    if not f:
        continue
    body = read(f)
    for mm in re.finditer(r'static const Scr (\w+)\[(\d+)\] = \{(.*?)\};', body, re.S):
        arr, targets = mm.group(1), re.findall(r'(S_\w+)', mm.group(3))
        if re.search(r'\bgo\(' + arr + r'\b', body):
            for t in targets:
                if t in SCRN and t not in outs[s]:
                    outs[s].append(t)
for s in screens:
    f = scr_file.get(s)
    if not f:
        continue
    body = read(f)
    km = re.search(r'::k_\w+\(UKey k, Act & a\) \{(.*)', body, re.S)
    if not km:
        continue
    kb = km.group(1)
    for mm in re.finditer(r'go\((S_\w+)', kb):
        if mm.group(1) in SCRN and mm.group(1) not in outs[s]:
            outs[s].append(mm.group(1))
    for mm in re.finditer(r'scr = (S_\w+)', kb):
        if mm.group(1) in SCRN and mm.group(1) not in outs[s]:
            outs[s].append(mm.group(1))
ins = {s: [] for s in screens}
for s, ds in outs.items():
    for d in ds:
        if s not in ins[d]:
            ins[d].append(s)

# ---- G 판정 ----
G = {'S_GAME'}
while True:
    add = [s for s in screens if s not in G and ins[s] and all(p in G for p in ins[s])]
    if not add:
        break
    G.update(add)

# ---- 트리 번호 (S_MAIN에서 BFS, 메뉴 순서대로 — 최단 경로가 번호) ----
num_of = {'S_MAIN': '1'}
bfs = deque(['S_MAIN'])
while bfs:
    s = bfs.popleft()
    for i, d in enumerate(outs.get(s, [])):
        if d not in num_of:
            num_of[d] = '%s.%d' % (num_of[s], i + 1)
            bfs.append(d)
nxt = len(num_of) + 1
for s in screens:
    if s not in num_of:
        num_of[s] = str(nxt)
        nxt += 1

# ---- tsv 작성 ----
hdr = ['트리', '화면', '항목', '하는일', '소스', '들어오는길', '나가는길', '조건']
lines = ['\t'.join(hdr)]
by_scr = {}
for r in rows:
    by_scr.setdefault(r[0], []).append(r)
for s in screens:
    items = by_scr.get(s, [])
    base = num_of[s]
    for j, (ss, lab, ck, kind, cond, src) in enumerate(items):
        if s in G:
            no = 'G.%s.%d' % (base, j + 1)
        else:
            no = '%s.%d' % (base, j + 1)
        inl = ','.join(ins.get(s, [])) or mi()
        outl = ','.join(outs.get(s, [])) or mi()
        lines.append('\t'.join([no, s, lab, mi(), src, inl, outl, cond]))
# ---- P 뿌리 (하단 패널: strip 7 + 접힘 탭 2, 소스에서만 추출) — K-060c ----
# strip: src/app/kh_dualpanel.h:23 k_strip (그리기 :305, 터치 :431, 동작 strip_act :398)
# 탭: 같은 파일 :306 리터럴 2개 (터치 :432, 동작 case 3 :447)
po_path = os.path.join(SRC, 'app', 'kh_dualpanel.h')
po_body = read(po_path)
def po_ref(pos):
    return '%s:%d' % ('src/app/kh_dualpanel.h', po_body.count('\n', 0, pos) + 1)
ko = {}
for ln in read(STRINGS).split('\n'):
    if ln and not ln.startswith('#') and '=' in ln:
        kk, vv = ln.split('=', 1)
        if kk not in ko:
            ko[kk] = vv
ms = re.search(r'k_strip\[NSTRIP\]\s*=\s*\{(.*?)\}', po_body, re.S)
if ms:
    for q in re.finditer(r'"((?:[^"\\]|\\.)*)"', ms.group(1)):
        key = q.group(1)
        lab = ko.get(key)
        if lab is None or lab == '':
            lab, ck = mi(), None
        else:
            ck = key
        rows.append(('PANEL_STRIP', lab, ck, 'strip', mi(), po_ref(ms.start())))
for tm in re.finditer(r'L\.tab[KP],\s*phr_\("((?:[^"\\]|\\.)*)"\)', po_body):
    raw = tm.group(1)
    try:
        lab = re.sub(r'\\x([0-9A-Fa-f]{2})', lambda h: chr(int(h.group(1), 16)), raw).encode('latin-1').decode('utf-8')
    except Exception:
        lab = ''
    if not lab:
        lab, ck = mi(), None
    else:
        ck = None
    rows.append(('PANEL_TAB', lab, ck, 'tab', mi(), po_ref(tm.start())))
# ---- O 뿌리 (화면 위 버튼: OVBTN 아이콘 슬롯 6 + 터치 바 12) — K-060c ----
# 슬롯: src/input/kh_kbov.h:23 enum (이름 :167 slot_name, 터치 :183, 그리기 src/ui/kh_kbov_draw.h:17 아이콘)
# 터치 바: src/input/kh_ctlzone.h:53 LABELS (그리기 kh_kbov_draw.h:65)
kbov_path = os.path.join(SRC, 'input', 'kh_kbov.h')
kbov = read(kbov_path)
def kbov_ref(pos):
    return '%s:%d' % ('src/input/kh_kbov.h', kbov.count('\n', 0, pos) + 1)
em = re.search(r'enum \{\s*(OV_\w+ = \d+.*?)\}', kbov)
eorder, epos = [], 0
if em:
    epos = em.start()
    for om in re.finditer(r'(OV_\w+) = (\d+)', em.group(1)):
        eorder.append((int(om.group(2)), om.group(1)))
slot_names = {}
for sm in re.finditer(r'(OV_\w+) \? "(\w+)"', kbov):
    slot_names[sm.group(1)] = sm.group(2)
for num, sym in sorted(eorder):
    lab = slot_names.get(sym, sym[3:].lower())
    rows.append(('OVBTN', lab, None, 'ovslot', mi(), kbov_ref(epos)))
cz_path = os.path.join(SRC, 'input', 'kh_ctlzone.h')
cz = read(cz_path)
def cz_ref(pos):
    return '%s:%d' % ('src/input/kh_ctlzone.h', cz.count('\n', 0, pos) + 1)
lm = re.search(r'LABELS\[NKEYS\]\s*=\s*\{(.*?)\}', cz, re.S)
if lm:
    for ent in split_top(lm.group(1)):
        lab, ck = entry_label(ent.strip())
        if lab == '미추출' or lab.strip() in ('', '  >'):
            continue
        rows.append(('OVBTN', lab, None, 'touchbar', mi(), cz_ref(lm.start())))
# ---- P/O 행 방출 (트리 번호 P.n / O.n, 메뉴 순서대로) ----
pn = {'P': 0, 'O': 0}
for (ss, lab, ck, kind, cond, src) in rows:
    if kind in ('strip', 'tab', 'ovslot', 'touchbar'):
        pre = 'P' if kind in ('strip', 'tab') else 'O'
        pn[pre] += 1
        lines.append('\t'.join(['%s.%d' % (pre, pn[pre]), ss, lab, mi(), src, mi(), mi(), cond]))

text = '\n'.join(lines) + '\n'
with io.open(OUT, 'w', encoding='utf-8', newline='') as f:
    f.write(text)

# ---- 이전 지도와 대조 ----
if os.path.isfile(PREV) and os.path.abspath(PREV) != os.path.abspath(OUT):
    old = read(PREV).split('\n')
    new = text.split('\n')
    import difflib
    d = list(difflib.unified_diff(old, new, 'prev_menu_map.tsv', 'menu_map.tsv', lineterm=''))
    chg = [l for l in d if (l.startswith('+') or l.startswith('-')) and not l.startswith('+++') and not l.startswith('---')]
    print('MAPDIFF changed=%d' % len(chg))
    for l in chg[:80]:
        print(l)
else:
    print('MAPDIFF baseline (이전 지도 없음): rows=%d' % (len(lines) - 1))
print('MIEXTRACT 미추출칸=%d' % MI)

# ---- 문자열 표 대조 (없으면 빌드 실패) ----
miss = []
for (ss, lab, ck, kind, cond, src) in rows:
    if ck is None:
        continue
    if ck not in keys:
        miss.append((ss, lab, src))
if miss:
    print('STRCHECK FAIL missing=%d' % len(miss))
    for ss, m, src in miss[:20]:
        print('  MISSING [%s] %s (%s)' % (ss, m, src))
    sys.exit(1)
nkey = sum(1 for r in rows if r[2] is not None)
print('STRCHECK ok keylabels=%d' % nkey)
