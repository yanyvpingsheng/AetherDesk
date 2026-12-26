#pragma once
#include "../Feeds.h"
#include "Contract.h"
#include "../scene/Api.h"
#include "../HostBindings.h"
#include "Verify.h"
#include <condition_variable>
#include <chrono>
#include <mutex>
#include <thread>
#include <memory>
#include <algorithm>

namespace deskhot {
namespace files {
struct Read {
    HANDLE h=INVALID_HANDLE_VALUE;
    Read()=default;
    Read(const Read&)=delete;
    Read& operator=(const Read&)=delete;
    ~Read(){if(h!=INVALID_HANDLE_VALUE)CloseHandle(h);}
    bool open(const fs::path& path,DWORD sharing=FILE_SHARE_READ,bool folder=false){
        h=CreateFileW(path.c_str(),folder?FILE_READ_ATTRIBUTES:GENERIC_READ,sharing,nullptr,
            OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT|(folder?FILE_FLAG_BACKUP_SEMANTICS:0),nullptr);
        BY_HANDLE_FILE_INFORMATION info{};
        return h!=INVALID_HANDLE_VALUE&&GetFileType(h)==FILE_TYPE_DISK&&
            GetFileInformationByHandle(h,&info)&&!(info.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)&&
            bool(info.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)==folder;
    }
    std::wstring path()const{
        wchar_t buf[4096]{};
        DWORD n=GetFinalPathNameByHandleW(h,buf,_countof(buf),FILE_NAME_NORMALIZED|VOLUME_NAME_DOS);
        return n&&n<_countof(buf)?std::wstring(buf,n):std::wstring();
    }
};
inline std::string marker(const fs::path& root){
    Read f;
    if(!f.open(root/L"current.txt",FILE_SHARE_READ|FILE_SHARE_DELETE))return {};
    char buf[65]{};DWORD n=0;
    if(!ReadFile(f.h,buf,sizeof(buf),&n,nullptr)||n!=64)return "invalid";
    std::string id(buf,n);
    return id.find_first_not_of("0123456789abcdef")==std::string::npos?id:"invalid";
}
} // namespace files

struct SignedLibrary {
    files::Read dll;
    HMODULE module=nullptr;
    std::string hash;
    ~SignedLibrary(){if(module)FreeLibrary(module);}
    SignedLibrary()=default;
    SignedLibrary(const SignedLibrary&)=delete;
    SignedLibrary& operator=(const SignedLibrary&)=delete;
    const char* open(const fs::path& dir,const std::string& id){
        if(id.size()!=64||id.find_first_not_of("0123456789abcdef")!=std::string::npos)return "marker";
        if(!dir.is_absolute()||dir.root_name().native().size()!=2)return "location";
        files::Read folder;
        if(!folder.open(dir,FILE_SHARE_READ|FILE_SHARE_WRITE,true))return "folder";
        const auto path=dir/(id+".dll");
        LARGE_INTEGER length{};
        if(!dll.open(path)||!GetFileSizeEx(dll.h,&length)||length.QuadPart<=0||length.QuadPart>32*1024*1024)
            return "file";
        const auto real=dll.path();
        if(real.empty()||_wcsicmp(real.c_str(),(std::wstring(L"\\\\?\\")+path.native()).c_str())!=0)
            return "location";
        if(!authentic(dll.h,dir/(id+".sig"),id))return "signature";
        // No plugin discovery, PATH or user-specified dependency search.
        module=LoadLibraryExW(real.c_str(),nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
        if(!module)return "load";
        hash=id;return nullptr;
    }
};
struct Image : SignedLibrary {
    Run run=nullptr;
    const qscene::Api* scene=nullptr;
    const char* load(const fs::path& dir,const std::string& id){
        if(auto error=open(dir,id))return error;
        auto entry=reinterpret_cast<Entry>(GetProcAddress(module,"QuestDeskFeature"));
        if(!entry)return "entry";
        run=entry(contract,sizeof(contract),&hostServices,&events);
        if(!run)return "contract or preflight";
        auto entry3d=reinterpret_cast<qscene::Query>(GetProcAddress(module,"QuestSceneV1"));
        scene=entry3d?entry3d(qscene::apiId,sizeof(qscene::Api)):nullptr;
        if(!scene||!scene->prepare||!scene->draw||!scene->destroy)return "scene contract";
        hash=id;
        return nullptr;
    }
};
struct Candidate {
    std::shared_ptr<Image> image;
    std::string hash;
    const char* error=nullptr;
    Candidate()=default;
    Candidate(const fs::path& root,const std::string& id):hash(id){
        try{
            image=std::make_shared<Image>();
            error=image->load(root,id);
        }catch(...){error="read";}
        if(error)image.reset();
    }
};
inline bool betweenActions(const Control& c){
    if(c.down>=0||c.owner>=0||c.back.next||c.shutter.mode!=Shutter::Closed||
       c.shutter.busy||c.shutter.panel>=0||c.phone.inImage||c.phone.market.held>=0||
       c.exitAt>GetTickCount64()||c.phone.exitCheck>GetTickCount64())return false;
    for(int i=0;i<2;i++){
        auto& f=c.finger[i];
        if(c.layout.grip[i].id>=0||f.trigger||f.grip||f.primary||f.secondary)return false;
    }
    return true;
}
// Only the render thread uses active/previous and the resident UI. The worker
// reads current.txt, verifies, loads, tests and disposes retired DLLs outside XR.
class Loader {
    fs::path root;
    std::shared_ptr<Image> active,previous,retired;
    Candidate waiting;
    std::thread worker;
    std::mutex lock;
    std::condition_variable wake;
    bool stop=false;
    unsigned interval;
    void watch(std::string seen) noexcept{
        for(;;){
            std::shared_ptr<Image> release;
            {
                std::unique_lock<std::mutex> guard(lock);
                wake.wait_for(guard,std::chrono::milliseconds(interval),[&]{return stop||retired;});
                if(stop)return;
                release=std::move(retired);
            }
            release.reset();
            try{
                auto id=files::marker(root);
                if(id.empty()||id==seen)continue;
                Candidate next(root,id);
                if(id!=files::marker(root))continue;
                seen=id;
                // Recheck after loading. A newer publication supersedes any
                // older change that was still waiting for a trigger release.
                std::lock_guard<std::mutex> guard(lock);
                std::swap(next,waiting);
            }catch(...){/* a disappearing directory must not disturb the session */}
        }
    }
    void reject(Feeds& src,const Candidate& c){
        TRACE("hot rejected "<<c.hash.substr(0,12)<<" reason="<<c.error<<" keeping="<<version());
        src.input.notice(L"更新未通过检查，已保留当前版本");
    }
public:
    explicit Loader(unsigned pollMs=750):interval(pollMs){}
    Loader(const Loader&)=delete;
    Loader& operator=(const Loader&)=delete;
    ~Loader(){
        {std::lock_guard<std::mutex> guard(lock);stop=true;}
        wake.notify_all();
        if(worker.joinable())worker.join();
    }
    std::string version()const{return active?active->hash:"embedded";}
    const std::shared_ptr<Image>& module()const noexcept{return active;}
    bool pending(){
        std::lock_guard<std::mutex> guard(lock);
        return !waiting.hash.empty();
    }
    void start(const fs::path& dir,Feeds& src){
        std::string id;
        try{
            root=fs::absolute(dir).lexically_normal();
            id=files::marker(root);
            if(!id.empty()){
                Candidate initial(root,id);
                if(initial.error)reject(src,initial);
                else{
                    active=std::move(initial.image);
                    src.ui.run=active->run;
                }
            }
            worker=std::thread(&Loader::watch,this,id);
            TRACE("hot ready version="<<version()<<" pid="<<GetCurrentProcessId());
        }catch(...){TRACE("hot watcher unavailable");}
    }
    // Call only between completed frames. Never wait for filesystem or loader
    // operations in the interactive loop, and never change code between eyes.
    bool tick(Feeds& src){
        auto& c=src.input;
        bool fallback=src.ui.fault;
        if(!fallback&&!betweenActions(c))return false;
        Candidate change;
        {
            std::unique_lock<std::mutex> guard(lock,std::try_to_lock);
            if(!guard.owns_lock()||retired)return false;
            if(fallback){
                retired=std::move(active);active=std::move(previous);
            }else{
                if(waiting.hash.empty())return false;
                std::swap(change,waiting);
                if(!change.error){
                    retired=std::move(previous);
                    previous=std::move(active);active=std::move(change.image);
                }
            }
        }
        if(change.error){reject(src,change);return false;}
        wake.notify_one();
        src.ui.run=active?active->run:nullptr;
        src.ui.fault=false;
        src.refreshUI();
        TRACE("hot "<<(fallback?"reverted":"applied")<<" version="<<version()<<" pid="<<GetCurrentProcessId());
        if(fallback)c.notice(L"新功能运行异常，已切回可用版本");
        else c.notice(L"功能已更新   ·   "+Market::wide(version().substr(0,8)));
        return true;
    }
};
} // namespace deskhot
