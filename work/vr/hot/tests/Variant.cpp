// Offline test only. This private variant adds a stick-click action and a
// visible test label. The production build never compiles or publishes it.
#include "../Contract.h"
namespace deskhot {
static bool variant(Request& r) noexcept{
    try{
        auto& c=r.c;
        if(c.featureState.count("test.fail"))return false;
        if(r.task==Task::Advance&&r.hands->right.stickClick){
            c.featureState["test.stick"]=L"on";
            c.barDirty=true;
        }
        feature(r);
        if(r.task==Task::Bar&&c.featureState.count("test.stick")){
            using namespace deskbar;
            Gdiplus::Bitmap bmp(2048,208,8192,PixelFormat32bppARGB,r.pixels->data());
            Gdiplus::Graphics g(&bmp);prepare(g);
            rect(g,24,110,1022,80,16,0x12373e,0x407a80,2);
            text(g,L"测试版   ·   摇杆按键已响应",535,150,32,mint,true,1000);
        }
        return true;
    }catch(...){return false;}
}
}
extern "C" __declspec(dllexport) deskhot::Run __cdecl QuestDeskFeature(
    const uint32_t* schema,size_t bytes,const deskhot::Services* host,std::ofstream* log) noexcept {
    using namespace deskhot;
    if(!schema||sizeof(contract)!=bytes||std::memcmp(contract,schema,bytes)||!host||!host->ready()||!log)
        return nullptr;
    if(!services){services=host;featureEvents=log;}
    return &variant;
}
