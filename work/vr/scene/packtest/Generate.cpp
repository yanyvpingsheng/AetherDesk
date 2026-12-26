#include "../Files.h"
#include <objidl.h>
#ifdef NOMINMAX
namespace Gdiplus {using std::min;using std::max;}
#endif
#include <gdiplus.h>
#include <stdexcept>
#include <cmath>
#include <cstdio>
using std::abs;
using std::min;
using std::max;
using std::floor;
using std::sqrt;
using std::exp;
using Color=unsigned;
static Color rgb(double r,double g,double b){
    auto channel=[](double x){return unsigned(std::clamp(x+.5,0.,255.));};
    return 0xff000000|(channel(r)<<16)|(channel(g)<<8)|channel(b);
}
static int wrap(int x,int n){return (x%n+n)%n;}
static double frac(double x){return x-floor(x);}
static double mix(double a,double b,double s){return a+(b-a)*s;}
static double smooth(double t){return t*t*(3.-2.*t);}
static double grain(int x,int y,unsigned seed){
    unsigned k=unsigned(x)*0x9e3779b9u+unsigned(y)*0x1234567u+seed;
    k^=k>>16;k*=0x7feb352du;k^=k>>15;k*=0x846ca68bu;k^=k>>16;
    return k/2147483648.-1.;
}
// Interpolating on a torus makes the value and slope continuous on both axes.
static double noise(double u,double v,int nx,int ny,unsigned seed){
    double a=frac(u)*nx,b=frac(v)*ny;
    int x=int(a),y=int(b);
    auto sample=[&](int i,int j){return grain(i%nx,j%ny,seed);};
    auto row=[&](int j){return mix(sample(x,j),sample(x+1,j),smooth(frac(a)));};
    return mix(row(y),row(y+1),smooth(frac(b)));
}
static double sq(double x){return x*x;}
static double ramp(double l,double h,double x){return smooth(std::clamp((x-l)/(h-l),0.,1.));}

// Travertine slabs. Off-grid joints allow the dominant mineral veins to carry
// across tile boundaries. Bevels, grains and tiny pockets share no baked light.
static Color stone(int i,int j){
    int x=wrap(i+21,256),y=wrap(j+31,256),row=y/64;
    x=(x+64*(row%2))%256;
    int slab=x/128;double xx=x%128+.5,yy=y%64+.5;
    double u=(i+.5)/256.,v=(j+.5)/256.;
    double slow=noise(u,v,4,3,172);
    double sway=noise(u,v,6,6,520)+.23*noise(u,v,18,15,620);
    double h=v+.054*slow+.022*sway+.002*noise(u,v,48,54,13);
    double band=noise(u,h,4,20,630);
    double pores=noise(u,h,74,137,412);
    double chip=grain(i&255,j&255,624);
    double mineral=10*band+5*slow+6*noise(u,h,14,57,631)+7*noise(u,h,34,100,66);
    double vein=exp(-sq((noise(u,h,5,18,140)-.14)*13));
    double a=129+10*grain(slab,row,111)+mineral-11*vein+9*chip;
    a-=30*ramp(.47,.85,pores)*ramp(-.32,.45,band);
    a+=11*ramp(.33,.70,noise(u,h,91,122,52));
    double bevel=min(min(xx,128-xx),min(yy,64-yy))+.35*chip;
    if(bevel<.86)a=78+7*chip;
    else {
        double shine=xx<3.2||yy<3.2?23:-21;
        a+=shine*(1-ramp(1.3,3.5,bevel));
    }
    return rgb(a+7+2*band,a+1,a-9-4*band-6*vein);
}

// Brushed steel panels, cut across the corners. Two inset pins, recessed
// vent cuts and narrow blue enamel inlays repeat at the panel pitch.
static Color metal(int i,int j){
    double u=(i+.5)/256.,v=(j+.5)/256.;
    int x=wrap(i+46,256),y=wrap(j+34,256),row=y/128;
    double a=(x+128*row)%256+.5,b=y%128+.5;
    if(row){a=256-a;b=128-b;}
    const double brush=10*noise(u,v,7,256,111)+4*noise(u,v,24,256,112)+3*grain(i&255,j&255,138);
    double p=126+brush+4*noise(u,v,3,6,141)+5*cos(6.28318531*(u+v))+7*exp(-sq((a+1.8*b-165)/54));
    double dx=min(a,256-a),dy=min(b,128-b);
    double d=min({dx,dy,(dx+dy-16)*.707107});
    if(d<1.2)p=65+brush*.15;
    else if(d<3.6)p+=a<4||b<4?24:-20;
    bool slot=(a>26&&a<196&&abs(b-109)<2.2 && a+b>135&&a+b<303);
    double cyan=0;
    if(slot){p=75;cyan=1-ramp(.55,2.,abs(b-109));}
    if(a>22&&a<58&&b>99&&b<106&&a+b>132&&a+b<155){
        p=108+brush*.5;cyan=.37;
    }
    if(a>185&&a<240&&b>=100&&b<114){
        double t=a+.56*(b-100);
        for(int k=0;k<3;k++){
            double delta=t-206-11*k;
            if(abs(delta)<3.4)p=delta<-1.9?153:81+brush*.2;
        }
    }
    double pin=sqrt(sq(dx-20)+sq(b-17));
    if(pin<5.1)p=pin>4.25?156:pin>3.2?76:pin>1.9?120:90;
    if(a>=61&&a<195&&b<7)p+=b<4?-21:13;
    return rgb(p-9-24*cyan,p+2+67*cyan,p+10+104*cyan);
}

