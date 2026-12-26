#include "../Panel.h"
#include "../../Spatial.h"
#include "../Mobile.h"
#include <wrl/client.h>
#include <cstdio>
#include <filesystem>
#pragma comment(lib,"d3d11.lib")
using Microsoft::WRL::ComPtr;
std::ofstream events;
// The real panel renderer, layout and texture. Count passing fragments without
// reading any pixel values, capturing desktops or starting an OpenXR session.
static bool visible(Runtime& rt,Feeds& feeds){
    auto& layout=feeds.input.layout;
    if(!layout.mobileShown||!feeds.tex[MobilePanel])return false;
    auto pos=layout.board(MobilePanel).pose.position;
    auto gaze=facing(pos);
    std::printf("Panel center %.1f degrees right, center pick %s\n",atan2(pos.x,-pos.z)*180/PI,
      layout.pick({gaze,{}}).panel==MobilePanel?"OK":"miss");
    if(layout.pick({gaze,{}}).panel!=MobilePanel)return false;
    Spatial renderer;renderer.init(rt.gpu.Get());
    D3D11_TEXTURE2D_DESC d{};d.Width=d.Height=800;d.Format=DXGI_FORMAT_B8G8R8A8_UNORM;
    d.SampleDesc.Count=d.MipLevels=d.ArraySize=1;d.BindFlags=D3D11_BIND_RENDER_TARGET;
    ComPtr<ID3D11Texture2D> texture;ComPtr<ID3D11RenderTargetView> eye;
    checkhr(rt.gpu->CreateTexture2D(&d,nullptr,&texture),"create texture");
    checkhr(rt.gpu->CreateRenderTargetView(texture.Get(),nullptr,&eye),"create RTV");
    for(int side=0;side<2;++side){
        XrView v{XR_TYPE_VIEW};v.pose={gaze,rot(gaze,{side?.032f:-.032f,0,0})};v.fov={-.80f,.80f,.80f,-.80f};
        auto count=[&](bool full){
            D3D11_QUERY_DESC q{D3D11_QUERY_OCCLUSION,0};ComPtr<ID3D11Query> query;
            checkhr(rt.gpu->CreateQuery(&q,&query),"occlusion query");
            renderer.begin(eye.Get(),d.Width,d.Height,v);
            for(int i=0;i<layout.visibleCount();i++){
                int id=layout.visibleId(i);
                if(!full&&id!=MobilePanel)continue;
                if(id==MobilePanel)rt.ctx->Begin(query.Get());
                renderer.draw(feeds.tex[id],layout.board(id),id==MobilePanel?feeds.input.sw[id]:1280,
                              id==MobilePanel?feeds.input.sh[id]:720,-1,-1,-1,-1,0,0);
                if(id==MobilePanel)rt.ctx->End(query.Get());
            }
            renderer.end();rt.ctx->Flush();
            UINT64 samples=0;auto until=GetTickCount64()+2000;
            for(;;){
                auto hr=rt.ctx->GetData(query.Get(),&samples,sizeof(samples),0);
                checkhr(hr,"visibility");if(hr==S_OK)return samples;
                if(GetTickCount64()>=until)return UINT64(0);Sleep(2);
            }
        };
        auto alone=count(false),composite=count(true);
        std::printf("Eye %d mobile samples, in layout / alone = %llu / %llu\n",side,composite,alone);
        if(!alone||!composite)return false;
    }
    return true;
}
// Only test a user-confirmed target. No interaction or image storage.
int wmain(int argc,wchar_t** argv){
    if(argc!=2)return 1;
    auto root=std::filesystem::absolute(argv[1]).lexically_normal();
    auto file=root/L"Link工具"/L"VR"/L"mobile.txt";
    if(!std::filesystem::is_regular_file(file))return 2;
    Runtime rt;Control c;Feeds feeds(rt,c);
    std::vector<int> ids;
    for(auto& s:Screen::scan()){
        ids.push_back(s.id);
        c.layout.aspect(s.id,s.area.right-s.area.left,s.area.bottom-s.area.top);
    }
    c.layout.topology(ids);
    if(!c.layout.load(root/L"Link工具"/L"VR"/(L"layout-"+std::to_wstring(ids.size())+L".txt")))return 7;
    if(FAILED(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_WARP,nullptr,D3D11_CREATE_DEVICE_BGRA_SUPPORT,nullptr,0,
        D3D11_SDK_VERSION,&rt.gpu,nullptr,&rt.ctx)))return 3;
    Mobile mobile;PersonalPanel<Mobile> panel(mobile,feeds);mobile.start(rt.gpu.Get(),root.native());
    auto end=GetTickCount64()+18000;
    std::string current;
    do{
        if(!std::filesystem::is_regular_file(file))return 5;
        panel.update();auto* v=feeds.tex[MobilePanel];
        if(v&&mobile.width()>0&&mobile.height()>0){
            std::printf("Authenticated phone video received and decoded %dx%d. No input sent.\n",mobile.width(),mobile.height());
            return visible(rt,feeds)?0:6;
        }
        auto error=mobile.error();
        if(!error.empty()&&current!=error){current=error;std::printf("%s\n",error.c_str());}
        Sleep(40);
    }while(GetTickCount64()<end);
    return 4;
}
