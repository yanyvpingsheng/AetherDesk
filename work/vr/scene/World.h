#pragma once
#include "../hot/Loader.h"
#include "Files.h"
#include "Api.h"
#include <atomic>
namespace qscene {
using Module=std::shared_ptr<deskhot::Image>;
struct Picture {
    Module owner;
    Options settings;
    void* handle=nullptr;
    Picture()=default;
    Picture(const Picture&)=delete;
    ~Picture(){if(handle)owner->scene->destroy(handle);}
    void prepare(ID3D11Device* device,const fs::path& root,const Module& plugin,const Options& o){
        owner=plugin;settings=o;
        if(!owner){if(o.enabled())throw data::Error{L"请先加载可用的场景模块"};return;}
        std::string obj,extra;
        Look look;
        std::vector<unsigned char> tex;
        unsigned w=0,h=0;
        if(o.model)obj=data::read(root/L"model.obj",12*1024*1024,L"无法读取 model.obj");
        auto optionsFile=root/L"extra.txt";
        if(data::stamp(optionsFile))extra=data::read(optionsFile,256*1024,L"附加场景数据无效");
        if(!o.pack.empty()){
            auto p=root/L"packs"/o.pack;
            if(!data::validPack(o.pack)||!data::folder(root/L"packs")||!data::folder(p))
                throw data::Error{L"未找到所选光影包"};
            look=data::parseLook(data::read(p/L"look.ini",16384,L"光影包缺少 look.ini"));
            if(look.texture>0){
                auto png=data::read(p/L"tile.png",16*1024*1024,L"光影包缺少 tile.png");
                if(!data::decode(png,tex,w,h))throw data::Error{L"贴图无效或超过 2048 像素"};
            }
        }
        Source s{device,settings,root,obj,extra,look,tex,w,h};
        int code=plugin->scene->prepare(s,&handle);
        if(code==1)throw data::Error{L"模型格式无效，已保留原场景"};
        if(code)throw data::Error{L"新场景未能加载，已保留原场景"};
    }
};
class World {
    using Pic=std::unique_ptr<Picture>;
    using List=std::vector<std::wstring>;
    struct Reply {
        uint64_t serial=0;
        Pic picture;
        const wchar_t* error=nullptr;
    };
    fs::path root;
    ComPtr<ID3D11Device> device;
    std::mutex lock;
    std::condition_variable changed;
    std::thread worker;
    bool stopping=false,post=false,listed=false;
    uint64_t serial=0;
    Module requested;
    Options next;
    bool saveNext=false;
    List library;
    Reply done;
    Pic live,retired;
    bool disabled=false;
    ULONGLONG clock=0;
    float seconds=0;
    using Stamps=std::array<uint64_t,4>;
    Stamps stamps(const Options& o)const{
        auto pack=root/L"packs"/o.pack;
        return {o.model?data::stamp(root/L"model.obj"):0,
            o.pack.empty()?0:data::stamp(pack/L"look.ini"),
            o.pack.empty()?0:data::stamp(pack/L"tile.png"),data::stamp(root/L"extra.txt")};
    }
    void run(){
        Module current;
        Options chosen;
        uint64_t n=0,iniSeen=0;
        bool save=false;
        List known;
        Stamps seen{};
        for(;;){
            Pic discard;
            bool force=false,fromUi=false;
            {
                std::unique_lock<std::mutex> guard(lock);
                changed.wait_for(guard,std::chrono::milliseconds(540),[&]{return post||stopping||retired;});
                if(stopping)return;
                discard=std::move(retired);
                if(post){
                    post=false;n=serial;current=requested;force=true;
                    fromUi=saveNext;
                    if(fromUi){chosen=next;save=true;saveNext=false;}
                }
            }
            discard.reset();
            Reply result;result.serial=n;
            try{
                auto available=data::packs(root);
                if(available!=known){
                    known=available;
                    std::lock_guard<std::mutex> guard(lock);
                    library=std::move(available);listed=true;
                }
                uint64_t cfg=data::stamp(root/L"scene.ini");
                if(!fromUi&&!save&&cfg!=iniSeen){
                    iniSeen=cfg;
                    chosen=data::parse(data::read(root/L"scene.ini",16384,L"场景设置暂时不可读"));force=true;
                }
                auto times=stamps(chosen);
                if(!force&&times==seen)continue;
                seen=times;
                auto build=std::make_unique<Picture>();
                build->prepare(device.Get(),root,current,chosen);
                if(stamps(chosen)!=times){
                    // Assets changed during preparation. Never submit a mixed set.
                    if(save){std::lock_guard<std::mutex> guard(lock);if(serial==n){post=saveNext=true;next=chosen;}}
                    continue;
                }
                {std::lock_guard<std::mutex> guard(lock);if(stopping)return;if(serial!=n)continue;}
                if(save){
                    if(data::save(root,chosen))iniSeen=data::stamp(root/L"scene.ini");
                    else result.error=L"本次场景已切换，但设置未保存";
                    save=false;
                }else if(data::stamp(root/L"scene.ini")!=cfg)continue;
                result.picture=std::move(build);
            }catch(const data::Error& e){result.error=e.text;}
             catch(...){result.error=L"场景加载失败，已保留原画面";}
            if(!result.picture)save=false;
            {
                std::lock_guard<std::mutex> guard(lock);
                if(stopping)return;
                if(serial==n)std::swap(done,result);
            }
        }
    }
    void background()noexcept{
        HRESULT com=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
        try{run();}catch(...){failed=true;}
        if(SUCCEEDED(com))CoUninitialize();
    }
    std::atomic<bool> failed{false};
public:
    World()=default;
    World(const World&)=delete;
    ~World(){
        {std::lock_guard<std::mutex> guard(lock);stopping=true;}
        changed.notify_all();
        if(worker.joinable())worker.join();
    }
    void start(const fs::path& path,ID3D11Device* gpu){
        root=path;device=gpu;clock=GetTickCount64();
        try{worker=std::thread(&World::background,this);}catch(...){failed=true;}
    }
    const Picture* active()const noexcept{return live.get();}
    void update(Control& c,const Module& plug){
        if(failed.exchange(false))c.notice(L"场景热更新暂不可用");
        Reply received;
        {
            std::unique_lock<std::mutex> guard(lock,std::try_to_lock);
            if(!guard.owns_lock())return;
            if(plug!=requested||c.sceneDirty||serial==0){
                if(c.sceneDirty){next=c.scene;saveNext=true;c.sceneDirty=false;}
                requested=plug;++serial;post=true;changed.notify_one();
            }
            if(listed){c.scenePacks.swap(library);listed=false;c.barDirty=true;}
            if(!done.serial||retired||c.shutter.mode==Shutter::Countdown||c.shutter.busy||
               c.shutter.panel>=0||c.down>=0)return;
            std::swap(received,done);
            if(serial!=received.serial||!received.picture){
                retired=std::move(received.picture);
            }else{
                retired=std::move(live);live=std::move(received.picture);disabled=false;
            }
            changed.notify_one();
            if(serial!=received.serial)return;
        }
        c.scene=live?live->settings:Options{};c.barDirty=true;
        if(received.error)c.notice(received.error);
        TRACE("scene version="<<(live&&live->owner?live->owner->hash.substr(0,8):"builtin")
              <<" sky="<<c.scene.sky<<" city="<<c.scene.city<<" model="<<c.scene.model
              <<" weather="<<c.scene.weather<<" pack="<<bool(c.scene.pack.size())<<" error="<<bool(received.error));
    }
    void begin(Control& c,const Hands& hands,Pose head){
        seconds=float(double(GetTickCount64()-clock)*.001);
        if(!live||!live->handle||disabled)return;
        auto tick=live->owner->scene->frame;
        if(tick&&!tick(live->handle,Frame{c,hands,head,seconds})){
            disabled=true;c.notice(L"场景已暂停，已恢复原背景");
        }
    }
    bool original()const noexcept{
        return !live||!live->handle||disabled||!live->settings.sky;
    }
    bool draw(Control& c,ID3D11RenderTargetView* target,int w,int h,int eye,XrView view){
        if(!live||!live->handle||disabled)return true;
        // Transform into the seat's stationary local frame. Both eyes share
        // a scene, a clock and an anchor, never a head-locked panorama.
        auto& a=c.layout.anchor;auto inverse=inv(a.orientation);
        view.pose.orientation=mul(inverse,view.pose.orientation);
        view.pose.position=rot(inverse,view.pose.position-a.position);
        if(live->owner->scene->draw(live->handle,Eye{target,w,h,eye,view,seconds}))return true;
        disabled=true;c.notice(L"场景绘制失败，已恢复原背景");return false;
    }
};
}
