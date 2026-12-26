#pragma once
#include "../Bar.h"
#include "Types.h"
#include <map>

namespace qscene::menu {
enum Action {
    Sky=13, Weather=17, City=20, Model=23, Shuffle=24, Reset=25, Close=26, Pack=27, Woods=43, Books=44, NewFirst=45, NewLast=52, Classic=53, Living=54, Anime=55
};
struct Button {
    int id,x,y,w;
    const wchar_t* label;
};
constexpr int h=82;
// The rectangles drive both hit testing and painting at the 2048 x 312 bar resolution.
inline constexpr Button items[]={
    {Sky,       418, 15,145,L"原有"}, {Sky+1,   575, 15,145,L"晴昼"},
    {Sky+2,     732, 15,145,L"落日"}, {Sky+3,   889, 15,145,L"星夜"},
    {Weather,  1160, 15,128,L"无"},   {Weather+1,1300,15,128,L"雨"},
    {Weather+2,1440, 15,128,L"雪"},   {Reset, 1594,15,218,L"恢复原有"},
    {Close,    1824, 15,208,L"关闭菜单"},
    {City,      418,111,114,L"关闭"}, {City+1, 544,111,182,L"灯笼街"},
    {City+2,    738,111,165,L"祭典"}, {Woods,  915,111,198,L"山林溪谷"},
    {Books,    1125,111,218,L"星穹书阁"}, {Shuffle,1355,111,159,L"换一组"},
    {Model,    1526,111,190,L"模型"}, {Pack,1728,111,304,L"光影"}
};
constexpr int category(Theme t){return t<=Theme::Library?0:(int(t)-1)/4;}
inline int group(const std::map<std::string,std::wstring>& state,const Options& o){
    auto it=state.find("scene.tab");
    if(it==state.end())return category(theme(o));
    return it->second==L"1"?1:it->second==L"2"?2:0;
}
inline int themeId(Theme t){
    if(t<=Theme::Festival)return City+int(t);
    return Woods+int(t)-3;
}
inline Button forGroup(Button a,int page){
    if(page==0)return a;
    static constexpr const wchar_t* names[]={L"农家小院",L"云端大平层",L"酒店泳池",L"极光木屋",
                                            L"魔法画室",L"晴海车站",L"风车浮岛",L"鲸海水族馆"};
    int slot=a.id==City+1?0:a.id==City+2?1:a.id==Woods?2:a.id==Books?3:-1;
    if(slot>=0){int n=slot+4*(page-1);a.id=NewFirst+n;a.label=names[n];}
    return a;
}
inline int hit(float u,float v,int page=0){
    const float x=u*deskbar::width,y=v*312;
    if(x>=16&&x<324)for(int i=0;i<3;i++)if(y>=15+62*i&&y<69+62*i)return Classic+i;
    for(const auto& a:items)if(x>=a.x&&x<a.x+a.w&&y>=a.y&&y<a.y+h)return forGroup(a,page).id;
    return -1;
}
inline bool apply(Options& o,int id,const std::vector<std::wstring>& packs){
    const auto old=o;
    if(id>=Sky&&id<Weather)o.sky=id-Sky;
    else if(id>=Weather&&id<City)o.weather=id-Weather;
    else if((id>=City&&id<Model)||(id>=Woods&&id<=NewLast)){
        auto target=id>=Woods?Theme(id-Woods+3):Theme(id-City);
        auto was=theme(o);
        selectTheme(o,target);
        if(target!=was&&target!=Theme::Empty&&(target>=Theme::Forest||!o.sky||was>=Theme::Forest))
            o.sky=defaultSky(target);
    }
    else if(id==Model)o.model=!o.model;
    else if(id==Shuffle){
        if(!o.city)o.city=1;
        if(theme(o)>=Theme::Forest)o.seed=(o.seed&0xfff00000u)|((o.seed+1)&0xfffffu);
        else {if(++o.seed==0)o.seed=1;if(theme(o)>=Theme::Forest)o.seed=0xaeb00000u;}
        if(!o.sky)o.sky=defaultSky(theme(o));
    }else if(id==Reset){
        // The saved OBJ placement is independent of the environment.
        o.sky=o.weather=o.city=0;o.model=false;o.seed=Options{}.seed;o.pack.clear();
    }else if(id==Pack){
        if(o.pack.empty()){
            if(!packs.empty())o.pack=packs.front();
        }else{
            auto p=std::find(packs.begin(),packs.end(),o.pack);
            if(p==packs.end()||++p==packs.end())o.pack.clear();
            else o.pack=*p;
        }
        if(!o.pack.empty()&&!o.sky)o.sky=2;
    }
    return !same(old,o);
}
inline bool selected(const Options& o,int id){
    return id==Sky+o.sky||id==Weather+o.weather||id==themeId(theme(o))||(id==Model&&o.model)||
           (id==Pack&&!o.pack.empty());
}

using namespace deskbar;
inline void tabs(Graphics& g,int page,int hover,int pressed){
    constexpr const wchar_t* labels[]={L"经典场景",L"生活空间",L"二次元"};
    for(int i=0;i<3;i++){
        int id=Classic+i,top=15+62*i;
        bool on=i==page,hot=hover==id;
        rect(g,16.f,float(top),308.f,54.f,15.f,on?0x1b514e:hot?0x214359:0x14263b,
             hot||pressed==id?ice:on?mint:0x334b67,hot?4.f:2.f);
        text(g,labels[i],168,top+27,31,on?mint:ice,true,243);
        if(on)rect(g,36.f,top+13.f,6.f,28.f,3.f,mint,0,0);
    }
}
inline void symbol(Graphics& g,int id,float x,float y,unsigned fg,unsigned bg){
    const auto state=g.Save();
    g.TranslateTransform(x,y);
    Pen p(color(fg),3.6f);
    p.SetLineCap(LineCapRound,LineCapRound,DashCapRound);p.SetLineJoin(LineJoinRound);
    SolidBrush brush(color(fg));
    if(id==Sky){
        line(g,p,-17,10,-5,-10);line(g,p,-5,-10,6,10);
        line(g,p,1,1,8,-8);line(g,p,8,-8,17,10);line(g,p,-17,10,17,10);
    }else if(id==Sky+1){
        g.FillEllipse(&brush,-10,-10,20,20);
        for(int n=0;n<8;n++){line(g,p,0,15,0,19);g.RotateTransform(45);}
    }else if(id==Sky+2){
        g.DrawArc(&p,-12,-9,24,24,180,180);
        line(g,p,-18,3,18,3);line(g,p,-12,10,12,10);line(g,p,-6,17,6,17);
        line(g,p,0,-15,0,-18);
    }else if(id==Sky+3){
        g.FillEllipse(&brush,-16,-16,32,32);SolidBrush cut(color(bg));
        g.FillEllipse(&cut,-4,-23,28,28);
        line(g,p,12,-14,12,-6);line(g,p,8,-10,16,-10);
    }else if(id==Weather){
        g.DrawEllipse(&p,-15,-15,30,30);line(g,p,-10,10,10,-10);
    }else if(id==Weather+1){
        for(int i=-8;i<=12;i+=10){line(g,p,i,-14,i-4,-3);line(g,p,i-4,5,i-8,16);}
    }else if(id==Weather+2){
        for(int i=0;i<6;i++){
            line(g,p,0,0,0,18);line(g,p,0,10,5,14);line(g,p,0,10,-5,14);g.RotateTransform(60);
        }
    }else if(id==Reset||id==Shuffle){
        g.DrawArc(&p,-15,-15,30,30,206,298);
        line(g,p,-14,-5,-15,-18);line(g,p,-14,-5,-2,-6);
    }else if(id==Close){
        line(g,p,-12,-12,12,12);line(g,p,-12,12,12,-12);
    }
    g.Restore(state);
}
inline void draw(std::vector<unsigned char>& buf,const Options& o,int hover,int pressed,const std::wstring& warning,int page=0){
    buf.resize(width*height*4);
    Bitmap b(width,height,width*4,PixelFormat32bppARGB,buf.data());
    Graphics g(&b);prepare(g);
    g.Clear(color(0x0c192b));
    if(warning.empty())tabs(g,page,hover,pressed);
    else{
        rect(g,16,15,308,178,20,0x22394b,0x487688);
        StringFormat format;
        format.SetAlignment(StringAlignmentCenter);
        format.SetLineAlignment(StringAlignmentCenter);
        format.SetTrimming(StringTrimmingEllipsisCharacter);
        auto message=deskui::message(warning);
        Font font(deskui::choose(L"Microsoft YaHei UI",L"Segoe UI"),26.f,FontStyleBold,UnitPixel);
        SolidBrush ink(color(ice));
        g.DrawString(message.c_str(),-1,&font,RectF(24,24,292,160),&format,&ink);
    }
    text(g,L"天空",371,56,33,muted,true,86);text(g,L"主题",371,152,33,muted,true,86);
    text(g,L"天气",1098,56,33,muted,true,86);
    Pen sep(color(0x30445b),2.f);line(g,sep,1581,24,1581,88);
    for(const auto& item:items){
        auto a=forGroup(item,page);
        const bool hot=hover==a.id,down=pressed==a.id,on=selected(o,a.id);
        const bool chosen=on&&a.id!=Model&&a.id!=Pack;
        unsigned fill=down?0xbffcf1:chosen?mint:hot?0x205359:on||a.id==Close?0x12373e:0x1a2a40;
        unsigned border=hot||down?0xf3ffff:chosen?mint:on||a.id==Close?0x407a80:0x334b67;
        unsigned ink=down||chosen?0x092535:hot||on||a.id==Close?mint:ice;
        const float x=a.x+a.w*.5f,y=a.y+h*.5f;
        rect(g,float(a.x),float(a.y),float(a.w),h,19,fill,border,hot?4.f:2.f);
        if(a.id==Model){
            text(g,a.label,x-43,y,34,ink,true,84);
            rect(g,x+12,y-20,68,40,20,on?mint:0x57708a,0,0);
            SolidBrush dot(color(on?0x10343d:ice));
            g.FillEllipse(&dot,x+(on?45.f:17.f),y-15,30.f,30.f);
        }else if(a.id==Pack){
            text(g,a.label,x-101,y,31,down?ink:muted,true,80);
            std::wstring name=o.pack.empty()?L"原版":o.pack;
            if(name.size()>7){
                name.resize(6);
                if(IS_HIGH_SURROGATE(name.back()))name.pop_back();
                name+=L"…";
            }
            text(g,name.c_str(),x+18,y,34,ink,true,150);
            Pen next(color(ink),4.0f);next.SetLineJoin(LineJoinRound);
            PointF arrow[]={{x+117,y-12},{x+128,y},{x+117,y+12}};
            g.DrawLines(&next,arrow,3);
        }else if((a.id>=City&&a.id<Model)||(a.id>=Woods&&a.id<=NewLast)){
            text(g,a.id==City?deskui::choose(a.label,L"Off"):a.label,x,y,a.id>=NewFirst?29.f:34.f,ink,true,float(a.w-18));
        }else{
            const bool en=deskui::english();
            const float offset=a.id>=Reset?78.f:en?43.f:a.id==Weather||a.id==Weather+1||a.id==Weather+2?26.f:42.f;
            symbol(g,a.id,x-offset,y,ink,fill);
            text(g,a.label,x+25,y,a.id==Shuffle?30.f:34.f,ink,true,float(a.w-(en?74:62)));
        }
    }
}
} // namespace qscene::menu
