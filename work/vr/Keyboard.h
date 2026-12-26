#pragma once
#include "Bar.h"
#include <string>

class Keyboard {
    enum Code { Computer=256, Android, Store, Hide, Shift, Symbols, Language, Back, Tab,
        Enter, Left, Right, Prev, Next, Candidate=300, Quick=310, Letter=330 };
    inline static constexpr wchar_t letters[]=L"qwertyuiopasdfghjklzxcvbnm";
    inline static constexpr wchar_t marks[]=L"!@#$%^&*()[]{}<>+=|~\x60\\;:'\"";
    inline static constexpr wchar_t quick[]=L":+=()#%&\\'";
    bool caps=false,symbols=false;
    int hovered=-1;

    // The same rectangles drive pointer testing and painting. Gaps are inert.
    template<class F> void layout(F emit) const {
        for(int i=0;i<3;++i)emit(Computer+i,215+i*318,14,304,74);
        emit(Hide,1320,14,254,74);
        if(chinese){
            for(int i=0;i<6 && i<int(candidates.size());++i)
                if(!candidates[i].empty())emit(Candidate+i,342+i*166,102,154,80);
            if(!composition.empty()){emit(Prev,1344,102,109,80);emit(Next,1465,102,109,80);}
        }else for(int i=0;i<10;++i)emit(Quick+i,342+i*124,102,116,80);
        auto add=[&](int id,int row,int half,int span=2){emit(id,26+half*65,198+row*98,span*65-12,86);};
        for(int i=0;i<10;++i)add('0'+(i+1)%10,0,i*2);
        add(Back,0,20,4);
        add(Tab,1,0);
        for(int i=0;i<10;++i)add(Letter+i,1,2+i*2);
        add('/',1,22);
        add(Shift,2,0,3);
        for(int i=0;i<9;++i)add(Letter+10+i,2,3+i*2);
        add(Enter,2,21,3);
        add(Symbols,3,0,4);
        for(int i=0;i<7;++i)add(Letter+19+i,3,4+i*2);
        add(',',3,18);add('.',3,20);add('?',3,22);
        add(Language,4,0,4);add('@',4,4);add(' ',4,6,10);
        add('-',4,16);add('_',4,18);add(Left,4,20);add(Right,4,22);
    }
    std::wstring glyph(int id)const{
        if(id>=Letter&&id<Letter+26){
            int n=id-Letter;
            return std::wstring(1,symbols?marks[n]:wchar_t(letters[n]-(caps?32:0)));
        }
        if(id>=Quick&&id<Quick+10)return std::wstring(1,quick[id-Quick]);
        if(id>=32&&id<=126)return std::wstring(1,wchar_t(id));
        return {};
    }
    std::wstring label(int id)const{
        if(id>=Candidate&&id<Candidate+6)return candidates[id-Candidate];
        switch(id){
            case Computer:return L"电脑";case Android:return L"安卓应用";case Store:return L"商店搜索";
            case Hide:return L"隐藏键盘";case Shift:return symbols?L"ABC":caps?L"小写":L"大写";
            case Symbols:return symbols?L"abc":L"#+=";case Language:return chinese?L"切换英文":L"切换中文";
            case Back:return deleting?L"连删中":L"退格";case Tab:return L"Tab";
            case Enter:return target==2?L"搜索":L"回车";
            case Prev:return L"上页";case Next:return L"下页";
            case ' ':return chinese&&!composition.empty()&&!candidates.empty()?L"空格  ·  确认首选":L"空格";
            default:return glyph(id);
        }
    }
public:
    static bool backspace(int id){return id==Back;}
    bool deleting=false;
    int target=0;
    bool visible=false,dirty=true,chinese=false;
    std::wstring composition;
    std::vector<std::wstring> candidates;
    int hit(float u,float v)const{
        if(!(u>=0&&v>=0&&u<1&&v<1))return -1;
        const int x=int(u*1600),y=int(v*700);
        int found=-1;
        layout([&](int id,int l,int t,int w,int h){if(x>=l&&x<l+w&&y>=t&&y<t+h)found=id;});
        return found;
    }
    void pointer(int id){if(hovered!=id){hovered=id;dirty=true;}}
    std::wstring key(int id){
        bool valid=false;
        layout([&](int n,int,int,int,int){if(id==n)valid=true;});
        if(!valid)return {};
        if(id>=Computer&&id<=Store)return L"@target"+std::to_wstring(id-Computer);
        if(id>=Candidate&&id<Candidate+6)return L"@c"+std::to_wstring(id-Candidate);
        switch(id){
            case Shift:caps=symbols||!caps;symbols=false;dirty=true;return {};
            case Symbols:caps=false;symbols=!symbols;dirty=true;return {};
            case Hide:return L"@close";case Language:return L"@ime";
            case Back:return L"@back";case Tab:return L"@tab";case Enter:return L"@enter";
            case Left:return L"@left";case Right:return L"@right";
            case Prev:return L"@prev";case Next:return L"@next";
            default:return glyph(id);
        }
    }
    void paint(std::vector<unsigned char>& out){
        using namespace deskbar;
        out.resize(1600*700*4);
        Bitmap canvas(1600,700,6400,PixelFormat32bppARGB,out.data());
        Graphics g(&canvas);prepare(g);g.Clear(color(0x0c192b));
        text(g,L"输入到",111,50,36,ice,true,159);
        rect(g,26,102,302,80,16,0x12343f,0x26575e);
        auto mode=chinese?(composition.empty()?L"中文拼音":composition.c_str()):symbols?L"英文符号":caps?L"英文大写":L"英文小写";
        text(g,mode,177,141,35,mint,true,273);
        if(chinese&&candidates.empty())
            text(g,composition.empty()?L"输入拼音，按空格确认首选字词":L"暂无候选字词",839,141,33,muted,false,950);
        layout([&](int id,int l,int t,int w,int h){
            const float x=float(l),y=float(t),cx=x+w*.5f,cy=y+h*.5f;
            const bool tab=id>=Computer&&id<=Store,hover=id==hovered;
            const bool selected=(tab&&id==Computer+target)||id==Candidate;
            const bool special=(id>=256&&id<Quick)||id==' ';
            const unsigned bg=id==Back&&deleting?0x994436:selected?mint:hover?0x226074:id==Enter?0x2463a4:special?0x163049:0x20364e;
            const unsigned fg=selected?0x0b2634:(id==Language||id==Symbols||id==Shift)?mint:ice;
            rect(g,x,y,float(w),float(h),16,bg,hover?ice:selected?mint:id==Enter?0x438ed5:0x304c67,hover?4.f:2.f);
            Pen p(color(fg),4);p.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
            auto stroke=[&](float a,float b,float c,float d){line(g,p,cx+a,cy+b,cx+c,cy+d);};
            float offset=0;
            if(id==Left||id==Right){
                float sign=id==Left?-1.f:1.f;
                stroke(-21,0,21,0);stroke(21*sign,0,4*sign,-16);stroke(21*sign,0,4*sign,16);
                return;
            }else if(tab){
                offset=27;
                float ix=cx-(id==Computer?45.f:84.f);
                if(id==Store){g.DrawEllipse(&p,ix-17,cy-17,28.f,28.f);line(g,p,ix+8,cy+8,ix+21,cy+21);}
                else if(id==Computer){
                    rect(g,ix-22,cy-17,44,29,4,bg,fg,3.5f);
                    line(g,p,ix,cy+12,ix,cy+19);line(g,p,ix-11,cy+19,ix+11,cy+19);
                }else{
                    rect(g,ix-13,cy-20,26,40,5,bg,fg,3.5f);line(g,p,ix-3,cy+12,ix+3,cy+12);
                }
            }else if(id==Hide){
                offset=20;stroke(-99,-6,-85,8);stroke(-85,8,-71,-6);
            }else if(id==Back){
                offset=27;stroke(-91,0,-75,-17);stroke(-91,0,-75,17);
                stroke(-75,-17,-48,-17);stroke(-75,17,-48,17);stroke(-48,-17,-48,17);
                stroke(-71,-6,-59,6);stroke(-71,6,-59,-6);
            }
            const bool candidate=id>=Candidate&&id<Candidate+6;
            float maxWidth=float(w)-22-offset*2;
            if(deskui::english()&&id==Back)maxWidth=136;
            text(g,label(id).c_str(),cx+offset,cy-1,special?35.f:43.f,fg,true,maxWidth,!candidate);
        });
        dirty=false;
    }
};
