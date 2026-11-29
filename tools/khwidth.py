#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""khwidth.py -- Kyuhachi X 설정 화면 폭 검사기 (빌드 관문, v076i: 칸 바이트 한도 추가)

사용: python3 khwidth.py <src 루트(=워크트리)> [--inject 키=값 ...] [--lang en|ko]
 - 앱과 같은 폭 규칙(ASCII 8px · 그 밖 16px, ov::tw/phr_width)으로 설정 화면의 칸마다 문구 폭을 잰다.
 - 칸 정의는 소스(conf.h·screen.h·set.h·about.h)에서 직접 읽는다: 행 이름 배열 nm[], 개별값 비트 rb[], 선택지 배열, 설명 키.
 - 넘치면 줄마다 「FAIL 언어 칸 키 폭/한도 문구」 를 찍고 종료 코드 1. 0 이면 「넘침 0」.
 - --inject 키=값: 영어 표의 키를 일부러 바꿔 넣는다(양성 대조: 긴 문구를 넣으면 실패해야 함).
검사 범위(한계): 설정 허브·조작·소리·시스템·화면·컨트롤러·터치·마우스·화면 위 버튼·글꼴·터치 작은 창의 행 이름·값 꼬리표·설명·선택지,
 정보·라이선스 줄. 게임 안 대화상자·저장 목록·이름 입력 등 다른 화면과, 실행 중에만 정해지는 문구(저장함 줄·글꼴 파일 이름)는 범위 밖.
