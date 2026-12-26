#pragma once
// Shared solids for the two observation rooms. All lengths in metres.
namespace qscene::studio {
using namespace harbor;
using harbor::Frame;
constexpr V X{1,0,0},Z{0,0,1};
struct Kit : World {
    using World::World;
    void cuboid(V p,V size,unsigned c,float gl=0,float angle=0){
        Frame f(0,0,0,angle);f.origin=p;
        // Snow is outside the room. Keep inside surfaces independent of weather.
        block(f,0,-.5f*size.y,0,size.x,size.y,size.z,rgb(c),gl,true);
    }
    void tube(V a,V b,float r,float end,unsigned c,float gl=0,int N=10,bool caps=false){
        V dir=unit(b-a),x=unit(cross(dir,std::abs(dir.y)>.9f?Z:up)),z=cross(dir,x);
        auto ray=[&](int i){float t=tau*(i%N)/N;return x*std::cos(t)+z*std::sin(t);};
        V u=ray(0);
        for(int i=1;i<=N;i++){
            V v=ray(i);
            quad(a+u*r,a+v*r,b+v*end,b+u*end,rgb(c),gl);
            if(caps){tri(a,a+v*r,a+u*r,rgb(c),gl);tri(b,b+u*end,b+v*end,rgb(c),gl);}
            u=v;
        }
    }
    // Sample a parallel section of a planar curve. Neighbours share their
    // full end rings even on the inside of a bend.
    template<class Path> void sweep(Path path,int first,int last,V side,float r,unsigned color,float gl,int N=8){
        auto vertex=[&](int k,int j){
            V tangent=unit(path(k+1)-path(k-1));
            V radial=unit(cross(tangent,side));
            float a=tau*(j%N)/N;
            return path(k)+(side*std::cos(a)+radial*std::sin(a))*r;
        };
        for(int k=first;k<last;k++)for(int j=0;j<N;j++)
            quad(vertex(k,j),vertex(k,j+1),vertex(k+1,j+1),vertex(k+1,j),rgb(color),gl);
    }
    // A smooth superellipsoid permits rounded cushions with defined corners.
    static float power(float f,float e){return std::copysign(std::pow(std::abs(f),e),f);}
    void oval(V center,V r,unsigned c,float gl=0,int N=12,int M=6,float shape=1,float turn=0){
        auto p=[&](int i,int j){
            if(j==0||j==M)return center+up*(j?r.y:-r.y);
            float b=PI*(float(j)/M-.5f),a=tau*(i%N)/N;
            float u=power(std::cos(b),shape),dx=r.x*power(std::cos(a),shape)*u,dz=r.z*power(std::sin(a),shape)*u;
            return center+V{std::cos(turn)*dx-std::sin(turn)*dz,r.y*power(std::sin(b),shape),std::sin(turn)*dx+std::cos(turn)*dz};
        };
        for(int j=0;j<M;j++){
            V l=p(0,j),t=p(0,j+1);
            for(int i=1;i<=N;i++){
                V b=p(i,j),u=p(i,j+1);
                if(j)tri(l,u,b,rgb(c),gl);
                if(j+1<M)tri(l,t,u,rgb(c),gl);
                l=b;t=u;
            }
        }
    }
    void hoop(V center,V a,V b,float radius,float width,unsigned c,float gl,int steps=64){
        auto p=[&](int i,float r){float t=tau*(i%steps)/steps;return center+(a*std::cos(t)+b*std::sin(t))*r;};
        for(int i=0;i<steps;i++)
            quad(p(i,radius),p(i,radius+width),p(i+1,radius+width),p(i+1,radius),rgb(c),gl);
    }
};
}
