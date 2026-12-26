#pragma once
namespace qscene::station {
using harbor::Frame;
using harbor::up;
using harbor::polar;
using harbor::tau;
using harbor::rgb;
using harbor::mix;

struct Coast : harbor::World {
    using World::World;
    static constexpr float floorY=-1.294f,track=-5.18f;
    const V pine=rgb(0x096b64),jade=rgb(0x15988b),cream=rgb(0xfff1ca),red=rgb(0xe94939);
    const V yellow=rgb(0xffbd37),navy=rgb(0x1a3448),sky=rgb(0x65cce8),wood=rgb(0x986747);
    const V bark=rgb(0x614439),ink=rgb(0x1a2731),rose=rgb(0xf58190),milk=rgb(0xfafffa);
    const Frame base{0,0,0};
    void disk(V p,V u,V v,float r,V c,float m,int n=20){
        auto at=[&](int i){return p+(u*std::cos(i*tau/n)+v*std::sin(i*tau/n))*r;};
        for(int i=0;i<n;i++)tri(p,at(i),at((i+1)%n),c,m);
    }
    void cone(V p,float r,float s,float h,V c,float m,int n=12){
        for(int i=0;i<n;i++){
            float a=i*tau/n,b=((i+1)%n)*tau/n;
            quad(p+polar(a,r,0),p+polar(a,s,h),p+polar(b,s,h),p+polar(b,r,0),c,m);
        }
    }
    void puff(V p,float w,float h,float d,V c,float m,int n=8){
        auto at=[&](int i,int j){
            float a=(i+.267f)*tau/n,t=tau*(float(j)/n-.25f);
            return p+V{w*std::sin(a)*std::cos(t),h*std::sin(t),-d*std::cos(a)*std::cos(t)};
        };
        for(int j=0;j<n/2;j++)for(int i=0;i<n;i++){
            int k=(i+1)%n;
            if(j)tri(at(i,j),at(i,j+1),at(k,j),c,m);
            if(j+1<n/2)tri(at(i,j+1),at(k,j+1),at(k,j),c,m);
        }
    }
    void railbed(){
        block(base,0,-1.639f,2.49f,61,.345f,11.32f,rgb(0xbfaf96),-1);
        block(base,0,-1.631f,-7.91f,94,.125f,1.87f,steel,-1);
        block(base,0,-1.633f,track,97,.092f,3.53f,rgb(0x65575b),-1);
        for(int j=-60;j<=60;j++){
            float x=j*.789f;
            block(base,x,-1.538f,track,.243f,.067f,2.429f,wood,-2);
        }
        for(float s:{-1.f,1.f}){
            block(base,0,-1.471f,track+s*.793f,96,.132f,.113f,steel,-4);
            block(base,0,-1.339f,track+s*.793f,96,.032f,.141f,shell(),-4);
        }
        for(int j=-36;j<36;j++){
            float x=.829f*j;
            block(base,x,floorY,-2.751f,.791f,.024f,.437f,yellow,-1);
            for(int k=-3;k<=3;k++)block(base,x+k*.098f,floorY+.024f,-2.75f,.049f,.012f,.331f,cream,-1);
            block(base,x,floorY,-3.073f,.813f,.011f,.081f,milk,-1);
        }
        for(int j=0;j<448;j++){
            float x=(j/4-56)*.789f+.3945f+dice.range(-.067f,.067f);
            float z=track+(j%4-1.5f)*.715f+dice.range(-.11f,.11f);
            puff({x,-1.525f,z},.16f,.041f,.117f,mix(steel,wood,dice.rate()),-1,6);
        }
    }
    V shell()const{return rgb(0xcfcfc8);}
    // Route lettering in geometric strokes, independent of the OS font set.
    void name(const Frame& f,float y,float z,float s,V c){
        // HARUMI
        const char* text[]={"9999f9999","6999f9999","e99ecaa99","999999996","9ff999999","f6666666f"};
        for(int k=0;k<6;k++)for(int j=0;j<9;j++){
            char v=text[k][j];
            int mask=v>='a'?10+v-'a':v-'0';
            for(int i=0;i<4;i++)if(mask&(8>>i)){
                float x=(k*5+i-14.5f)*s,b=y+(4-j)*s;
                face(f,x-s*.5f,x+s*.5f,b-s*.5f,b+s*.5f,z,c,.35f);
            }
        }
    }
    void tram(float x){
        Frame f(0,-track,0);f.origin.x=x;
        // A ribbed rounded body, with baked enamel stripes and a curved roof.
        const float z[]={-1.34f,-1.379f,-1.379f,-1.379f,-1.379f,-1.356f,-1.29f,-1.12f,-.86f,0,.86f,1.12f,1.29f,1.356f,1.379f,1.379f,1.379f,1.379f,1.34f};
        const float y[]={-.844f,-.748f,-.244f,-.156f,-.097f,1.447f,1.536f,1.689f,1.752f,1.799f,1.752f,1.689f,1.536f,1.447f,-.097f,-.156f,-.244f,-.748f,-.844f};
        auto point=[&](float u,int j){return f.at(u,y[j],z[j]);};
        for(int j=0;j<18;j++){
            int k=std::min(j,17-j);
            V c=k<=1?pine:k==2?yellow:k==3?red:k<6?cream:steel;
            quad(point(0,j),point(12.8f,j),point(12.8f,j+1),point(0,j+1),c,-4);
            for(float u:{0.f,12.8f})tri(f.at(u,.55f,0),point(u,j),point(u,j+1),cream,-4);
        }
        for(float u:{0.f,12.8f})tri(f.at(u,.55f,0),point(u,18),point(u,0),cream,-4);
        block(f,6.38f,-1.072f,0,12.41f,.32f,2.378f,ink,-4);
        for(int j=0;j<9;j++){
            float u=.876f+1.375f*j;
            bool door=j==1||j==7;
            if(door){
                face(f,u-.615f,u+.615f,-.736f,1.423f,1.391f,navy,-4);
                for(float s:{-1.f,1.f}){
                    float q=u+s*.292f;
                    face(f,q-.279f,q+.279f,-.706f,1.393f,1.407f,jade,-4);
                    face(f,q-.221f,q+.221f,.071f,1.205f,1.416f,ink,-9);
                    face(f,q-.186f,q+.186f,.106f,1.168f,1.422f,sky,-9);
                    face(f,q-.173f,q+.173f,-.203f,-.132f,1.429f,cream,-4);
                }
            }else{
                face(f,u-.594f,u+.594f,.091f,1.303f,1.389f,navy,-4);
                fade(f.at(u-.546f,.137f,1.397f),f.at(u+.546f,.137f,1.397f),
                     f.at(u+.546f,1.252f,1.397f),f.at(u-.546f,1.252f,1.397f),navy,sky,-9);
                face(f,u-.54f,u+.54f,.964f,1.008f,1.408f,cream,-4);
                face(f,u-.02f,u+.02f,.129f,.966f,1.411f,steel,-4);
                face(f,u-.61f,u+.61f,.066f,.114f,1.421f,steel,-4);
                if(j%2)for(int i=-2;i<=2;i++)
                    face(f,u-.34f,u+.34f,-.51f+.042f*i,-.496f+.042f*i,1.388f,navy,-4);
            }
            block(f,u,1.771f,0,.919f,.222f,1.325f,shell(),-4);
            for(int i=-3;i<=3;i++)face(f,u+i*.114f-.023f,u+i*.114f+.023f,1.812f,1.963f,.677f,steel,-4);
        }
        for(float u:{1.256f,2.234f,10.577f,11.555f}){
            V hub=f.at(u,-1.042f,1.276f);
            for(int i=0;i<3;i++)disk(hub+f.z*(i*.018f),f.x,up,.286f-i*.094f,i==0?ink:i==1?steel:shell(),-4);
        }
        Frame nose(tau*.25f,0,0);nose.origin=f.origin;
        face(nose,-1.331f,1.331f,-.779f,-.245f,.016f,pine,-4);
        face(nose,-1.347f,1.347f,-.241f,-.158f,.02f,yellow,-4);
        face(nose,-1.326f,1.326f,-.151f,-.094f,.024f,red,-4);
        face(nose,-1.217f,1.217f,.063f,1.302f,.028f,navy,-4);
        for(int i=-1;i<=1;i++){
            float u=i*.789f;
            fade(nose.at(u-.361f,.136f,.042f),nose.at(u+.361f,.136f,.042f),
                 nose.at(u+.361f,1.241f,.042f),nose.at(u-.361f,1.241f,.042f),navy,sky,-9);
            strut(nose.at(u-.226f,.142f,.064f),nose.at(u+.14f,.69f,.064f),.017f,ink,-4);
        }
        for(float u:{-.937f,.937f}){
            V p=nose.at(u,-.411f,.055f);
            disk(p,nose.x,up,.156f,cream,-4);
            disk(p+nose.z*.009f,nose.x,up,.119f,yellow,.86f);
            disk(p+nose.z*.017f,nose.x,up,.096f,milk,1);
        }
        face(nose,-.693f,.693f,1.318f,1.614f,.061f,ink,-4);
        name(nose,1.468f,.073f,.0261f,cream);
        block(nose,0,-.944f,.041f,2.317f,.133f,.235f,steel,-4);
        block(nose,0,-1.032f,.163f,.44f,.214f,.321f,ink,-4);
        disk(nose.at(0,-.293f,.062f),nose.x,up,.286f,cream,-4);
        disk(nose.at(0,-.293f,.071f),nose.x,up,.235f,red,-4);
        for(float d:{-.395f,.395f}){
            V p=f.at(4.003f,2.022f,d);
            for(float s:{-1.f,1.f}){
                V q=p+f.x*(s*.997f)+up*.621f;
                strut(p+f.x*(.042f*s),q,.055f,navy,-4);
                strut(q,p+up*1.228f+f.x*(.042f*s),.053f,steel,-4);
            }
        }
        block(f,4.003f,3.243f,0,.183f,.049f,1.76f,ink,-4);
    }
    void sign(){
        Frame f(-.39f,0,0);f.origin={-4.788f,0,-8.181f};
        for(float x:{-1.083f,1.083f})block(f,x,-1.523f,0,.088f,3.071f,.092f,navy,-4);
        block(f,0,.273f,0,2.693f,1.097f,.159f,navy,-4,true);
        face(f,-1.305f,1.305f,.316f,1.323f,.088f,cream,-3);
        face(f,-1.31f,1.31f,.428f,.626f,.095f,pine,-4);
        name(f,.977f,.112f,.059f,navy);
        disk(f.at(-.018f,.524f,.123f),f.x,up,.081f,red,-4);
        for(float s:{-1.f,1.f}){
            face(f,.158f*s,.838f*s,.515f,.534f,.118f,milk,-4);
            tri(f.at(.848f*s,.584f,.124f),f.at(1.024f*s,.528f,.124f),f.at(.848f*s,.46f,.124f),cream,-4);
        }
    }
    void canopy(){
        block(base,0,2.613f,3.568f,33.683f,.211f,8.591f,wood,-2,true);
        block(base,0,2.836f,3.532f,34.723f,.12f,8.858f,pine,-6,true);
        for(int i=-4;i<=4;i++){
            if(i==0)continue;
            float x=i*3.963f;
            block(base,x,floorY,2.71f,.183f,3.841f,.176f,pine,-4);
            block(base,x,2.403f,3.353f,.182f,.203f,7.657f,navy,-4,true);
            for(float s:{-1.f,1.f})
                strut({x,1.526f,2.71f+.085f*s},{x,2.423f,2.71f+1.195f*s},.135f,pine,-4);
            block(base,x+1.122f,2.481f,.291f,1.648f,.129f,.187f,cream,.71f,true);
            if(i==1||i==-1)continue;
            {
                const float z=4.621f;
                for(int k=-2;k<=2;k++)
                    block(base,x,floorY+.489f,z+.1f*k,2.734f,.067f,.089f,wood,-2);
                for(int k=0;k<3;k++)
                    block(base,x,-.612f+.115f*k,z+.256f,2.73f,.095f,.059f,wood,-2);
                for(float s:{-1.f,1.f})block(base,x+s*.99f,floorY,z+.172f,.094f,1.062f,.129f,steel,-4);
            }
        }
        block(base,0,floorY,6.968f,32.406f,3.91f,.291f,cream,-3);
        for(int i=-6;i<=6;i++){
            float x=i*2.39f;
            Frame f(tau*.5f,6.79f,0);
            face(f,x-1.086f,x+1.086f,-.179f,2.241f,0,wood,-2);
            for(float s:{-1.f,1.f}){
                float u=x+s*.496f;
                face(f,u-.452f,u+.452f,-.108f,2.143f,.013f,sky,-9);
            }
        }
        for(int j=-3;j<=3;j++){
            float x=j*12.703f+2.82f;
            block(base,x,-1.595f,-7.671f,.149f,6.162f,.163f,steel,-4);
            block(base,x,3.839f,-6.11f,.137f,.109f,3.745f,ink,-4);
            strut({x,3.17f,-7.678f},{x,3.853f,-5.536f},.075f,steel,-4);
            block(base,x,3.271f,track,.063f,.603f,.081f,ink,-4);
        }
        for(float z:{track,-7.659f}){
            float y=z==track?3.285f:4.371f;
            strut({-43,y,z},{42,y,z},.031f,navy,-4);
        }
    }

