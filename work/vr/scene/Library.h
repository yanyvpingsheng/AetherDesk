#pragma once

// The meridian library. Local frames point inwards from the twelve wall bays.
namespace qscene::astral {
using harbor::Frame;
using harbor::deck;
using harbor::mix;
using harbor::polar;
using harbor::rgb;
using harbor::tau;
using harbor::up;

struct Library : harbor::World {
    using World::World;
    static constexpr float bay=tau/12.f;
    const V gold=rgb(0xe8b765), bronze=rgb(0xa86933), gilt=rgb(0xffda8c);
    const V ebony=rgb(0x311c22), oak=rgb(0x884328), burl=rgb(0x56271f);
    const V ink=rgb(0x142237), teal=rgb(0x276167), ivory=rgb(0xe7c99c);
    const V lantern=rgb(0xffdb91), rim=rgb(0x673d32);

    // Sweep a single rectangular bar along a planar path. Consecutive spans
    // share the same joint, including the closing joint of a hoop.
    template<class Path>
    void rail(Path point,int n,V axis,float width,V c,float m,bool loop=false){
        V previous[4],side=axis*(width*.5f);
        for(int i=0;i<=n;i++){
            int k=loop?i%n:i;
            V p=point(k);
            V before=k?point(k-1):loop?point(n-1):p;
            V after=k+1<n?point(k+1):loop?point(0):point(n);
            V radial=unit(cross(axis,after-before))*(width*.5f);
            V next[]={p+side+radial,p-side+radial,p-side-radial,p+side-radial};
            if(i)for(int j=0;j<4;j++){
                int h=(j+1)%4;
                quad(previous[j],previous[h],next[h],next[j],c,m);
            }
            std::copy(next,next+4,previous);
        }
    }
    // Cut horizontal slabs on the bay bisectors. This prevents the top and
    // bottom faces of neighbouring sections from crossing at the corners.
    void course(const Frame& f,float radius,float y,float top,float front,float back,
                V c,float material,bool bottom,bool cap,int end=0){
        int i=int(std::round(std::atan2(f.origin.x,-f.origin.z)/bay));
        auto edge=[&](int k,float depth,float height){
            float a=((i+k+12)%12+.5f)*bay;
            return polar(a,(radius-depth)/std::cos(bay*.5f),f.origin.y+height);
        };
        V a=edge(-1,front,y),b=edge(0,front,y),d=edge(-1,back,y),e=edge(0,back,y);
        V an=edge(-1,front,top),bn=edge(0,front,top),dn=edge(-1,back,top),en=edge(0,back,top);
        quad(a,b,bn,an,c,material);
        quad(e,d,dn,en,c,material);
        if(bottom)quad(d,e,b,a,c,material);
        if(cap)quad(an,bn,en,dn,c,material);
        if(end<0)quad(d,a,an,dn,c,material);
        if(end>0)quad(b,e,en,bn,c,material);
    }
    // Turned mouldings. End radii can differ for tapers, collars and coves.
    void turn(V p,float h,float r,float s,V c,float m,int n=16,bool cap=false){
        V q=p+up*h;
        for(int i=0;i<n;i++){
            V a=polar(tau*i/n,1,0),b=polar(tau*(i+1)/n,1,0);
            quad(p+a*r,q+a*s,q+b*s,p+b*r,c,m);
            if(cap)tri(q,q+b*s,q+a*s,c,m);
        }
    }
    // Annular bands in an arbitrary plane. Double sided in the scene renderer.
    void orbit(V p,V x,V y,float r,float w,V c,float m,int n=40){
        for(int i=0;i<n;i++){
            float a=tau*i/n,b=tau*(i+1)/n;
            V l=x*std::cos(a)+y*std::sin(a),u=x*std::cos(b)+y*std::sin(b);
            quad(p+l*r,p+u*r,p+u*(r-w),p+l*(r-w),c,m);
        }
    }
    void ball(V p,float r,V color,float glow,int n=10){
        for(int i=0;i<n;i++){
            auto at=[&](int k,int j){
                float t=tau*(float(j)/n-.25f);
                return p+polar(tau*k/n,r*std::cos(t),r*std::sin(t));
            };
            for(int j=0;j<n/2;j++){
                V a=at(i,j),b=at(i+1,j),d=at(i,j+1),e=at(i+1,j+1);
                if(j)tri(a,d,b,color,glow);
                if(j+1<n/2)tri(d,e,b,color,glow);
            }
        }
    }
    // Radial stonework, wind rose and an inlaid ecliptic. The falloff near
    // furniture feet is baked into the tessellated parquet instead of decals.
    void paving(){
        constexpr int n=144;
        auto shade=[&](V p){
            float x=std::abs(p.x)-3.29f,z=std::abs(p.z)-1.90f;
            float a=std::abs(p.x)-2.53f,b=p.z+4.21f;
            float dim=.6f*std::exp(-3*(x*x+z*z))+.72f*std::exp(-2*(a*a+b*b));
            float d=std::abs(p.x)-4.55f;
            return 1-dim-.63f*std::exp(-2.6f*(d*d+z*z));
        };
        V jade=rgb(0x32686b),cream=rgb(0xe0ba8b);
        for(int i=0;i<n;i++){
            float a=tau*i/n,b=tau*((i+1)%n)/n;
            auto p=[&](float t,float r){return polar(t,r,deck);};
            auto band=[&](float r,float s,V c,float m,V outColor){
                fade(p(b,r),p(a,r),p(a,s),p(b,s),c,outColor,m);
            };
            tri(p(0,0),p(b,.34f),p(a,.34f),gold,i%2?0.f:-4.f);
            band(.34f,.39f,bronze,-4,gilt);
            band(.39f,2.47f,ink,-1,jade);
            band(2.47f,2.50f,gold,-4,bronze);
            band(2.50f,2.68f,ebony,-2,ink);
            band(2.68f,2.72f,bronze,-4,gilt);
            band(2.72f,2.87f,cream,-1,ivory);
            band(2.87f,2.94f,bronze,-4,ebony);
            for(int j=0;j<9;j++){
                float t=a,u=b,r=2.94f+.34f*j,s=j==8?6.f:2.94f+.34f*(j+1);
                V l=p(t,r),k=p(u,r),o=p(t,s),h=p(u,s);
                V c=mix(oak,cream,dice.range(.11f,.52f));
                V lc=c*shade(l),kc=c*shade(k),hc=c*shade(h),oc=c*shade(o);
                tri(k,l,o,kc,lc,oc,-2);tri(k,o,h,kc,oc,hc,-2);
            }
            band(6.f,6.06f,bronze,-4,gold);
            band(6.06f,7.35f,oak,-2,ebony*.3f);
            float edge=i%12==0?2.67f:(i%3==0?2.64f:2.568f);
            tri(p(a,edge)+up*.003f,p(a-.007f,2.51f)+up*.003f,p(a+.007f,2.51f)+up*.003f,gilt,-4);
        }
        for(int i=0;i<24;i++){
            float a=i*tau/24,r=i%3==0?2.43f:1.78f;
            auto p=[&](float t,float s){return polar(a+t,s,deck+.003f);};
            tri(p(0,.4f),p(.128f,.92f),p(0,r),i%3?gold:ivory,-4);
            tri(p(0,.4f),p(0,r),p(-.128f,.92f),i%3?bronze:gold,-4);
            if(i%3)for(int side:{-1,1}){
                tri(p(0,2.32f),p(.044f*side,2.13f),p(0,1.97f),side<0?cream:gold,-4);
            }
        }
    }
    void shelves(const Frame& f,int level){
        float base=level?1.94f:deck;
        int rows=level?6:7;
        face(f,-1.89f,1.89f,base,base+rows*.374f+.35f,0,ebony*.57f,-2);
        // Slab backs abut the case. Only expose the underside beyond the
        // supporting board, never a second skin on the floor or the case.
        auto ledge=[&](float y,float h,float depth,V wood,float under=0.f){
            float t=y+h,w=1.7f;
            face(f,-w,w,y,t,depth,wood,-2);
            for(float s:{-w,w})
                quad(f.at(s,y,0),f.at(s,t,0),f.at(s,t,depth),f.at(s,y,depth),wood,-2);
            quad(f.at(-w,t,depth),f.at(w,t,depth),f.at(w,t,0),f.at(-w,t,0),wood,-2);
            if(under<depth)
                quad(f.at(-w,y,under),f.at(w,y,under),f.at(w,y,depth),f.at(-w,y,depth),wood,-2);
            face(f,-w,w,y+.011f,y+.019f,depth+.004f,gold,-4);
        };
        ledge(base,.145f,.54f,burl,.54f);
        for(int i=-1;i<=1;i++) {
            float x=1.62f*i;
            block(f,x,base,.233f,.107f,.374f*rows+.18f,.463f,oak,-2);
            face(f,x-.016f,x+.016f,base+.145f,base+rows*.374f+.145f,.47f,bronze,-4);
        }
        // Some runs match as bound sets. Others have been shelved individually,
        // with a leaning end volume or a stack of over-wide folios.
        constexpr unsigned leather[]={0xdb1341,0xbc512b,0x11bf91,0x1c62da,0x9f1732,
            0x5d316f,0xe8b74f,0x109b47,0x213b8b,0x6d301d,0xffdda6,0x3c2339,
            0x137776,0x0087bf,0x166146,0x9e352e,0x327699,0x24415a};
        auto binding=[&](){return rgb(leather[dice.pick(18)])*dice.range(.88f,1.33f);};
        for(int j=0;j<rows;j++){
            float y=base+.145f+j*.374f;
            ledge(y,.043f,.413f,oak,j==0?.413f:0.f);
            y+=.044f;
            for(int side=0;side<2;side++){
                float left=side?.06f:-1.56f;
                int count=9+dice.pick(6);
                bool stacked=dice.rate()<.266f;
                float lean=dice.rate()<.46f?dice.range(.043f,.147f):.0f;
                if(stacked){
                    int pile=2+dice.pick(3);
                    float dy=.0f;
                    for(int k=0;k<pile;k++){
                        float x=left+.176f+dice.range(-.008f,.008f),h=dice.range(.059f,.074f);
                        float w=dice.range(.263f,.329f),depth=dice.range(.25f,.282f);
                        V jacket=binding();
                        for(float offset:{0.f,h-.009f})
                            block(f,x,y+dy+offset,.252f,w,.009f,depth,jacket,-7);
                        block(f,x,y+dy+.009f,.25f,w-.018f,h-.018f,depth-.019f,ivory*.84f,-1);
                        if(k%2){
                            float front=.252f+.5f*depth;
                            face(f,x-w*.5f,x+w*.5f,y+dy,y+dy+h,front+.003f,jacket,-7);
                            for(int s:{-1,1}){
                                float b=x+s*w*.348f;
                                face(f,b-.007f,b+.007f,y+dy,y+dy+h,front+.006f,gold,-4);
                            }
                        }
                        dy+=h+.001f;
                    }
                    left+=.352f;
                    count-=3;
                }
                float available=1.50f-(stacked?.352f:0.f)-lean,ht=.29f;
                float step=available/count;
                V dye=ink;
                for(int k=0;k<count;k++){
                    if(k==0||dice.rate()>.51f){
                        dye=binding();
                        ht=dice.range(.196f,.32f);
                    }
                    float x=left+step*k,r=x+step-.007f,z=dice.range(.296f,.405f);
                    float h=ht*dice.range(.93f,1.f);
                    float slope=k+1==count?lean:0.f;
                    V c=dye*dice.range(.88f,1.06f);
                    auto front=[&](float u,float v,float d){return f.at(x+u*(r-x)+slope*v,y+v*h,d);};
                    auto stamp=[&](float u,float w,float v,float t,V foil){
                        float q=z+.004f;
                        quad(front(u,v,q),front(w,v,q),front(w,t,q),front(u,t,q),foil,-4);
                    };
                    V peak=c*1.26f;
                    for(int s=0;s<2;s++){
                        float l=s?.56f:0.f,b=s?1.f:.56f;
                        V c0=s?peak:c*.65f,c1=s?c*.56f:peak;
                        V p=front(l,0,z),q=front(b,0,z),o=front(b,1,z),u=front(l,1,z);
                        tri(p,q,o,c0*.72f,c1*.72f,c1,-7);tri(p,o,u,c0*.72f,c1,c0,-7);
                        float t=s?1.f:0.f;
                        quad(front(t,0,.135f),front(t,0,z),front(t,1,z),front(t,1,.135f),c*.56f,-7);
                    }
                    if(level==0&&j<5)
                        quad(front(0,1,z),front(1,1,z),front(1,1,.135f),front(0,1,.135f),ivory*.65f,-1);
                    if(dice.rate()>.12f){
                        V foil=mix(bronze,gilt,dice.range(.46f,1.f));
                        for(float v:{.12f,.844f})stamp(0,1,v,v+.044f,foil);
                        int style=dice.pick(5);
                        if(style==0){
                            // Cut a contrasting title into the plaque rather
                            // than laying another quad on the same plane.
                            stamp(.08f,.92f,.52f,.62f,ebony);
                            stamp(.08f,.92f,.62f,.672f,ivory);
                            stamp(.08f,.92f,.672f,.78f,ebony);
                        }else if(style<=2){
                            stamp(.196f,.804f,.541f,.67f,foil*.91f);
                        }else if(style==3){
                            stamp(0,1,.223f,.251f,foil);
                            stamp(0,1,.76f,.788f,foil);
                        }
                    }
                }
            }
        }
        float cornice=base+.145f+rows*.374f;
        ledge(cornice,.067f,.47f,rim);
        ledge(cornice+.067f,.084f,.52f,burl,.47f);
    }
    void gallery(float angle){
        Frame f(angle,5.99f,1.95f);
        int end=std::sin(angle*4)>0?-1:1;
        auto ledge=[&](float y,float top,V c,float m,bool bottom,bool cap){
            course(f,5.99f,y,top,.03f,-.89f,c,m,bottom,cap,end);
        };
        ledge(-.3f,-.235f,oak,-2,true,false);
        ledge(-.235f,-.112f,ebony,-2,false,false);
        ledge(-.112f,-.075f,gold,-4,false,false);
        ledge(-.075f,-.001f,oak,-2,false,true);
        course(f,5.99f,.15f,.205f,.022f,-.072f,gold,-4,true,true,end);
        course(f,5.99f,.65f,.705f,.059f,-.035f,gold,-4,true,false,end);
        course(f,5.99f,.705f,.779f,.0675f,-.0675f,burl,-2,true,true,end);
        for(int i=-4;i<=4;i++){
            float x=i*.367f;
            block(f,x,0,0,.035f,.68f,.043f,bronze,-4);
            V points[]={f.at(x,.2f,0),f.at(x+.16f,.42f,0),f.at(x,.65f,0),f.at(x-.16f,.42f,0)};
            rail([&](int k){return points[k];},4,f.z,.021f,gold,-4,true);
        }
    }
    // The four cardinal windows are open to the sky. Their upper arches share
    // the same spring line as the blind arches over the bookcases.
    void portal(float angle,bool window){
        Frame f(angle,7,0);
        float bottom=-.89f;
        float spring=window?3.85f:4.36f;
        float rise=window?1.59f:1.07f;
        if(window){
            block(f,0,deck,.16f,3.76f,.52f,.4f,burl,-2);
            block(f,0,-.94f,.26f,3.7f,.103f,.57f,ivory,-1);
            block(f,0,-.83f,.245f,3.65f,.022f,.54f,gold,-4);
            for(int j=-1;j<=1;j++){
                float x=j*.76f;
                block(f,x,bottom,.04f,.046f,spring-bottom,.084f,ebony,-4);
                face(f,x-.008f,x+.008f,bottom,spring,.09f,gold,-4);
            }
            for(float y:{-.32f,2.65f,spring}){
                block(f,0,y,.04f,3.14f,.036f,.093f,bronze,-4);
            }
            V center=f.at(0,spring,.06f);
            orbit(center,f.x,up,.51f,.037f,bronze,-4);
            orbit(center,f.x,up,.45f,.015f,gold,-4);
            for(int j=0;j<=10;j++){
                float t=tau*j/20;
                V dir=f.x*std::cos(t)+up*std::sin(t);
                strut(center+dir*.49f,center+dir*1.58f,.025f,bronze,-4);
            }
            for(int s:{-1,1}){
                float x=.76f*s;
                rail([&](int i){
                    float t=i*tau/24;
                    return f.at(x+.744f*std::cos(t),2.65f+std::sin(t)*1.19f,.111f);
                },12,f.z,.025f,gold,-4);
            }
        }else{
            face(f,-1.89f,1.89f,deck,4.49f,-.01f,burl,-2);
            shelves(f,0);shelves(f,1);gallery(angle);
            face(f,-1.88f,1.88f,4.32f,5.58f,.012f,teal,-3);
            V center=f.at(0,4.87f,.10f);
            orbit(center,f.x,up,.329f,.025f,gold,-4,24);
            if(std::sin(angle*4)>0){
                for(int j=0;j<12;j++){
                    float a=tau*j/12;
                    V u=f.x*std::cos(a)+up*std::sin(a);
                    auto corner=[&](int k){
                        float t=(k%12-.5f)*tau/12;
                        return center+f.x*(.108f*std::cos(t))+up*(.108f*std::sin(t));
                    };
                    V l=corner(j),r=corner(j+1);
                    tri(center,l,r,gilt,-4);
                    tri(l,center+u*(j%2?.19f:.298f),r,gilt,-4);
                }
            }else{
                auto moon=[&](int k,float width){
                    float t=tau*k/32;
                    return center+up*(.23f*std::cos(t))-f.x*(width*std::sin(t));
                };
                for(int j=0;j<16;j++){
                    if(j)tri(moon(j,.237f),moon(j,.047f),moon(j+1,.237f),gilt,-4);
                    if(j<15)tri(moon(j,.047f),moon(j+1,.047f),moon(j+1,.237f),ivory,-4);
                }
                V star=center+f.x*.109f;
                for(int s:{-1,1})tri(star-f.x*.066f,star+f.x*.066f,star+up*(s*.146f),gilt,-4);
            }
            for(int s:{-1,1})face(f,.42f*s,1.37f*s,4.84f,4.866f,.11f,bronze,-4);
        }
        for(int s:{-1,1}){
            // The masonry continues into the arch. Leave the hidden top open.
            face(f,s*1.577f,s*1.891f,deck,spring,.265f,rim,-1);
            quad(f.at(s*1.577f,deck,.265f),f.at(s*1.577f,deck,-.265f),
                 f.at(s*1.577f,spring,-.265f),f.at(s*1.577f,spring,.265f),rim,-1);
            face(f,s*1.55f,s*1.89f,spring,5.71f,.07f,ink,-3);
            if(window)block(f,s*1.54f,bottom,.19f,.068f,spring-bottom,.23f,bronze,-4);
        }
        for(int i=0;i<20;i++){
            float a=tau*i/40,b=tau*(i+1)/40;
            auto at=[&](float t,float d,float z){
                return f.at(std::cos(t)*(1.55f+d),spring+std::sin(t)*(rise+d),z);
            };
            auto band=[&](float r,float s,float z,V c,float m){
                quad(at(a,r,z),at(a,s,z),at(b,s,z),at(b,r,z),c,m);
            };
            V l=at(a,0,.07f),r=at(b,0,.07f);
            quad(l,f.at(1.55f*std::cos(a),5.71f,.07f),f.at(1.55f*std::cos(b),5.71f,.07f),r,ink,-3);
            quad(at(a,0,-.24f),at(b,0,-.24f),at(b,0,.34f),at(a,0,.34f),oak,-2);
            band(0,.041f,.34f,gold,-4);
            band(.041f,.198f,.32f,i%2?oak:rim,-2);
            band(.198f,.224f,.34f,gilt,-4);
        }
        course(f,7,5.607f,5.78f,.45f,-.13f,ebony,-2,true,true);
        course(f,7,5.56f,5.607f,.525f,-.065f,gold,-4,true,false);
    }

