#pragma once
namespace qscene::skies {
using namespace harbor;
using harbor::Frame;
using std::sin;
using std::cos;
struct Aerial : harbor::World {
    using World::World;
    V cream=rgb(0xfff2d3),oak=rgb(0x875035),wine=rgb(0xca4933),blue=rgb(0x347596),gold=rgb(0xffbb47);
    float ground(float x,float z)const{
        float d=std::min(1.f,(x*x+z*z)*.013f);
        return -1.48f+d*(.31f*sin(.41f*x+.19f*z)+.36f*cos(z*.36f)+.28f);
    }
    V here(float x,float z)const{return {x,ground(x,z),z};}
    void round(V p,float r,float r1,float h,V c,float mat,int count=16,bool lid=false){
        for(int i=0;i<count;i++){
            float a=i*tau/count,b=((i+1)%count)*tau/count;
            V l=p+polar(a,r,0),q=p+polar(b,r,0),t=p+polar(a,r1,h),u=p+polar(b,r1,h);
            V color=c*(.9f+.093f*sin(3*a));
            fade(l,q,u,t,color*.86f,color,mat);
            if(lid)tri(t,u,p+up*h,c,mat);
        }
    }
    void island(V p,float r,bool home=false){
        int n=home?84:36,steps=home?21:3;
        auto rim=[&](int i,int j){
            float a=(i%n)*tau/n;
            V v=p+polar(a,r*(1+.057f*sin(5*a)+.043f*cos(11*a)),0);
            if(j>=0){
                V m=mix(p,v,float(j)/steps);
                if(home)m.y=ground(m.x,m.z);
                return m;
            }
            float u=-j*.25f;
            return mix(p,v,1-u*u*.95f)+up*r*(-u*(.87f+.13f*cos(6*a)+.054f*sin(14*a)));
        };
        for(int i=0;i<n;i++){
            for(int j=0;j<steps;j++){
                V a=rim(i,j),b=rim(i,j+1),c=rim(i+1,j+1),d=rim(i+1,j);
                auto turf=[&](V m){
                    float f=.47f+.23f*sin(.8f*m.x+.39f*m.z)+.22f*cos(.73f*m.z);
                    return mix(rgb(0x53a65b),rgb(0xb5db5d),f);
                };
                tri(a,b,c,turf(a),turf(b),turf(c),-10);
                if(j)tri(a,c,d,turf(a),turf(c),turf(d),-10);
            }
            for(int j=0;j<4;j++){
                int k=j?-j:steps;
                V stone=mix(rgb(0x52516a),rgb(0xa28476),dice.rate());
                V c=j?stone:rgb(0x669a43);
                fade(rim(i,-j-1),rim(i+1,-j-1),rim(i+1,k),rim(i,k),stone*.76f,c,j?-1.f:-10.f);
            }
            tri(rim(i,-4),rim(i+1,-4),p-up*r*1.11f,rgb(0x4b4a66),-1);
            V anchor=rim(i,steps);
            for(int k=0;k<3;k++){
                V s=mix(anchor,rim(i+1,steps),(k+.2f)/3);
                V dx=polar(i*tau/n+1.57f,r*.018f,0);
                tri(s-dx,s+dx,s-up*r*dice.range(.067f,.31f)+polar(i*tau/n,.023f*r,0),rgb(0x407653),-5);
            }
        }
    }
    void mill(){
        V center={-4.8f,-1.62f,-16};
        round(center,2.39f,1.58f,7.42f,cream,-3,34);
        round(center,2.53f,2.36f,.96f,rgb(0xa47c64),-1,34);
        for(int i=0;i<5;i++){
            float t=i*.20f;
            round(center+up*(7.29f+t*2.85f),2.23f*(1-t)+.095f,2.23f*(.79f-t)+.12f,.59f,wine,-6,32);
        }
        round(center+up*10.06f,.138f,.028f,.94f,gold,-4);
        for(float y:{1.16f,3.1f,5.03f,7.22f}){
            float r=2.51f-.109f*y;
            round(center+up*y,r,r,.16f,oak,-2,32,true);
        }
        // Clear the full swept volume of the sails, including the rail.
        round(center+up*3.33f,2.58f,2.61f,.17f,oak,-2,36,true);
        for(int i=0;i<32;i++){
            float a=i*tau/32;
            V start=center+polar(a,2.51f,3.46f);
            strut(start,start+up*.84f,.085f,oak,-2);
            auto rail=[&](int k,int j){return center+polar((k%32)*tau/32,j==0||j==3?2.574f:2.446f,j<2?4.263f:4.38f);};
            for(int j=0;j<4;j++)quad(rail(i,j),rail(i+1,j),rail(i+1,(j+1)%4),rail(i,(j+1)%4),rgb(0xbb814d),-2);
            strut(center+polar(a,2.16f,2.15f),start-up*.07f,.137f,oak,-2);
        }
        for(int i=0;i<8;i++){
            Frame f(i*tau/8,0,0);f.origin=center;
            bool door=i==0;
            float h=door?.23f:1.49f;
            block(f,0,h,2.286f,door?1.45f:.87f,2.69f-h,.314f,oak,-2);
            face(f,-.328f,.328f,1.58f,2.58f,2.45f,door?blue:warm,door?-2.f:.4f);
            for(int j=0;j<4;j++)block(f,(j-1.5f)*.155f,1.54f,2.475f,.029f,1.12f,.046f,oak,-2);
            block(f,0,2.072f,2.508f,.79f,.045f,.082f,cream,-3);
        }
        V axle={-4.8f,4.7f,-13.2f};
        strut(axle+V{0,0,-1.42f},axle,.399f,oak,-2);
        for(int i=0;i<4;i++){
            float a=i*tau/4+.56f;
            V d={cos(a),sin(a),0},s={-d.y,d.x,0};
            auto point=[&](float r,float w,float z){return axle+d*r+s*w+V{0,0,z};};
            strut(point(.17f,0,0),point(4.95f,0,0),.146f,oak,-13);
            strut(point(1.22f,.66f,.051f),point(4.87f,1.11f,.051f),.069f,oak,-13);
            for(int k=0;k<9;k++){
                float r=1.28f+.398f*k,h=.67f+.049f*k;
                quad(point(r,.039f,.083f),point(r+.387f,.039f,.083f),
                     point(r+.387f,h+.049f,.083f),point(r,h,.083f),k==1||k==8?wine:cream,-13);
                strut(point(r,0,.123f),point(r,h+.054f,.123f),.038f,oak,-13);
            }
            tri(axle+V{0,0,.283f},point(.36f,-.36f,.176f),point(.36f,.36f,.176f),gold,-13);
        }
    }
    void house(V p,float a,float size,int variant,bool detailed=false){
        Frame f(a,0,0);f.origin=p;
        V c=variant%3==0?blue:variant%3==1?wine:rgb(0xe6853b);
        auto at=[&](float x,float y,float z){return f.at(x*size,y*size,z*size);};
        block(f,0,-.42f*size,0,3*size,2.67f*size,2.62f*size,cream,-3);
        for(float s:{-1.f,1.f}){
            float z=s*1.302f;
            tri(at(-1.5f,2.25f,z),at(1.5f,2.25f,z),at(0,3.76f,z),cream,-3);
            quad(at(0,3.92f,1.67f),at(0,3.92f,-1.67f),at(1.87f*s,2.04f,-1.67f),at(1.87f*s,2.04f,1.67f),c,-6);
            strut(at(0,3.92f,1.67f),at(s*1.87f,2.04f,1.67f),size*(s>0?.132f:.114f),ivory(),-2);
            block(f,.92f*s*size,.83f*size,1.36f*size,.66f*size,.91f*size,.14f*size,oak,-2);
            face(f,(.92f*s-.26f)*size,(.92f*s+.26f)*size,.92f*size,1.66f*size,1.437f*size,warm,.63f);
            strut(at(.92f*s,.89f,1.46f),at(.92f*s,1.68f,1.46f),size*.053f,oak,-2);
        }
        block(f,0,-.15f*size,1.34f*size,.73f*size,1.92f*size,.142f*size,c,-2);
        block(f,-.82f*size,2.6f*size,-.74f*size,.39f*size,1.38f*size,.39f*size,oak,-1);
        if(!detailed)return;
        auto trimPiece=[&](float x,float y,float z,float w,float h,float d,V color){
            block(f,x*size,y*size,z*size,w*size,h*size,d*size,color,-2);
        };
        trimPiece(0,2.107f,1.339f,3.16f,.169f,.128f,oak);
        trimPiece(0,1.776f,1.366f,.956f,.117f,.16f,oak);
        trimPiece(0,.034f,1.536f,.96f,.093f,.39f,ivory());
        trimPiece(-.22f,.92f,1.428f,.074f,.097f,.098f,gold);
        trimPiece(-.82f,3.918f,-.74f,.533f,.173f,.537f,cream);
        for(float side:{-1.f,1.f}){
            trimPiece(side*1.452f,-.18f,1.334f,.123f,2.304f,.153f,oak);
            trimPiece(side*.407f,-.1f,1.381f,.085f,1.905f,.154f,oak);
            trimPiece(side*.92f,1.244f,1.453f,.626f,.06f,.058f,oak);
            trimPiece(side*.92f,.643f,1.522f,.743f,.19f,.296f,oak);
            trimPiece(side*1.53f,2.002f,0,.188f,.19f,3.02f,oak);
            trimPiece(side*1.519f,.896f,0,.106f,1.02f,1.26f,oak);
            trimPiece(side*1.571f,.969f,0,.06f,.85f,1.11f,warm);
            trimPiece(side*1.601f,.924f,0,.046f,.924f,.091f,oak);
            for(int k=0;k<6;k++){
                V bud=at(side*.92f+.105f*k-.282f,.829f,1.513f);
                round(bud,.042f*size,.05f*size,(.097f+.033f*(k%3))*size,k%2?wine:gold,-5,7,true);
            }
            strut(at(.52f*side,2.25f,1.341f),at(0,2.77f,1.341f),size*(side>0?.085f:.092f),oak,-2);
        }
        trimPiece(0,2.754f,1.336f,.517f,.456f,.073f,oak);
        trimPiece(0,2.815f,1.387f,.391f,.314f,.048f,warm);
    }
    V ivory()const{return rgb(0xffe6ba);}
    void castle(V p){
        for(int j=0;j<9;j++){
            V foot=p+(j?polar(j*tau/8,6.38f,0):V{});
            float r=j?1.75f:3.96f,h=j?7.5f+2.21f*(j%3):17.f;
            round(foot,r,r*.91f,h,cream,-3,18);
            round(foot+up*(h-.4f),r*1.13f,r*1.23f,.76f,oak,-2);
            round(foot+up*(h*.41f),r*1.029f,r*1.031f,.31f,rgb(0xedbf73),-3);
            round(foot+up*.17f,r*1.13f,r*1.038f,1.15f,rgb(0xd5af8e),-1);
            round(foot+up*(h+.21f),r*1.46f,.066f,2.79f*r,j%2?blue:rgb(0x546bb9),-6,20);
            V peak=foot+up*(h+2.79f*r+.18f);
            strut(peak,peak+up*1.97f,.09f,gold,-4);
            tri(peak+up*1.97f,peak+up*.94f,peak+V{2.36f,1.46f,0},wine,-7);
            for(int i=0;i<10;i++){
                Frame f(i*tau/10,0,0);f.origin=foot;
                block(f,0,h-3.3f,r*.94f,.397f,1.58f,.12f,blue,-9);
                block(f,0,h-3.55f,r*.97f,.54f,.135f,.233f,gold,-3);
            }
        }
    }
    void airship(V p,float s){
        auto point=[&](int j,int i){
            float a=(j/18.f-.5f)*3.106f,b=i*tau/32;
            return p+V{sin(a)*8,cos(a)*cos(b)*3,cos(a)*sin(b)*3}*s;
        };
        for(int j=0;j<18;j++)for(int i=0;i<32;i++){
            V c=j==4||j==13?gold:i/2%2?wine:cream;
            quad(point(j,i),point(j,i+1),point(j+1,i+1),point(j+1,i),c,-7);
        }
        Frame f(0,0,0);f.origin=p;
        block(f,0,-5.3f*s,0,6.57f*s,1.35f*s,2.28f*s,oak,-2,true);
        for(float k:{-1.f,1.f}){
            for(int j=0;j<7;j++){
                float x=(j-3)*s*.92f;
                block(f,x,-4.876f*s,k*1.17f*s,.56f*s,.59f*s,.12f*s,warm,.65f);
                strut(f.at(x,-4.02f*s,1.04f*k*s),f.at(1.6f*x,-1.62f*s,1.76f*k*s),.07f*s,oak,-2);
            }
            tri(p+V{-5,0,0}*s,p+V{-8,3*k,0}*s,p+V{-9,0,0}*s,blue,-7);
        }
    }
    void blossom(V p,float h,int tone){
        V flower=tone%4==0?rgb(0xff7156):tone%4==1?rgb(0xfff6d3):tone%4==2?rgb(0xffc938):rgb(0xad92ed);
        float turn=phase+1.41f*p.x+4.63f*p.z+3.12f*h;
        V bud=p+up*h+polar(tone*2.57f+turn,h*.16f,0);
        V side=polar(tone*.83f+turn,.012f,0);
        tri(p-side,p+side,bud,rgb(0x3a8e43),-5);
        for(int j=0;j<3;j++){
            V tip=p+polar(j*2.4f+turn,h*.59f,h*.68f);
            V rib=cross(tip-p,up)*.18f;
            tri(p,mix(p,tip,.62f)+rib,tip,rgb(0x6eb23f),-5);
        }
        for(int j=0;j<5;j++){
            V d=polar(j*tau/5+tone*.17f+turn,.074f,.031f),w=cross(d,up)*.59f;
            tri(bud,bud+d+w,bud+d-w,gold,flower,flower,-5);
        }
    }
    void tree(V p,float r,bool blossomTree){
        V crown=p+up*r*2.23f;
        round(p-up*.29f,.194f*r,.082f*r,2.54f*r,oak,-2,9);
        for(int i=0;i<10;i++){
            float a=i*2.399f;
            V c=crown+polar(a,r*dice.range(.47f,.95f),r*(i*.135f-.41f));
            strut(p+up*r*1.26f,c,.11f*r,oak,-2);
            V color=blossomTree?mix(rgb(0xdb6282),rgb(0xffd5dd),dice.rate()):mix(rgb(0x31784b),rgb(0x9ac743),dice.rate());
            auto tuft=[&](int j,int k){
                float u=(j/6.f-.5f)*3.107f,b=k*tau/11;
                return c+polar(b,r*.83f*cos(u)*(1+.12f*sin(4*b+i)),r*.69f*sin(u));
            };
            for(int j=0;j<6;j++)for(int k=0;k<11;k++)
                fade(tuft(j,k),tuft(j,k+1),tuft(j+1,k+1),tuft(j+1,k),color*(.53f+j*.073f),color*(.60f+j*.072f),-5);
        }
    }
    void orchard(){
        auto road=[](float z){return .34f*z+.65f*sin(z*.47f);};
        for(int i=0;i<40;i++){
            float z=8.8f-.564f*i,x=road(z);
            for(float t:{-.403f,.403f}){
                V p=here(x+t,z)-up*.095f;
                V c=mix(rgb(0xd4bb92),rgb(0xffedc4),dice.rate());
                round(p,.374f,.33f,.162f,c,-1,7,true);
            }
        }
        for(int i=0;i<2360;i++){
            V p=polar(dice.rate()*tau,dice.range(1.38f,17.4f),0);
            if(std::abs(p.x-road(p.z))<.97f)continue;
            p.y=ground(p.x,p.z)-.077f;
            blossom(p,dice.range(.24f,.59f),int(p.x+2*p.z)+dice.pick(3)+100);
        }
        tree(here(-6.4f,-3.8f),2.18f,true);tree(here(7.9f,-4.55f),1.82f,false);
        tree(here(5.7f,4.8f),2.23f,true);tree(here(-9.45f,4.7f),1.93f,false);
        tree(here(-13.5f,-8.1f),2.74f,false);tree(here(12.9f,1.5f),2.18f,true);
        tree(here(9.3f,11.44f),2.95f,false);tree(here(1.51f,14.68f),2.17f,false);
        house(here(4.4f,10),3.43f,1.31f,1,true);
        house(here(-4.2f,10.7f),2.85f,1.59f,2,true);
        house(here(-14,-1.4f),-1.53f,1.37f,3,true);
        house(here(13.91f,-8.3f),1.31f,1.11f,4,true);
        house(here(-9.08f,-12.66f),-.12f,.92f,0,true);
        for(float s:{-1.f,1.f}){
            V last{};
            for(int j=0;j<9;j++){
                V p=here(road(-4-j*1.04f)+s*1.48f,-4-j*1.04f);
                round(p-up*.12f,.067f,.054f,1.04f,oak,-2,7,true);
                if(j)for(float y:{.29f,.71f})strut(last+up*y,p+up*y,.065f,ivory(),-2);
                last=p;
            }
        }
    }
    void build(){
        island({0,0,0},20,true);mill();orchard();
        V citadel={37.4f,13.18f,-74.36f};
        island(citadel,11.82f);castle(citadel);
        for(int j=0;j<19;j++){
            float a=(j+.86f)*tau/19;
            if(j<2)continue;
            V p=polar(a,dice.range(41,94),dice.range(-4,19.8f));
            float r=dice.range(7,15);
            island(p,r);
            for(int i=0;i<5;i++){
                V q=p+polar(i*tau/5,r*.55f,0);
                house(q,a,dice.range(.77f,1.15f),i+j);
            }
            round(p,1.57f,1.38f,7,cream,-3);
            round(p+up*6.81f,1.78f,.055f,3.61f,j%2?wine:blue,-6);
        }
        for(int j=0;j<36;j++)island(polar(j*2.4f,dice.range(30,110),dice.range(-34,-7)),dice.range(1.16f,4.2f));
        airship({6.18f,9.51f,-32.91f},.64f);
        airship({-28.8f,8.16f,15.41f},.69f);
        airship({48.56f,18.3f,5.9f},1.21f);
    }
};
inline void draw(Mesh& out,const Options& options){Aerial(out,options).build();}
}
