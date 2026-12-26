#pragma once
#include "Courtyard.h"
namespace qscene::atelier {
using namespace harbor;
using harbor::Frame;
struct Painter : yard::Craft {
    using Craft::Craft;
    V midnight=rgb(0x302444),plum=rgb(0x63375d),wood=rgb(0x914a49),peach=rgb(0xffad81),
      ivory=rgb(0xffefcf),aqua=rgb(0x72e7e6),lake=rgb(0x20637c),brass=rgb(0xf4ad52),
      ruby=rgb(0xe34973),star=rgb(0xffec93),iris=rgb(0xb793fb);
    V pigment(int k) {
        V c[]={ruby,peach,star,rgb(0x77df88),aqua,rgb(0x508dda),iris,rgb(0xe990ba)};
        return c[k%8];
    }
    void sparkle(V p,V side,float r,V c){
        V a=p+up*r;
        for(int i=1;i<=8;i++){
            float t=i*tau/8;V b=p+(side*(sinf(t)*.66f)+up*cosf(t))*((i%2?.24f:1)*r);
            tri(p,a,b,c,.99f);a=b;
        }
    }
    void border(const Frame& f,float y,float z,float r,float R,V color,float gl=0){
        auto pt=[&](int i,float d){float a=i*tau/64;return f.at(cosf(a)*d,y+sinf(a)*d,z);};
        for(int i=0;i<32;i++)quad(pt(i,r),pt(i,R),pt(i+1,R),pt(i+1,r),color,gl);
        for(int s:{-1,1})face(f,r*s,R*s,.58f,y,z,color,gl);
    }
    void bay(int i){
        float a=i*tau/10;
        Frame f(a,5.75f,ground);
        float x=5.75f*tanf(tau/20);
        block(f,0,0,-.122f,2*x,.69f,.243f,midnight,-2);
        block(f,0,.661f,.042f,2*x-.237f,.116f,.347f,wood,-2,true);
        block(f,0,.69f,.221f,2*x-.173f,.032f,.014f,brass,.34f);
        for(int s:{-1,1}){
            face(f,s*1.41f,s*x,.64f,5.65f,0,plum,-3);
            block(f,s*1.422f,.62f,.03f,.237f,3.293f,.223f,lake,-3);
            block(f,s*.783f,.715f,.072f,.036f,4.219f,.047f,brass,.17f);
        }
        auto rim=[&](int k,float y){float b=k*tau/64;return f.at(1.41f*cosf(b),y<0?3.885f+sinf(b)*1.41f:y,0);};
        for(int k=0;k<32;k++)quad(rim(k,-1),rim(k+1,-1),rim(k+1,5.65f),rim(k,5.65f),plum,-3);
        border(f,3.885f,.143f,1.212f,1.534f,lake,-2);
        border(f,3.885f,.159f,1.395f,1.457f,brass,.38f);
        border(f,3.885f,.169f,1.213f,1.244f,star,.58f);
        border(f,3.885f,.163f,1.539f,1.563f,peach,.27f);
        for(int k=-7;k<=7;k++){
            float t=k*tau/36;
            circle(f,1.318f*sinf(t),3.885f+1.318f*cosf(t),.16f,k%2?.031f:.052f,k%2?ivory:aqua,.75f,8);
        }
        block(f,0,3.645f,.077f,2.564f,.049f,.042f,brass,.17f);
        sparkle(f.at(0,3.67f,.127f),f.x,.203f,star);
        auto column=f.at(x,0,.021f);
        drum(column,.174f,5.6f,lake,-3,16);
        for(int j=0;j<8;j++){
            float t=j*tau/8;
            drum(column+polar(t,.177f,.19f),.021f,5.05f,brass,.18f,6);
        }
        for(float y:{0.f,.56f,3.78f,5.18f,5.49f}){
            drum(column+up*y,.226f,.111f,brass,-4,16);
            turn(column,.214f,y+.11f,.173f,y+.19f,16,peach,brass,-4);
        }
        block(f,0,5.515f,.05f,x*2-.246f,.143f,.314f,wood,-2,true);
        block(f,0,5.523f,.213f,x*2-.158f,.047f,.027f,brass,.31f);
        for(int k=-4;k<=4;k++){
            float u=k*.37f;
            float h=5.39f-dice.range(.16f,.72f)-.24f*abs(k);
            V p=f.at(u,5.58f,.219f),q=f.at(u,h,.219f);
            strut(p,q,.007f,brass,.41f);
            oval(q,.056f,.109f,pigment(k+4),.67f,5);
            sparkle(q-up*.195f,f.x,.073f,star);
        }
    }
    // A small landscape built up in layers, from the wash to the reeds.
    void canvas(const Frame& f,int variant){
        const float w=1.104f,b=1.035f;
        for(int s:{-1,1}){
            strut(f.at(s*.786f,0,0),f.at(s*.177f,2.696f,0),.098f,wood,-2);
            block(f,s*.742f,.152f,0,.134f,.074f,.137f,brass,-4,true);
        }
        strut(f.at(0,0,-.842f),f.at(0,2.424f,0),.102f,wood,-2);
        block(f,0,.94f,.153f,2.484f,.102f,.271f,wood,-2,true);
        block(f,0,.967f,.292f,2.483f,.036f,.014f,brass,.23f);
        block(f,0,b,.104f,2.28f,1.421f,.079f,ivory,-7);
        block(f,0,2.443f,.123f,.417f,.114f,.127f,wood,-2,true);
        circle(f,0,2.5f,.193f,.039f,brass,.45f);
        V sky=variant?iris:rgb(0x5586cb),sunset=variant?aqua:peach;
        fade(f.at(-w,1.664f,.148f),f.at(w,1.664f,.148f),f.at(w,2.414f,.148f),f.at(-w,2.414f,.148f),sunset,sky,.33f);
        circle(f,.419f,2.03f,.151f,.187f,star,.71f,32);
        for(int k=0;k<3;k++){
            V c=k==0?rgb(0xa572a9):k==1?lake:midnight;
            float z=.159f+.005f*k;
            auto hill=[&](int i){return f.at(w*(i/12.f-1),1.688f+(.485f-.104f*k)*abs(sinf(.285f*i+.3f*k))*dice.range(.53f,.94f),z);};
            V a=hill(0);
            for(int j=1;j<=24;j++){
                V d=hill(j);
                V l=a,m=d;l.y=m.y=ground+1.652f;
                fade(l,m,d,a,mix(c,peach,.32f),c,.31f);a=d;
            }
        }
        fade(f.at(-w,1.073f,.175f),f.at(w,1.073f,.175f),f.at(w,1.695f,.175f),f.at(-w,1.695f,.175f),lake,sunset,.36f);
        for(int k=0;k<43;k++){
            float y=1.082f+.0141f*k,x=.419f+dice.range(-.14f,.14f),r=dice.range(.031f,.21f);
            face(f,x-r,x+r,y,y+.009f,.18f,k%3?star:peach,.52f);
        }
        for(int s:{-1,1}){
            tri(f.at(s*w,1.57f,.185f),f.at(s*w,1.073f,.185f),f.at(0,1.073f,.185f),midnight,.24f);
            for(int k=0;k<21;k++){
                float x=s*(.33f+.037f*k),y=1.094f+.019f*k,z=.19f+.0015f*k;
                tri(f.at(x-.057f,y,z),f.at(x+.057f,y,z),f.at(x,y+dice.range(.03f,.343f),z),k%3?lake:plum,.25f);
            }
        }
        if(variant){
            V a=f.at(-.242f,1.405f,.202f);
            tri(a+f.x*.026f,a+up*.352f,a+f.x*.215f,ivory,.52f);
            tri(a-f.x*.022f,a+up*.299f,a-f.x*.13f,peach,.39f);
            quad(a-f.x*.168f-up*.023f,a+f.x*.234f-up*.023f,a+f.x*.177f-up*.073f,a-f.x*.115f-up*.073f,plum,.24f);
        }
        for(int j=0;j<13;j++)sparkle(f.at(-.98f+.16f*j,dice.range(2.213f,2.383f),.157f),f.x,.026f,ivory);
    }
    void desk(const Frame& f){
        for(int s:{-1,1})for(int i:{-1,1}){
            auto p=f.at(s*1.24f,0,i*.361f);
            drum(p,.074f,.785f,plum,-2);drum(p+up*.107f,.086f,.043f,brass,-4);
        }
        block(f,0,.761f,0,2.847f,.11f,.978f,wood,-2,true);
        block(f,0,.792f,.493f,2.803f,.03f,.013f,brass,.21f);
        block(f,0,.633f,0,2.374f,.13f,.744f,plum,-2,true);
        for(int i=-1;i<=1;i++){
            block(f,i*.77f,.64f,.378f,.744f,.108f,.031f,wood,-2);
            circle(f,i*.77f,.693f,.406f,.032f,brass,.33f);
        }
        V p=f.at(-.517f,.871f,.026f);
        drum(p,.377f,.035f,ivory,-2,36);
        for(int j=0;j<8;j++){
            V a=p+polar(j*tau/9,.271f,.045f);
            oval(a,.068f,.027f,pigment(j),.4f);
            V b=f.at(.221f+(j%4)*.228f,.871f,j<4?.169f:-.114f);
            float h=dice.range(.148f,.26f);
            drum(b,.091f,h,pigment(j),.23f);
            drum(b+up*(h-.039f),.096f,.026f,brass,-4);
            drum(b+up*(h*.37f),.093f,.062f,ivory,-7);
        }
        for(int s:{-1,1}){
            V b=f.at(s*1.18f,.871f,-.183f);
            turn(b,.104f,0,.158f,.323f,14,lake,aqua,-3);
            for(float y:{.024f,.293f})drum(b+up*y,.116f+y*.16f,.027f,brass,-4,14);
            for(int j=0;j<10;j++){
                V a=b+polar(j*2.4f,.064f,.155f),tip=b+polar(j*2.4f,dice.range(.081f,.265f),dice.range(.52f,.795f));
                strut(a,tip,.019f,peach,-2);strut(a*.21f+tip*.79f,tip,.028f,brass,-4);
                oval(tip+up*.025f,.028f,.072f,pigment(j),.34f);
            }
        }
    }
    void crane(Frame f,float y,float d,int k){
        auto at=[&](float x,float h,float z){return f.at(x*d,y+h*d,z*d);};
        V a=at(0,.037f,-.31f),b=at(0,.133f,.21f),c=at(0,-.107f,0),ink=pigment(k);
        for(int s:{-1,1}){
            V shoulder=at(s*.177f,.055f,0),tip=at(s*.783f,.436f,-.27f),fold=at(s*.334f,.148f,-.206f);
            tri(a,shoulder,c,ink,.44f);tri(shoulder,c,b,ivory,.34f);
            tri(a,shoulder,fold,peach,.36f);tri(fold,shoulder,tip,ink,ivory,ivory,.51f);
            tri(shoulder,b,tip,ivory,ink,ink,.62f);
            tri(a,shoulder,at(0,.338f,-.776f),ink,ivory,ivory,.48f);
            tri(shoulder,b,at(0,.413f,.44f),ivory,ink,ivory,.44f);
            tri(at(0,.413f,.44f),at(s*.048f,.344f,.379f),at(0,.301f,.605f),star,.57f);
        }
    }
    void town(){
        ridge(93,18,rgb(0x916981),rgb(0xb38a9b),151);
        ridge(65,11,rgb(0x494a69),rgb(0x94628a),117);
        for(int j=0;j<65;j++){
            float distance=dice.range(21,39);
            V p=polar(j*tau/65,distance,-7);
            float h=dice.range(6,14),r=dice.range(.68f,1.52f);
            // Keep the widest eave within its own sector, even on the
            // innermost ring where adjacent towers are only 2 m apart.
            r=std::min(r,.99f*distance*sinf(tau/130)/1.33f);
            V e=p+up*h;
            drum(p,r,h,mix(iris,peach,dice.rate()),-3,10);
            turn(e,r*1.33f,-.13f,r*.72f,.76f,10,plum,lake,-6);
            turn(e,r*.72f,.76f,0,3.71f,10,lake,mix(lake,iris,dice.rate()),-6);
            oval(e+up*3.71f,.125f,.219f,star,.91f);
            for(int l=0;l<3;l++){
                V b=e-up*(l*1.846f+.23f);
                turn(b,r*1.081f,-.091f,r*1.077f,.076f,10,wood,brass,-2);
                turn(b,r*1.077f,.076f,r,.192f,10,brass,plum,-4);
            }
            for(int k=0;k<10;k++){
                V a=e+polar((k+.5f)*tau/10,r*.961f,-1.061f);
                oval(a,.136f,.329f,star,.78f,5);
                if(k%2)continue;
                for(int l=1;l<=2;l++){
                    auto b=a-up*(l*1.846f);
                    oval(b,.169f,.451f,midnight,-2,6);
                    oval(b+polar((k+.5f)*tau/10,.072f,0),.138f,.336f,l%2?peach:star,.62f,6);
                }
            }
        }
    }
    void windowGarden(const Frame& f,int shade){
        for(int i=-1;i<=1;i++){
            V a=f.at(.274f*i,.788f,.102f);
            turn(a,.068f,0,.119f,.189f,14,plum,ruby,-3);
            drum(a+up*.164f,.128f,.036f,brass,-4);
            for(int j=0;j<7;j++){
                V b=a+up*.203f,u=polar(j*2.4f,.065f,.032f),d=polar(j*2.4f+tau/4,.042f,0);
                V e=b+u*2.4f+up*dice.range(.004f,.154f);
                tri(b,b+u+d,e,lake,aqua,green,-5);tri(e,b+u-d,b,green,aqua,lake,-5);
            }
            for(int k=0;k<3;k++){
                V end=a+polar(k*2.4f,.094f,dice.range(.417f,.634f));
                strut(a+up*.156f,end,.011f,green,-5);
                for(int n=0;n<5;n++)oval(end+polar(n*tau/5,.043f,.009f),.037f,.034f,pigment(k+shade),.29f,5);
                oval(end+up*.027f,.024f,.031f,star,.44f,6);
            }
        }
    }
    void study(Frame f){
        for(int s:{-1,1}){
            block(f,s*.912f,0,0,.084f,1.531f,.481f,lake,-2);
            oval(f.at(s*.912f,1.587f,0),.072f,.116f,brass,-4);
        }
        for(int k=0;k<4;k++){
            float y=.071f+.431f*k;
            block(f,0,y,0,1.814f,.052f,.439f,wood,-2,true);
            block(f,0,y+.014f,.221f,1.81f,.017f,.013f,brass,.43f);
            if(k==3)break;
            float x=-.842f;
            while(x<.728f){
                float w=dice.range(.067f,.127f),h=dice.range(.252f,.364f),d=dice.range(.106f,.184f);
                V c=pigment(dice.pick(8));
                block(f,x+w*.5f,y+.053f,0,w,h,d*2,c*.79f,-7);
                for(float t:{.164f,.688f,.813f})face(f,x+.007f,x+w-.007f,y+.053f+t*h,y+.063f+t*h,d+.003f,brass,.29f);
                x+=w+.007f;
            }
        }
        for(int j=0;j<4;j++){
            V p=f.at(-.652f+j*.397f,1.416f,0);
            float h=dice.range(.133f,.293f);
            V c=pigment(j*2);
            turn(p,.084f,0,.129f,h,12,plum,c,.26f);turn(p,.129f,h,.047f,h+.071f,12,c,ivory,.27f);
            drum(p+up*(h+.071f),.057f,.067f,brass,-4);
            oval(p+up*(h+.155f),.055f,.076f,c,.76f,5);
        }
    }
    void compose(){
        town();
        V p={0,ground,0};
        drum(p-up*.17f,6.37f,.17f,midnight,-2,64);
        for(int k=0;k<10;k++)bay(k);
        for(int j=0;j<2;j++){
            float h=j==0?.01f:5.586f,r=j==0?2.964f:6.094f;
            int n=80;
            auto pt=[&](int i,float s,float y){return p+polar((i%n)*tau/n,s*r,h+y);};
            for(int i=0;i<n;i++){
                V c=i%2?plum:lake;
                tri(pt(i,1,0),pt(i+1,1,0),p+up*(h+j*1.628f),c,c,midnight,-7);
                for(int k=0;k<3;k++){
                    float x=.901f+k*.038f;
                    quad(pt(i,x,.011f),pt(i+1,x,.011f),pt(i+1,x+.011f,.011f),pt(i,x+.011f,.011f),k==1?ivory:brass,.31f);
                }
                if(!j){
                    tri(pt(i,.893f,.016f),pt(i+1,.893f,.016f),pt(i,.751f,.016f),i%2?peach:brass,.27f);
                    tri(pt(i,.475f,.018f),pt(i+1,.475f,.018f),pt(i,.704f,.018f),i%2?iris:aqua,.32f);
                }else if(i%4==0)strut(pt(i,1,-.036f),pt(i,.07f,1.44f),.047f,brass,.32f);
            }
        }
        canvas(site(-.731f,-3.439f,-.164f),0);
        canvas(site(2.781f,2.485f,2.216f),1);
        desk(site(2.532f,-2.47f,.795f));desk(site(-3.823f,-.167f,-1.474f));desk(site(-1.36f,3.87f,-2.81f));
        for(int k:{1,3,4,6,8,9})windowGarden(Frame(k*tau/10,5.75f,ground),k);
        study(Frame(2*tau/10,4.955f,ground));study(Frame(7*tau/10,4.973f,ground));
        for(int j=0;j<19;j++){
            float t=j*2.4f;
            auto f=Frame(t,dice.range(2.53f,4.414f),ground,dice.range(-1.18f,1.18f));
            crane(f,dice.range(2.69f,4.54f),dice.range(.326f,.734f),j);
        }
        for(int k=0;k<3;k++){
            float angle=phase+tau/3*k;
            auto pos=[&](int i){return p+polar(angle+i*.077f,3.822f-i*.023f,1.718f+.025f*i);};
            for(int i=0;i<137;i++){
                V q=pos(i);
                if(!(i%6))sparkle(q,polar(angle+i*.077f+tau/4,1,0),dice.range(.057f,.152f),star);
                oval(q,dice.range(.01f,.031f),.022f,pigment(k*3),.79f,5);
            }
        }
        for(int i=0;i<12;i++){
            float a=i*tau/12;
            V b=p+polar(a,.862f,4.53f+.37f*sinf(3*a));
            strut(b,p+polar(a,.862f,6.91f),.012f,brass,.53f);
            oval(b,.134f,.348f,pigment(i),.68f,6);
        }
        turn(p,.446f,5.376f,0,5.376f,48,star,ivory,.97f);
    }
};
inline void draw(Mesh& m,const Options& o){Painter(m,o).compose();}
} // namespace qscene::atelier
