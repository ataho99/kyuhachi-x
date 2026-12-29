#!/usr/bin/env python3
# Copyright (C) 2026 the Kyuhachi team. GPL-2.0-or-later, like the program. The fonts it writes keep the SIL OFL 1.1 of their sources.
"""Build the default Korean game fonts of Kyuhachi X from free sources (SIL OFL 1.1).
  kyuhachi_font.bmp     Hangul: Tangba 16, 97 of them redrawn so they stay readable when a game draws text twice; the rest: GNU Unifont
  kr_tangba_bold.bmp    Hangul and Latin: Tangba 16 and Tangba Mono 16 made bolder; the rest: GNU Unifont
usage: make_fonts.py <Tangba16.woff2> <TangbaMono16.woff2> <UnifontExMono-16.bdf> <output folder>      (needs Pillow)
  Tangba: https://github.com/MonadABXY/tangba-font     UnifontExMono-16.bdf: contrib/fonts of DOSBox-X
The lines, blocks, card suits, control codes and the 98 half-width Hangul (rows 10 and 11) are drawn by this program.
Sheet: anex86 BMP, 2048 x 2048, 1 bit. Row k, cell b is at x = k * 16, y = b * 16; half-width code c is at x = c * 8, y = 0."""
import os, sys, unicodedata as U
from PIL import Image, ImageDraw, ImageFont
if len(sys.argv) != 5: sys.exit(__doc__)

# ---- sources
def bdf(p):
    G={}; enc=None; r=None; asc=14
    for l in open(p,encoding='latin1'):
        if l.startswith('FONT_ASCENT'): asc=int(l.split()[1])
        elif l.startswith('ENCODING'): enc=int(l.split()[1])
        elif l.startswith('BBX'): bb=list(map(int,l.split()[1:]))
        elif l.startswith('BITMAP'): r=[]
        elif l.startswith('ENDCHAR'):
            w,h,x0,y0=bb; o=[0]*16; n=(w+7)//8*8
            for i,v in enumerate(r):
                v>>=n-w; y=asc-(y0+h)+i; s=16-w-x0
                if 0<=y<16: o[y]=(v<<s if s>=0 else v>>-s)&0xffff
            G[enc]=tuple(o); r=None
        elif r is not None: r.append(int(l,16) if l.strip() else 0)
    return G
UNI=bdf(sys.argv[3])
kc=lambda k,b: bytes([k+0xa0,b+0x80]).decode('euc_kr')   # rows 16-40 hold the 2350 Hangul in KS X 1001 order
HG=[(k,b) for k in range(16,41) for b in range(0x21,0x7f)]
def tangba(p):
    f=ImageFont.truetype(p,16); ims=[]
    for t in HG: im=Image.new('1',(32,32),0); ImageDraw.Draw(im).text((8,8),kc(*t),font=f,fill=1); ims.append(im)
    B=[im.getbbox() for im in ims]; l,t,r,b=(f_(x[i] for x in B) for i,f_ in enumerate((min,min,max,max))); ox,oy=l-(16-r+l)//2,t-(16-b+t)//2
    return {k:tuple(sum((im.getpixel((ox+x,oy+y))!=0)<<(15-x) for x in range(16)) for y in range(16)) for k,im in zip(HG,ims)}
def mono(p):
    f=ImageFont.truetype(p,16); D={}
    for c in range(0x21,0x7f): im=Image.new('1',(16,24),0); ImageDraw.Draw(im).text((0,0),chr(c),font=f,fill=1); D[c]=[sum(0x80>>x for x in range(8) if im.getpixel((x,y))) for y in range(16)]
    return D
bold=lambda w,m: w|((w<<1)&~w&~(w>>1)&m)   # one dot to the left, but never into the gap next to another stroke
runs=lambda w: bin(w&~(w<<1)).count('1')

