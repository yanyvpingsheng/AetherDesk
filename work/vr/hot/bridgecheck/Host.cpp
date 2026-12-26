#include "HostBridge.h"
#include "Feeds.h"
#include "HostBindings.h"
#include <cstdio>

std::ofstream events;
namespace {
unsigned called=0;
#define CHECK(expr) do{if(!(expr))throw std::runtime_error("check failed " #expr);}while(0)
auto mocks(){
    auto s=deskhot::hostServices;
    CHECK(s.ready());
    s.sendKey=[](KeyOutput*,int n,const std::wstring& text,int display){
        called|=1;return n==-1&&display==-1&&text==L"仅测试键盘回调，不发送输入";
    };
    s.repeatBackspace=[](KeyOutput*,int n){called|=2;return n==-1;};
    s.marketStart=[](Market*,const std::string& op,const std::wstring& arg,const std::string& hash){
        if(op=="dry-test"&&arg==L"模拟"&&hash==std::string(64,'e'))called|=4;
    };
    s.storeStart=[](StoreJob*,const std::wstring& base,const std::string& op,const std::wstring& arg,const std::string& hash){
        called|=8;return base==L"fixtures"&&op=="dry-test"&&arg==L"模拟"&&hash==std::string(64,'e');
    };
    s.storePoll=[](StoreJob*){called|=16;return true;};
    s.touchAttach=[](DirectTouch*,int n){if(n==-1)called|=32;};
    s.touchProbe=[](DirectTouch*){called|=64;return true;};
    s.touchDown=[](DirectTouch*,POINT p){called|=128;return p.x==31&&p.y==57;};
    s.touchMove=[](DirectTouch*,POINT p){if(p.x==43&&p.y==63)called|=256;};
    s.touchUp=[](DirectTouch*){called|=512;};
    s.touchCancel=[](DirectTouch*){called|=1024;};
    s.touchScroll=[](DirectTouch*,POINT p,int d){if(p.x==82&&p.y==13&&d==-120)called|=2048;};
    s.marketLoad=[](Market* m){called|=4096;deskhot::hostServices.marketLoad(m);};
    s.marketFolder=[](Market* m,const std::wstring& p){called|=8192;deskhot::hostServices.marketFolder(m,p);};
    s.marketPoll=[](Market* m){called|=16384;return deskhot::hostServices.marketPoll(m);};
    s.appIcon=[](Apps* a,const std::string& name){called|=32768;return deskhot::hostServices.appIcon(a,name);};
    return s;
}
void fixtures(){
    fs::create_directories(L"fixtures/离线目录/子目录");
    fs::create_directories(L"fixtures/icons");
    Gdiplus::Bitmap img(17,23,PixelFormat32bppARGB);
    const CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
    CHECK(img.Save(L"fixtures/icons/fixture.test.png",&png,nullptr)==Gdiplus::Ok);
    std::ofstream out("fixtures/catalog.tsv",std::ios::binary);
    for(int n=0;n<3200;++n)out<<"fixture.test."<<n<<"\t测试\t离线测试程序\t1.0\t8192\t"<<
        std::string(64,'e')<<"\tTool\tMIT\tok\n";
    CHECK(out.flush());
}
void run(){
    fixtures();
    const auto services=mocks();
    auto bad=services;bad.appIcon=nullptr;
    CHECK(!bad.ready()&&!deskhot::Services{}.ready());
    Apps a;KeyOutput k;
    a.base=a.market.cache="fixtures";
    a.list.push_back({"fixture.test",L"测试图标",false});
    for(int round=0;round<6;++round){
        called=0;
        for(int phase=0;phase<2;++phase){
            auto file=fs::absolute("BridgeProbe.dll");
            HMODULE lib=LoadLibraryExW(file.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
            CHECK(lib);
            using Entry=bool(*)(const deskhot::Services*,Apps*,KeyOutput*,int);
            auto fn=reinterpret_cast<Entry>(GetProcAddress(lib,"bridgeProbe"));
            CHECK(fn&& !fn(&bad,&a,&k,phase)&&fn(&services,&a,&k,phase));
            CHECK(FreeLibrary(lib));
            CHECK(!GetModuleHandleW(L"BridgeProbe.dll"));
            // Read the EXE-created Bitmap and futures while NO feature DLL is loaded.
            auto icon=a.icons.at("fixture.test").get();
            CHECK(icon&&icon->GetWidth()==17&&icon->GetHeight()==23);
            if(!phase){
                using namespace std::chrono_literals;
                CHECK(a.market.catalog.wait_for(5s)==std::future_status::ready);
                CHECK(a.market.scan.wait_for(5s)==std::future_status::ready);
            }
        }
        CHECK(called==65535u);
        a.icons.clear();
    }
    puts("PASS 16 bridges, 12 DLL unloads, asynchronous catalog and folder scans, icon lifetime. Simulated inputs only.");
}
}
int main(){
    Gdiplus::GdiplusStartupInput init;ULONG_PTR token=0;
    if(Gdiplus::GdiplusStartup(&token,&init,nullptr)!=Gdiplus::Ok)return 2;
    int result=0;
    try{run();}catch(const std::exception& e){std::puts(e.what());result=1;}
    Gdiplus::GdiplusShutdown(token);
    return result;
}
