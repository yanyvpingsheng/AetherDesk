#pragma once
namespace qscene::resort {
using namespace harbor;
using harbor::Frame;
using std::sin;
using std::cos;

struct Lagoon : harbor::World {
    using World::World;
    static constexpr float floorY=-1.49f;
    V teak=rgb(0x9b5938),ivory=rgb(0xffedd1),brass=rgb(0xcf9553),ink=rgb(0x204756);
    Frame frame(float x,float z,float a=0)const{
        Frame f(0,0,0,a);f.origin={x,floorY,z};return f;
    }
    void cylinder(V p,float r,float top,float height,V c,float mat,int n=14,bool lid=true){
        for(int i=0;i<n;i++){
            float a=i*tau/n,b=(i+1)*tau/n;
            V l=p+polar(a,r,0),q=p+polar(b,r,0),k=p+polar(b,top,height),t=p+polar(a,top,height);
            fade(l,q,k,t,c*.86f,c,mat);
            if(lid)tri(p+up*height,t,k,c,mat);
        }
    }
    void ring(V p,float r,float tube,V c,V alternate,int n=36){
        auto at=[&](int i,int j){
            float t=j*tau/12;
            return p+polar(i*tau/n,r+tube*cos(t),tube*sin(t));
        };
        for(int i=0;i<n;i++)for(int j=0;j<12;j++){
            V color=i*8/n%2?c:alternate;
            quad(at(i,j),at(i+1,j),at(i+1,j+1),at(i,j+1),color,-7);
        }
    }
    void terrace(){
        Frame f=frame(0,0);
        // The water and its stone surround have independent silhouettes.
        quad({-6.4f,sea,-1.35f},{6.4f,sea,-1.35f},{6.4f,sea,-16},{-6.4f,sea,-16},rgb(0x12cfc9),-12);
        V chalk=rgb(0xe6c99e);
        auto pave=[&](float x,float z,float w,float d,int cols,int rows){
            float dx=w/cols,dz=d/rows;
            for(int i=0;i<cols;i++)for(int j=0;j<rows;j++){
                float a=x+i*dx,b=z+j*dz,right=x+(i+1)*dx,end=z+(j+1)*dz;
                if(x==-23&&i+1==cols)right=-6.4f;
                if(x==-6.4f&&i+1==cols)right=6.4f;
                V c=chalk*dice.range(.87f,1.08f);
                quad(f.at(a,0,b),f.at(a,0,end),f.at(right,0,end),f.at(right,0,b),c,-1);
            }
        };
        pave(-6.4f,-1.35f,12.8f,22.35f,12,21);
        for(float s:{-1.f,1.f}){
            pave(s<0?-23:6.4f,-16,16.6f,37,16,35);
            block(f,s*6.585f,-.23f,-8.695f,.37f,.257f,14.61f,ivory,-1);
            for(int k=0;k<20;k++){
                float z=-15.61f+.71f*k;
                block(f,s*6.394f,-.151f,z,.024f,.045f,.68f,k%3?rgb(0x13838f):rgb(0x48eedf),k%3?-3.f:.78f);
            }
        }
        block(f,0,-.27f,-1.164f,12.8f,.297f,.372f,ivory,-1);
        block(f,0,-.15f,-16.037f,12.8f,.017f,.074f,rgb(0x63e3db),.48f);
        for(int j=0;j<39;j++){
            float x=-6.15f+.322f*j;
            block(f,x,-.143f,-1.36f,.312f,.066f,.019f,j%3?ink:rgb(0x4dd3c9),-3);
        }
        for(float x:{-1.86f,-1.26f}){
            cylinder(f.at(x,.005f,-.66f),.094f,.083f,.06f,brass,-4);
            auto rail=[&](int i,int j){
                float u=std::clamp(i,0,14)*tau/28,v=j*tau/9;
                float y=i<0?.046f:i>14?-.28f:.31f+.41f*sin(u);
                return f.at(x+.026f*cos(v),y+.026f*sin(v)*sin(u),-1.17f+(.51f+.026f*sin(v))*cos(u));
            };
            for(int i=-1;i<15;i++)for(int j=0;j<9;j++){
                quad(rail(i,j),rail(i,j+1),rail(i+1,j+1),rail(i+1,j),trim,-4);
            }
        }
        ring({-2.9f,sea+.102f,-5.68f},.53f,.164f,rgb(0xff674c),ivory,48);
        ring({3.26f,sea+.098f,-9.74f},.51f,.168f,rgb(0xffce43),rgb(0xffab29),48);
    }
    void palm(V p,float h,float lean){
        float r=.028f*h;
        V bend=polar(lean,h*.19f,0);
        auto stem=[&](float t){return p+up*h*t+bend*(t*(1.6f-.6f*t));};
        int bands=24;
        for(int i=0;i<bands;i++){
            float t=float(i)/bands,q=float(i+1)/bands;
            float u=r*(1.19f-.51f*t+.38f*std::exp(-t*18)),v=u*.88f;
            V c=mix(rgb(0x674334),rgb(0xb78757),dice.rate());
            for(int j=0;j<9;j++){
                float a=j*tau/9,b=(j+1)*tau/9;
                V s=stem(t),e=stem(q);
                fade(s+polar(a,u,0),s+polar(b,u,0),e+polar(b,v,0),e+polar(a,v,0),c*.7f,c,-2);
                V next=stem(q)+up*.028f;
                quad(e+polar(a,v,0),e+polar(b,v,0),next+polar(b,u*.99f,0),next+polar(a,u*.99f,0),c*.63f,-2);
            }
        }
        V crown=stem(1);
        for(int j=0;j<17;j++){
            float a=j*2.4f+phase;
            V d=polar(a,1,0),s=cross(d,up);
            float reach=h*dice.range(.34f,.52f);
            float lift=.25f+.057f*j;
            auto arc=[&](float t){return crown+(d*t+up*t*(lift-.82f*t))*reach;};
            V greenery=mix(rgb(0x125344),rgb(0x89ae3d),dice.range(.16f,.96f));
            for(int i=0;i<11;i++){
                float t=i/11.f,q=(i+1)/11.f;
                V a0=arc(t),a1=arc(q);
                V rib=s*reach*.006f;
                quad(a0-rib,a1-rib,a1+rib,a0+rib,rgb(0x909740),-5);
                for(float sign:{-1.f,1.f}){
                    float span=.05f+.125f*sin(t*3.14f);
                    V delta=(s*(span*sign)+d*(span*.69f)-up*dice.range(.087f,.17f))*reach;
                    V tone=greenery*dice.range(.8f,1.13f);
                    V begin=a0+rib*sign,end=a1+rib*sign;
                    fade(begin,end,begin+delta+(end-begin)*.71f,begin+delta,tone*.68f,tone,-5);
                    tri(begin+delta,begin+delta+(end-begin)*.71f,begin+delta*1.37f,tone,-5);
                }
            }
        }
        for(int i=0;i<6;i++){
            V fruit=crown+polar(i*tau/6,r*.92f,-r*1.74f);
            cylinder(fruit,r*.35f,r*.75f,r*.88f,rgb(0x99702b),-5,7,false);
            cylinder(fruit+up*r*.88f,r*.75f,r*.28f,r*.72f,rgb(0x83843e),-5,7);
        }
    }
    void planter(V p,float size){
        for(int j=0;j<18;j++){
            V d=polar(j*2.4f+phase,size*dice.range(.26f,.65f),0);
            V tip=p+d+up*size*dice.range(.37f,1.12f);
            V mid=mix(p,tip,.58f)+up*.19f*size;
            V side=cross(d,up)*.215f;
            V c=mix(rgb(0x194e42),rgb(0x7caa3e),dice.rate());
            for(float k:{-1.f,1.f}){
                V edge=mid+side*k-up*size*.06f;
                tri(p,mid,edge,c*.45f,c,c*.8f,-5);
                tri(tip,mid,edge,c*1.14f,c,c*.8f,-5);
            }
        }
    }
    void hotel(Frame f,int rooms,int floors,bool gold){
        float w=rooms*3.65f,h=floors*3.04f;
        V wall=gold?rgb(0xe2bb81):rgb(0xfbeed9);
        block(f,0,-.18f,-3.76f,w,h+.43f,7.52f,wall,-3);
        block(f,0,h+.26f,-3.15f,w+1.6f,.24f,10.22f,ivory,-3,true);
        block(f,0,h+.53f,-4,w*.59f,1.25f,5,teak,-2);
        for(int j=0;j<floors;j++){
            float y=j*3.04f;
            block(f,0,y+.017f,1.04f,w+.48f,.185f,2.38f,ivory,-3,true);
            block(f,0,y+.088f,2.238f,w+.45f,.037f,.028f,rgb(0xffc276),.85f);
            for(int i=0;i<rooms;i++){
                float x=(i-(rooms-1)*.5f)*3.65f;
                bool lit=dice.rate()>.42f;
                V glass=lit?mix(rgb(0xffb76c),rgb(0xffe7ae),dice.rate()):mix(rgb(0x144052),rgb(0x6794a1),dice.rate());
                face(f,x-1.49f,x+1.49f,y+.21f,y+2.72f,.04f,glass,lit?.61f:-9.f);
                for(int k=-1;k<=1;k++)block(f,x+k*1.49f,y+.19f,.091f,.061f,2.58f,.063f,teak,-2);
                block(f,x-1.771f,y+.16f,.69f,.17f,2.98f,1.49f,wall,-3);
                face(f,x-1.68f,x+1.68f,y+.27f,y+.99f,2.051f,rgb(0x4c8793),-9);
                block(f,x,y+1.014f,2.054f,3.58f,.068f,.082f,teak,-2);
                for(float side:{-1.f,1.f})
                    block(f,x+side*1.7f,y+.195f,2.04f,.064f,.851f,.064f,brass,-4);
                block(f,x+1.12f,y+2.86f,1.15f,.38f,.082f,.29f,warm,.91f,true);
            }
        }
        for(float s:{-1.f,1.f}){
            float x=s*(w*.5f+.07f);
            for(int j=0;j<12;j++)
                block(f,x,.016f,-j*.57f,.2f,h+.08f,.201f,teak,-2);
        }
    }
    void parasol(Frame f,V fabric){
        cylinder(f.origin,.28f,.213f,.137f,ivory,-1);
        cylinder(f.origin+up*.113f,.042f,.032f,2.74f,teak,-2);
        cylinder(f.origin+up*2.85f,.084f,.068f,.132f,brass,-4);
        auto point=[&](int j,float t){
            float a=j*tau/36;
            float sag=j%3==0?0:.087f;
            return f.origin+polar(a,1.93f*t,2.884f-.24f*t-.31f*t*t-sag*t);
        };
        for(int i=0;i<36;i++){
            V color=(i/3)%2?ivory:fabric;
            V a=point(i,.46f),b=point(i+1,.46f),c=point(i+1,1),d=point(i,1);
            tri(f.origin+up*2.884f,a,b,color,-7);
            quad(a,d,c,b,color,-7);quad(d,c,c-up*.127f,d-up*.127f,color*.88f,-7);
            if(i%3==0)strut(f.origin+polar(i*tau/36,.039f,2.17f),a-up*.036f,.026f,teak,-2);
        }
    }
    void daybed(Frame f,V color){
        for(float x:{-.326f,.326f})for(float z:{-.73f,.68f})
            block(f,x,0,z,.088f,.283f,.112f,teak,-2);
        block(f,0,.261f,0,.845f,.107f,2.09f,teak,-2);
        block(f,0,.342f,-.36f,.791f,.162f,1.32f,ivory,-7);
        for(float x:{-.36f,.36f})
            strut(f.at(x,.317f,.32f),f.at(x,.893f,.995f),.084f,teak,-2);
        for(int i=0;i<9;i++){
            float k=i/9.f,l=(i+1)/9.f;
            quad(f.at(-.393f,.499f+.54f*k,.29f+k*.68f),f.at(.393f,.499f+.54f*k,.29f+k*.68f),
                 f.at(.393f,.499f+.54f*l,.29f+l*.68f),f.at(-.393f,.499f+.54f*l,.29f+l*.68f),i%2?ivory:color,-7);
        }
        block(f,0,.51f,-.64f,.811f,.03f,.34f,color,-7);
        block(f,0,.866f,.802f,.59f,.192f,.147f,ivory,-7,true);
    }
    void drink(V p,V juice){
        cylinder(p,.063f,.095f,.199f,juice,-9);
        cylinder(p+up*.201f,.092f,.093f,.009f,ivory,-3);
        strut(p+up*.19f,p+V{.092f,.346f,.02f},.012f,rgb(0xff7767),-7);
        V q=p+V{-.068f,.211f,-.025f};
        for(int k=0;k<12;k++){
            auto slice=[&](int i){return q+V{cos(i*tau/12)*.059f,sin(i*tau/12)*.059f,0};};
            tri(q,slice(k),slice(k+1),ivory,rgb(0xff9326),rgb(0xffbd30),-7);
        }
    }
    void cantina(Frame f){
        // Open timber pavilion with pendant lights and a stone serving top.
        block(f,0,.013f,.8f,6,.955f,1.006f,teak,-2);
        for(int k=0;k<48;k++)block(f,k*.123f-2.9f,.027f,1.334f,.05f,.92f,.08f,brass,-2);
        block(f,0,.94f,.79f,6.44f,.14f,1.33f,ivory,-1);
        block(f,0,.879f,1.38f,5.92f,.045f,.049f,warm,.92f);
        for(float s:{-1.f,1.f})for(float t:{-1.f,1.f})
            block(f,s*3.45f,0,t*1.95f,.22f,3.21f,.22f,teak,-2);
        block(f,0,3.16f,0,7.78f,.233f,4.89f,teak,-2,true);
        for(int i=0;i<30;i++)block(f,i*.25f-3.62f,3.05f,0,.1f,.127f,5.16f,brass,-2);
        for(int i=0;i<5;i++){
            float x=i*1.2f-2.4f;
            V p=f.at(x,0,2);
            cylinder(p,.25f,.158f,.085f,brass,-4);
            cylinder(p+up*.06f,.051f,.051f,.667f,brass,-4);
            cylinder(p+up*.703f,.283f,.282f,.127f,rgb(0x21857a),-7);
            drink(f.at(x,1.081f,1.12f),i%2?rgb(0xfca243):rgb(0xff7080));
            strut(f.at(x,3.13f,.9f),f.at(x,2.45f,.9f),.015f,ink,-4);
            cylinder(f.at(x,2.23f,.9f),.214f,.072f,.303f,rgb(0xffb664),.71f);
        }
        for(int j=0;j<3;j++){
            float y=.94f+j*.64f;
            block(f,0,y,-1.72f,6.9f,.1f,.52f,teak,-2);
            for(int k=0;k<20;k++){
                V p=f.at(k*.304f-2.94f,y+.101f,-1.72f);
                float h=dice.range(.19f,.32f);
                V c=k%3?rgb(0x1b6a59):rgb(0xc8762f);
                cylinder(p,.092f,.071f,h,c,-9,7);
                cylinder(p+up*(h-.018f),.044f,.042f,.12f,c,-9,7);
            }
        }
    }
    void coast(){
        for(int j=0;j<20;j++){
            float a=(j+.24f)*tau/20,r=dice.range(85,164);
            V p=polar(a,r,sea-.28f);
            float span=dice.range(12,29),h=dice.range(4,17);
            auto rim=[&](int i,int k){
                float b=i*tau/32,scale=1-.19f*k;
                float u=h*k*.19f*(.89f+.38f*sin(3*b+a)+.14f*cos(8*b+a*3)+.12f*sin(11*b));
                return p+polar(b,span*scale*(1+.19f*sin(b*5+a)),u)+V{.062f*k*span,0,.039f*k*span};
            };
            for(int i=0;i<32;i++){
                for(int k=0;k<4;k++)
                    fade(rim(i,k),rim(i+1,k),rim(i+1,k+1),rim(i,k+1),
                         k?rgb(0x285651):rgb(0xd3ab74),rgb(0x2c7360),-1);
                tri(rim(i,4),rim(i+1,4),p+up*h,rgb(0x34725e),-5);
            }
        }
    }
    void sail(float x,float z,float scale){
        V p={x,sea,z};
        auto at=[&](float horizontal,float height,float depth=0.f){
            return p+V{horizontal,height,depth}*scale;
        };
        V hull=rgb(0xf8e6c4);
        for(int i=0;i<28;i++){
            auto edge=[&](int k,bool upper){
                float a=k*tau/28;
                return at(cos(a)*(upper?3.89f:3.22f),upper?.66f+.22f*cos(2*a):-.36f,sin(a)*(upper?1.1f:.92f));
            };
            quad(edge(i,false),edge(i+1,false),edge(i+1,true),edge(i,true),hull,-3);
        }
        strut(at(0,.41f),at(0,8.66f),scale*.089f,teak,-2);
        for(int i=0;i<11;i++){
            float t=i/11.f,q=(i+1)/11.f;
            auto sheet=[&](float u,float side){
                return at(side*(.12f+(1-u)*3.18f),1.06f+u*(side>0?6.81f:7.46f),sin(u*3.14f)*.49f);
            };
            for(float side:{-1.f,1.f}){
                V a=sheet(t,side),b=sheet(q,side);
                quad(a,b,at(.11f*side,(b.y-sea)/scale),at(.11f*side,(a.y-sea)/scale),
                     i==1||i==9?rgb(0xeb7252):ivory,-7);
            }
        }
        tri(at(0,8.61f),at(0,8.09f),at(-1.11f,8.42f),rgb(0xff6246),-7);
    }