    void coast(){
        V island{-12.3f,-1.613f,-48};
        puff(island,8.174f,2.32f,6.16f,green,-5,16);
        V p=island+up*2.16f;
        V stripe=p;
        for(int j=0;j<5;j++){
            cone(stripe,1.61f-j*.145f,1.61f-(j+1)*.145f,1.873f,j%2?red:milk,-3,24);
            stripe=stripe+up*1.873f;
        }
        cone(p+up*9.365f,1.58f,1.583f,.284f,navy,-4,24);
        cone(p+up*9.649f,.91f,.909f,1.561f,yellow,.94f,16);
        cone(p+up*11.21f,1.326f,.148f,1.106f,red,-4,24);
        for(int j=0;j<10;j++){
            float a=tau*j/10;
            strut(p+polar(a,.931f,9.644f),p+polar(a,.931f,11.258f),.065f,navy,-4);
        }
        for(int i=0;i<50;i++){
            float a=tau*i/50;
            V q=island+polar(a,dice.range(5,9),dice.range(.03f,.74f));
            puff(q,dice.range(.38f,1.316f),dice.range(.542f,1.449f),1.146f,i%2?steel:green,i%2?-1.f:-5.f,10);
        }
        for(int i=0;i<7;i++){
            float a=-1.55f+i*.531f;
            V c=polar(a,124,40.f+7.f*std::sin(4*a));
            for(int k=0;k<14;k++){
                float d=dice.range(-16,16);
                V v=c+polar(a+tau*.25f,d,dice.range(-1.7f,2.f));
                puff(v,dice.range(4,11),dice.range(3,10)*(1-.03f*std::abs(d)),7.36f,milk,.54f,12);
            }
        }
        for(int i=0;i<5;i++){
            Frame f(-1.193f+i*.477f,dice.range(35,71),-1.608f);
            block(f,0,0,0,3.612f,.481f,.94f,red,-2);
            strut(f.at(0,0,0),f.at(0,5.66f,0),.071f,wood,-2);
            tri(f.at(-1.916f,.681f,0),f.at(-.084f,4.624f,0),f.at(-.084f,.717f,0),i%2?yellow:sky,-7);
            tri(f.at(1.85f,.657f,.061f),f.at(.1f,.779f,.061f),f.at(.1f,5.541f,.061f),milk,-7);
        }
    }
    void blossoms(V p,int n){
        Frame f(0,0,0);f.origin=p;
        block(f,0,0,0,2.16f,.352f,.662f,wood,-2);
        for(float h:{.055f,.306f})block(f,0,h,0,2.182f,.023f,.672f,pine,-4);
        for(int k=0;k<n;k++){
            float x=(k%10-4.5f)*.211f,z=(k/10-2.f)*.13f;
            V head=f.at(x+dice.range(-.008f,.008f),.351f+dice.range(.21f,.69f),z);
            V root=f.at(x+dice.range(-.079f,.079f),.351f,z+dice.range(-.063f,.063f));
            strut(root,head,.013f,green,-5);
            for(int j=0;j<3;j++){
                float t=j*tau/3+k;
                V q=mix(root,head,j*.21f+.13f);
                tri(q,q+polar(t,.22f,.11f),q+polar(t+.65f,.11f,.03f),j%2?jade:green,-5);
            }
            V color=k%5==0?rose:k%5==1?milk:k%5==2?yellow:k%5==3?rgb(0x9d80ed):rgb(0x6688ff);
            for(int j=0;j<5;j++){
                float t=j*tau/5+k;
                V u{std::cos(t),std::sin(t),0};
                V v{-u.y,u.x,0};
                V edge=head+u*.079f+base.z*.013f;
                tri(head,edge+v*.031f,edge-v*.031f,color,-7);
                tri(edge+v*.031f,edge+u*.016f,edge-v*.031f,color,-7);
            }
            disk(head+base.z*.018f,base.x,up,.021f,yellow,-7,7);
        }
    }

