#pragma once
#include "Bar.h"
#include "RuntimeTools.h"
#include <chrono>
#include <cmath>
#include <deque>
#include <limits>
#include <cstdio>
#include <condition_variable>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

// Only the charge values and connectivity indicators leave the parser. No
// device identifiers or raw diagnostic output are written to the session log.
namespace deskbattery {
enum class Link { Unknown, Online, Idle, Off };
enum class Health { Waiting, Current, Stale, Offline };
struct Hand {
    int percent=-1;
    Link link=Link::Off;
};
struct Sample {
    int headset=-1,status=0;
    bool usb=false,ac=false,wireless=false;
    int charge=-1,mV=-1,maxUA=-1,maxUV=-1,temp=-1,streaming=-1;
    double watts=std::numeric_limits<double>::quiet_NaN();
    int seconds=0;
    bool measurable()const{return valid()&&charge>0&&charge<=10000000&&mV>=2000&&mV<=6000;}
    bool powered()const{return usb||ac||wireless;}
    Hand hand[2];
    bool valid()const{return headset>=0;}
};
inline std::string field(const std::string& s,const char* key) {
    size_t start=0;
    while((start=s.find(key,start))!=std::string::npos){
        if(start==0||std::strchr(" \t,",s[start-1])){
            size_t value=s.find_first_not_of(" \t",start+std::strlen(key));
            if(value==std::string::npos)return {};
            size_t end=s.find_first_of(" \t,;\r\n",value);
            return s.substr(value,end-value);
        }
        start+=std::strlen(key);
    }
    return {};
}
inline int number(std::string s,bool percent=false){
    if(percent&&!s.empty()&&s.back()=='%')s.pop_back();
    if(s.empty()||s.size()>9||s.find_first_not_of("0123456789")!=std::string::npos)return -1;
    return std::atoi(s.c_str());
}
inline Sample parse(const std::string& bytes) {
    Sample result;
    if(bytes.find("UPDATES STOPPED")!=std::string::npos)return {};
    int level=-1,scale=-1;
    std::istringstream in(bytes);
    std::string line;
    while(std::getline(in,line)){
        if(line.find("Paired device:")!=std::string::npos){
            auto type=field(line,"Type:");
            if(type!="Left"&&type!="Right")continue;
            auto ext=field(line,"ExternalStatus:");
            auto fallback=field(line,"Status:");
            auto charge=number(field(line,"Battery:"),true);
            Hand next;
            if(ext=="CONNECTED_ACTIVE")next.link=Link::Online;
            else if(ext=="CONNECTED_INACTIVE"||ext=="CONNECTED_IDLE"||ext=="SLEEPING")next.link=Link::Idle;
            else if(ext=="CONNECTED")next.link=(fallback=="Inactive"?Link::Idle:Link::Online);
            else if(ext.empty()&&fallback=="Active")next.link=Link::Online;
            else if(ext.empty()&&fallback=="Inactive")next.link=Link::Idle;
            else if(ext.empty()&&fallback.empty())next.link=Link::Unknown;
            if(next.link!=Link::Off&&charge>=0&&charge<=100)next.percent=charge;
            auto& slot=result.hand[type=="Right"?1:0];
            // Some firmware includes old paired, disconnected controllers.
            if(slot.link==Link::Online&&next.link!=Link::Online)continue;
            if(slot.link==Link::Idle&&next.link==Link::Off)continue;
            slot=next;
        }else{
            if(line.find("link=")==0)result.streaming=number(field(line,"link="));
            if(line.find("Charge counter:")!=std::string::npos)result.charge=number(field(line,"Charge counter:"));
            if(line.find("temperature:")!=std::string::npos)result.temp=number(field(line,"temperature:"));
            if(line.find("Max charging current:")!=std::string::npos)result.maxUA=number(field(line,"Max charging current:"));
            if(line.find("Max charging voltage:")!=std::string::npos)result.maxUV=number(field(line,"Max charging voltage:"));
            else if(line.find("voltage:")!=std::string::npos)result.mV=number(field(line,"voltage:"));
            if(line.find("AC powered:")!=std::string::npos)result.ac=(field(line,"AC powered:")=="true");
            if(line.find("Wireless powered:")!=std::string::npos)result.wireless=(field(line,"Wireless powered:")=="true");
            if(line.find("level:")!=std::string::npos)level=number(field(line,"level:"));
            if(line.find("scale:")!=std::string::npos)scale=number(field(line,"scale:"));
            if(line.find("status:")!=std::string::npos)result.status=number(field(line,"status:"));
            if(line.find("USB powered:")!=std::string::npos)result.usb=(field(line,"USB powered:")=="true");
        }
    }
    if(level>=0&&scale>0&&level<=scale)result.headset=int((100LL*level+scale/2)/scale);
    return result;
}
// Battery charge is reported in microamp-hours. A positive slope means
// energy entering the battery, independent of the USB charging icon.
class NetPower {
    struct Point { ULONGLONG ms; int counter,mV; };
    std::deque<Point> samples;
    Sample last{};
    double estimate(size_t begin)const{
        double t=0,c=0,v=0;
        const double n=double(samples.size()-begin);
        const auto origin=samples[begin].ms;
        for(size_t i=begin;i<samples.size();++i){
            auto& p=samples[i];t+=double(p.ms-origin);c+=p.counter;v+=p.mV;
        }
        t/=n;c/=n;v/=n;
        double sum=0,squared=0;
        for(size_t i=begin;i<samples.size();++i){
            auto& p=samples[i];double dt=double(p.ms-origin)-t;
            sum+=dt*(p.counter-c);squared+=dt*dt;
        }
        // uAh/ms * mV * 0.0036 = W.
        return sum/squared*v*.0036;
    }
public:
    void add(Sample& s,ULONGLONG now){
        s.watts=std::numeric_limits<double>::quiet_NaN();s.seconds=0;
        if(!s.measurable()){samples.clear();return;}
        if(!samples.empty()){
            auto prev=samples.back();
            if(now<=prev.ms||now-prev.ms>12000||s.usb!=last.usb||s.ac!=last.ac||
               s.wireless!=last.wireless||s.streaming!=last.streaming||s.maxUA!=last.maxUA||
               s.maxUV!=last.maxUV||std::abs(double(s.charge)-prev.counter)>6.*double(now-prev.ms))
                samples.clear();
        }
        last=s;samples.push_back({now,s.charge,s.mV});
        while(samples.size()>1&&(now-samples.front().ms>45500||samples.size()>12))samples.pop_front();
        const auto span=now-samples.front().ms;
        s.seconds=int((span+500)/1000);
        if(samples.size()<4||span<14750)return;
        double w=estimate(0);
        // Don't average away a sustained direction change. Use the four
        // newest readings as soon as they show a different trend.
        if(samples.size()>4){
            size_t j=samples.size()-4;
            if(now-samples[j].ms>=13500){
                double recent=estimate(j);
                if((recent>.25&&w<=.25)||(recent<-.25&&w>=-.25)||
                  (std::abs(recent)<=.25&&std::abs(w)>.25)){
                    w=recent;s.seconds=int((now-samples[j].ms+500)/1000);
                    while(j>0){samples.pop_front();--j;}
                }
            }
        }
        if(std::isfinite(w)&&std::abs(w)<=25.)s.watts=w;
        else{samples.clear();s.seconds=0;}
    }
};
struct Handle {
    HANDLE value=nullptr;
    Handle()=default;
    Handle(const Handle&)=delete;
    Handle& operator=(const Handle&)=delete;
    ~Handle(){close();}
    explicit operator bool()const{return value&&value!=INVALID_HANDLE_VALUE;}
    void close(){if(*this)CloseHandle(value);value=nullptr;}
};
inline Sample fetch(HANDLE stop,bool hands=true) {
    SECURITY_ATTRIBUTES sa{sizeof(sa),nullptr,TRUE};
    Handle read,write,blank,process;
    if(!CreatePipe(&read.value,&write.value,&sa,8192)||
       !SetHandleInformation(read.value,HANDLE_FLAG_INHERIT,0))return {};
    blank.value=CreateFileW(L"NUL",GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,&sa,OPEN_EXISTING,0,nullptr);
    if(!blank)return {};
    STARTUPINFOEXW si{};
    si.StartupInfo.cb=sizeof(si);
    si.StartupInfo.dwFlags=STARTF_USESHOWWINDOW|STARTF_USESTDHANDLES;
    si.StartupInfo.wShowWindow=SW_HIDE;
    si.StartupInfo.hStdInput=blank.value;
    si.StartupInfo.hStdOutput=si.StartupInfo.hStdError=write.value;
    SIZE_T bytes=0;
    InitializeProcThreadAttributeList(nullptr,1,0,&bytes);
    std::vector<unsigned char> buf(bytes);
    si.lpAttributeList=reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(buf.data());
    if(!InitializeProcThreadAttributeList(si.lpAttributeList,1,0,&bytes))return {};
    HANDLE pipes[]={blank.value,write.value};
    PROCESS_INFORMATION pi{};
    auto cmd=aether::quest(LR"Q(shell -T "echo link=$(getprop ovr.xrspd.streaming_active); dumpsys battery | grep -E '^ *(level|scale|status|USB powered|AC powered|Wireless powered|Max charging voltage|Max charging current|voltage|temperature|Charge counter):|UPDATES STOPPED')Q");
    const bool hasTarget=!cmd.empty();
    if(hands)cmd+=L"; dumpsys OVRRemoteService | grep 'Paired device:'";
    cmd+=L"\"";
    bool ok=hasTarget&&UpdateProcThreadAttribute(si.lpAttributeList,0,PROC_THREAD_ATTRIBUTE_HANDLE_LIST,
        pipes,sizeof(pipes),nullptr,nullptr)&&
        CreateProcessW(aether::adb().c_str(),cmd.data(),nullptr,nullptr,TRUE,CREATE_NO_WINDOW|EXTENDED_STARTUPINFO_PRESENT,
                       nullptr,nullptr,&si.StartupInfo,&pi);
    DeleteProcThreadAttributeList(si.lpAttributeList);
    if(!ok)return {};
    process.value=pi.hProcess;CloseHandle(pi.hThread);write.close();blank.close();
    std::string data;data.reserve(4096);
    HANDLE waitFor[]={stop,process.value};
    const ULONGLONG deadline=GetTickCount64()+4200;
    bool done=false;
    while(GetTickCount64()<deadline&&data.size()<65536){
        DWORD available=0;
        if(!PeekNamedPipe(read.value,nullptr,0,nullptr,&available,nullptr)){
            if(GetLastError()==ERROR_BROKEN_PIPE)done=WaitForSingleObject(process.value,120)==WAIT_OBJECT_0;
            break;
        }
        if(available){
            char chunk[2048];DWORD count=0;
            if(!ReadFile(read.value,chunk,(std::min)(DWORD(sizeof(chunk)),available),&count,nullptr)||!count)break;
            data.append(chunk,count);
            continue;
        }
        if(done)break;
        auto signal=WaitForMultipleObjects(2,waitFor,FALSE,25);
        if(signal==WAIT_OBJECT_0+1)done=true;
        else if(signal!=WAIT_TIMEOUT)break;
    }
    if(!done){
        // Only our own short-lived adb client is subject to this timeout.
        if(WaitForSingleObject(process.value,0)==WAIT_TIMEOUT){
            TerminateProcess(process.value,1);WaitForSingleObject(process.value,140);
        }
        return {};
    }
    if(data.size()>=65536)return {};
    return parse(data);
}
inline std::string pct(int n){return n<0?"--":std::to_string(n)+"%";}
inline const char* linkName(Link l) {
    switch(l){case Link::Online:return "active";case Link::Idle:return "sleeping";
        case Link::Off:return "disconnected";default:return "unknown";}
}
inline int direction(const Sample& s) {
    return s.watts>.25?1:s.watts<-.25?-1:0;
}
inline std::string describe(const Sample& s,Health health) {
    if(health==Health::Waiting)return "battery reading";
    if(health==Health::Offline)return "battery offline";
    std::string out=health==Health::Stale?"battery last known":"battery";
    out+=" headset="+pct(s.headset)+(s.usb?" USB":s.ac?" AC":s.wireless?" wireless":"");
    if(health==Health::Current){
        out+=" status="+std::to_string(s.status);
        if(std::isfinite(s.watts)){
            char power[48]{};sprintf_s(power," net=%+.1fW dir=%d",s.watts,direction(s));out+=power;
        }else out+=s.measurable()?" sampling":" unavailable";
        out+=" span="+std::to_string(s.seconds)+"s supply="+std::to_string(s.maxUV)+"/"+std::to_string(s.maxUA)+
             " temp10="+std::to_string(s.temp);
    }
    for(int i=0;i<2;++i)out+=std::string(i?" right=":" left=")+pct(s.hand[i].percent)+" "+linkName(s.hand[i].link);
    return out;
}
inline const wchar_t* handLabel(Link link) {
    switch(link){case Link::Online:return L"已连接";case Link::Idle:return L"休眠";
        case Link::Off:return L"未连接";default:return L"状态未知";}
}
inline std::wstring netValue(const Sample& s){
    if(!std::isfinite(s.watts))return L"— W";
    if(std::abs(s.watts)<.05)return L"0.0 W";
    wchar_t buf[30]{};swprintf_s(buf,L"%+.1f W",s.watts);return buf;
}
inline const wchar_t* powerLabel(const Sample& s) {
    if(std::isfinite(s.watts)){
        if(direction(s)>0)return L"回充";
        if(direction(s)<0)return L"掉电";
        return s.status==5&&s.headset==100?L"已满":L"持平";
    }
    if(s.measurable())return L"测量中";
    if(s.usb&&(s.status==3||s.status==4))return L"USB 未充电";
    return L"功率未知";
}
inline std::wstring quantity(double n,const wchar_t* units,bool trim=false){
    wchar_t buf[40]{};swprintf_s(buf,trim?L"%.2f":L"%.1f",n);
    std::wstring value=buf;
    if(trim){
        while(!value.empty()&&value.back()==L'0')value.pop_back();
        if(!value.empty()&&value.back()==L'.')value.pop_back();
    }
    return value+units;
}
inline void details(std::vector<unsigned char>& pixels,const Sample& s,Health health){
    using namespace deskbar;using namespace Gdiplus;
    Bitmap b(2048,208,8192,PixelFormat32bppARGB,pixels.data());
    Graphics g(&b);prepare(g);
    SolidBrush bg(color(0x102132));g.FillRectangle(&bg,0,0,1066,208);
    const bool online=health==Health::Current;
    const bool net=online&&std::isfinite(s.watts);
    const bool supply=online&&s.powered()&&s.maxUA>0&&s.maxUV>0;
    const bool temp=online&&s.temp>=0&&s.temp<1500;
    const auto tint=net&&direction(s)>0?mint:net&&direction(s)<0?0xffb887u:ice;
    auto box=[&](float x,const wchar_t* heading,const std::wstring& value,const std::wstring& note,unsigned accent){
        rect(g,x,18,328,172,22,0x122943,0x29435c,2);
        text(g,heading,x+164,54,31,muted,false,303);
        text(g,value.c_str(),x+164,106,48,accent,true,304);
        text(g,deskui::message(note).c_str(),x+164,159,26,muted,false,308);
    };
    const auto span=std::to_wstring(s.seconds);
    std::wstring note=net?L"近 "+span+L" 秒估算":!online?L"等待连接":
         s.measurable()?L"采样中  "+span+L" / 15 秒":L"无电荷读数";
    box(23,L"电池净功率",net?netValue(s):L"— W",note,tint);
    box(369,L"报告供电上限",supply?quantity(s.maxUV*double(s.maxUA)/1.e12,L" W"):L"— W",
        supply?quantity(s.maxUV/1.e6,L" V",true)+L"  ×  "+quantity(s.maxUA/1.e6,L" A",true):
        (online&&!s.powered()?L"未接电源":L"未报告"),ice);
    box(715,L"电池温度",temp?quantity(s.temp/10.,L" °C"):L"— °C",L"再点功率收起",ice);
}
inline void footer(std::vector<unsigned char>& pixels,const Sample& s,Health health,bool keyboardVisible=false,
                   bool expanded=false,bool hot=false){
    using namespace deskbar;using namespace Gdiplus;
    constexpr int w=2048,h=104,topHeight=208;
    pixels.resize(w*(h+topHeight)*4);
    Bitmap bitmap(w,h,w*4,PixelFormat32bppARGB,pixels.data()+w*topHeight*4);
    Graphics g(&bitmap);prepare(g);g.Clear(color(0x0c192b));
    Pen divider(color(0x2e445c),2.f);
    line(g,divider,30,1,w-30,1);
    rect(g,14,10,173,82,17,0x12373e,0x407a80,2);
    rect(g,32,36,46,34,7,0x12373e,mint,3);
    rect(g,44,28,22,9,3,mint,mint,0);
    Pen camera(color(mint),3.f);g.DrawEllipse(&camera,45,43,20,20);
    text(g,L"截图",130,51,33,mint,true,90);
    const bool current=health==Health::Current;
    const bool stale=health==Health::Stale;
    const auto unknown=health==Health::Waiting?L"读取中":stale?L"上次读数":L"离线";
    for(int i=0;i<3;++i){
        float x=i==0?201.f:i==1?874.f:1309.f;
        line(g,divider,x,20,x,84);
        const int level=!current&&!stale?-1:i?s.hand[i-1].percent:s.headset;
        bool dormant=stale||level<0||(i&&s.hand[i-1].link==Link::Idle);
        unsigned tint=stale||level<0?0x91a6c1:level<=10?0xff9684:level<=25?0xffcf7b:dormant?0xb0c6e1:mint;
        if(i){
            text(g,i==1?L"左手柄":L"右手柄",x+66,52,32,ice,true,108);
        }else{
            text(g,L"头显",x+55,37,32,ice,true,94);
            const auto source=!current?L"—":s.usb?L"USB":s.ac?L"AC":s.wireless?L"无线":L"电池";
            text(g,source,x+55,75,24,muted,true,88);
        }
        float left=x+(i?132.f:110.f);
        rect(g,left,32,64,40,8,0x10243a,tint,3.5f);
        rect(g,left+69,44,5,16,2,tint,tint,0);
        if(level>0){
            const float fill=(std::max)(3.f,.50f*level);
            rect(g,left+7,39,fill,26,(std::min)(4.f,fill*.49f),tint,tint,0);
        }else if(level<0)text(g,L"?",left+32,51,27,tint,true,57);
        const std::wstring value=level<0?L"--":std::to_wstring(level)+L"%";
        text(g,value.c_str(),left+137,52,37,tint,true,105);
        if(i)text(g,current?handLabel(s.hand[i-1].link):stale?L"上次":unknown,x+376,52,28,dormant?muted:ice,false,106);
    }
    const bool net=current&&std::isfinite(s.watts);
    const auto dir=net?direction(s):0;
    const unsigned hue=dir<0?0xffb589:dir>0?mint:net?0xb8d8ff:muted;
    const unsigned fill=dir<0?0x432b28:dir>0?0x123b3b:0x192e48;
    const unsigned edge=dir<0?0x905039:dir>0?0x34746a:0x375477;
    rect(g,518,10,342,82,17,fill,hot?ice:expanded?hue:edge,hot?4.f:2.f);
    if(net){
        text(g,netValue(s).c_str(),620,51,41,hue,true,180);
        text(g,powerLabel(s),756,51,34,hue,true,98);
    }else{
        std::wstring msg=!current?unknown:!s.measurable()?L"功率未知":
            L"测量中   "+std::to_wstring((std::max)(1,15-s.seconds))+L" 秒";
        text(g,deskui::message(msg).c_str(),672,51,32,hue,true,278);
    }
    Pen arrow(color(hue),4.f);arrow.SetLineJoin(LineJoinRound);
    const float shift=expanded?-5.f:5.f;
    line(g,arrow,816,51-shift,828,51+shift);line(g,arrow,828,51+shift,840,51-shift);
    const unsigned fg=keyboardVisible?0x102535u:mint;
    rect(g,1754,10,280,82,17,keyboardVisible?mint:0x12373e,keyboardVisible?mint:0x407a80,2);
    rect(g,1781,32,60,39,6,keyboardVisible?mint:0x12373e,fg,3.2f);
    SolidBrush ink(color(fg));
    for(int row=0;row<2;++row)for(int j=0;j<5;++j)g.FillRectangle(&ink,1789+10*j,39+9*row,5,5);
    g.FillRectangle(&ink,1796,58,30,5);
    text(g,keyboardVisible?L"隐藏键盘":L"打开键盘",1935,51,33,fg,true,153);
}
}

