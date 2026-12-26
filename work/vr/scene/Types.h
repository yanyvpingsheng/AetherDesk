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
// The first desktop stores city=0..2 and an unsigned seed. Preserve its hot
// module ABI and its INI reader. Reserve two seed ranges for additional worlds
// only when city=2. Ordinary untagged scenes keep their existing seeds.
enum class Theme:unsigned { Empty=0,Lane=1,Festival=2,Forest=3,Library=4 };
inline Theme theme(const Options& o){
    if(o.city==2){
        if((o.seed>>20)==0xae1)return Theme::Forest;
        if((o.seed>>20)==0xae2)return Theme::Library;
        return Theme::Festival;
    }
    return o.city==1?Theme::Lane:Theme::Empty;
}
inline unsigned variation(const Options& o){
    return theme(o)>=Theme::Forest?o.seed&0xfffffu:o.seed;
}
inline void selectTheme(Options& o,Theme t){
    unsigned n=variation(o);
    o.city=t==Theme::Empty?0:t==Theme::Lane?1:2;
    if(t==Theme::Forest||t==Theme::Library)
        o.seed=(t==Theme::Forest?0xae100000u:0xae200000u)|(n&0xfffffu);
    else o.seed=t==Theme::Festival&&((n>>20)==0xae1||(n>>20)==0xae2)?n&0xfffffu:n;
}
struct Vertex{V p,n,color;float glow;};
using Mesh=std::vector<Vertex>;
inline bool same(const Options& a,const Options& b)noexcept{
    return a.sky==b.sky&&a.weather==b.weather&&a.city==b.city&&a.model==b.model&&a.seed==b.seed&&
        a.x==b.x&&a.y==b.y&&a.z==b.z&&a.size==b.size&&a.angle==b.angle&&a.pack==b.pack;
}
} // namespace qscene
