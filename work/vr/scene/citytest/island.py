"""Construct the hand-arranged Windward Isle miniature. No external assets."""
from math import sin,cos,pi,sqrt
from random import Random
from pathlib import Path
rng=Random(6441)
tau=pi*2
verts={}
faces=[]
def col(h):
    if type(h) is not str:return h
    return tuple(int(h[i:i+2],16)/255 for i in (0,2,4))
def mul(p,r):return tuple(i*r for i in p)
def tint(h,r):return tuple(min(1,c*r) for c in col(h))
def add(*pts):return tuple(sum(c) for c in zip(*pts))
def sub(a,b):return add(a,mul(b,-1))
def cross(a,b):return (a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0])
def norm(a):return mul(a,1/sqrt(sum(t*t for t in a)))
def vertex(p,c):
    t=tuple(round(v,5) for v in p+col(c))
    return verts.setdefault(t,len(verts)+1)
def face(c,*points):
    ids=tuple(vertex(p,c) for p in points)
    for i in range(1,len(points)-1):
        faces.append((ids[0],ids[i],ids[i+1]))
def skin(a,b,c,spread=0):
    for i in range(len(a)):
        f=tint(c,rng.uniform(1-spread,1+spread)) if spread else c
        j=(i+1)%len(a)
        face(f,a[i],a[j],b[j],b[i])
def ring(x,y,z,rx,rz,n,rot=0):
    return [(x+rx*sin(rot+i*tau/n),y,z+rz*cos(rot+i*tau/n)) for i in range(n)]
def cylinder(x,y,z,r,h,r2,c,n=8,cap=True,rot=0):
    a=ring(x,y,z,r,r,n,rot)
    if r2<=0:
        for i in range(n):face(tint(c,rng.uniform(.92,1.04)),a[i-1],a[i],(x,y+h,z))
    else:
        b=ring(x,y+h,z,r2,r2,n,rot)
        skin(a,b,c,.05)
        if cap:face(c,*b)
    if cap:face(tint(c,.75),*a[::-1])
def box(x,y,z,w,h,d,c):
    a=[(x+dx*w*.5,y,z+dz*d*.5) for dx,dz in ((-1,1),(1,1),(1,-1),(-1,-1))]
    b=[(u,v+h,t) for u,v,t in a]
    skin(a,b,c); face(c,*b);face(tint(c,.77),*a[::-1])
def beam(p,q,w,c):
    t=norm(sub(q,p))
    u=mul(norm(cross(t,(0,1,0) if abs(t[1])<.95 else (0,0,1))),w/2)
    v=cross(t,u)
    a=[add(p,mul(u,x),mul(v,z)) for x,z in ((-1,1),(-1,-1),(1,-1),(1,1))]
    b=[add(q,sub(x,p)) for x in a]
    skin(a,b,c);face(c,*b);face(c,*a[::-1])
def gem(x,y,z,r,h,c,n=7):
    t=rng.random()
    low=(x,y-h*.48,z);top=(x-r*.03,y+h*.52,z)
    a=ring(x,y-.16*h,z,r*.9,r*.96,n,t)
    b=ring(x,y+.19*h,z,r*.8,r*.8,n,t+pi/n)
    skin(a,b,c,.11)
    for i in range(n):
        face(tint(c,.83),low,a[i],a[i-1])
        face(tint(c,1.1),top,b[i-1],b[i])
def mountain():
    # Five irregular terraces, a cool shaded undercut and a warm grassy lip.
    levels=[(-1.6,.34,'3f414f'),(-1.25,.58,'585161'),(-.68,.87,'816469'),
            (-.24,.98,'aa775c'),(-.14,1.0,'84a649'),(0,.99,'9ec454')]
    previous=None
    for l,(y,r,c) in enumerate(levels):
        a=[]
        for i in range(22):
            angle=tau*i/22+.061*(l%2)
            rr=r*(1+.053*sin(angle*5.0)+rng.uniform(-.028,.03))
            a.append((2.38*rr*sin(angle), y+(rng.uniform(-.09,.035) if l<4 else 0),1.67*rr*cos(angle)))
        if previous:
            for i in range(len(a)):
                p,q,r0,s=previous[i-1],previous[i],a[i],a[i-1]
                face(tint(c,rng.uniform(.77,1.1)),p,q,r0)
                face(tint(c,rng.uniform(.73,1.13)),p,r0,s)
        else:
            for i in range(len(a)):face('434358',(0,-1.93,.15),a[i],a[i-1])
        previous=a
    for i in range(len(a)):face(tint('a7ca5e',rng.uniform(.95,1.05)),(0,0,0),a[i-1],a[i])
    for i in range(14):
        t=i*tau/14
        x,z=1.74*sin(t),1.21*cos(t)
        gem(x,-.76+rng.uniform(-.22,.11),z,rng.uniform(.23,.46),rng.uniform(.62,1.41),rng.choice(['7b666b','756070','89646b']),5)
    for x,y,z,r in ((-2.13,-1.15,.70,.16),(-1.91,-1.55,.19,.105),(-1.43,-1.91,.41,.068),
                     (2.24,-.82,.55,.19),(1.72,-1.34,.17,.13),(.89,-1.94,.51,.12),(.51,-2.07,.18,.06)):
        gem(x,y,z,r,2.4*r,'736a7f',5)
