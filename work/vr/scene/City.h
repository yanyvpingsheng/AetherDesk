#pragma once
#include "Types.h"
#include <cmath>
#include <algorithm>
#include <cstdint>

namespace qscene::harbor {
constexpr float sea=-1.65f, deck=-1.39f, land=-1.02f, tau=6.28318530718f;
constexpr V up{0,1,0};
inline V rgb(unsigned n){
    return {float((n>>16)&255)/255.f,float((n>>8)&255)/255.f,float(n&255)/255.f};
}
inline V mix(V a,V b,float f){return a*(1-f)+b*f;}
inline V polar(float a,float r,float y){return {std::sin(a)*r,y,-std::cos(a)*r};}
struct Frame {
    V origin,x,z;
    Frame(float angle,float radius,float base,float twist=0):
        origin(polar(angle,radius,base)),
        x{std::cos(angle+twist),0,std::sin(angle+twist)},
        z{-x.z,0,x.x}{}
    V at(float u,float v,float w)const{return origin+x*u+up*v+z*w;}
};
struct Dice {
    uint32_t state;
    explicit Dice(uint32_t seed):state(seed?seed:0xac793e51u){}
    float rate(){
        state^=state<<13;state^=state>>17;state^=state<<5;
        return float(state>>8)*(1.f/16777216.f);
    }
    float range(float a,float b){return a+(b-a)*rate();}
    int pick(int n){return int(rate()*float(n));}
};
struct World {
    Mesh& out;
    Dice dice;
    bool busy,snow;
    float light,phase;
    V concrete,trim,steel,seaGlass,skyGlass,green,warm,cool;
    World(Mesh& mesh,const Options& o):
        out(mesh),dice(o.seed^0x7208cdadu),busy(o.city==2),snow(o.weather==2),
        light(o.sky==1?.045f:o.sky==2?.52f:.88f),phase(dice.rate()*tau){
        concrete=rgb(snow?0xddeaf3:0x8e9da7);
        trim=rgb(snow?0xf6fbff:0xe5dfcd);
        steel=rgb(0x364861);
        seaGlass=rgb(0x1f415c);
        skyGlass=rgb(o.sky==2?0xc98c89:o.sky==1?0x8ec0cb:0x6384a8);
        green=rgb(snow?0x94b3b4:0x377569);
        warm=rgb(o.sky==1?0xffedbb:0xffc77d);
        cool=rgb(0x81ebe4);
    }
    void tri(V a,V b,V c,V ca,V cb,V cc,float gl){
        V n=unit(cross(b-a,c-a));
        out.push_back({a,n,ca,gl});out.push_back({b,n,cb,gl});out.push_back({c,n,cc,gl});
    }
    void tri(V a,V b,V c,V color,float gl=0){tri(a,b,c,color,color,color,gl);}
    void quad(V a,V b,V c,V d,V color,float gl=0){
        tri(a,b,c,color,gl);tri(a,c,d,color,gl);
    }
    void fade(V a,V b,V c,V d,V low,V high,float gl=0){
        tri(a,b,c,low,low,high,gl);tri(a,c,d,low,high,high,gl);
    }
    // No end caps on struts: ends terminate inside a pier, deck or node.
    void strut(V a,V b,float width,V color,float gl=0){
        const V axis=unit(b-a);
        V u=unit(cross(axis,std::abs(axis.y)>.94f?V{1,0,0}:up))*(width*.5f);
        V v=cross(axis,u);
        V r[]={u+v,v-u,(u+v)*-1,u-v};
        for(int i=0;i<4;++i){
            int j=(i+1)%4;
            quad(a+r[i],a+r[j],b+r[j],b+r[i],color,gl);
        }
    }
    void face(const Frame& f,float l,float r,float y,float top,float z,V c,float gl=0){
        quad(f.at(l,y,z),f.at(r,y,z),f.at(r,top,z),f.at(l,top,z),c,gl);
    }
    // Simple capped solid; bottom is only necessary for cantilevers.
    void block(const Frame& f,float x,float y,float z,float w,float h,float d,V c,
               float gl=0,bool bottom=false){
        float l=x-w*.5f,r=x+w*.5f,nearZ=z+d*.5f,farZ=z-d*.5f;
        V p[]={f.at(l,y,nearZ),f.at(r,y,nearZ),f.at(r,y,farZ),f.at(l,y,farZ)};
        V rise=up*h;
        for(int i=0;i<4;i++){
            int j=(i+1)%4;
            quad(p[i],p[j],p[j]+rise,p[i]+rise,c,gl);
        }
        quad(p[0]+rise,p[1]+rise,p[2]+rise,p[3]+rise,snow&&gl==0?trim:c,gl);
        if(bottom)quad(p[3],p[2],p[1],p[0],c,gl);
    }
    void platform(){
        // Dark basalt centre, chamfered alloy rim and a thin compass inlay.
        constexpr int n=64;
        for(int i=0;i<n;++i){
            const float a=i*tau/n,b=(i+1)*tau/n;
            auto strip=[&](float r0,float y0,float r1,float y1,V c,float gl=0){
                quad(polar(a,r0,y0),polar(b,r0,y0),polar(b,r1,y1),polar(a,r1,y1),c,gl);
            };
            V stone=rgb(0x42586b);
            tri({0,deck,0},polar(b,3.96f,deck),polar(a,3.96f,deck),stone);
            strip(3.96f,deck,4.0f,deck,rgb(0x687b82));
            strip(4,deck,4.91f,deck,i%2?rgb(0x526876):rgb(0x4d6373));
            strip(4.91f,deck,4.96f,deck,steel);
            strip(4.96f,deck,5.83f,deck,i%2?rgb(0x866d59):rgb(0x937861));
            strip(5.83f,deck,5.92f,deck,steel);
            strip(5.92f,deck,5.965f,deck,i%8==0?warm:cool,light*.60f);
            strip(5.965f,deck,6.16f,deck,concrete);
            strip(6.16f,deck,6.26f,deck-.07f,steel);
            strip(6.26f,deck-.07f,6.26f,sea-.14f,rgb(0x212f40));
            if(i%4==0){
                float inner=i%16==0?3.48f:3.76f;
                tri(polar(a,inner,deck+.003f),polar(a+.012f,3.92f,deck+.003f),
                    polar(a-.012f,3.92f,deck+.003f),i%16==0?warm:concrete,light*.37f);
            }
            if(i%8==4){
                Frame f(a,6.06f,deck);
                block(f,0,0,0,.28f,.30f,.24f,steel);
                block(f,0,.30f,0,.23f,.085f,.19f,warm,light*.9f);
                block(f,0,.385f,0,.28f,.03f,.24f,concrete);
            }
        }
    }
    float shore(float a)const{
        return 35.f+2.7f*std::sin(3*a+phase)+1.65f*std::cos(7*a-phase)+.65f*std::sin(13*a+phase);
    }
    void coastline(){
        constexpr int n=88;
        for(int i=0;i<n;++i){
            float a=i*tau/n,b=(i+1)*tau/n,r=shore(a),q=shore(b);
            auto strip=[&](float x,float y,float x1,float y1,V c,float gl=0){
                quad(polar(a,r+x,y),polar(b,q+x,y),polar(b,q+x1,y1),polar(a,r+x1,y1),c,gl);
            };
            strip(0,sea-.13f,0,land-.16f,steel);
            strip(0,land-.16f,0,land-.085f,i%5?warm:cool,.71f*light);
            strip(0,land-.085f,0,land,concrete);
            strip(0,land,1.98f,land,concrete);
            strip(1.98f,land,2.2f,land,trim);
            quad(polar(a,r+2.2f,land),polar(b,q+2.2f,land),polar(b,85,land),polar(a,85,land),rgb(0x455e66));
            if(i%3==0){
                Frame f(a,r+.75f,land);
                block(f,0,0,0,.09f,1.44f,.09f,steel);
                block(f,0,1.44f,0,.24f,.18f,.24f,warm,light,true);
            }
        }
    }
    void tree(float a,float radius,float h){
        V base=polar(a,radius,land);
        strut(base,base+up*(h*.61f),h*.073f,rgb(0x574744));
        V low=base+up*(h*.24f),top=base+up*h;
        V c=mix(green,trim,dice.range(.04f,.22f));
        for(int i=0;i<5;i++){
            V b=base+polar(i*tau/5,h*.29f,h*.53f),e=base+polar((i+1)*tau/5,h*.29f,h*.53f);
            tri(low,b,e,green);tri(top,e,b,snow?trim:c);
        }
    }

