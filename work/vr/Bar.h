#pragma once

#include <windows.h>
#include <objidl.h>
#include <algorithm>
#include <vector>
#ifdef NOMINMAX
namespace Gdiplus { using std::min; using std::max; }
#endif
#include <gdiplus.h>
#include "mods/Panel.h"
#include "Language.h"

namespace deskbar {
using namespace Gdiplus;
constexpr int width = 2048, height = 208;
constexpr int first = 1100, buttonStride = 233, sizeX = 217, top = 22, sizeY = 164;
constexpr int sceneButton = 12, sceneX = 842;
constexpr int modsButton = 28, modsX = sceneX-buttonStride;
constexpr int updatesButton = 38, updatesX=16, updatesWidth=173;

inline Color color(unsigned rgb) { return Color(0xff000000u | rgb); }
constexpr unsigned ice = 0xf3f8ff, muted = 0xc3d5e9, mint = 0x73f5dc;
inline void prepare(Graphics& g) {
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetPixelOffsetMode(PixelOffsetModeHalf);
    g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    g.SetPageUnit(UnitPixel);
}
inline void rect(Graphics& g, float x, float y, float w, float h, float radius,
                 unsigned fill, unsigned edge, float thickness = 2) {
    GraphicsPath path;
    const float d = radius * 2;
    path.AddArc(x, y, d, d, 180, 90);
    path.AddArc(x + w - d, y, d, d, 270, 90);
    path.AddArc(x + w - d, y + h - d, d, d, 0, 90);
    path.AddArc(x, y + h - d, d, d, 90, 90);
    path.CloseFigure();
    SolidBrush b(color(fill));
    g.FillPath(&b, &path);
    if (thickness > 0) {
        Pen p(color(edge), thickness);
        g.DrawPath(&p, &path);
    }
}
inline void text(Graphics& g, const wchar_t* s, float centerX, float centerY,
                 float fontSize, unsigned rgb, bool bold, float maxWidth, bool localize=true) {
    if (!s || !*s) return;
    if(localize)s=deskui::label(s);
    StringFormat fmt(StringFormat::GenericTypographic());
    fmt.SetAlignment(StringAlignmentCenter);
    fmt.SetLineAlignment(StringAlignmentCenter);
    fmt.SetFormatFlags(StringFormatFlagsNoWrap | StringFormatFlagsNoClip);
    FontFamily family(deskui::choose(L"Microsoft YaHei UI",L"Segoe UI"));
    auto f = family.GetLastStatus() == Ok ? &family : FontFamily::GenericSansSerif();
    auto style = bold ? FontStyleBold : FontStyleRegular;
    Font preferred(f, fontSize, style, UnitPixel);
    RectF measured;
    g.MeasureString(s, -1, &preferred, PointF(0,0), &fmt, &measured);
    if (measured.Width > maxWidth) fontSize *= maxWidth / measured.Width;
    Font fitted(f, fontSize, style, UnitPixel);
    SolidBrush ink(color(rgb));
    g.DrawString(s, -1, &fitted, PointF(centerX,centerY), &fmt, &ink);
}
inline void key(Graphics& g, int x, int y, const wchar_t* name, int w = 106) {
    rect(g, float(x), float(y-28), float(w), 56, 15, 0x14363f, 0x27575f);
    text(g, name, float(x + w/2), float(y), 33, mint, true, float(w-12));
}
inline void word(Graphics& g, int x, int y, const wchar_t* s, int n) {
    text(g, s, float(x + n*18), float(y), 36, ice, false, float(n*36+6));
}
inline void line(Graphics& g, Pen& p, float x, float y, float a, float b) {
    g.DrawLine(&p,x,y,a,b);
}
inline void direction(Graphics& g, float x, float y, bool vertical) {
    GraphicsState state = g.Save();
    g.TranslateTransform(x,y);
    g.ScaleTransform(.78f,.78f);
    if (vertical) g.RotateTransform(90);
    Pen p(color(mint), 4);
    p.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
    line(g,p,-20,0,20,0);
    for (float k : {-1.f,1.f}) {
        line(g,p,20*k,0,10*k,-10);
        line(g,p,20*k,0,10*k,10);
    }
    g.Restore(state);
}
inline void scenery(Graphics& g,float x,float y,unsigned ink) {
    Pen p(color(ink),4.6f);
    p.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
    p.SetLineJoin(LineJoinRound);
    PointF ridge[]={{x-32,y+20},{x-9,y-14},{x+4,y+5},{x+14,y-6},{x+32,y+20},{x-32,y+20}};
    g.DrawLines(&p,ridge,6);
    g.DrawEllipse(&p,x+6,y-27,15.f,15.f);
}
inline void syncIcon(Graphics& g,float x,float y,unsigned ink,float scale=1){
    auto saved=g.Save();
    g.TranslateTransform(x,y);g.ScaleTransform(scale,scale);
    Pen p(color(ink),4.8f);p.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
    for(int i=0;i<2;i++){
        g.DrawArc(&p,-26,-26,52,52,-164,132);
        line(g,p,22,-14,22,-31);
        line(g,p,22,-14,5,-14);
        g.RotateTransform(180);
    }
    g.Restore(saved);
}
inline void extensions(Graphics& g,float x,float y,unsigned ink,unsigned fill) {
    for(int j=0;j<3;++j)rect(g,x-27+33*(j%2),y-27+33*(j/2),21,21,5,fill,ink,4.4f);
    Pen p(color(ink),4.6f);p.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
    line(g,p,x+6,y+16.5f,x+27,y+16.5f);line(g,p,x+16.5f,y+6,x+16.5f,y+27);
}
inline void pluginText(Graphics& g,const std::wstring& source,float cx,float cy,float w,float size,
                       unsigned rgb,bool bold=true,StringAlignment align=StringAlignmentCenter){
    const auto input=deskui::message(source);
    StringFormat format(StringFormat::GenericTypographic());
    format.SetAlignment(align);format.SetLineAlignment(StringAlignmentCenter);
    format.SetFormatFlags(StringFormatFlagsNoWrap);
    format.SetTrimming(StringTrimmingEllipsisCharacter);
    SolidBrush ink(color(rgb));
    auto style=bold?FontStyleBold:FontStyleRegular;
    const auto family=deskui::choose(L"Microsoft YaHei UI",L"Segoe UI");
    Font probe(family,size,style,UnitPixel);
    RectF measured;
    g.MeasureString(input.c_str(),-1,&probe,PointF(0,0),&format,&measured);
    if(measured.Width>w)size=(std::max)(24.f,size*w/measured.Width);
    Font font(family,size,style,UnitPixel);
    g.DrawString(input.c_str(),-1,&font,RectF(cx-w*.5f,cy-34,w,68),&format,&ink);
}
inline void plugins(Graphics& g,const deskmods::Panel* mods){
    const deskmods::Row* visible[2]={};
    int count=0;
    if(mods)for(const auto& row:mods->rows){
        if(!row.enabled||row.status.empty())continue;
        visible[count++]=&row;
        if(count==2)break;
    }
    if(!count){
        key(g,213,64,L"摇杆",88);text(g,L"滚动",346,64,33,ice,false,69);
        key(g,404,64,L"A / X",88);text(g,L"右键",537,64,33,ice,false,69);
        key(g,213,144,L"握把 + 摇杆",168);
        direction(g,404,144,true);text(g,L"远近",450,144,29,ice,false,59);
        direction(g,504,144,false);text(g,L"大小",560,144,29,ice,false,59);
        return;
    }
    rect(g,211,top,378,sizeY,24,0x112a40,0x2d4b64);
    Pen divider(color(0x2d4b64),2);
    if(count==2)line(g,divider,232,104,568,104);
    for(int i=0;i<count;++i){
        const auto& r=*visible[i];
        const unsigned accent=i?0x92ceff:mint;
        const float y=i?145.f:63.f;
        SolidBrush dot(color(accent));
        if(count==2)g.FillEllipse(&dot,231.f,y-6,12.f,12.f);
        pluginText(g,r.name,count==1?400.f:307.f,y,count==1?278.f:104.f,30,muted);
        // Focus already has a separate label on this compact summary.
        const auto& status=(r.name==L"专注计时"&&r.status.rfind(L"专注 ",0)==0)?r.status.substr(3):r.status;
        pluginText(g,status,count==1?400.f:470.f,count==1?134.f:y,count==1?340.f:202.f,
                   count==1?49.f:37.f,accent);
    }
}
inline void icon(Graphics& g, float cx, float cy, int id, unsigned rgb, unsigned fill,
                 bool swapped, bool pcOk, bool androidOk) {
    GraphicsState state = g.Save();
    g.TranslateTransform(cx,cy);
    Pen p(color(rgb),4.8f);
    p.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
    p.SetLineJoin(LineJoinRound);
    if (id == 0) {
        g.DrawEllipse(&p,-21,-21,42,42);
        for (int i=0; i<4; ++i) {
            line(g,p,0,-29,0,-15);
            g.RotateTransform(90);
        }
        SolidBrush dot(color(rgb));
        g.FillEllipse(&dot,-6,-6,12,12);
    } else if (id == 1) {
        for (int i=0; i<2; ++i) {
            line(g,p,-26,-11,26,-11);
            line(g,p,26,-11,12,-25);
            line(g,p,26,-11,12,3);
            g.RotateTransform(180);
        }
    } else if (id == 2) {
        const float wide = swapped ? -5.f : -30.f;
        const float narrow = swapped ? -30.f : 13.f;
        const unsigned warning = fill==mint ? 0x914807u : 0xffb971u;
        rect(g,wide,-20,35,40,6,fill,pcOk?rgb:warning,4);
        rect(g,narrow,-20,17,40,5,fill,androidOk?rgb:warning,4);
        line(g,p,narrow+6,12,narrow+11,12);
    } else {
        line(g,p,0,-25,-24,-25);
        line(g,p,-24,-25,-24,25);
        line(g,p,-24,25,0,25);
        line(g,p,-6,0,27,0);
        line(g,p,13,-14,27,0);
        line(g,p,13,14,27,0);
    }
    g.Restore(state);
}
} // namespace deskbar

