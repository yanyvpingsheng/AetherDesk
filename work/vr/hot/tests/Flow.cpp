// No OpenXR session, device discovery, ADB, capture, network or real pointer.
// Use the production directory watcher, loader, dispatcher, hit tests and painters.
#include "../Loader.h"
#include <cstdio>
#include <stdexcept>
std::ofstream events;
namespace {
using namespace deskhot;
int checks=0;
#define CHECK(condition) do{checks++;if(!(condition))throw std::runtime_error("failed at "+std::to_string(__LINE__)+": " #condition);}while(0)
template<class F> bool until(F f){
    auto end=GetTickCount64()+5000;
    do{if(f())return true;Sleep(4);}while(GetTickCount64()<end);
    return false;
}
void change(const fs::path& folder,const std::string& id){
    auto tmp=folder/L"marker-test.tmp";
    {std::ofstream out(tmp,std::ios::binary);out<<id;CHECK(out.flush().good());}
    CHECK(MoveFileExW(tmp.c_str(),(folder/L"current.txt").c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH));
}
void confirm(const fs::path& folder){
    auto id=files::marker(folder);
    Image image;
    const char* error=image.load(folder,id);
    if(error)throw std::runtime_error(std::string("module validation failed: ")+error+" err "+std::to_string(GetLastError()));
    CHECK(image.run);
    auto entry=reinterpret_cast<Entry>(GetProcAddress(image.module,"QuestDeskFeature"));
    CHECK(entry);
    CHECK(!entry(contract,sizeof(contract)-4,&hostServices,&events));
    auto broken=std::vector<uint32_t>(std::begin(contract),std::end(contract));broken[1]++;
    CHECK(!entry(broken.data(),sizeof(contract),&hostServices,&events));
    Services empty{};
    CHECK(!entry(contract,sizeof(contract),&empty,&events));
    CHECK(entry(contract,sizeof(contract),&hostServices,&events)==image.run);
    std::printf("verified %s\n",id.c_str());
}
void run(const fs::path& folder,const std::string& b){
    const DWORD pid=GetCurrentProcessId();
    const std::string a=files::marker(folder);
    CHECK(a.size()==64&&b.size()==64&&a!=b);
    confirm(folder);
    Runtime xr;
    Control c;
    Feeds feed(xr,c);
    Loader updates(15);
    updates.start(folder,feed);
    CHECK(updates.version()==a&&feed.ui.run);
    auto& ui=feed.ui;auto& h=xr.hands;
    c.layout.topology({3,0});
    c.layout.tiles[3].c={-.92f,.44f,-1.2f};c.layout.tiles[3].orientation=yaw(.421f);
    c.layout.tiles[3].h=.894f;
    c.kb.visible=true;c.layout.keyboardShown=true;c.kb.target=1;
    c.kb.chinese=true;c.kb.composition=L"nihao";c.kb.candidates={L"你好",L"你号"};
    c.phone.active="org.example.reader";c.phone.video=c.phone.online=true;c.phone.id=19;
    c.phone.list.push_back({c.phone.active,L"Reader",false});
    c.phone.base=folder;c.phone.market.query=L"保存搜索";
    c.featureState["keep"]=L"live";feed.liveId=19;
    auto state=[&]{
        CHECK(pid==GetCurrentProcessId());
        CHECK(c.layout.tiles[3].c.x==-.92f&&c.layout.tiles[3].orientation.y==yaw(.421f).y&&c.layout.tiles[3].h==.894f);
        CHECK(c.layout.keyboardShown&&c.kb.visible&&c.kb.target==1&&c.kb.chinese);
        CHECK(c.kb.composition==L"nihao"&&c.kb.candidates.at(0)==L"你好");
        CHECK(c.phone.active=="org.example.reader"&&c.phone.id==19&&feed.liveId==19&&c.phone.video);
        CHECK(c.phone.market.query==L"保存搜索"&&c.featureState.at("keep")==L"live");
    };
    Pixels key,rail,shop,badge,baseline,changed;
    ui.panel(c,Task::Keyboard,key);ui.panel(c,Task::Rail,rail);ui.panel(c,Task::Shop,shop);
    ui.panel(c,Task::Badge,badge,5);
    CHECK(!ui.fault&&key.size()==1600*700*4&&rail.size()==192*768*4&&shop.size()==672*768*4&&badge.size()==672*144*4);
    auto frame=[&]{ui.advance(c,{IQ,{}},h,.026f);};
    auto& s=h.right;
    auto panel=c.layout.board(2);
    auto target=panel.pose.position+rot(panel.pose.orientation,{(672.f/2048-.5f)*panel.w,(.5f-257.f/312)*panel.h,0});
    s.tracked=true;s.aim={facing(target),{}};
    frame();CHECK(c.hover==11);
    s.stickClick=true;frame();s.stickClick=false;frame();CHECK(!c.featureState.count("test.stick"));
    s.trigger=1;frame();CHECK(c.down==2&&c.pressed==11);
    change(folder,b);
    CHECK(until([&]{return updates.pending();}));
    CHECK(!updates.tick(feed)&&updates.version()==a);
    s.trigger=0;frame();CHECK(c.powerDetails&&c.owner==-1&&c.down==-1);
    ui.bar(c,baseline,feed.power,false,false,true);
    c.layout.grip[0].id=3;CHECK(!updates.tick(feed));c.layout.grip[0]={};
    c.shutter.mode=Shutter::Countdown;CHECK(!updates.tick(feed));c.shutter.cancel();
    c.shutter.busy=true;CHECK(!updates.tick(feed));c.shutter.busy=false;
    c.back.next=1;CHECK(!updates.tick(feed));c.back.next=0;
    c.phone.market.held=60;CHECK(!updates.tick(feed));c.phone.market.held=-1;
    CHECK(updates.tick(feed)&&updates.version()==b);
    CHECK(c.kb.dirty&&c.phone.market.dirty&&c.phone.dirty&&feed.lastBar==-1);
    CHECK(c.warning.find(L"功能已更新")==0);
    state();
    s.stickClick=true;frame();s.stickClick=false;frame();
    CHECK(c.featureState.at("test.stick")==L"on"&&c.barDirty);
    ui.bar(c,changed,feed.power,false,false,true);CHECK(changed!=baseline&&!ui.fault);
    std::printf("PID %lu : %.10s -> %.10s : stick action + toolbar changed after release\n",pid,a.c_str(),b.c_str());
    for(auto invalid:{std::string("../outside.dll"),std::string(64,'a'),std::string(64,'b')}){
        change(folder,invalid);
        CHECK(until([&]{return updates.pending();}));
        CHECK(!updates.tick(feed)&&updates.version()==b&&c.warning.find(L"更新未通过")==0);
        state();
    }
    c.featureState["test.fail"]=L"true";
    ui.bar(c,changed,feed.power,false,false,true);
    CHECK(ui.fault&&changed==baseline);
    CHECK(until([&]{return updates.tick(feed);})&&updates.version()==a&&!ui.fault);
    c.featureState.erase("test.fail");state();
    change(folder,a);CHECK(until([&]{return updates.tick(feed);}));
    for(int i=0;i<10;i++){
        auto& id=(i%2)?a:b;
        change(folder,id);CHECK(until([&]{return updates.tick(feed);}));
        CHECK(updates.version()==id&&c.powerDetails);
        // The XR loop resolves hover again after a swap, before painting.
        frame();CHECK(c.hover==11);
        ui.bar(c,changed,feed.power,false,false,true);
        CHECK((changed==baseline)==bool(i%2));CHECK(!ui.fault);
        ui.panel(c,Task::Keyboard,changed);CHECK(changed==key);
        state();
    }
    std::printf("PID %lu : retained layout, Android display, search + pinyin through 10 more swaps\n",pid);
    CHECK(!updates.tick(feed)&&updates.version()==a);
    std::printf("PASS %d offline checks incl. bad metadata, rejection, rollback and cross-frame swaps\n",checks);
}
} // namespace
int wmain(int argc,wchar_t** argv){
    Gdiplus::GdiplusStartupInput init;ULONG_PTR token=0;
    if(argc<2||Gdiplus::GdiplusStartup(&token,&init,nullptr)!=Gdiplus::Ok)return 2;
    int rc=0;
    try{
        auto folder=fs::absolute(argv[1]).lexically_normal();
        if(argc==2)confirm(folder);
        else{
            if(folder.filename()!=L"fixture")throw std::runtime_error("test directory only");
            events.open(folder.parent_path()/L"flow.log");
            run(folder,fs::path(argv[2]).string());
        }
    }catch(const std::exception& e){std::fprintf(stderr,"FAIL %s\n",e.what());rc=1;}
    Gdiplus::GdiplusShutdown(token);return rc;
}
