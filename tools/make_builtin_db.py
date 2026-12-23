# 팩의 pack.ini → 앱에 넣는 gamedb_ko.ini. 표시용 칸만(제목·제작사·연도·장르·패치·만든 이·소개) + 이미지 sha1. 파일 이름에서 온 영문 제목은 뺀다.
import re,sys
src,dst=sys.argv[1:3]; o=['; Kyuhachi X built-in database of Korean-patched PC-98 games. Format: docs/EXTRA_DB.md','; Replaced on every app update. Put your own .ini files in a db folder instead; they win over this file.','']
n=0
for s in re.split(r'(?m)^(?=\[game:)',open(src,encoding='utf-8-sig').read())[1:]:
    d=dict(l.split('=',1) for l in s.split('\n') if '=' in l and not l.startswith(('[',';'))); 
    if not d.get('media_img') or not d.get('title'): continue
    n+=1; o.append(s.split('\n',1)[0].strip().replace('[game:x_','[game:ko_'))
    for k in ('title','company','year','genre','patch','patch_by','desc','media_img'):
        v=d.get(k,'').strip()
        if k=='title_en' or not v: continue
        if k=='desc': v=re.sub(r'\s*한글패치 [^.]*(?:\.[^. ][^.]*)*\.?$','',v) if d.get('patch') and len(re.sub(r'\s*한글패치 [^.]*(?:\.[^. ][^.]*)*\.?$','',v))>30 else v
        if k=='desc':   # 팩 관리용 메모는 앱에 안 넣는다
            for p in (r'\s*(?:옛 한글판\. )?버전 표기 [^\n]*$', r'\s*(?:동봉 |외부 )?폰트 [^가-힣]*(?:없음|내장|바탕체|미포함)[^\n]*$', r'\s*내장 \([^)]*\)\.$', r'\s*찌니짱 v0\.7과 별도 판본[^\n]*$', r'\s*(?:CD판으로, FD판|CD판 너부리)[^\n]*병행 수록했다\.$', r'\s*디스크 3장 구성으로, 너부리판과 병행 수록했다\.$', r'\s*(?:Windows|FM Towns)판 한글 번역[^\n]*컨버전\.$', r'\s*상세 줄거리는 아직 확인되지 않았다\.', r', 상세 줄거리는 아직 확인되지 않았다'): v=re.sub(p,'',v)
            v=re.sub(r'\s*한글패치 (?:옛 한글판|역사학자)[^\n]*$','',v)
        if k=='desc': v=re.sub(r'이며,$','이다.',re.sub(r'\s*한글패치$','',v))
        o.append(k+'='+v)
    o+=['lang=ko','']
open(dst,'w',encoding='utf-8',newline='\n').write('\n'.join(o)); print('작품',n,'바이트',len('\n'.join(o).encode()))
