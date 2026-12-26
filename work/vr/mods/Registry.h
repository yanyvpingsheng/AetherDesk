#pragma once
#include "../hot/Loader.h"
#include "../scene/Files.h"
#include "ModApi.h"
#include <deque>
#include <atomic>
#include <map>
namespace deskmods {
namespace store=qscene::data;
inline bool idOk(const std::string& s){
    return !s.empty()&&s.size()<=40&&s.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_-")==std::string::npos;
}
struct Extension {
    deskhot::SignedLibrary library;
    const deskmod::Api* api=nullptr;
    void* state=nullptr;
    qscene::Options preset;
    bool dataOnly=false;
    std::atomic<bool> broken{false};
    ~Extension(){if(api&&api->destroy&&state)api->destroy(state);}
    bool create(ID3D11Device* gpu,const fs::path& path,const std::string& id,const std::string& digest){
        if(digest.empty()){
            preset=store::parse(store::read(path/L"preset.ini",8192,L"预设无效"));
            dataOnly=true;return true;
        }
        if(library.open(path,digest))return false;
        auto query=reinterpret_cast<deskmod::Query>(GetProcAddress(library.module,"QuestDeskMod"));
        if(!query)return false;
        api=query(deskmod::Version,sizeof(deskmod::Api));
        if(!api||!api->id||api->id!=id||!api->tick||!api->create||!api->destroy)return false;
        return api->create(gpu,&state);
    }
};
struct Entry {
    std::string id,token;
    std::wstring name;
    bool enabled=false,error=false;
    std::shared_ptr<Extension> ext;
};
using List=std::vector<Entry>;
inline bool saveEnabled(const fs::path& dir,bool enabled){
    if(!store::folder(dir))return false;
    auto tmp=dir/(L"switch-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64())+L".tmp");
    store::Handle f(CreateFileW(tmp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr));
    if(f.h==INVALID_HANDLE_VALUE)return false;
    DWORD n=0;bool ok=WriteFile(f.h,enabled?"1":"0",1,&n,nullptr)&&n==1;f.close();
    if(ok&&MoveFileExW(tmp.c_str(),(dir/L"enabled.txt").c_str(),MOVEFILE_WRITE_THROUGH|MOVEFILE_REPLACE_EXISTING))return true;
    DeleteFileW(tmp.c_str());return false;
}
class Registry{
    fs::path root;
    ComPtr<ID3D11Device> gpu;
    using Snapshot=std::shared_ptr<List>;
    Snapshot live,ready,retired;
    std::deque<std::pair<std::string,bool>> commands;
    std::mutex mutex;
    std::condition_variable wake;
    std::thread thread;
    bool quit=false;
    std::atomic<bool> saveFailure{false};
    uint64_t startTime=0;
    float time=0;
    Snapshot scan(const Snapshot& old){
        auto list=std::make_shared<List>();
        std::error_code ec;
        if(!store::folder(root))return old;
        for(fs::directory_iterator i(root,ec),end;!ec&&i!=end&&list->size()<64;i.increment(ec)){
            const auto& path=i->path();
            auto id=store::utf8(path.filename().wstring());
            if(!idOk(id)||!store::folder(path))continue;
            const Entry* prior=nullptr;
            if(old)for(const auto& v:*old)if(v.id==id){prior=&v;break;}
            auto digest=deskhot::files::marker(path);
            auto plain=store::stamp(path/L"preset.ini");
            if(digest.empty()&&!plain){if(prior)list->push_back(*prior);continue;}
            Entry item;item.id=id;item.name=store::wide(id);
            try{
                if(store::stamp(path/L"name.txt")){
                    auto label=store::wide(store::trim(store::read(path/L"name.txt",256,L"插件名无效")));
                    if(!label.empty()&&label.size()<=32&&label.find_first_of(L"\r\n\t")==std::wstring::npos)item.name=label;
                }
                if(store::stamp(path/L"enabled.txt"))
                    item.enabled=store::trim(store::read(path/L"enabled.txt",12,L"开关无效"))=="1";
                item.token=digest.empty()?"data-"+std::to_string(plain):digest+"-"+std::to_string(store::stamp(path/(digest+".sig")))+"-"+std::to_string(store::stamp(path/(digest+".dll")));
                if(prior&&prior->token==item.token&&prior->enabled==item.enabled){
                    item.ext=prior->ext;item.error=prior->error;
                }else if(item.enabled){
                    auto ext=std::make_shared<Extension>();
                    if(!ext->create(gpu.Get(),path,id,digest))throw store::Error{L"插件加载失败"};
                    item.ext=std::move(ext);
                }
            }catch(...){
                item.error=true;
                if(prior&&prior->enabled&&item.enabled)item.ext=prior->ext;
            }
            list->push_back(std::move(item));
        }
        if(ec)return old;
        std::sort(list->begin(),list->end(),[](auto& a,auto& b){return a.id<b.id;});
        if(old&&old->size()==list->size()&&std::equal(old->begin(),old->end(),list->begin(),[](auto& a,auto& b){
            return a.id==b.id&&a.name==b.name&&a.enabled==b.enabled&&a.token==b.token&&a.error==b.error&&a.ext==b.ext;
        }))return old;
        return list;
    }
    void work(){
        Snapshot prior;
        for(;;){
            Snapshot discard;
            std::deque<std::pair<std::string,bool>> jobs;
            {
                std::unique_lock<std::mutex> guard(mutex);
                if(prior)wake.wait_for(guard,std::chrono::milliseconds(720),[&]{return quit||retired||!commands.empty();});
                else if(!store::folder(root))wake.wait_for(guard,std::chrono::milliseconds(720));
                if(quit)return;
                discard=std::move(retired);jobs.swap(commands);
            }
            discard.reset();
            for(auto& op:jobs)if(!saveEnabled(root/op.first,op.second))saveFailure=true;
            auto result=scan(prior);
            if(result!=prior){
                prior=result;
                std::lock_guard<std::mutex> guard(mutex);std::swap(ready,result);
            }
        }
    }
    void request(const std::string& id,bool enabled){
        {std::lock_guard<std::mutex> guard(mutex);commands.emplace_back(id,enabled);}
        wake.notify_one();
    }
    void swap(Control& c){
        if(!deskhot::betweenActions(c))return;
        {
            std::unique_lock<std::mutex> guard(mutex,std::try_to_lock);
            if(!guard.owns_lock()||!ready||retired)return;
            retired=std::move(live);live=std::move(ready);
        }
        wake.notify_one();
        auto& panel=c.mods;panel.rows.clear();
        bool problem=false;
        for(auto& entry:*live){
            Row row;row.name=entry.name;row.enabled=entry.enabled;
            if(entry.error){problem=true;row.status=entry.ext?L"保留旧版":L"加载失败";}
            panel.rows.push_back(std::move(row));
        }
        panel.page=std::min(panel.page,std::max(0,(int(panel.rows.size())-1)/3));
        c.barDirty=true;
        if(problem)c.notice(L"部分插件未通过检查，其他功能可继续使用");
        TRACE("plugins refreshed count="<<live->size()<<" issue="<<problem);
    }
    void stopBad(Control& c,const Entry& e){
        if(e.ext->broken.exchange(true))return;
        request(e.id,false);c.notice(e.name+L" 运行出错，已停用");
    }
public:
    Registry()=default;
    Registry(const Registry&)=delete;
    ~Registry(){
        {std::lock_guard<std::mutex> guard(mutex);quit=true;}
        wake.notify_all();if(thread.joinable())thread.join();
    }
    void start(const fs::path& path,ID3D11Device* device){
        root=fs::absolute(path).lexically_normal();gpu=device;startTime=GetTickCount64();
        try{thread=std::thread([this]{try{work();}catch(...){saveFailure=true;}});}catch(...){saveFailure=true;}
    }
    void update(Control& c,Pose head){
        auto& panel=c.mods;
        int change=std::exchange(panel.toggle,-1),clicked=std::exchange(panel.action,-1);
        if(saveFailure.exchange(false))c.notice(L"无法保存插件状态，请检查插件文件夹");
        if(live&&change>=0&&change<int(live->size())){
            const auto& e=(*live)[change];request(e.id,!e.enabled);
        }
        if(change<0&&clicked<0)swap(c);
        if(!live)return;
        auto now=GetTickCount64();time=float((now-startTime)*.001);
        auto seat=c.layout.anchor;
        auto h=rot(inv(seat.orientation),head.position-seat.position);
        for(size_t i=0;i<live->size();i++){
            auto& e=(*live)[i];if(!e.ext||e.ext->broken)continue;
            auto& row=panel.rows[i];
            deskmod::Output out{};out.model=out.sky=out.weather=out.city=-1;
            auto& s=c.scene;
            deskmod::Frame frame{now,time,s.sky,s.weather,s.city,s.model,int(i)==clicked,s.seed,{h.x,h.y,h.z}};
            if(e.ext->dataOnly){
                wcscpy_s(out.button,L"应用");
                if(frame.clicked){s=e.ext->preset;c.sceneDirty=c.barDirty=true;}
            }else if(!e.ext->api->tick(e.ext->state,&frame,&out)){stopBad(c,e);continue;}
            out.status[47]=out.button[15]=out.message[63]=0;
            if(e.error)wcscpy_s(out.status,L"保留旧版");
            if(row.button!=out.button||row.status!=out.status){
                row.button=out.button;row.status=out.status;c.barDirty=true;
            }
            if(out.message[0])c.notice(out.message);
            if(out.sky!=-1||out.city!=-1||out.weather!=-1||out.model!=-1||out.nextCity){
                if(out.sky>=0&&out.sky<=3)s.sky=out.sky;
                if(out.weather>=0&&out.weather<=2)s.weather=out.weather;
                if(out.city>=0&&out.city<=2)s.city=out.city;
                if(out.model==0||out.model==1)s.model=out.model==1;
                if(out.nextCity){++s.seed;if(!s.city)s.city=1;}
                c.sceneDirty=c.barDirty=true;
            }
        }
    }
    void draw(Control& c,ID3D11RenderTargetView* target,int w,int h,int eye,const XrView& view){
        if(!live)return;
        auto a=c.layout.anchor;auto q=mul(inv(a.orientation),view.pose.orientation);
        auto p=rot(inv(a.orientation),view.pose.position-a.position);
        auto& f=view.fov;
        deskmod::Eye e{target,w,h,eye,{p.x,p.y,p.z},{q.x,q.y,q.z,q.w},{f.angleLeft,f.angleRight,f.angleUp,f.angleDown},time};
        for(auto& item:*live){
            auto& x=item.ext;if(!x||x->broken||x->dataOnly||!x->api->draw)continue;
            if(!x->api->draw(x->state,&e))stopBad(c,item);
        }
    }
};
}
