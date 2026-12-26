#pragma once

namespace qscene::grove {
using namespace harbor;
using harbor::Frame;
using std::cos;
using std::sin;
using std::sqrt;

// The stream is the coordinate system for the valley. Bank vertices,
// shoreline boulders and vegetation use the same continuous cross-section.
struct Forest : harbor::World {
    using World::World;
    static float sat(float t){return std::clamp(t,0.f,1.f);}
    static float river(float z){
        return 2.9f+3.2f*sin(.215f*z+.91f)+.8f*sin(.5f*z);
    }
    static float width(float z){
        return 2.55f+.84f*(1-cos(.21f*z))+.27f*sin(.83f*z)+sat((-z-14)/8)*2.7f;
    }
    static float margin(float x,float z){return std::abs(x-river(z))-width(z);}
    static float ground(float x,float z){
        float m=margin(x,z),r=sqrt(x*x+z*z),d=std::max(0.f,r-6);
        float hill=d*(.15f+.055f*cos(.39f*z)+.08f*sin(.32f*x+.13f*z));
        float rough=.21f*sin(.89f*x+.53f*z)+.18f*cos(.78f*z-.36f*x)+.056f*sin(2.8f*x+z*2);
        return sea+.04f+.215f*sat(m*1.7f)+std::min(0.f,m)*.85f+
               sat(m*.38f)*(.044f+hill*sat((m+.5f)/(2+d*.095f))+rough*sat((r-1.9f)*.44f));
    }
    static V at(float x,float z){return {x,ground(x,z),z};}
    void valley(){
        // Fine subdivisions at the waterline and near the observer.
        constexpr float edge[]={-.75f,-.08f,.12f,.47f,.85f,1.3f,1.8f,2.35f,2.9f,3.5f,4.1f,
            4.8f,5.6f,6.5f,7.5f,8.7f,10,11.6f,13.5f,16,19,23,28,35,45,59,80};
        struct Sample {V p,c;};
        for(float bank:{-1.f,1.f}){
            auto sample=[&](int j,int i){
                // Keep a bank cross-section on a single station. Per-vertex
                // longitudinal jitter can fold the narrow shoreline quads.
                float z=j*.57f+(j>24?(j-24)*.97f:j<-24?(j+24)*.97f:0)+.057f*sin(j*2.1f+phase);
                float x=river(z)+bank*(width(z)+edge[i]+dice.range(-.067f,.067f));
                float detail=dice.range(-.018f,.018f);
                V p=at(x,z);
                float f=.47f+detail+.23f*sin(x*1.34f+z*.45f)+.17f*cos(x*.6f-z*2)+dice.range(-.12f,.12f);
                V turf=mix(rgb(0x293d29),rgb(0x85954b),sat(f));
                float track=std::abs(x-.65f*sin(1.13f*z)+.45f*std::min(0.f,z));
                float path=sat((1.2f-track)*1.8f)*sat((z+5)*.8f);
                V c=mix(turf,mix(rgb(0x745138),rgb(0xb69263),f),path*.87f);
                c=mix(rgb(0x4c4541),c,sat((p.y-sea)*4.2f));
                if(snow)c=mix(c,trim,sat((p.y-sea)*3.8f)*(.92f-path*.5f));
                return Sample{p,c};
            };
            Sample row[27]{};
            for(int j=-63;j<=63;j++){
                Sample a{},b{};
                for(int i=0;i<27;i++){
                    auto c=row[i],d=sample(j,i);
                    if(i&&j!=-63){
                        if(bank<0){tri(a.p,c.p,d.p,a.c,c.c,d.c,-10);tri(d.p,b.p,a.p,d.c,b.c,a.c,-10);}
                        else{tri(a.p,d.p,c.p,a.c,d.c,c.c,-10);tri(d.p,a.p,b.p,d.c,a.c,b.c,-10);}
                    }
                    a=c;b=d;row[i]=d;
                }
            }
        }
    }
    void peaks(){
        // Connected ridges, not freestanding cones. Fold each rock buttress
        // toward the valley at a different angle, with snow in the couloirs.
        for(int layer=0;layer<2;layer++){
            // Concentrate samples on the pass above the crossing.
            int n=layer?160:360,steps=layer?7:15;
            auto ridge=[&](int i,int j){
                i=(i+n)%n;
                float a=layer?i*tau/n:i<230?-.79f+1.58f*i/230.f:.79f+(tau-1.58f)*(i-230)/130.f;
                float t=j/float(steps),u=a+.017f*sin(9*a+phase)*(1-t)+.008f*cos(13*a+8*t);
                float crest=std::pow(std::abs(cos(5*a+.58f)),8.f);
                float spurs=std::abs(sin(27*a+.82f*sin(17*a)))+.5f*std::abs(sin(59*a+phase))+
                            .28f*std::abs(sin(112*a))+.14f*sin(211*a-phase);
                float y=layer?17+7*sin(4*a-1.5f)+4*cos(13*a)+spurs*2:
                    28+8*sin(7*a+1.4f)+6*cos(13*a+phase)+29*crest+spurs*9;
                float gully=std::abs(sin(39*u+.74f*sin(23*u)))+.45f*std::abs(sin(85*u+1.2f))+
                            .24f*std::abs(sin(159*u+t))+.1f*cos(241*u+phase+4*t);
                float r=layer?86+8*sin(7*a):165+12*cos(5*a)-7*sin(17*a);
                float h=-3+(y+3)*t+1.2f*sin(123*a+11*t)+.71f*cos(181*a-27*t);
                return polar(u,r-(1-t)*(layer?41:68)+(layer?4:11)*(gully-.81f),h);
            };
            auto sample=[&](int i,int j){
                V p=ridge(i,j);
                V normal=unit(cross(ridge(i+1,j)-ridge(i-1,j),ridge(i,j+1)-ridge(i,j-1)));
                float granite=sat(.34f+.12f*sin(1.74f*p.y+.52f*p.x)+.13f*cos(.47f*p.x-.88f*p.y)+.35f*normal.y);
                V rock=mix(rgb(0x354961),rgb(0x9ea6b2),granite);
                float ice=sat(.092f*(p.y-(snow?25:44))+1.4f*(normal.y-.44f)+
                              .34f*cos(.82f*p.x-.37f*p.y)+.21f*sin(.71f*p.z+.51f*p.y));
                if(layer){rock=mix(rgb(0x234548),rgb(0x618382),granite);ice=0;}
                return Vertex{p,normal,mix(rock,rgb(0xeef7ff),ice),-1};
            };
            Vertex row[16]{};
            for(int i=0;i<=n;i++){
                Vertex a{},b{};
                for(int j=0;j<=steps;j++){
                    Vertex c=row[j],d=sample(i,j);
                    if(i&&j){
                        out.push_back(a);out.push_back(b);out.push_back(d);
                        out.push_back(a);out.push_back(d);out.push_back(c);
                    }
                    a=c;b=d;row[j]=d;
                }
            }
        }
    }
    // A tapered bole with independent end radii, also used for buttresses.
    void limb(V a,V b,float r,float end,V bark,int n=6,bool cut=false){
        V axis=unit(b-a),u=unit(cross(axis,std::abs(axis.y)>.93f?V{1,0,0}:up)),v=cross(axis,u);
        V p=u*r,q=u*end;
        for(int i=1;i<=n;i++){
            float t=i*tau/n;
            V d=u*cos(t)+v*sin(t),p2=d*r,q2=d*end;
            V c=bark*dice.range(.8f,1.09f);
            fade(a+p,a+p2,b+q2,b+q,c*.85f,c,-2);
            if(cut)tri(b,b+q,b+q2,rgb(0xba8955),rgb(0x835733),rgb(0x835733),-2);
            p=p2;q=q2;
        }
    }
    void boulder(V p,float r,bool wet=false){
        int n=r>.54f?8:5;
        float h=r*dice.range(.62f,1.3f),w=dice.range(.51f,.95f);
        V top=p+V{r*.17f,h*.79f,-r*.14f};
        V c=mix(rgb(0x3d4141),rgb(0x83807a),dice.rate())*(wet?.76f:1.f);
        V moss=snow?trim:mix(rgb(0x354d2e),rgb(0x7a903e),dice.rate());
        V first{},low{},mid{},high{},u{},v{};
        bool carpet=!wet&&dice.rate()<.77f;
        for(int i=0;i<=n;i++){
            V e=polar(i*tau/n,dice.range(.76f,1.13f)*r,0);e.z*=w;
            V a=i==n?first:p+e*.86f-up*h*.68f;
            V b=i==n?u:p+e+up*h*dice.range(.08f,.33f);
            V d=i==n?v:p+e*dice.range(.5f,.82f)+up*h*dice.range(.5f,.77f);
            if(!i){first=a;u=b;v=d;}
            else{
                fade(low,a,b,mid,c*.52f,c,-1);
                fade(mid,b,d,high,c,carpet?moss:c*1.06f,-1);
                tri(high,d,top,carpet?moss:c*1.07f,carpet?-10.f:-1.f);
            }
            low=a;mid=b;high=d;
        }
    }
    // Individually drooping, forked sprays on the nearby trees. The two
    // lowest LODs retain an uneven silhouette and colour variation in fog.
    void fir(float x,float z,float h,int lod){
        V base=at(x,z)-up*.17f;
        float r=h*dice.range(.016f,.023f);
        V stem=up*h+polar(dice.range(0,tau),h*dice.range(.01f,.064f),0);
        V bark=mix(rgb(0x382720),rgb(0x795039),dice.rate());
        V pine=mix(rgb(0x174136),rgb(0x487347),dice.rate());
        V tip=snow?trim:mix(pine,rgb(0xa7b957),dice.range(.12f,.37f));
        if(lod==3){
            V c=mix(pine,rgb(0x4a717c),.52f);
            V across=unit(cross(base,up)),s=unit(cross(across,up));
            for(int j=0;j<24;j++){
                float f=j*.032f;
                V center=base+stem*(1-f);
                float extent=h*(.042f+.14f*f)*(.97f+.26f*sin(j*1.74f+x));
                // Give every tier depth even when the trunk happens to lean
                // exactly across the viewer's sightline.
                float depth=.16f+.042f*((j*4)%11);
                V branch=center+across*(j%2?extent:-extent)+s*extent*depth-up*h*(.084f+.11f*f);
                V axle=center-up*h*.25f;
                V shades=snow?trim:c*(1.03f+.28f*cos(j*3.7f));
                tri(center,axle,branch,c*.87f,c*.52f,shades,-5);
                tri(center,branch,branch+s*extent*.48f-up*h*.071f,c,shades,c*.72f,-5);
            }
            return;
        }
        if(lod==0){
            limb(base,base+stem*.09f,r*1.6f,r,bark,13);
            for(int i=0;i<8;i++){
                float a=i*tau/8+dice.range(-.19f,.19f);
                V knee=base+polar(a,2.4f*r,r*.78f),foot=base+polar(a+.25f,r*dice.range(3.8f,6.1f),0);
                foot.y=ground(foot.x,foot.z)-.05f;
                knee.y=std::min(knee.y,ground(knee.x,knee.z)+r*.33f);
                limb(base+stem*.061f,knee,r*.63f,r*.49f,bark,5);
                limb(knee,foot,r*.5f,r*.095f,bark,5);
                V shoulder=base+stem*.036f+polar(a,1.15f*r,.42f*r);
                V fork=foot+polar(a-.66f,r*.89f,-r*.07f);
                V b=knee+up*r*.47f;
                V edge=polar(a+1.57f,r*.26f,0);
                tri(shoulder,b-edge,b+edge,bark,rgb(0x526231),rgb(0x677d36),-10);
                tri(b-edge,foot,b+edge,rgb(0x576531),bark,rgb(0x627831),-10);
                tri(knee+edge*.5f,fork,knee-edge,bark*.76f,-2);
            }
            // Long vertical furrows following the lean of the trunk.
            for(int i=0;i<18;i++){
                V d=polar(i*tau/18,1,0),t=cross(d,up);
                V a=base+stem*.089f+d*r*1.01f;
                float f=dice.range(.18f,.52f);
                V groove=bark*dice.range(.52f,.82f);
                tri(a-t*r*.14f,a+t*r*.14f,base+stem*f+d*r*(1.1f-f),groove,-2);
                V lower=base+d*r*1.62f;
                fade(lower-t*r*.17f,lower+t*r*.17f,a+t*r*.14f,a-t*r*.14f,groove*.72f,groove,-2);
            }
        }
        limb(base+(lod==0?stem*.085f:V{}),base+stem*.94f,r,r*.095f,bark,lod==0?13:6);
        if(lod<2){
            for(int i=0;i<(lod?4:10);i++){
                float a=i*2.4f+phase;
                V p=base+stem*dice.range(.14f,.54f),q=p+polar(a,r*dice.range(2.6f,6.4f),r*1.5f);
                limb(p,q,r*.24f,r*.062f,bark,4);
                if(lod==0)limb(q*.25f+p*.75f,q+polar(a+.7f,r*1.3f,r),r*.12f,.017f,bark,4);
            }
        }
        float skirt=dice.range(.19f,.33f)+(lod==0?.15f:0);
        int count=lod==0?72:lod==1?46:34;
        float span=dice.range(.115f,.179f)*h;
        for(int i=0;i<count;i++){
            float level=float(i)/count;
            float a=phase+i*2.4f+dice.range(-.19f,.19f);
            float f=skirt+level*(.98f-skirt);
            V center=base+stem*f;
            V d=polar(a,1,0),s=cross(d,up);
            float reach=span*(1-level*.83f)*dice.range(.66f,1.18f)*(lod==2?1.19f:1.f);
            V keel=center+d*reach*.56f-up*reach*.32f;
            V end=center+d*reach-up*reach*dice.range(.23f,.48f);
            V c=mix(pine,tip,level*.39f)*dice.range(.76f,1.06f);
            V shade=pine*.53f;
            if(lod==0&&i<18)limb(center,keel,r*.18f,.018f,bark,4);
            for(float side:{-1.f,1.f}){
                V wing=keel+s*reach*side*.39f-up*reach*dice.range(.1f,.37f);
                V root=center+up*reach*.085f;
                tri(root,keel,wing,shade,c,c,-5);
                tri(keel,end,wing,c,tip,c,-5);
                V faceNormal=unit(cross(end-keel,wing-keel));
                // Staggered fingers of needles break up the outer silhouette.
                int fingers=lod==2?1:3;
                for(int j=0;j<fingers;j++){
                    float t=lod==2?.53f:.16f+j*.29f;
                    V p=mix(wing,end,t);
                    V drop=d*(.23f+.12f*cos(i*3.2f+j))+s*(side*(.075f+t*.16f));
                    V point=p+(drop-up*(.11f+.17f*std::abs(sin(i+t*19))))*reach;
                    if(std::abs(dot(point-p,faceNormal))<reach*.012f)point=point-up*(reach*.043f);
                    // Each finger grows off a separate interval of the edge,
                    // with no extra triangle laid on top of the parent spray.
                    tri(mix(wing,end,t-.07f),point,mix(wing,end,t+.21f),shade,c,c,-5);
                }
                if(lod<2||!(i%2)){
                    for(int k=0;k<(lod==2?1:lod?2:4);k++){
                        float l=.19f+k*(lod?.29f:.173f);
                        V p=mix(center,keel,l)+s*reach*side*l*.18f;
                        V b=p+(s*side*.36f+d*.28f-up*dice.range(.33f,.64f))*reach;
                        tri(p,p+d*reach*.37f-up*reach*.21f,b,shade,c,tip,-5);
                    }
                }
            }
        }
    }
    void woodland(){
        // Leave the sightline to the bridge and distant high pass open.
        fir(-3.85f,-2.8f,21,0);fir(-5.2f,-5.3f,16,0);
        fir(6.8f,-5.25f,22,0);fir(3.45f,2.25f,18,0);
        fir(1.2f,5.75f,22,0);fir(-4.45f,2.85f,17,0);
        fir(-6.4f,.5f,25,0);fir(-1.8f,7.7f,19,0);
        for(int lod=1;lod<=3;lod++){
            int target=lod==1?25:lod==2?76:248;
            float r0=lod==1?8.f:lod==2?17.f:31.f;
            float r1=lod==1?17.f:lod==2?34.f:71.f;
            for(int i=0;i<target;i++){
                float a=tau*(i+dice.rate())/target;
                V p=polar(a,dice.range(r0,r1),0);
                if(margin(p.x,p.z)<.52f||std::abs(p.z+9.15f-.14f*p.x)<1.7f)continue;
                float valleyView=sat((std::abs(p.x)+p.z*.16f)*.17f);
                float h=dice.range(7.5f,19.f)*(.63f+.37f*valleyView);
                fir(p.x,p.z,h,lod);
            }
        }
    }
    void lamp(V p,float h){
        Frame f(0,0,0);f.origin=p;
        V wood=rgb(0x68402b),metal=rgb(0x443531);
        block(f,0,-.21f,0,.125f,h+.21f,.125f,wood,-2);
        block(f,0,h,0,.25f,.05f,.25f,metal,-4);
        // Embed the luminous core in the cap instead of coinciding with its underside.
        block(f,0,h+.05f,0,.185f,.287f,.185f,rgb(0xffc267),.93f);
        for(float x:{-.098f,.098f})for(float z:{-.098f,.098f})
            block(f,x,h+.05f,z,.018f,.28f,.018f,metal,-4);
        block(f,0,h+.32f,0,.32f,.032f,.32f,metal,-4,true);
        for(int i=0;i<4;i++)tri(p+polar(.7854f+i*tau/4,.224f,h+.35f),
            p+polar(.7854f+(i+1)*tau/4,.224f,h+.35f),p+up*(h+.48f),snow?trim:metal,-4);
    }
    void bridge(){
        // Laminated arch, weathered cross-planks, braces and pegged rails.
        auto span=[](float s,float w,float h){
            return V{.65f+5.65f*s-.14f*w,-.076f-1.12f*s*s+h,-9.15f+.79f*s+w};
        };
        // A continuous rail has a single vertical cross-section at each post.
        // Independent rotated bars overlap on both sides of each bend.
        auto railSection=[&](float l,float r,float w,float h,float size,V color){
            const float v=size*.5f,u=v*.99034f;
            auto side=[&](float t,int k){
                return span(t,w+(k==0||k==3?u:-u),h+(k<2?-v:v));
            };
            for(int k=0;k<4;k++){
                int j=(k+1)%4;
                quad(side(l,k),side(l,j),side(r,j),side(r,k),color,-2);
            }
        };
        V beam=rgb(0x69402a),rail=rgb(0x955433);
        for(int i=0;i<48;i++){
            float l=i/24.f-1,r=l+.0407f;
            V c=mix(rgb(0x915d3a),rgb(0xbc895b),dice.rate());
            quad(span(l,.87f,0),span(r,.87f,0),span(r,-.87f,0),span(l,-.87f,0),snow?trim:c,-2);
            for(float w:{-.87f,.87f})quad(span(l,w,-.096f),span(r,w,-.096f),span(r,w,0),span(l,w,0),c*.76f,-2);
        }
        for(float w:{-.73f,.73f}){
            for(int i=0;i<=10;i++){
                float l=i*.2f-1,r=(i+1)*.2f-1;
                if(i==0||i==10)lamp(span(l,w,0),1.13f);
                else strut(span(l,w,-.24f),span(l,w,.84f),.123f,rail,-2);
                if(i==10)continue;
                railSection(l,r,w,-.18f,.235f,beam);
                railSection(l,r,w,.845f,.116f,snow?trim:rail);
                railSection(l,r,w,.23f,.07f,beam);
                // The two braces cross on opposite sides of the frame.
                strut(span(l,w-.028f,.25f),span(r,w-.028f,.79f),.055f,rail,-2);
                strut(span(r,w+.028f,.25f),span(l,w+.028f,.79f),.055f,rail,-2);
            }
            for(float f:{-.68f,.68f}){
                strut(span(f,w,-1.4f),span(f,w,-.1f),.21f,beam,-2);
                strut(span(f,w,-.94f),span(f*.49f,w,-.18f),.137f,beam,-2);
            }
        }
        lamp(at(-2.65f,-2.45f),.92f);lamp(at(2.52f,1.2f),.83f);
    }
    void fern(V p,float r){
        V c=snow?rgb(0x648781):mix(rgb(0x34713c),rgb(0x98ac44),dice.rate());
        for(int i=0;i<7;i++){
            V d=polar(i*2.4f+phase,r*dice.range(.72f,1.22f),0),s=cross(d,up);
            auto shoot=[&](float t){return p+d*t+up*r*t*(1.7f-t*1.19f);};
            tri(p-s*.04f,p+s*.04f,shoot(.54f),c,-5);
            tri(shoot(.45f)-s*.036f,shoot(.45f)+s*.036f,shoot(1),c,-5);
            for(int j=1;j<=6;j++){
                float t=.07f+j*.123f;
                for(float sign:{-1.f,1.f}){
                    V a=shoot(t),b=shoot(t+.136f);
                    V point=a+s*(1.22f-t)*.245f*sign+d*.21f+up*r*.053f;
                    tri(a,b,point,c*.62f,c,snow?trim:c*1.18f,-5);
                }
            }
        }
    }
    void groundcover(){
        for(int i=0;i<155;i++){
            float z=dice.range(-18,15);
            float x=river(z)+(i%2?1:-1)*(width(z)+dice.range(-.84f,.68f));
            boulder({x,std::max(sea-.045f,ground(x,z)),z},dice.range(.08f,.63f),margin(x,z)<0);
        }
        for(int i=0;i<80;i++){
            V p=polar(dice.rate()*tau,dice.range(3.7f,24),0);
            if(margin(p.x,p.z)<.38f||std::abs(p.z+9.15f-.14f*p.x)<1.46f)continue;
            boulder(at(p.x,p.z),dice.range(.3f,1.83f)*sat(len(p)*.125f));
        }
        // Fallen cedar with a split branch, exposed cut end and moss cushion.
        V a=at(-2.1f,2.36f)+up*.19f,b=at(-4.75f,.3f)+up*.21f;
        limb(b,a,.26f,.235f,rgb(0x643f2c),13,true);
        limb(mix(a,b,.54f),mix(a,b,.54f)+V{-.42f,.46f,.2f},.11f,.05f,rgb(0x54352c),7,true);
        V start=mix(a,b,.07f)+up*.223f,crest=start+up*.048f;
        for(int j=0;j<11;j++){
            V s={.13f,0,-.167f};
            V q=mix(a,b,.07f+(j+1)*.084f)+up*.223f,next=q+up*(j%2?.048f:.057f);
            fade(start-s,q-s,next,crest,rgb(0x31442a),snow?trim:rgb(0x849638),-10);
            fade(q+s,start+s,crest,next,rgb(0x31442a),snow?trim:rgb(0x849638),-10);
            start=q;crest=next;
        }
        for(int i=0;i<625;i++){
            V p=polar(dice.rate()*tau,dice.range(i<220?1.35f:.57f,i<220?6.5f:10.f),0);
            if(margin(p.x,p.z)<.14f)continue;
            p.y=ground(p.x,p.z)-.047f;
            if(i<58){fern(p,dice.range(.22f,.54f));continue;}
            bool bloom=!snow&&i<209;
            float h=dice.range(.14f,.37f);
            V c=mix(rgb(0x394c21),rgb(0x93a644),dice.rate());
            if(snow)c=mix(c,trim,.55f);
            for(int j=0;j<8;j++){
                V d=polar(j*2.4f,h*dice.range(.26f,.81f),0),s=cross(d,up)*.16f;
                V base=p+d*.21f;
                tri(base-s,base+s,p+d+up*h*dice.range(.54f,1.13f),c*.4f,c*.57f,c,-5);
            }
            if(bloom){
                V bud=p+polar(float(i),h*.21f,h*1.23f);
                tri(p-V{.009f,0,0},p+V{.009f,0,0},bud,c,-5);
                V petals=i%3==0?rgb(0xe5ab40):i%3==1?rgb(0xbd9adc):rgb(0xfff3d1);
                for(int j=0;j<5;j++){
                    V d=polar(j*tau/5,.039f,.015f),s=cross(d,up)*.48f;
                    tri(bud,bud+d+s,bud+d-s,rgb(0xfdb941),petals,petals,-5);
                }
            }
        }
    }
    void thicket(V p,float size){
        V color=mix(rgb(0x225638),rgb(0x80933b),dice.rate());
        for(int j=0;j<7;j++){
            V d=polar(j*2.4f,1,0),s=cross(d,up);
            V foot=p+d*size*.19f;
            V top=p+(d*dice.range(.25f,.9f)+up*dice.range(.54f,1.18f))*size;
            tri(foot-s*size*.075f,foot+s*size*.075f,top,color*.58f,-5);
            for(int k=0;k<5;k++){
                V start=mix(foot,top,.31f+k*.153f);
                float width=size*(1-k*.12f);
                V end=start+(d*.31f+s*(k%2?.31f:-.31f)+up*dice.range(.1f,.43f))*width;
                V leaf=unit(cross(end-start,up))*width*.175f;
                V mid=mix(start,end,.47f)+up*width*.044f;
                V c=color*dice.range(.75f,1.12f);
                V tip=snow?trim:c*1.16f;
                tri(start,mid-leaf,end,c*.58f,c,tip,-5);
                tri(start,end,mid+leaf,c*.54f,tip,c*.82f,-5);
            }
        }
    }
    // A few low, sweeping boughs frame the high pass above the crossing.
    void bough(V base,V end){
        V s=unit(cross(end-base,up));
        V bark=rgb(0x4d3529),fir=rgb(0x174838);
        V bend=mix(base,end,.6f)+up*.16f;
        limb(base,bend,.136f,.068f,bark);
        limb(bend,end,.068f,.012f,bark);
        for(int j=0;j<15;j++){
            float f=.18f+.054f*j;
            V root=f<.6f?mix(base,bend,f/.6f):mix(bend,end,(f-.6f)/.4f);
            V tip=root+s*(j%2?1.f:-1.f)*(.83f-.44f*f)+(end-base)*.13f-up*dice.range(.22f,.58f);
            V n=unit(cross(tip-root,up));
            limb(root,tip,.031f,.009f,bark,4);
            for(int k=0;k<8;k++){
                V a=mix(root,tip,k*.116f);
                V tail=a+n*(k%2?.33f:-.33f)+(tip-root)*.24f-up*dice.range(.13f,.41f);
                V rib=unit(cross(tail-a,up));
                for(float sign:{-1.f,1.f}){
                    V c=fir*dice.range(.69f,1.26f),pale=snow?trim:mix(c,rgb(0x91ab54),.36f);
                    V vane=mix(a,tail,.51f)+rib*.147f*sign;
                    tri(a,vane,tail,c*.51f,c,pale,-5);
                    for(int l=0;l<3;l++){
                        V u=mix(a,tail,.29f*l);
                        V edge=u+rib*(sign*.21f)+(tail-a)*.41f-up*(.069f+.013f*l);
                        tri(u,mix(a,tail,.29f*(l+1)),edge,c*.63f,c,pale,-5);
                    }
                }
            }
        }
    }
    void accents(){
        for(float side:{-1.f,1.f}){
            for(int i=-1;i<=1;i++){
                float x=.65f+side*5.75f-.09f*i,z=-9.15f+.79f*side+i*.68f;
                boulder({x,-1.52f,z},.56f);
                boulder({x+side*.51f,-1.5f,z+.07f},.55f);
            }
        }
        bough({-3.82f,2.21f,-2.79f},{-1.46f,2.35f,-4.85f});
        bough({6.87f,3.75f,-5.24f},{3.1f,3.13f,-6.57f});
        bough({3.48f,2.55f,2.29f},{1.37f,2.33f,3.5f});
        bough({-4.48f,2.52f,2.86f},{-1.61f,2.13f,3.69f});
        for(int i=0;i<90;i++){
            V p=polar(i*2.4f,dice.range(3.75f,16.f),0);
            if(i<35){
                p.z=dice.range(-16.f,-4.f);
                p.x=river(p.z)+(i%2?1:-1)*(width(p.z)+dice.range(.57f,3.4f));
            }
            if(margin(p.x,p.z)<.42f||std::abs(p.z+9.15f-.14f*p.x)<1.47f)continue;
            p.y=ground(p.x,p.z)-.17f;
            thicket(p,dice.range(.54f,1.22f));
        }
    }
    void meadow(){
        // Curved terraces of reed grass on both banks. Patches share the
        // colour, lean and flowering season of their immediate neighbours.
        for(int i=0;i<198;i++){
            float z=dice.range(-19.f,11.f);
            float margin0=dice.range(.31f,5.3f);
            float x=river(z)+(i%2?1:-1)*(width(z)+margin0);
            if(x*x+z*z<11||std::abs(z+9.15f-.14f*x)<1.31f)continue;
            V c=mix(rgb(0x406133),rgb(0xb8b747),dice.rate());
            if(snow)c=mix(c,trim,.73f);
            V bud=i%3?rgb(0xf6ce75):rgb(0xeae1da);
            float h=dice.range(.28f,.64f);
            for(int j=0;j<7;j++){
                V p=at(x+dice.range(-.79f,.79f),z+dice.range(-.47f,.47f))-up*.103f;
                if(p.y<sea-.13f)continue;
                for(int k=0;k<6;k++){
                    // Adjacent clumps share colour, not parallel blade planes.
                    V dir=polar(k*2.39f+i+j*.739f,h*dice.range(.31f,.7f),0);
                    V a=p+dir*.28f,s=cross(dir,up)*.24f;
                    V point=p+dir+up*h*dice.range(.62f,1.25f);
                    tri(a-s,a+s,point,c*.47f,c*.59f,c,-5);
                    if(!snow&&k==0&&i%2){
                        V top=point+up*.125f;
                        tri(point-s*.67f,point+s*.67f,top,bud,-5);
                    }
                }
            }
        }
    }
    void draw(){
        valley();peaks();woodland();bridge();groundcover();accents();meadow();
    }
};
} // namespace qscene::grove
