from PIL import Image,ImageDraw
from math import *
from struct import iter_unpack
import os
os.chdir(os.path.dirname(os.path.abspath(__file__)))
def render(name,heading=0):
    obj=name=="isle"
    daylight=name=="day" or obj
    W,H=(1000,1000) if obj else (1860,800)
    scale=2
    W*=scale;H*=scale
    im=Image.new('RGB',(W,H),'#b3dfef' if daylight else '#162949' if name=='night' else '#edb397')
    d=ImageDraw.Draw(im)
    if not obj:d.rectangle((0,H//2,W,H),'#548398' if daylight else '#18344f' if name=='night' else '#84677c')
    data=list(iter_unpack('<10f',open(name+'.bin','rb').read()))
    polys=[]
    for j in range(0,len(data),3):
        pts=[]
        radii=[]
        c=[0,0,0]
        for x,y,z,nx,ny,nz,r,g,b,gl in data[j:j+3]:
            if obj:
                x,z=x*cos(heading)-z*sin(heading),z*cos(heading)+x*sin(heading)
                y,z=y*.94-z*.34,z*.94+y*.34
                u,v=W*(.5+x*.42),H*(.5-y*.42)
                distance=3-z
            else:
                angle=remainder(atan2(x,-z)-heading,tau)
                dist=hypot(x,z)
                u,v=W*(.5+angle/2.58),H*.62-atan2(y,dist)*W/2.58
                distance=hypot(y,dist)
            pts.append((u,v))
            radii.append(distance)
            light=max(0, nx*(-.34 if obj else .5)+ny*(.75 if obj else .22)+nz*(.56 if obj else -.84))
            lit=.68+.40*light+.1*ny if daylight else .22+.18*light+.06*ny if name=="night" else .46+.47*light+.12*ny
            for k,i in enumerate((r,g,b)):c[k]+=i*(lit*(1-gl)+gl)/3
        if not obj and (max(x for x,y in pts)-min(x for x,y in pts)>.45*W or min(radii)<1.5):continue
        col=tuple(min(255,int(255*i)) for i in c)
        polys.append((sum(radii)/3,pts,col))
    for dist,pts,c in sorted(polys,key=lambda x:-x[0]):d.polygon(pts,c)
    im.resize((W//scale,H//scale),Image.Resampling.LANCZOS).save(name+str(round(heading*100))+'.png')
render('day')
render('night',-1.1)
if os.path.isfile('isle.bin'):render('isle',.18)