inline int barHit(float u, float v) {
    using namespace deskbar;
    const float x = u * width, y = v * 312;
    if(x>=14 && x<187 && y>=218 && y<300)return 5;
    if(x>=518 && x<860 && y>=218 && y<300)return 11;
    if(x>=1754 && x<2034 && y>=218 && y<300)return 4;
    if (!(y >= top && y < top + sizeY)) return -1;
    if(x>=updatesX && x<updatesX+updatesWidth)return updatesButton;
    if(x>=sceneX && x<sceneX+sizeX)return sceneButton;
    if(x>=modsX && x<modsX+sizeX)return modsButton;
    for (int i=0; i<4; ++i) {
        const int a = first + buttonStride*i;
        if (x >= a && x < a+sizeX) return i;
    }
    return -1;
}

inline void paintBar(std::vector<unsigned char>& bgra, int hover, int pressed,
                     bool swapped, bool armed, bool pcOk, bool androidOk,
                     const deskmods::Panel* mods=nullptr) {
    using namespace deskbar;
    bgra.resize(width * height * 4);
    Bitmap bitmap(width,height,width*4,PixelFormat32bppARGB,bgra.data());
    Graphics g(&bitmap);
    prepare(g);
    g.Clear(color(0x0b1525));
    LinearGradientBrush backdrop(Point(0,0),Point(width,0),color(0x102132),color(0x0c1524));
    g.FillRectangle(&backdrop,0,0,width,height);
    {
        const bool hot=hover==updatesButton,down=pressed==updatesButton;
        const unsigned ink=down?0x0a1a28u:mint;
        constexpr float cx=updatesX+updatesWidth*.5f;
        rect(g,updatesX,top,updatesWidth,sizeY,26,down?mint:hot?0x17464e:0x12373e,
             hot||down?mint:0x407a80,hot?4.f:2.f);
        syncIcon(g,cx,72,ink);
        text(g,deskui::choose(L"更新",L"Updates"),cx,140,36,ink,true,updatesWidth-14);
    }
    plugins(g,mods);
    {
        const bool hot=hover==modsButton, down=pressed==modsButton;
        constexpr unsigned accent=0xa0ceff;
        const unsigned ink=down?0x0a1a28u:accent;
        const unsigned fill=down?accent:hot?0x264c72:0x162f4b;
        const float cx=modsX+sizeX*.5f;
        rect(g,modsX,top,sizeX,sizeY,26,fill,hot||down?accent:0x426488,hot?4.f:2.f);
        extensions(g,cx,72,ink,fill);
        text(g,L"插件",cx,140,36,ink,true,sizeX-20);
    }
    {
        const bool hot=hover==sceneButton, down=pressed==sceneButton;
        const unsigned ink=down?0x0a1a28u:mint;
        const float cx=sceneX+sizeX*.5f;
        rect(g,sceneX,top,sizeX,sizeY,26,down?mint:hot?0x17464e:0x12373e,
             hot||down?mint:0x407a80,hot?4.f:2.f);
        scenery(g,cx,72,ink);
        text(g,L"场景",cx,140,36,ink,true,sizeX-20);
    }
    Pen separator(color(0x2a4056),2.f);
    line(g,separator,1080,30,1080,178);
    for (int i=0; i<4; ++i) {
        const bool hot = hover == i, down = pressed == i;
        const bool warn = i == 3 && armed;
        const bool accent = i == 1 && swapped;
        const unsigned highlight = i == 3 ? 0xffab9c : mint;
        const unsigned fill = down ? highlight : warn ? 0x552733 :
                              hot ? (i==3 ? 0x452634 : 0x17464e) :
                              accent ? 0x14363f : 0x1a2a40;
        const unsigned edge = hot || down || warn ? highlight : accent ? 0x36796f : 0x2b4059;
        const unsigned ink = down ? 0x0a1a28 : hot || warn || accent ? highlight : ice;
        const unsigned glyph = down ? ink : i==3 || hot || accent ? highlight : 0xb8d3f8;
        const int x = first + buttonStride*i;
        const float cx = x + sizeX*0.5f;
        rect(g,float(x),top,sizeX,sizeY,26,fill,edge,hot||warn?4.f:2.f);
        icon(g,cx,72,i,glyph,fill,swapped,pcOk,androidOk);
        const wchar_t* label = i==0 ? L"回正" : i==1 ? L"交换并重排" :
                                i==2 ? L"恢复布局" : warn ? L"再点退出" : L"退出桌面";
        text(g,label,cx,140,36,ink,true,sizeX-20);
    }
}

