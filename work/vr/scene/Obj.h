#pragma once
#include "Types.h"
#include <charconv>
#include <string_view>
#include <locale>
#include <sstream>
#include <limits>
#include <set>
#include <array>
namespace qscene {
// Standalone Wavefront geometry. No material path resolution, scripts or
// external reads. Triangulate planar convex polygons, allow relative indices.
inline bool importObj(Mesh& mesh,const std::string& raw,const Options& o){
    constexpr size_t maxVertices=180000,maxTris=120000;
    if(raw.empty()||raw.size()>12*1024*1024||raw.find('\0')!=std::string::npos)return false;
    struct Point{V p,color;};
    std::vector<Point> points;
    std::vector<unsigned> indices,polygon;
    using Position=std::array<float,3>;
    auto position=[&](unsigned i){const V& p=points[i].p;return Position{p.x,p.y,p.z};};
    V lo{1e7f,1e7f,1e7f},hi{-1e7f,-1e7f,-1e7f};
    size_t at=raw.compare(0,3,"\xef\xbb\xbf")==0?3:0;
    auto next=[](std::string_view& line){
        auto start=line.find_first_not_of(" \t\r");
        if(start==std::string_view::npos){line={};return std::string_view{};}
        line.remove_prefix(start);
        auto end=line.find_first_of(" \t\r");
        auto token=line.substr(0,end);line.remove_prefix(token.size());return token;
    };
    auto scalar=[](std::string_view token,float& out){
        if(!token.empty()&&token.front()=='+')token.remove_prefix(1);
        if(token.empty()||token.size()>48)return false;
        auto last=token.data()+token.size();auto r=std::from_chars(token.data(),last,out);
        return r.ec==std::errc()&&r.ptr==last&&std::isfinite(out)&&std::abs(out)<1.e6f;
    };
    while(at<raw.size()){
        size_t end=raw.find('\n',at);if(end==std::string::npos)end=raw.size();
        if(end-at>65536)return false;
        auto s=std::string_view(raw).substr(at,end-at);at=end+1;s=s.substr(0,s.find('#'));
        auto k=next(s);if(k.empty())continue;
        if(k=="v"){
            if(points.size()>=maxVertices)return false;
            float n[7]{};size_t count=0;
            for(auto t=next(s);!t.empty();t=next(s)){
                if(count==7||!scalar(t,n[count++]))return false;
            }
            if(count!=3&&count!=4&&count!=6&&count!=7)return false;
            V p{n[0],n[1],n[2]},c{.75f,.84f,.90f};
            if(count>=6){
                if(n[3]<0||n[4]<0||n[5]<0||std::max({n[3],n[4],n[5]})>255.f)return false;
                c={n[3],n[4],n[5]};if(std::max({c.x,c.y,c.z})>1)c=c*(1.f/255);
            }
            points.push_back({p,c});
        }else if(k=="f"){
            polygon.clear();
            for(auto t=next(s);!t.empty();t=next(s)){
                t=t.substr(0,t.find('/'));if(t.empty()||t.size()>12||polygon.size()>=1024)return false;
                int i=0;auto r=std::from_chars(t.data(),t.data()+t.size(),i);
                if(r.ec!=std::errc()||r.ptr!=t.data()+t.size()||!i)return false;
                if(i<0)i+=int(points.size())+1;
                if(i<1||i>int(points.size()))return false;
                polygon.push_back(unsigned(i-1));
            }
            if(polygon.size()<3||indices.size()/3+polygon.size()-2>maxTris)return false;
            // Anchor each convex face at the same geometric corner even if
            // the exporter changed indices or reversed the order of a quad.
            auto first=std::min_element(polygon.begin(),polygon.end(),[&](unsigned a,unsigned b){
                return position(a)<position(b);
            });
            std::rotate(polygon.begin(),first,polygon.end());
            for(size_t j=2;j<polygon.size();j++)
                indices.insert(indices.end(),{polygon[0],polygon[j-1],polygon[j]});
        }
    }
    if(indices.empty())return false;
    for(auto i:indices){
        const auto p=points[i].p;
        lo={std::min(lo.x,p.x),std::min(lo.y,p.y),std::min(lo.z,p.z)};
        hi={std::max(hi.x,p.x),std::max(hi.y,p.y),std::max(hi.z,p.z)};
    }
    const float longest=std::max({hi.x-lo.x,hi.y-lo.y,hi.z-lo.z});
    if(longest<1.e-6f)return false;
    const V middle=(lo+hi)*.5f,center{o.x,o.y,o.z};
    const Q rotation=yaw(o.angle*PI/180.f);
    for(auto& p:points)p.p=rot(rotation,(p.p-middle)*(o.size/longest))+center;
    // Both sides render. Keep the first triangle and its vertex colors.
    // Compare exact post-transform positions to preserve intentional thin gaps.
    std::set<std::array<Position,3>> faces;
    size_t begin=mesh.size();mesh.reserve(begin+indices.size());
    for(size_t i=0;i<indices.size();i+=3){
        auto& a=points[indices[i]];auto& b=points[indices[i+1]];auto& c=points[indices[i+2]];
        V n=cross(b.p-a.p,c.p-a.p);float l=len(n);
        if(l<1.e-10f)continue;n=n*(1.f/l);
        std::array<Position,3> key={position(indices[i]),position(indices[i+1]),position(indices[i+2])};
        std::sort(key.begin(),key.end());
        if(!faces.insert(key).second)continue;
        mesh.push_back({a.p,n,a.color,0});mesh.push_back({b.p,n,b.color,0});mesh.push_back({c.p,n,c.color,0});
    }
    return mesh.size()>begin;
}
}
