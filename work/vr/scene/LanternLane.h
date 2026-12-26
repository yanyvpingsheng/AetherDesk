#pragma once

namespace qscene::lane {
using harbor::deck;
using harbor::Frame;
using harbor::mix;
using harbor::polar;
using harbor::rgb;
using harbor::tau;
using harbor::up;

// All small architecture is built in shop coordinates. Local +Z points out
// of the shop, local +X runs along the facade; dimensions are in metres.
struct Lane:harbor::World {
    using World::World;
    const V ink=rgb(0x292333),cedar=rgb(0x814635),larch=rgb(0xb67747);
    const V red=rgb(0xcf4221),gold=rgb(0xffb849),tile=rgb(0x435675);
    const V ivory=rgb(0xffedbc),paper=rgb(0xffcc72),coal=rgb(0x232737);
    static constexpr float pitch=6.4f;

    Frame place(float x,float z,float angle=0){
        Frame f(angle,0,deck);f.origin={x,deck,z};return f;
    }
    // Tapered, optionally lit surfaces of revolution, used for everything
    // from the paper lantern ribs to the stone plinths and bronze finial.
    void ring(V p,float r,float y,float R,float Y,int n,V c,V top,float gl){
        V a=p+polar(0,r,y),b=p+polar(0,R,Y);
        for(int i=1;i<=n;i++){
            float t=i*tau/n;
            V d=p+polar(t,r,y),e=p+polar(t,R,Y);
            if(r>0)tri(a,e,d,c,top,c,gl);
            if(R>0)tri(a,b,e,c,top,top,gl);
            a=d;b=e;
        }
    }
    void tube(V p,float r,float y,float h,V c,float gl,int n=8){
        ring(p,r,y,r,y+h,n,c,c,gl);
    }
    void lantern(V p,float s,bool pale,bool detail){
        int n=detail?12:8;
        V edge=pale?rgb(0xcf5a23):rgb(0xa0141e);
        V mid=pale?rgb(0xffbc55):rgb(0xff3913);
        V core=pale?rgb(0xffed9c):rgb(0xff8134);
        auto band=[&](float a,float y,float b,float h,V low,V high,float gl){
            ring(p,s*a,s*y,s*b,s*h,n,low,high,gl);
        };
        band(0,-1.24f,.50f,-1.24f,ink,ink,-4);
        band(.50f,-1.24f,.50f,-1.06f,ink,ink,-4);
        band(.50f,-1.06f,.88f,-.77f,edge,mid,.80f);
        band(.88f,-.77f,1,-.38f,mid,core,.96f);
        band(1,-.38f,1,.38f,core,core,.98f);
        band(1,.38f,.88f,.77f,core,mid,.96f);
        band(.88f,.77f,.50f,1.06f,mid,edge,.80f);
        band(.50f,1.06f,.50f,1.24f,ink,ink,-4);
        band(.50f,1.24f,0,1.24f,ink,ink,-4);
        if(detail){
            for(int i=-3;i<=3;i++){
                float y=i*.215f,r=1.015f-(std::max)(std::abs(y)-.38f,0.f)*.30f;
                band(r,y-.020f,r,y+.020f,edge,mid,.38f);
            }
            band(.08f,-1.24f,.145f,-1.95f,red,red,.38f);
            band(.145f,-1.95f,.12f,-2.04f,gold,gold,.58f);
        }
    }
    // Offset joints and beveled edges break the reflected bands of light
    // on the road. Bloom and pool lighting are applied by the material pass.
    void paving(){
        auto p=[](float x,float z,float y=0.f){return V{x,deck+y,z};};
        quad(p(-20,-45,-.027f),p(-20,45,-.027f),p(20,45,-.027f),p(20,-45,-.027f),coal,-8);
        for(int j=-71;j<71;j++){
            float z=j*.45f;
            float x=-3.34f;
            while(x<3.339f){
                float X=x+dice.range(.56f,1.04f);
                if(x<-3.3f&&j%2)X=x+dice.range(.30f,.47f);
                if(X>2.99f)X=3.34f;
                V tint=mix(rgb(0x5c6480),rgb(0x93867c),dice.rate())*dice.range(.7f,1.09f);
                float a=x+.007f,b=X-.007f,t=z+.007f,u=z+.443f;
                auto stone=[&](float l,float h){
                    float d=std::abs(l);
                    float pool=(std::max)(0.f,(d-1.8f)*.38f);
                    return mix(tint,rgb(0xc37348),pool*(.5f+.5f*std::cos((h-1.15f)*tau/3.2f)));
                };
                V v0=p(a,t),v1=p(a,u),v2=p(b,u),v3=p(b,t);
                V c0=stone(a,t),c1=stone(a,u),c2=stone(b,u),c3=stone(b,t);
                tri(v0,v1,v2,c0,c1,c2,-8);tri(v0,v2,v3,c0,c2,c3,-8);
                if(std::abs(z)<7)fade(v1-up*.02f,v2-up*.02f,v2,v1,ink,tint*.85f,-1);
                x=X;
            }
        }
        for(int side:{-1,1}){
            Frame f=place(0,0);
            for(int j=-35;j<35;j++){
                float z=(j+.5f)*.9f;
                block(f,side*3.495f,-.024f,z,.264f,.087f,.884f,rgb(0x8e8d96)*dice.range(.74f,1.f),-1);
                float a=side*3.635f,b=side*6.f;
                if(a>b)std::swap(a,b);
                V c=rgb(0x946d5b)*dice.range(.68f,1.f);
                V A=p(a,z-.441f,.046f),B=p(a,z+.441f,.046f),C=p(b,z+.441f,.046f),D=p(b,z-.441f,.046f);
                fade(A,B,C,D,side<0?ink:c,side<0?c:ink,-1);
                if(j%5==0)for(int i=0;i<8;i++){
                    float k=z+i*.047f;
                    quad(p(side*3.33f,k,.004f),p(side*3.33f,k+.02f,.004f),p(side*3.38f,k+.02f,.004f),p(side*3.38f,k,.004f),steel,-4);
                }
            }
        }
    }
    // Four hand-drawn crests: chrysanthemum, sunrise, folding fan and plum.
    // These are ornaments, so they remain legible from either end of the lane.
    void crest(const Frame& f,float x,float h,float z,float r,int style,V color,float gl){
        auto pt=[&](float a,float b){return f.at(x+a*r,h+b*r,z);};
        auto arc=[&](float angle,float d){return pt(std::sin(angle)*d,std::cos(angle)*d);};
        int n=style==0?10:style==3?5:8;
        for(int i=0;i<n;i++){
            float t=i*tau/n;
            if(style==1){
                tri(pt(0,0),arc(t+tau/n,.54f),arc(t,.54f),color,gl);
                quad(arc(t-.065f,.68f),arc(t-.11f,1),arc(t+.11f,1),arc(t+.065f,.68f),color,gl);
            }else if(style==2){
                float a=(i-4)*.31f;
                auto fan=[&](float b,float k){return arc(b,k)-up*(.70f*r);};
                quad(fan(a,.12f),fan(a,1.38f),fan(a+.264f,1.38f),fan(a+.264f,.12f),color,gl);
            }else{
                float spread=.39f*tau/n;
                V l=arc(t-spread,.62f),m=arc(t,.12f),a=arc(t+spread,.62f);
                quad(m,l,arc(t,1),a,color,gl);
            }
        }
    }
    void noren(const Frame& f,float x,float y,float z,float width,V dye,int motif){
        strut(f.at(x-width*.56f,y,z),f.at(x+width*.56f,y,z),.046f,larch,-2);
        const int n=5;
        float dx=width/n;
        for(int i=0;i<n;i++){
            float l=x-width*.5f+i*dx+.009f,b=l+dx-.02f,m=(l+b)*.5f;
            float reach=dice.range(.62f,.75f),lift=dice.range(.06f,.12f);
            V a=f.at(l,y,z),u=f.at(m,y,z+.022f),c=f.at(b,y,z);
            V d=f.at(l+.024f,y-reach,z+lift),v=f.at(m+.015f,y-reach+.012f,z+lift+.045f),e=f.at(b-.009f,y-reach,z+lift);
            fade(d,v,u,a,dye*1.16f,dye*.72f,-7);fade(v,e,c,u,dye*.87f,dye*.52f,-7);
            quad(d,e,e+up*.023f,d+up*.023f,ivory,.29f);
            if(i>0&&i<4)crest(f,m,y-.33f,z+lift*.5f+.061f,dx*.388f,motif,ivory,.44f);
        }
    }
    // Curved machiya eaves, exposed end-grain, ridge tiles and repeating rafters.
    void awning(const Frame& f,float h,float z,float span,float depth,float rise,bool nearView){
        int n=nearView?22:12;
        auto at=[&](float u,float v){
            float edge=u*u;edge*=edge*edge;
            return f.at(span*u,h+rise*(1-v)*(1-v)+(.055f+.11f*v)*edge,z+v*depth);
        };
        for(int i=0;i<n;i++){
            float a=2.f*i/n-1,b=2.f*(i+1)/n-1;
            V lip=at(a,1),end=at(b,1);
            for(int j=0;j<3;j++){
                float t=j/3.f,k=(j+1)/3.f;
                quad(at(a,t),at(a,k),at(b,k),at(b,t),snow?trim:tile*(i%2?.89f:1.06f),-6);
                if(nearView){
                    V x=at(a,t),y=at(a,k);
                    quad(x,y,y+f.x*.043f+up*.042f,x+f.x*.043f+up*.042f,rgb(0x79889d),-6);
                }
            }
            // Inlay the silver stripe in the fascia instead of drawing a
            // second surface on it. Use identical endpoints at both seams.
            quad(lip-up*.145f,end-up*.145f,end-up*.085f,lip-up*.085f,rgb(0x3b3649),-6);
            quad(lip-up*.085f,end-up*.085f,end-up*.045f,lip-up*.045f,rgb(0x8491a5),-6);
            quad(lip-up*.045f,end-up*.045f,end,lip,rgb(0x3b3649),-6);
            quad(lip-up*.145f,at(a,0)-up*.145f,at(b,0)-up*.145f,end-up*.145f,ink,-2);
            if(nearView||i%2==0){
                V inset=f.x*(i==0?.068f:0.f);
                strut(lip-up*.18f-f.z*.063f+inset,at(a,0)-up*.15f+inset,.083f,cedar,-2);
            }
        }
    }
    void shoji(const Frame& f,float x,float y,float z,float w,float h,int divisions,V tint,bool lit){
        float l=x-w*.5f,r=l+w;
        V low=lit?mix(red,tint,.62f):rgb(0x202a47),high=lit?tint:rgb(0x66769b);
        fade(f.at(l,y,z),f.at(r,y,z),f.at(r,y+h,z),f.at(l,y+h,z),low,high,lit?.66f:-9.f);
        for(int i=0;i<=divisions;i++){
            float a=l+i*w/divisions,d=i%4==0?.034f:.014f;
            face(f,a-d,a+d,y,y+h,z+.017f,ink,-2);
        }
        for(int i=0;i<=4;i++){
            float a=y+h*i*.25f;
            face(f,l,r,a-.018f,a+.018f,z+.026f,cedar,-2);
        }
    }
    void sign(const Frame& f,float x,float y,V dye,int motif){
        Frame s=f;s.origin=f.at(x,y,.95f);s.x=f.z;s.z=f.x*-1;
        strut(f.at(x,y+.88f,0),f.at(x,y+.88f,1.55f),.064f,coal,-4);
        block(s,0,-.78f,0,.89f,1.58f,.16f,ink,-2,true);
        for(float side:{-1.f,1.f}){
            face(s,-.406f,.406f,-.73f,.752f,.085f*side,ivory,.69f);
            face(s,-.367f,.367f,-.683f,.704f,.092f*side,dye,.6f);
            crest(s,0,.155f,side*.10f,.305f,motif,ivory,.94f);
            for(int i=0;i<3;i++)face(s,-.24f,.24f,-.31f-i*.081f,-.283f-i*.081f,.104f*side,ivory,.87f);
        }
    }
    void shop(int side,int j){
        int id=side>0?j+4:j+13;
        bool nearView=std::abs(j+.5f)<2.1f;
        Frame f=place(side*dice.range(5.29f,5.67f),(j+.5f)*pitch,side*tau*.25f);
        V dyes[]={rgb(0xd3412e),rgb(0x267783),rgb(0x34498c),rgb(0xb33256),rgb(0x8b542f),rgb(0x21695a)};
        V dye=dyes[(id*5+id/4)%6],wood=mix(cedar,ink,dice.range(.06f,.49f));
        float h=dice.range(5.43f,6.65f),door=id%2?.64f:-.64f;
        V plaster=mix(rgb(0xecd3aa),rgb(0x768295),dice.range(.08f,.80f));
        // Individual party walls are recessed on either side of a narrow
        // joint. A dark timber behind it closes the view into the seam.
        block(f,0,0,-2.89f,pitch-.024f,h,5.71f,plaster,-3);
        if(j<3)block(f,side*pitch*.5f,0,-.66f,.092f,5.28f,.22f,ink,-2);
        face(f,-3.18f,3.18f,0,3.30f,.004f,wood,-2);
        block(f,0,.044f,.29f,6.31f,.14f,.87f,rgb(0x58505a),-1);
        block(f,door,.048f,.744f,2.05f,.08f,.33f,rgb(0x81736c),-1);
        for(int k=0;k<=4;k++){
            float x=k*1.55f-3.10f;
            block(f,x,.182f,.0735f,.136f,h-.23f,.187f,wood,-2);
            block(f,x,.162f,.098f,.182f,.246f,.204f,steel,-1);
        }
        for(float v:{.26f,2.48f,3.28f,h-.24f})
            block(f,0,v,.074f,6.358f,.152f,.207f,wood,-2,true);
        V tint=id%4==1?rgb(0xffe9ad):id%4==3?rgb(0xffac51):paper;
        shoji(f,door,.23f,.17f,1.67f,2.18f,8,tint,true);
        face(f,door-.83f,door+.83f,.24f,.59f,.204f,wood,-2);
        block(f,door,.22f,.205f,.051f,2.24f,.061f,larch,-2);
        for(int k:{-1,1}){
            float edge=door+k*.91f,x=(edge+k*3.03f)*.5f,w=std::abs(k*3.03f-edge);
            shoji(f,x,.78f,.092f,w,1.60f,8,tint,id%3!=0||k<0);
            for(int i=0;i<9;i++){
                float a=x+w*(i/9.f-.5f);
                face(f,a,a+.042f,.25f,.77f,.162f,larch,-2);
            }
            block(f,x,.68f,.22f,w-.018f,.11f,.42f,wood,-2,true);
            block(f,edge,.15f,.19f,.121f,2.50f,.17f,wood,-2);
        }
        noren(f,door,2.43f,.48f,2.14f,dye,id%4);
        awning(f,2.93f,.045f,3.18f,1.49f,.51f,nearView);
        for(int k:{-1,1}){
            float x=k*2.14f;
            V p=f.at(x,2.14f,1.205f);
            strut(p+up*.24f,p+up*.77f,.025f,ink,-4);
            lantern(p,(id+k)%3==0?.294f:.237f,(id+2*k)%5==0,nearView);
            strut(f.at(k*2.94f,2.22f,.16f),f.at(k*2.94f,2.83f,1.12f),.094f,wood,-2);
        }
        for(int i=-1;i<=1;i++){
            float x=i*1.90f;
            bool lit=(id+i)%4!=1;
            shoji(f,x,3.65f,.106f,1.71f,h-4.18f,8,id%2?ivory:paper,lit);
            block(f,x,3.54f,.181f,1.85f,.098f,.29f,wood,-2,true);
        }
        if(id%3){
            block(f,0,3.48f,.40f,5.97f,.11f,.96f,wood,-2,true);
            block(f,0,4.18f,.87f,6.01f,.084f,.113f,cedar,-2,true);
            for(int i=-12;i<=12;i++){
                float x=i*.24f;
                if(i%4==0)strut(f.at(x,3.59f,.84f),f.at(x,4.21f,.84f),.08f,wood,-2);
                else face(f,x-.019f,x+.019f,3.54f,4.2f,.84f,wood,-2);
            }
        }
        awning(f,h-.14f,-2.82f,3.17f,3.98f,1.36f,nearView);
        if(id%3!=0||nearView)sign(f,door>0?-2.71f:2.71f,4.22f,dye,id%4);
    }
    // Shared mitre vertices prevent even sub-millimetre overlap when the
    // temple is turned at an angle relative to the world axes.
    void galleryRail(const Frame& f,float y,float radius,float width,float glow){
        float r=radius-width*.5f,R=radius+width*.5f;
        float bottom=y-width*.5f,top=y+width*.5f;
        auto corner=[&](int i,float d,float h){return f.at(i==0||i==3?-d:d,h,i<2?d:-d);};
        for(int i=0;i<4;i++){
            int j=(i+1)%4;
            quad(corner(i,R,bottom),corner(j,R,bottom),corner(j,R,top),corner(i,R,top),red,glow);
            quad(corner(j,r,bottom),corner(i,r,bottom),corner(i,r,top),corner(j,r,top),red,glow);
            quad(corner(i,R,top),corner(j,R,top),corner(j,r,top),corner(i,r,top),red,glow);
            quad(corner(i,r,bottom),corner(j,r,bottom),corner(j,R,bottom),corner(i,R,bottom),red,glow);
        }
    }
    // A five-storey temple, its hip corners sweeping up above each successive
    // gallery. Also close the far end of the street with a shrine gate.
    void temple(){
        Frame f=place(-.75f,-32,.19f);
        for(int i=0;i<7;i++)block(f,0,i*.16f,0,11.f-.61f*i,.16f,11.f-.61f*i,rgb(0x777182),-1);
        for(int floor=0;floor<5;floor++){
            float y=1.12f+2.79f*floor,r=3.19f-.425f*floor;
            block(f,0,y,0,2*r,2.80f,2*r,red,-2);
            galleryRail(f,y+.52f,r+.44f,.088f,.38f);
            galleryRail(f,y+.018f,r+.49f,.15f,.32f);
            for(int side=0;side<4;side++){
                Frame b=f;
                for(int j=0;j<side;j++){V a=b.x;b.x=b.z;b.z=a*-1;}
                face(b,-r,r,y+.17f,y+1.77f,r+.015f,ivory,-3);
                shoji(b,0,y+.34f,r+.035f,r*1.53f,1.37f,12,paper,true);
                for(int j=-2;j<=2;j++){
                    float x=r*j*.5f;
                    strut(b.at(x,y,r+.103f),b.at(x,y+2.04f,r+.103f),.168f,red,.3f);
                    float bracket=std::clamp(x,-r+.16f,r-.16f);
                    block(b,bracket,y+1.62f,r+.27f,.29f,.16f,.55f,gold,.4f,true);
                }
                auto corner=[&](float u,float v){
                    float w=(r+1.66f)*v;
                    return b.at(u*w,y+1.93f+1.84f*(1-v)*(1-v)+.56f*u*u*u*u*v,w);
                };
                for(int j=0;j<10;j++){
                    float l=j*.2f-1,t=(j+1)*.2f-1;
                    for(int k=0;k<3;k++){
                        float v=.15f+.85f*k/3.f,q=.15f+.85f*(k+1)/3.f;
                        quad(corner(l,v),corner(l,q),corner(t,q),corner(t,v),snow?trim:tile,-6);
                    }
                    V a=corner(l,1),e=corner(t,1);
                    quad(a-up*.14f,e-up*.14f,e,a,tile,-6);
                    quad(a-up*.19f,e-up*.19f,e-up*.14f,a-up*.14f,gold,.62f);
                    quad(corner(l,.50f)-up*.24f,corner(t,.50f)-up*.24f,e-up*.19f,a-up*.19f,cedar,-2);
                }
            }
        }
        V top=f.at(0,15.19f,0);
        ring(top,.51f,0,.037f,3.33f,10,tile,gold,.48f);
        for(int i=0;i<9;i++)tube(top,.49f-.033f*i,.53f+i*.24f,.084f,gold,.59f);
        f=place(0,24,tau*.5f);
        for(int side:{-1,1}){
            V a=f.at(side*2.59f,0,0);
            tube(a,.26f,0,5.55f,red,.31f,12);tube(a,.29f,0,1.15f,ink,-1);
            tube(a,.36f,0,.28f,steel,-1);tube(a,.32f,4.95f,.16f,gold,.57f);
        }
        block(f,0,4.14f,0,7.4f,.29f,.31f,red,.29f,true);
        block(f,0,4.43f,0,.51f,.96f,.27f,red,.29f);
        for(int j=0;j<16;j++){
            float a=j*.52f-4.16f,b=(j+1)*.52f-4.16f;
            auto arc=[&](float x){return f.at(x,5.38f+.028f*x*x,0);};
            curvedBeam(arc(a),arc(b),.37f,red,.26f);
            curvedBeam(arc(a)+up*.32f,arc(b)+up*.32f,.42f,ink,-6);
        }
        for(int s:{-1,1}){
            f=place(0,s*38.f);
            block(f,0,0,0,36,3.12f,2.7f,cedar,-2);
            block(f,0,3.10f,0,37,.47f,3.4f,tile,-6,true);
        }
    }
    // A constant vertical section makes neighbouring segments of a sagging
    // cable or curved lintel share exactly one edge, even at a steep bend.
    void curvedBeam(V a,V b,float w,V color,float gl){
        V side=unit(cross(b-a,up))*(w*.5f),v=up*(-w*.5f);
        V corners[]={side+v,v-side,(side+v)*-1,side-v};
        for(int i=0;i<4;i++){
            V p=corners[i],q=corners[(i+1)%4];
            quad(a+p,a+q,b+q,b+p,color,gl);
        }
    }
    void wires(){
        for(int side:{-1,1}){
            float x=side*4.04f;
            for(int k=-2;k<=2;k++){
                V a{x,deck,12.8f*k+side*.48f};
                tube(a,.087f,0,7.18f,coal,-4);
                V crossbar=a+up*6.92f;
                strut(crossbar-V{.67f,0,0},crossbar+V{.67f,0,0},.116f,coal,-4);
                for(int i=-1;i<=1;i++){
                    V p=crossbar+V{i*.56f,.11f,0};
                    tube(p,.063f,-.052f,.16f,trim,-3);
                    if(k==2)continue;
                    V last=p;
                    for(int j=1;j<=7;j++){
                        float t=j/7.f;
                        V q=p+V{0,-t*(1-t)*(2.38f+i*.54f),12.8f*t};
                        curvedBeam(last,q,.022f,coal,-4);last=q;
                    }
                }
            }
        }
        auto festival=[&](float z,float h,float skew,bool flags){
            auto cord=[&](float t){return V{10.8f*(t-.5f),h-3.8f*t*(1-t),z+skew*(t-.5f)};};
            V a=cord(0);
            for(int i=1;i<=16;i++){
                V b=cord(i/16.f);curvedBeam(a,b,.028f,ink,-4);
                if(flags){
                    V color=i%3==0?red:i%3==1?ivory:rgb(0x458e9c);
                    tri(a,b,mix(a,b,.45f)+V{.02f,-.51f,.076f},color,-7);
                }else if(i>1&&i<15&&i%2==0){
                    lantern(b-up*.249f,.172f,i%4==0,false);
                    strut(b,b-up*.10f,.024f,ink,-4);
                }
                a=b;
            }
        };
        festival(-13.1f,4.28f,.25f,false);festival(8.41f,4.53f,1.58f,false);
        if(busy){
            festival(-6.3f,4.84f,-1.34f,false);festival(-4.14f,4.74f,-1.55f,true);
            festival(3.15f,4.70f,1.21f,true);festival(16.3f,4.28f,-1.3f,false);
            festival(-20.18f,4.44f,1.63f,false);
        }
    }
    void branch(V a,V b,float r,float R){
        V axis=unit(b-a),x=unit(cross(axis,V{0,0,1})),z=cross(axis,x);
        V p=x;
        for(int j=1;j<=6;j++){
            V q=x*std::cos(j*tau/6)+z*std::sin(j*tau/6);
            V shade=mix(rgb(0x402332),rgb(0x845044),.50f+.36f*std::sin(float(j)));
            quad(a+p*r,a+q*r,b+q*R,b+p*R,shade,-2);
            p=q;
        }
    }
    // Slightly cupped florets with five folded petals. Individual flowers
    // project beyond each cluster, especially along backlit silhouettes.
    void floret(V p,V normal,float r,V tint){
        V x=unit(cross(normal,up))*r,y=cross(normal,x);
        V bud=rgb(0xff9c84),rim=mix(tint,rgb(0xfff6e9),dice.range(.44f,.93f));
        float spin=dice.rate()*tau;
        for(int j=0;j<5;j++){
            float a=spin+j*tau/5;
            V stem=x*std::sin(a)+y*std::cos(a),side=cross(stem,normal);
            V l=p+stem*.59f-side*.43f,m=p+stem+normal*(.28f*r),q=p+stem*.59f+side*.43f;
            tri(p,l,m,bud,tint,rim,-11);tri(p,m,q,bud,rim,tint,-11);
        }
    }
    void blossom(V a,float r,V c,bool nearView){
        V high=snow?trim:mix(c,rgb(0xffe5d8),.78f),low=mix(rgb(0xbe477a),c,.32f);
        V top=a+up*(r*.74f),bottom=a-up*(r*.62f);
        float spin=dice.rate()*tau;
        V first=a+polar(spin,r*.92f,-r*.18f),last=a+polar(spin+.26f,r*.87f,r*.34f);
        V p=first,u=last;
        int n=nearView?8:6;
        for(int i=1;i<=n;i++){
            float t=spin+i*tau/n;
            V q=i==n?first:a+polar(t,r*dice.range(.81f,1.10f),r*dice.range(-.33f,-.08f));
            V v=i==n?last:a+polar(t+.26f,r*dice.range(.69f,.95f),r*dice.range(.24f,.44f));
            V hue=mix(c,high,dice.rate()*.64f);
            tri(top,v,u,high,hue,c,-11);tri(bottom,p,q,low,c,hue,-11);
            tri(p,u,v,c,hue,high,-11);tri(p,v,q,c,high,hue,-11);
            p=q;u=v;
        }
        int count=nearView?6:2;
        for(int j=0;j<count;j++){
            float angle=spin+tau*j/count+dice.range(-.43f,.43f);
            float h=dice.range(-.78f,.26f);
            V outward=unit(polar(angle,1,h));
            V center=a+outward*(r*(1.03f-.26f*h*h));
            floret(center,outward,r*dice.range(.21f,.40f),mix(high,c,dice.rate()));
            if(nearView&&j%3==0){
                V ax=cross(outward,up)*r*.49f,tip=center+ax-up*(.34f*r);
                V side=outward*(.12f*r),m=mix(center,tip,.5f);
                quad(center,m+side,tip,m-side,rgb(0x578269),-5);
            }
        }
    }
    void cherry(int side,float z,float scale){
        V p{side*3.71f,deck+.04f,z};
        tube(p,.44f,0,.27f,steel,-1);
        ring(p,.44f,.27f,0,.27f,8,ink,ink,-1);
        bool nearView=std::abs(z)<17;
        V bend=p+V{-.13f*side,.97f,-.14f}*scale,joint=p+V{side*.12f,1.91f,.13f}*scale;
        branch(p,bend,.21f*scale,.14f*scale);
        branch(bend-up*.045f,joint,.148f*scale,.112f*scale);
        for(int i=0;i<5;i++){
            float a=tau*i/5+dice.rate()*.57f;
            V mid=joint+polar(a,.79f,dice.range(.74f,1.52f))*scale;
            mid.x-=side*.36f*scale;
            V c=mix(rgb(0xf3719c),rgb(0xffc8d0),dice.rate());
            V knot=mix(joint,mid,.47f)+polar(a-.63f,.25f,-.21f);
            branch(joint-up*.04f,knot,.103f*scale,.075f*scale);
            branch(knot,mid,.077f*scale,.053f*scale);
            for(int j=0;j<3;j++){
                V tip=mid+polar(a+j*.89f-.92f,dice.range(.42f,.94f),dice.range(.24f,.87f))*scale;
                branch(mid,tip,.047f*scale,.022f*scale);
                for(int t=0;t<5;t++){
                    V pos=tip+polar(t*2.51f,dice.range(.14f,.62f),dice.range(-.30f,.39f))*scale;
                    if(nearView&&t%2==0)strut(tip,pos,.024f,rgb(0x683745),-2);
                    blossom(pos,dice.range(.233f,.46f)*scale,c,nearView);
                }
            }
        }
        V fallen[105];int count=0;
        for(int i=0;i<105;i++){
            V a=p+polar(dice.rate()*tau,dice.range(.39f,2.75f),0);
            a.y=deck+(std::abs(a.x)>3.37f?.071f:.009f);
            V d=polar(i*1.65f,dice.range(.018f,.043f),0);
            V b=cross(d,up)*.60f;
            // Sample all the candidates, including rejected ones, so the
            // next tree still has the same deterministic random sequence.
            bool occupied=false;
            for(int j=0;j<count;j++)if(dot(fallen[j]-a,fallen[j]-a)<.0081f){occupied=true;break;}
            if(occupied)continue;
            fallen[count++]=a;
            quad(a+d,a+b,a-d,a-b,rgb(0xffb8bf),.35f);
        }
    }
    void andon(const Frame& f){
        block(f,0,.047f,0,.47f,.083f,.47f,ink,-1);
        block(f,0,.13f,0,.35f,.63f,.35f,paper,.84f);
        for(int x:{-1,1})for(int z:{-1,1})
            strut(f.at(x*.18f,.13f,z*.18f),f.at(x*.18f,.75f,z*.18f),.032f,ink,-2);
        for(int k=0;k<2;k++)block(f,0,.25f+k*.36f,0,.375f,.029f,.375f,ink,-2);
        block(f,0,.75f,0,.475f,.05f,.475f,ink,-2,true);
        ring(f.origin,.307f,.80f,.064f,.932f,4,tile,steel,-6);
        tube(f.origin,.045f,.92f,.084f,larch,-4);
    }
    // Tapered ceramic jars and arching bamboo leaves add a second
    // level of detail below the window sills, where the eye can get closest.
    void bamboo(V base){
        V celadon=rgb(0x55858c),shadow=rgb(0x293554);
        ring(base,.14f,0,.208f,.29f,9,shadow,celadon,-3);
        ring(base,.208f,.29f,.127f,.386f,9,celadon,shadow,-3);
        tube(base,.149f,.38f,.041f,ivory,-3);
        for(int j=0;j<3;j++){
            V a=base+polar(j*tau/3,.039f,.34f);
            V tip=a+polar(j*tau/3,.181f,dice.range(.60f,1.17f));
            strut(a,tip,.026f,green,-5);
            for(int i=0;i<9;i++){
                V p=mix(a,tip,1-i*.072f);
                V d=polar(i*2.43f+j*tau/3,dice.range(.172f,.38f),.037f);
                V b=cross(d,up)*.14f;
                V q=p+d*.54f+up*.093f;
                quad(p,q+b,p+d,q-b,i%2?rgb(0x70a167):rgb(0x2b776b),-5);
            }
        }
    }
    // A yatai cart with timber wheels, a scalloped festival canopy and
    // lacquer trays of three-colour dango. No detail depends on text textures.
    void yatai(int side,float z,int style){
        Frame f=place(side*3.61f,z,side*tau*.25f+(style%2?.13f:-.09f));
        V dye=style%2?rgb(0xd32432):rgb(0x295a87);
        block(f,0,.438f,0,2.47f,.495f,1.18f,cedar,-2,true);
        block(f,0,.91f,0,2.66f,.097f,1.38f,larch,-2,true);
        for(int i=-7;i<=7;i++){
            float x=.162f*i;
            face(f,x-.06f,x+.06f,.48f,.88f,.602f,i%2?ink:rgb(0x592e30),-2);
        }
        // Place each wheel in the actual road plane, on the near side.
        for(int s:{-1,1}){
            V axle=f.at(.79f*s,.322f,.68f);
            block(f,.79f*s,.305f,.48f,.135f,.208f,.17f,cedar,-2,true);
            block(f,1.08f*s,.043f,-.51f,.119f,.439f,.123f,cedar,-2);
            block(f,1.08f*s,.043f,-.51f,.138f,.082f,.138f,ink,-4);
            auto wheel=[&](float a,float r){return axle+(f.x*std::sin(a)+up*std::cos(a))*r;};
            for(int j=0;j<16;j++){
                float a=j*tau/16,b=(j+1)*tau/16;
                V p=wheel(a,.33f),q=wheel(b,.33f);
                quad(p,q,wheel(b,.262f),wheel(a,.262f),cedar,-2);
                quad(q,p,p-f.z*.092f,q-f.z*.092f,coal,-4);
                if(j%2==0)strut(wheel(a,.058f),wheel(a,.287f),.034f,larch,-2);
            }
            strut(axle-f.z*.16f,axle+f.z*.053f,.128f,gold,-4);
            block(f,.79f*s,.283f,.734f,.11f,.11f,.028f,ink,-4,true);
            for(int k:{-1,1})strut(f.at(s*1.12f,.85f,k*.48f),f.at(s*1.12f,2.33f,k*.48f),.066f,cedar,-2);
        }
        face(f,-1.13f,1.13f,1.15f,2.23f,-.49f,ivory,.24f);
        for(int k=0;k<9;k++){
            float a=(k-4.5f)*.33f,b=a+.33f;
            V hue=k%2?ivory:dye;
            V left=f.at(a,2.31f,.826f),right=f.at(b,2.31f,.826f);
            V A=f.at(a,2.68f,0),B=f.at(b,2.68f,0);
            quad(left,right,B,A,hue,-7);
            quad(A,B,f.at(b,2.31f,-.78f),f.at(a,2.31f,-.78f),hue,-7);
            fade(left-up*.285f,right-up*.285f,right,left,hue,hue*.78f,-7);
            tri(left-up*.285f,right-up*.285f,mix(left,right,.5f)-up*.34f,hue,-7);
        }
        for(float x:{-.89f,.89f}){
            V p=f.at(x,1.73f,.55f);
            lantern(p,.158f,style%2!=0,false);
            strut(p+up*.16f,p+up*.70f,.018f,coal,-4);
        }
        crest(f,0,1.75f,-.478f,.32f,style,dye,.56f);
        V flavor[]={rgb(0xfa8998),ivory,rgb(0xacc267)};
        for(int b=-1;b<=1;b++){
            float x=b*.45f;
            block(f,x,1.008f,.275f,.406f,.064f,.57f,rgb(0x81252e),-2);
            for(int j=-1;j<=1;j++){
                float u=x+j*.12f;
                strut(f.at(u,1.118f,.09f),f.at(u,1.118f,.59f),.011f,larch,-2);
                for(int k=0;k<3;k++){
                    V p=f.at(u,1.121f,k*.102f+.14f);
                    ring(p,.058f,0,0,.06f,5,flavor[k],flavor[k],.38f);
                    ring(p,0,-.05f,.058f,0,5,flavor[k],flavor[k],.27f);
                }
            }
        }
    }
    void streetside(){
        for(int i=-4;i<4;i++)for(int side:{-1,1}){
            float z=pitch*(i+.5f);
            if(busy&&(side>0&&(i==-1||i==1)||side<0&&(i==-2||i==0)))continue;
            andon(place(side*3.986f,z,side*tau*.23f));
            bamboo({side*4.36f,deck+.046f,z+.61f*side});
        }
        if(busy){
            yatai(1,-3.68f,0);yatai(-1,-10.2f,1);
            yatai(1,10.43f,3);yatai(-1,3.41f,2);
        }
    }
    void draw(){
        paving();
        for(int side:{-1,1})for(int i=-4;i<4;i++)shop(side,i);
        temple();wires();
        cherry(-1,-6.92f,1.08f);cherry(1,-11.8f,1.21f);
        cherry(1,5.8f,1.14f);cherry(-1,15.3f,1.18f);
        cherry(1,-23.2f,1.38f);cherry(-1,-25.9f,1.28f);
        cherry(-1,25.24f,1.37f);cherry(1,26.6f,1.15f);
        streetside();
    }
};
}
