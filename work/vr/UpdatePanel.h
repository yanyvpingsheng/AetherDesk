#pragma once
#include "mods/Menu.h"
#ifndef AETHERDESK_PANEL_TEST
#include "hot/UpdatePanelIO.h"
#endif
#include <map>
#include <sstream>

namespace updateui {
// Keep only strings in the host's existing map. No new layout or pointers
// into a module that can be unloaded while this page is on screen.
using State=std::map<std::string,std::wstring>;
using deskmods::menu::Box;
using deskui::choose;
enum { Open=38,Previous,Next,Check,Close };
static_assert(Open==deskbar::updatesButton && Open>deskmods::menu::Last);
inline constexpr Box check{34,216,485,69},previous{1816,16,216,84},next{1816,114,216,84},close{1816,212,216,84};
inline constexpr int rows=4;
inline bool open(const State& s){return s.count("update.open")!=0;}
inline const std::wstring& get(const State& s,const char* key){
    static const std::wstring empty;
    auto i=s.find(key);return i==s.end()?empty:i->second;
}
inline ULONGLONG number(const std::wstring& t){
    if(t.size()>18||t.find_first_not_of(L"0123456789")!=t.npos)return 0;
    return wcstoull(t.c_str(),nullptr,10);
}
inline std::wstring version(std::wstring text){
    if(!text.empty()&&text.front()==L'v')text.erase(0,1);
    if(text.empty()||text.size()>22||text.front()==L'.'||text.back()==L'.'||
       text.find(L"..")!=text.npos||text.find_first_not_of(L"0123456789.")!=text.npos||
       std::count(text.begin(),text.end(),L'.')!=2)return {};
    return text;
}
inline std::wstring row(std::wistringstream& input){
    std::wstring value;std::getline(input,value);
    if(!value.empty()&&value.back()==L'\r')value.pop_back();
    return value;
}
inline int page(const State& s){return int(number(get(s,"update.page")));}
inline int pages(const State& s){return (std::max)(1,int(number(get(s,"update.pages"))));}
inline bool canCheck(const State& s){
    const auto& code=get(s,"update.code");
    return s.count("update.ready")&&code!=L"checking"&&code!=L"downloading"&&code!=L"applying";
}
inline bool refresh(State& s,ULONGLONG now,bool force=false){
    if(!open(s)||(!force&&now<number(get(s,"update.poll"))))return false;
    s["update.poll"]=std::to_wstring(now+520);
    auto data=ReadUpdatePanel();
    const bool changed=data.status!=get(s,"update.status")||data.notes!=get(s,"update.notes")||
        data.version!=get(s,"update.version")||data.available!=bool(s.count("update.ready"))||
        data.automatic!=bool(s.count("update.auto"));
    if(!force&&!changed&&(!s.count("update.until")||now<number(get(s,"update.until"))))return false;
    s.erase("update.until");
    if(data.available)s["update.ready"]=L"1";else s.erase("update.ready");
    if(data.automatic)s["update.auto"]=L"1";else s.erase("update.auto");
    std::wistringstream input(data.status),notes(data.notes);
    auto code=row(input),latest=version(row(input)),forVersion=version(row(notes));
    if(latest.empty())latest=forVersion;
    if(code==L"current"&&latest.empty())latest=version(data.version);
    if(data.notes!=get(s,"update.notes")||latest!=get(s,"update.latest")){
        s.erase("update.lines");s.erase("update.page");s.erase("update.pages");
    }
    s["update.code"]=data.available?code:L"dev";
    s["update.latest"]=latest;
    s["update.version"]=std::move(data.version);
    s["update.notes"]=std::move(data.notes);
    s["update.status"]=std::move(data.status);
    return true;
}
inline int hit(const State& s,float u,float v){
    float x=u*deskbar::width,y=v*312;
    if(check.contains(x,y)&&canCheck(s))return Check;
    if(previous.contains(x,y)&&page(s)>0)return Previous;
    if(next.contains(x,y)&&page(s)+1<pages(s))return Next;
    if(close.contains(x,y))return Close;
    return -1;
}
inline void apply(State& s,int id,ULONGLONG now){
    if(id==Open){
        s["update.open"]=L"1";s.erase("update.page");
        refresh(s,now,true);return;
    }
    if(!open(s))return;
    if(id==Close){s.erase("update.open");return;}
    if(id==Previous||id==Next){
        s["update.page"]=std::to_wstring(std::clamp(page(s)+(id==Next?1:-1),0,pages(s)-1));
    }else if(id==Check&&canCheck(s)){
        // Give the watcher time to accept a manual request, including when
        // the result is unchanged and the transient "checking" write is missed.
        s["update.code"]=RequestPanelUpdate()?L"checking":L"requestFailed";
        s["update.until"]=std::to_wstring(now+3500);
    }
}
inline const wchar_t* status(const std::wstring& code){
    if(code==L"dev")return choose(L"开发构建",L"Development build");
    if(code==L"checking")return choose(L"正在检查 GitHub",L"Checking GitHub…");
    if(code==L"current")return choose(L"已是最新版本",L"Up to date");
    if(code==L"applying")return choose(L"正在安装",L"Installing…");
    if(code==L"hot")return choose(L"热更新已就绪",L"Live update ready");
    if(code==L"mixed")return choose(L"部分已热更，退出后完成",L"Live changes ready · Finish on exit");
    if(code==L"pending")return choose(L"退出后自动安装",L"Installs on exit");
    if(code==L"disabled")return choose(L"已关闭自动更新",L"Automatic updates off");
    if(code==L"error")return choose(L"更新失败，请重试",L"Update failed · Try again");
    if(code==L"requestFailed")return choose(L"无法启动更新程序",L"Could not start updater");
    return choose(L"等待检查",L"Ready to check");
}
inline std::wstring amount(ULONGLONG bytes){
    wchar_t buf[40]{};
    swprintf_s(buf,L"%.1f",double(bytes)/1048576.);
    return buf;
}
inline void progress(Gdiplus::Graphics& g,const std::wstring& raw){
    using namespace deskbar;
    std::wistringstream data(raw);row(data);row(data);
    const auto received=number(row(data)),total=number(row(data));
    const float part=total?float(double((std::min)(received,total))/double(total)):0.f;
    auto label=std::wstring(choose(L"下载中",L"Downloading"));
    if(total)label+=L"  "+std::to_wstring(int(100*part))+L"%";
    auto size=total?amount(received)+L" / "+amount(total)+L" MiB":received?amount(received)+L" MiB":L"…";
    text(g,label.c_str(),148,152,31,mint,true,228);
    text(g,size.c_str(),395,152,29,ice,false,242);
    rect(g,34,185,485,12,6,0x335269,0,0);
    if(part>0)rect(g,34,185,(std::max)(12.f,485*part),12,6,mint,0,0);
}

// Cache line breaks at the panel's actual font and pixel width. The cache
// lives across hover/transfer redraws but is invalidated for new notes.
inline std::wstring wrap(Gdiplus::Graphics& g,Gdiplus::Font& font,Gdiplus::StringFormat& fmt,
                         std::wistringstream& notes){
    std::wstring lines;
    while(notes.good()){
        auto line=row(notes);
        for(auto& c:line)if(c<L' ')c=L' ';
        if(line.rfind(L"• ",0)==0)line.erase(0,2);
        size_t start=0;bool first=true;
        while((start=line.find_first_not_of(L' ',start))!=line.npos){
            auto tail=line.c_str()+start;
            const int left=int(line.size()-start);
            int count=0;
            Gdiplus::RectF area(0,0,1160,62),bounds;
            g.MeasureString(tail,left,&font,area,&fmt,&bounds,&count);
            count=std::clamp(count,1,left);
            if(count<left){
                if(tail[count-1]>=0xd800&&tail[count-1]<=0xdbff)count=count>1?count-1:2;
                if(tail[count]!=L' '){
                    int i=count;while(i>count/2&&tail[i-1]!=L' ')--i;
                    if(i>count/2)count=i;
                }
            }
            lines+=first?L'•':L' ';first=false;
            lines.append(tail,count);lines+=L'\n';start+=count;
        }
    }
    return lines;
}
inline void releaseNotes(Gdiplus::Graphics& g,State& s){
    using namespace deskbar;
    auto& latest=s["update.latest"];
    FontFamily family(choose(L"Microsoft YaHei UI",L"Segoe UI"));
    Font font(family.GetLastStatus()==Ok?&family:FontFamily::GenericSansSerif(),34,FontStyleRegular,UnitPixel);
    StringFormat fmt(StringFormat::GenericTypographic());
    fmt.SetFormatFlags(StringFormatFlagsLineLimit);
    if(!s.count("update.lines")){
        std::wistringstream notes(s["update.notes"]);
        const bool matching=!latest.empty()&&version(row(notes))==latest;
        auto& lines=s["update.lines"];lines=matching?wrap(g,font,fmt,notes):L"";
        int n=int(std::count(lines.begin(),lines.end(),L'\n'));
        s["update.pages"]=std::to_wstring((std::max)(1,(n+rows-1)/rows));
    }
    const int first=std::clamp(page(s),0,pages(s)-1);
    std::wstring title=choose(L"更新说明",L"Release notes");
    if(!latest.empty())title+=L"   v"+latest;
    std::wstring pager=pages(s)>1?choose(L"摇杆翻页    ",L"Thumbstick    "):L"";
    pager+=std::to_wstring(first+1)+L" / "+std::to_wstring(pages(s));
    pluginText(g,title,942,53,720,37,ice,true,StringAlignmentNear);
    pluginText(g,pager,1568,53,400,31,muted,false,StringAlignmentFar);
    Pen divider(color(0x335469),2);line(g,divider,580,86,1770,86);
    const auto& lines=s["update.lines"];
    if(lines.empty()){
        const auto* label=!s.count("update.ready")?choose(L"此构建未包含更新程序",L"The updater is unavailable in this build.")
            :latest.empty()?choose(L"检查更新后，这里会显示最新版本的说明。",L"Check for updates to see the latest release notes.")
            :choose(L"此版本暂无更新说明。",L"No release notes available for this version.");
        text(g,label,1175,187,37,muted,false,1170);return;
    }
    SolidBrush ink(color(ice)),dot(color(mint));
    size_t begin=0;
    for(int i=0;i<(first+1)*rows&&begin<lines.size();++i){
        auto end=lines.find(L'\n',begin);
        if(end==lines.npos)break;
        if(i>=first*rows&&end>begin){
            float y=94.f+(i%rows)*48.f;
            if(lines[begin]==L'•')g.FillEllipse(&dot,582.f,y+19,10.f,10.f);
            g.DrawString(lines.c_str()+begin+1,int(end-begin-1),&font,PointF(606.f,y),&fmt,&ink);
        }
        begin=end+1;
    }
}
inline void draw(std::vector<unsigned char>& pixels,State& s,int hover,int pressed){
    using namespace deskbar;
    pixels.resize(width*312*4);
    Bitmap bmp(width,312,width*4,PixelFormat32bppARGB,pixels.data());
    Graphics g(&bmp);prepare(g);g.Clear(color(0x0b1525));
    rect(g,16,16,521,280,25,0x10283a,0x36556b);
    rect(g,552,16,1246,280,25,0x112438,0x2e4d64);
    const auto& code=s["update.code"];
    auto current=version(s["update.version"]),latest=s["update.latest"];
    auto label=[&](float x,const wchar_t* key,const std::wstring& v,unsigned hue){
        text(g,key,x,49,30,muted,false,234);
        text(g,v.empty()?L"—":(L"v"+v).c_str(),x,97,44,hue,true,234);
    };
    label(148,choose(L"当前版本",L"Installed"),current,ice);
    label(403,choose(L"最新版本",L"Latest"),latest,mint);
    Pen divider(color(0x36556b),2);line(g,divider,276,39,276,115);
    if(code==L"downloading")progress(g,s["update.status"]);
    else{
        bool error=code==L"error"||code==L"requestFailed";
        text(g,status(code),276,148,33,error?0xffbf91:mint,true,482);
        auto hint=!s.count("update.ready")?L"":
            code==L"pending"||code==L"mixed"?choose(L"请关闭桌面、启动器和手机助手",L"Close desktop, hub & phone helper"):
            code==L"hot"?choose(L"松开扳机和握把即可加载",L"Release triggers and grips to load"):
            s.count("update.auto")?choose(L"自动更新已开启",L"Automatic updates on"):
            choose(L"仅手动检查",L"Manual checks only");
        text(g,hint,276,189,29,muted,false,480);
    }
    releaseNotes(g,s);
    auto button=[&](const Box& b,int id,const wchar_t* caption,bool enabled,unsigned hue){
        bool hot=enabled&&hover==id,down=enabled&&pressed==id;
        const unsigned ink=!enabled?0x7590a6:down?0x0b1525:hue;
        rect(g,float(b.x),float(b.y),float(b.w),float(b.h),17,down?hue:hot?0x254d60:enabled?0x163749:0x142738,
             hot||down?hue:enabled?0x437289:0x243d51,hot?4.f:2.f);
        if(id==Check)syncIcon(g,b.x+45,b.cy(),ink,.61f);
        text(g,caption,b.cx()+(id==Check?14:0),b.cy(),35,ink,true,float(b.w-(id==Check?120:26)));
    };
    button(check,Check,choose(L"检查更新",L"Check for updates"),canCheck(s),mint);
    button(previous,Previous,choose(L"上一页",L"Previous"),page(s)>0,ice);
    button(next,Next,choose(L"下一页",L"Next"),page(s)+1<pages(s),ice);
    button(close,Close,choose(L"返回  B/Y",L"Back  B/Y"),true,mint);
}
}
