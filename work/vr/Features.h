#pragma once
#include "Input.h"
#include "Battery.h"

// Shared by the embedded fallback and the reloadable module. A feature gets
// borrowed references for one synchronous call only. No XR objects cross here.
namespace deskhot {
enum class Task : unsigned { Advance, Poll, Bar, Keyboard, Rail, Shop, Badge };
using Pixels = std::vector<unsigned char>;
struct Request {
    Task task;
    Control& c;
    Pixels* pixels=nullptr;
    Hands* hands=nullptr;
    Battery* battery=nullptr;
    Pose head{IQ,{}};
    float dt=0;
    bool test=false,armed=false,warn=false,pcOk=false;
    int digit=0;
};
using Run=bool (*)(Request&) noexcept;

inline void drawBar(Request& r,Pixels& pix){
    auto& c=r.c;
    const int pressed=c.down==2?c.pressed:-1;
    if(c.shutter.mode!=Shutter::Closed){
        pix.resize(deskbar::width*deskbar::height*4);
        c.shutter.top(pix,c.hover,pressed);
    }else if(updateui::open(c.featureState)){
        updateui::draw(pix,c.featureState,c.hover,pressed);
        return;
    }else if(c.sceneMenu){
        qscene::menu::draw(pix,c.scene,c.hover,pressed,r.warn?c.warning:std::wstring{},qscene::menu::group(c.featureState,c.scene));
    }else if(c.mods.open){
        deskmods::menu::draw(pix,c.mods,c.hover,pressed,r.warn?c.warning:std::wstring{});
    }else{
      paintBar(pix,c.hover,pressed,c.layout.swapped,r.armed,r.pcOk,c.ready[1],&c.mods);
      if(r.warn){
        using namespace deskbar;
        Gdiplus::Bitmap bmp(2048,208,8192,PixelFormat32bppARGB,pix.data());
        Gdiplus::Graphics g(&bmp);prepare(g);
        deskmods::menu::note(g,c.warning,{16,15,580,178});
      }
    }
    r.battery->paint(pix,c.kb.visible,c.powerDetails&&!c.sceneMenu&&!c.mods.open&&c.shutter.mode==Shutter::Closed&&!r.warn,c.hover==11);
}
inline void feature(Request& r){
    auto& c=r.c;
    switch(r.task){
    case Task::Advance: c.advance(r.head,*r.hands,r.dt);break;
    case Task::Poll: c.phone.poll(!r.test);break;
    case Task::Bar: drawBar(r,*r.pixels);break;
    case Task::Keyboard: c.kb.paint(*r.pixels);break;
    case Task::Rail: c.phone.paint(*r.pixels);break;
    case Task::Shop: c.phone.market.paint(*r.pixels);break;
    case Task::Badge: Shutter::badge(*r.pixels,r.digit);break;
    }
}
inline bool correctSize(const Request& r){
    if(!r.pixels)return true;
    size_t bytes=r.pixels->size();
    switch(r.task){
    case Task::Bar:return bytes==2048*312*4;
    case Task::Keyboard:return bytes==1600*700*4;
    case Task::Rail:return bytes==size_t(r.c.phone.width())*768*4;
    case Task::Shop:return bytes==Market::W*Market::H*4;
    case Task::Badge:return bytes==672*144*4;
    default:return false;
    }
}
struct UI {
    Run run=nullptr;
    bool fault=false;
    void call(Request& r){
        if(run&&!fault){
            if(run(r)&&correctSize(r))return;
            // Do not replay input or file operations after a partial failure.
            fault=true;
            if(!r.pixels){if(r.task==Task::Advance)r.c.cancel();return;}
            r.pixels->clear();
        }
        feature(r);
        if(!correctSize(r))throw std::runtime_error("Invalid embedded panel size");
    }
    void advance(Control& c,Pose head,Hands& hands,float dt){
        Request r{Task::Advance,c};r.head=head;r.hands=&hands;r.dt=dt;call(r);
    }
    void poll(Control& c,bool test){
        Request r{Task::Poll,c};r.test=test;call(r);
    }
    void panel(Control& c,Task t,Pixels& data,int digit=0){
        Request r{t,c,&data};r.digit=digit;call(r);
    }
    void bar(Control& c,Pixels& data,Battery& b,bool armed,bool warn,bool pcOk){
        Request r{Task::Bar,c,&data};r.battery=&b;r.armed=armed;r.warn=warn;r.pcOk=pcOk;call(r);
    }
};
} // namespace deskhot