    void pier(float a){
        V p=polar(a,6.64f,0);
        Frame f(a,6.64f,0);
        auto mould=[&](float y,float h,float r,float s,V c,float g=-4){
            turn(p+up*y,h,r,s,c,g,12);
        };
        block(f,0,deck,0,.54f,.31f,.625f,ebony,-2);
        mould(-1.08f,.074f,.34f,.34f,gold);
        mould(-1.006f,.18f,.32f,.23f,oak,-2);
        mould(-.826f,.074f,.245f,.245f,bronze);
        mould(-.752f,4.587f,.213f,.175f,burl,-2);
        for(int i=-2;i<=2;i++){
            float t=.54f*i;
            V r=f.x*std::sin(t)+f.z*std::cos(t);
            strut(p+r*.216f-up*.77f,p+r*.176f+up*3.86f,.017f,bronze,-4);
        }
        for(float y:{1.43f,1.51f,3.77f,3.845f})mould(y,.054f,.247f,.247f,gold);
        mould(3.83f,.37f,.189f,.355f,oak,-2);
        mould(4.173f,.141f,.356f,.382f,bronze);
        mould(4.309f,1.22f,.284f,.23f,burl,-2);
        block(f,0,5.415f,0,.712f,.325f,.70f,oak,-2,true);
        block(f,0,5.42f,0,.718f,.064f,.738f,bronze,-4,true);
        // A curved cantilever brings each pendant out in front of the gallery.
        rail([&](int k){
            float t=k*tau/28;
            return f.at(0,3.23f+.51f*std::sin(t),1.04f-.874f*std::cos(t));
        },7,f.x,.052f,bronze,-4);
        V l=polar(a,5.6f,2.15f);
        strut(l+up*.34f,l+up*1.605f,.024f,bronze,-4);
        turn(l+up*.271f,.129f,.206f,.052f,bronze,-4,8);
        turn(l+up*.225f,.046f,.232f,.232f,gilt,-4,8);
        turn(l-up*.19f,.415f,.152f,.202f,lantern,.97f,8);
        turn(l-up*.245f,.055f,.184f,.184f,gold,-4,8);
        turn(l-up*.372f,.128f,.032f,.174f,bronze,-4,8);
        ball(l-up*.369f,.061f,gilt,.82f,6);
        for(int k=0;k<8;k++){
            float t=k*tau/8;
            strut(l+polar(t,.155f,-.216f),l+polar(t,.207f,.236f),.022f,bronze,-4);
        }
    }