    void urn(V p,float r){
        cylinder(p,r*.43f,r*.57f,r*.44f,ivory,-3,18,false);
        cylinder(p+up*r*.44f,r*.57f,r*.52f,r*.37f,ivory,-3,18,false);
        cylinder(p+up*r*.81f,r*.545f,r*.553f,r*.089f,brass,-4,18);
        planter(p+up*r*.844f,1.48f*r);
        for(int j=0;j<12;j++){
            V start=p+polar(j*2.4f,r*.31f,r*.876f);
            V bud=start+polar(j*2.4f,r*.42f,r*dice.range(.55f,1.12f));
            strut(start,bud,.018f,rgb(0x448645),-5);
            for(int i=0;i<6;i++){
                V d=polar(i*tau/6,r*.096f,.059f),s=cross(d,up)*.51f;
                tri(bud,bud+d+s,bud+d-s,rgb(0xffd252),rgb(0xff7082),rgb(0xff6886),-5);
            }
        }
    }
    void build(){
        terrace();coast();
        hotel(frame(-14.84f,-6.5f,-1.51f),5,5,true);
        hotel(frame(15.34f,-5.6f,1.49f),5,3,false);
        hotel(frame(-12.18f,9.4f,-2.01f),3,8,false);
        hotel(frame(12.88f,10.22f,2.01f),3,6,true);
        hotel(frame(.42f,16.9f,3.14159f),4,5,false);
        hotel(frame(-25,-20.6f,-.85f),4,3,true);
        for(float s:{-1.f,1.f}){
            for(int i=0;i<3;i++){
                float z=-12.75f+i*4.83f;
                float a=-s*1.57f;
                Frame shade=frame(s*9.48f,z,a);
                parasol(shade,i%2?rgb(0x23acaa):rgb(0xec8860));
                for(float k:{-1.f,1.f})daybed(frame(s*8.32f,z+.85f*k,a),rgb(0x289397));
                palm(frame(s*10.97f,z+1.89f).origin,dice.range(5.8f,8.3f),-s*1.39f);
            }
            palm(frame(s*7.19f,-15.23f).origin,6.45f,-s*1.22f);
            palm(frame(s*4.98f,-.31f).origin,5.72f,-s*.72f);
            palm(frame(s*7.2f,6.3f).origin,6.97f,-s*1.96f);
            palm(frame(s*4.7f,11.96f).origin,8.1f,-s*2.53f);
            parasol(frame(s*3.7f,1.42f),rgb(0x1eb3ac));
            daybed(frame(s*2.92f,.285f,s*.11f),rgb(0x299d9d));
            daybed(frame(s*4.47f,.63f,-s*.16f),rgb(0xff9066));
            V p=frame(s*2.12f,-.36f).origin;
            cylinder(p,.214f,.12f,.438f,teak,-2);
            cylinder(p+up*.423f,.359f,.359f,.065f,ivory,-1,24);
            drink(p+up*.489f,rgb(0xff9651));
            for(int i=0;i<40;i++){
                float z=-15.1f+i*.684f;
                planter(frame(s*(11.73f+.38f*sin(i*2.f)),z).origin,dice.range(.63f,1.38f));
            }
        }
        cantina(frame(0,7.69f,3.14159f));
        for(float s:{-1.f,1.f}){
            urn(frame(3.98f*s,4.97f).origin,.82f);
            urn(frame(4.88f*s,5.18f).origin,.58f);
            urn(frame(8.21f*s,-15.03f).origin,.74f);
            urn(frame(6.95f*s,-.09f).origin,.68f);
        }
        sail(-8.22f,-55.8f,.82f);sail(18.19f,-72.64f,.62f);
    }
};
inline void draw(Mesh& out,const Options& options){Lagoon(out,options).build();}
}
