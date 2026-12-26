#pragma once

namespace qscene::penthouse {
using harbor::Frame;
using harbor::up;
using harbor::polar;
using harbor::tau;
using harbor::rgb;
using harbor::mix;

struct Suite : harbor::World {
    using World::World;
    static constexpr float floorY=-1.48f,river=-13.1f;
    const V ink=rgb(0x1b1e2a),walnut=rgb(0x753f2a),oak=rgb(0xab7651),gold=rgb(0xc88a45);
    const V ivory=rgb(0xf4e4cc),brass=rgb(0xffd998),copper=rgb(0xa65723),plaster=rgb(0xdacec4);
    const V jade=rgb(0x167574),shell=rgb(0xbdc6d0),apricot=rgb(0xe46d3a),pink=rgb(0xff618f);
    const V ice=rgb(0x73daff),amber=rgb(0xffad54),dawn=rgb(0xffecc0),aqua=rgb(0x28f3eb);
    const Frame base{0,0,0};

    // Each spun profile uses shared boundary positions. The same profile
    // builder makes squared-off upholstery, lamps and the tower crowns.
    template<class Curve>
    void skin(Curve pt,int n,int m,V color,float mat){
        for(int i=0;i<n;i++)for(int j=0;j<m;j++){
            int k=(i+1)%n;
            quad(pt(i,j),pt(i,j+1),pt(k,j+1),pt(k,j),color,mat);
        }
    }
    void taper(V p,float h,float r,float s,V c,float m,int n=20,bool cap=false){
        for(int i=0;i<n;i++){
            float a=tau*i/n,b=tau*((i+1)%n)/n;
            V l=p+polar(a,s,h),u=p+polar(b,s,h);
            quad(p+polar(a,r,0),l,u,p+polar(b,r,0),c,m);
            if(cap)tri(p+up*h,u,l,c,m);
        }
    }
    void oval(V p,V x,V z,float r,float h,V c,float m,int n=12){
        const int steps=n/2;
        auto pt=[&](int i,int j){
            float a=tau*i/n,t=tau*(float(j)/n-.25f);
            return p+(x*std::sin(a)+z*std::cos(a))*(r*std::cos(t))+up*(h*std::sin(t));
        };
        for(int j=0;j<steps;j++)for(int i=0;i<n;i++){
            int k=(i+1)%n;
            if(j)tri(pt(i,j),pt(k,j),pt(i,j+1),c,m);
            if(j+1<steps)tri(pt(i,j+1),pt(k,j),pt(k,j+1),c,m);
        }
    }

