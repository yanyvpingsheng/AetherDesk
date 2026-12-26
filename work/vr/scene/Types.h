#pragma once
#include "../Layout.h"
#include <vector>
#include <cstdint>
namespace qscene {
struct Look {
    float exposure=1,contrast=1,saturation=1,fog=1;
    float red=1,green=1,blue=1,glow=1;
    float sunlight=1,reflection=1,texture=0,scale=1;
};
struct Options {
    int sky=0,weather=0,city=0;
    bool model=false;
    unsigned seed=42;
    // Model centre in seat-relative metres, longest extent, yaw in degrees.
    float x=-2.75f,y=.70f,z=-4.3f,size=2.2f,angle=25.f;
    std::wstring pack;
    bool enabled()const noexcept{return sky!=0||weather!=0||city!=0||model;}
};
// Keep city=0..2 and the original binary Options contract. Only the
// extended worlds use a tagged seed with a 20-bit per-world variation.
enum class Theme:unsigned {
    Empty,Lane,Festival,Forest,Library,Courtyard,Penthouse,Resort,Cabin,Atelier,Station,Skies,Aquarium
};
constexpr int themeCount=int(Theme::Aquarium);
inline int defaultSky(Theme t){
    switch(t){
    case Theme::Forest:case Theme::Courtyard:case Theme::Station:case Theme::Skies:case Theme::Aquarium:return 1;
    case Theme::Atelier:case Theme::Resort:return 2;
    default:return 3;
    }
}
inline bool indoor(Theme t){
    return t==Theme::Library||t==Theme::Penthouse||t==Theme::Cabin||t==Theme::Atelier||t==Theme::Aquarium;
}
inline bool tagged(unsigned n){return (n>>20)>=0xae1u&&(n>>20)<=0xae0u+themeCount-2;}
inline Theme theme(const Options& o){
    if(o.city==2)return tagged(o.seed)?Theme((o.seed>>20)-0xae0u+2):Theme::Festival;
    return o.city==1?Theme::Lane:Theme::Empty;
}
inline unsigned variation(const Options& o){
    return theme(o)>=Theme::Forest?o.seed&0xfffffu:o.seed;
}
inline void selectTheme(Options& o,Theme t){
    unsigned n=variation(o);
    o.city=t==Theme::Empty?0:t==Theme::Lane?1:2;
    if(t>=Theme::Forest)o.seed=((0xae0u+unsigned(t)-2)<<20)|(n&0xfffffu);
    else o.seed=t==Theme::Festival&&tagged(n)?n&0xfffffu:n;
}
struct Vertex{V p,n,color;float glow;};
using Mesh=std::vector<Vertex>;
inline bool same(const Options& a,const Options& b)noexcept{
    return a.sky==b.sky&&a.weather==b.weather&&a.city==b.city&&a.model==b.model&&a.seed==b.seed&&
        a.x==b.x&&a.y==b.y&&a.z==b.z&&a.size==b.size&&a.angle==b.angle&&a.pack==b.pack;
}
} // namespace qscene
