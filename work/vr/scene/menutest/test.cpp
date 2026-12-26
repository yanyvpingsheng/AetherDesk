#include "../../Session.h"
#include "../../PcPointer.h"
#include "../../DirectTouch.h"
#include "../../KeyOutput.h"
struct NoMouse {
    bool move(RECT,float,float){std::abort();}
    bool down(RECT,float,float,bool){std::abort();}
    void up(){std::abort();}
    bool scroll(RECT,float,float,int){std::abort();}
    std::string error(){return {};}
};
struct NoKeys {
    void bind(int,const std::string&){}
    void clear(){}
    void stopRepeat(){}
    bool repeatBackspace(int){std::abort();}
    std::wstring status(){return {};}
    bool send(int,const std::wstring&,int){std::abort();}
};
struct NoTouch {
    void attach(int){std::abort();}
    bool probe(){std::abort();}
    bool down(POINT){std::abort();}
    void move(POINT){std::abort();}
    void up(){std::abort();}
    void cancel(){}
    void scroll(POINT,int){std::abort();}
};
#define PcPointer NoMouse
#define MOCK_PC
#define KeyOutput NoKeys
#define DirectTouch NoTouch
#include "../../Features.h"
std::ofstream events;
static int checks=0;
#define CHECK(x) do {++checks; if(!(x)){printf("FAIL %d %s\n",__LINE__,#x);exit(1);}} while(0)
static void run(){
    Control c;
    Battery battery; // Never started. Only paints the placeholder values.
    c.layout.topology({3,0});
    auto save=[&](const wchar_t* name,bool warn=false){
        deskhot::Pixels pix;
        deskhot::Request r{deskhot::Task::Bar,c,&pix};
        r.battery=&battery;r.warn=warn;r.pcOk=true;
        deskhot::drawBar(r,pix);
        CHECK(deskhot::correctSize(r));
        Gdiplus::Bitmap bmp(2048,312,8192,PixelFormat32bppARGB,pix.data());
        CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
        CHECK(bmp.Save(name,&png,nullptr)==Gdiplus::Ok);
    };
    Hands hands;
    auto& s=hands.right;
    s.tracked=true;
    auto frame=[&](){c.advance({IQ,{}},hands,.026f);};
    auto aim=[&](float x,float y){
        auto b=c.layout.board(2);
        s.aim={facing(b.pose.position+rot(b.pose.orientation,{(x/2048-.5f)*b.w,(.5f-y/312)*b.h,0})),{}};
        for(int i=0;i<10;i++)frame();
        CHECK(c.finger[1].hit.panel==2);
    };
    auto click=[&](float x,float y,int id){
        aim(x,y);CHECK(c.hover==id);
        s.trigger=1;frame();CHECK(c.pressed==id);
        s.trigger=0;frame();CHECK(c.owner==-1&&c.pressed==-1);
    };
    auto command=[&](int id){
        for(const auto& item:qscene::menu::items){
            auto a=qscene::menu::forGroup(item,qscene::menu::group(c.featureState,c.scene));
            if(a.id==id){click(a.x+a.w*.5f,a.y+41.f,id);return;}
        }
        CHECK(false);
    };
    c.ready[1]=true;
    save(L"ordinary.png");
    for(int i=0;i<4;i++)CHECK(c.toolbarHit((1208.f+233*i)/2048.f,.35f)==i);
    click(950,88,12);
    CHECK(c.sceneMenu&&c.barDirty&&!c.sceneDirty);
    save(L"opened.png");
    for(const auto& a:qscene::menu::items){
        const float x=(a.x+a.w*.5f)/2048,y=(a.y+41.f)/312;
        CHECK(c.toolbarHit(x,y)==a.id);
        CHECK(c.toolbarHit((a.x-4.f)/2048,y)==-1);
        CHECK(c.toolbarHit(x,104.f/312)==-1);
    }
    c.sceneDirty=c.barDirty=false;
    command(24);CHECK(c.scene.city==1&&c.scene.seed==43&&c.sceneDirty&&c.barDirty&&c.sceneMenu);
    command(15);command(22);command(19);command(23);
    CHECK(c.scene.sky==2&&c.scene.city==2&&c.scene.weather==2&&c.scene.model);
    aim(1032,152);save(L"menu.png");
    command(16);command(18);command(21);command(23);
    CHECK(c.scene.sky==3&&c.scene.city==1&&c.scene.weather==1&&!c.scene.model);
    save(L"night.png");
    c.sceneDirty=false;command(16);CHECK(!c.sceneDirty);
    command(14);command(17);command(20);CHECK(c.scene.sky==1&&!c.scene.city&&!c.scene.weather);
    save(L"day.png");
    command(13);CHECK(!c.scene.enabled());
    c.scene.x=4;command(25);CHECK(c.scene.x==4&&c.scene.seed==42);
    c.sceneDirty=false;command(27);CHECK(!c.sceneDirty&&c.warning==L"尚未发现光影包");
    c.scenePacks={L"暖金",L"冰蓝",L"像素"};
    c.barDirty=false;command(27);CHECK(c.sceneDirty&&c.barDirty&&c.scene.sky==2&&c.scene.pack==L"暖金");
    save(L"pack.png");
    command(13);CHECK(!c.scene.sky&&c.scene.pack==L"暖金");
    command(27);CHECK(c.scene.pack==L"冰蓝"&&c.scene.sky==2);
    command(16);command(27);CHECK(c.scene.pack==L"像素"&&c.scene.sky==3);
    command(27);CHECK(c.scene.pack.empty()&&c.scene.sky==3);
    command(27);command(25);CHECK(c.scene.pack.empty()&&!c.scene.sky);
    command(43);CHECK(qscene::theme(c.scene)==qscene::Theme::Forest&&c.scene.sky==1);
    save(L"forest.png");
    command(24);CHECK(qscene::theme(c.scene)==qscene::Theme::Forest&&qscene::variation(c.scene)==43);
    command(44);CHECK(qscene::theme(c.scene)==qscene::Theme::Library&&c.scene.sky==3);
    save(L"library.png");
    for(int page=1;page<=2;page++){
        c.sceneDirty=false;c.pcWarn=0;
        auto prev=c.scene;
        click(149,42+page*62,53+page);
        CHECK(!c.sceneDirty&&qscene::same(prev,c.scene));
        for(int j=0;j<4;j++){
            int k=1+page*4+j;
            command(40+k);
            CHECK(qscene::theme(c.scene)==qscene::Theme(k));
            CHECK(c.scene.sky==qscene::defaultSky(qscene::Theme(k))&&qscene::variation(c.scene)==43);
        }
        save(page==1?L"living.png":L"anime.png");
        command(26);click(950,88,12);
        CHECK(qscene::menu::group(c.featureState,c.scene)==page);
    }
    click(149,42,53);
    command(21);CHECK(qscene::theme(c.scene)==qscene::Theme::Lane&&c.scene.seed==43);
    command(25);CHECK(!c.scene.enabled());
    c.notice(L"Windows 未接受点击，请检查窗口权限");
    save(L"warning.png",true);
    command(26);CHECK(!c.sceneMenu&&!c.quit);
    save(L"notice.png",true);
    c.pcWarn=0;
    click(950,88,12);
    click(660,258,11);CHECK(!c.sceneMenu&&c.powerDetails);
    CHECK(c.toolbarHit(950.f/2048,.35f)==-1);save(L"power.png");
    click(660,258,11);CHECK(!c.powerDetails);
    click(950,88,12);
    click(1890,254,4);CHECK(c.kb.visible&&c.sceneMenu);
    click(1890,254,4);CHECK(!c.kb.visible&&c.sceneMenu);
    click(99,254,5);CHECK(c.shutter.mode==Shutter::Menu&&!c.sceneMenu);
    save(L"shutter.png");click(99,254,10);CHECK(c.shutter.mode==Shutter::Closed);
    click(950,88,12);
    s.secondary=true;frame();CHECK(!c.sceneMenu&&!c.changed);s.secondary=false;frame();
    click(950,88,12);
    aim(700,56);s.trigger=1;frame();aim(870,56);s.trigger=0;frame();
    CHECK(!c.scene.sky);command(26);
    printf("%d scene menu checks passed\n",checks);
}
int main(){
    ULONG_PTR token{};Gdiplus::GdiplusStartupInput init;
    if(Gdiplus::GdiplusStartup(&token,&init,nullptr)!=Gdiplus::Ok)return 2;
    run();Gdiplus::GdiplusShutdown(token);return 0;
}
