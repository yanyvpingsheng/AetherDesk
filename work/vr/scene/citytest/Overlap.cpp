// Offline mesh lint. Search a bounding-volume hierarchy, reject unequal
// planes in world space, then clip projected triangles to measure shared area.
#include "../City.h"
#include <iostream>
#include <cstdio>
#include <numeric>
#include <vector>
using namespace qscene;
struct Box {
    float lo[3]{1e9f,1e9f,1e9f},hi[3]{-1e9f,-1e9f,-1e9f};
    void add(V p){
        float x[]{p.x,p.y,p.z};
        for(int j=0;j<3;j++){lo[j]=std::min(lo[j],x[j]);hi[j]=std::max(hi[j],x[j]);}
    }
    void add(const Box& other){
        for(int j=0;j<3;j++){lo[j]=std::min(lo[j],other.lo[j]);hi[j]=std::max(hi[j],other.hi[j]);}
    }
    bool hit(const Box& b,float pad)const{
        for(int j=0;j<3;j++)if(lo[j]>b.hi[j]+pad||hi[j]<b.lo[j]-pad)return false;
        return true;
    }
};
struct Pt {double x,y;};
static double side(Pt p,Pt a,Pt b){return (b.x-a.x)*(p.y-a.y)-(p.x-a.x)*(b.y-a.y);}
struct Tri{
    Box box;
    V p[3],n,center;
    float kind;
    int index;
    Tri(const Vertex* a,int id):kind(a->glow),index(id){
        for(int i=0;i<3;i++){p[i]=a[i].p;box.add(p[i]);}
        center=(p[0]+p[1]+p[2])*(1.f/3);
        V cr=cross(p[1]-p[0],p[2]-p[0]);n=cr*(1.f/len(cr));
    }
    double overlap(const Tri& b,float eps)const{
        if(!box.hit(b.box,eps)||std::abs(dot(n,b.n))<.999995f)return 0;
        for(int i=0;i<3;i++)if(std::abs(dot(n,b.p[i]-p[0]))>eps||std::abs(dot(b.n,p[i]-b.p[0]))>eps)return 0;
        float x=std::abs(n.x),y=std::abs(n.y),z=std::abs(n.z);
        auto project=[&](V v)->Pt{
            if(x>=y&&x>=z)return {v.y,v.z};
            if(y>=z)return {v.z,v.x};
            return {v.x,v.y};
        };
        Pt a[10],r[10],q[3];
        for(int i=0;i<3;i++){a[i]=project(p[i]);q[i]=project(b.p[i]);}
        double turn=side(q[0],q[1],q[2])<0?-1.:1.;
        int k=3;
        for(int i=0;i<3&&k>2;i++){
            int m=0;
            for(int j=0;j<k;j++){
                Pt s=a[j],t=a[(j+1)%k];
                double da=turn*side(s,q[i],q[(i+1)%3]),db=turn*side(t,q[i],q[(i+1)%3]);
                if(da>=0)r[m++]=s;
                if((da<0)!=(db<0)){
                    double l=da/(da-db);
                    r[m++]={s.x+l*(t.x-s.x),s.y+l*(t.y-s.y)};
                }
            }
            std::copy(r,r+m,a);k=m;
        }
        double area=0;
        for(int j=1;j+1<k;j++)area+=side(a[0],a[j],a[j+1]);
        return std::abs(area)*.5/std::max(x,std::max(y,z));
    }
};
struct Node {Box bounds;int begin=0,end=0,left=-1,right=-1;};
struct Scanner {
    std::vector<Tri> tris;
    std::vector<Node> nodes;
    struct Match{int a,b;double area;};
    std::vector<Match> matches;
    float eps;
    int build(int first,int limit){
        int me=int(nodes.size());
        Node n;n.begin=first;n.end=limit;
        for(int i=first;i<limit;i++)n.bounds.add(tris[i].box);
        nodes.push_back(n);
        if(limit-first<=12)return me;
        int axis=0;
        auto extent=[&](int j){return n.bounds.hi[j]-n.bounds.lo[j];};
        for(int j=1;j<3;j++)if(extent(j)>extent(axis))axis=j;
        auto mid=(first+limit)/2;
        auto c=[&](V p){return axis==0?p.x:axis==1?p.y:p.z;};
        std::nth_element(tris.begin()+first,tris.begin()+mid,tris.begin()+limit,[&](const Tri& a,const Tri& b){return c(a.center)<c(b.center);});
        int l=build(first,mid),r=build(mid,limit);
        nodes[me].left=l;nodes[me].right=r;return me;
    }
    void find(int i,int node){
        const auto& n=nodes[node];
        if(n.end<=i+1||!n.bounds.hit(tris[i].box,eps))return;
        if(n.left>=0){find(i,n.left);find(i,n.right);return;}
        for(int j=std::max(i+1,n.begin);j<n.end;j++){
            double a=tris[i].overlap(tris[j],eps);
            if(a>1.e-7)matches.push_back({i,j,a});
        }
    }
    size_t run(const Mesh& m,float tolerance,int amount){
        eps=tolerance;
        tris.reserve(m.size()/3);
        for(size_t i=0;i<m.size();i+=3)tris.emplace_back(&m[i],int(i/3));
        int root=build(0,int(tris.size()));
        for(int i=0;i<int(tris.size());i++)find(i,root);
        std::sort(matches.begin(),matches.end(),[](Match a,Match b){return a.area>b.area;});
        int i=0;
        for(auto& pair:matches){
            if(i++>=amount)break;
            auto& a=tris[pair.a];auto& b=tris[pair.b];
            printf("%09.3f cm2  %d/%d  %.3f %.3f %.3f / %.3f %.3f %.3f   n %.2f %.2f %.2f  mat %.2f %.2f\n",
              pair.area*10000,a.index,b.index,a.center.x,a.center.y,a.center.z,b.center.x,b.center.y,b.center.z,
              a.n.x,a.n.y,a.n.z,a.kind,b.kind);
        }
        return matches.size();
    }
};
int main(int argc,char** argv){
    int id=argc>1?atoi(argv[1]):0;
    unsigned seed=argc>2?unsigned(atoi(argv[2])):51;
    int amount=argc>3?atoi(argv[3]):12;
    float eps=argc>4?float(atof(argv[4])):.00006f;
    int failures=0;
    for(int k=1;k<=themeCount;k++){
        if(id&&id!=k)continue;
        Options o;o.seed=seed;o.sky=defaultSky(Theme(k));selectTheme(o,Theme(k));
        Mesh m;buildCity(m,o);
        size_t pairs=Scanner{}.run(m,eps,amount);
        printf("Theme %d seed %u triangles %zu coplanar pairs %zu\n",k,seed,m.size()/3,pairs);
        failures+=pairs>0;
    }
    return failures?1:0;
}