"""
import re, sys, os

ROOT = sys.argv[1] if len(sys.argv) > 1 else '.'
INJ = {}
LANGS = ['en', 'ko']
a = sys.argv[2:]
i = 0
while i < len(a):
    if a[i] == '--inject' and i + 1 < len(a):
        k, _, v = a[i + 1].partition('=')
        INJ[k] = v
        i += 2
    elif a[i] == '--lang' and i + 1 < len(a):
        LANGS = [a[i + 1]]
        i += 2
    else:
        i += 1


def P(*p):
    return os.path.join(ROOT, *p)


def rd(path):
    with open(path, 'rb') as f:
        t = f.read().decode('utf-8')
    return t.replace('\r\n', '\n')


# ---------- 폭 규칙 (kh_phrase.h phr_width 와 같음) ----------
def tw(s):
    return sum(8 if ord(c) < 0x80 else 16 for c in s)


def has_hangul(s):
    return any('가' <= c <= '힣' or 'ㄱ' <= c <= 'ㆎ' for c in s)


# ---------- 문구 파일 (kh_phrase.h phr_parse_line 과 같은 규칙) ----------
def unesc_val(s):
    o = []
    i = 0
    while i < len(s):
        if s[i] == '\\' and i + 1 < len(s):
            n = s[i + 1]
            if n == 'n':
                o.append('\n'); i += 2; continue
            if n == '\\':
                o.append('\\'); i += 2; continue
            o.append(s[i]); i += 1; continue
        o.append(s[i]); i += 1
    return ''.join(o)


def parse_line(ln):
    ln = ln.rstrip('\r\n')
    if not ln or ln[0] == '#':
        return None
    k = []
    i = 0
    found = False
    while i < len(ln):
        c = ln[i]
        if c == '\\' and i + 1 < len(ln):
            n = ln[i + 1]
            if n == 'n':
                k.append('\n')
            elif n in '=\\#':
                k.append(n)
            else:
                k.append(c); k.append(n)
            i += 2
            continue
        if c == '=':
            found = True
            break
        k.append(c)
        i += 1
    key = ''.join(k)
    if not found or not key:
        return None
    return key, unesc_val(ln[i + 1:])


def load_tbl(path):
    t = {}
    txt = rd(path)
    if txt.startswith('﻿'):
        txt = txt[1:]
    for ln in txt.split('\n'):
        r = parse_line(ln)
        if r and r[1] != '':
            t[r[0]] = r[1]
    return t


TBL = {'en': load_tbl(P('res', 'strings', 'strings_en.txt')), 'ko': load_tbl(P('res', 'strings', 'strings_ko.txt'))}
for k, v in INJ.items():
    TBL['en'][k] = v


def L(lang, key):
    return TBL[lang].get(key, key)


# ---------- C++ 소스 읽기 ----------
def strip_c(text):
    out = []
    i = 0
    n = len(text)
    instr = False
    while i < n:
        ch = text[i]
        if instr:
            out.append(ch)
            if ch == '\\' and i + 1 < n:
                out.append(text[i + 1]); i += 2; continue
            if ch == '"':
                instr = False
            i += 1
            continue
        if ch == '"':
            instr = True; out.append(ch); i += 1; continue
        if ch == "'" and i + 2 < n and text[i + 2] == "'":   # 'x' 글자 상수
            out.append(text[i:i + 3]); i += 3; continue
        if ch == "'" and i + 3 < n and text[i + 1] == '\\' and text[i + 3] == "'":
            out.append(text[i:i + 4]); i += 4; continue
        if text.startswith('/*', i):
            j = text.find('*/', i + 2)
            i = n if j < 0 else j + 2
            out.append(' ')
            continue
        if text.startswith('//', i):
            j = text.find('\n', i)
            i = n if j < 0 else j
            continue
        out.append(ch)
        i += 1
    return ''.join(out)


def match_brace(text, start):
    """text[start] == '{' → 짝이 되는 '}' 위치"""
    d = 0
    i = start
    n = len(text)
    instr = False
    while i < n:
        c = text[i]
        if instr:
            if c == '\\':
                i += 2; continue
            if c == '"':
                instr = False
        else:
            if c == '"':
                instr = True
            elif c == '{':
                d += 1
            elif c == '}':
                d -= 1
                if d == 0:
                    return i
        i += 1
    return -1


def split_top(body):
    els = []
    cur = []
    d = 0
    instr = False
    i = 0
    while i < len(body):
        c = body[i]
        if instr:
            cur.append(c)
            if c == '\\' and i + 1 < len(body):
                cur.append(body[i + 1]); i += 2; continue
            if c == '"':
                instr = False
            i += 1
            continue
        if c == '"':
            instr = True; cur.append(c)
        elif c in '({[':
            d += 1; cur.append(c)
        elif c in ')}]':
            d -= 1; cur.append(c)
        elif c == ',' and d == 0:
            els.append(''.join(cur).strip()); cur = []
        else:
            cur.append(c)
        i += 1
    last = ''.join(cur).strip()
    if last:
        els.append(last)
    return els


LIT = re.compile(r'"((?:[^"\\]|\\.)*)"')


def dec(s):
    return s.replace('\\n', '\n').replace('\\"', '"').replace('\\\\', '\\').replace('\\t', '\t')


def lits(s):
    return [dec(m) for m in LIT.findall(s)]


def get_array(src, name_re):
    """`... NAME[..] = { ... }` 의 원소 문자열 목록(주석 제거)"""
    m = re.search(name_re + r'\s*\[[^\]]*\]\s*=\s*\{', src)
    if not m:
        return None
    b = src.index('{', m.start())
    e = match_brace(src, b)
    return split_top(src[b + 1:e])


FAILS = []


def fail(lang, cell, key, w, lim, text):
    FAILS.append((lang, cell, key, w, lim, text))


def chk_w(lang, cell, key, text, lim):
    w = tw(text)
    if w > lim:
        fail(lang, cell, key, w, lim, text)


AUTONYM = ('한국어', 'にほんご', '언어 / Language / 言語')


def chk_hangul(lang, cell, key, text, allow=()):
    t_ = text
    for a_ in AUTONYM:
        t_ = t_.replace(a_, '')
    if lang == 'en' and has_hangul(t_) and text.strip() not in allow:
        fail(lang, cell, key, -1, -1, '영어 화면에 한글 남음: ' + text)


# ---------- wrap_words / dkey (kh_ui.h 와 같음) ----------
def wrap_words(s, w):
    out = []
    cur = ''
    for t in s.split(' '):
        if not t:
            continue
        cand = t if not cur else cur + ' ' + t
        if tw(cand) <= w:
            cur = cand
        else:
            if cur:
                out.append(cur); cur = ''
            if tw(t) <= w:
                cur = t
            else:
                for ch in t:
                    if cur and tw(cur + ch) > w:
                        out.append(cur); cur = ''
                    cur += ch
    if cur:
        out.append(cur)
    return out


def dkey(s):
    # {SEL}{로} {SEL} {○} {□} {△} {×} → 키 이름(최대 5글자 가정: Enter)
    s = s.replace('{SEL}{로}', 'Enter').replace('{SEL}', 'Enter')
    for y in ('○', '□', '△', '×'):
        s = s.replace('{' + y + '}', 'Enter')
    return s


def row_budget(lang, has_dot):
    """행 이름(●·이름) 이 쓸 수 있는 폭 = 목록 칸(40..296) − 오른쪽 정렬 꼬리표 − 간격 16"""
    tg = {k: tw(L(lang, k)) for k in ('출하값', '전역', '이 작품')}
    tg['예외'] = tw(L(lang, '예외')) + 8
    gap = 16
    if has_dot:
        return 256 - gap - tg['이 작품'] - 24, tg
    return 256 - gap - max(tg['출하값'], tg['전역'], tg['예외']), tg


# ============================================================ conf.h
conf = strip_c(rd(P('src', 'ui', 'screens', 'conf.h')))
scrh = strip_c(rd(P('src', 'ui', 'screens', 'screen.h')))
seth = strip_c(rd(P('src', 'ui', 'screens', 'set.h')))
abouth = strip_c(rd(P('src', 'ui', 'screens', 'about.h')))
draw = rd(P('src', 'ui', 'kh_draw.h'))
SNDL = lits(' '.join(re.findall(r'#define KH_SNDLABEL\s+([^\n]*)', draw)))


def nm_variants(elem):
    """행 이름 원소 → [(키, 접미)]"""
    if elem.strip() == 'KH_SNDLABEL':
        return [(k, '') for k in SNDL]
    suffix = '  >' if '"  >"' in elem else ''
    ks = [x for x in lits(elem) if x not in ('  >', '')]
    return [(k, suffix) for k in ks]


def rb_nonzero(elem):
    e = elem.replace(' ', '')
    return e not in ('0u', '0')


def check_rows(lang, scr, nm_elems, rb_elems, skip_tag_ids, extra_suffix=None, only=None):
    for idx, el in enumerate(nm_elems):
        if idx >= len(rb_elems):
            break
        vs = nm_variants(el)
        if not vs:
            continue
        dot = rb_nonzero(rb_elems[idx])
        notag = idx in skip_tag_ids
        for key, suf in vs:
            names = [L(lang, key) + suf]
            if extra_suffix and idx in extra_suffix:
                names = [L(lang, key) + L(lang, s) for s in extra_suffix[idx]]
            for nm in names:
                chk_hangul(lang, scr + ' 행 이름', key, nm)
                if notag:
                    chk_w(lang, scr + ' 행 이름(꼬리표 없음)', key, nm, 244)
                else:
                    bud, tg = row_budget(lang, dot)
                    chk_w(lang, scr + ' 행 이름+꼬리표(' + ('●이 작품' if dot else '전역/출하값/예외') + ')', key, nm, bud)
                    if dot:   # ● 없는 값 줄 꼬리표(전역·출하값·예외)도 같은 행에 붙을 수 있음
                        bud2, _ = row_budget(lang, False)
                        chk_w(lang, scr + ' 행 이름+꼬리표(전역/출하값/예외)', key, nm, bud2)


def choice_arrays(src, x_default, skip_names=('dd', 'fd')):
    res = []
    for m in re.finditer(r'(?:static\s+)?const\s+char\s*\*\s*(?:const\s*)?(\w+)\s*\[[^\]]*\]\s*=\s*\{', src):
        name = m.group(1)
        if name in skip_names:
            continue
        b = src.index('{', m.start())
        e = match_brace(src, b)
        els = split_top(src[b + 1:e])
        items = []
        ok = True
        for el in els:
            ls = lits(el)
            if len(ls) != 1:
                ok = False; break
            items.append((ls[0], el.strip().startswith('"')))
        if not ok or not items:
            continue
        x = 296 if name == 'a_' else x_default
        res.append((name, items, x))
    return res


def check_choices(lang, scr, src, x_default):
    for name, items, x in choice_arrays(src, x_default):
        vals = [L(lang, key) for key, raw in items]
        # 설명 문구 배열(길이가 긴 것)은 건너뜀
        if any(len(v) > 40 for v in vals):
            continue
        n = len(vals)
        tot = sum(tw(v) + 16 for v in vals)
        sw = sum(tw(v) for v in vals)
        tight = (x + tot - 8 > 632)
        pad, gap = (4, 2) if tight else (8, 8)
        room = 632 - x - n * pad - (n - 1) * gap + pad // 2
        if tight and sw > room > 0:
            fail(lang, scr + ' 선택지(잘림)', name + ':' + '/'.join(k for k, _ in items), sw, room, ' | '.join(vals))
        for (key, raw), v in zip(items, vals):
            if lang == 'en' and has_hangul(v.replace('한국어', '').replace('にほんご', '')) and raw:
                fail(lang, scr + ' 선택지', key, -1, -1, '영어 화면에 한글 남음: ' + v)


def check_desc(lang, cell, key, text, maxl, prefix=''):
    t = dkey(prefix + text)
    chk_hangul(lang, cell, key, text)
    ls = wrap_words(t, 560)
    if len(ls) > maxl:
        fail(lang, cell + ('(개별값 머리말 포함)' if prefix else ''), key, tw(t), 560 * maxl, t)


for lang in LANGS:
    # ---- 행 이름·꼬리표 (conf.h)
    nm = get_array(conf, r'const\s+std::string\s+nm')
    rb = get_array(conf, r'static\s+const\s+unsigned(?:\s+long\s+long)?\s+rb')
    skip = {0, 37, 51, 61} | set(range(38, 48))
    extra = {54: [' (키보드 모드)', ' (키보드+마우스 모드)']}
    # 54 행 이름 = 방향 입력 + 접미(키보드 모드 / 키보드+마우스 모드) — 접미를 이름 뒤에 붙여 잰다
    if nm:
        el54 = nm[54]
        k54 = nm_variants(el54)[0][0]
        pre = []
        check_rows(lang, '설정', nm, rb, skip)
        for suf in (' (키보드 모드)', ' (키보드+마우스 모드)'):
            full = L(lang, k54) + L(lang, suf)
            bud, _ = row_budget(lang, rb_nonzero(rb[54]))
            chk_w(lang, '설정 행 이름+꼬리표(방향 입력+모드)', k54 + suf, full, bud)
            bud2, _ = row_budget(lang, False)
            chk_w(lang, '설정 행 이름+꼬리표(방향 입력+모드, 꼬리표만)', k54 + suf, full, bud2)
    else:
        fail(lang, '설정', 'nm[]', -1, -1, 'conf.h 에서 행 이름 배열을 못 찾음')

    # ---- 터치 작은 창 (tmini)
    m = re.search(r'const\s+char\s*\*\s*nm_\s*=\s*id_\s*==\s*52[^;]*;', conf)
    if m:
        for k in lits(m.group(0)):
            chk_hangul(lang, '터치 작은 창 행 이름', k, L(lang, k))
            chk_w(lang, '터치 작은 창 행 이름', k, L(lang, k), 128)

    # ---- 선택지 (conf.h 는 x=344, 터치 작은 창 a_ 배열은 x=296)
    check_choices(lang, '설정', conf, 344)

    # ---- 설명
    ds = conf.index('const std::string\n') if False else conf.find('std::string dt = dkey(')
    de = conf.find('if (rs == 18) { static const char * const ce')
    region = conf[ds:de]
    dd_els = []
    for m in re.finditer(r'static\s+const\s+char\s*\*\s*dd\[\]\s*=\s*\{', conf):
        b = conf.index('{', m.start()); e = match_brace(conf, b)
        dd_els += lits(conf[b:e])
    fd = get_array(conf, r'static\s+const\s+char\s*\*\s*const\s+fd')
    fd_l = []
    if fd:
        for el in fd:
            fd_l += lits(el)
    descs = []
    for l_ in lits(region) + dd_els + fd_l:
        if l_.startswith('desc_') or l_.endswith('_help') or (len(l_) >= 14 and ' ' in l_) or l_ in ('set_d4',):
            if l_ in ('indiv_help',) or l_.startswith('↑↓'):
                continue
            descs.append(l_)
    seen = set()
    pref = L(lang, 'indiv_pre') + '  ·  '
    for k in descs:
        if k in seen:
            continue
        seen.add(k)
        t = L(lang, k)
        check_desc(lang, '설정 설명 상자(2줄)', k, t, 2)
        check_desc(lang, '설정 설명 상자(2줄)', k, t, 2, pref)
    # 배속 속도(CPU) 줄: 단계 환산을 뒤에 붙임
    for q in range(4):
        base = L(lang, 'desc_cpuspd') + '  ·  ' + L(lang, 'cpu_eq%d' % q)
        check_desc(lang, '설정 설명 상자(2줄)', 'desc_cpuspd+cpu_eq%d' % q, base, 2)
        check_desc(lang, '설정 설명 상자(2줄)', 'desc_cpuspd+cpu_eq%d' % q, base, 2, pref)
    # 예외 N작품 줄 / 글꼴 지금 적용 줄 (한 줄, 270px)
    ex = L(lang, '예외') + ' 9' + L(lang, '작품: 이 줄 값을 따로 씀')
    chk_w(lang, '설정 예외 안내 줄(270)', '예외 N작품', ex, 270)
    for src in ('fsrc_ent', 'fsrc_lang', 'fsrc_sys'):
        line = L(lang, 'font_now') + ' kyuhachi_font (' + L(lang, src) + ')'
        chk_w(lang, '글꼴 지금 적용 줄(270, 기본 글꼴 이름)', 'font_now+' + src, line, 270)
    for key in ('indiv_has',):
        chk_w(lang, '화면 하단 한 줄(592)', key, L(lang, key), 592)

    # ---- 화면 페이지 (screen.h)
    nm2 = get_array(scrh, r'const\s+std::string\s+nm')
    rb2 = get_array(scrh, r'static\s+const\s+unsigned(?:\s+long\s+long)?\s+rb')
    if nm2 and rb2:
        check_rows(lang, '화면', nm2, rb2, {0, 12, 15})
    else:
        fail(lang, '화면', 'nm[]', -1, -1, 'screen.h 에서 행 이름 배열을 못 찾음')
    check_choices(lang, '화면', scrh, 344)
    ss = scrh.find('const std::string dtx =')
    se = scrh.find('wrap_words(dtx')
    sregion = scrh[ss:se]
    sdd = []
    for m in re.finditer(r'static\s+const\s+char\s*\*\s*dd\[\]\s*=\s*\{', scrh):
        b = scrh.index('{', m.start()); e = match_brace(scrh, b)
        sdd += lits(scrh[b:e])
    seen = set()
    for l_ in lits(sregion) + sdd:
        if not (l_.startswith('desc_') or l_ in ('set_d4', 'scr_allglobal_off') or (len(l_) >= 14 and ' ' in l_)):
            continue
        if l_ in seen:
            continue
        seen.add(l_)
        check_desc(lang, '화면 설명 상자(3줄)', l_, L(lang, l_), 3)
    chk_w(lang, '화면 하단 한 줄(592)', '예외 N작품', ex, 592)

    # ---- 허브 (set.h)
    hub = [x for x in lits(re.search(r'std::vector<std::string>\s+m\s*=\s*\{[^}]*\}', seth).group(0))]
    hub += lits(re.search(r'm\.push_back\(T\("조작 안내"\)\);\s*m\.push_back\(T\("정보·라이선스"\)\);', seth).group(0))
    for k in hub:
        chk_hangul(lang, '허브 행 이름', k, L(lang, k))
        chk_w(lang, '허브 행 이름', k, L(lang, k), 244)
    sysd = [x for x in lits(seth) if x.startswith('시스템: ')]
    extra_wk = [x for x in lits(seth) if x.startswith('이 작품만')]
    hubd = ['set_d0', 'set_d1', 'set_d2'] + sysd + [x for x in lits(seth) if x in ('조작 방법 안내를 봅니다.', '버전·라이선스를 봅니다.')]
    for k in hubd:
        t = L(lang, k)
        check_desc(lang, '허브 설명 상자(2줄)', k, t, 2)
    for k in ['set_d0', 'set_d1', 'set_d2'] + sysd:   # 「이 작품 설정」 에서는 설명 뒤에 한 줄이 더 붙어 합이 2줄
        for e_ in extra_wk:
            rows = wrap_words(dkey(L(lang, k)), 560) + wrap_words(dkey(L(lang, e_)), 560)
            if len(rows) > 2:
                fail(lang, '허브 설명 상자(이 작품 설정, 합 2줄)', k, -1, -1, ' / '.join(rows))

    # ---- 정보·라이선스 (about.h): 줄마다 phr_ 를 거치는지(영어에 한글 남는지)
    la = get_array(abouth, r'const\s+char\s*\*\s*L')
    if la:
        for idx, el in enumerate(la):
            ls = lits(el)
            if not ls:
                continue
            if idx == 0:
                continue   # 프로그램 이름(큐하치)
            if el.strip().startswith('phr_('):
                t = L(lang, ls[0])
            else:
                t = ''.join(ls)   # phr_ 를 안 거치는 문자열
                if lang == 'en' and has_hangul(t):
                    fail(lang, '정보 줄(번역 안 거침)', t.strip()[:40], -1, -1, '영어 화면에 한글 남음(phr_ 없음): ' + t)
            chk_hangul(lang, '정보 줄', ls[0][:40], t)
            # 상자(576px) 밖은 단어 단위로 접힘 — 줄 수만 3줄 이하인지
            w = wrap_words(t, 576) if tw(t) > 576 else [t]
            if len(w) > 2:
                fail(lang, '정보 줄(3줄 이상)', ls[0][:40], tw(t), 576 * 2, t)

    # ---- 상자 제목 (rbox title: tw+8 <= w-16)
    for key in ('동작 환경 설정', '인포메이션', '선택지', 'set_title', '이 작품 설정', '소리/패드/배속 설정', '조작', '소리', '시스템', '컨트롤러', '터치', '화면 위 버튼', '성능', '글꼴 설정', '배속', '표시', '마우스', '화면'):
        t = L(lang, key)
        chk_w(lang, '상자 제목(288폭 상자)', key, t, 288 - 16 - 8)
        chk_hangul(lang, '상자 제목', key, t)

# ---------- 기타 설명 키 전수 (desc_* · *_help): 칸을 따로 정의하지 않은 설명도 3줄(560px) 안인지 ----------
for lang in LANGS:
    covered = set()
    for k, v in TBL[lang].items():
        if (k.startswith("desc_") or k.endswith("_help")) and "\n" not in v:
            t = dkey(v)
            if len(wrap_words(t, 560)) > 3:
                fail(lang, "기타 설명 키(3줄 한도)", k, tw(t), 1680, t)

# ---------- 문구 칸 바이트 한도 (kh_phrase.h phr_: 칸 = strlen(키)+1+240 바이트, 값이 더 길면 끝이 말없이 잘림 — v076h 한국어 desc_preset 사건) ----------
for lang in LANGS:
    for k, v in TBL[lang].items():
        if v == k:
            continue
        lim = len(k.encode('utf-8')) + 240
        n = len(v.encode('utf-8'))
        if n > lim:
            fail(lang, '문구 칸 바이트 한도(키+240)', k, n, lim, v)

# ---------- 결과 ----------
FAILS.sort(key=lambda f: (f[0], f[1], f[2]))
out = []
for lang, cell, key, w, lim, text in FAILS:
    t = text.replace('\n', '\\n')
    out.append('FAIL %s | %s | %s | %s/%s px | %s' % (lang, cell, key, w, lim, t[:200]))
print('khwidth: 언어 %s · 검사한 칸 종류: 행 이름/꼬리표·선택지·설명·허브·정보·제목' % ','.join(LANGS))
for l_ in out:
    print(l_)
print('khwidth: 넘침 %d건' % len(FAILS))
sys.exit(1 if FAILS else 0)
