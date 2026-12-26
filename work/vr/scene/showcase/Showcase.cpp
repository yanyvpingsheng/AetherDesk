#include "../Renderer.h"
#include "../City.h"
#include "../Obj.h"
#include "../Files.h"
#include "../../Bar.h"
#include <cstdio>
using namespace qscene;
using Microsoft::WRL::ComPtr;
using Pixels=std::vector<unsigned char>;
#define CHECK(v) if(!(v))throw std::runtime_error(#v)
void save(const wchar_t* path,Pixels& p,int w,int h){
    Gdiplus::Bitmap bmp(w,h,w*4,PixelFormat32bppARGB,p.data());
    CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
    CHECK(bmp.Save(path,&png,nullptr)==Gdiplus::Ok);
}
struct Showcase {
    ComPtr<ID3D11Device>d;
    ComPtr<ID3D11DeviceContext>c;
    Renderer renderer;
    std::string obj=data::read("../sample.obj",12*1024*1024,L"模型文件缺失");
    Showcase(){
        CHECK(SUCCEEDED(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_WARP,nullptr,0,nullptr,0,D3D11_SDK_VERSION,&d,nullptr,&c)));
        renderer.init(d.Get());
    }
    Pixels capture(int w,int h,Options o,V origin,Q turn,float tangent,float time){
        Mesh m;buildCity(m,o);
        if(o.model){CHECK(importObj(m,obj,o));}
        renderer.upload(m);
        Look look;Pixels rgba;unsigned tw=0,th=0;
        if(!o.pack.empty()){
            auto base=fs::path("../assets/packs")/o.pack;
            look=data::parseLook(data::read(base/"look.ini",16384,L"缺少光影包"));
            if(look.texture>0){
                auto png=data::read(base/"tile.png",16*1024*1024,L"缺少材质");
                CHECK(data::decode(png,rgba,tw,th));
            }
        }
        renderer.material(look,rgba,tw,th);
        auto f=std::atan(tangent),vf=std::atan(tangent*h/w);
        XrView eye{};eye.fov={-f,f,vf,-vf};eye.pose={turn,origin};
        ComPtr<ID3D11Texture2D>color,staging;
        ComPtr<ID3D11RenderTargetView>rt;
        D3D11_TEXTURE2D_DESC desc{};desc.Width=w;desc.Height=h;desc.MipLevels=desc.ArraySize=desc.SampleDesc.Count=1;
        desc.Format=DXGI_FORMAT_B8G8R8A8_UNORM_SRGB;
        desc.BindFlags=D3D11_BIND_RENDER_TARGET;
        CHECK(SUCCEEDED(d->CreateTexture2D(&desc,nullptr,&color)));
        CHECK(SUCCEEDED(d->CreateRenderTargetView(color.Get(),nullptr,&rt)));
        desc.Usage=D3D11_USAGE_STAGING;desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;desc.BindFlags=0;
        CHECK(SUCCEEDED(d->CreateTexture2D(&desc,nullptr,&staging)));
        renderer.draw(rt.Get(),w,h,eye,o,time);
        c->CopyResource(staging.Get(),color.Get());
        D3D11_MAPPED_SUBRESOURCE map{};
        CHECK(SUCCEEDED(c->Map(staging.Get(),0,D3D11_MAP_READ,0,&map)));
        Pixels px(w*h*4);
        for(int i=0;i<h;++i)std::memcpy(px.data()+i*w*4,static_cast<unsigned char*>(map.pData)+i*map.RowPitch,w*4);
        c->Unmap(staging.Get(),0);
        for(size_t i=3;i<px.size();i+=4)CHECK(px[i]==255);
        return px;
    }
    void study(){
        constexpr int w=600,h=337;
        Pixels board(w*h*4*8);
        for(int j=0;j<8;++j){
            Options o;o.city=2;o.sky=2;o.model=true;
            o.seed=std::array<unsigned,8>{42,25,384,1,90,480,55,804}[j];
            o.x=(j%2)?-.54f:-.87f;o.y=2.61f;o.z=-5.1f;o.angle=(j%2)?-8.f:11.f;o.size=2.76f;
            if(j%4<2)o.pack=L"暖金";
            auto p=capture(w,h,o,{0,1.8f,0},mul(yaw(-.138f),pitch(.096f)),.851f,7.25f);
            for(int y=0;y<h;++y)
                std::memcpy(board.data()+((y+j/2*h)*2+j%2)*w*4,p.data()+y*w*4,w*4);
        }
        save(L"study.png",board,w*2,h*4);
    }
    void themes(int factor,int first,int last){
        for(int i=first;i<=last;i++){
            Options o;o.seed=51;
            selectTheme(o,Theme(i));o.sky=defaultSky(Theme(i));
            for(int j=0;j<(factor==1?2:6);++j){
                int w=factor==1?1080:1600,h=w*9/16;
                const float angles[]={0,-.87f,1.59f,3.15f,-.2f,.23f};
                const float elevation[]={.08f,.055f,0,.09f,.94f,-.78f};
                auto p=capture(w,h,o,{0,0,0},mul(yaw(angles[j]),pitch(elevation[j])),1.035f,5.f);
                auto path=L"theme-"+std::to_wstring(i)+L"-"+std::to_wstring(j)+L".png";
                save(path.c_str(),p,w,h);
                wprintf(L"%s\n",path.c_str());fflush(stdout);
            }
        }
    }
    void hero(int factor){
        int w=1280*factor,h=720*factor;
        Options o;o.city=2;o.sky=2;o.model=true;o.seed=384;o.pack=L"暖金";
        o.x=-1.015f;o.y=2.75f;o.z=-5.1f;o.angle=12;o.size=2.65f;
        auto p=capture(w,h,o,{0,1.8f,0},mul(yaw(-.138f),pitch(.096f)),.871f,7.25f);
        save(factor==1?L"proof.png":L"Sunset.png",p,w,h);
    }
    void triptych(int factor){
        const int tileWidth=375*factor,tileHeight=566*factor,bar=55*factor,gap=5*factor;
        const int w=tileWidth*3+gap*2,h=tileHeight+bar;
        const wchar_t* packs[]={L"暖金",L"冰蓝",L"像素"};
        const unsigned swatch[]={0xf6c687,0x93dff7,0x8de4b9};
        Pixels board(size_t(w)*h*4);
        {
            Gdiplus::Bitmap canvas(w,h,w*4,PixelFormat32bppARGB,board.data());
            Gdiplus::Graphics g(&canvas);deskbar::prepare(g);g.Clear(deskbar::color(0x0d1929));
            for(int i=0;i<3;++i){
                float x=float(i*(tileWidth+gap))+tileWidth*.5f;
                deskbar::text(g,packs[i],x,bar*.49f,22.f*factor,swatch[i],true,170.f*factor);
            }
        }
        Options o;o.city=2;o.sky=1;o.model=true;o.seed=384;
        o.x=.40f;o.y=2.71f;o.z=-4.1f;o.angle=-17;o.size=2.70f;
        for(int i=0;i<3;++i){
            o.pack=packs[i];
            auto p=capture(tileWidth,tileHeight,o,{-1.5f,2.60f,0},mul(yaw(-.401f),pitch(.029f)),.350f,7.25f);
            for(int row=0;row<tileHeight;++row)
                std::memcpy(board.data()+((row+bar)*w+i*(tileWidth+gap))*4,p.data()+row*tileWidth*4,tileWidth*4);
        }
        save(factor==1?L"proof-packs.png":L"Packs.png",board,w,h);
    }
};
int main(int argc,char** argv){
    if(FAILED(CoInitializeEx(nullptr,COINIT_MULTITHREADED)))return 1;
    Gdiplus::GdiplusStartupInput init;ULONG_PTR token=0;
    if(Gdiplus::GdiplusStartup(&token,&init,nullptr)!=Gdiplus::Ok)return 2;
    int result=0;
    try{Showcase studio;
        if(argc>1 && !strncmp(argv[1],"themes",6))studio.themes(!strcmp(argv[1],"themes-full")?2:1,argc>2?atoi(argv[2]):1,argc>3?atoi(argv[3]):themeCount);
        else {if(argc>1)studio.study();studio.hero(argc>1?1:2);studio.triptych(argc>1?1:2);}
    }
    catch(const std::exception& e){puts(e.what());result=1;}
    catch(const data::Error& e){puts(data::utf8(e.text).c_str());result=1;}
    Gdiplus::GdiplusShutdown(token);CoUninitialize();return result;
}
