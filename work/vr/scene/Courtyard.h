#pragma once
// The court has a stone yard, with its north range facing the garden gate.
// Distances are in metres. Local frames put the ground at height zero.
namespace qscene::yard {
using namespace harbor;
using harbor::Frame;
struct Craft : World {
    using World::World;
    static constexpr float ground=-1.50f;
    Frame site(float x,float z,float yaw=0) {
        Frame f(yaw,0,ground);f.origin={x,ground,z};return f;
    }
    void turn(V p,float r,float h,float s,float k,int n,V low,V high,float gl=0,float spin=0) {
        V a=p+polar(spin,r,h),b=p+polar(spin,s,k);
        for(int i=1;i<=n;++i){
            float t=i==n?spin:i*tau/n+spin;V c=p+polar(t,r,h),d=p+polar(t,s,k);
            if(r>0)tri(a,d,c,low,high,low,gl);
            if(s>0)tri(a,b,d,low,high,high,gl);
            a=c;b=d;
        }
    }
    void drum(V p,float r,float h,V c,float gl=0,int n=12){
        turn(p,r,0,r,h,n,c*.78f,c,gl);turn(p,r,h,0,h,n,c,c,gl);
    }
    void oval(V p,float r,float h,V c,float gl=0,int n=8){
        float angle=std::sin(p.x*157+p.y*241+p.z*84)*tau;
        turn(p,0,-h,r*.88f,-h*.42f,n,c*.55f,c*.78f,gl,angle);
        turn(p,r*.88f,-h*.42f,r*.93f,h*.33f,n,c*.78f,c,gl,angle);
        turn(p,r*.93f,h*.33f,0,h,n,c,c,gl,angle);
    }
    void circle(const Frame& f,float x,float y,float z,float r,V c,float gl=0,int n=20){
        auto p=f.at(x,y,z);V a=p+f.x*r;
        for(int i=1;i<=n;i++){
            float t=i==n?0:i*tau/n;auto b=p+f.x*(r*cosf(t))+up*(r*sinf(t));tri(p,a,b,c,gl);a=b;
        }
    }
    void ridge(float radius,float high,V c,V top,int n){
        auto crest=[&](float a){return polar(a,radius,high*(.74f+.18f*sinf(7*a+phase)+.14f*cosf(17*a)+dice.range(-.09f,.09f)));};
        auto a=crest(0),first=a;
        V prev=polar(0,radius*.65f,-2.3f);
        for(int i=1;i<=n;i++){
            float t=i*tau/n;auto b=i==n?first:crest(t);
            V base=polar(i==n?0.f:t,radius*.65f,-2.3f);
            fade(prev,base,b,a,c,top*dice.range(.91f,1),-5);a=b;prev=base;
        }
    }
};
struct Farm : Craft {
    using Craft::Craft;
    V wood=rgb(0x874626),dark=rgb(0x542f25),chalk=rgb(0xfff7de),ash=rgb(0x626a70),
      ink=rgb(0x404554),gold=rgb(0xffbf48),red=rgb(0xde3024),bamboo=rgb(0xbc8645);
    void lamp(V p){
        drum(p,.09f,.12f,gold,-4);
        for(int i=0;i<8;i++)strut(p+polar(i*tau/8,.035f,.01f),p+polar(i*tau/8,.05f,-.21f),.022f,red,-7);
        for(int j=0;j<6;j++){
            auto r=[](int i){return .112f+.195f*sinf(i*tau/12);};
            turn(p,r(j),.1f+.08f*j,r(j+1),.18f+.08f*j,20,red,rgb(0xff5825),.24f);
        }
        drum(p+up*.573f,.119f,.075f,gold,-4);
        for(int i=0;i<12;++i){
            V a=p+polar(i*tau/12,.113f,.10f);
            for(int j=1;j<=6;j++){
                V b=p+polar(i*tau/12,.113f+.195f*sinf(j*tau/12),.1f+j*.08f);
                strut(a,b,.007f+.0008f*j,rgb(0xff9959),.18f);a=b;
            }
        }
        strut(p+up*.64f,p+up*.91f,.022f,dark,-2);
    }
    void house(const Frame& f,float w,bool main){
        block(f,0,0,-2,w*2,3.31f,4,chalk,-3);
        block(f,0,0,.026f,w*2+.04f,.42f,.21f,ash,-1);
        block(f,0,0,.64f,2*w+.33f,.18f,1.45f,trim,-1);
        block(f,0,0,1.55f,2.11f,.092f,.4f,ash,-1);
        for(int k=-1;k<=1;k++){
            float x=k*w*.64f,y=k?.76f:.18f,r=k?w*.214f:.982f;
            block(f,x,y,.092f,2*r+.16f,2.62f-y,.14f,dark,-2);
            for(int b:{-1,1}){
                float a=x+b*r*.5f;
                face(f,a-r*.445f,a+r*.445f,y+.04f,2.5f,.165f,wood,-2);
                float low=k?y+.12f:1.18f;
                face(f,a-r*.4f,a+r*.4f,low,2.405f,.172f,rgb(0x354852),-9);
                for(int j=-2;j<=2;j++){
                    float u=a+j*r*.1333f;
                    block(f,u,low,.187f,.028f,2.405f-low,.034f,wood,-2);
                }
                for(int j=0;j<=5;j++){
                    float h=low+(2.405f-low)*j/5;
                    block(f,a,h,.211f,r*.809f,.031f,.021f,wood,-2);
                }
                if(!k){
                    face(f,a-.34f,a+.34f,.29f,1.025f,.173f,dark,-2);
                    face(f,a-.297f,a+.297f,.36f,.957f,.18f,wood,-2);
                    circle(f,x+.133f*b,1.096f,.194f,.054f,gold,-4);
                    face(f,x+b*1.179f-.086f,x+b*1.179f+.086f,.42f,2.55f,.141f,red,-7);
                    for(int j=0;j<7;j++){
                        V c=f.at(x+b*1.179f,.63f+j*.278f,.146f),u=f.x*.059f,v=up*.077f;
                        quad(c-u,c-v,c+u,c+v,gold,.17f);
                    }
                }
            }
            block(f,x,2.62f,.078f,2*r+.31f,.092f,.31f,wood,-2);
            if(k)block(f,x,y-.085f,.142f,r*2+.29f,.115f,.36f,ash,-1);
        }
        block(f,0,2.87f,.86f,w*2+.36f,.25f,.24f,dark,-2,true);
        block(f,0,2.925f,1.016f,w*2+.38f,.081f,.071f,wood,-2);
        block(f,0,3.225f,-1.57f,w*2+.85f,.17f,5.97f,dark,-2,true);
        for(float pos:{-1.f,-.33f,.33f,1.f}){
            float x=(w-.144f)*pos;
            drum(f.at(x,.18f,.86f),.195f,.214f,ash,-1);
            drum(f.at(x,.394f,.86f),.117f,2.51f,wood,-2);
            block(f,x,2.72f,.86f,.344f,.159f,.351f,dark,-2,true);
            for(int s:{-1,1}){
                if(abs(pos)>.8f&&s*pos>0)continue;
                strut(f.at(x+s*.063f,2.34f,.865f),f.at(x+.58f*s,2.935f,.865f),.094f,wood,-2);
            }
        }
        if(main)for(int s:{-1,1})lamp(f.at(2.47f*s,2.023f,1.18f));
        for(int s:{-1,1}){
            float x=(w-.02f)*s;
            tri(f.at(x,3.34f,0),f.at(x,4.9f,-1.55f),f.at(x,3.34f,-4),chalk,-3);
            for(int i=0;i<4;i++){
                auto point=[&](float a,int j){return f.at(a,3.435f+.166f*j+.061f*j*j,-1.55f+s*(3.087f-.772f*j));};
                float width=w+.536f;
                fade(point(-width,i),point(width,i),point(width,i+1),point(-width,i+1),ink,ash,-6);
                int n=int(width*10);
                for(int j=0;j<=n;j++){
                    float a=width*(2.f*j/n-1);
                    strut(point(a,i),point(a,i+1),.0905f+.002f*i+s*.0013f,ash,-6);
                    if(s>0&&!i)circle(f,a,3.434f,1.585f,.057f,ink,-6,8);
                }
            }
        }
        block(f,0,5.04f,-1.55f,w*2+1.31f,.218f,.27f,ash,-6,true);
        for(int s:{-1,1})strut(f.at((w+.467f)*s,5.13f,-1.55f),f.at((w+.969f)*s,5.43f,-1.55f),.165f,ink,-6);
    }
    void leaf(V p,float a,float r,V c){
        auto end=p+polar(a,r,r*dice.range(-.52f,.71f));
        V u=polar(a+tau*.25f,r*dice.range(.24f,.39f),0);
        V m=(p+end)*.5f+up*r*.21f;
        V b=m+u-up*r*.083f,d=m-u-up*r*.116f;
        tri(p,b,m,c*.56f,c,c,-5);tri(p,m,d,c*.52f,c,c,-5);
        tri(m,b,end,c,c,c*.87f,-5);tri(m,end,d,c,c*.87f,c,-5);
    }
    void tree(V p,float h,bool fruit){
        V trunk=p+V{-.12f,h*.457f,.11f};
        strut(p,trunk,.26f,dark,-2);
        for(int j=0;j<8;j++){
            float t=j*2.39f+phase;
            V arm=trunk+polar(t,h*dice.range(.12f,.31f),h*dice.range(.13f,.4f));
            strut(trunk,arm,.13f,wood,-2);
            for(int i=0;i<4;i++){
                V b=arm+polar(t+i*1.6f,h*.14f,h*dice.range(.03f,.23f));
                strut(arm,b,.049f,dark,-2);
                V c=fruit?mix(rgb(0x488037),rgb(0xaac649),dice.rate()):mix(rgb(0xe89ca3),rgb(0xffe9dc),dice.rate());
                oval(b,h*.154f,h*.108f,c,fruit?-5.f:-11.f,7);
                for(int k=0;k<17;k++){
                    V d=b+polar(k*2.4f,h*.118f,dice.range(-.27f,.31f));
                    leaf(d,k*2.4f,.31f,c*dice.range(.82f,1.f));
                    if(k%5==0)oval(d-up*.214f,fruit?.082f:.173f,fruit?.086f:.13f,fruit?rgb(0xff9e19):rgb(0xffcedb),fruit?0.f:-11.f,5);
                }
            }
        }
    }
    void grapes(const Frame& f){
        for(int s:{-1,1})for(int t:{-1,1}){
            drum(f.at(2.2f*s,0,t*1.79f),.086f,2.93f,wood,-2);
            strut(f.at(2.2f*s,2.13f,t*1.79f),f.at(1.55f*s,2.81f,t*1.79f),.104f,wood,-2);
        }
        for(int t:{-1,1})block(f,0,2.77f,1.79f*t,5.1f,.148f,.143f,wood,-2,true);
        for(int j=-7;j<=7;j++){
            float x=j*.333f;
            block(f,x,2.91f,0,.09f,.115f,4.43f,bamboo,-2,true);
            for(int k=-9;k<=9;k++){
                V p=f.at(x+dice.range(-.21f,.21f),dice.range(2.91f,3.16f),k*.24f);
                for(int m=0;m<5;m++)leaf(p,dice.range(0,tau),dice.range(.23f,.46f),mix(rgb(0x437531),rgb(0xacc54a),dice.rate()));
                if(j%3||abs(k)%5!=1||k==-1)continue;
                V b=p-up*dice.range(.27f,.64f);
                strut(p,b,.014f,green,-5);
                for(int i=0;i<18;i++){
                    V q=b+polar(2.4f*i,.089f-.0044f*i,-.015f*i);
                    oval(q,.046f,.047f,mix(rgb(0x593159),rgb(0x956794),dice.rate()),0,5);
                }
            }
        }
        for(int s:{-1,1}){
            Frame g=site(f.origin.x+s*1.07f,f.origin.z,s*1.26f);
            for(int a:{-1,1})for(int b:{-1,1})
                drum(g.at(a*.269f,0,b*.26f),.038f,b==1?.627f:1.06f,bamboo,-2,8);
            for(int i=-5;i<=5;i++){
                float x=.048f*i;
                block(g,x,.408f,0,.043f,.038f,.5f,bamboo,-2);
                block(g,x,.457f,-.26f,.036f,.534f,.028f,bamboo,-2);
            }
            block(g,0,.968f,-.26f,.591f,.075f,.067f,wood,-2);
            for(int a:{-1,1})block(g,.269f*a,.615f,0,.082f,.058f,.586f,bamboo,-2);
        }
        V p=f.at(0,0,0);
        drum(p,.39f,.097f,dark,-2);drum(p,.114f,.76f,wood,-2);
        drum(p+up*.732f,.724f,.084f,wood,-2,32);
        V b=p+up*.816f;
        oval(b+up*.126f,.14f,.128f,rgb(0x8c4632),-3);
        drum(b+up*.225f,.083f,.038f,dark,-3);
        strut(b+f.x*.09f+up*.12f,b+f.x*.231f+up*.222f,.061f,dark,-3);
        for(int j=0;j<4;j++){
            auto a=b+polar(j*tau/4+.321f,.438f,.002f);
            turn(a,.04f,0,.078f,.085f,14,trim,chalk,-3);drum(a+up*.065f,.066f,.008f,wood);
        }
    }
    void garden(const Frame& f){
        block(f,0,0,0,3.93f,.162f,3.19f,rgb(0x764836),-1);
        for(int s:{-1,1}){
            block(f,0,0,s*1.64f,4.12f,.217f,.129f,ash,-1);
            block(f,s*2.018f,0,0,.125f,.211f,3.157f,ash,-1);
        }
        for(int j=-4;j<=4;j++)for(int k=-3;k<=3;k++){
            V a=f.at(j*.421f,.18f,k*.436f);
            V c=mix(rgb(0x367035),rgb(0xa7cd54),dice.rate());
            oval(a+up*.078f,.149f,.157f,c,-5);
            for(int i=0;i<10;i++)leaf(a+up*.1f,2.4f*i,.217f,c);
            if(j<0){
                V b=a+up*dice.range(.54f,.85f);strut(a,b,.018f,green,-5);
                for(int i=0;i<6;i++)leaf(b-up*(.05f*i),i*2.4f,.168f,c);
                for(int i=0;i<3;i++)oval(b+polar(i*2.1f,.084f,-.142f*i),.062f,.064f,i==2?gold:red,0,6);
            }
        }
    }
    void well(const Frame& f){
        auto p=f.origin;
        drum(p,.65f,.143f,ash,-1,24);drum(p+up*.147f,.517f,.211f,rgb(0x264454),-9,24);
        for(int j=0;j<4;j++)for(int k=0;k<14;k++){
            float t=tau*(k+j*.5f)/14,u=t+.442f,r=j==3?.655f:.601f;
            V a=p+polar(t,r,.142f+.16f*j),b=p+polar(u,r,.142f+.16f*j);
            V d=p+polar(t,.471f,.142f+.16f*j),e=p+polar(u,.471f,.142f+.16f*j);
            V h=up*.159f,c=mix(ash,trim,dice.range(.14f,.75f));
            quad(b,a,a+h,b+h,c,-1);quad(d,e,e+h,d+h,c*.52f,-1);quad(a+h,b+h,e+h,d+h,c,-1);
            quad(a,d,d+h,a+h,c*.73f,-1);quad(e,b,b+h,e+h,c*.73f,-1);
        }
        for(int j:{-1,1}){
            block(f,.716f*j,0,0,.137f,2.075f,.156f,wood,-2);
            block(f,.716f*j,.072f,0,.239f,.249f,.274f,ash,-1);
        }
        block(f,0,1.876f,0,1.924f,.147f,.143f,dark,-2,true);
        for(int i=-8;i<=8;i++)block(f,i*.037f,1.847f,0,.034f,.212f,.21f,bamboo,-7,true);
        strut(f.at(0,.1f,.098f),f.at(0,1.939f,.098f),.029f,bamboo,-7);
        strut(f.at(.93f,1.95f,0),f.at(.93f,1.68f,.211f),.056f,ink,-4);
        block(f,1.045f,1.643f,.211f,.247f,.064f,.067f,bamboo,-2,true);
        V b=f.at(.357f,0,.87f);
        turn(b,.149f,0,.19f,.36f,14,wood,bamboo,-2);
        for(float y:{.053f,.31f})drum(b+up*y,.161f+.11f*y,.023f,ink,-4,14);
        for(int s:{-1,1})strut(b+f.x*(.174f*s)+up*.313f,b+up*.567f,.015f+s*.001f,ink,-4);
    }
    void gate(){
        Frame f=site(0,8,tau*.5f);
        for(int j=0;j<48;j++){
            auto arc=[&](int i,float r,float z){float a=tau*(i/48.f-.5f);return f.at(sinf(a)*r,1.22f+cosf(a)*r,z);};
            V a=arc(j,1.32f,0),b=arc(j+1,1.32f,0);
            auto edge=[&](V p){V d=p-f.at(0,1.22f,0);return f.at(0,1.22f,0)+d*(1.51f/std::max(abs(d.x),abs(d.y)));};
            quad(a,b,edge(b),edge(a),chalk,-3);
            quad(arc(j,1.247f,.041f),arc(j+1,1.247f,.041f),arc(j+1,1.386f,.041f),arc(j,1.386f,.041f),ash*dice.range(.81f,1),-1);
            quad(arc(j,1.247f,.041f),arc(j+1,1.247f,.041f),arc(j+1,1.247f,-.291f),arc(j,1.247f,-.291f),ash,-1);
        }
        for(int s:{-1,1}){
            block(f,s*5.27f,0,-.135f,7.52f,2.73f,.27f,chalk,-3);
            block(f,s*5.27f,0,.031f,7.51f,.36f,.095f,ash,-1);
            auto side=site(9.06f*s,0,s*tau/4);
            block(side,0,0,-.125f,16.18f,2.09f,.25f,chalk,-3);
            block(side,0,2.056f,-.106f,16.31f,.161f,.52f,ink,-6);
            for(int j=-38;j<=38;j++)block(side,j*.21f,2.121f,-.097f,.097f,.126f,.56f,ash,-6);
            lamp(f.at(1.89f*s,1.889f,.287f));
        }
        block(f,0,2.72f,-.128f,18.23f,.158f,.679f,ink,-6);
        for(int j=-50;j<=50;j++)block(f,j*.18f,2.821f,-.119f,.078f,.126f,.836f,ash,-6);
    }
    void courtyardLife(const Frame& f){
        for(int s:{-1,1}){
            block(f,s*7.218f,0,-7.858f,3.674f,2.129f,.25f,chalk,-3);
            block(f,s*7.194f,2.096f,-7.85f,3.741f,.161f,.52f,ink,-6);
            for(int j=0;j<18;j++)block(f,s*(5.435f+j*.207f),2.161f,-7.85f,.097f,.126f,.56f,ash,-6);
            for(int j=0;j<21;j++){
                V a=f.at(s*(1.49f+.27f*j),0,dice.range(11,14));
                V b=a+V{dice.range(-.38f,.38f),dice.range(2,5),.19f};
                strut(a,b,.072f,rgb(0x5d8031),-5);
                for(int k=0;k<14;k++)leaf(b-up*(.097f*k),k*2.4f,.434f,mix(green,rgb(0x9dbf3e),dice.rate()));
            }
            for(int k=0;k<4;k++){
                auto a=f.at(1.194f*s,.133f,8.44f+.761f*k);
                drum(a-up*.133f,.144f,.892f,ash,-1,8);
                drum(a+up*.732f,.173f,.052f,trim,-1,8);
                oval(a+up*.856f,.109f,.137f,trim,-1);
            }
            block(f,1.194f*s,.578f,9.613f,.136f,.132f,2.232f,ash,-1,true);
        }
        for(int k=0;k<21;k++)block(f,0,0,8.184f+.62f*k,1.918f,.04f,.608f,trim*dice.range(.69f,.94f),-1);
        // Strings of sun-dried chillies hang from the west porch.
        for(int j=0;j<3;j++){
            V a=f.at(-6.972f,2.946f,-2.894f+j*.326f);
            strut(a,f.at(-7.269f,2.956f,-2.894f+j*.326f),.032f,wood,-2);
            strut(a,a-up*1.37f,.017f,bamboo,-7);
            for(int k=0;k<26;k++){
                auto b=a+polar(k*2.4f,.093f,-.21f-k*.043f);
                strut(b,b-polar(k*2.4f,.085f,-.059f),.013f,bamboo,-5);
                turn(b,.006f,-.151f,.035f,-.031f,6,rgb(0x9d1a19),red);
                turn(b,.035f,-.031f,.016f,0,6,red,rgb(0xff6f30));
            }
        }
        for(int i=0;i<5;i++){
            V a=f.at(5.473f+.593f*i,0,-6.373f);
            turn(a,.153f,0,.278f,.435f,18,dark,wood,-3);
            turn(a,.278f,.435f,.169f,.603f,18,wood,dark,-3);
            drum(a+up*.595f,.183f,.062f,dark,-3);
            turn(a,.224f,.636f,.149f,.711f,14,red,rgb(0xff4422),-7);
            drum(a+up*.693f,.155f,.074f,red,-7);
        }
        // A hen and her chicks under the blossom tree.
        for(int i=0;i<5;i++){
            float r=i==0?.191f:.087f,t=i==0?1.172f:2.914f+.49f*i;
            // Clear the tallest paving stone (.036 m) even under the
            // half-width of the hen's toe (.0087 m).
            V a=f.at(1.819f+(i==0?-.54f:.31f*i),.046f,4.033f+(i==0?0:.434f*sinf(t*3)));
            V b=a+up*(1.31f*r),c=b+polar(t,.831f*r,.93f*r),side=polar(t+tau/4,r,0);
            for(int s:{-1,1}){
                auto toe=a+side*(.31f*s);
                strut(toe,b+side*(.31f*s),r*.13f,bamboo);
                strut(toe,toe+polar(t,r*.433f,0),r*.091f,gold);
                oval(c+side*(s*.426f)+polar(t,.219f*r,.136f*r),r*.073f,r*.081f,ink,0,6);
                oval(b+side*(s*.62f),r*.528f,r*.52f,i?gold:wood,-7);
            }
            oval(b,r,r*.82f,i?gold:chalk,-7,12);
            oval(c,r*.532f,r*.592f,i?rgb(0xffeb84):chalk,-7,10);
            tri(c+up*.183f*r,c+polar(t,.862f*r,-.027f*r),c-up*.201f*r,gold);
            if(!i){
                for(int k=-1;k<=1;k++){
                    oval(c+polar(t,k*.182f*r,.57f*r),.027f,.053f,red,-7);
                    auto d=b+polar(t+.416f*k,-.97f*r,r*.55f);
                    oval(d,.054f,.119f,dark,-7);
                }
            }
        }
    }
    void compose(){
        ridge(104,25,rgb(0x91afb2),rgb(0x9bb4c3),128);
        ridge(66,13,rgb(0x567f75),rgb(0x668b85),119);
        ridge(33,5.1f,rgb(0x699444),rgb(0x417258),96);
        auto f=site(0,0);
        quad(f.at(-63,0,63),f.at(63,0,63),f.at(63,0,-63),f.at(-63,0,-63),rgb(0x979f53),-10);
        block(f,0,-.05f,0,17.89f,.061f,15.94f,rgb(0x937f69),-1);
        for(int i=-9;i<=9;i++)for(int j=-12;j<=13;j++){
            float x=i*.891f+(j%2?.418f:0);
            block(f,x,.012f,.563f*j,.879f,dice.range(.013f,.024f),.553f,mix(rgb(0x928d85),rgb(0xe4d8b8),dice.rate()),-1);
        }
        house(site(0,-7.35f),5.42f,true);house(site(-8.19f,-.48f,-tau/4),3.87f,false);
        gate();
        well(site(-3.1f,-2.89f,-.49f));grapes(site(4.91f,-2.11f,.087f));garden(site(-4.41f,3.44f,.11f));
        tree(f.at(-5.59f,0,-4.52f),4.42f,false);tree(f.at(7.45f,0,3.48f),5.33f,true);
        tree(f.at(3.62f,0,6.78f),4.67f,false);tree(f.at(-6.88f,0,5.5f),4.79f,true);
        for(int k=0;k<17;k++){
            V p=f.at((k/2-4)*1.88f+dice.range(-.36f,.36f),.029f,k%2?7.42f:-5.57f);
            if(abs(p.x)<1.89f)continue;
            turn(p,.174f,0,.235f,.396f,12,dark,wood,-3);
            drum(p+up*.343f,.246f,.067f,wood,-3);
            for(int i=0;i<10;i++){
                // Distribute the stems around the pot instead of starting
                // every square-section stalk at the same point.
                float theta=i*2.4f+.119f*k;
                auto a=p+polar(theta,.064f,.403f);
                auto b=p+polar(theta,dice.range(.1f,.32f),.403f+dice.range(.16f,.62f));
                strut(a,b,.01f,green,-5);leaf(a+up*.108f,theta,.303f,green);
                for(int j=0;j<6;j++)oval(b+polar(j*tau/6,.038f,.012f),.032f,.025f,k%3?red:chalk,0,5);
                oval(b,.032f,.037f,gold,0,5);
            }
        }
        courtyardLife(f);
        for(int j=0;j<124;j++){
            V a=f.at(dice.range(-5.6f,-1.13f),.039f,dice.range(-5.04f,1.05f));
            float t=dice.rate()*tau;tri(a,a+polar(t,.057f,.005f),a+polar(t+.61f,.042f,.002f),rgb(0xffc6be),-11);
        }
    }
};
inline void draw(Mesh& m,const Options& o){ Farm(m,o).compose(); }
} // namespace qscene::yard