    void floors(const Frame& f,float x,float z,float y,float w,float h,V base,V top,
                int style,bool remote,V accent){
        float l=x-w*.5f,r=x+w*.5f;
        int rows=(std::clamp)(int(h/(remote?2.05f:1.58f)),2,remote?14:18);
        float pitch=h/rows;
        fade(f.at(l,y,z),f.at(r,y,z),f.at(r,y+h,z),f.at(l,y+h,z),base,top);
        int bays=style==2?3:remote?4:5;
        float bw=w/bays;
        for(int i=0;i<rows;i++){
            float bottom=y+i*pitch;
            V shadow=mix(base,steel,.55f);
            if(style==1||style==3||!remote)
                face(f,l,r,bottom,bottom+pitch*.115f,z+.028f,style==1?concrete:shadow);
            if(style==2&&i%3==0){
                face(f,l+.12f,r-.12f,bottom+pitch*.16f,bottom+pitch*.25f,z+.036f,accent,light*.82f);
                continue;
            }
            const bool full=dice.rate()<.12f;
            for(int j=0;j<bays;++j){
                bool lit=full||dice.rate()<(remote?.29f:.37f);
                if(!lit&&remote)continue;
                if(!lit&&dice.rate()<.54f)continue;
                float bx=l+bw*j;
                V glass=mix(base,top,(i+dice.rate())/rows)*dice.range(.68f,.94f);
                V tint=mix(warm,accent,full?.8f:dice.rate());
                float gl=lit?light*dice.range(.48f,.98f):0;
                V col=lit?mix(glass,tint,.23f+gl*.77f):glass;
                face(f,bx+bw*.08f,bx+bw*.90f,bottom+pitch*.22f,bottom+pitch*.77f,z+.045f,col,gl);
            }
        }
        if(!remote&&style!=1)for(int i=1;i<bays;i++){
            float u=l+bw*i;
            face(f,u-.035f,u+.035f,y,y+h,z+.054f,style==2?trim:concrete);
        }
    }
    void tower(float a,float radius,float w,float d,float h,int style,bool remote){
        Frame f(a,radius,land,dice.range(-.27f,.27f));
        V glass=mix(seaGlass,rgb(0x45717e),dice.range(.08f,.87f));
        V tinted=mix(skyGlass,(style&1)?rgb(0x97aaa9):rgb(0x8392b1),dice.range(.05f,.56f));
        V accent=style==0?rgb(0xffa773):style==1?warm:style==2?cool:rgb(0xb1c7ff);
        int steps=h>22&&style==0?3:h>12&&style!=2?2:1;
        float y=0;
        for(int k=0;k<steps;k++){
            float height=k+1==steps?h-y:h*(k?.26f:.58f);
            float z=d*.5f,x=style==0?w*k*.055f:0;
            float bevel=.12f*w,front=w-2*bevel;
            V p[]={f.at(x-front*.5f,y,z),f.at(x+front*.5f,y,z),
                  f.at(x+w*.5f,y,z-bevel),f.at(x+w*.5f,y,-z),f.at(x-w*.5f,y,-z),f.at(x-w*.5f,y,z-bevel)};
            V rise=up*height;
            V base=mix(glass,tinted,y/h*.68f);
            V upper=mix(glass,tinted,(y+height)/h);
            floors(f,x,z,y,front,height,base,upper,style,remote,accent);
            for(int i=1;i<6;i++){
                int j=(i+1)%6;
                float shade=(i==1||i==5)?1.f:.78f;
                fade(p[i],p[j],p[j]+rise,p[i]+rise,base*shade,upper*shade);
                if((i==1||i==5)&&!remote){
                    V l=p[i],r=mix(p[i],p[j],.15f);
                    V inset=f.z*.05f;
                    quad(l+inset,r+inset,r+inset+rise,l+inset+rise,style==2?accent:trim,style==2?light*.82f:0);
                }
            }
            for(int i=1;i<5;i++)tri(p[0]+rise,p[i]+rise,p[i+1]+rise,snow?trim:concrete);
            face(f,x-front*.5f,x+front*.5f,y+height-.20f,y+height,z+.07f,accent,light);
            if(style==3){
                float slant=height*.15f;
                V left=p[0]+rise,right=p[1]+rise;
                tri(left,right,right+up*slant,tinted);
                strut(left,right+up*slant,.13f,accent,light);
            }
            w*=.82f;d*=.79f;y+=height;
        }
        if(h>19&&style!=3){
            block(f,0,h,0,w*.65f,1.1f,d*.67f,steel);
            if(style==0||style==2){
                float tip=h+dice.range(2.4f,5.f);
                block(f,0,h+1.1f,0,.13f,tip-h-1.1f,.13f,trim);
                block(f,0,tip,0,.23f,.23f,.23f,rgb(0xff6555),.89f);
            }
        }
    }
    // Faceted lens section. The upper stories rotate and recede in the same
    // direction as the cantilevered crown.
    void spiral(float a,float radius,float w,float h){
        Frame f(a,radius,land);
        int stories=14;
        V accent=dice.rate()<.5f?cool:rgb(0xffd69b);
        auto point=[&](int i,float t,float extra){
            float angle=(i-3)*tau/10+t*1.17f;
            float r=w*(.5f-.13f*t+.046f*std::sin(6*t))+extra;
            return f.at(r*std::sin(angle)+t*t*w*.21f,t*h,r*.79f*std::cos(angle));
        };
        for(int k=0;k<stories;k++){
            float t=k/float(stories),u=(k+1)/float(stories);
            for(int j=0;j<10;j++){
                V c=mix(seaGlass,skyGlass,t)*(j%3?.94f:.73f);
                quad(point(j,t,0),point(j+1,t,0),point(j+1,u,0),point(j,u,0),c);
                bool lit=k+1==stories||k%4==0||dice.rate()<.19f;
                quad(point(j,u-.008f,.06f),point(j+1,u-.008f,.06f),
                     point(j+1,u,.06f),point(j,u,.06f),lit?accent:concrete,lit?light*.77f:0);
                if(k+1==stories)
                    tri(f.at(w*.21f,h+.3f,0),point(j,u,.06f),point(j+1,u,.06f),trim);
            }
        }
    }
    void skyline(){
        const int farN=busy?54:44,midN=busy?35:24;
        for(int i=0;i<farN;++i){
            float a=(i+dice.range(-.13f,.13f))*tau/farN;
            float density=.5f+.24f*std::cos(5*a+phase)+.26f*std::cos(8*a-phase);
            if(!busy&&density<.37f)continue;
            if(std::abs(std::remainder(a-.46f,tau))<.27f)continue;
            float h=dice.range(7.f,17.f)+density*density*26;
            float radius=dice.range(66,75),w=dice.range(4.7f,7.1f),d=dice.range(4,7);
            int kind=dice.pick(4);
            tower(a,radius,w,d,h,kind,true);
        }
        for(int i=0;i<midN;++i){
            float a=(i+.42f+dice.range(-.12f,.12f))*tau/midN;
            if(std::abs(std::remainder(a-.46f,tau))<.34f)continue;
            if(!busy&&i%4==0)continue;
            float density=.5f+.5f*std::sin(a*5+phase);
            float h=dice.range(7,13)+density*dice.range(6,14);
            float radius=dice.range(49,56);
            if(i%8==3)spiral(a,radius,8.4f,26+density*9);
            else{
                float w=dice.range(5.4f,7.6f),d=dice.range(5.1f,7.2f);
                int kind=dice.pick(4);
                tower(a,radius,w,d,h,kind,false);
            }
        }
        // A broken ribbon of small mixed-use blocks leaves openings between
        // districts and an unobstructed sunrise channel.
        int n=busy?29:19;
        for(int i=0;i<n;i++){
            float a=(i+.16f)*tau/n;
            float r=shore(a);
            bool park=i%4==1||std::abs(std::remainder(a-.47f,tau))<.41f;
            if(!park){
                float h=dice.range(3,8),w=dice.range(4.6f,6.4f);
                tower(a,r+5.45f,w,4.4f,h,1,false);
            }
            for(int k=0;k<(park?4:2);++k){
                float angle=a-.07f+.054f*k;
                float r0=shore(angle)+dice.range(1.4f,2.38f),h=dice.range(1.85f,3.65f);
                tree(angle,r0,h);
            }
        }
    }

