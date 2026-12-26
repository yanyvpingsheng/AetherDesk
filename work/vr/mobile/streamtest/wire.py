# Read the local scrcpy server method and stream metadata offline.
from pathlib import Path
from struct import unpack_from
from zipfile import ZipFile
import re,sys
jar=Path(__file__).resolve().parents[4]/'outputs'/'Link工具'/'scrcpy-server'
b=ZipFile(jar).read('classes.dex')
u=lambda fmt,o:unpack_from('<'+fmt,b,o)
def leb(o):
    r=i=0
    while True:
        t=b[o];o+=1;r|=(t&127)<<i
        if t<128:return r,o
        i+=7
def string(o):
    o=leb(o)[1];return b[o:b.index(0,o)].decode('utf-8','ignore')
def items(o,size):
    n,start=u('II',o)
    return range(start,start+n*size,size)
S=[string(u('I',i)[0]) for i in items(56,4)]
T=[S[u('I',i)[0]] for i in items(64,4)]
def sym(i):
    ci,_,sn=u('HHI',i);return T[ci].split('/')[-1][:-1]+'.'+S[sn]
F=[sym(i) for i in items(80,8)]
M=[sym(i) for i in items(88,8)]
if not sys.argv[1:]:
    print([x for x in S if re.fullmatch('[a-z]{2,}(?:_[a-z]+)+',x) and len(x)<30 and 'kotlin' not in x][:100])
    for m in M:
        if m.split('.')[0] in ('ControlMessageReader','Streamer','DesktopConnection','Server','Options','SurfaceEncoder'):print(m)
def dump(method,o):
    print('\n',method)
    w=u('I',o+12)[0];code=u(str(w)+'H',o+16)
    for i,x in enumerate(code):
        op=x&255
        if i+1>=len(code):break
        arg=code[i+1];label=''
        if op in range(0x6e,0x79) and arg<len(M) and x>=256:label=M[arg]
        elif op==0x1a and arg<len(S):label=repr(S[arg])[:56]
        elif op in range(0x52,0x6e) and arg<len(F):label=F[arg]
        if label:print(f'{i:03x}',label)
    if '--code' in sys.argv:
        print(' '.join('%04x'%v for v in code))
for i in items(96,32):
    ci=u('I',i)[0];o=u('I',i+24)[0]
    if not o or not T[ci].startswith('Lcom/genymobile/scrcpy/'):continue
    counts=[]
    for _ in range(4):v,o=leb(o);counts.append(v)
    for _ in range((counts[0]+counts[1])*2):o=leb(o)[1]
    for count in counts[2:]:
        ix=0
        for j in range(count):
            diff,o=leb(o);ix+=diff;o=leb(o)[1];off,o=leb(o)
            if off and any(re.search(spec,M[ix]) for spec in sys.argv[1:]):dump(M[ix],off)