    void dome(){
        // Open glasshouse roof. Broad copper ribs sit on the columns and
        // narrow mullions split each bay, all converging on a pierced oculus.
        auto vault=[&](float a,float t,float d=0.f){
            return polar(a,(6.86f-d)*std::cos(t),5.695f+(4.58f-d)*std::sin(t));
        };
        const float end=1.363f;
        for(float h:{0.f,.237f,.654f,1.077f,end}){
            rail([&](int k){return vault(k*tau/48,h);},48,up,
                 h==0.f?.24f:.062f,h==0.f?oak:bronze,h==0.f?-2.f:-4.f,true);
        }
        for(int i=0;i<24;i++){
            float a=i*bay*.5f;
            V tangent={std::cos(a),0,std::sin(a)};
            auto rib=[&](float d,float w,V c,float m){
                rail([&](int k){return vault(a,end*k/13,d);},13,tangent,w,c,m);
            };
            if(i%2){
                rib(0,.145f,burl,-2);
                rib(.09f,.054f,gold,-4);
            }else rib(0,.046f,bronze,-4);
            V base=vault(a,0.f);
            turn(base,.145f,.17f,.125f,gold,-4,8);
            for(int k=0;k<2;k++){
                float x=a+k*bay*.25f,y=x+bay*.25f;
                strut(vault(x,0.f),vault(y,.237f),.024f,gold,-4);
                strut(vault(y,0.f),vault(x,.237f),.024f,gold,-4);
                if(i%2==k){
                    strut(vault(x,.654f),vault(y,1.077f),.026f,bronze,-4);
                    strut(vault(y,.237f),vault(x,.654f),.026f,bronze,-4);
                }
            }
        }
        turn({0,9.98f,0},.276f,1.37f,1.53f,bronze,-4,48);
        orbit({0,9.977f,0},{1,0,0},{0,0,1},1.54f,.215f,gold,-4,48);
        orbit({0,9.94f,0},{1,0,0},{0,0,1},1.05f,.047f,gilt,.45f,48);
        for(int i=0;i<24;i++){
            float a=i*bay*.5f;
            tri(polar(a-.09f,1.355f,9.985f),polar(a+.09f,1.355f,9.985f),
                polar(a,i%2?.93f:.51f,9.885f),gold,-4);
        }
    }

