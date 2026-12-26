#include "../City.h"
#include "../Obj.h"
#include <iostream>
#include <cstring>
using namespace qscene;
#define check(ok) do {if(!(ok)){std::cerr<<"Invalid mesh at line "<<__LINE__<<": "<<#ok<<"\n";std::exit(2);}}while(0)
static void save(const char* name,const Mesh& m){
    std::ofstream f(name,std::ios::binary);
    f.write((char*)m.data(),m.size()*sizeof(Vertex));
}
int main(){
    Options o;Mesh m(1);
    buildCity(m,o);check(m.size()==1);m.clear();
    const std::string square="v 0 0 0\nv 1 0 0\nv 1 1 0\nv 0 1 0\n";
    check(importObj(m,square+square+"f 1 2 3 4\nf 3 2 1 4\nf -2 -1 -4 -3\nf 7 6 5\n",o));
    check(m.size()==6);m.clear();
    check(importObj(m,square+"v 0 0 .0001\nv 1 0 .0001\nv 1 1 .0001\nf 1 2 3\nf 7 6 5\n",o));
    check(m.size()==6);m.clear();
    for(int c=1;c<=themeCount;c++){
        unsigned minCount=1000000,maxCount=0;
        float limit=0,minimumArea=1.f;
        for(int i=0;i<120;i++){
            o=Options{};o.seed=i;o.sky=i%4;o.weather=i%3;selectTheme(o,Theme(c));check(theme(o)==Theme(c));
            m.clear();buildCity(m,o);
            check(!m.empty()&&(m.size()%3)==0&&m.size()<=390000);
            unsigned count=unsigned(m.size()/3);
            minCount=std::min(minCount,count);maxCount=std::max(maxCount,count);
            // Library leather highlights use linear gains up to 1.33 * 1.06 * 1.26
            // before lighting. The shader maps the final display values.
            for(auto& v:m){
                auto rgb=v.color;
                const float maxColor=c==4&&v.glow==-7?1.33f*1.06f*1.26f:1.f;
                check(rgb.x>=0&&rgb.y>=0&&rgb.z>=0&&rgb.x<=maxColor&&rgb.y<=maxColor&&rgb.z<=maxColor&&v.glow>=-23&&v.glow<=1);
                check(std::abs(len(v.n)-1)<.0001f&&len(v.p)<260);
                if(std::abs(v.p.y)<.65f)check(v.p.x*v.p.x+v.p.z*v.p.z>=4.f);
                limit=std::max(limit,len(v.p));
            }
            for(unsigned j=0;j<m.size();j+=3){
                V n=cross(m[j+1].p-m[j].p,m[j+2].p-m[j].p);
                check(len(n)>1.e-10f);
                minimumArea=std::min(minimumArea,len(n));
            }
            if(i==42){
                Mesh n;buildCity(n,o);
                check(m.size()==n.size()&&!std::memcmp(m.data(),n.data(),n.size()*sizeof(Vertex)));
                std::cout<<"seed42: "<<count<<"\n";
            }
        }
        std::cout<<"Theme "<<c<<" triangles "<<minCount<<".."<<maxCount<<", max distance "<<limit<<", min double area "<<minimumArea<<"\n";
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
