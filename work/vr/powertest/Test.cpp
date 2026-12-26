// Offline only. Nothing here constructs a Battery or starts a device reader.
#include "../Battery.h"
#include <cmath>
#include <cstdio>
#include <stdexcept>
using namespace deskbattery;
namespace {
int checks=0;
const char* section="init";
void verify(bool ok,int line,const char* expression){
    ++checks;
    if(!ok)throw std::runtime_error(std::string(section)+" line "+std::to_string(line)+": "+expression);
}
#define CHECK(expr) verify(bool(expr),__LINE__,#expr)
std::string dump(int charge,int mv=4000,int level=100){
    std::ostringstream raw;
    raw<<"Current Battery Service state:\r\n"
        <<"  AC powered: false\r\n  USB powered: true\r\n  Wireless powered: false\r\n"
        <<"  Max charging current: 1500000\r\n  Max charging voltage: 5000000\r\n"
        <<"  Charge counter: "<<charge<<"\r\n"
        <<"  status: 2\r\n  health: 2\r\n  present: true\r\n"
        <<"  level: "<<level<<"\r\n  scale: 100\r\n"
        <<"  voltage: "<<mv<<"\r\n  temperature: 335\r\n  technology: Li-ion\r\n"
        <<"Paired device: Type: Right, Serial: DO_NOT_INCLUDE, Battery: 100%, Status: Active, ExternalStatus: CONNECTED_ACTIVE, Tracking Status: NONE\r\n"
        <<"Paired device: Type: Left, Battery: 100%, Status: Active, ExternalStatus: CONNECTED_INACTIVE\r\n"
        <<"Paired device: Type: Left, Battery: 3%, Status: Offline, ExternalStatus: DISCONNECTED\r\n"
        <<"link=1\r\n";
    return raw.str();
}
std::string alter(std::string raw,const std::string& before,const std::string& after){
    auto p=raw.find(before);
    CHECK(p!=std::string::npos);
    raw.replace(p,before.size(),after);
    return raw;
}
Sample feed(NetPower& calc,const std::string& data,ULONGLONG ms){
    Sample s=parse(data);calc.add(s,ms);return s;
}
void unknown(const Sample& s){CHECK(std::isnan(s.watts));}
void expect(const Sample& s,double reference){
    if(!std::isfinite(s.watts)||std::abs(s.watts-reference)>.04)
        std::printf("  measured %.5f W, expected %.5f W\n",double(s.watts),reference);
    CHECK(std::isfinite(s.watts)&&std::abs(s.watts-reference)<=.04);
}
Sample trace(){
    section="91 s USB discharge";
    NetPower calc;
    Sample s;
    const double reference=(280118-310030)*3.524*.0036/91.;
    for(int sec=0;sec<=90;sec+=5){
        const auto charge=int(std::lround(310030.+(280118.-310030.)*sec/91.));
        s=feed(calc,dump(charge,3524,8),sec*1000ULL);
        CHECK(s.valid()&&s.usb&&s.status==2&&s.headset==8);
        CHECK(s.streaming==1&&s.charge==charge&&s.mV==3524&&s.maxUA==1500000&&s.maxUV==5000000);
        CHECK(s.seconds==(std::min)(sec,45));
        if(sec<15)unknown(s);else expect(s,reference);
    }
    s=feed(calc,dump(280118,3524,8),91000);
    expect(s,reference);
    std::printf("310030 to 280118 uAh at 3524 mV, 91 s: %.3f W\n",double(s.watts));
    CHECK(s.hand[0].link==Link::Idle&&s.hand[1].link==Link::Online);
    CHECK(s.hand[0].percent==100&&s.hand[1].percent==100);
    CHECK(describe(s,Health::Current).find("DO_NOT_INCLUDE")==std::string::npos);
    return s;
}
Sample ramp(int step){
    section="constant integer percentage and seven-digit counter";
    NetPower calc;
    Sample s;
    for(int i=0;i<=9;i++){
        s=feed(calc,dump(3400000+step*i),5000ULL*i);
        CHECK(s.headset==100&&s.usb&&s.status==2);
        if(i<3)unknown(s);else expect(s,step*.00288);
    }
    return s;
}
void window(){
    section="rolling window forgets old sign";
    NetPower calc;
    Sample s;
    // 45 s of discharge, then 55 s of charge. The old slope must expire.
    for(int i=0;i<=20;++i){
        int n=3300000+1000*(std::abs(i-9)-9);
        s=feed(calc,dump(n),i*5000ULL);
        if(i==9)expect(s,-2.88);
        if(i==12)CHECK(s.watts>0); // A new sustained trend must be visible by +15 s.
        if(i>=19)expect(s,2.88);
    }
    section="irregular sample intervals and nonzero system uptime";
    NetPower varied;
    constexpr ULONGLONG origin=4294957295ULL;
    for(int ms:{0,4810,10120,15120,21000,25960,30900,36200,41000,45500,50500,55300}){
        auto raw=dump(2695000+ms/5,3750,76);
        // Streaming status is a separate line and may precede the battery output.
        s=feed(varied,"link=0\n"+alter(raw,"link=1\r\n",""),origin+ms);
        CHECK(s.streaming==0);
        if(ms<15000)unknown(s);else expect(s,2.7);
    }
    section="varying cell voltage, not advertised charger voltage";
    NetPower voltages;
    for(int i=0;i<4;++i)s=feed(voltages,dump(2500000+i*1000,3750+i*100,76),i*5000ULL);
    expect(s,2.808);
}
void warm(NetPower& calc){
    for(int i=0;i<4;++i){
        Sample s=feed(calc,dump(3300000+i*1000),i*5000ULL);
        if(i<3)unknown(s);else expect(s,2.88);
    }
}
void transition(const char* name,const char* before,const char* after){
    section=name;
    NetPower calc;warm(calc);
    for(int i=0;i<4;++i){
        auto raw=alter(dump(3304000-i*1000),before,after);
        auto s=feed(calc,raw,20000ULL+i*5000ULL);
        CHECK(s.valid());
        if(i<3)unknown(s);else expect(s,-2.88);
    }
    unknown(feed(calc,dump(3300000),40000));
}
void interruptions(){
    transition("USB unplug and reconnect","USB powered: true","USB powered: false");
    transition("wired Link inactive and active","link=1","link=0");
    transition("USB current limit change","Max charging current: 1500000","Max charging current: 500000");
    transition("USB voltage limit change","Max charging voltage: 5000000","Max charging voltage: 9000000");
    transition("USB to AC adapter","AC powered: false\r\n  USB powered: true",
               "AC powered: true\r\n  USB powered: false");
    transition("wireless power toggled","Wireless powered: false","Wireless powered: true");
    section="sampling gap";
    NetPower gap;warm(gap);
    for(int i=0;i<4;++i){
        auto s=feed(gap,dump(3303000-i*1000),90000ULL+i*5000ULL);
        if(i<3)unknown(s);else expect(s,-2.88);
    }
    section="empty device response, then reconnect";
    NetPower offline;warm(offline);
    Sample empty=feed(offline,"",20000);
    CHECK(!empty.valid());unknown(empty);
    for(int i=0;i<4;++i){
        auto s=feed(offline,dump(3303000-i*1000),25000ULL+i*5000ULL);
        if(i<3)unknown(s);else expect(s,-2.88);
    }
}
void errors(){
    section="missing, malformed, and out-of-range telemetry";
    auto normal=dump(3304000);
    for(const auto& raw:{
        alter(normal,"  Charge counter: 3304000\r\n",""),
        alter(normal,"  voltage: 4000\r\n",""),
        alter(normal,"3304000","12x3"),
        alter(normal,"3304000","18446744073709551616"),
        alter(normal,"3304000","-1234"),
        alter(normal,"  voltage: 4000","  voltage: 0"),
        alter(normal,"  voltage: 4000","  voltage: 5000000")}){
        NetPower calc;warm(calc);
        auto s=feed(calc,raw,20000);unknown(s);
        CHECK(s.headset==100&&s.hand[1].link==Link::Online);
    }
    section="unphysical charge jump";
    NetPower spike;warm(spike);
    unknown(feed(spike,dump(3100000),20000));
    section="out-of-order or duplicate timestamp";
    for(ULONGLONG t:{10000ULL,15000ULL}){
        NetPower backwards;warm(backwards);
        unknown(feed(backwards,normal,t));
    }
    CHECK(!parse("UPDATES STOPPED\n"+normal).valid());
    CHECK(!parse(alter(normal,"scale: 100","scale: 0")).valid());
    CHECK(!parse(alter(normal,"level: 100","level: 101")).valid());
    CHECK(parse("level: 450000000\nscale: 900000000\n").headset==50);
    CHECK(parse("level: 83\nscale: 200\n").headset==42);
    auto out=parse("Paired device: Type: Right, Battery: 101%, ExternalStatus: DISCONNECTED\n");
    CHECK(out.hand[1].percent==-1&&out.hand[1].link==Link::Off);
}
using Pixels=std::vector<unsigned char>;
void png(const wchar_t* path,Pixels& p){
    int h=int(p.size()/(2048*4));
    Gdiplus::Bitmap bmp(2048,h,2048*4,PixelFormat32bppARGB,p.data());
    CLSID encoder={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
    CHECK(bmp.Save(path,&encoder,nullptr)==Gdiplus::Ok);
}
void previews(Sample low,Sample negative,Sample positive,Sample flat){
    section="production toolbar and power footer";
    Pixels toolbar;
    paintBar(toolbar,-1,-1,false,false,true,true);
    CHECK(toolbar.size()==2048*208*4);
    Pixels sheet=toolbar;
    auto render=[&](const wchar_t* file,Sample sample,Health health,bool keyboard=false){
        Pixels p=toolbar;
        footer(p,sample,health,keyboard);
        CHECK(p.size()==2048*312*4);
        CHECK(std::equal(toolbar.begin(),toolbar.end(),p.begin()));
        bool opaque=true;
        for(size_t i=toolbar.size()+3;i<p.size();i+=4)if(p[i]!=255){opaque=false;break;}
        CHECK(opaque);
        png(file,p);
        sheet.insert(sheet.end(),p.begin()+toolbar.size(),p.end());
        return p;
    };
    render(L"usb-loss.png",low,Health::Current,true);
    auto neg=render(L"negative.png",negative,Health::Current);
    auto pos=render(L"positive.png",positive,Health::Current);
    auto zero=render(L"steady.png",flat,Health::Current);
    CHECK(neg!=pos&&neg!=zero&&pos!=zero);
    NetPower cold;
    auto first=feed(cold,dump(3300000),0);unknown(first);
    auto calculating=render(L"sampling.png",first,Health::Current);
    CHECK(calculating!=zero);
    render(L"waiting.png",{},Health::Waiting);
    render(L"stale.png",negative,Health::Stale);
    render(L"offline.png",negative,Health::Offline);
    png(L"all-states.png",sheet);
    CHECK(netValue(low)==L"-4.2 W"&&std::wstring(powerLabel(low))==L"掉电");
    CHECK(netValue(positive)==L"+2.9 W"&&std::wstring(powerLabel(positive))==L"回充");
    CHECK(netValue(flat)==L"0.0 W"&&std::wstring(powerLabel(flat))==L"持平");
    CHECK(std::wstring(powerLabel(first))==L"测量中");
    flat.status=5;
    CHECK(std::wstring(powerLabel(flat))==L"已满");
    CHECK(negative.watts<0&&positive.watts>0);
    CHECK(describe(negative,Health::Current)!=describe(positive,Health::Current));
    Sample atLimit=low,aboveLimit=low;atLimit.watts=.25;aboveLimit.watts=.251;
    CHECK(direction(atLimit)==0&&direction(aboveLimit)==1);
    CHECK(describe(atLimit,Health::Current)!=describe(aboveLimit,Health::Current));
    atLimit.watts=-.25;aboveLimit.watts=-.251;
    CHECK(direction(atLimit)==0&&direction(aboveLimit)==-1);
    CHECK(describe(atLimit,Health::Current)!=describe(aboveLimit,Health::Current));
    CHECK(describe(low,Health::Stale).find("net=")==std::string::npos);
    CHECK(describe(low,Health::Offline).find("net=")==std::string::npos);
    section="expanded power details";
    // Illustrative preview, using the measured discharge trend and 5 V USB-A limit.
    low.maxUA=900000;low.headset=8;low.temp=465;
    low.hand[0].percent=40;low.hand[1].percent=30;
    auto expanded=toolbar;
    deskbattery::details(expanded,low,Health::Current);
    CHECK(expanded!=toolbar);
    // The four action buttons on the right must remain pixel-identical.
    for(int i=0;i<208;++i){
        int a=(i*2048+1100)*4,b=(i+1)*2048*4;
        CHECK(std::equal(toolbar.begin()+a,toolbar.begin()+b,expanded.begin()+a));
    }
    const auto panel=expanded;
    footer(expanded,low,Health::Current,false,true);
    CHECK(std::equal(panel.begin(),panel.end(),expanded.begin()));
    png(L"expanded.png",expanded);
}
}
int main(int argc,char** argv){
    Gdiplus::GdiplusStartupInput init;ULONG_PTR token=0;
    if(Gdiplus::GdiplusStartup(&token,&init,nullptr)!=Gdiplus::Ok)return 2;
    int error=0;
    try{
        const auto low=trace(),negative=ramp(-1000),positive=ramp(1000),flat=ramp(0);
        window();interruptions();errors();
        bool ui=!(argc>1&&std::string(argv[1])=="logic");
        if(ui)previews(low,negative,positive,flat);
        std::printf("PASS %d offline checks%s\n",checks,ui?", 8 toolbar states + expanded details":"");
    }catch(const std::exception& e){std::fprintf(stderr,"FAIL %s\n",e.what());error=1;}
    Gdiplus::GdiplusShutdown(token);
    return error;
}