mountain()
# A winding spring, a tiered ribbon of water and white spray.
stream=[(.02,-1.48,.24),(.17,-.96,.29),(.28,-.52,.24),(.15,.12,.22),(.02,.54,.25),
        (.15,1.12,.23),(.29,1.47,.21),(.35,1.82,.23),(.38,1.91,.218),(.4,1.97,.171),(.4,1.95,.129)]
water=[]
for i,(x,z,w) in enumerate(stream):
    y=[.012,.012,.012,.012,.012,.012,.012,.012,-.15,-.73,-1.32][i]
    current=[(x+u*w,y,z) for u in (-1,-.75,-.22,.49,.81,1)]
    if water:
        for j in range(5):
            color=['9ef3f3','5ecdde','38b3d0','54ccd9','b3f6ea'][j]
            face(color,water[j],current[j],current[j+1],water[j+1])
    water=current
for i in range(13):
    gem(.38+rng.uniform(-.17,.2),rng.uniform(-1.75,-1.15),1.95+rng.uniform(-.12,.12),rng.uniform(.022,.063),rng.uniform(.10,.22),'c0fcfa',4)
wood='6c3930'
dark='412c32'
cream='fff0c2'
gold='ffb744'
red='cb4735'
def mill():
    x,z=-.77,-.27
    cylinder(x,0,z,.57,.28,.53,'b9886e',12)
    cylinder(x,.26,z,.525,1.55,.355,'f0dfbf',12)
    for y,r,h,c in ((.28,.55,.065,wood),(1.08,.48,.065,wood),(1.80,.48,.10,wood),(1.91,.55,.09,red)):
        cylinder(x,y,z,r,h,r,c,12)
    cylinder(x,2,z,.55,.54,.075,red,12)
    cylinder(x,2.54,z,.062,.18,.052,wood)
    face('e05a3f',(x,2.56,z),(x+.35,2.67,z),(x,2.78,z))
    box(x,.015,z+.53,.285,.504,.072,wood)
    box(x,.032,z+.58,.22,.435,.034,'3c6874')
    box(x+.072,.22,z+.61,.034,.038,.032,gold)
    for i in range(3):box(x,.04*i,z+.83-.083*i,.52,.04,.27,'e1c49b')
    for i in range(8):
        a=i*tau/8
        for yy,rad in ((.78,.5),(1.48,.415)):
            p=(x+rad*sin(a),yy,z+rad*cos(a))
            u=(.068*cos(a),0,-.068*sin(a))
            v=(0,.116,0)
            face('486878',sub(sub(p,u),v),sub(add(p,u),v),add(p,u,v),add(sub(p,u),v))
            b=add(p,(.007*sin(a),0,.007*cos(a)))
            beam(sub(b,u),add(b,u),.017,gold);beam(sub(b,v),add(b,v),.014,gold)
    # Four tapered wooden vanes with canvas, ribs and a copper cap.
    hub=(x,1.72,z+.77)
    beam((x,1.72,z),hub,.16,wood)
    for i in range(4):
        a=.61+i*pi/2
        def pt(u,v,s=0):return add(hub,(u*cos(a)-v*sin(a),u*sin(a)+v*cos(a),s))
        beam(hub,pt(1.19,0),.049,dark)
        face(cream,pt(.24,.01),pt(1.18,.01),pt(1.18,.24),pt(.24,.115))
        beam(pt(.24,.115,.016),pt(1.18,.24,.016),.026,wood)
        for j in range(6):
            t=j/5
            u=.24+.94*t
            beam(pt(u,0,.016),pt(u,.115+.125*t,.016),.019,wood)
    gem(x,1.72,z+.809,.119,.22,'db8034')
mill()

