#pragma once
#include "../Bar.h"
#include "Types.h"

namespace qscene::menu {
enum Action {
    Sky=13, Weather=17, City=20, Model=23, Shuffle=24, Reset=25, Close=26, Pack=27, Woods=43, Books=44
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
inline int hit(float u,float v){
    const float x=u*deskbar::width,y=v*312;
    for(const auto& a:items)if(x>=a.x&&x<a.x+a.w&&y>=a.y&&y<a.y+h)return a.id;
    return -1;
}
inline bool apply(Options& o,int id,const std::vector<std::wstring>& packs){
    const auto old=o;
    if(id>=Sky&&id<Weather)o.sky=id-Sky;
    else if(id>=Weather&&id<City)o.weather=id-Weather;
    else if((id>=City&&id<Model)||id==Woods||id==Books){
        auto target=id==Woods?Theme::Forest:id==Books?Theme::Library:Theme(id-City);
        auto was=theme(o);
        selectTheme(o,target);
        if(target!=was){
            if(target==Theme::Forest)o.sky=1;
            else if(target==Theme::Library)o.sky=3;
            else if(target!=Theme::Empty&&(!o.sky||was>=Theme::Forest))o.sky=3;
        }
    }
    else if(id==Model)o.model=!o.model;
    else if(id==Shuffle){
        if(!o.city)o.city=1;
        if(theme(o)>=Theme::Forest)o.seed=(o.seed&0xfff00000u)|((o.seed+1)&0xfffffu);
        else {if(++o.seed==0)o.seed=1;if(theme(o)>=Theme::Forest)o.seed=0xae300000u;}
        if(!o.sky)o.sky=3;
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
    return id==Sky+o.sky||id==Weather+o.weather||id==(theme(o)==Theme::Forest?Woods:theme(o)==Theme::Library?Books:City+o.city)||(id==Model&&o.model)||
           (id==Pack&&!o.pack.empty());
}

using namespace deskbar;
inline void thumbnail(Graphics& g,const Options& o,const std::wstring& warning){
    if(!warning.empty()){
        const bool ok=warning.rfind(L"功能已更新",0)==0;
        rect(g,16,15,308,178,20,ok?0x12373e:0x4c2530,ok?0x407a80:0x784455);
        StringFormat format;
        format.SetAlignment(StringAlignmentCenter);
        format.SetLineAlignment(StringAlignmentCenter);
        format.SetTrimming(StringTrimmingEllipsisCharacter);
        SolidBrush ink(color(ok?mint:0xffd6bf));
        const auto message=deskui::message(warning);
        Font font(deskui::choose(L"Microsoft YaHei UI",L"Segoe UI"),message.size()>30?26.f:30.f,FontStyleBold,UnitPixel);
        g.DrawString(message.c_str(),-1,&font,RectF(24,24,292,160),&format,&ink);
        return;
    }
    const auto state=g.Save();
    GraphicsPath clip;
    clip.AddArc(16,15,44,44,180,90);clip.AddArc(280,15,44,44,270,90);
    clip.AddArc(280,149,44,44,0,90);clip.AddArc(16,149,44,44,90,90);clip.CloseFigure();
    g.SetClip(&clip);
    constexpr unsigned topColor[]={0x11354a,0x215182,0x502e55,0x171d41};
    constexpr unsigned horizon[]={0x3e9a9d,0x8cddfb,0xf69960,0x484b97};
    const int k=std::clamp(o.sky,0,3);
    LinearGradientBrush glow(Point(0,15),Point(0,171),color(topColor[k]),color(horizon[k]));
    g.FillRectangle(&glow,16,15,308,178);
    SolidBrush sun(color(k==2?0xffdb8c:0xfafaf2));
    if(k)g.FillEllipse(&sun,242,k==2?74:41,43,43);
    if(k==3){
        SolidBrush shadow(color(0x242956));
        g.FillEllipse(&shadow,255,33,37,37);
        for(int i=0;i<18;i++)g.FillEllipse(&sun,165+i*71%158,20+i*13%83,3,3);
    }
    SolidBrush mountain(color(k==2?0x764361:k==1?0x3984a0:0x224665));
    Point ridge[]={{16,129},{85,94},{140,114},{209,77},{278,128},{324,94},{324,193},{16,193}};
    g.FillPolygon(&mountain,ridge,8);
    SolidBrush nearHill(color(0x122940));
    Point coast[]={{16,133},{96,113},{166,139},{282,116},{324,135},{324,193},{16,193}};
    g.FillPolygon(&nearHill,coast,7);
    if(theme(o)==Theme::Forest){
        for(int i=0;i<10;i++){
            int x=154+i*19,y=65+i*31%57;
            for(int j=0;j<3;j++){
                int w=12+6*j,t=y+j*17;
                Point crown[]={{x,t},{x+w,t+38},{x-w,t+38}};
                g.FillPolygon(&nearHill,crown,3);
            }
        }
    }else if(theme(o)==Theme::Library){
        Pen gold(color(0xffca75),3);
        for(int j=0;j<3;j++){
            g.DrawEllipse(&gold,177+j*16,65,120-j*32,100);
        }
        g.DrawLine(&gold,168,114,311,114);g.FillEllipse(&sun,226,103,22,22);
    }else if(o.city){
        unsigned random=o.seed;
        for(int j=0;j<4;j++){
            int x=224,y=65+j*24,w=28+j*8;
            Point roof[]={{x-w,y+8},{x,y-7},{x+w,y+8},{x+w-5,y+12},{x-w+5,y+12}};
            g.FillPolygon(&nearHill,roof,5);g.FillRectangle(&nearHill,x-15,y+9,30,19);
            for(int t=-1;t<=1;t++)g.FillRectangle(&sun,x+t*9-2,y+13,4,6);
        }
        for(int i=132;i<330;i+=o.city==2?19:38){
            random=1664525u*random+1013904223u;
            int y=125+int((random>>16)%35);
            g.FillRectangle(&nearHill,i,y,16,89);
            for(int j=y+6;j<143;j+=10)g.FillRectangle(&sun,i+4,j,5,4);
        }
    }
    if(o.weather){
        Pen rain(Color(162,192,226,252),2.0f);
        for(int i=0;i<32;i++){
            int x=151+i*31%179,y=20+i*57%160;
            if(o.weather==1)g.DrawLine(&rain,x,y,x-4,y+11);
            else g.FillEllipse(&sun,x,y,5,5);
        }
    }
    text(g,L"场景",92,65,45,ice,true,117);
    text(g,L"B / Y   收起",121,159,29,muted,true,190);
    g.Restore(state);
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
inline void draw(std::vector<unsigned char>& buf,const Options& o,int hover,int pressed,const std::wstring& warning){
    buf.resize(width*height*4);
    Bitmap b(width,height,width*4,PixelFormat32bppARGB,buf.data());
    Graphics g(&b);prepare(g);
    g.Clear(color(0x0c192b));
    thumbnail(g,o,warning);
    text(g,L"天空",371,56,33,muted,true,86);text(g,L"主题",371,152,33,muted,true,86);
    text(g,L"天气",1098,56,33,muted,true,86);
    Pen sep(color(0x30445b),2.f);line(g,sep,1581,24,1581,88);
    for(const auto& a:items){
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
        }else if((a.id>=City&&a.id<Model)||a.id==Woods||a.id==Books){
            text(g,a.id==City?deskui::choose(a.label,L"Off"):a.label,x,y,34,ink,true,float(a.w-18));
        }else{
            const bool en=deskui::english();
            const float offset=a.id>=Reset?78.f:en?43.f:a.id==Weather||a.id==Weather+1||a.id==Weather+2?26.f:42.f;
            symbol(g,a.id,x-offset,y,ink,fill);
            text(g,a.label,x+25,y,a.id==Shuffle?30.f:34.f,ink,true,float(a.w-(en?74:62)));
        }
    }
}
} // namespace qscene::menu