    // Equatorial armillary, with engraved hour scale, tilted meridian,
    // equinoctial hoop, vagrant planets and a luminous solar core.
    void armillary(){
        float angle=.541f;
        Frame f(angle,4.91f,.18f);
        V p=f.origin,x=f.x,z=f.z;
        auto profile=[&](float y,float h,float r,float s,V c,float m=-4,bool cap=false){
            turn(p+up*(y-.18f),h,r,s,c,m,28,cap);
        };
        profile(deck,.085f,.69f,.682f,ebony,-2);
        profile(-1.305f,.037f,.683f,.677f,gold);
        profile(-1.268f,.18f,.641f,.374f,burl,-2);
        profile(-1.088f,.093f,.368f,.296f,bronze);
        profile(-.995f,.255f,.294f,.355f,oak,-2);
        profile(-.740f,.093f,.362f,.671f,bronze);
        profile(-.647f,.087f,.68f,.71f,burl,-2,true);
        profile(-.560f,.024f,.711f,.705f,gold,-4,true);
        for(int side:{-1,1}){
            V l=p+x*(side*.993f),q=p+x*(side*.542f)-up*.74f;
            strut(q,l-up*.074f,.105f,bronze,-4);
            strut(q+z*.062f,l-up*.074f+z*.062f,.03f,gilt,-4);
            ball(l,.086f,gold,-4,10);
        }
        // The large outer ring is not vertical, so its face spans a visible
        // ellipse even when viewed from the centre of the reading room.
        V axis=unit(up+x*.401f+z*.091f),eq=unit(cross(axis,z)),back=cross(eq,axis);
        V scaleY=unit(up*.327f+z);
        orbit(p,x,scaleY,1.139f,.149f,bronze,-4,72);
        orbit(p,x,scaleY,1.168f,.029f,gilt,-4,72);
        orbit(p,x,scaleY,.99f,.017f,gilt,-4,72);
        for(int j=0;j<96;j++){
            float t=tau*j/96;
            V a=x*std::cos(t)+scaleY*std::sin(t),b=cross(scaleY,x)*.006f;
            V w=(x*std::sin(t)-scaleY*std::cos(t))*(j%4?.006f:.016f);
            V outer=p+a*1.124f+b,inner=p+a*(j%4?1.074f:1.009f)+b;
            quad(outer-w,outer+w,inner+w,inner-w,gilt,-4);
        }
        orbit(p,eq,axis,.939f,.067f,gold,-4,72);
        orbit(p,eq,axis,.841f,.019f,gilt,-4,64);
        orbit(p,unit(eq+back*.95f),axis,.818f,.035f,bronze,-4,64);
        orbit(p,unit(eq-back*.98f),axis,.794f,.031f,gold,-4,64);
        orbit(p,eq,back,.849f,.067f,gold,-4,64);
        strut(p-axis*.838f,p+axis*1.142f,.049f,bronze,-4);
        ball(p+axis*.973f,.085f,gold,-4,12);
        ball(p+axis*1.16f,.051f,gilt,.55f,10);
        ball(p,.21f,lantern,.99f,20);
        orbit(p,eq,axis,.258f,.014f,gilt,.7f,40);
        for(int i=0;i<4;i++){
            float a=1.743f*i+.38f;
            V v=unit(axis*std::sin(a)+back*std::cos(a)),l=unit(eq+axis*(i*.22f-.34f));
            float r=.372f+i*.12f;
            orbit(p,l,v,r,.018f,gold,-4);
            V q=p+(l*std::sin(a)+v*std::cos(a))*r;
            ball(q,.046f+.019f*i,i==0?ivory:i==1?oak:i==2?rgb(0x62cfea):gold,-20.f-i,12);
            // Tilt the planet's rings away from its orbital track.
            if(i==3)orbit(q,l,unit(v+unit(cross(l,v))*.39f),.18f,.067f,gilt,-23,24);
        }
    }

