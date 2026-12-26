#include "../Renderer.h"
#include "../City.h"
#include "../../Bar.h"
#include <thread>
#include <cstdio>
using namespace qscene;
using Microsoft::WRL::ComPtr;
#define REQUIRE(v) if(!(v))throw std::runtime_error(#v)
using Pixels=std::vector<unsigned char>;
template<class T>void save(const wchar_t* path,T& p,int w,int h){
    Gdiplus::Bitmap bmp(w,h,w*4,PixelFormat32bppARGB,p.data());
    CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
    REQUIRE(bmp.Save(path,&png,nullptr)==Gdiplus::Ok);
}
struct Test{
    ComPtr<ID3D11Device>d;
    ComPtr<ID3D11DeviceContext>c;
    ComPtr<ID3D11Texture2D>color,staging;
    ComPtr<ID3D11RenderTargetView>rt;
    int w=0,h=0;
    Renderer renderer;
    XrView eye{};
    void image(int width,int height,bool gamma=false){
        w=width;h=height;
        D3D11_TEXTURE2D_DESC desc{};desc.Width=w;desc.Height=h;desc.MipLevels=desc.ArraySize=desc.SampleDesc.Count=1;
        desc.Format=gamma?DXGI_FORMAT_B8G8R8A8_UNORM_SRGB:DXGI_FORMAT_B8G8R8A8_UNORM;
        desc.BindFlags=D3D11_BIND_RENDER_TARGET;
        REQUIRE(SUCCEEDED(d->CreateTexture2D(&desc,nullptr,&color)));
        REQUIRE(SUCCEEDED(d->CreateRenderTargetView(color.Get(),nullptr,&rt)));
        desc.Usage=D3D11_USAGE_STAGING;desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;desc.BindFlags=0;
        REQUIRE(SUCCEEDED(d->CreateTexture2D(&desc,nullptr,&staging)));
        float vf=std::atan(.99f*h/w);
        eye.fov={-std::atan(.99f),std::atan(.99f),vf,-vf};
        eye.pose={IQ,{}};
    }
    Pixels frame(Options s,float seconds=7.25f){
        const float black[]{0,0,0,1};c->ClearRenderTargetView(rt.Get(),black);
        renderer.draw(rt.Get(),w,h,eye,s,seconds);
        c->CopyResource(staging.Get(),color.Get());
        D3D11_MAPPED_SUBRESOURCE map{};
        REQUIRE(SUCCEEDED(c->Map(staging.Get(),0,D3D11_MAP_READ,0,&map)));
        Pixels px(w*h*4);
        for(int i=0;i<h;++i)std::memcpy(px.data()+i*w*4,static_cast<unsigned char*>(map.pData)+i*map.RowPitch,w*4);
        c->Unmap(staging.Get(),0);
        for(size_t i=3;i<px.size();i+=4)REQUIRE(px[i]==255);
        return px;
    }
    // Optional offscreen timing at full Quest resolution. Submit one
    // stereo pair at a time so this never queues a burst of frames to VR.
    void timing(){
        REQUIRE(SUCCEEDED(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_HARDWARE,nullptr,0,nullptr,0,D3D11_SDK_VERSION,&d,nullptr,&c)));
        renderer.init(d.Get());image(2080,2096,true);
        D3D11_QUERY_DESC q{D3D11_QUERY_TIMESTAMP_DISJOINT,0};
        ComPtr<ID3D11Query> freq,a,b;
        REQUIRE(SUCCEEDED(d->CreateQuery(&q,&freq)));
        q.Query=D3D11_QUERY_TIMESTAMP;
        REQUIRE(SUCCEEDED(d->CreateQuery(&q,&a))&&SUCCEEDED(d->CreateQuery(&q,&b)));
        for(int i=1;i<=themeCount;i++){
            Options o;o.sky=defaultSky(Theme(i));o.seed=51;selectTheme(o,Theme(i));
            Mesh m;buildCity(m,o);renderer.upload(m);
            std::vector<double> times;
            for(int k=0;k<10;k++){
                c->Begin(freq.Get());c->End(a.Get());
                for(int side:{-1,1}){
                    eye.pose.position.x=side*.032f;
                    eye.pose.orientation=yaw(float(k%4)*1.57f);
                    renderer.draw(rt.Get(),w,h,eye,o,5.f);
                }
                c->End(b.Get());c->End(freq.Get());c->Flush();
                D3D11_QUERY_DATA_TIMESTAMP_DISJOINT clock{};
                int tries=0;
                while(c->GetData(freq.Get(),&clock,sizeof(clock),0)==S_FALSE){REQUIRE(++tries<2000);Sleep(1);}
                UINT64 start=0,end=0;
                if(k>=2&&!clock.Disjoint&&clock.Frequency&&c->GetData(a.Get(),&start,sizeof(start),0)==S_OK&&
                    c->GetData(b.Get(),&end,sizeof(end),0)==S_OK)times.push_back(1000.*(end-start)/clock.Frequency);
                Sleep(17);
            }
            REQUIRE(!times.empty());std::sort(times.begin(),times.end());
            printf("Theme %d : %zu triangles, 2080 x 2096 pair, median %.2f ms, peak %.2f ms (environment only)\n",i,m.size()/3,times[times.size()/2],times.back());
        }
    }
    void run(){
        REQUIRE(SUCCEEDED(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_WARP,nullptr,0,nullptr,0,D3D11_SDK_VERSION,&d,nullptr,&c)));
        renderer.init(d.Get());
        image(1024,576);
        const wchar_t* files[]={L"",L"day.png",L"dusk.png",L"night.png"};
        for(int i=1;i<=3;++i){
            Options s;s.sky=i;
            auto px=frame(s);save(files[i],px,w,h);
            s.city=2;s.weather=i==1?1:i==2?0:2;
            Mesh m;buildCity(m,s);renderer.upload(m);
            px=frame(s);
            auto file=L"city-"+std::wstring(files[i]);
            save(file.c_str(),px,w,h);
            std::printf("scene %d, %zu vertices\n",i,m.size());
        }
        image(320,208);
        Options s;auto blank=frame(s);s.weather=2;
        auto snow=frame(s);REQUIRE(blank!=snow);REQUIRE(snow!=frame(s,8.1f));
        REQUIRE(snow==frame(s));s.weather=1;REQUIRE(snow!=frame(s));REQUIRE(frame(s)!=frame(s,8.1f));
        s.weather=0;s.sky=2;s.city=2;auto sunset=frame(s);
        eye.pose.position.x=.063f;REQUIRE(sunset!=frame(s));
        eye.pose.position.x=0;Look look{};look.exposure=.5f;
        renderer.material(look,{},0,0);REQUIRE(sunset!=frame(s));
        look.exposure=1;look.texture=1;look.scale=.82f;
        Pixels mat(21*29*4,255);
        for(int i=0;i<21*29;++i)if((i%21/5+i/105)%2)mat[i*4+1]=mat[i*4+2]=10;
        renderer.material(look,mat,21,29);REQUIRE(sunset!=frame(s));
        std::thread worker([&]{
            Renderer other;other.init(d.Get());
            for(int i=0;i<5;++i){
                Mesh scene;buildCity(scene,s);
                renderer.upload(scene);
                renderer.material(look,mat,21,29);
            }
        });
        for(int i=0;i<5;++i)frame(s);
        worker.join();
        image(512,288,true);
        auto matPreview=frame(s);save(L"material.png",matPreview,w,h);
        puts("PASS WARP previews, alpha, motion, stereo, material, gamma, concurrent upload");
    }
};
int main(int argc,char** argv){
    Gdiplus::GdiplusStartupInput init;ULONG_PTR token=0;
    if(Gdiplus::GdiplusStartup(&token,&init,nullptr)!=Gdiplus::Ok)return 2;
    int result=0;
    try{if(argc==2&&std::string(argv[1])=="--timing")Test{}.timing();else Test{}.run();}catch(const std::exception& e){puts(e.what());result=1;}
    Gdiplus::GdiplusShutdown(token);return result;
}
