// Offline controller and toolbar tests. Never connect to a device, send host
// input, read an installed update cache or launch the real updater.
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
#define AETHERDESK_PANEL_TEST
struct UpdatePanelData{std::wstring version,status,notes;bool available,automatic;};
static UpdatePanelData mock;
static int queries=0,requests=0;
static bool failure=false;
static UpdatePanelData ReadUpdatePanel(){++queries; return mock;}
static bool RequestPanelUpdate(){++requests; return !failure;}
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
    auto hit=[&](int x,int y){return c.toolbarHit(x/2048.f,y/312.f);};
    auto& fs=c.featureState;
    std::wstring zh=L"0.1.2\n新增 VR 版本面板，直接查看下载进度和更新说明。"
        L"\n在工具栏检查 GitHub 上的最新版本，兼容的功能会自动热加载，无需重启头显。"
        L"\n指向更新面板，用摇杆上下翻页。\n也可以用扳机点击上一页或下一页。"
        L"\n按 B 或 Y 返回桌面工具栏。";
    std::wstring en=L"0.1.2\nSee release notes and download progress in VR."
        L"\nCheck GitHub for updates from the toolbar. Compatible changes load in place without a restart."
        L"\nPoint at the panel and move the thumbstick to scroll."
        L"\nUse the trigger to select Previous or Next.\nPress B or Y to return to the toolbar.";
    auto notes=deskui::english()?en:zh;
    mock={L"0.1.1",L"downloading\n0.1.2\n32296140\n68234578",notes,true,true};
    auto setStatus=[&](std::wstring value){mock.status=value;fs.erase("update.poll");c.barDirty=false;frame();CHECK(c.barDirty);};
    save(L"toolbar.png");
    CHECK(!queries);CHECK(hit(672,257)==11);click(672,257,11);CHECK(hit(102,104)==-1);click(672,257,11);
    click(102,104,38);CHECK(updateui::open(fs)); CHECK(queries==1);
    save(L"progress.png");
    CHECK(fs["update.latest"]==L"0.1.2"&&fs["update.version"]==L"0.1.1");
    CHECK(!updateui::refresh(fs,updateui::number(fs["update.poll"])-1)&&queries==1);
    CHECK(!updateui::refresh(fs,updateui::number(fs["update.poll"]))&&queries==2);
    CHECK(hit(275,250)==-1&&hit(1924,156)==40);
    c.action(41);CHECK(!requests);
    click(1924,156,40);CHECK(updateui::page(fs)==1);
    save(L"page2.png");click(1924,58,39);CHECK(updateui::page(fs)==0);
    s.stickY=-1;frame();s.stickY=0;CHECK(updateui::page(fs)==1);
    setStatus(L"mixed\n0.1.2");save(L"mixed.png");
    CHECK(updateui::page(fs)==1);
    click(275,250,41);CHECK(requests==1&&hit(275,250)==-1);
    mock.version=L"0.1.2";setStatus(L"current\n0.1.2");save(L"current.png");
    failure=true;click(275,250,41);CHECK(requests==2&&fs["update.code"]==L"requestFailed");
    setStatus(L"error");save(L"error.png");CHECK(hit(275,250)==41);
    setStatus(L"hot\n0.1.2");save(L"hot.png");
    setStatus(L"pending\n0.1.2");save(L"pending.png");
    setStatus(L"downloading\n0.1.3");save(L"oldWorker.png");
    CHECK(hit(1924,58)==-1&&hit(1924,156)==-1);
    CHECK(fs["update.lines"].empty()); // Old notes must not be attributed to v0.1.3.
    mock.automatic=false;setStatus(L"disabled");save(L"disabled.png");
    mock.notes=L"0.1.2\n"+std::wstring(120,L'中')+L"\n"+std::wstring(120,L'A')+L"\n"+std::wstring(120,L'中');
    setStatus(L"current\n0.1.2");save(L"stress.png");
    CHECK(updateui::pages(fs)>1);
    CHECK(updateui::version(L"v1.2.3")==L"1.2.3"&&updateui::version(L"1.2..3").empty());
    CHECK(!updateui::number(L"12 bad")&&!updateui::number(L"-1"));
    mock={};setStatus(L"");save(L"dev.png");
    CHECK(hit(275,250)==-1);
    click(1924,254,42);CHECK(!updateui::open(fs));
    int reads=queries;frame();CHECK(reads==queries);click(102,104,38);
    s.secondary=true;frame();s.secondary=false;frame();CHECK(!updateui::open(fs));
    printf("%d offline update toolbar checks passed\n",checks);
}
int main(){
    ULONG_PTR token{};Gdiplus::GdiplusStartupInput init;
    if(Gdiplus::GdiplusStartup(&token,&init,nullptr)!=Gdiplus::Ok)return 2;
    run();Gdiplus::GdiplusShutdown(token);return 0;
}