// A 64-cell atlas. Each pixel cell is constant to preserve the stepped cuts.
static Color brick(int i,int j){
    int x=wrap(i,128)/2,y=wrap(j,128)/2;
    int v=(y+3)%64,row=v/8,u=(x+6+8*(row%2))%64,col=u/16;
    int a=u%16,b=v%8;
    double seed=grain(col,row,1111);
    double s=grain(u,v,1010);
    double p=133+16*seed+6*s;
    bool corner=(a==1||a==15)&&(b==1||b==7)&&s>-.3;
    if(a==0||b==0||corner)return rgb(72+s*8,81+s*8,96+s*8);
    bool shelf=a>2&&a<14&&b>2&&b<6;
    if(b==1||a==1)p+=22;
    else if(b==7||a==15)p-=22;
    else if(shelf){
        if(grain(u/2,v/2,77)>.51)p+=13;
        if(grain(u/3,v,91)<-.45)p-=10;
        if(s>.82)p+=10;
    }
    if((b==1||b==7)&&s<-.62)p-=14;
    double tint=grain(col,row,1024);
    return rgb(p+5+9*tint,p+2+2*seed,p-3-7*tint);
}
struct Pack {
    const wchar_t* name;
    int dim;
    Color (*sample)(int,int);
    double values[12];
};
static const Pack packs[]={
    {L"暖金",256,stone,{1.04,.98,1.06,.85,1.075,1.00,.91,1.10,1.15,1.08,.78,.46}},
    {L"冰蓝",256,metal,{.99,1.02,.82,1.19,.84,1.02,1.14,1.18,.92,1.29,.84,.51}},
    {L"像素",128,brick,{1.04,1.06,1.14,.62,1.00,1.025,1.03,.90,1.10,.58,.95,.40}}
};
static const char* fields[]={"exposure","contrast","saturation","fog","red","green","blue","glow","sunlight","reflection","texture","scale"};
static void require(bool ok){if(!ok)throw std::runtime_error("Texture verification failed");}
static void writeImage(const fs::path& path,int w,int h,std::vector<unsigned>& buf){
    Gdiplus::Bitmap result(w,h,4*w,PixelFormat32bppARGB,reinterpret_cast<BYTE*>(buf.data()));
    CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
    require(result.Save(path.c_str(),&png,nullptr)==Gdiplus::Ok);
}
static void make(){
    std::vector<unsigned> preview(3*512*512);
    int index=0;
    for(const auto& p:packs){
        int n=p.dim;
        fs::path base=fs::path(L"../assets/packs")/p.name;
        fs::create_directories(base);
        std::ofstream ini(base/L"look.ini",std::ios::binary);
        ini.imbue(std::locale::classic());
        for(int i=0;i<12;i++)ini<<fields[i]<<"="<<p.values[i]<<"\n";
        ini.close();
        auto look=qscene::data::parseLook(qscene::data::read(base/L"look.ini",4096,L"ini"));
        require(look.texture>0&&look.scale>0);
        std::vector<unsigned> data(n*n);
        for(int y=0;y<n;y++)for(int x=0;x<n;x++){
            unsigned c=p.sample(x,y);
            require(c==p.sample(x-n,y)&&c==p.sample(x,y+n));
            data[x+y*n]=c;
        }
        writeImage(base/L"tile.png",n,n,data);
        std::string bytes=qscene::data::read(base/L"tile.png",1<<20,L"png");
        std::vector<unsigned char> raw;
        unsigned w=0,h=0;require(qscene::data::decode(bytes,raw,w,h));
        require(w==n&&h==n);
        double sum[3]={};
        for(int i=0;i<n*n;i++){
            require(raw[i*4+3]==255);
            for(int k=0;k<3;k++){
                require(((data[i]>>(16-k*8))&255)==raw[i*4+k]);
                sum[k]+=raw[i*4+k];
            }
        }
        for(int j=0;j<512;j++)for(int i=0;i<512;i++){
            int x=(i*n/256)%n,y=(j*n/256)%n;
            preview[j*1536+i+512*index]=data[y*n+x];
        }
        printf("%d: %d x %d, RGB mean %.1f %.1f %.1f, %zu bytes, seamless, WIC + parseLook OK\n",
            ++index,n,n,sum[0]/(n*n),sum[1]/(n*n),sum[2]/(n*n),bytes.size());
    }
    writeImage(L"preview.png",1536,512,preview);
}
int main(){
    require(SUCCEEDED(CoInitializeEx(nullptr,COINIT_MULTITHREADED)));
    ULONG_PTR token{};Gdiplus::GdiplusStartupInput init;
    require(Gdiplus::GdiplusStartup(&token,&init,nullptr)==Gdiplus::Ok);
    make();
    Gdiplus::GdiplusShutdown(token);
    CoUninitialize();
}