    void viaduct(){
        // Two forked white pylons carry a continuous zinc deck. Horizontal
        // pedestrian lighting is warm, structural navigation lighting cyan.
        Frame f(-.96f,26.2f,sea);
        block(f,0,1.42f,0,65,.46f,1.82f,steel,0,true);
        block(f,0,1.82f,0,65,.12f,1.92f,concrete);
        face(f,-32.5f,32.5f,1.54f,1.65f,.94f,cool,light);
        for(float s:{-1.f,1.f}){
            for(float q:{10.f,20.f,26.f,31.f}){
                float x=s*q;
                block(f,x,-.24f,0,.77f,1.7f,1.44f,concrete);
                block(f,x,1.15f,0,1.2f,.33f,1.58f,trim);
            }
            const float x=s*10.f;
            V apex=f.at(x-s*1.35f,9.12f,0);
            for(float side:{-1.f,1.f}){
                V foot=f.at(x,1.88f,side*.84f);
                strut(foot,apex,.34f,trim);
                if(side>0)strut(foot+f.z*.20f,apex+f.z*.20f,.072f,cool,light);
                for(int j=0;j<8;++j){
                    float u=(j+1)/8.f;
                    V node=mix(foot,apex,.56f+.43f*u);
                    V anchor=f.at(x+side*(2.2f+6.85f*u),1.94f,side*.80f);
                    strut(node,anchor,.061f,trim,.11f);
                }
            }
            block(f,x-s*1.35f,9.12f,0,.30f,.22f,.30f,warm,light,true);
        }
        for(int i=-15;i<=15;i++){
            block(f,i*2.f,1.94f,.82f,.06f,.37f,.08f,steel);
        }
        strut(f.at(-31,2.3f,.82f),f.at(31,2.3f,.82f),.085f,warm,light*.83f);
    }
    void ferry(float a,float r,float tilt,bool sail){
        Frame f(a,r,sea,tilt);
        const float h=.42f;
        V hull[]={f.at(-1.63f,h,.56f),f.at(1.13f,h,.56f),f.at(1.94f,h+.1f,0),
                  f.at(1.13f,h,-.56f),f.at(-1.63f,h,-.56f)};
        for(int i=0;i<5;i++){
            int j=(i+1)%5;
            V b=mix(f.origin,hull[i],.79f)-up*.44f;
            V c=mix(f.origin,hull[j],.79f)-up*.44f;
            quad(b,c,hull[j],hull[i],sail?trim:rgb(0xd87646));
            tri(f.at(0,h,0),hull[i],hull[j],concrete);
        }
        if(sail){
            V top=f.at(-.29f,h+3.83f,0),foot=f.at(-.29f,h,0);
            strut(foot,top,.055f,steel);
            V tack=f.at(-.23f,h+.31f,0),tip=f.at(1.66f,h+.33f,0),fold=f.at(.41f,h+1.2f,.25f);
            tri(tack,tip,fold,trim,.13f);tri(tip,top,fold,rgb(0xf4d3a8),.12f);
            tri(top,tack,fold,trim,.16f);
            tri(f.at(-1.58f,h+.5f,0),f.at(-.39f,h+.41f,0),f.at(-.4f,h+2.9f,0),rgb(0xe39056),.1f);
            block(f,-.29f,h+3.83f,0,.102f,.08f,.1f,warm,light);
        }else{
            block(f,-.34f,h,0,1.85f,.47f,.82f,seaGlass);
            block(f,-.34f,h+.47f,0,2.12f,.09f,1.04f,trim,0,true);
            for(int j=0;j<3;j++)
                face(f,-1.19f+j*.58f,-.71f+j*.58f,h+.12f,h+.39f,.42f,warm,light*.7f);
            block(f,-.7f,h+.56f,0,.39f,.18f,.23f,steel);
        }
    }
    void draw(){
        platform();coastline();skyline();viaduct();
        ferry(.36f,21,.23f,true);ferry(1.16f,16,-.36f,false);
        ferry(2.53f,21,-.45f,true);ferry(-2.26f,18,-.16f,false);
        if(busy){
            ferry(-.39f,14,.23f,false);ferry(1.85f,25,.15f,true);
        }
    }
};
} // namespace qscene::harbor

namespace qscene {
inline void buildCity(Mesh& dest,const Options& o){
    if(o.city!=1&&o.city!=2)return;
    dest.reserve(dest.size()+(o.city==2?94000u:57000u));
    harbor::World(dest,o).draw();
}
} // namespace qscene