    void notebook(const Frame& f){
        // The atlas is open on a shallow V, with a ribbon tucked into its spine.
        Frame b=f;
        b.origin=f.at(-.317f,.796f,.072f);
        b.x=unit(f.x+f.z*.244f);b.z=cross(b.x,up);
        block(b,0,0,0,.386f,.012f,.297f,burl,-7);
        for(int side:{-1,1}){
            auto leaf=[&](float x,float z){
                return b.at(side*x,.025f+.114f*x,z);
            };
            quad(leaf(0,-.142f),leaf(.179f,-.142f),leaf(.179f,.142f),leaf(0,.142f),ivory,-1);
            for(int k:{-1,1}){
                float z=.142f*k;
                quad(leaf(0,z),leaf(.179f,z),b.at(side*.179f,.012f,z),b.at(0,.012f,z),ivory*.7f,-1);
            }
            quad(leaf(.179f,-.142f),leaf(.179f,.142f),b.at(side*.179f,.012f,.142f),
                b.at(side*.179f,.012f,-.142f),ivory*.71f,-1);
            for(int j=0;j<12;j++){
                float z=-.104f+.018f*j;
                V d=up*.001f;
                float x=j%4==3?.109f:.16f;
                quad(leaf(.031f,z)+d,leaf(x,z)+d,leaf(x,z+.004f)+d,leaf(.031f,z+.004f)+d,rim,-7);
            }
        }
        strut(b.at(0,.03f,.028f),b.at(0,.031f,.18f),.013f,rgb(0xd32729),-7);
        V p=f.at(.278f,.795f,.119f);
        turn(p,.077f,.063f,.062f,ink,-9,10);
        turn(p+up*.077f,.027f,.062f,.032f,teal,-9,10);
        turn(p+up*.104f,.016f,.04f,.04f,gold,-4,10,true);
        V stem=p+up*.121f,tip=stem+up*.339f+f.x*.216f;
        strut(stem,tip,.009f,ivory,-1);
        for(int s:{-1,1}){
            V w=(f.x*.053f-up*.035f)*float(s);
            V u=mix(stem,tip,.36f),v=mix(stem,tip,.67f)+w;
            tri(u,v,tip,s<0?ivory:rgb(0xc0a478),-7);
        }
    }
    void readingTable(float a){
        Frame f(a,3.8f,deck);
        V p=f.origin;
        turn(p,.053f,.37f,.37f,ebony,-2);
        turn(p+up*.053f,.094f,.369f,.15f,bronze,-4);
        turn(p+up*.147f,.39f,.14f,.082f,burl,-2);
        turn(p+up*.537f,.14f,.089f,.259f,oak,-2);
        turn(p+up*.673f,.062f,.638f,.638f,burl,-2,28);
        turn(p+up*.735f,.019f,.643f,.643f,gold,-4,28);
        turn(p+up*.754f,.038f,.648f,.637f,oak,-2,28,true);
        orbit(p+up*.794f,f.x,f.z,.582f,.012f,gold,-4);
        V l=p+up*.796f;
        turn(l,.041f,.159f,.145f,bronze,-4,16,true);
        turn(l+up*.04f,.088f,.102f,.041f,gold,-4);
        turn(l+up*.128f,.306f,.028f,.028f,bronze,-4);
        ball(l+up*.351f,.069f,gold,-4);
        // Pleated, silk-lined reading lamp with a gilt finial.
        ball(l+up*.503f,.106f,lantern,1,10);
        turn(l+up*.417f,.022f,.275f,.275f,gilt,-4,24);
        for(int j=0;j<24;j++){
            float t=j*tau/24,u=(j+1)*tau/24;
            V c=j%2?rgb(0xffbf65):rgb(0xfb9e4d);
            fade(l+polar(t,.271f,.438f),l+polar(u,.271f,.438f),l+polar(u,.144f,.678f),
                l+polar(t,.144f,.678f),c,lantern,.83f);
        }
        turn(l+up*.668f,.026f,.156f,.155f,gold,-4,24);
        turn(l+up*.694f,.045f,.155f,.024f,bronze,-4,16);
        ball(l+up*.744f,.037f,gilt,-4,8);
        if(p.z>0.f){notebook(f);return;}
        for(int i=0;i<3;i++){
            float y=.797f+i*.071f;
            Frame b=f;
            b.origin=f.at(-.337f,y,.092f);
            float t=dice.range(-.27f,.27f);
            b.x=f.x*std::cos(t)+f.z*std::sin(t);b.z=cross(b.x,up);
            V dye=i==0?ink:i==1?teal:rgb(0x912933);
            for(float h:{0.f,.059f})block(b,0,h,0,.245f,.011f,.351f,dye,-7);
            block(b,0,.011f,0,.217f,.048f,.332f,ivory,-1);
            block(b,-.114f,.002f,0,.024f,.064f,.35f,dye,-7);
            for(float z:{-.125f,.116f})block(b,-.118f,.003f,z,.024f,.066f,.012f,gold,-4);
        }
        V tea=f.at(.326f,.797f,.17f);
        turn(tea,.017f,.096f,.11f,ivory,-1,16,true);
        turn(tea+up*.017f,.109f,.045f,.079f,ivory,-1,16,true);
        turn(tea+up*.126f,.006f,.079f,.078f,gold,-4,16,true);
        turn(tea+up*.132f,.002f,.072f,.072f,rim,-1,16,true);
        orbit(tea+up*.08f+f.x*.077f,f.x,up,.037f,.009f,ivory,-1,14);
    }
    void chair(int sx,int sz){
        float a=std::atan2(sx*4.55f,-sz*1.90f);
        Frame f(a,4.932f,deck,sx*sz*.53f);
        V velvet=sz>0?rgb(0x216573):rgb(0x942b3c),dark=sz>0?rgb(0x11343d):rgb(0x471523);
        for(int i:{-1,1})for(int j:{-1,1})
            block(f,.327f*i,0,.331f*j,.094f,.26f,.094f,burl,-2);
        turn(f.at(0,.19f,0),.125f,.51f,.51f,burl,-2,20);
        turn(f.at(0,.315f,0),.021f,.51f,.517f,gold,-4,20);
        turn(f.at(0,.336f,0),.129f,.516f,.521f,dark,-7,20);
        turn(f.at(0,.465f,0),.084f,.52f,.44f,velvet,-7,20,true);
        // Continuous rolled back curving down to form the two arms.
        auto point=[&](int k,int j){
            float t=(k-12)*.155f;
            float h=.748f+.472f*std::exp(-2.23f*t*t);
            float heights[]={.29f,.536f,h-.09f,h-.015f,h,h-.067f,.281f};
            float radii[]={.426f,.413f,.424f,.461f,.537f,.586f,.545f};
            return f.at(radii[j]*std::sin(t),heights[j],-radii[j]*std::cos(t));
        };
        for(int i=0;i<24;i++){
            for(int j=0;j<6;j++){
                V c=j==0||j==5?dark:velvet;
                fade(point(i,j),point(i+1,j),point(i+1,j+1),point(i,j+1),
                    j==1?velvet*.58f:c,j==2?mix(velvet,ivory,.24f):c,-7);
            }
            strut(point(i,3),point(i+1,3),.012f,bronze,-4);
            if(i%3==0&&i>4&&i<20){
                V q=mix(point(i,1),point(i,2),.55f);
                ball(q,.023f,gold,-4,6);
            }
        }
        for(int i:{0,24})for(int j=1;j<6;j++)tri(point(i,0),point(i,j),point(i,j+1),velvet,-7);
    }