    void district(){
        // A deep tidal basin separates the close streets from the skyline.
        // Radial quays, streetlights and broken window reflections.
        V dark=rgb(0x081b34),blue=rgb(0x163b63);
        constexpr int count=112;
        for(int j=0;j<count;j++){
            float a=tau*j/count,b=tau*((j+1)%count)/count;
            auto strip=[&](float r,float h,float s,float k,V c,V d,float m){
                fade(polar(a,r,h),polar(b,r,h),polar(b,s,k),polar(a,s,k),c,d,m);
            };
            tri({0,river,0},polar(b,36,river),polar(a,36,river),ink,-1);
            strip(36,river,81,river,dark,blue,.55f);
            strip(81,river,81,-11.8f,ink,shell,-1);
            strip(81,-11.8f,82,-11.72f,amber,dawn,.92f);
            strip(82,-11.72f,208,-11.81f,ink,ink,-1);
            Frame f(a,81,-11.68f);
            for(float x:{-.84f,.84f}){
                block(f,x,0,0,.078f,1.36f,.08f,steel,-4);
                block(f,x,1.36f,0,.25f,.225f,.25f,dawn,1);
            }
            V shine=j%3==0?amber:(j%3==1?ice:pink);
            for(int i=0;i<9;i++){
                float r=79.2f-i*3.1f;
                Frame g(a,r,river+.038f+.012f*(j%2));
                float w=dice.range(.34f,1.843f),x=dice.range(-.72f,.72f);
                V c=mix(dark,shine,dice.range(.41f,.88f)*(1-i*.103f));
                quad(g.at(x-w,0,0),g.at(x+w,0,0),g.at(x+w*.76f,0,.43f),g.at(x-w*.88f,0,.62f),c,.74f);
            }
        }
        // Separate parcels at each distance leave a view between the skyline
        // tiers. Towers have setbacks, varied curtains of light and roof plant.
        for(int row=0;row<3;row++){
            int n=row==0?50:row==1?72:86;
            for(int i=0;i<n;i++){
                float a=tau*(i+.5f*row)/n;
                if(std::cos(a)<-.49f)continue;
                if(row==0&&(i==n-2||i==2||i==3||i==9))continue;
                float radius=(row==0?94.f:row==1?128.f:173.f)+dice.range(-4.f,8.f);
                float h=dice.range(7,25+6.f*row),w=dice.range(4.3f,9.5f);
                float bottom=-11.72f;
                Frame f(a,radius,bottom,dice.range(-.16f,.16f));
                V stone=mix(rgb(0x202640),rgb(0x4b6a8e),dice.rate());
                V neon=i%6==0?pink:i%6==1?aqua:i%6==2?amber:ice;
                block(f,0,0,-3,w,h,6,stone,-3);
                const float pane=.18f+row*.142f;
                int rows=int(h/(row==0?1.06f:1.56f)),cols=5+dice.pick(4);
                for(int j=0;j<rows;j++){
                    float y=h*(j+.21f)/rows,dy=.42f*h/rows;
                    if(j%8==4){
                        face(f,-w*.47f,w*.47f,y,y+.138f,pane,neon,.66f);
                        continue;
                    }
                    for(int k=0;k<cols;k++){
                        float x=w*((k+.11f)/cols-.5f);
                        float l=dice.rate();
                        if(l<.27f)continue;
                        V color=l<.51f?dawn:l<.72f?shell:l<.9f?neon:amber;
                        face(f,x,x+.715f*w/cols,y,y+dy,pane,color,dice.range(.36f,.99f));
                    }
                }
                if(i%3==0)for(float s:{-.48f,.48f})
                    face(f,w*s-.055f,w*s+.055f,h*.13f,h,pane+.13f,neon,.91f);
                if(i%4!=0){
                    block(f,0,h,-3,w*.68f,1.54f,4.2f,stone*.63f,-1);
                    block(f,0,h+1.54f,-3,w*.71f,.113f,4.38f,neon,.84f);
                }
                if(i%5==0){
                    block(f,.28f,h,-3,.115f,4.83f,.116f,steel,-4);
                    block(f,.28f,h+4.83f,-3,.247f,.26f,.248f,pink,1);
                }
            }
        }
        // Compact lantern tower, with three oblate glass viewing decks.
        V p=polar(-.199f,94,0);
        taper(p-up*12,31,3.68f,1.25f,rgb(0x334267),-9,24);
        for(int j=0;j<12;j++){
            float a=j*tau/12;
            strut(p+polar(a,3.71f,-12),p+polar(a,1.29f,19),.19f,j%2?ice:aqua,.91f);
        }
        for(int j=0;j<3;j++){
            float y=9.2f+4.19f*j,r=4.52f-.68f*j;
            taper(p+up*y,1.18f,1.7f,r,steel,-4,32);
            taper(p+up*(y+1.18f),1.15f,r,r-.12f,j==2?pink:ice,.95f,32);
            taper(p+up*(y+2.33f),1.04f,r-.12f,1.81f,ink,-4,32);
            taper(p+up*(y+3.37f),.18f,1.81f,1.79f,j==1?pink:dawn,1,32);
        }
        taper(p+up*19.52f,7.93f,.69f,.244f,brass,.9f);
        taper(p+up*27.45f,4.14f,.23f,.096f,pink,1);
        // Stepped art deco spire, and a pair of skybridged towers.
        Frame skyline(.286f,98,-12);
        for(int i=0;i<6;i++){
            float y=i==0?0.f:22.f+i*2.1f,h=i==0?24.1f:2.1f,w=12.76f-i*1.9f;
            block(skyline,0,y,-4,w,h,w*.7f,steel,-4);
            for(int j=-4;j<=4;j++){
                float x=j*w*.111f,z=w*.35f-3.754f;
                face(skyline,x-.078f,x+.078f,y,y+h,z,j%3?amber:pink,.91f);
            }
            if(!i)for(int k=0;k<20;k++)for(int l=-4;l<4;l++){
                float x=(l+.5f)*w*.111f;
                face(skyline,x-.392f,x+.392f,k+1.f,k+1.365f,w*.35f-3.848f,
                     (l+k)%5?amber:ice,(k+l*3)%5?.51f:.15f);
            }
            block(skyline,0,y+h-.21f,-4,w+.35f,.208f,w*.7f+.24f,brass,.97f);
        }
        strut(skyline.at(0,34.6f,-4),skyline.at(0,42.9f,-4),.235f,pink,1);
        Frame twin(1.124f,92,-12);
        for(float x:{-3.23f,3.23f}){
            block(twin,x,0,0,3.43f,29,4.01f,steel,-9);
            for(int i=1;i<49;i++)face(twin,x-1.51f,x+1.51f,.58f*i,.58f*i+.18f,2.06f,ice,.77f);
        }
        for(float y:{17.f,26.f}){
            block(twin,0,y,0,3.14f,.94f,3.41f,steel,-9);
            face(twin,-1.57f,1.57f,y+.23f,y+.57f,1.79f,aqua,.92f);
        }
        bridge();
    }
    void bridge(){
        // Suspension bridge across the inlet. Two illuminated carriageways
        // and individual light trails establish scale at night.
        Frame f(0,66,-8.44f);
        block(f,0,0,0,151,.38f,3.87f,steel,-1,true);
        for(float x:{-30.f,30.f}){
            for(float d:{-1.86f,1.86f}){
                block(f,x,-5,d,.74f,15.2f,.7f,plaster,-1);
                block(f,x,10.2f,d,.79f,.25f,.73f,pink,1);
                face(f,x-.13f,x+.13f,.67f,9.93f,d+.373f,brass,.98f);
            }
            for(float h:{4.2f,8.67f})block(f,x,h,0,.69f,.56f,3.31f,plaster,-1,true);
        }
        for(float d:{-1.84f,1.84f}){
            face(f,-75.f,75.f,.09f,.24f,d+.141f,d<0?pink:ice,.88f);
            for(int i=0;i<94;i++){
                auto at=[&](int k){
                    float x=-70.5f+k*1.5f,u=std::abs(std::abs(x)-30.f);
                    float y=1.03f+8.63f*std::pow(std::max(0.f,1.f-u/40.5f),2.4f);
                    return f.at(x,y,d);
                };
                V p=at(i),q=at(i+1);
                quad(p,q,q+up*.128f,p+up*.128f,brass,.87f);
                strut(f.at(-70.5f+i*1.5f,.41f,d),p,.044f,steel,-4);
                float x=-70.f+1.5f*i;
                face(f,x,x+dice.range(.13f,.91f),.413f,.486f,d*.6f,d<0?pink:dawn,.98f);
            }
        }
    }