# ---- cells drawn here: half-width Hangul (jamo as strokes), box lines (from their Unicode names), blocks and symbols
def pts(P,x0,y0,w,h,S):
    if isinstance(P,tuple):   # ㅇ · ㅎ: 고리는 점으로(모서리만 비움)
        P,t=P; pts(P,x0,y0,w,h,S); a=y0+(int(t*(h-1)+.5)); b=y0+h-1; S.update({(x,y) for x in range(x0+1,x0+w-1) for y in (a,b)}|{(x,y) for y in range(a+1,b) for x in (x0,x0+w-1)}); return
    for L in P:
        for (ax,ay),(bx,by) in zip(L,L[1:]):
            X0,Y0,X1,Y1=[int(v+.5) for v in (x0+ax*(w-1),y0+ay*(h-1),x0+bx*(w-1),y0+by*(h-1))]; n=max(abs(X1-X0),abs(Y1-Y0),1)
            for i in range(n+1): S.add((int(X0+(X1-X0)*i/n+.5),int(Y0+(Y1-Y0)*i/n+.5)))
ring=lambda t:[[(.34,t),(.67,t)],[(.34,1),(.67,1)],[(0,t+(1-t)*.3),(0,1-(1-t)*.3)],[(1,t+(1-t)*.3),(1,1-(1-t)*.3)]]
JA={'ㄱ':[[(0,0),(1,0),(1,1)]],'ㄴ':[[(0,0),(0,1),(1,1)]],'ㄷ':[[(1,0),(0,0),(0,1),(1,1)]],'ㄹ':[[(0,0),(1,0),(1,.5),(0,.5),(0,1),(1,1)]],'ㅁ':[[(0,0),(1,0),(1,1),(0,1),(0,0)]],
'ㅂ':[[(0,0),(0,1),(1,1),(1,0)],[(0,.5),(1,.5)]],'ㅅ':[[(.5,0),(.5,.35),(0,1)],[(.5,.35),(1,1)]],'ㅇ':([],0),'ㅈ':[[(0,0),(1,0)],[(.5,0),(.5,.4),(0,1)],[(.5,.4),(1,1)]],
'ㅊ':[[(.5,0),(.5,.5),(0,1)],[(0,.28),(1,.28)],[(.5,.5),(1,1)]],'ㅋ':[[(0,0),(1,0),(1,1)],[(0,.5),(1,.5)]],'ㅌ':[[(1,0),(0,0),(0,1),(1,1)],[(0,.5),(1,.5)]],'ㅍ':[[(0,0),(1,0)],[(0,1),(1,1)],[(.25,0),(.25,1)],[(.75,0),(.75,1)]],'ㅎ':([[(.5,0),(.5,.1)],[(0,.22),(1,.22)]],.45)}
CH='ㄱㄲㄴㄷㄸㄹㅁㅂㅃㅅㅆㅇㅈㅉㅊㅋㅌㅍㅎ'; JU='ㅏㅐㅑㅒㅓㅔㅕㅖㅗㅘㅙㅚㅛㅜㅝㅞㅟㅠㅡㅢㅣ'; JO=' ㄱㄲㄳㄴㄵㄶㄷㄹㄺㄻㄼㄽㄾㄿㅀㅁㅂㅄㅅㅆㅇㅈㅊㅋㅌㅍㅎ'
def half(c):
    n=ord(c)-0xac00; i,v,f=CH[n//588],JU[n//28%21],JO[n%28]; S=set(); V=lambda x,a,b:[S.add((x,y)) for y in range(a,b+1)]; H=lambda y,a,b:[S.add((x,y)) for x in range(a,b+1)]
    t,b=(1,8) if f!=' ' else (1,14)
    if v in 'ㅏㅑㅓㅕㅣㅐㅔ':
        two=v in 'ㅐㅔ'; P5=i=='ㅍ'; w=5 if P5 else 3 if two or v in 'ㅓㅕ' else 4; ih=7 if f!=' ' else 10; y0=1 if f!=' ' else 2; m=y0+ih//2
        J=JA[i] if i not in 'ㄱㅋ' or f!=' ' else [[(0,0),(1,0),(1,.4),(0,1)]]+([[(0,.4),(1,.4)]] if i=='ㅋ' else []); pts(J,0,y0,w,ih,S)
        if v=='ㅏ': V(5+P5,t,b); S.add((6+P5,m))
        if v=='ㅑ': V(5,t,b); S.update({(6,m-1),(6,m+1)})
        if v=='ㅓ': V(6,t,b); S.update({(4,m),(5,m)})
        if v=='ㅕ': V(6,t,b); [S.update({(4,y),(5,y)}) for y in (m-1,m+1)]
        if v=='ㅣ': V(6,t,b)
        if v=='ㅐ': V(4,t,b); V(6,t,b); S.add((5,m))
        if v=='ㅔ': V(4,t,b); V(6,t,b); S.add((3,m))
    elif v in 'ㅝㅟ':
        h=4 if f!=' ' else 5; pts(JA[i],0,1,4,h,S); y=h+2; H(y,0,4); V(2,y,y+2 if f!=' ' else y+5); V(6,1,b if f!=' ' else 14)
        if v=='ㅝ': q=y+2; S.update({(4,q),(5,q)})
    else:
        F=f!=' '; h=5 if F else 7; pts(JA[i],1,1,5,h,S); y={'ㅗ':h+3,'ㅛ':h+3,'ㅜ':h+2,'ㅡ':h+2}[v] if F else {'ㅗ':12,'ㅛ':12,'ㅜ':10,'ㅡ':11}[v]; H(y,0,6)
        if v=='ㅗ': V(3,h+1 if F else y-3,y)
        if v=='ㅛ': V(2,y-3,y); V(4,y-3,y)
        if v=='ㅜ': V(3,y,y+(1 if F else 4))
    if f!=' ': pts(JA[f],1,10,6 if v not in 'ㅗㅛㅜㅡ' else 5,5,S)
    return tuple(sum(0x8000>>x for x in range(8) if (x,y) in S) for y in range(16))
HL={(10,0x26):'가거게그기',(10,0x30):'나노니닌',(10,0x38):'다담댜데드들디',(10,0x44):'라랙러레로루르리릿',(10,0x50):'마맨머메모무미',(10,0x5a):'바발버베보뵤브블비빙',(10,0x6a):'사서소솔스슬시신실숭',(10,0x78):'아안알앤어에엘',(11,0x26):'온올우울웃워이인임원오',(11,0x33):'져즈진',(11,0x3b):'츠치',(11,0x3f):'카케콜쿠퀵크키',(11,0x48):'타터테템토트',(11,0x50):'팡포푸프플피핑',(11,0x5a):'헌헤후'}
FULL={(k,b+i):half(c) for (k,b),T in HL.items() for i,c in enumerate(T)}; HC={(k,b+i):c for (k,b),T in HL.items() for i,c in enumerate(T)}
def box(u):
    n=U.name(chr(u))[13:].split(); D={}
    if 'DASH' in n:
        g=[(0,1,2,3,5,6,7,8,10,11,12,13),(0,1,2,4,5,6,8,9,10,12,13,14)][n[1]=='QUADRUPLE']; hv=n[0]=='HEAVY'; S={(a,7) for a in g}|({(a,8) for a in g} if hv else set())
        if 'VERTICAL' in n: S={(8,a) for a in g}|({(7,a) for a in g} if hv else set())
        return tuple(sum(0x8000>>x for x in range(16) if (x,y) in S) for y in range(16))
    ex=lambda w:{'VERTICAL':['UP','DOWN'],'HORIZONTAL':['LEFT','RIGHT']}.get(w,[w])
    if n[0] in ('LIGHT','HEAVY'): [D.__setitem__(d,n[0]) for w in n[1:] if w!='AND' for d in ex(w)]
    else:
        q=[]
        for w in n:
            if w in ('LIGHT','HEAVY'): [D.__setitem__(d,w) for d in q]; q=[]
            elif w!='AND': q+=ex(w)
    S=set(); vh='HEAVY' in (D.get('UP'),D.get('DOWN')); hh='HEAVY' in (D.get('LEFT'),D.get('RIGHT'))
    for d,w in D.items():
        r=(7,8) if w=='HEAVY' else (7,) if d in('LEFT','RIGHT') else (8,)
        rg={'LEFT':range(0,9),'RIGHT':range(7 if vh else 8,16),'UP':range(0,9 if hh else 8),'DOWN':range(7,16)}[d]
        S|={(a,k) if d in('LEFT','RIGHT') else (k,a) for a in rg for k in r}
    return tuple(sum(0x8000>>x for x in range(16) if (x,y) in S) for y in range(16))
for i in range(76): FULL[(12,0x24+i)]=box(0x2500+i)
A=lambda s:[sum(0x80>>i for i,c in enumerate(r.ljust(8)[:8]) if c=='#') for r in (s.split('|')+['']*16)[:16]]
L=lambda P:[sum(0x80>>x for x in range(8) if (x,y) in P) for y in range(16)]
ANK={}
for i in range(8): ANK[0x80+i]=[255 if y>=14-2*i else 0 for y in range(16)]
for i in range(7): ANK[0x88+i]=[(0xff00>>(i+1))&255]*16
hz=lambda a,b,y=8:{(x,y) for x in range(a,b+1)}; vt=lambda a,b,x=4:{(x,y) for y in range(a,b+1)}
for c,P in {0x8f:hz(0,7)|vt(0,15),0x90:hz(0,7)|vt(0,8),0x91:hz(0,7)|vt(8,15),0x92:hz(0,4)|vt(0,15),0x93:hz(4,7)|vt(0,15),0x94:hz(0,7,0),0x95:hz(0,7),0x96:vt(0,15),0x97:vt(0,15,7),0x98:hz(4,7)|vt(8,15),0x99:hz(0,4)|vt(8,15),0x9a:hz(4,7)|vt(0,8),0x9b:hz(0,4)|vt(0,8),
 0x9c:{(7,8),(6,8),(5,9),(5,10),(4,11)}|vt(11,15),0x9d:{(0,8),(1,8),(2,8),(3,9),(3,10)}|vt(11,15),0x9e:vt(0,5)|{(5,6),(5,7),(6,8),(7,8)},0x9f:vt(0,5)|{(3,6),(3,7),(2,8),(1,8),(0,8)},
 0xe0:hz(0,7,5)|hz(0,7,11),0xe1:vt(0,15)|hz(4,7,5)|hz(4,7,11),0xe2:vt(0,15)|hz(0,7,5)|hz(0,7,11),0xe3:vt(0,15)|hz(0,4,5)|hz(0,4,11)}.items(): ANK[c]=L(P)
for y in range(16):
    k=y//2+1
    for c,v in ((0xe4,(1<<k)-1),(0xe5,(0xff00>>k)&255),(0xe6,(1<<(9-k))-1),(0xe7,(0xff00>>(9-k))&255)): ANK.setdefault(c,[]).append(v)
    ANK.setdefault(0xee,[]).append(0x80>>(7-y//2)); ANK.setdefault(0xef,[]).append(0x80>>(y//2)); ANK.setdefault(0xf0,[]).append((0x80>>(7-y//2))|(0x80>>(y//2)))
Z='|'
ANK[0xe8]=A(Z*2+'   #|   #|  ###|  ###| #####|#######|#######|#######|## # ##|   #|  ###| #####'); ANK[0xe9]=A(Z*3+' ## ##|#######|#######|#######|#######| #####| #####|  ###|  ###|   #|   #')
ANK[0xea]=A(Z*2+'   #|   #|  ###|  ###| #####|#######|#######| #####|  ###|  ###|   #|   #'); ANK[0xeb]=A(Z*2+'  ###|  ###|  ###|   #|## # ##|#######|#######|## # ##|   #|   #|  ###| #####')
ANK[0xec]=A(Z*4+'  ###| #####|#######|#######|#######|#######|#######| #####|  ###'); ANK[0xed]=A(Z*4+'  ###| #   #|#     #|#     #|#     #|#     #|#     #| #   #|  ###')
ANK[0xf1]=A(Z*2+'#######|#  #  #|#  #  #|#  #  #|#  #  #|#######|#     #|#     #|#     #|#     #|#     #|#    ##'); ANK[0xf2]=A(Z*2+' #|  #####| #  #|#   #| ######| #  #| #  #| #  #|#######|    #|    #|    #')
ANK[0xf3]=A(Z*2+' ######| #    #| #    #| ######| #    #| #    #| ######| #    #| #    #| #    #|#     #|#    ##'); ANK[0xf4]=A(Z*3+' ######| #    #| #    #| #    #| ######| #    #| #    #| #    #| ######')
ANK[0xf5]=A(Z*2+'     #|### ###|# #  #|# # ###|###  #|# # ####|# #   #|# # ####|###   #|  # # #|     ##|    ##'); ANK[0xf6]=A(Z*2+'  # #|  # #| #   #| #   #|#     #| #####|  #  #|  #  #|  #  #| #   #| #   #|#   ##')
ANK[0xf7]=A(Z*2+'  ## #| ##  #|  #  #|####### |  ## ##| ### # #| # ## #|# #  ##|# #  #|  #  #|  # #|  ##'); ANK[0xfc]=[0]*4+[0x80>>(y) for y in range(8)]+[0]*4
SM={'S':'###|#|###|  #|###','H':'# #|# #|###|# #|# #','X':'# #|# #| #|# #|# #','E':'###|#|##|#|###','T':'###| #| #| #| #','Q':'###|# #|# #|###|  #','A':' #|# #|###|# #|# #','K':'# #|# #|##|# #|# #','B':'##|# #|##|# #|##','L':'#|#|#|#|###','F':'###|#|##|#|#','V':'# #|# #|# #|# #| #','C':'###|#|#|#|###','R':'##|# #|##|# #|# #','O':'###|# #|# #|# #|###','I':'###| #| #| #|###','D':'##|# #|# #|# #|##','N':'# #|###|###|# #|# #','Y':'# #|# #| #| #| #','U':'# #|# #|# #|# #|###','M':'# #|###|# #|# #|# #','G':'###|#|# #|# #|###','1':' #|##| #| #|###','2':'###|  #|###|#|###','3':'###|  #|###|  #|###','4':'# #|# #|###|  #|  #'}
CT='SH SX EX ET EQ AK BL BS HT LF HM CL CR SO SI DE D1 D2 D3 D4 NK SN EB CN EM SB EC'.split()
for i,(a,b) in enumerate(CT):
    g=[0]*16
    for r,x in enumerate(SM[a].split('|')): g[2+r]|=sum(0x80>>k for k,c in enumerate(x) if c=='#')
    for r,x in enumerate(SM[b].split('|')): g[8+r]|=sum(0x80>>(k+4) for k,c in enumerate(x) if c=='#')
    ANK[i+1]=g
for c,u in zip((0x1c,0x1d,0x1e,0x1f),'→←↑↓'): q=UNI[ord(u)]; ANK[c]=[v>>8 for v in q] if not any(v&255 for v in q) else None

# ---- Hangul that closed up or turned black when drawn twice, one dot apart
CHO='ㄱㄲㄴㄷㄸㄹㅁㅂㅃㅅㅆㅇㅈㅉㅊㅋㅌㅍㅎ'; V='ㅏㅐㅑㅒㅓㅔㅕㅖㅗㅘㅙㅚㅛㅜㅝㅞㅟㅠㅡㅢㅣ'
WANT=set('껀대댄때래랙랜랠램랩랫랬랭태택탠탤탬탭탯탰탱뻐뻑뻔뻘뻠뻣뻥')
def comps(q):
    P={(x,y) for y in range(16) for x in range(16) if q[y]>>(15-x)&1}; C=[]
    while P:
        st=[P.pop()]; c=set(st)
        while st:
            x,y=st.pop()
            for dx in(-1,0,1):
                for dy in(-1,0,1):
                    p=(x+dx,y+dy)
                    if p in P: P.remove(p); c.add(p); st.append(p)
        C.append(c)
    return C
def pack(S): return tuple(sum(0x8000>>x for x in range(16) if (x,y) in S) for y in range(16))
def split(c,q,lo=7):
    n=ord(c)-0xac00; f=n%28; S={(x,y) for y in range(16) for x in range(16) if q[y]>>(15-x)&1}; ylim=9 if f else 15
    st=[]
    for x in range(lo,16):
        b=l=0
        for y in range(ylim+1): l=l+1 if (x,y) in S else 0; b=max(b,l)
        if b>=(6 if f else 9): st.append(x)
    if not st: return None
    xs=st[0]
    if V[n//28%21] in 'ㅐㅔㅒㅖ' and len(st)<2: return None
    A=[k for k in comps(pack({p for p in S if p[0]<xs})) if min(y for _,y in k)<=(5 if f else 12)]; I=set().union(*A) if A else set()
    if not I: return None
    touch={y for x,y in I if x==xs-1}; R=[x for x,y in I if y not in touch]; 
    if not R: return None
    return S,I,xs,max(R),touch
def fix2(c,q):
    if c not in WANT: return q,''
    n=ord(c)-0xac00; i,v=CHO[n//588],V[n//28%21]
    if v in 'ㅗㅛㅜㅠㅡㅘㅙㅚㅝㅞㅟㅢ': return q,''
    s=split(c,q)
    if not s: return q,''
    S,I,xs,r,touch=s; g=xs-1-r; left=v in 'ㅓㅕㅔㅖ'
    if left:
        ylim=9 if n%28 else 15; vw={(x,y) for x,y in S if x>=xs and y<=ylim}
        if max(x for x,_ in vw)>=15: return q,'자리 없음'
        N=(S-vw)|{(x+1,y) for x,y in vw}|{(xs,y) for y in touch if (xs-1,y) in S}
        return pack(N),'획 살림'
    if i not in 'ㄴㄷㄸㄹㅌ': return q,''
    N=S-{(x,y) for x,y in I if y in touch and x>r}; body={p for p in I if p in N}; w=''
    near=[(x,y) for x,y in body if (x+1,y) not in N and (x+2,y) in N and x+2>=xs-1]   # 세리프와 한 점 틈
    if near and min(x for x,_ in body)>=1: N=(N-body)|{(x-1,y) for x,y in body}
    elif near: N-=set((x,y) for x,y in near if (x-1,y) in N and (x-2,y) in N)
    n2=pack(N); return (n2,'삐침 뗌') if n2!=q else (q,'')
def ladder(x0,x1,y0,y1):
    m=(x0+x1)//2; yb=y0+max(2,(y1-y0)//2) if y1-y0<=6 else y0+(y1-y0)*2//5+1; S=set()
    for x in (x0,m,x1): S|={(x,y) for y in range(y0,y1+1)}
    return S|{(x,yb) for x in range(x0,x1+1)}|{(x,y1) for x in range(x0,x1+1)}
def bb(c,q):
    n=ord(c)-0xac00; v=V[n//28%21]; f=n%28
    if c in '꽤꽥꽹':   # ㄲ 과 ㅙ 가 한 점 간격이라 다 붙음: 손으로 찍음
        A='............##..|.........##..#..|.#######..#..#..|....#..#..#..#..|....#..#..#..#..|....#..#..#..#..|....#..#..#..#..|....#..#..####..|...#...#..#..#..|....#.....#..#..|....#.....#..#..|....#.....#..#..|########..#..#..|..........#..#..|.............#..|'
        B='............##..|.#######..#..#..|....#..#..#..#..|....#..#..#..#..|...#...#..####..|....#.....#..#..|....#.....#..#..|########..#..#..|.............#..'
        g=[sum(0x8000>>i for i,z in enumerate(r) if z=='#') for r in (A if c=='꽤' else B).split('|')]
        return tuple(g[:16] if c=='꽤' else g[:9]+list(q[9:])),'손'
    if CHO[n//588]!='ㅃ': return q,''
    S={(x,y) for y in range(16) for x in range(16) if q[y]>>(15-x)&1}
    if c=='뾔': return q,''   # 쓰지 않는 글자, 안 건드림
    s=split(c,q,9) if v not in 'ㅗㅛㅜㅠㅡ' else None
    if s:
        _,I,xs,r,touch=s; body={p for p in I if p[1] not in touch or p[0]<=r}; x1=min(r,xs-3) if v in 'ㅏㅐㅑㅒㅣ' else r; x0=0
        if x1-x0<6: x1=min(6,xs-2)
    else:
        A=[k for k in comps(q) if min(y for _,y in k)<=3]; I=set().union(*A) if A else set(); 
        rows=[y for y in range(16) if len([1 for x in range(16) if (x,y) in S])>=9 and y>=4]   # 가로 모음 줄
        if not rows: return q,'모름'
        lim=rows[0]-1; body={p for p in S if p[1]<lim and p[0]<=12}; x0,x1=min(x for x,_ in body),max(x for x,_ in body)
    y0,y1=min(y for _,y in body),max(y for _,y in body); 
    if (x1-x0)%2: x1-=1
    if f:   # 받침과 한 줄 띄움
        lo=[y for x,y in S-body if x<=x1+1 and y>=5 and (not s or x<s[2] or y>9)]
        if v not in 'ㅗㅛㅜㅠㅡ' and lo: y1=min(y1,min(lo)-2); y0=min(y0,1)
    return pack((S-body)|ladder(x0,x1,y0,y1)),'ㅃ'

# ---- sheets
def sj(ku,b): a=ku+0x20; s1=((a-0x21)>>1)+0x81; s1+=0x40 if s1>0x9f else 0; s2=b+(0x1f if a&1 else 0x7e); s2+=1 if (a&1 and s2>=0x7f) else 0; return s1<<8|s2
def uc(k,b):
    if k==9: return chr(b)
    if k==10: return chr(0xff61+b-0x21) if b<0x26 else ''   # the other half-width katakana cells stay empty between the half-width Hangul
    try: u=bytes(divmod(sj(k,b),256)).decode('cp932'); return u if len(u)==1 else ''
    except UnicodeDecodeError: return ''
def hf(u): q=UNI[ord(u)]; return q if not any(v&255 for v in q) else tuple(v<<8&0xff00 for v in q) if u in '（〈《『【‘“' else tuple(v&0xff00 for v in q)
def sheet(path,hangul,latin):
    px=[bytearray(256) for _ in range(2048)]
    def put(k,b,q):
        for y,v in enumerate(q): px[b*16+y][k*2]=v>>8; px[b*16+y][k*2+1]=v&255
    for k in [*range(1,14),*range(41,85),*range(89,93)]:
        for b in range(0x21,0x7f):
            c=uc(k,b); q=UNI.get(ord(c)) if c else None
            if q: put(k,b,tuple(v&0xff00 for v in q) if k in (9,10) else q)
    for t in HG: put(*t,hangul[t])
    for t,q in FULL.items(): put(*t,q)
    for b,u in [*((0x70+i,u) for i,u in enumerate("´¨‘“（）〈〉《》『』【】－")),(0x22,'〃'),(0x23,'„'),(0x24,'-'),(0x25,'─')]: put(11,b,hf(u))
    A={c:[v>>8 for v in UNI[0xff61+c-0xa1]] for c in range(0xa1,0xe0)}; A.update(ANK); A.update(latin); A[0x5c]=[v>>8 for v in UNI[0xa5]]
    for c,g in A.items():
        for y in range(16): px[y][c]=g[y]
    for c,g in latin.items():
        if c!=0x5c: put(9,c,[v<<8 for v in g])
    n=2048*256; head=b'BM'+(62+n).to_bytes(4,'little')+bytes(4)+(62).to_bytes(4,'little')+(40).to_bytes(4,'little')+(2048).to_bytes(4,'little')*2+(1).to_bytes(2,'little')*2+bytes(4)+n.to_bytes(4,'little')+(3780).to_bytes(4,'little')*2+(2).to_bytes(4,'little')*2+b'\0\0\0\0\xff\xff\xff\0'
    open(path,'wb').write(head+b''.join(bytes(255-v for v in r) for r in reversed(px)))
H=tangba(sys.argv[1]); M=mono(sys.argv[2]); os.makedirs(sys.argv[4],exist_ok=True)
N={t:bb(kc(*t),fix2(kc(*t),q)[0])[0] for t,q in H.items()}; print('redrawn Hangul',sum(N[t]!=H[t] for t in HG))
sheet(os.path.join(sys.argv[4],'kyuhachi_font.bmp'),N,{c:[v>>8 for v in UNI[c]] for c in range(0x21,0x7f)})
sheet(os.path.join(sys.argv[4],'kr_tangba_bold.bmp'),{t:tuple(bold(w,0xffff) for w in q) for t,q in H.items()},{c:g if chr(c)=='#' or max(map(runs,g))>=3 else [bold(w,0xff) for w in g] for c,g in M.items()})
