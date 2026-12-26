#include "Feeds.h"
#include "HostBridge.h"

// No DirectTouch.cpp or other application object code is linked into this DLL.
extern "C" __declspec(dllexport) bool bridgeProbe(const deskhot::Services* table,Apps* a,KeyOutput* k,int phase){
    if(!table||!table->ready())return false;
    deskhot::services=table;
    auto& m=a->market;
    if(phase==0){
        // Input, package operations and all Touch methods go to test doubles.
        // The test uses invalid key and verb arguments as extra isolation.
        if(!k->send(-1,L"仅测试键盘回调，不发送输入",-1)||!k->repeatBackspace(-1))return false;
        m.start("dry-test",L"模拟",std::string(64,'e'));
        if(!m.job.start(a->base,"dry-test",L"模拟",std::string(64,'e'))||!m.job.poll())return false;
        auto& t=a->touch;t.attach(-1);
        if(!t.probe()||!t.down({31,57}))return false;
        t.move({43,63});t.up();t.cancel();t.scroll({82,13},-120);
        std::vector<unsigned char> pixels;
        a->paint(pixels);
        if(!a->icon("fixture.test")||pixels.size()!=size_t(a->width())*768*4)return false;
        m.openFolder(a->base/L"离线目录");
        m.load();
        return m.catalog.valid()&&m.scan.valid();
    }
    // New DLL instance consumes futures created for the previous instance.
    m.tick();
    std::vector<unsigned char> pixels;
    a->paint(pixels);
    m.paint(pixels);
    return !m.catalog.valid()&&!m.scan.valid()&&m.all.size()==3200&&m.files.size()==1&&
           m.files[0].name==L"子目录"&&a->icon("fixture.test")!=nullptr;
}
