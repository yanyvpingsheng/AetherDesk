// Driven by scripts/LiveUpdateTest.ps1 in an isolated cache directory.
// No OpenXR session, capture, device enumeration, ADB or real input.
#include "../Loader.h"
#include <cstdio>
#include <stdexcept>
std::ofstream events;
namespace {
using namespace deskhot;
#define REQUIRE(ok) do{if(!(ok))throw std::runtime_error("line "+std::to_string(__LINE__)+": " #ok);}while(0)
void signal(const char* name){
    std::ofstream out(name,std::ios::binary);
    out<<GetCurrentProcessId();out.close();REQUIRE(out);
}
template<class F> void waitFor(F ready){
    const auto end=GetTickCount64()+20000;
    while(!ready()){
        REQUIRE(!fs::exists("abort.test")&&GetTickCount64()<end);
        Sleep(8);
    }
}
void run(const std::string& target){
    REQUIRE(fs::exists("update-off.txt")&&fs::exists(".updates/pending.txt"));
    events.open("hot-test.log");
    const auto folder=fs::current_path()/L"Link工具"/L"VR"/L"features";
    const auto initial=files::marker(folder);
    REQUIRE(initial.size()==64&&target.size()==64&&initial!=target);
    const auto pid=GetCurrentProcessId();
    Runtime xr;
    Control controls;
    Feeds src(xr,controls);
    Loader loader;
    loader.start(folder,src);
    REQUIRE(loader.version()==initial&&src.ui.run);
    controls.layout.topology({3,0});
    controls.kb.composition=L"nihao";
    auto& hand=xr.hands.right;
    auto frame=[&]{src.ui.advance(controls,{IQ,{}},xr.hands,.026f);REQUIRE(!src.ui.fault);};
    auto bar=controls.layout.board(2);
    auto point=bar.pose.position+rot(bar.pose.orientation,{(672.f/2048-.5f)*bar.w,(.5f-257.f/312)*bar.h,0});
    hand.tracked=true;hand.aim={facing(point),{}};
    hand.stickClick=true;frame();hand.stickClick=false;frame();
    REQUIRE(controls.featureState.at("test.stick")==L"on");
    controls.featureState.erase("test.stick");
    // Press the battery details button in the genuine toolbar hit test.
    hand.trigger=1;frame();REQUIRE(controls.down==2&&controls.pressed==11);
    signal("held.ok");
    auto assertHeld=[&]{
        REQUIRE(!loader.tick(src)&&loader.version()==initial&&controls.down==2);
    };
    waitFor([&]{assertHeld();return loader.pending();});
    REQUIRE(files::marker(folder)==target);
    assertHeld();signal("received.ok");
    waitFor([&]{assertHeld();return fs::exists("release.go");});
    hand.trigger=0;frame();
    REQUIRE(controls.powerDetails&&controls.owner==-1&&controls.down==-1);
    waitFor([&]{return loader.tick(src);});
    REQUIRE(loader.version()==target&&pid==GetCurrentProcessId());
    REQUIRE(controls.kb.composition==L"nihao");
    // Confirm the variant-only stick action really disappeared.
    hand.stickClick=true;frame();hand.stickClick=false;frame();
    REQUIRE(!controls.featureState.count("test.stick")&&controls.powerDetails);
    signal("applied.ok");
    waitFor([&]{return fs::exists("exit.go");});
}
}
int wmain(int argc,wchar_t** argv){
    if(argc!=3||std::wstring(argv[1])!=L"--probe-only")return 2;
    Gdiplus::GdiplusStartupInput init;ULONG_PTR token=0;
    if(Gdiplus::GdiplusStartup(&token,&init,nullptr)!=Gdiplus::Ok)return 3;
    int result=0;
    try{run(fs::path(argv[2]).string());}
    catch(const std::exception& e){std::fprintf(stderr,"Live update test failed: %s\n",e.what());result=1;}
    Gdiplus::GdiplusShutdown(token);return result;
}