class Battery {
    using Sample=deskbattery::Sample;
    using Health=deskbattery::Health;
    deskbattery::Handle stop_;
    std::thread thread_;
    std::mutex lock_;
    Sample pending_,current_;
    ULONGLONG stamp_=0,pendingStamp_=0;
    bool available_=false;
    Health health_=Health::Waiting;
    void run(){
        deskbattery::NetPower power;
        ULONGLONG nextHands=0;
        Sample previous;
        while(WaitForSingleObject(stop_.value,0)==WAIT_TIMEOUT){
            ULONGLONG start=GetTickCount64();
            Sample next;
            // Reuse one short USB query. Read controller telemetry only every 20s.
            bool refreshHands=start>=nextHands;
            try {
                next=deskbattery::fetch(stop_.value,refreshHands);
                if(!next.valid())nextHands=0;
                else if(refreshHands)nextHands=start+19800;
                else{next.hand[0]=previous.hand[0];next.hand[1]=previous.hand[1];}
            }catch(...){next={};nextHands=0;}
            auto stamp=start+(GetTickCount64()-start)/2;
            power.add(next,stamp);previous=next;
            {
                std::lock_guard<std::mutex> guard(lock_);
                pending_=next;pendingStamp_=stamp;available_=true;
            }
            auto elapsed=GetTickCount64()-start;
            const DWORD interval=next.valid()?5000:6000;
            if(WaitForSingleObject(stop_.value,elapsed<interval?interval-DWORD(elapsed):1)!=WAIT_TIMEOUT)return;
        }
    }
public:
    Battery()=default;
    Battery(const Battery&)=delete;
    Battery& operator=(const Battery&)=delete;
    ~Battery(){if(stop_)SetEvent(stop_.value);if(thread_.joinable())thread_.join();}
    void start(){
        if(thread_.joinable())return;
        stop_.close();stop_.value=CreateEventW(nullptr,TRUE,FALSE,nullptr);
        if(stop_)thread_=std::thread(&Battery::run,this);
        else health_=Health::Offline;
    }
    bool update(){
        ULONGLONG sampled=0;
        bool received=false;Sample value;
        {
            std::unique_lock<std::mutex> guard(lock_,std::try_to_lock);
            if(guard.owns_lock()&&available_){value=pending_;sampled=pendingStamp_;received=true;available_=false;}
        }
        auto now=GetTickCount64();
        auto age=now-stamp_;
        if(!received&&(health_==Health::Waiting||health_==Health::Offline||
           (health_==Health::Current&&age<11000)||(health_==Health::Stale&&age<30000)))return false;
        auto before=summary();
        if(received&&value.valid()&&now-sampled<11000){
            current_=value;stamp_=sampled;health_=Health::Current;
        }else if(stamp_&&age<30000)health_=Health::Stale;
        else {health_=Health::Offline;current_={};}
        return before!=summary();
    }
    void paint(std::vector<unsigned char>& pixels,bool keyboardVisible=false,bool expanded=false,bool hot=false)const{
        if(expanded)deskbattery::details(pixels,current_,health_);
        deskbattery::footer(pixels,current_,health_,keyboardVisible,expanded,hot);
    }
    std::string summary()const{return deskbattery::describe(current_,health_);}
};