    void kiosk(){
        // Shaded ticket counter with clock, paper notices, a wall route map and
        // two vending machines. The bottles and selection keys are individual.
        Frame f(tau*.5f,6.19f,0);
        block(f,0,floorY,.013f,4.08f,3.666f,.271f,wood,-2);
        face(f,-1.873f,1.876f,-.204f,1.892f,.157f,navy,-4);
        for(int k=-1;k<=1;k++){
            float x=k*1.219f;
            fade(f.at(x-.574f,-.123f,.174f),f.at(x+.574f,-.123f,.174f),
                 f.at(x+.574f,1.841f,.174f),f.at(x-.574f,1.841f,.174f),pine,sky,-9);
            face(f,x-.55f,x+.55f,1.512f,1.566f,.181f,cream,-4);
            block(f,x,-.264f,.426f,1.184f,.098f,.634f,wood,-2,true);
            face(f,x-.252f,x+.252f,-.094f,.163f,.186f,ink,-4);
            face(f,x-.186f,x+.186f,.007f,.098f,.194f,yellow,-4);
        }
        block(f,0,1.811f,.249f,4.281f,.516f,.212f,navy,-4,true);
        name(f,2.071f,.371f,.042f,cream);
        for(float x:{-3.45f,3.67f}){
            V color=x<0?red:jade;
            block(f,x,floorY,.704f,1.329f,2.264f,.887f,color,-4);
            face(f,x-.61f,x+.61f,-.235f,.819f,1.155f,navy,-4);
            for(int r=0;r<3;r++){
                float y=.524f-.322f*r;
                face(f,x-.576f,x+.576f,y,y+.271f,1.171f,cream,.46f);
                face(f,x-.567f,x+.567f,y-.034f,y-.016f,1.177f,milk,.8f);
                for(int k=-4;k<=4;k++){
                    float u=x+k*.123f;
                    V c=(k+4+r)%3==0?red:(k+r)%2?jade:yellow;
                    V bottle=f.at(u,y+.018f,1.239f);
                    cone(bottle,.043f,.043f,.113f,c,-4,8);
                    cone(bottle+up*.113f,.043f,.023f,.048f,c,-4,8);
                    cone(bottle+up*.161f,.023f,.023f,.028f,navy,-4,8);
                    face(f,u-.033f,u+.033f,y+.058f,y+.109f,1.289f,milk,-7);
                    face(f,u-.041f,u+.041f,y-.061f,y-.037f,1.192f,k%2?sky:red,.82f);
                }
            }
            face(f,x-.538f,x+.529f,-1.11f,-.84f,1.163f,navy,-4);
            face(f,x-.466f,x+.464f,-1.062f,-.912f,1.173f,ink,-4);
            face(f,x+.163f,x+.535f,-.702f,-.314f,1.177f,shell(),-4);
            face(f,x+.211f,x+.496f,-.45f,-.342f,1.184f,ink,-4);
            disk(f.at(x+.373f,-.579f,1.202f),f.x,up,.065f,red,-4);
            disk(f.at(x-.271f,-.507f,1.193f),f.x,up,.176f,milk,-4);
            disk(f.at(x-.268f,-.506f,1.201f),f.x,up,.137f,rgb(0xff951e),-4);
        }
        V center=f.at(1.899f,1.517f,2.466f);
        strut(center+up*.485f,center+up*1.121f,.059f,navy,-4);
        disk(center,f.x,up,.51f,navy,-4,48);
        disk(center+f.z*.021f,f.x,up,.463f,milk,-3,48);
        for(int i=0;i<12;i++){
            float t=tau*i/12;
            V d=f.x*std::sin(t)+up*std::cos(t);
            strut(center+d*.365f+f.z*.044f,center+d*.429f+f.z*.044f,.025f,navy,-4);
        }
        strut(center+f.z*.07f,center+f.z*.07f-f.x*.24f+up*.13f,.041f,navy,-4);
        strut(center+f.z*.094f,center+f.z*.094f+f.x*.187f+up*.277f,.025f,red,-4);
        disk(center+f.z*.124f,f.x,up,.057f,pine,-4);
        block(f,-7.499f,.31f,.629f,3.338f,1.629f,.142f,wood,-2,true);
        face(f,-9.114f,-5.884f,.366f,1.87f,.715f,cream,-3);
        for(int j=0;j<3;j++){
            V route=j==0?jade:j==1?red:sky;
            float y=1.612f-.465f*j;
            face(f,-8.911f,-6.1f,y-.025f,y+.025f,.731f,route,-4);
            for(int k=0;k<=6;k++){
                V p=f.at(-8.838f+.437f*k,y,.749f);
                disk(p,f.x,up,.078f,route,-4,12);
                disk(p+f.z*.009f,f.x,up,.049f,milk,-4,12);
                face(f,-8.911f+k*.437f,-8.768f+k*.437f,y-.147f,y-.121f,.737f,navy,-4);
            }
        }
    }
    V amberColor()const{return rgb(0xff951e);}
    void crossing(){
        Frame f(-.951f,10.44f,-1.568f);
        for(int j=0;j<12;j++)block(f,0,j*.383f,0,.177f,.383f,.172f,j%2?yellow:ink,-4);
        for(int j=0;j<2;j++){
            float y=2.833f+.692f*j;
            V p=f.at(0,y,.159f);
            disk(p,f.x,up,.325f,navy,-4,24);
            disk(p+f.z*.024f,f.x,up,.22f,j?pine:red,-9);
            disk(p+f.z*.038f,f.x,up,.179f,j?ink:red,j?0.f:1.f);
        }
        for(float s:{-1.f,1.f}){
            V p=f.at(0,4.43f,.324f+s*.083f);
            for(int i=-3;i<=3;i++){
                V d=f.x*(s*.176f)+up*.146f;
                strut(p+d*float(i),p+d*float(i+1),.144f,i%2?yellow:navy,-4);
            }
        }
        for(int i=0;i<13;i++){
            float x=i*.47f;
            block(f,x,1.178f,0,.465f,.141f,.132f,i%2?yellow:navy,-4);
        }
    }
    void blossomTree(float x,float z){
        V p{x,floorY,z};
        cone(p,.277f,.164f,2.471f,bark,-2,11);
        for(int j=0;j<9;j++){
            float a=tau*j/9;
            V q=p+polar(a,dice.range(1.174f,1.977f),dice.range(3.314f,4.926f));
            strut(p+up*(1.125f+.146f*j),q,.125f+.002f*j,bark,-2);
            for(int k=0;k<5;k++){
                V h=q+polar(a+k*1.51f,dice.range(.248f,.85f),dice.range(-.114f,.47f));
                V color=mix(rose,rgb(0xffe6e1),dice.range(.218f,.895f));
                puff(h,dice.range(.647f,1.143f),dice.range(.487f,.928f),dice.range(.682f,1.193f),color,-5,10);
                for(int l=0;l<13;l++){
                    V w=h+polar(l*.489f,1.005f,dice.range(-.673f,.413f));
                    float heading=l*1.171f+j*.49f+k*.223f;
                    V t=polar(heading,.138f,dice.range(-.075f,.16f));
                    tri(w-t,w+t,w+polar(heading+1.57f,.067f,.212f),mix(color,milk,dice.rate()),-5);
                }
            }
        }
    }
    void hillside(){
        for(float s:{-1.f,1.f}){
            V center{s*57.f,-1.46f,-5.f};
            puff(center,24.3f,7.435f,19.4f,green,-5,24);
            puff(center+V{s*20,-1.59f,1.3f},19.57f,14.918f,28.f,pine,-5,20);
            for(int k=0;k<27;k++){
                V p=center+polar(k*.732f,dice.range(10.31f,20.63f),dice.range(.16f,4.82f));
                float r=dice.range(.98f,3.98f);
                puff(p,r,r*1.101f,r*.977f,mix(green,jade,dice.rate()),-5,10);
            }
            for(int k=0;k<8;k++){
                Frame f(s*tau*.25f,32+.891f*k,-1.594f);
                float x=16.926f*s-k*4.501f*s,y=dice.range(2.729f,5.212f);
                block(f,x,0,0,3.937f,y,3.383f,k%2?cream:milk,-3);
                for(float side:{-1.f,1.f}){
                    quad(f.at(x+side*2.187f,y,1.889f),f.at(x,y+1.55f,1.889f),
                         f.at(x,y+1.55f,-1.896f),f.at(x+side*2.187f,y,-1.896f),k%2?red:pine,-6);
                    face(f,x+side*.922f-.614f,x+side*.922f+.614f,y-1.545f,y-.371f,1.715f,sky,-9);
                }
                tri(f.at(x-2.187f,y,1.889f),f.at(x+2.187f,y,1.889f),f.at(x,y+1.55f,1.889f),cream,-3);
            }
        }
    }

    void render(){
        blossomTree(-7.124f,-.756f);blossomTree(9.442f,-.82f);blossomTree(-17.981f,1.57f);blossomTree(18.277f,1.508f);
        coast();railbed();tram(2.184f);tram(15.517f);sign();canopy();
        kiosk();crossing();hillside();
        for(float x:{-9.212f,-6.902f,-4.632f,-2.412f,4.413f,6.651f,9.107f})
            blossoms({x,floorY,-2.173f},46);
    }
};
inline void draw(Mesh& mesh,const Options& options){Coast(mesh,options).render();}
} // namespace qscene::station
