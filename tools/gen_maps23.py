#!/usr/bin/env python3
# tools/gen_maps23.py -- K-060b D: 메뉴지도_3차후.tsv + 번호대응.tsv 생성.
# 입력: K-059 보강 메뉴지도_v2.tsv, docs/menu_map.tsv(자동 생성).
# 메뉴지도_3차후.tsv = v2 + 「3차 후」 칸. 번호대응.tsv = 개선안 1~17 근거를 트리 번호로.
# v2(938행)와 대조해 빠진 항목 수를 남긴다.
import io, os, re, sys

BASE = os.path.dirname(os.path.abspath(__file__))
V2 = sys.argv[1] if len(sys.argv) > 1 else '/mnt/h/RETRO_SET/PC98_PLAYER/work/갈아엎기/재개/K-059/보강/메뉴지도_v2.tsv'
MAP = sys.argv[2] if len(sys.argv) > 2 else os.path.join(BASE, '..', 'docs', 'menu_map.tsv')
OUT3 = sys.argv[3] if len(sys.argv) > 3 else '/mnt/h/RETRO_SET/PC98_PLAYER/work/갈아엎기/재개/K-060/후속/메뉴지도_3차후.tsv'
OUTN = sys.argv[4] if len(sys.argv) > 4 else '/mnt/h/RETRO_SET/PC98_PLAYER/work/갈아엎기/재개/K-060/후속/번호대응.tsv'

def read(p):
    with io.open(p, 'r', encoding='utf-8', errors='replace') as f:
        return f.read().replace('\r\n', '\n')

v2 = read(V2).split('\n')
hdr = v2[0].split('\t')
data = [l.split('\t') for l in v2[1:] if l.strip()]
print('V2 rows=%d cols=%d' % (len(data), len(hdr)))

def col(name):
    return hdr.index(name)

def mark3(row):
    scr = row[col('화면ID')] if len(row) > col('화면ID') else ''
    item = row[col('항목')] if len(row) > col('항목') else ''
    out = row[col('나가는 길')] if len(row) > col('나가는 길') else ''
    if scr.startswith('S_VALS'):
        return '삭제됨(1묶음 #1: S_VALS 제거)'
    if scr.startswith('S_PICK') and 'S_ENT' in out and '□' in out:
        return '변경(#4·1묶음: R3도 실행 방법 화면)'
    if item in ('일본식', '서양식'):
        return '삭제됨(1묶음 #2: 구버전 키)'
    if scr.startswith('S_CONF') and '소리 출력 장치' in item:
        return '변경(#7·1묶음: id 분리 + 전용 C-02/C-03)'
    if item == '기본 장치':
        return '유지(#7 관련 값줄)'
    if 'FPS' in item and scr.startswith('S_CONF'):
        return '삭제(#8: SCREEN-19 한 곳으로)'
    if 'FPS' in item and scr.startswith('S_SCREEN'):
        return '유지(대표 #8)'
    if item in ('버튼 표시', '오버레이 크기', '오버레이 평소 진하기', '패드 연결 시 숨김'):
        return '유지(폴더 6 단일 배치 확인 #10)'
    if '이 작품 설정' in item:
        return '변경(#9: 들어온 길 무관·게임 중 6줄/밖 4줄)'
    if scr.startswith('S_KEYSEQ'):
        return '변경(#11: × 되묻기로 통일)'
    if scr.startswith('S_QUIT'):
        return '변경(#12: 게임 중 2택·게임 밖 확인 없이 종료)'
    if scr.startswith('S_GAME'):
        return '변경(#15: 맨 위에 패드 배정 1줄)'
    if (scr.startswith('S_TPL') or scr.startswith('S_ADD')) and ('실행 방법' in item or '작품 추가' in item or '템플릿' in item):
        return '변경(#16: 템플릿 바로 등록)'
    if scr.startswith('PANEL') or 'strip' in item or item in ('배치', '메뉴', '저장', '불러오기', '속도', '디스크', '위아래'):
        return '변경(#17/G-01/G-03: 준비 중 표시·위아래 분리·탭 해제)'
    if scr.startswith('S_HELP'):
        return '변경(B-02: 여는 길 4개 한 줄 추가)'
    if scr.startswith('S_EDIT') and ('시험' in item or '△' in item):
        return '유지(전용 표시 C-02)'
    if (scr.startswith('S_SCREEN') and item in ('창 배율', '전체화면')) or (scr.startswith('S_CONF') and item in ('글꼴 폴더', 'CPU 코어', '앱 아이콘')):
        return '유지(전용 표시 C-03)'
    return '유지'

hdr3 = hdr + ['3차 후']
out = ['\t'.join(hdr3)]
marks = {}
for row in data:
    m = mark3(row)
    marks[m] = marks.get(m, 0) + 1
    out.append('\t'.join(row + [m]))
with io.open(OUT3, 'w', encoding='utf-8', newline='') as f:
    f.write('\n'.join(out) + '\n')
