#pragma once
#include "Studio.h"

namespace qscene::pelagic {
using namespace studio;
struct Lagoon : Kit {
    using Kit::Kit;
    static constexpr float cetacean=-19;
    void whale(V center,float scale,bool away){
        // Longitudinal frames. The pectoral fins follow the same displacement
        // field as the body so there is no gap at the shoulder on a tail beat.
        constexpr float x[]={-7.62f,-7.5f,-7.3f,-6.9f,-6.2f,-5,-3.1f,-1,.3f,2,3.6f,4.65f,5.6f,6.35f,7.1f,7.7f,8.12f};
        constexpr float r[]={.04f,.6f,.91f,1.23f,1.53f,1.76f,1.92f,1.85f,1.65f,1.25f,.92f,.642f,.45f,.307f,.22f,.165f,.078f};
        auto at=[&](float u,float h,float z){
            return center+V{away?-u:u,h+.026f*(u+1)*(u+1),away?-z:z}*scale;
        };
        auto pt=[&](int i,float a,float lift=0.f){
            return at(x[i],(r[i]+lift)*std::sin(a),1.04f*(r[i]+lift)*std::cos(a));
        };
        auto band=[](int j){
            if(j>=22&&j<39)return j%2==0?0xdbfff6:0xcef1ee;
            if(j>=19&&j<42)return 0x5cd8e6;
            if(j>=15&&j<45)return 0x247eaf;
            return 0x25518b;
        };
        for(int i=0;i<16;i++){
            for(int j=0;j<48;j++){
                float a=tau*(j%48)/48+PI*.25f,b=tau*((j+1)%48)/48+PI*.25f;
                V p=pt(i,a),q=pt(i,b),u=pt(i+1,b),v=pt(i+1,a);
                // 0.25 pi offset keeps the ventral stripe symmetric.
                quad(p,q,u,v,rgb(band(j)),cetacean);
                if(i==0)tri(at(-7.63f,0,0),q,p,rgb(band(j)),cetacean);
                if(i==15)tri(at(8.16f,0,0),v,u,rgb(0x46a9cd),cetacean);
            }
        }
        for(float side:{-1.f,1.f}){
            V eye=at(-4.45f,.031f,side*1.864f);
            oval(eye,V{.181f,.19f,.082f}*scale,0x061433,cetacean,16,8);
            oval(eye+V{-.044f,.051f,side*(away?-1:1)*.067f}*scale,V{.046f,.041f,.028f}*scale,0xe9ffff,cetacean,9,5);
            for(int i=0;i<5;i++){
                auto lip=[&](int j){
                    return at(x[j],-.105f-.05f*j,side*(r[j]*1.037f+.044f));};
                tube(lip(i),lip(i+1),scale*.032f,scale*.034f,0x0f355d,cetacean,7);
            }
            for(int i=3;i<12;i++)for(int j=0;j<3;j++){
                float a=side<0?PI-.21f-j*.19f:.21f+j*.19f;
                float spot=scale*(.029f+.04f*dice.rate());
                oval(pt(i,a,.018f),V{spot*1.83f,spot,spot},0xb1f9ff,cetacean,7,4);
            }
            // Curved wing-like flippers with pale trailing edges.
            auto fin=[&](int k,float f){
                float t=k*.1f;
                float w=1.76f*std::pow(1-t,.51f)+.025f;
                return at(-3.73f+5.1f*t+w*f,-.54f-2.47f*t+.85f*t*t-.18f*std::sin(f*PI),side*(1.09f+t*3.38f));
            };
            auto fluke=[&](int k,float f){
                float t=k*.1f;
                return at(6.97f+t*t*2.76f+f*(1.624f*(1-t)+.02f),.35f*t+.17f*std::sin(t*PI),side*t*3.06f);
            };
            for(int i=0;i<10;i++)for(int j=0;j<6;j++){
                float a=j/6.f,b=(j+1)/6.f;
                quad(fin(i,a),fin(i,b),fin(i+1,b),fin(i+1,a),rgb(j==5?0xb0f4fb:j<2?0x3c9ecb:0x226294),cetacean);
                quad(fluke(i,a),fluke(i,b),fluke(i+1,b),fluke(i+1,a),rgb(j==5?0x6de6ed:0x255c9b),cetacean);
            }
        }
        tri(at(1.01f,1.29f,0),at(2.98f,2.08f,0),at(2.68f,.79f,0),rgb(0x22457c),cetacean);
    }
    void shoals(){
        for(int k=0;k<14;k++){
            float angle=k*tau/14,rad=dice.range(8,23),y=dice.range(-3.f,6.2f);
            V a=polar(angle,rad,y),t{std::cos(angle),0,std::sin(angle)};
            int n=9+dice.pick(18);
            for(int i=0;i<n;i++){
                float length=dice.range(.139f,.398f),gl=-15.f-k%4;
                // Stagger the fish within the school. Keep each lane far enough
                // apart for the longest tail even when the current changes.
                float along=(i%6-2.5f)*1.29f+dice.range(-.13f,.13f);
                float depth=(i/6-2.f)*.628f+dice.range(-.18f,.18f);
                V p=a+t*along+polar(angle,depth,dice.range(-1.16f,1.148f));
                V fin=p-t*length;
                unsigned colors[]={0xffbd46,0xff7d60,0x80f5ff,0xb2cdff};
                oval(p,{length,.44f*length,.236f*length},colors[k%4],gl,8,4,1,angle);
                V end=fin-t*(.545f*length);
                for(float s:{1.f,-1.f})
                    tri(fin+t*(.205f*length),end+up*(s*.52f*length),end+t*(.136f*length),rgb(0xf7bc6c),gl);
            }
        }
    }
    void garden(){
        // Sand waves, basalt pillars, coral fans, eelgrass and bubble lamps.
        for(int j=-21;j<21;j++)for(int i=-21;i<21;i++){
            auto dune=[](int a,int b){
                return V{a*2.f,-7.f+std::cos(.41f*a)+std::sin(.73f*b+.4f*a),b*2.f};};
            quad(dune(i,j),dune(i,j+1),dune(i+1,j+1),dune(i+1,j),rgb(0x80cfd3),-1);
        }
        for(int i=0;i<57;i++){
            float a=tau*i/57,rad=dice.range(15,39);
            V p=polar(a,rad,-9);
            float h=dice.range(4.5f,14.1f);
            float r=dice.range(1.1f,3.2f);
            tube(p,p+up*h,r,.78f*r,0x1a586f,-3,7,false);
            oval(p+up*h,{r*.872f,.5f,r*.891f},0x138795,-5,9,4);
        }
        for(int i=0;i<52;i++){
            float a=i*tau/52,rad=dice.range(6.1f,11.2f);
            V p=polar(a,rad,dice.range(-4.1f,-1.59f)),v{std::cos(a),0,std::sin(a)};
            float w=dice.range(.58f,1.58f);
            oval(p-up*1.52f,{w,1.87f,w},0x195167,-3,10,6);
            for(int j=-3;j<=3;j++){
                V root=p+v*(.104f*j);
                float h=dice.range(.42f,1.88f);
                auto leaf=[&](int k){
                    float t=k*.25f;
                    return root+up*(t*h)+v*(std::sin(t*4.52f+a)*.168f+j*.073f*t)+polar(a,.25f*t*t,0);
                };
                for(int k=0;k<4;k++){
                    V u=leaf(k),b=leaf(k+1);
                    quad(u,u+v*((5-k)*.02f),b+v*((4-k)*.02f),b,rgb(j%2?0x35bea8:0x328995),-5);
                }
            }
            unsigned coral[]={0xff645e,0xff9c60,0xf082b4,0x8775ec};
            unsigned col=coral[i%4];V branch=p+polar(a,-.28f,.13f);
            for(int k=-2;k<=2;k++){
                V top=branch+v*(.28f*k)+up*dice.range(.47f,1.23f)+polar(a,.045f*k,0);
                tube(branch,top,.067f,.037f,col,.41f,6);
                for(int j=0;j<3;j++){
                    V fork=mix(branch,top,.38f+.265f*j);
                    V tip=fork+v*(j%2?.198f:-.133f)+up*dice.range(.14f,.34f);
                    tube(fork,tip,.036f,.019f,col,.48f,6);
                    oval(tip,{.052f,.073f,.051f},0xffcea3,.95f,6,3,1,a+.17f*k+.079f*j);
                }
            }
        }
    }
    void tunnel(){
        // The observation hall sits inside the tank. Its brass ribs continue
        // over the viewer and meet the tiled plinth on both sides.
        for(int i=-8;i<8;i++)for(int j=-8;j<8;j++){
            float x=i*.567f,z=j*.567f;
            if(x*x+z*z>21.3f)continue;
            V a{x,-1.477f,z};
            quad(a,a+Z*.562f,a+Z*.562f+X*.562f,a+X*.562f,rgb((i+j)%2?0x20436b:0x24496e),-1);
        }
        tube({0,-2.57f,0},{0,-1.492f,0},4.91f,4.7f,0x1e3457,-4,96,true);
        for(float r:{1.08f,1.27f,3.68f,4.15f})
            hoop({0,-1.462f,0},X,Z,r,.041f,0xf0bc79,-4,112);
        for(int j=0;j<12;j++){
            float a=(j+.5f)*tau/12;
            auto p=[&](float r,float t){return polar(a+t,r,-1.459f);};
            quad(p(.26f,0),p(.52f,.165f),p(1.025f,0),p(.52f,-.165f),rgb(0x63d8ed),.68f);
            for(int s=0;s<8;s++){
                float b=tau*((j*8+s+4)%96)/96,c=tau*((j*8+s+5)%96)/96;
                auto skirting=[&](float radius,float low,float high,unsigned color,float glow){
                    quad(polar(b,radius,low),polar(c,radius,low),polar(c,radius,high),polar(b,radius,high),rgb(color),glow);
                };
                skirting(4.42f,-1.54f,-1.26f,0x193352,-4);
                skirting(4.42f,-1.26f,-1.207f,0x62f6f2,.93f);
                skirting(4.42f,-1.207f,-1.12f,0xc99852,-4);
                quad(polar(b,4.42f,-1.12f),polar(c,4.42f,-1.12f),polar(c,4.78f,-1.12f),polar(b,4.78f,-1.12f),rgb(0x223765),-4);
            }
        }
        for(int i=0;i<6;i++){
            float a=(i+.5f)*tau/6;
            auto rib=[&](int k,float radius){
                float b=1.342f*k/24;
                return polar(a,radius*std::cos(b),.09f+4.419f*std::sin(b));};
            for(float r:{4.61f,4.491f}){
                auto arc=[&](int k){return k<0?polar(a,r,.09f+1.257f*k):rib(k,r);};
                sweep(arc,-1,24,{std::cos(a),0,std::sin(a)},r>4.6f?.095f:.023f,r>4.6f?0xb78950:0x74d6ee,r>4.6f?-4:.86f);
            }
            oval(rib(0,4.55f),{.123f,.174f,.122f},0xffca7a,.93f);
        }
        sweep([](int k){return polar(tau*(k%72)/72,1.039f,4.40f);},0,72,up,.084f,0xddb477,-4,10);
    }
    void run(){
        snow=false;
        whale({-1.15f,1.4f,-13.9f},.965f,false);
        whale({4.16f,6.75f,12.12f},.81f,true);
        whale({-5.66f,3.72f,10.21f},.428f,true);
        shoals();garden();tunnel();
    }
};
inline void draw(Mesh& m,const Options& o){Lagoon(m,o).run();}
}