    void room(){
        const float roof=3.34f;
        Frame f(0,6.62f,0);
        // Unobstructed glazing with narrow bronze mullions, recessed drapes
        // at the returns and a low ledge. The whole vista uses real geometry.
        for(int j=0;j<3;j++){
            float a=j==0?0.f:j==1?tau*.25f:-tau*.25f;
            Frame w(a,j==0?6.62f:8.44f,0);
            float span=j==0?8.48f:6.70f;
            for(int i=-3;i<=3;i++){
                if(j==0&&i==0)continue;
                float x=span*i/3;
                block(w,x,floorY,0,.085f,4.736f+.003f*j,.155f,ink,-4);
                face(w,x-.012f,x+.012f,floorY,3.305f,.082f,gold,-4);
                if(i==3)continue;
                face(w,x+.058f,x+.083f,floorY,3.32f,.045f,steel,-9);
            }
            block(w,0,floorY,.031f,span*2,.153f-.007f*j,.239f,ink,-4);
            face(w,-span,span,floorY+.086f,floorY+.104f,.159f,amber,.82f);
            block(w,0,3.092f-.002f*j,.01f,2*span,.24f,.213f,ink,-4,true);
        }
        // Tiled marble under a large woven lounge carpet.
        for(int i=-7;i<7;i++)for(int j=-6;j<7;j++){
            auto p=[&](int x,int z){return V{1.235f*x,floorY,1.14f*z};};
            V c=mix(rgb(0x655252),rgb(0xab9d90),dice.range(.37f,.69f));
            quad(p(i,j),p(i,j+1),p(i+1,j+1),p(i+1,j),c,-1);
        }
        quad({-8.48f,roof,-6.66f},{8.48f,roof,-6.66f},{8.48f,roof,7.52f},{-8.48f,roof,7.52f},plaster,-3);
        for(float x:{-1.f,1.f}){
            block(base,x*7.61f,2.96f,.19f,1.689f,.371f,13.89f,walnut,-2,true);
            block(base,x*6.785f,3.052f,.2f,.053f,.075f,13.78f,dawn,.88f,true);
            for(int k=0;k<8;k++){
                V spot{x*7.44f,2.955f,-5.22f+k*1.57f};
                taper(spot,-.032f,.091f,.077f,dawn,.93f,12,true);
            }
            // Fluted piers at the ends of the panoramic wall.
            Frame q(0,6.31f,0);
            block(q,x*7.69f,floorY,0,1.37f,4.68f,.665f,walnut,-2);
            for(int k=-7;k<=7;k++){
                float u=x*7.69f+k*.083f;
                block(q,u,floorY+.045f,.345f,.055f,4.426f,.058f,k==-7||k==7?amber:oak,k==-7||k==7?.91f:-2.f);
            }
            block(base,x*7.37f,floorY,5.66f,2.087f,4.63f,2.62f,walnut,-2);
        }
        for(float z:{-6.04f,5.86f}){
            block(base,0,3.004f,z,13.544f,.323f,1.285f,oak,-2,true);
            block(base,0,3.062f,z>0?z-.644f:z+.644f,13.44f,.05f,.069f,brass,.89f,true);
        }
        quad({-6.38f,3.177f,-5.13f},{6.38f,3.177f,-5.13f},{6.38f,3.177f,5.04f},{-6.38f,3.177f,5.04f},plaster,-3);
        block(f,0,floorY,13.584f,16.89f,4.91f,.24f,ink,-1);
        // Loft-scale abstract rug. Each arc shares its edges with adjacent
        // rings; antialiasing is never asked to resolve coplanar overlays.
        for(int k=0;k<64;k++){
            auto pt=[&](int i,float r){
                float a=tau*(i%64)/64;
                return V{5.29f*r*std::sin(a),floorY+.018f,-1.64f-3.72f*r*std::cos(a)};
            };
            V palette[]={rgb(0xa99682),rgb(0xbdac9b),ink,jade,oak,plaster,steel,ivory};
            tri(pt(k,0),pt(k,.16f),pt(k+1,.16f),palette[0],-7);
            for(int i=0;i<14;i++){
                float r=.16f+i*.06f,s=.16f+(i+1)*.06f;
                int j=i<6?(i%2):i==6?4:i==13?2:(k+i*2)/8%4==0?(i%4+2):1;
                quad(pt(k,r),pt(k,s),pt(k+1,s),pt(k+1,r),palette[j],-7);
            }
        }
    }

