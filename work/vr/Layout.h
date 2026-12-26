#pragma once
#include <openxr/openxr.h>
#include <cmath>
#include <algorithm>
#include <fstream>
#include <filesystem>
#include <iomanip>
#include <array>
#include <vector>
#include <numeric>
#include <string>
namespace fs = std::filesystem;
using V = XrVector3f;
using Q = XrQuaternionf;
using Pose = XrPosef;
constexpr float PI=3.14159265f;
constexpr Q IQ{0,0,0,1};
constexpr V FWD{0,0,-1};
constexpr V UP{0,1,0};
inline V operator+(V a,V b){return {a.x+b.x,a.y+b.y,a.z+b.z};}
inline V operator-(V a,V b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
inline V operator*(V a,float t){return {a.x*t,a.y*t,a.z*t};}
inline float dot(V a,V b){return a.x*b.x+a.y*b.y+a.z*b.z;}
inline V cross(V a,V b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline float len(V a){return std::sqrt(dot(a,a));}
inline V unit(V a){auto l=len(a);return l<1e-5f?FWD:a*(1/l);}
inline Q inv(Q a){return {-a.x,-a.y,-a.z,a.w};}
inline Q mul(Q a,Q b){return {a.w*b.x+a.x*b.w+a.y*b.z-a.z*b.y,a.w*b.y+a.y*b.w+a.z*b.x-a.x*b.z,a.w*b.z+a.z*b.w+a.x*b.y-a.y*b.x,a.w*b.w-a.x*b.x-a.y*b.y-a.z*b.z};}
inline V rot(Q q,V v){V k{q.x,q.y,q.z};V t=cross(k,v)*2;return v+t*q.w+cross(k,t);}
inline Q yaw(float t){return {0,std::sin(t*.5f),0,std::cos(t*.5f)};}
inline Q pitch(float t){return {std::sin(t*.5f),0,0,std::cos(t*.5f)};}
inline Q facing(V delta){auto a=unit(delta);return mul(yaw(std::atan2(-a.x,-a.z)),pitch(std::asin(std::clamp(a.y,-.997f,.997f))));}
struct Hit {
  int panel=-1;float u=-1,v=-1,t=0;
  bool valid()const{return panel>=0&&u>=0&&u<=1&&v>=0&&v<=1;}
};
inline float quatLen2(Q q){return q.x*q.x+q.y*q.y+q.z*q.z+q.w*q.w;}
inline Q safeRotation(Q q){
  float d=quatLen2(q);if(!(d>.00001f)||!std::isfinite(d))return IQ;
  float k=1.f/std::sqrt(d);return {q.x*k,q.y*k,q.z*k,q.w*k};
}
struct Tile {
  V c{};float h=1;Q orientation=IQ;
};
struct Board {
  Pose pose{IQ,{}};float w=1,h=1;
  Hit pick(Pose ray,int id) const {
    auto r=inv(pose.orientation);
    V p=rot(r,ray.position-pose.position);
    V d=rot(r,rot(ray.orientation,FWD));
    if(p.z<.001f||d.z>-.002f)return {};
    float t=-p.z/d.z;V l=p+d*t;
    return {id,.5f+l.x/w,.5f-l.y/h,t};
  }
};
inline float dead(float t){return std::copysign(std::max(0.f,std::abs(t)-.22f)/.78f,t);}
constexpr int MaxScreens=6, MaxPanels=MaxScreens+2, KeyPanel=MaxPanels;
constexpr int MobilePanel=KeyPanel+1,PanelSlots=MobilePanel+1;
inline bool isPc(int id){return id==0||(id>=3&&id<MaxPanels);}
struct Layout {
  Pose anchor{IQ,{}};
  Tile tiles[PanelSlots];
  bool keyboardShown=false,mobileShown=false;
  float ratios[PanelSlots]={16.f/9,672.f/768,2048.f/312};
  int visibleCount()const{return count+int(keyboardShown)+int(mobileShown);}
  int visibleId(int n)const{return n<count?n:n==count&&keyboardShown?KeyPanel:MobilePanel;}
  int count=3;
  std::vector<int> screenIds{0};
  bool swapped=false;
  std::vector<int> order{0,1,2}; // retained for compatibility with saved layouts only
  void topology(const std::vector<int>& ids) {
    screenIds=ids;count=(int)ids.size()+2;
    for(int id:ids)if(!ratios[id])ratios[id]=16.f/9;
    reset(swapped);
  }
  struct Grip {
    int hand=-1,id=-1;
    float u=.5f,v=.5f,dist=1;
    Q fromHand=IQ;
    float minRadius=.52f,maxRadius=4.8f;
  }grip[2];
  Layout(){reset();}
  int mask(int i)const{int m=0;for(int k=0;k<2;k++)if(grip[k].id==i)m|=1<<k;return m;}
  void release(int k){grip[k]={};}
  void cancel(){release(0);release(1);}
  void center(Pose head){
    cancel();V dir=rot(head.orientation,FWD);
    anchor={yaw(std::atan2(-dir.x,-dir.z)),head.position};
  }
  void reset(bool swap=false){
    cancel();swapped=swap;
    std::vector<int> line=screenIds;
    if(swap)line.insert(line.begin(),1);else line.push_back(1);
    order=line;order.push_back(2);
    int pc=count-2;
    float radius=pc==1?1.58f:1.69f;
    float scale=pc<=2?1.f:std::max(.54f,2.45f/pc);
    float angle=0;
    std::vector<float> half;
    for(int i:line){
      float size=i==1?std::min(1.09f,1.04f/ratios[i]):std::min(1.05f,(pc==1?1.84f:1.65f)/ratios[i]);
      tiles[i].h=std::clamp(size*scale,.26f,2.6f);
      float halfwidth=atanf(tiles[i].h*ratios[i]/(2*radius));
      half.push_back(halfwidth);angle-=halfwidth;
    }
    angle-=.018f*(line.size()-1);
    for(size_t k=0;k<line.size();k++){
      angle+=half[k];
      tiles[line[k]].c={sinf(angle)*radius,-.018f,-cosf(angle)*radius};
      angle+=half[k]+.036f;
    }
    ratios[KeyPanel]=1600.f/700;
    if(ratios[MobilePanel]<=0)ratios[MobilePanel]=.46f;
    V mobileCenter{1.43f,-.055f,-.51f};
    tiles[MobilePanel]={mobileCenter,.895f,facing(mobileCenter)};
    tiles[KeyPanel]={{0,-.92f,-.82f},.49f};
    tiles[2]={{0,-.754f,-1.33f},.2535f};
    for(int i=0;i<count;i++)tiles[i].orientation=facing(tiles[i].c);
    tiles[KeyPanel].orientation=facing(tiles[KeyPanel].c);
  }
  void aspect(int id,int w,int h){if(w>0&&h>0)ratios[id]=std::clamp(float(w)/h,.18f,10.f);}
  Board board(int i)const{
    auto &p=tiles[i];
    float h=std::min(p.h,(i==2?2.9f:4.8f)/ratios[i]);
    return {{mul(anchor.orientation,p.orientation),anchor.position+rot(anchor.orientation,p.c)},h*ratios[i],h};
  }
  Hit pick(Pose ray)const{
    Hit closest;
    for(int n=0;n<visibleCount();++n){
      int i=visibleId(n);
      Hit hit=board(i).pick(ray,i);
      if(hit.valid()&&hit.t>0&&(closest.panel<0||hit.t<closest.t))closest=hit;
    }
    return closest;
  }
  bool grab(int k,Pose ray,Hit hit){
    if(k<0||k>1||!hit.valid()||(hit.panel>=count&&hit.panel!=KeyPanel&&!(mobileShown&&hit.panel==MobilePanel))||mask(hit.panel)||
       !(hit.t>0)||!std::isfinite(hit.t))return false;
    // Keep the initial angular offset and the exact point under the pointer.
    Q relative=safeRotation(mul(inv(ray.orientation),board(hit.panel).pose.orientation));
    float radius=len(tiles[hit.panel].c);
    grip[k]={k,hit.panel,hit.u,hit.v,hit.t,relative,std::min(radius,.52f),std::max(radius,4.8f)};return true;
  }
  void move(int k,Pose ray,float sx,float sy,float dt){
    auto& g=grip[k];if(g.id<0)return;
    dt=std::clamp(dt,0.f,.05f);auto& t=tiles[g.id];
    if(std::abs(sx)>std::abs(sy))sy=0;else sx=0;
    auto start=t;
    g.dist=std::clamp(g.dist+dead(sy)*dt*1.4f,std::min(g.dist,.20f),std::max(g.dist,4.9f));
    bool bar=g.id==2;
    t.h=std::clamp(t.h*expf(dead(sx)*dt*.86f),bar?.15f:.25f,bar?.435f:g.id==KeyPanel?1.25f:std::min(2.7f,4.8f/ratios[g.id]));
    const Q world=safeRotation(mul(ray.orientation,g.fromHand));
    t.orientation=safeRotation(mul(inv(anchor.orientation),world));
    const V contact=ray.position+rot(ray.orientation,FWD)*g.dist;
    const auto b=board(g.id);
    const V pivot{(g.u-.5f)*b.w,(.5f-g.v)*b.h,0};
    const V c=rot(inv(anchor.orientation),contact-anchor.position)-rot(t.orientation,pivot);
    float radius=len(c);
    if(!std::isfinite(radius+t.h)||radius<.001f){t=start;return;}
    t.c=c*(std::clamp(radius,g.minRadius,g.maxRadius)/radius);
  }
  bool load(const fs::path& f){
    std::ifstream in(f);std::string tag;Layout tmp=*this;
    if(!(in>>tag>>tmp.swapped))return false;
    int n=3;
    const bool rotated=tag=="QDesk5";
    auto readOrientation=[&](Tile& t){
      Q q{};if(!(in>>q.x>>q.y>>q.z>>q.w))return false;
      float len2=quatLen2(q);if(!std::isfinite(len2)||len2<.5f||len2>1.5f)return false;
      t.orientation=safeRotation(q);return true;
    };
    if(tag=="QDesk3"||tag=="QDesk4"||rotated){if(!(in>>n))return false;}
    else if(tag!="QDesk2")return false;
    if(n!=count||n<3||n>MaxPanels)return false;
    bool used[MaxPanels]{};
    for(int& i:tmp.order){if(!(in>>i)||i<0||i>=count||used[i])return false;used[i]=true;}
    for(int i=0;i<count;i++){
      auto& t=tmp.tiles[i];auto& c=t.c;
      if(!(in>>c.x>>c.y>>c.z>>t.h)||!std::isfinite(len(c)+t.h)||len(c)<.34f||len(c)>5.01f||
        t.h<(i==2?.09f:.24f)||t.h>(i==2?.45f:2.71f))return false;
      if(rotated&&!readOrientation(t))return false;
    }
    if(tag!="QDesk4"&&!rotated){auto& b=tmp.tiles[2];b.h=std::clamp(1.5f*b.h,.15f,.435f);b.c.y-=b.h/6;}
    std::string marker;Tile key{};auto& c=key.c;
    if(in>>marker&&marker=="Keyboard"&&in>>c.x>>c.y>>c.z>>key.h&&std::isfinite(len(c)+key.h)&&
      len(c)>=.34f&&len(c)<=5.01f&&key.h>=.24f&&key.h<=1.26f){
      if(rotated&&!readOrientation(key))return false;
      tmp.tiles[KeyPanel]=key;
    }else if(rotated)return false;
    if(rotated&&in>>marker&&marker=="Mobile"){
      Tile t{};auto& p=t.c;
      if(in>>p.x>>p.y>>p.z>>t.h&&std::isfinite(len(p)+t.h)&&len(p)>=.34f&&len(p)<=5.01f&&
         t.h>=.24f&&t.h<=2.71f&&readOrientation(t))tmp.tiles[MobilePanel]=t;
    }
    if(!rotated){
      for(int i=0;i<count;i++)tmp.tiles[i].orientation=facing(tmp.tiles[i].c);
      tmp.tiles[KeyPanel].orientation=facing(tmp.tiles[KeyPanel].c);
    }
    tiles[KeyPanel]=tmp.tiles[KeyPanel];tiles[MobilePanel]=tmp.tiles[MobilePanel];
    cancel();std::copy(tmp.tiles,tmp.tiles+count,tiles);swapped=tmp.swapped;order=tmp.order;return true;
  }
  bool save(const fs::path& f)const{
    std::ofstream out(f);out<<"QDesk5 "<<swapped<<" "<<count<<"\n";
    for(int i:order)out<<i<<" ";
    out<<"\n"<<std::setprecision(9);
    auto write=[&](const Tile& t){
      auto q=t.orientation;
      out<<t.c.x<<" "<<t.c.y<<" "<<t.c.z<<" "<<t.h<<" "<<q.x<<" "<<q.y<<" "<<q.z<<" "<<q.w<<"\n";
    };
    for(int i=0;i<count;i++)write(tiles[i]);
    out<<"Keyboard ";write(tiles[KeyPanel]);
    out<<"Mobile ";write(tiles[MobilePanel]);
    return bool(out.flush());
  }
};