    // A brass refractor on a hardwood tripod looking through the north arch.
    void telescope(){
        V pivot{-2.53f,.016f,-4.21f}, joint=pivot-up*.284f;
        V axis=unit(V{.81f,.502f,-.91f});
        V x=unit(cross(axis,up)),y=unit(cross(axis,x));
        auto profile=[&](V center,V dir,V u,V v,float a,float b,float r,float s,V color,float material){
            for(int j=0;j<20;j++){
                auto radial=[&](int k){
                    float t=tau*k/20;
                    return u*std::cos(t)+v*std::sin(t);
                };
                V p=radial(j),q=radial(j+1);
                quad(center+dir*a+p*r,center+dir*a+q*r,center+dir*b+q*s,center+dir*b+p*s,color,material);
            }
        };
        auto tube=[&](float a,float b,float r,float s,V color,float m=-4.f){
            profile(pivot,axis,x,y,a,b,r,s,color,m);
        };
        tube(-.921f,-.849f,.055f,.048f,ebony);
        tube(-.85f,-.62f,.045f,.048f,gold);
        tube(-.62f,-.58f,.048f,.089f,bronze);
        tube(-.58f,.742f,.089f,.132f,teal,-7);
        tube(.742f,.801f,.132f,.159f,gold);
        tube(.80f,1.034f,.159f,.159f,bronze);
        tube(1.034f,1.054f,.166f,.159f,gold);
        for(float v:{-.593f,-.548f,-.392f,-.07f,.044f,.277f,.658f,.73f}){
            float r=.116f+v*.033f;
            tube(v,v+.036f,r,r,gilt);
        }
        for(float v:{-.921f,1.021f}){
            V lens=pivot+axis*v;
            float r=v<0.f?.057f:.16f;
            orbit(lens,x,y,r,r*.21f,bronze,-4,20);
            for(int j=0;j<20;j++){
                auto at=[&](int k){return lens+(x*std::cos(tau*k/20)+y*std::sin(tau*k/20))*r*.79f;};
                tri(lens,at(j),at(j+1),rgb(0x286990),-9);
            }
        }
        profile(pivot-y*.198f,axis,x,y,-.435f,.107f,.032f,.032f,gilt,-4);
        for(float d:{-.314f,-.053f}){
            strut(pivot+axis*d-y*.1f,pivot+axis*d-y*.197f,.023f,bronze,-4);
        }
        ball(pivot-y*.198f+axis*.107f,.043f,gold,-4);
        for(float sign:{-1.f,1.f}){
            V mount=joint+x*(sign*.154f);
            strut(mount,pivot+x*(sign*.153f),.068f,bronze,-4);
            ball(pivot+x*(sign*.158f),.084f,gold,-4);
        }
        profile(pivot,x,y,axis,-.179f,.179f,.061f,.061f,bronze,-4);
        turn(joint-up*.097f,.12f,.185f,.227f,burl,-2,16,true);
        turn(joint+up*.019f,.027f,.229f,.231f,gold,-4,16,true);
        turn(joint-up*.163f,.073f,.083f,.192f,bronze,-4);
        for(int k=0;k<3;k++){
            float t=k*tau/3+.36f;
            V foot=polar(t,.613f,deck),top=joint+polar(t,.157f,-.068f);
            foot.x+=joint.x;foot.z+=joint.z;
            for(float sign:{-1.f,1.f}){
                V w=polar(t+tau*.25f,sign*.047f,0);
                strut(foot+w*.42f,top+w,.052f,oak,-2);
            }
            for(float f:{.08f,.497f,.925f}){
                V p=mix(foot,top,f);
                strut(p-polar(t+tau*.25f,.078f,0),p+polar(t+tau*.25f,.078f,0),.054f,gold,-4);
            }
            ball(foot+up*.047f,.066f,bronze,-4,8);
            strut(joint-up*.275f,mix(foot,top,.49f),.03f,bronze,-4);
        }
    }

