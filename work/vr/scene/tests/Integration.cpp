#include "../World.h"
#include "../../mobile/Panel.h"
#include "../../Spatial.h"
#include <stdexcept>
#include <cstdio>
std::ofstream events;
using namespace qscene;
static int count=0;
#define TEST(cond) do{count++;if(!(cond))throw std::runtime_error("test failed at "+std::to_string(__LINE__)+": " #cond);}while(0)
struct Touch {
    int press=0,moveCount=0,upCount=0,cancelCount=0,wheel=0;
    float x=0,y=0;
    bool down(float u,float v){x=u;y=v;press++;return true;}
    void move(float u,float v){x=u;y=v;moveCount++;}
    void up(){upCount++;}
    void cancel(){cancelCount++;}
    void scroll(float,float,int delta){wheel+=delta;}
};
struct GPU {
    static constexpr int w=544,h=320;
    Runtime rt;
    ComPtr<ID3D11Texture2D> texture,readback;
    ComPtr<ID3D11RenderTargetView> target;
    ComPtr<ID3D11ShaderResourceView> view;
    GPU(){
        TEST(SUCCEEDED(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_WARP,nullptr,D3D11_CREATE_DEVICE_BGRA_SUPPORT,
          nullptr,0,D3D11_SDK_VERSION,&rt.gpu,nullptr,&rt.ctx)));
        D3D11_TEXTURE2D_DESC d{};d.Width=w;d.Height=h;d.Format=DXGI_FORMAT_B8G8R8A8_UNORM;
        d.SampleDesc.Count=d.MipLevels=d.ArraySize=1;d.BindFlags=D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE;
        TEST(SUCCEEDED(rt.gpu->CreateTexture2D(&d,nullptr,&texture)));
        TEST(SUCCEEDED(rt.gpu->CreateRenderTargetView(texture.Get(),nullptr,&target)));
        TEST(SUCCEEDED(rt.gpu->CreateShaderResourceView(texture.Get(),nullptr,&view)));
        d.Usage=D3D11_USAGE_STAGING;d.CPUAccessFlags=D3D11_CPU_ACCESS_READ;d.BindFlags=0;
        TEST(SUCCEEDED(rt.gpu->CreateTexture2D(&d,nullptr,&readback)));
    }
    std::vector<unsigned> render(World& world,Control& c,int eye,bool panel=false){
        XrView v{XR_TYPE_VIEW};v.pose={IQ,{eye?.032f:-.032f,0,0}};v.fov={-.84f,.84f,.555f,-.555f};
        const float empty[]{0,0,0,1};rt.ctx->ClearRenderTargetView(target.Get(),empty);
        TEST(world.draw(c,target.Get(),w,h,eye,v));
        if(panel){
            Spatial desktop;desktop.init(rt.gpu.Get());desktop.begin(target.Get(),w,h,v);
            desktop.draw(nullptr,Board{{IQ,{0,0,-1.0f}},.9f,.6f},640,480,-1,-1,-1,-1,0,0);
            desktop.end();
        }
        rt.ctx->CopyResource(readback.Get(),texture.Get());
        D3D11_MAPPED_SUBRESOURCE m{};TEST(SUCCEEDED(rt.ctx->Map(readback.Get(),0,D3D11_MAP_READ,0,&m)));
        std::vector<unsigned> pixels(w*h);
        for(int i=0;i<h;i++)memcpy(pixels.data()+i*w,(unsigned char*)m.pData+i*m.RowPitch,w*4);
        rt.ctx->Unmap(readback.Get(),0);
        TEST(std::count_if(pixels.begin(),pixels.end(),[](unsigned k){return k&0xFFFFFF;})>pixels.size()/2);
        return pixels;
    }
};
void mobile(GPU& gpu,Feeds& f,const fs::path& path){
    auto& c=f.input;auto& l=c.layout;
    Touch mock;PersonalPanel<Touch> p(mock,f);
    l.topology({3,0});
    TEST(l.visibleCount()==4);
    p.bind(gpu.view.Get(),540,1200);
    TEST(l.visibleCount()==5&&l.visibleId(4)==MobilePanel&&l.mobileShown);
    TEST(std::abs(l.ratios[MobilePanel]-.45f)<.0001);
    auto& s=gpu.rt.hands.right;
    s.tracked=true;
    auto frame=[&]{f.ui.advance(c,{IQ,{}},gpu.rt.hands,.025f);};
    auto aim=[&](float u,float v){
        auto b=l.board(MobilePanel);
        s.aim={facing(b.pose.position+rot(b.pose.orientation,{(u-.5f)*b.w,(.5f-v)*b.h,0})),{}};
        for(int i=0;i<15;i++)frame();
    };
    aim(.45f,.53f);
    TEST(c.finger[1].hit.panel==MobilePanel);
    s.trigger=1;frame();TEST(mock.press==1&&c.down==MobilePanel&&std::abs(mock.x-.45f)<.002f);
    aim(.48f,.19f);s.trigger=0;frame();TEST(mock.moveCount>0&&std::abs(mock.y-.19f)<.002f&&mock.upCount==1);
    s.stickY=1;frame();s.stickY=0;frame();TEST(mock.wheel==120);
    aim(.52f,.55f);s.trigger=1;frame();p.bind(gpu.view.Get(),1200,540);TEST(mock.cancelCount==1&&c.down==-1);
    s.trigger=0;frame();TEST(l.board(MobilePanel).w>l.board(MobilePanel).h);
    p.bind(gpu.view.Get(),540,1200);aim(.5f,.5f);
    s.grip=1;frame();TEST(l.grip[1].id==MobilePanel);s.stickX=1;frame();s.stickX=0;s.grip=0;frame();
    TEST(l.grip[1].id==-1&&l.tiles[MobilePanel].h>.895f);
    auto stored=l.tiles[MobilePanel];
    TEST(l.save(path));l.reset();TEST(l.load(path));TEST(std::abs(stored.h-l.tiles[MobilePanel].h)<.0001f);
    c.action(5);c.action(9);c.press(1,{MobilePanel,.45f,.61f,1},false);
    TEST(c.shutter.panel==MobilePanel&&mock.press==2);c.shutter.cancel();
    s.tracked=false;frame();p.bind(nullptr,0,0);
    TEST(!l.mobileShown&&l.visibleCount()==4&&!f.tex[MobilePanel]);
    c.pcWarn=0;c.warning.clear();TEST(!f.ui.fault);
    std::puts("mobile: tap, drag, scroll, orientation cancel, grip, persistence, screenshot, detach passed");
}
static void write(const fs::path& p,const std::string& data){
    std::ofstream o(p,std::ios::binary);o<<data;TEST(bool(o.flush()));
}
void run(const fs::path& dir,const fs::path& modules,const std::string& variant){
    TEST(dir.filename()=="stage"&&modules.filename()=="fixture");
    events.open(dir.parent_path()/L"scene.log");
    GPU gpu;
    Control c;
    Feeds feeds(gpu.rt,c);
    deskhot::Loader hot(15);hot.start(modules,feeds);
    TEST(hot.module()&&hot.module()->scene);
    const auto primary=hot.version();
    mobile(gpu,feeds,dir/L"mock-layout.txt");
    World world;
    world.start(dir,gpu.rt.gpu.Get());
    auto wait=[&](auto predicate){
        const auto until=GetTickCount64()+7500;
        do{
            world.update(c,hot.module());if(predicate())return true;
            Sleep(10);
        }while(GetTickCount64()<until);return false;
    };
    TEST(wait([&]{return world.active()&&c.scenePacks.size()==3;}));
    TEST(world.original()&&!world.active()->handle);
    c.action(12);c.action(15);c.action(22);c.action(23);c.action(27);
    TEST(c.sceneMenu&&c.sceneDirty&&c.scene.model&&!c.scene.pack.empty()&&c.scene.sky==2);
    TEST(wait([&]{return !world.original();}));
    auto begin=[&]{world.begin(c,gpu.rt.hands,{IQ,{}});};begin();
    auto right=gpu.render(world,c,1),left=gpu.render(world,c,0),screens=gpu.render(world,c,0,true);
    TEST(left!=right&&left!=screens&&screens[screens.size()/2+GPU::w/2]!=left[left.size()/2+GPU::w/2]);
    TEST(same(data::parse(data::read(dir/L"scene.ini",16384,L"ini")),c.scene));
    std::puts("scene: signed DLL, live controller menu, WARP stereo, foreground desktop depth, saved settings passed");
    const auto* prior=world.active();
    auto pack=dir/L"packs"/c.scene.pack;
    auto tile=data::read(pack/L"tile.png",16*1024*1024,L"tile");
    c.warning.clear();write(pack/L"tile.png","corrupt");
    TEST(wait([&]{return c.warning.find(L"贴图无效")!=std::wstring::npos;}));TEST(prior==world.active());
    write(pack/L"tile.png",tile);TEST(wait([&]{return prior!=world.active();}));
    prior=world.active();write(pack/L"look.ini","red=0.36\ntexture=0.8\ncontrast=1.55\n");
    TEST(wait([&]{return prior!=world.active();}));
    auto adjusted=gpu.render(world,c,0);TEST(adjusted!=left);
    prior=world.active();write(dir/L"model.obj","v nan 5 4\nf 0 1 2\n");c.warning.clear();
    TEST(wait([&]{return c.warning.find(L"模型格式")!=std::wstring::npos;}));TEST(prior==world.active());
    write(dir/L"model.obj","v -1 0 0 1 0 0\nv 0 1 0 1 0 0\nv 1 0 0 1 0 0\nf -3 -2 -1\n");
    TEST(wait([&]{return prior!=world.active();}));
    TEST(gpu.render(world,c,0)!=adjusted);
    fs::create_directories(dir/L"packs"/L"new-look");
    TEST(fs::is_directory(dir/L"packs"/L"new-look"));
    write(dir/L"packs"/L"new-look"/L"look.ini","fog=1.1\n");
    TEST(wait([&]{return c.scenePacks.size()==4;}));
    Options newConfig=c.scene;newConfig.sky=3;newConfig.weather=2;newConfig.pack=L"new-look";
    TEST(data::save(dir,newConfig));TEST(wait([&]{return same(c.scene,newConfig);}));
    TEST(gpu.render(world,c,0)!=adjusted);
    auto swapCode=[&](const std::string& id){
        auto tmp=modules/L"scene.tmp";write(tmp,id);
        TEST(MoveFileExW(tmp.c_str(),(modules/L"current.txt").c_str(),MOVEFILE_REPLACE_EXISTING));
        TEST(wait([&]{hot.tick(feeds);return hot.version()==id&&world.active()->owner->hash==id;}));
        begin();TEST(!gpu.render(world,c,0,true).empty());
    };
    swapCode(variant);swapCode(primary);
    TEST(c.sceneMenu&&same(c.scene,newConfig));
    for(int id:{43,44,45,46,47,48,49,50,51,52,21,22}){
        c.action(id);TEST(c.sceneDirty);
        auto expected=c.scene;
        TEST(wait([&]{return same(world.active()->settings,expected);}));
        TEST(same(data::parse(data::read(dir/L"scene.ini",16384,L"ini")),expected));
        begin();TEST(gpu.render(world,c,0)!=gpu.render(world,c,1));
    }
    c.action(25);TEST(wait([&]{return world.original()&&!world.active()->handle;}));
    TEST(c.scene.pack.empty()&&!c.scene.enabled());
    std::printf("PASS %d checks : asset swaps, add pack, file recovery, active GPU DLL reload, reset\n",count);
}
int wmain(int argc,wchar_t** argv){
    if(argc!=4)return 2;Gdiplus::GdiplusStartupInput init;ULONG_PTR gd{};
    if(Gdiplus::GdiplusStartup(&gd,&init,nullptr)!=Gdiplus::Ok)return 3;
    int rc=0;
    try{run(fs::absolute(argv[1]),fs::absolute(argv[2]),fs::path(argv[3]).string());}
    catch(const std::exception& e){std::fprintf(stderr,"FAIL %s\n",e.what());rc=1;}
    catch(...){std::fprintf(stderr,"FAIL unexpected error\n");rc=1;}
    Gdiplus::GdiplusShutdown(gd);return rc;
}