print('3차후 저장: %s' % OUT3)
for k in sorted(marks):
    print('  %dx %s' % (marks[k], k))

# ---- 자동 지도 읽기 (트리 번호 조회용) ----
mrows = []
for ln in read(MAP).split('\n')[1:]:
    p = ln.split('\t')
    if len(p) >= 3 and p[0].strip():
        mrows.append(p)

def find(keyword):
    keys = keyword.split('|')
    for p in mrows:
        for k in keys:
            if not k:
                continue
            if k == p[2] or k == p[1] or k in p[2]:
                return p[0]
    return '미추출'

corr = [
    ('1', 'A-01', 'S_VALS 화면·훅 제거', '삭제됨(1묶음 적용)', 'K-060 결과·M3_1'),
    ('2', 'A-02·A-03', '죽은 폴더 라벨·구버전 키 138', '삭제됨(1묶음 적용)', 'K-060 결과·M3_1'),
    ('3', 'A-04', 'CONF grp0 분기', '보류(1묶음: uitest 자가검사 전제)', 'K-060 결과'),
    ('4', 'D-03', 'PICK R3 안내와 동작', '(안내줄: 행 없음)', 'pick.h:55'),
    ('5', 'F-01·F-02·F-03', '문구 168개 strings_ko·대시·키', '(표 정비, 지도 행 없음)', 'K-060 결과·M3_5'),
    ('6', 'G-07', 'strip 라벨 번역 키 통일', '(하단 P 참조)', 'dualpanel.h:22'),
    ('7', 'C-01', 'CONF id3 분리(윈도/안드)', '미추출(매크로 KH_SNDLABEL)', 'K-060 결과·M3_7'),
    ('8', 'B-01', 'FPS 표시 SCREEN-19 한 곳', find('FPS 표시'), 'screen.h:19'),
    ('9', 'B-03', '이 작품 설정 6줄/4줄', find('이 작품 설정'), 'extra.h:35'),
    ('10', 'B-04', '버튼 표시·크기·진하기·숨김 폴더', find('버튼 표시'), 'conf.h:grp6'),
    ('11', 'D-01·G-02', '뒤로 규칙 통일·KEYSEQ 되묻기', find('부팅 후 자동 입력'), 'keyseq.h:17'),
    ('12', 'D-02', '끝내기 확인 통일', find('취소'), 'quit.h:3'),
    ('13', 'G-03', '탭 전환 키·잠금 해제', find('PANEL_KB'), 'dualpanel.h:442'),
    ('14', 'G-05·G-06', 'L/R·트랙패드 상수 공유', '(상수 공유, 행 없음)', 'kh_padconst.h'),
    ('15', 'E-01', '게임 중 패드 배정 바로가기', find('pad_assign'), 'game.h:45'),
    ('16', 'E-02', '작품 등록 바로 등록', find('새 실행 방법'), 'tpl.h:22'),
    ('17', 'G-04', '하단 준비 중 표시', find('PANEL_MENU'), 'dualpanel.h:294'),
    ('B-02', 'B-02', '여는 길 4개 유지+도움말', find('help_menu4'), 'help.h:33'),
    ('G-01', 'G-01', '배치 길게→위아래 분리', '(하단 P 참조)', 'dualpanel.h'),
    ('C-02', 'C-02', 'S_EDIT 시험 윈도 전용 유지', '(안내줄: 행 없음)', 'edit.h:62'),
    ('C-03', 'C-03', '윈도/안드 전용 줄 유지', find('창 배율'), 'kh_ui.h:95'),
]
with io.open(OUTN, 'w', encoding='utf-8', newline='') as f:
    f.write('개선안#\t근거\t내용\t트리\t출처\n')
    for c in corr:
        f.write('\t'.join(c) + '\n')
print('번호대응 저장: %s rows=%d' % (OUTN, len(corr)))

# ---- v2와 대조해 빠진 항목 수 ----
def norm(s):
    return s.replace(' ', '').replace('　', '')
def scrnorm(s):
    return s.split('(')[0]
matched = 0
missing_ex = []
miss_scr = {}
for row in data:
    scr = scrnorm(row[col('화면ID')] if len(row) > col('화면ID') else '')
    item = row[col('항목')] if len(row) > col('항목') else ''
    hit = False
    for p in mrows:
        if scrnorm(p[1]) != scr:
            continue
        if norm(item) == norm(p[2]) or (norm(p[2]) and norm(p[2]) in norm(item)) or (norm(item) and norm(item) in norm(p[2])):
            hit = True
            break
    if hit:
        matched += 1
    else:
        miss_scr[scr] = miss_scr.get(scr, 0) + 1
        if len(missing_ex) < 15:
            missing_ex.append('%s %s' % (scr, item[:20]))
print('V2MATCH matched=%d missing=%d (of %d)' % (matched, len(data) - matched, len(data)))
for k in sorted(miss_scr):
    print('  miss %s: %d' % (k, miss_scr[k]))
for m in missing_ex:
    print('  MISSING-EX %s' % m)