    // Rounded upholstery with rolled piping. Seat wedges follow the curve of
    // the lounge instead of intersecting a succession of rectangular boxes.
    void sofa(V center,float start,float sweep,int seats,V fabric){
        auto arc=[&](float t,float r,float y){return center+polar(t,r,y);};
        for(int i=0;i<seats;i++){
            float a=start+i*sweep/seats,b=start+(i+1)*sweep/seats;
            auto cushion=[&](float r,float depth,float y,float height,V color){
                float rr[]={.115f,.012f,.003f,.031f,.126f,.86f,.966f,.999f,.984f,.86f};
                float hh[]={.0f,.058f,.27f,.81f,.946f,1,.863f,.57f,.105f,0};
                auto pt=[&](int k,int j){
                    float seam=.004f+(r>2?.013f:y>.3f?.006f:0.f);
                    float t=a+seam+(b-a-2*seam)*k/8;
                    float lip=k==0||k==8?.017f:0;
                    return arc(t,r+depth*rr[j],y+hh[j]*height-lip);
                };
                for(int k=0;k<8;k++)for(int j=0;j<9;j++){
                    V u=pt(k,j),v=pt(k+1,j),w=pt(k+1,j+1),x=pt(k,j+1);
                    fade(u,v,w,x,color*(j<3?.76f:.91f),color,-7);
                }
                for(int k:{0,8})for(int j=1;j<9;j++)tri(pt(k,0),pt(k,j),pt(k,j+1),color*.8f,-7);
            };
            cushion(1.27f,1.f,.103f,.218f,fabric*.72f);
            cushion(1.25f,.923f,.327f,.221f,fabric);
            cushion(2.023f,.326f,.237f,.762f,fabric);
            float t=(a+b)*.5f;
            for(float r:{1.39f,2.139f})taper(arc(t,r,0),.134f,.043f,.035f,gold*.77f,-4,10);
            if(i%2==0){
                Frame f(t,0,0);
                oval(arc(t,1.853f,.71f),f.x,f.z*.484f,.294f,.279f,i==0?apricot:jade,-7,16);
                oval(arc(t,1.72f,.71f),f.x,f.z,.023f,.023f,brass,-4,8);
            }
        }
    }
    void standing(float x){
        V p{x,floorY,-4.8f};
        taper(p,.062f,.303f,.292f,ink,-4,28,true);
        taper(p+up*.062f,1.51f,.031f,.021f,gold,-4);
        for(float y:{1.295f,1.874f})taper(p+up*y,.021f,.282f,.281f,gold,-4,28);
        taper(p+up*1.317f,.553f,.28f,.278f,dawn,.92f,28);
        for(int i=0;i<12;i++){
            float a=i*tau/12;
            strut(p+polar(a,.28f,1.297f),p+polar(a,.28f,1.88f),.009f,gold*.77f,-4);
        }
        oval(p+up*1.926f,base.x,base.z,.051f,.061f,gold,-4);
    }
    void leaves(V p,float scale,bool pot){
        if(pot){
            taper(p,.616f*scale,.233f*scale,.295f*scale,plaster,-1,24,true);
            taper(p+up*(.605f*scale),.039f*scale,.306f*scale,.304f*scale,gold,-4,24,true);
        }
        V q=p+up*(.625f*scale);
        for(int j=0;j<22;j++){
            float a=tau*j*.381966f+.13f,r=dice.range(.38f,.824f),h=dice.range(.47f,1.619f);
            V dir=polar(a,1,0),right=cross(dir,up);
            V k=q+(dir*(r*.31f)+up*(h*.65f))*scale;
            strut(q+dir*(.062f*scale),k,.015f*scale,green,-5);
            auto leaf=[&](int i,int s){
                float t=i*.125f,w=.019f+.111f*std::sin(t*tau*.5f);
                return k+(dir*(r*t)+right*(w*s)+up*(h*(.467f*t-.341f*t*t)-.42f*w*std::abs(s)))*scale;
            };
            V color=mix(rgb(0x166354),rgb(0x84b076),dice.rate());
            for(int d:{-1,1})for(int i=0;i<8;i++)
                fade(leaf(i,0),leaf(i,d),leaf(i+1,d),leaf(i+1,0),color*.77f,color,-5);
        }
    }
    void coffee(V p,float radius,float h){
        taper(p,h-.07f,radius*.61f,radius*.425f,ink,-4,32,true);
        taper(p+up*(h-.069f),.021f,radius,radius,gold,-4,40);
        taper(p+up*(h-.048f),.048f,radius,radius*.979f,ivory,-1,40,true);
        auto q=p+up*h;
        for(int i=0;i<3;i++){
            Frame f(.34f+i*.22f,0,0);
            f.origin=q+base.x*(radius*.345f);
            block(f,0,.057f*i,0,.289f,.052f,.342f,i==0?jade:i==1?oak:ink,-7);
            face(f,-.137f,.138f,.057f*i+.008f,.057f*i+.046f,.174f,ivory,-1);
        }
        V vase=q-base.x*(radius*.39f);
        oval(vase+up*.154f,base.x,base.z,.122f,.158f,jade,-9,16);
        taper(vase+up*.26f,.135f,.078f,.05f,gold,-4);
        for(int k=0;k<9;k++){
            float azimuth=k*tau/9;
            V tip=vase+polar(azimuth,.166f,.48f+dice.range(.03f,.14f));
            strut(vase+polar(azimuth,.024f,.352f),tip,.007f,green,-5);
            oval(tip,base.x,base.z,.043f,.063f,k%2?apricot:ivory,-7,8);
        }
    }
    void chandelier(){
        for(int i=0;i<3;i++){
            V center{(i-1)*.674f,2.15f+.29f*i,-2.13f+.277f*i};
            float radius=1.39f-.207f*i;
            auto at=[&](int k,float inset,float h){
                float a=tau*(k%64)/64;
                V r=polar(a,radius-inset,h);
                r.y+=.19f*r.z*(i-1)+.082f*r.x;
                return center+r;
            };
            for(int k=0;k<64;k++){
                for(float d:{0.f,.052f}){
                    quad(at(k,d,0),at(k,d,.063f),at(k+1,d,.063f),at(k+1,d,0),gold,-4);
                    quad(at(k,d,0),at(k,d,-.037f),at(k+1,d,-.037f),at(k+1,d,0),dawn,1);
                }
                quad(at(k,0,-.037f),at(k+1,0,-.037f),at(k+1,.052f,-.037f),at(k,.052f,-.037f),dawn,1);
                if(k%21==1){
                    V p=at(k,.021f,.032f);
                    strut(p,{p.x,3.262f,p.z},.009f,gold,-4);
                }
            }
        }
    }
    void bar(){
        Frame f(tau*.5f,6.669f,0);
        block(f,0,floorY,.14f,7.616f,4.544f,.442f,walnut,-2);
        for(int i=-2;i<=2;i++){
            float x=i*1.403f;
            face(f,x-.66f,x+.66f,-.414f,2.269f,.367f,ink,-9);
            for(int j=0;j<3;j++){
                float y=j*.817f-.366f;
                block(f,x,y,.576f,1.36f,.055f,.371f,oak,-2,true);
                face(f,x-.675f,x+.675f,y-.027f,y,.739f,amber,.956f);
                for(int k=-2;k<=2;k++){
                    V p=f.at(x+.224f*k,y+.056f,.595f);
                    V c=mix(rgb(0x136155),rgb(0xd46b24),dice.rate());
                    float h=dice.range(.152f,.341f),r=dice.range(.039f,.076f);
                    taper(p,h,r,r*.96f,c,-9,8);
                    taper(p+up*h,.082f,r*.96f,.026f,c,-9,8);
                    taper(p+up*(h+.082f),.093f,.026f,.026f,c,-9,8);
                    taper(p+up*(h+.175f),.039f,.027f,.027f,gold,-4,8,true);
                    taper(p+up*.049f,.077f,r+.004f,r+.004f,k%2?plaster:brass,-7,8);
                }
            }
        }
        block(f,0,floorY,2.097f,6.85f,1.062f,1.013f,walnut,-2);
        block(f,0,-.421f,2.106f,7.11f,.103f,1.345f,ivory,-1,true);
        face(f,-3.41f,3.41f,-.486f,-.435f,2.621f,dawn,.96f);
        for(int i=-39;i<=39;i++)block(f,i*.085f,-1.412f,2.626f,.043f,.896f,.038f,oak,-2);
        for(int i=-2;i<=2;i++){
            V p=f.at(i*1.219f,floorY,3.367f);
            taper(p,.058f,.315f,.292f,ink,-4,22,true);
            taper(p+up*.059f,.639f,.051f,.032f,gold,-4,16);
            taper(p+up*.285f,.025f,.23f,.229f,brass,-4,20,true);
            taper(p+up*.699f,.088f,.252f,.315f,walnut,-2,22,true);
            oval(p+up*.793f,base.x,base.z,.321f,.094f,jade,-7);
            V lamp=f.at(i*1.226f,1.321f,2.206f);
            strut(lamp,lamp+up*2,.012f,gold,-4);
            oval(lamp,base.x,base.z,.142f,.207f,dawn,.958f,16);
            taper(lamp+up*.115f,.143f,.11f,.032f,gold*.77f,-4);
            V glass=f.at(i*1.216f,-.316f,2.442f);
            taper(glass,.011f,.068f,.066f,shell,-9,12,true);
            taper(glass+up*.011f,.111f,.011f,.009f,shell,-9,8);
            taper(glass+up*.122f,.106f,.009f,.065f,rgb(0xb71f40),-9,12,true);
        }
        for(float s:{-1.f,1.f}){
            V p=f.at(4.963f*s,.67f,.672f);
            block(f,4.963f*s,-.7f,.602f,2.16f,2.75f,.081f,gold,-4);
            face(f,4.963f*s-1.02f,4.963f*s+1.02f,-.63f,1.986f,.672f,ivory,-7);
            for(int i=0;i<5;i++){
                V q=p+f.x*(.33f*std::sin(i*1.71f))+up*(.88f-i*.421f)+f.z*(.008f*(i+1));
                for(int j=0;j<20;j++){
                    auto pt=[&](int k){
                        float a=k*tau/20;
                        return q+f.x*(.634f*std::cos(a))+up*(.312f*std::sin(a)+.156f*s*std::cos(a));
                    };
                    tri(q,pt(j),pt(j+1),i==1?apricot:i==3?ink:i%2?oak:jade,-7);
                }
            }
        }
    }
    void sculpture(){
        V p{5.95f,floorY,-2.139f};
        taper(p,.85f,.51f,.38f,plaster,-1,36,true);
        taper(p+up*.848f,.038f,.394f,.39f,brass,-4,36,true);
        // Continuous loop folded in three dimensions, finished in rose gold.
        auto path=[&](float t){return p+V{.578f*std::sin(2*t),1.767f+.897f*std::cos(t),.413f*std::sin(t)};};
        skin([&](int i,int j){
            float t=tau*i/96,a=tau*(j%10)/10;
            V z=unit(path(t+.01f)-path(t-.01f)),x=unit(cross(z,up)),y=cross(z,x);
            return path(t)+x*(.166f*std::cos(a))+y*(.082f*std::sin(a));
        },96,10,gold,-4);
    }
    void render(){
        district();room();chandelier();bar();sculpture();
        for(float x:{-1.f,1.f}){
            standing(5.f*x);
            leaves({x*6.407f,floorY,-5.394f},1.248f,true);
            leaves({x*6.121f,floorY,3.591f},1.06f,true);
        }
        sofa({-2.174f,floorY,-2.113f},-2.48f,2.755f,6,ivory);
        sofa({2.888f,floorY,-.821f},.029f,2.171f,5,rgb(0xccab8d));
        coffee({-1.775f,floorY+.019f,-2.877f},.753f,.406f);
        coffee({2.268f,floorY+.019f,-1.588f},.646f,.539f);
    }
};
inline void draw(Mesh& mesh,const Options& options){Suite(mesh,options).render();}
} // namespace qscene::penthouse
