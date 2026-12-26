#include "../Keyboard.h"
#include "../Battery.h"
#include <set>
#include <stdexcept>
#include <cstdio>
void must(bool b,const char* msg){if(!b)throw std::runtime_error(msg);}
void save(const wchar_t* path,std::vector<unsigned char>& px,int w=1600,int h=700){
    must(px.size()==size_t(w)*h*4,"pixel count");
    for(size_t i=3;i<px.size();i+=4)must(px[i]==255,"opaque alpha");
    Gdiplus::Bitmap bmp(w,h,w*4,PixelFormat32bppARGB,px.data());
    CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
    must(bmp.Save(path,&png,nullptr)==Gdiplus::Ok,"save");
}
void run(){
    Keyboard panel;
    std::vector<unsigned char> px;
    auto hit=[&](int x,int y){return panel.hit(x/1600.f,y/700.f);};
    auto click=[&](int x,int y){return panel.key(hit(x,y));};
    panel.paint(px);save(L"english.png",px);
    must(!panel.dirty,"paint clears");
    panel.pointer(hit(216,335));must(panel.dirty,"hover");
    panel.paint(px);panel.pointer(hit(216,335));must(!panel.dirty,"unchanged hover");
    must(hit(150,202)==-1&&hit(-1,0)==-1&&hit(1600,699)==-1&&panel.key(-1).empty(),"background");
    must(click(364,48)==L"@target0"&&click(678,48)==L"@target1"&&click(989,48)==L"@target2"&&click(1440,48)==L"@close","target");
    must(click(1500,242)==L"@back"&&click(74,344)==L"@tab"&&click(1470,419)==L"@enter","edit");
    must(click(146,640)==L"@ime"&&click(700,640)==L" "&&click(1350,640)==L"@left"&&click(1490,640)==L"@right","navigation");
    std::set<wchar_t> found;
    auto row=[&](int x,int y,int count){for(int n=0;n<count;n++){auto c=click(x+130*n,y);must(c.size()==1,"character");found.insert(c[0]);}};
    auto letters=[&](){row(215,338,11);row(280,435,9);row(345,530,10);};
    row(85,240,10);letters();
    for(int x:{344,700,1124,1254})found.insert(click(x,640)[0]);
    must(click(216,335)==L"q","lower");
    must(click(100,435).empty()&&panel.dirty&&click(216,335)==L"Q","upper");
    letters();click(100,530);letters();
    panel.target=1;panel.paint(px);save(L"symbols.png",px);
    for(wchar_t c=32;c<=126;c++)must(found.count(c)==1,"ASCII coverage");
    click(100,435);must(click(216,335)==L"Q","symbols to upper");
    click(100,530);click(100,530);must(click(216,335)==L"q","symbols to lower");
    panel.target=2;panel.chinese=true;
    panel.composition=L"shangdian";panel.candidates={L"商店",L"上电",L"上点",L"赏点",L"上典",L"上店"};
    for(int i=0;i<6;i++)must(click(419+166*i,135)==L"@c"+std::to_wstring(i),"candidate");
    must(click(1400,135)==L"@prev"&&click(1510,135)==L"@next","paging");
    panel.paint(px);save(L"chinese.png",px);
    panel.candidates.clear();panel.composition.clear();
    must(hit(418,135)==-1&&hit(1400,135)==-1,"inactive");
    paintBar(px,-1,-1,false,false,true,true);
    auto bar=px;
    auto s=deskbattery::parse("USB powered: true\nstatus: 4\nlevel: 100\nscale: 100\nPaired device: Type: Left, Battery: 100%, ExternalStatus: CONNECTED_INACTIVE\nPaired device: Type: Right, Battery: 12%, ExternalStatus: CONNECTED_ACTIVE\n");
    deskbattery::footer(px,s,deskbattery::Health::Current,true);save(L"bar.png",px,2048,312);
    must(std::equal(bar.begin(),bar.end(),px.begin()),"bar overlap");
    deskbattery::footer(px,s,deskbattery::Health::Current);save(L"baroff.png",px,2048,312);
}
int main(){
    Gdiplus::GdiplusStartupInput init;ULONG_PTR token=0;
    if(Gdiplus::GdiplusStartup(&token,&init,nullptr)!=Gdiplus::Ok)return 2;
    int error=0;
    try{run();puts("Keyboard and toolbar checks passed");}
    catch(const std::exception& e){puts(e.what());error=1;}
    Gdiplus::GdiplusShutdown(token);
    return error;
}
