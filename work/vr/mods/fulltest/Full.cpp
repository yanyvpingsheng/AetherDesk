#include "../Registry.h"
#include "../../Spatial.h"
#include <cstdio>

std::ofstream events;
namespace {
using Data=std::vector<unsigned char>;
namespace menu=deskmods::menu;
int tests=0;
#define CHECK(e) do{++tests;if(!(e))throw std::runtime_error("line "+std::to_string(__LINE__)+" failed " #e);}while(0)
void write(const fs::path& path,const std::string& data){
    std::ofstream out(path,std::ios::binary);out<<data;CHECK(out.flush());
}
std::string read(const fs::path& path){
    return qscene::data::read(path,16384,L"test fixture missing");
}
void png(const wchar_t* name,Data& pixels,int width=2048,int height=312){
    CHECK(pixels.size()==size_t(width)*height*4);
    Gdiplus::Bitmap bmp(width,height,width*4,PixelFormat32bppARGB,pixels.data());
    CLSID encoder={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
    CHECK(bmp.Save(name,&encoder,nullptr)==Gdiplus::Ok);
}
struct Harness {
    static constexpr int width=960,height=540;
    ComPtr<ID3D11Device> gpu;
    ComPtr<ID3D11DeviceContext> ctx;
    ComPtr<ID3D11Texture2D> eye,staging;
    ComPtr<ID3D11RenderTargetView> target;
    Spatial spatial;
    Control c;
    deskhot::UI ui;
    Battery battery; // deliberately never started
    deskmods::Registry registry;
    fs::path dir,root;
    void init(){
        auto cwd=fs::current_path();
        CHECK(cwd.filename()=="fulltest"&&cwd.parent_path().filename()=="mods");
        dir=cwd/("run-"+std::to_string(GetCurrentProcessId())+"-"+std::to_string(GetTickCount64()));
        CHECK(fs::create_directory(dir));
        root=dir/"plugins";
        fs::copy(cwd.parent_path()/"build"/"fixture",root,fs::copy_options::recursive);
        CHECK(read(root/"clock"/"enabled.txt")=="1"&&read(root/"focus"/"enabled.txt")=="1");
        CHECK(read(root/"fireflies"/"enabled.txt")=="0");
        events.open(dir/"trace.log");
        CHECK(SUCCEEDED(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_WARP,nullptr,0,nullptr,0,
            D3D11_SDK_VERSION,&gpu,nullptr,&ctx)));
        D3D11_TEXTURE2D_DESC td{};td.Width=width;td.Height=height;td.MipLevels=td.ArraySize=td.SampleDesc.Count=1;
        td.Format=DXGI_FORMAT_B8G8R8A8_UNORM_SRGB;td.BindFlags=D3D11_BIND_RENDER_TARGET;
        CHECK(SUCCEEDED(gpu->CreateTexture2D(&td,nullptr,&eye)));
        CHECK(SUCCEEDED(gpu->CreateRenderTargetView(eye.Get(),nullptr,&target)));
        td.BindFlags=0;td.Usage=D3D11_USAGE_STAGING;td.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
        CHECK(SUCCEEDED(gpu->CreateTexture2D(&td,nullptr,&staging)));
        spatial.init(gpu.Get());
        registry.start(root,gpu.Get());
    }
    void tick(){registry.update(c,{IQ,{}});}
    template<class F>bool wait(F ready){
        auto until=GetTickCount64()+5500;
        do{tick();if(ready())return true;Sleep(12);}while(GetTickCount64()<until);
        std::fprintf(stderr,"Timeout. %zu rows. %s\n",c.mods.rows.size(),qscene::data::utf8(c.warning).c_str());
        for(const auto& r:c.mods.rows)
            std::fprintf(stderr,"%s %d %s %s\n",qscene::data::utf8(r.name).c_str(),int(r.enabled),
                         qscene::data::utf8(r.status).c_str(),qscene::data::utf8(r.button).c_str());
        return false;
    }
    Data draw(int index=0,bool board=false){
        XrView v{XR_TYPE_VIEW};
        v.pose={IQ,{index?.032f:-.032f,0,0}};v.fov={-.80f,.80f,.49f,-.49f};
        const float black[]={0,0,0,1};ctx->ClearRenderTargetView(target.Get(),black);
        registry.draw(c,target.Get(),width,height,index,v);
        if(board){
            spatial.begin(target.Get(),width,height,v);
            spatial.draw(nullptr,Board{{IQ,{0,0,-1}},.96f,.63f},640,480,-1,-1,-1,-1,0,0);
            spatial.end();
        }
        ctx->CopyResource(staging.Get(),eye.Get());
        D3D11_MAPPED_SUBRESOURCE m{};
        CHECK(SUCCEEDED(ctx->Map(staging.Get(),0,D3D11_MAP_READ,0,&m)));
        Data p(size_t(width)*height*4);
        for(int i=0;i<height;++i)std::memcpy(p.data()+width*4*i,(unsigned char*)m.pData+i*m.RowPitch,width*4);
        ctx->Unmap(staging.Get(),0);
        for(size_t i=3;i<p.size();i+=4)if(p[i]!=255)throw std::runtime_error("alpha changed");
        return p;
    }
    Data panel(){
        Data p;ui.bar(c,p,battery,false,false,false);
        CHECK(!ui.fault&&p.size()==2048*312*4);return p;
    }
    int hit(menu::Box box){return c.toolbarHit(box.cx()/2048.f,box.cy()/312.f);}
    void click(int id){
        if(id>=32&&id<=34)CHECK(hit(menu::toggle(id-32))==id);
        if(id>=35&&id<=37)CHECK(hit(menu::action(id-35))==id);
        c.action(id);tick();
    }
    void run(){
        init();
        auto& rows=c.mods.rows;
        CHECK(wait([&]{return rows.size()==3;}));
        CHECK(rows[0].enabled&&rows[0].button==L"日期"&&rows[0].status.size()==8);
        CHECK(!rows[1].enabled&&rows[1].button.empty()&&rows[1].status.empty());
        CHECK(rows[2].enabled&&rows[2].status==L"专注 25:00"&&rows[2].button==L"开始");
        CHECK(rows[0].name==L"本地时钟"&&rows[1].name==L"萤火虫"&&rows[2].name==L"专注计时");
        auto black=draw();
        for(size_t i=0;i<black.size();i+=4)if(black[i]|black[i+1]|black[i+2])throw std::runtime_error("disabled draw");
        CHECK(c.toolbarHit((deskbar::modsX+deskbar::sizeX*.5f)/2048,100.f/312)==28);
        click(28);CHECK(c.mods.open&&hit(menu::action(1))==-1);
        auto initial=panel();png(L"initial.png",initial);
        click(37);CHECK(rows[2].button==L"暂停");
        click(35);CHECK(rows[0].button==L"时间"&&rows[0].status.find(L"月")!=std::wstring::npos);
        click(33);CHECK(wait([&]{return rows[1].enabled&&rows[1].button==L"更密";}));
        CHECK(read(root/"fireflies"/"enabled.txt")=="1");
        auto sparse=draw();CHECK(sparse!=black);
        click(36);CHECK(rows[1].button==L"更疏"&&c.warning.find(L"繁密")!=std::wstring::npos);
        CHECK(wait([&]{return rows[2].status!=L"专注 25:00";}));
        CHECK(rows[2].button==L"暂停"&&rows[0].button==L"时间");
        auto dense=draw();CHECK(dense!=black&&dense!=sparse&&dense!=draw(1));
        auto desk=draw(0,true);CHECK(desk!=dense&&desk[(height/2*width+width/2)*4]>10);
        png(L"fireflies.png",dense,width,height);
        click(35);CHECK(rows[0].button==L"日期");
        click(29);CHECK(!c.mods.open);
        auto main=panel();png(L"main.png",main);
        click(28);auto plugins=panel();CHECK(plugins!=initial&&plugins!=main);png(L"plugins.png",plugins);
        Data both;
        for(auto* view:{&main,&plugins})both.insert(both.end(),view->begin(),view->begin()+2048*208*4);
        png(L"menus.png",both,2048,416);
        puts("Signed modules: real registry, native menus, persistent timer, clock, fireflies + desktop passed");
        // A truncated signature in this disposable copy must leave its prior active instance running.
        auto folder=root/"fireflies";
        auto sig=folder/(read(folder/"current.txt")+".sig");
        auto backup=read(sig);
        write(sig,"not a signature");
        CHECK(wait([&]{return rows[1].status==L"保留旧版";}));
        CHECK(rows[1].button==L"更疏"&&rows[2].button==L"暂停"&&draw()!=black);
        click(36);CHECK(rows[1].button==L"更密");
        write(sig,backup);
        CHECK(wait([&]{return rows[1].status.empty()&&rows[1].button==L"更密";}));
        click(33);CHECK(wait([&]{return !rows[1].enabled;}));CHECK(draw()==black);
        CHECK(read(folder/"enabled.txt")=="0");
        click(37);CHECK(rows[2].button==L"继续");const auto paused=rows[2].status;
        click(32);CHECK(wait([&]{return !rows[0].enabled;}));CHECK(rows[2].status==paused);
        click(32);CHECK(wait([&]{return rows[0].enabled&&rows[0].button==L"日期";}));
        CHECK(rows[2].status==paused);
        click(35);CHECK(rows[0].button==L"时间");
        click(34);CHECK(wait([&]{return !rows[2].enabled;}));
        click(34);CHECK(wait([&]{return rows[2].button==L"开始";}));
        CHECK(rows[0].button==L"时间"&&rows[2].status==L"专注 25:00");
        puts("Bad signature preserved active instance; restore and all hot toggles passed");
        auto incoming=dir/"incoming",preset=root/"z_test";
        CHECK(fs::create_directory(incoming));
        write(incoming/"name.txt","月夜飘雪");write(incoming/"enabled.txt","1");
        write(incoming/"preset.ini","sky=3\nweather=2\ncity=1\nmodel=0\nseed=153\npack=冰蓝\n");
        fs::rename(incoming,preset);
        CHECK(wait([&]{return rows.size()==4;}));
        CHECK(rows[3].name==L"月夜飘雪"&&rows[3].button==L"应用");
        CHECK(hit(menu::next)==31);click(31);CHECK(c.mods.page==1&&hit(menu::previous)==30);
        click(35);CHECK(c.sceneDirty&&c.scene.sky==3&&c.scene.weather==2&&c.scene.city==1&&c.scene.seed==153);
        CHECK(c.scene.pack==L"冰蓝"&&!c.scene.model&&rows[0].button==L"时间");
        c.sceneDirty=false;write(preset/"preset.ini","sky=999\n");
        CHECK(wait([&]{return rows[3].status==L"保留旧版";}));
        click(35);CHECK(c.sceneDirty&&c.scene.sky==3&&c.scene.seed==153);
        write(preset/"preset.ini","sky=2\ncity=2\nweather=0\nseed=314\n");
        CHECK(wait([&]{return rows[3].status.empty();}));
        click(35);CHECK(c.scene.sky==2&&c.scene.city==2&&c.scene.weather==0&&c.scene.seed==314);
        click(30);CHECK(c.mods.page==0);click(31);CHECK(c.mods.page==1);
        fs::rename(preset,dir/"removed");
        CHECK(wait([&]{return rows.size()==3;}));CHECK(c.mods.page==0&&hit(menu::next)==-1);
        CHECK(rows[0].button==L"时间"&&rows[2].button==L"开始"&&draw()==black);
        click(29);CHECK(!c.mods.open);
        std::printf("PASS %d checks: signed DLLs, toolbar, WARP, state isolation, rejection, add/reload/remove presets\n",tests);
    }
};
}
int main(){
    Gdiplus::GdiplusStartupInput init;ULONG_PTR token=0;
    if(Gdiplus::GdiplusStartup(&token,&init,nullptr)!=Gdiplus::Ok)return 2;
    int result=0;
    try{Harness{}.run();}
    catch(const std::exception& e){puts(e.what());result=1;}
    catch(const qscene::data::Error& e){puts(qscene::data::utf8(e.text).c_str());result=1;}
    Gdiplus::GdiplusShutdown(token);return result;
}
