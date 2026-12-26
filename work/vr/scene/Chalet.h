#pragma once
#include "Studio.h"
namespace qscene::alpine {
using namespace studio;
struct Lodge: Kit {
    using Kit::Kit;
    void forest(){
        // The hill rises around the two gables, leaving a saddle in the middle.
        auto hill=[](float x,float z){
            float l=std::sqrt(x*x+z*z);
            return -2.25f+std::max(0.f,l-8)*(.095f+.053f*std::sin(x*.13f)+.044f*std::sin(z*.33f));
        };
        for(int j=-23;j<23;j++)for(int i=-23;i<23;i++){
            auto p=[&](int a,int b){float x=2.4f*a,z=2.4f*b;return V{x,hill(x,z),z};};
            quad(p(i,j),p(i,j+1),p(i+1,j+1),p(i+1,j),rgb(0xb4d7f3),-3);
        }
        for(int i=0;i<160;i++){
            float x=dice.range(-32,32),z=dice.range(7.6f,42)*(i%3==0?1:-1);
            if(std::abs(x)<3.5f)continue;
            float y=hill(x,z)-.18f,h=dice.range(3.1f,9.f);
            int N=std::abs(z)>21?8:14;
            tube({x,y-.24f,z},{x,y+h*.81f,z},h*.029f,.04f,0x483640,-2,6);
            for(int j=0;j<6;j++){
                float r=h*(.235f-.033f*j),u=y+h*(.17f+j*.119f),t=h*(.345f-.019f*j);
                V base{x,u,z};
                auto point=[&](int k,float f){
                    float a=tau*(k%N)/N+j*.56f;
                    return base+polar(a,f*r*(1+.093f*std::sin(a*3+i)),(1.f-f)*t+f*h*(k%2?.016f:-.011f));
                };
                for(int k=0;k<N;k++){
                    quad(point(k,1),point(k+1,1),point(k+1,.83f),point(k,.83f),rgb(0x143e42),-5);
                    tri(point(k,.83f),point(k+1,.83f),base+up*t,rgb(j%2?0xc7e7ff:0xddeefa),-3);
                }
            }
        }
        // Tiny lantern-lit huts across the snowfield.
        for(int j=0;j<5;j++){
            float x=j*6.4f-12.3f,z=-22.f-4*(j%2),y=hill(x,z)+.55f;
            cuboid({x,y,z},{3.4f,2.92f,3.6f},0x713d2c,-2);
            for(int i:{-1,1}){
                V a{x,y+3,z-2.1f},b{x+i*2.15f,y+1.37f,z-2.1f};
                quad(a,b,b+Z*4.2f,a+Z*4.2f,rgb(0xcce8fd),-3);
                tri(a+Z*3.89f,b+Z*3.89f,{x,y+1.37f,z+1.79f},rgb(0x603622),-2);
                cuboid({x+i*.87f,y+.67f,z+1.81f},{.68f,.78f,.048f},0xffaf53,.99f);
            }
        }
    }
    void shell(){
        constexpr unsigned cedar=0xa9643b,oak=0x71462d,brass=0xcf9a56;
        for(int i=-20;i<20;i++){
            float x=i*.32f;
            for(int j=0;j<4;j++){
                float z=j*3.f-6.f;
                unsigned col[]={0xaf7248,0x965e38,0xbe8359,0xab754e,0xaa6c47};
                quad({x,-1.52f,z},{x,-1.52f,z+2.998f},{x+.318f,-1.52f,z+2.998f},{x+.318f,-1.52f,z},rgb(col[dice.pick(5)]),-2);
            }
        }
        cuboid({0,-1.609f,0},{12.85f,.15f,12.1f},0x372123,-2);
        for(int s:{-1,1}){
            // Full-height triangular picture windows at both ends.
            for(int i:{-1,1}){
                float x=i*2.98f,z=s*5.86f;
                cuboid({x,.62f,z},{.17f,4.39f,.176f},oak,-2);
                cuboid({x+i*.108f,.62f,z-s*.077f},{.029f,4.435f,.033f},brass,-4);
                cuboid({x*.45f,1.93f,z},{.045f,6.94f,.08f},0x452c21,-2);
            }
            cuboid({0,-1.369f,s*5.86f},{12.6f,.32f,.31f},oak,-2);
            cuboid({0,2.723f,s*5.86f},{6.94f,.15f,.211f},cedar,-2);
            V l{s*6.081f,-1.52f,-6.132f},ridge{s*.177f,7.224f,-6.132f};
            quad(l,ridge,ridge+Z*12.264f,l+Z*12.264f,rgb(0x4b2a1a),-2);
            for(int i=0;i<30;i++){
                float u=i*.194f;
                V a{s*(6.05f-u),-1.52f+u*1.48f,-6.13f},b=a+V{-s*.193f,.193f*1.48f,0};
                quad(a,b,b+Z*12.26f,a+Z*12.26f,rgb(i%3==0?cedar:0x945333),-2);
            }
            for(int i=0;i<7;i++){
                float z=-5.87f+i*1.95f;
                strut({s*5.834f,-1.71f,z},{s*.13f,6.731f,z},.252f,rgb(0x573121),-2);
                strut({s*5.652f,-1.71f,z},{s*.056f,6.571f,z},.036f,rgb(0xffb351),.93f);
            }
            cuboid({s*4.72f,.104f,0},{.196f,.23f,12.32f},0x603721,-2);
            cuboid({s*3.338f,2.25f,0},{.217f,.19f,12.28f},0x754124,-2);
            // Low benches along the sloping walls.
            cuboid({s*4.758f,-1.127f,0},{1.25f,.784f,11.92f},cedar,-2);
            for(int j=0;j<14;j++){
                float z=-5.42f+j*.833f;
                cuboid({s*4.116f,-1.105f,z},{.044f,.658f,.816f},0xbd7c4d,-2);
                tube({s*4.097f,-.922f,z},{s*4.053f,-.922f,z},.047f,.047f,brass,-4,10,true);
            }
        }
        cuboid({0,6.91f,0},{.596f,.744f,12.3f},oak,-2);
        for(int j=0;j<3;j++){
            float z=-5.402f+j*5.27f;
            auto cord=[&](int i){float x=(i-12)*.27f;return V{x,1.836f+.076f*x*x,z};};
            sweep(cord,0,24,Z,.008f,0x553633,-2,6);
            for(int k=0;k<24;k++){
                V a=cord(k);
                V p=a-up*(k%3==1?.178f:.083f);
                tube(a,p,.016f,.025f,brass,-4,6);
                oval(p,{.048f,.07f,.048f},k%4==0?0xff9a47:0xffda84,1,8,4);
            }
        }
    }
    void fire(){
        V p{-2.66f,-1.5f,-3.55f};
        tube(p,p+up*.12f,.958f,.923f,0x344255,-3,32,true);
        for(int i:{-1,1})for(int j:{-1,1})
            tube(p+V{i*.39f,.108f,j*.26f},p+V{i*.365f,.31f,j*.224f},.052f,.075f,0x221e24,-4);
        V f=p+up*.88f;
        cuboid(f,{1.34f,1.23f,.811f},0x2b2a2e,-4);
        cuboid(f+up*.58f,{1.473f,.186f,.957f},0x3d3833,-4);
        tube(f+up*.63f,f+up*4,.171f,.171f,0x303039,-4,24);
        for(float t:{.7f,1.52f,2.4f,3.5f})tube(f+up*t,f+up*(t+.072f),.197f,.197f,0x9d6941,-4,20,true);
        cuboid(f+Z*.414f,{1.18f,.873f,.033f},0xb37842,-4);
        cuboid(f+Z*.456f,{1.084f,.796f,.062f},0x8a2919,.67f);
        for(int i=0;i<12;i++){
            float x=i*.081f-.451f,h=dice.range(.21f,.715f);
            V a=f+V{x,-.368f,.534f+.012f*(i%2)};
            oval(a+up*(h*.36f),{.074f,h*.51f,.034f},0xf75a1d,1,9,5);
            tri(a-X*.068f,a+X*.083f,a+V{.091f,h,.02f},rgb(0xffc32d),1);
            oval(a+V{0,h*.23f,.045f},{.046f,h*.28f,.024f},0xffe873,1,8,4);
        }
        for(int i=0;i<4;i++)tube(f+V{-.57f,-.35f+.067f*i,.61f},f+V{.57f,-.35f+.067f*i,.61f},.014f,.014f,0x291b20,-4,8);
        for(int row=0;row<5;row++)for(int i=0;i<5-row;i++){
            V a=p+V{-1.349f+(i+.5f*row)*.192f,.114f+.166f*row,.37f};
            tube(a-Z*.75f,a,.095f,.094f,0x733e29,-2,11,true);
            tube(a-Z*.02f,a+Z*.015f,.092f,.085f,0xe0ad77,-2,11,true);
        }
    }
    void lounge(){
        // A handwoven radial motif on a deep-red wool rug.
        V c{0,-1.506f,0};
        tube(c-up*.013f,c,2.502f,2.49f,0x922f31,-6,64,true);
        for(int i=0;i<7;i++)hoop(c+up*.006f,X,Z,1.876f+i*.087f,.028f,i%3?0xffd295:0x345260,-6);
        for(int i=0;i<32;i++){
            float a=i*tau/32;
            auto r=[&](float t,float d){return c+polar(a+t,d,.004f);};
            quad(r(0,1.15f),r(-.088f,1.46f),r(0,1.866f),r(.088f,1.46f),rgb(i%2?0xe7b981:0x68af9e),-6);
        }
        for(int s:{-1,1}){
            V sofa{s*3.281f,-1.198f,.59f};
            oval(sofa,{.705f,.26f,1.736f},0x744736,-2,24,10,.47f);
            for(int j=-1;j<=1;j++){
                V a=sofa+Z*(j*1.088f);
                oval(a+up*.247f,{.64f,.204f,.548f},0xe6b580,-6,20,10,.43f);
                oval(a+V{.49f*s,.68f,0},{.214f,.485f,.543f},0xe2ad74,-6,20,10,.43f);
                oval(a+V{.155f*s,.692f,.043f},{.183f,.332f,.378f},j?0xb9462c:0x237575,-6,16,10,.52f,j*.41f);
            }
            for(int j:{-1,1})oval(sofa+V{0,.507f,j*1.677f},{.708f,.302f,.147f},0xc3845a,-6,20,10,.47f);
            V lamp{3.48f*s,-.695f,2.93f};
            tube(lamp-up*.82f,lamp+up*.946f,.033f,.033f,0xaf7937,-4);
            tube(lamp+up*.735f,lamp+up*1.259f,.42f,.233f,0xffbd62,.91f,32,true);
        }
        V t{.25f,-.837f,-1.98f};
        for(int i=0;i<3;i++){
            float a=tau*i/3;
            tube(t+polar(a,.632f,-.68f),t+polar(a,.372f,-.042f),.055f,.077f,0x5e3128,-2);
        }
        tube(t-up*.076f,t,.819f,.826f,0xd68c50,-2,48,true);
        cuboid(t+V{.28f,.041f,0},{.438f,.068f,.318f},0x273f46,-7,.34f);
        cuboid(t+V{.26f,.11f,-.025f},{.41f,.059f,.325f},0xad3630,-7,.12f);
        for(int j=0;j<2;j++){
            V mug=t+V{-.255f-.072f*j,-.009f,.238f-j*.483f};
            tube(mug,mug+up*.191f,.079f,.109f,0xf5dabc,-3,22,true);
            tube(mug+up*.189f,mug+up*.196f,.093f,.094f,0x683224,-3,22,true);
            hoop(mug+V{-.096f,.093f,0},X,up,.052f,.022f,0xf5dabc,-3,18);
        }
        for(int j=0;j<3;j++){
            V p{2.795f+.274f*j,-1.495f,-3.69f-.099f*j};
            float h=.342f+.155f*j;
            tube(p,p+up*h,.139f,.126f,0xffc253,.87f,14,true);
            oval(p+up*(h+.063f),{.047f,.093f,.046f},0xffeb8f,1);
        }
        // A reading table and two bookcases under the back window.
        cuboid({0,-.635f,4.55f},{3.71f,.109f,1.14f},0x904c2d,-2);
        for(int i:{-1,1}){
            cuboid({1.49f*i,-1.048f,4.55f},{.14f,.991f,.919f},0x65341c,-2);
            float x=i*3.24f;
            for(int k=0;k<5;k++){
                float y=-1.432f+.449f*k;
                cuboid({x,y,4.958f},{1.839f,.09f,.52f},0x9d5933,-2);
                if(k==4)break;
                for(int l=0;l<16;l++){
                    unsigned cols[]={0xd79646,0x557b69,0x355560,0x732737,0xc55430};
                    float h=dice.range(.24f,.356f),z=dice.range(4.835f,4.895f);
                    V p{x+(l-7.5f)*.099f,y+.042f+h*.5f,z};
                    cuboid(p,{.094f,h,.235f},cols[dice.pick(5)],-7);
                    cuboid(p+V{0,.31f*h,-.12f},{.081f,.02f,.012f},0xeaca83,-4);
                }
            }
            for(int j:{-1,1})cuboid({x+j*.861f,-.544f,4.948f},{.101f,1.985f,.548f},0x864929,-2);
        }
    }
    void run(){snow=false;forest();shell();fire();lounge();}
};
inline void draw(Mesh& m,const Options& o){Lodge(m,o).run();}
}