    // Tiebacks leave clear sight lines from seated eye level to the mountains.
    void drapery(float a,V velvet){
        Frame f(a,7,0);
        for(int sign:{-1,1}){
            auto cloth=[&](int i,int j){
                float k=i/16.f,edge=1.51f;
                float width[]={.366f,.286f,.184f,.174f,.318f,.53f,.83f,1.06f};
                float heights[]={-.793f,-.231f,.465f,.617f,1.56f,2.521f,3.66f,4.612f};
                float t=k*tau*3.7f+.21f*j;
                float depth=.545f+.056f*std::sin(t)+.052f*std::sin(k*3.14f);
                float drop=j==0?.05f*std::cos(t):j>4?-.138f*std::sin(k*3.14f):0;
                if(j==7){
                    float u=1.06f*k/1.505f;
                    drop=.12f+.837f*u-.36f*std::sin(u*tau*.5f);
                }
                return f.at(sign*(edge-k*width[j]),heights[j]+drop,depth);
            };
            for(int j=0;j<7;j++)for(int i=0;i<16;i++){
                V c=velvet*(.775f+.29f*std::sin(i*tau*3.7f/16.f+.21f*j));
                quad(cloth(i,j),cloth(i+1,j),cloth(i+1,j+1),cloth(i,j+1),j==2?gold:c,j==2?-4.f:-7.f);
            }
            rail([&](int k){return cloth(16,k);},7,f.z,.018f,gold,-4);
            V knot=f.at(sign*1.37f,.56f,.685f);
            ball(knot,.068f,gilt,-4,8);
            for(float r:{.09f,.143f}){
                V start=knot+f.z*(r-.1165f);
                V tip=start+f.x*(-r*sign)-up*(.217f+r*.71f);
                strut(start,tip,.023f,gold,-4);
                turn(tip-up*.109f,.143f,.042f,.013f,gold,-4,8);
            }
        }
        // Matched folds meeting at a suspended gilded clasp.
        auto valance=[&](int h,int k){
            float x=(h-18)/18.f,u=1.f-std::abs(x),v=k/6.f;
            float y=4.633f+.837f*u-std::sin(u*tau*.5f)*(.36f-.202f*v)+.184f*v;
            return f.at(1.505f*x,y,.695f+.034f*std::sin(12*v)+.027f*std::cos(6*u));
        };
        for(int i=0;i<36;i++)for(int k=0;k<6;k++){
            V c=k%2?velvet:velvet*.67f;
            quad(valance(i,k),valance(i+1,k),valance(i+1,k+1),valance(i,k+1),c,-7);
        }
        rail([&](int k){return valance(k,0);},36,f.z,.028f,gold,-4);
        ball(f.at(0,5.47f,.697f),.106f,gold,-4);
        for(int i=-2;i<=2;i++){
            float x=i*.57f;
            face(f,x-.246f,x+.246f,deck+.052f,-1.006f,.365f,oak,-2);
            face(f,x-.222f,x+.222f,deck+.071f,-1.026f,.369f,rim,-2);
            V c=f.at(x,-1.174f,.385f);
            for(float s:{-1.f,1.f})tri(c-up*.101f,c+up*.101f,c+f.x*(s*.154f),s>0?gold:bronze,-4);
        }
    }

