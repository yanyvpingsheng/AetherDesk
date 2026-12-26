#pragma once
#include "Panel.h"
#include "../Bar.h"

namespace deskmods::menu {
enum { Open=28,Close=29,Previous=30,Next=31,Toggle=32,Action=35,Last=37 };
static_assert(Open==deskbar::modsButton);
inline constexpr int slots=3, startX=356, stride=498;
inline int pages(const Panel& p){return (std::max)(1,(int(p.rows.size())+slots-1)/slots);}
inline int page(const Panel& p){return std::clamp(p.page,0,pages(p)-1);}
inline int index(const Panel& p,int id){
    if(id<Toggle||id>Last)return -1;
    int i=page(p)*slots+(id-Toggle)%slots;
    return i<int(p.rows.size())?i:-1;
}
inline bool active(const Row& r){return r.enabled&&!r.button.empty();}
// A directory reload can replace a row between trigger press and release.
// Status is deliberately excluded because clocks update during a click.
inline std::wstring target(const Panel& p,int id){
    const int i=index(p,id);
    if(i<0)return {};
    const auto& r=p.rows[i];
    return std::to_wstring(i)+(r.enabled?L"+":L"-")+r.name+L"\n"+(id<Action?L"":r.button);
}
struct Box {
    int x,y,w,h;
    bool contains(float u,float v)const{return u>=x&&u<x+w&&v>=y&&v<y+h;}
    float cx()const{return x+w*.5f;}
    float cy()const{return y+h*.5f;}
};
inline constexpr Box previous{16,111,154,82},next{182,111,154,82},close{1850,15,182,178};
inline Box toggle(int slot){return {startX+stride*slot+299,28,168,70};}
inline Box action(int slot){return {startX+stride*slot+299,110,168,70};}
inline int hit(const Panel& p,float u,float v){
    float x=u*deskbar::width,y=v*312;
    if(close.contains(x,y))return Close;
    if(previous.contains(x,y)&&page(p)>0)return Previous;
    if(next.contains(x,y)&&page(p)+1<pages(p))return Next;
    for(int k=0;k<slots;k++){
        int i=index(p,Toggle+k);
        if(i<0)break;
        if(toggle(k).contains(x,y))return Toggle+k;
        if(active(p.rows[i])&&action(k).contains(x,y))return Action+k;
    }
    return -1;
}
inline void apply(Panel& p,int id){
    p.page=page(p);
    if(id==Open){p.open=true;return;}
    if(!p.open)return;
    if(id==Close){p.open=false;return;}
    if(id==Previous&&p.page>0){--p.page;return;}
    if(id==Next&&p.page+1<pages(p)){++p.page;return;}
    int i=index(p,id);
    if(i<0)return;
    if(id<Action)p.toggle=i;
    else if(active(p.rows[i]))p.action=i;
}

using namespace deskbar;
inline constexpr unsigned blue=0xa0ceff;
inline void note(Graphics& g,const std::wstring& msg,Box r){
    const bool ok=msg.rfind(L"功能已更新",0)==0;
    rect(g,float(r.x),float(r.y),float(r.w),float(r.h),20,ok?0x12373e:0x4c2530,ok?0x407a80:0x784455);
    StringFormat format;
    format.SetAlignment(StringAlignmentCenter);
    format.SetLineAlignment(StringAlignmentCenter);
    format.SetTrimming(StringTrimmingEllipsisCharacter);
    SolidBrush ink(color(ok?mint:0xffd6bf));
    Font font(deskui::choose(L"Microsoft YaHei UI",L"Segoe UI"),r.h<100?24.f:33.f,FontStyleBold,UnitPixel);
    g.DrawString(deskui::message(msg).c_str(),-1,&font,RectF(float(r.x+9),float(r.y+4),float(r.w-18),float(r.h-8)),&format,&ink);
}
// Keep long plugin strings inside their own cell, with readable minimum sizes.
inline void label(Graphics& g,const std::wstring& input,float x,float y,float w,float size,unsigned rgb,bool bold){
    pluginText(g,input,x+w*.5f,y,w,size,rgb,bold,StringAlignmentNear);
}
inline void draw(std::vector<unsigned char>& buf,const Panel& p,int hover,int pressed,const std::wstring& warning){
    buf.resize(width*height*4);
    Bitmap b(width,height,width*4,PixelFormat32bppARGB,buf.data());
    Graphics g(&b);prepare(g);
    g.Clear(color(0x0c192b));
    auto button=[&](int id,Box r,bool enabled,unsigned accent,unsigned base){
        const bool hot=enabled&&hover==id,down=enabled&&pressed==id;
        const unsigned fg=down?0x0a1929:enabled?accent:0x73879e;
        const unsigned bg=down?accent:hot?0x285077:enabled?base:0x122237;
        const unsigned edge=hot||down?accent:enabled?0x395777:0x1d3249;
        rect(g,float(r.x),float(r.y),float(r.w),float(r.h),18,bg,edge,hot?4.f:2.f);
        return fg;
    };
    if(warning.empty()){
        extensions(g,55,56,blue,0x0c192b);
        text(g,L"插件",146,56,39,ice,true,92);
        const auto counter=std::to_wstring(page(p)+1)+L" / "+std::to_wstring(pages(p));
        text(g,counter.c_str(),269,56,32,muted,true,120);
    }else note(g,warning,{16,15,320,82});
    for(int id:{Previous,Next}){
        const Box r=id==Previous?previous:next;
        const bool enabled=id==Previous?page(p)>0:page(p)+1<pages(p);
        auto ink=button(id,r,enabled,blue,0x172e4b);
        text(g,id==Previous?L"上一页":L"下一页",r.cx(),r.cy(),32,ink,true,132);
    }
    for(int k=0;k<slots;k++){
        const int i=index(p,Toggle+k);
        if(i<0)break;
        const auto& row=p.rows[i];
        const float x=float(startX+stride*k);
        rect(g,x,15,482,178,22,row.enabled?0x132e42:0x16273b,row.enabled?0x336176:0x29405b);
        label(g,row.name,x+22,63,261,36,row.enabled?ice:muted,true);
        auto s=toggle(k);
        const auto ink=button(Toggle+k,s,true,row.enabled?mint:muted,row.enabled?0x153f48:0x1c334e);
        text(g,row.enabled?L"开":L"关",s.x+41.f,s.cy(),32,ink,true,52);
        rect(g,s.x+75.f,s.cy()-20,70,40,20,row.enabled?mint:0x597089,0,0);
        SolidBrush dot(color(row.enabled?0x10343d:ice));
        g.FillEllipse(&dot,s.x+(row.enabled?110.f:80.f),s.cy()-15,30.f,30.f);
        auto status=row.status.empty()?(row.enabled?L"运行中":L"已关闭"):row.status;
        label(g,status,x+22,144,active(row)?260.f:440.f,32,row.enabled?mint:0x9cb3c9,false);
        if(active(row)){
            auto a=action(k);
            const auto fg=button(Action+k,a,true,blue,0x173c5b);
            pluginText(g,row.button,a.cx(),a.cy(),145,32,fg);
        }
    }
    if(p.rows.empty()){
        text(g,L"尚未发现插件",1095,74,42,ice,true,900);
        text(g,L"插件加载后会显示在这里",1095,139,32,muted,false,1100);
    }
    const auto fg=button(Close,close,true,mint,0x12373e);
    Pen pen(color(fg),4.6f);pen.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
    float x=close.cx();
    line(g,pen,x-13,39,x+13,65);line(g,pen,x-13,65,x+13,39);
    text(g,L"关闭",x,105,36,fg,true,161);text(g,L"B / Y",x,155,28,fg,true,151);
}
} // namespace deskmods::menu