def cottage(x,z):
    box(x,0,z,.81,.63,.91,cream)
    box(x,.01,z,.86,.13,.95,'b07253')
    for s in (1,-1):
        a=(x-.405,.61,z+s*.451);b=(x+.405,.61,z+s*.451);c=(x,.995,z+s*.451)
        face(cream,a,b,c) if s==1 else face(cream,b,a,c)
        for t in (1,-1):
            box(x+.39*t,0,z+s*.443,.055,.61,.051,wood)
        roof=[(x,1.05,z+.55),(x+.55*s,.54,z+.55),(x+.55*s,.54,z-.55),(x,1.05,z-.55)]
        face(red,*(roof if s==1 else roof[::-1]))
        for t in (-1,1):
            beam((x,1.05,z+.55*t),(x+.55*s,.54,z+.55*t),.07,wood)
        beam(roof[1],roof[2],.066,'aa3c2c')
        for j in range(4):
            u=.22*j-.31
            box(x+.403*s,.21,z+u,.034,.245,.145,'387782')
            box(x+.415*s,.29,z+u,.035,.019,.149,gold)
    box(x-.17,.05,z+.48,.208,.352,.052,'3d7473')
    box(x+.153,.212,z+.48,.216,.209,.054,wood)
    box(x+.153,.235,z+.519,.18,.161,.018,gold)
    box(x+.153,.235,z+.532,.022,.174,.018,wood)
    box(x+.28,.77,z-.13,.115,.35,.14,'af6350')
    box(x+.28,1.115,z-.13,.148,.07,.161,wood)
    for i in range(3):box(x-.17,i*.035,z+.725-.082*i,.39,.038,.19,'e8c99b')
cottage(.94,-.27)
# Footbridge, stepping stones and low guard rail.
for i in range(8):
    x=-.53+.145*i
    box(x,.055,.69,.134,.069,.36,'bf8350')
for z in (.47,.9):
    beam((-.52,.242,z),(.5,.242,z),.037,wood)
    for x in (-.52,-.015,.5):box(x,.018,z,.047,.26,.049,wood)
for x,z in ((.56,.62),(.75,.51),(.91,.69),(1.14,.78),(1.38,.91),(-.75,.84),(-1.03,1.03),(-1.27,.95)):
    cylinder(x,.005,z,.127,.026,.122,'e9d7ac',6)
def tree(x,z,h,kind):
    cylinder(x,0,z,.065*h,.61*h,.043*h,'87553b',6)
    if kind=='fir':
        for y,w,c in ((.21,.265,'24645a'),(.4,.216,'2a8670'),(.59,.173,'3da17b')):
            cylinder(x,h*y,z,w*h,h*.433,0,c,7)
    else:
        gem(x,h*.728,z,h*.25,h*.59,kind)
        gem(x-h*.125,h*.648,z+h*.057,h*.18,h*.37,tint(kind,.92))
        gem(x+h*.134,h*.68,z+h*.05,h*.17,h*.365,tint(kind,1.09))
for args in [(-1.94,-.18,1.07,'fir'),(-1.71,-.70,1.36,'fir'),(-1.47,.42,.77,'e99639'),
             (-1.60,.89,.58,'fir'),(-.39,-1.10,.68,'fir'),(.45,-1.09,1.38,'fir'),
             (.91,-1.11,1.59,'fir'),(1.4,-.81,1.16,'e88e3f'),(1.71,-.46,.82,'fir'),
             (1.81,.24,1.17,'fir'),(1.50,.44,.60,'96ac37'),(-.61,1.19,.48,'8ab539')]:
    tree(*args)
for i in range(24):
    a=rng.uniform(.48,5.92)
    x=2.12*sin(a);z=1.416*cos(a)
    r=rng.uniform(.067,.153)
    gem(x,.06,z,r,r*1.73,rng.choice(['a3b743','5b9d47','779757','bdbe38']),5)
    if i%3==0:gem(x,.06+r*.77,z,.049,.086,'ffbd3a',5)
for i in range(7):
    x=-1.32+.149*i
    z=1.19+.052*i
    box(x,.01,z,.046,.20,.042,cream)
    if i>0:beam((x-.149,.139,z-.052),(x,.139,z),.038,cream)
def fmt(n):return ('%.5f'%n).rstrip('0').rstrip('.') if abs(n)>.000004 else '0'
with (Path(__file__).parent.parent/'sample.obj').open('w',encoding='ascii',newline='\n') as out:
    out.write('# Windward Isle | Original miniature | Y up, front +Z | vertex RGB\no Windward_Isle\n')
    for v in verts:out.write('v '+' '.join(fmt(n) for n in v)+'\n')
    out.write('s off\n')
    for face in faces:out.write('f %d %d %d\n'%face)
print('Windward Isle:',len(verts),'colored vertices,',len(faces),'triangles')
