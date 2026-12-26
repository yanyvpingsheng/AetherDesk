#include "../Battery.h"
#include <cstdio>
#include <stdexcept>
using namespace deskbattery;
static void must(bool b,const char* s){if(!b)throw std::runtime_error(s);}
static void preview(const wchar_t* path,std::vector<unsigned char>& px){
    Gdiplus::Bitmap bmp(2048,312,2048*4,PixelFormat32bppARGB,px.data());
    CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
    must(bmp.Save(path,&png,nullptr)==Gdiplus::Ok,"preview image");
}
static void test(){
    Sample s=parse("USB powered: true\n  status: 2\n  level: 83\n  scale: 200\n"
        "Paired device: Type: Right, Serial: not-for-display, Battery:  4%, Status: Active, ExternalStatus: CONNECTED_ACTIVE, Tracking Status: NONE\n"
        "Paired device: Type:  Left, Battery: 100%, Status: Active, ExternalStatus: CONNECTED_INACTIVE\n"
        "Paired device: Type:  Left, Battery: 3%, Status: Offline, ExternalStatus: DISCONNECTED\n");
    must(s.valid()&&s.usb&&s.headset==42&&s.status==2,"USB state or scaled level");
    must(s.hand[0].link==Link::Idle&&s.hand[0].percent==100,"left inactive");
    must(s.hand[1].link==Link::Online&&s.hand[1].percent==4,"right active");
    must(describe(s,Health::Current).find("not-for-display")==std::string::npos,"summary leaks raw field");
    must(!parse("level: 30\nscale: 0").valid(),"zero scale");
    must(!parse("level: 101\nscale: 100").valid(),"invalid level");
    auto missing=parse("USB powered: true\r\nstatus: 4\r\nlevel: 23\r\nscale: 100\r\nPaired device: Type: Right, Battery: 101%, ExternalStatus: DISCONNECTED");
    must(missing.hand[1].percent==-1&&missing.hand[1].link==Link::Off,"disconnect");
    must(std::wstring(powerLabel(missing))==L"USB 未充电","USB with no current");
    std::vector<unsigned char> px;
    paintBar(px,-1,-1,false,false,true,true);
    auto old=px;
    for(auto health:{Health::Waiting,Health::Stale,Health::Offline,Health::Current}){
        footer(px,s,health);
        must(px.size()==2048*312*4,"correct size");
        must(std::equal(old.begin(),old.end(),px.begin()),"toolbar must be unchanged");
        for(size_t i=old.size()+3;i<px.size();i+=4)must(px[i]==255,"opaque alpha");
    }
    preview(L"simulated.png",px);
    Battery meter;
    meter.start();meter.start();
    auto when=GetTickCount64();
    while(GetTickCount64()-when<5400&&!meter.update())Sleep(15);
    auto summary=meter.summary();std::printf("Live %.2fs %s\n",double(GetTickCount64()-when)*.001,summary.c_str());
    meter.paint(px);
    preview(L"meter.png",px);
    must(summary.find("headset=")!=std::string::npos,"no battery data from live device");
    must(!meter.update(),"unchanged result triggered repaint");
}
int main(){
    Gdiplus::GdiplusStartupInput init;ULONG_PTR token=0;
    if(Gdiplus::GdiplusStartup(&token,&init,nullptr)!=Gdiplus::Ok)return 2;
    int error=0;
    try{test();puts("Parser and footer checks passed");}
    catch(const std::exception& e){puts(e.what());error=1;}
    Gdiplus::GdiplusShutdown(token);
    return error;
}