inline void paintHint(std::vector<unsigned char>& bgra, int width, int height,
                      const wchar_t* title, const wchar_t* description) {
    using namespace deskbar;
    if (width <= 0 || height <= 0) { bgra.clear(); return; }
    bgra.resize(size_t(width)*height*4);
    Bitmap bitmap(width,height,width*4,PixelFormat32bppARGB,bgra.data());
    Graphics g(&bitmap);
    prepare(g);
    g.Clear(color(0x0a1526));
    LinearGradientBrush sky(Point(-2,-2),Point(width+2,height+2),color(0x162e43),color(0x0b1627));
    g.FillRectangle(&sky,0,0,width,height);
    const float scale = float((std::min)(width,height))/720.f;
    const float cx = width*0.5f, cy = height*0.5f;
    GraphicsState state = g.Save();
    g.TranslateTransform(cx,cy-87*scale);
    g.ScaleTransform(scale,scale);
    SolidBrush disc(color(0x17394a));
    g.FillEllipse(&disc,-70,-70,140,140);
    rect(g,-42,-28,72,49,7,0x17394a,0xa2c6ed,4);
    Pen base(color(0xa2c6ed),4.f);
    line(g,base,-7,21,-7,32);
    line(g,base,-24,32,10,32);
    rect(g,14,-13,29,48,6,0x163b4b,mint,4);
    Pen p(color(mint),3.5f);
    p.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
    line(g,p,24,27,33,27);
    g.Restore(state);
    text(g,title,cx,cy+45*scale,49*scale,ice,true,width*0.87f);
    text(g,description,cx,cy+124*scale,34*scale,muted,false,width*0.90f);
}

