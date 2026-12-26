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

    c.ready[1]=true;
    auto& mods=c.mods;
    auto open=[&](){click(718,104,28);CHECK(mods.open&&!c.sceneMenu&&!c.powerDetails);};
    auto close=[&](){click(1941,104,29);CHECK(!mods.open&&!c.quit);};
    auto hit=[&](int x,int y){return c.toolbarHit(x/2048.f,y/312.f);};
    save(L"basic.png");
    open();CHECK(c.barDirty);save(L"empty.png");CHECK(hit(96,152)==-1&&hit(255,152)==-1);
    close();
    mods.rows={{L"时钟",L"18:35:22",L"日期",true}};
    save(L"single.png");
    mods.rows.push_back({L"计时器",L"专注 24:59",L"暂停",true});
    mods.rows.push_back({L"萤火虫",L"已关闭",L"更密",false});
    mods.rows.push_back({L"日历",L"今天是星期二",L"",true});
    save(L"summary.png");
    open();save(L"page1.png");
    CHECK(hit(96,152)==-1&&hit(255,152)==31);
    CHECK(hit(1736,145)==-1);
    c.action(37);CHECK(mods.action==-1);
    auto toggle=[&](int slot){click(739+498*slot,63,32+slot);};
    auto activate=[&](int slot){click(739+498*slot,145,35+slot);};
    c.barDirty=false;
    toggle(2);CHECK(mods.toggle==2&&mods.action==-1&&c.barDirty&&mods.open);
    mods.toggle=-1;mods.rows[2].enabled=true;mods.rows[2].status=L"00:00:00";
    activate(2);CHECK(mods.action==2);mods.action=-1;
    activate(1);CHECK(mods.action==1);mods.action=-1;
    aim(739,145);s.trigger=1;frame();mods.rows[0].status=L"18:35:23";s.trigger=0;frame();
    CHECK(mods.action==0);mods.action=-1;
    aim(739,145);s.trigger=1;frame();mods.rows[0].name=L"替换后的插件";s.trigger=0;frame();
    CHECK(mods.action==-1);
    aim(739,63);s.trigger=1;frame();mods.rows[0].name=L"时钟";s.trigger=0;frame();
    CHECK(mods.toggle==-1);
    click(255,152,31);CHECK(mods.page==1&&mods.open);save(L"page2.png");
    CHECK(hit(255,152)==-1&&hit(739,145)==-1);
    toggle(0);CHECK(mods.toggle==3);mods.toggle=-1;
    mods.rows[3].button=L"下周";activate(0);CHECK(mods.action==3);mods.action=-1;
    c.notice(L"Windows 未接受点击，请检查窗口权限");
    save(L"warning.png",true);
    click(96,152,30);CHECK(mods.page==0);
    close();save(L"notice.png",true);c.pcWarn=0;
    open();click(255,152,31);mods.rows.resize(2);
    CHECK(hit(255,152)==-1&&hit(96,152)==-1);
    toggle(1);CHECK(mods.toggle==1&&mods.page==0);
    s.secondary=true;frame();CHECK(!mods.open&&!c.quit);s.secondary=false;frame();
    click(950,88,12);CHECK(c.sceneMenu&&!mods.open);
    CHECK(hit(1886,152)==qscene::menu::Pack);
    click(1928,56,qscene::menu::Close);CHECK(!c.sceneMenu);
    open();click(660,258,11);CHECK(!mods.open&&c.powerDetails&&hit(718,104)==-1);
    click(660,258,11);CHECK(!c.powerDetails);
    open();click(1890,254,4);CHECK(c.kb.visible&&mods.open);
    click(1890,254,4);CHECK(!c.kb.visible&&mods.open);
    click(99,254,5);CHECK(c.shutter.mode==Shutter::Menu&&!mods.open);
    click(99,254,10);CHECK(c.shutter.mode==Shutter::Closed);
    for(int i=0;i<4;i++)CHECK(hit(1208+233*i,105)==i);
    printf("%d offline plugin toolbar checks passed\n",checks);
}
int main(){
    ULONG_PTR token{};Gdiplus::GdiplusStartupInput init;
    if(Gdiplus::GdiplusStartup(&token,&init,nullptr)!=Gdiplus::Ok)return 2;
    run();Gdiplus::GdiplusShutdown(token);return 0;
}
