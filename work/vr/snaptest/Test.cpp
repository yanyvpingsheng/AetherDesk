#include "../Snap.h"
#include <vector>
#include <cstdio>
#include <stdexcept>
using Microsoft::WRL::ComPtr;
namespace fs=std::filesystem;
static void must(bool ok,const char* s){if(!ok)throw std::runtime_error(s);}
static std::wstring finish(Snap& snap,ID3D11DeviceContext* ctx){
    auto start=GetTickCount64();
    while(GetTickCount64()-start<9500){
        auto msg=snap.poll(ctx);
        if(!msg.empty()){
            must(!snap.busy()&&snap.poll(ctx).empty(),"completion reported twice");return msg;
        }
        must(snap.busy(),"lost work");
        Sleep(1);
    }
    throw std::runtime_error("timeout");
}
static void run(){
    ComPtr<ID3D11Device> d;
    ComPtr<ID3D11DeviceContext> ctx;
    must(SUCCEEDED(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_WARP,nullptr,D3D11_CREATE_DEVICE_BGRA_SUPPORT,
        nullptr,0,D3D11_SDK_VERSION,&d,nullptr,&ctx)),"WARP");
    const auto dir=fs::current_path()/L"像素测试";
    constexpr UINT w=37,h=23;
    Snap s;
    auto err=[&](){must(finish(s,ctx.Get()).find(L"截图失败")==0,"expected error");};
    must(!s.request(ctx.Get(),nullptr,dir,L"bad"),"null source");err();
    ComPtr<ID3D11Texture2D> t;
    int count=0;
    for(auto format:{DXGI_FORMAT_B8G8R8A8_UNORM,DXGI_FORMAT_B8G8R8A8_UNORM_SRGB,DXGI_FORMAT_B8G8R8A8_TYPELESS,
            DXGI_FORMAT_R8G8B8A8_UNORM,DXGI_FORMAT_R8G8B8A8_UNORM_SRGB,DXGI_FORMAT_R8G8B8A8_TYPELESS,
            DXGI_FORMAT_B8G8R8X8_UNORM,DXGI_FORMAT_B8G8R8X8_UNORM_SRGB,DXGI_FORMAT_B8G8R8X8_TYPELESS}){
        bool rgba=format==DXGI_FORMAT_R8G8B8A8_UNORM||format==DXGI_FORMAT_R8G8B8A8_UNORM_SRGB||format==DXGI_FORMAT_R8G8B8A8_TYPELESS;
        unsigned char px[w*h*4]{};
        for(UINT y=0;y<h;++y)for(UINT x=0;x<w;++x){
            auto p=px+(y*w+x)*4;
            p[rgba?0:2]=BYTE(5*x);p[1]=BYTE(7*y);p[rgba?2:0]=BYTE(x+y);p[3]=BYTE(y);
        }
        D3D11_TEXTURE2D_DESC td{};td.Width=w;td.Height=h;td.ArraySize=td.MipLevels=td.SampleDesc.Count=1;
        td.Format=format;td.BindFlags=D3D11_BIND_SHADER_RESOURCE;
        D3D11_SUBRESOURCE_DATA data{px,w*4,0};
        must(SUCCEEDED(d->CreateTexture2D(&td,&data,t.ReleaseAndGetAddressOf())),"source");
        for(UINT crop:{0u,11u,36u}){
            must(s.request(ctx.Get(),t.Get(),dir,L"测试/截图:*",crop),"request");must(s.busy(),"occupied");
            must(!s.request(ctx.Get(),t.Get(),dir,L"duplicate"),"duplicate request");
            auto msg=finish(s,ctx.Get());must(msg.find(L"测试_截图__.png")!=std::wstring::npos,"sanitized name");
            const auto file=dir/msg;
            {
                Gdiplus::Bitmap image(file.c_str());
                must(image.GetWidth()==w-crop&&image.GetHeight()==h,"dimensions");
                for(UINT y=0;y<h;++y)for(UINT x=crop;x<w;++x){
                    Gdiplus::Color c;
                    must(image.GetPixel(x-crop,y,&c)==Gdiplus::Ok,"read");
                    must(c.GetAlpha()==255&&c.GetGreen()==7*y&&c.GetRed()==5*x&&c.GetBlue()==x+y,"channel or crop");
                    ++count;
                }
            }
            fs::remove(file);
        }
    }
    for(int crop:{-1,int(w)}){must(!s.request(ctx.Get(),t.Get(),dir,L"",crop),"crop accept");err();}
    must(s.request(ctx.Get(),t.Get(),fs::current_path()/L"Test.cpp",L"bad"),"disk command");err();
    {
        Snap end;
        must(end.request(ctx.Get(),t.Get(),dir,L"收尾"),"shutdown request");
        t.Reset();ctx->Flush();Sleep(20);must(end.poll(ctx.Get()).empty(),"worker dispatch");
    }
    bool joined=false;
    for(const auto& i:fs::directory_iterator(dir))if(i.path().filename().wstring().find(L"_收尾.png")!=std::wstring::npos){
        joined=true;fs::remove(i.path());
    }
    must(joined,"destructor wait");
    std::printf("%d pixels, 9 texture formats x 3 crops, failure + shutdown OK\n",count);
}
int main(){
    Gdiplus::GdiplusStartupInput init;ULONG_PTR token=0;
    if(Gdiplus::GdiplusStartup(&token,&init,nullptr)!=Gdiplus::Ok)return 2;
    int error=0;
    try{run();}catch(const std::exception& e){puts(e.what());error=1;}
    Gdiplus::GdiplusShutdown(token);
    return error;
}
