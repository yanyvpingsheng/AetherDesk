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
struct Vertex{V p,n,color;float glow;};
using Mesh=std::vector<Vertex>;
inline bool same(const Options& a,const Options& b)noexcept{
    return a.sky==b.sky&&a.weather==b.weather&&a.city==b.city&&a.model==b.model&&a.seed==b.seed&&
        a.x==b.x&&a.y==b.y&&a.z==b.z&&a.size==b.size&&a.angle==b.angle&&a.pack==b.pack;
}
} // namespace qscene
