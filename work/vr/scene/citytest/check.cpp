#include "../City.h"
#include "../Obj.h"
#include <iostream>
#include <cstring>
using namespace qscene;
static void check(bool ok){if(!ok)std::exit(2);}
static void save(const char* name,const Mesh& m){
    std::ofstream f(name,std::ios::binary);
    f.write((char*)m.data(),m.size()*sizeof(Vertex));
}
int main(){
    Options o;Mesh m(1);
    buildCity(m,o);check(m.size()==1);m.clear();
    for(int c=1;c<=2;c++){
        unsigned minCount=100000,maxCount=0;
        float limit=0,minimumArea=1.f;
        for(int i=0;i<120;i++){
            o=Options{};o.seed=i;o.sky=i%4;o.weather=i%3;o.city=c;
            m.clear();buildCity(m,o);
            check(!m.empty()&&(m.size()%3)==0);
            unsigned count=unsigned(m.size()/3);
            minCount=std::min(minCount,count);maxCount=std::max(maxCount,count);
            for(auto& v:m){
                auto rgb=v.color;
                check(rgb.x>=0&&rgb.y>=0&&rgb.z>=0&&rgb.x<=1&&rgb.y<=1&&rgb.z<=1&&v.glow>=0&&v.glow<=1);
                check(std::abs(len(v.n)-1)<.0001f&&len(v.p)<100);
                if(v.p.y>-1.38f)check(v.p.x*v.p.x+v.p.z*v.p.z>=35.f);
                limit=std::max(limit,len(v.p));
            }
            for(unsigned j=0;j<m.size();j+=3){
                V n=cross(m[j+1].p-m[j].p,m[j+2].p-m[j].p);
                check(dot(n,m[j].n)>0);
                minimumArea=std::min(minimumArea,len(n));
            }
            if(i==42){
                Mesh n;buildCity(n,o);
                check(m.size()==n.size()&&!std::memcmp(m.data(),n.data(),n.size()*sizeof(Vertex)));
                std::cout<<"seed42: "<<count<<"\n";
            }
        }
        std::cout<<"City "<<c<<" triangles "<<minCount<<".."<<maxCount<<", max distance "<<limit<<", min double area "<<minimumArea<<"\n";
    }
    o=Options{};o.city=2;
    for(int i=1;i<=3;i++){
        o.sky=i;m.clear();buildCity(m,o);save(i==1?"day.bin":i==2?"sunset.bin":"night.bin",m);
    }
    if(fs::exists("../sample.obj")){
        std::ifstream f("../sample.obj",std::ios::binary);
        std::string data((std::istreambuf_iterator<char>(f)),std::istreambuf_iterator<char>());
        o.x=o.y=o.z=0;
        m.clear();check(importObj(m,data,o));
        std::cout<<"Model "<<m.size()/3<<" triangles\n";save("isle.bin",m);
    }
}
