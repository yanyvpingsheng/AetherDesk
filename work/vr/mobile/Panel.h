#pragma once
#include "../Feeds.h"

// The host owns all sockets, worker threads and decoder state. Only a
// synchronous normalized position and action cross the feature DLL boundary.
template<class Device>class PersonalPanel {
    Device& device;
    Feeds& src;
    using Op=Control::MobileAction;
    static bool route(void* object,Op op,float u,float v,int delta){
        auto& d=*static_cast<Device*>(object);
        switch(op){
            case Op::Down:return d.down(u,v);
            case Op::Move:d.move(u,v);break;
            case Op::Up:d.up();break;
            case Op::Cancel:d.cancel();break;
            case Op::Scroll:d.scroll(u,v,delta);break;
        }
        return true;
    }
public:
    PersonalPanel(Device& d,Feeds& f):device(d),src(f){
        src.input.mobile={&device,&route};
    }
    PersonalPanel(const PersonalPanel&)=delete;
    ~PersonalPanel(){bind(nullptr,0,0);src.input.mobile={};}
    void bind(ID3D11ShaderResourceView* view,int w,int h){
        auto& c=src.input;auto& l=c.layout;
        constexpr int id=MobilePanel;
        bool ok=view&&w>0&&h>0;
        bool was=c.ready[id];
        if(was!=ok||(ok&&(c.sw[id]!=w||c.sh[id]!=h))){
            if(c.down==id)c.release(true);
            for(int k=0;k<2;k++){
                if(l.grip[k].id==id){l.release(k);c.persist();}
                if(c.finger[k].hit.panel==id)c.finger[k].hit={};
            }
            if(ok){
                c.sw[id]=w;c.sh[id]=h;l.aspect(id,w,h);
                if(!was&&c.pcWarn<=GetTickCount64())c.notice(L"手机画面已连接，请看右侧屏幕");
            }
            if(!ok&&c.shutter.panel==id)c.shutter.cancel();
            if(!ok&&was&&c.pcWarn<=GetTickCount64())c.notice(L"手机投屏已断开");
            TRACE("personal screen visible="<<ok<<" size="<<(ok?w:0)<<"x"<<(ok?h:0));
        }
        c.ready[id]=l.mobileShown=ok;
        src.tex[id]=ok?view:nullptr;
    }
    void update(){
        auto* view=device.update();
        bind(view,device.width(),device.height());
    }
};
