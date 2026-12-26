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
};
} // namespace qscene::harbor

#include "LanternLane.h"
#include "Forest.h"
#include "Library.h"
#include "Chalet.h"
#include "Skies.h"
#include "Courtyard.h"
#include "Penthouse.h"
#include "Oceanarium.h"
#include "Resort.h"
#include "Station.h"
#include "Atelier.h"

namespace qscene {
inline void buildCity(Mesh& dest,const Options& o){
    auto t=theme(o);
    if(t==Theme::Empty)return;
    dest.reserve(dest.size()+364000u);
    Options cfg=o;cfg.seed=variation(o);
    if(t==Theme::Forest)grove::Forest(dest,cfg).draw();
    else if(t==Theme::Library)astral::Library(dest,cfg).draw();
    else if(t==Theme::Cabin)alpine::draw(dest,cfg);
    else if(t==Theme::Aquarium)pelagic::draw(dest,cfg);
    else if(t==Theme::Resort)resort::draw(dest,cfg);
    else if(t==Theme::Courtyard)yard::draw(dest,cfg);
    else if(t==Theme::Penthouse)penthouse::draw(dest,cfg);
    else if(t==Theme::Skies)skies::draw(dest,cfg);
    else if(t==Theme::Station)station::draw(dest,cfg);
    else if(t==Theme::Atelier)atelier::draw(dest,cfg);
    else lane::Lane(dest,cfg).draw();
}
}