    void ladder(float a){
        Frame f(a,6.51f,deck);
        for(float dx:{-.32f,.32f}){
            V top=f.at(dx,3.128f,.564f),foot=f.at(dx,.103f,1.574f);
            strut(top,foot,.082f,burl,-2);
            strut(top+f.z*.046f,foot+f.z*.046f,.021f,gold,-4);
            ball(top,.085f,bronze,-4,8);
            ball(foot,.107f,ebony,-4,8);
            strut(top,f.at(dx,3.289f,.401f),.051f,bronze,-4);
            for(float k:{.06f,.86f}){
                V p=mix(foot,top,k);
                strut(p-up*.045f,p+up*.045f,.107f,gold,-4);
            }
        }
        for(int i=0;i<11;i++){
            float u=.057f+i*.088f;
            block(f,0,.103f+3.025f*u,1.574f-1.01f*u,.628f,.046f,.134f,oak,-2,true);
            block(f,0,.113f+3.025f*u,1.637f-1.01f*u,.619f,.019f,.015f,bronze,-4);
        }
    }

    void draw(){
        paving();
        for(int i=0;i<12;i++){
            portal(i*bay,i%3==0);
            pier((i+.5f)*bay);
        }
        dome();
        armillary();
        telescope();
        for(int i:{0,3,6,9})drapery(i*bay,i%2?rgb(0x2e6b80):rgb(0xb2213b));
        ladder(5*bay);
        for(int i:{2,4,8,10})readingTable(i*bay);
        for(int sx:{-1,1})for(int sz:{-1,1})chair(sx,sz);
    }
};
} // namespace qscene::astral
