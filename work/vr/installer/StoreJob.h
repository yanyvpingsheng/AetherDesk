#pragma once
#include <windows.h>
#include "../RuntimeTools.h"
#include <cstdint>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include <utility>
#ifdef DESK_FEATURE_DLL
#include "../HostBridge.h"
#endif

class StoreJob final {
    using Path=std::filesystem::path;
    struct Task {
        std::mutex lock;
        bool changed=false,done=false;
        int progress=-1,code=-1;
        std::string msg,data;
        void update(int value,std::string label) {
            std::lock_guard<std::mutex> guard(lock);
            if(value!=progress||label!=msg){progress=value;msg=std::move(label);changed=true;}
        }
        void finish(int result,int value,std::string label,std::string text){
            std::lock_guard<std::mutex> guard(lock);
            msg=std::move(label);data=std::move(text);code=result;progress=value;done=changed=true;
        }
        void fail(const std::string& why) {finish(1,-1,why,"ERR\t"+why+"\n");}
    };
    struct Handle {
        HANDLE h;
        explicit Handle(HANDLE value=nullptr):h(value){}
        Handle(const Handle&)=delete;
        Handle& operator=(const Handle&)=delete;
        ~Handle(){close();}
        bool valid()const{return h!=nullptr&&h!=INVALID_HANDLE_VALUE;}
        void close(){if(valid())CloseHandle(h);h=nullptr;}
    };
    struct Attr {
        LPPROC_THREAD_ATTRIBUTE_LIST p=nullptr;
        std::vector<unsigned char> buffer;
        bool init(HANDLE* handles,size_t n){
            SIZE_T count=0;
            InitializeProcThreadAttributeList(nullptr,1,0,&count);
            if(!count)return false;
            buffer.resize(count);
            auto mem=reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(buffer.data());
            if(!InitializeProcThreadAttributeList(mem,1,0,&count))return false;
            p=mem;
            return UpdateProcThreadAttribute(p,0,PROC_THREAD_ATTRIBUTE_HANDLE_LIST,
                handles,n*sizeof(HANDLE),nullptr,nullptr)!=FALSE;
        }
        ~Attr(){if(p)DeleteProcThreadAttributeList(p);}
    };
    struct Status {
        DWORD indexHigh=0,indexLow=0;
        FILETIME time{};
        std::string raw;
        bool read(const Path& p){
            Handle f(CreateFileW(p.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
                nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr));
            if(!f.valid())return false;
            BY_HANDLE_FILE_INFORMATION info{};
            if(!GetFileInformationByHandle(f.h,&info)||info.nFileSizeHigh!=0||
               info.nFileSizeLow>65536||info.nFileSizeLow==0)return false;
            indexHigh=info.nFileIndexHigh;indexLow=info.nFileIndexLow;time=info.ftLastWriteTime;
            std::string bytes(info.nFileSizeLow,0);DWORD n=0;
            if(!ReadFile(f.h,bytes.data(),info.nFileSizeLow,&n,nullptr)||n!=info.nFileSizeLow)return false;
            raw=std::move(bytes);return true;
        }
        bool same(const Status& old)const{
            return indexHigh==old.indexHigh&&indexLow==old.indexLow&&
                CompareFileTime(&time,&old.time)==0&&raw==old.raw;
        }
        bool parse(std::string& kind,int& pct,std::string& label)const{
            auto line=raw.substr(0,raw.find_first_of("\r\n"));
            auto one=line.find('\t');if(one==std::string::npos)return false;
            auto two=line.find('\t',one+1);if(two==std::string::npos)return false;
            auto k=line.substr(0,one),v=line.substr(one+1,two-one-1);
            if(k!="busy"&&k!="ok"&&k!="error")return false;
            int progress=-1;
            if(v!="-1"){
                if(v.empty()||v.size()>3||v.find_first_not_of("0123456789")!=std::string::npos)return false;
                progress=0;for(char c:v)progress=10*progress+c-'0';if(progress>100)return false;
            }
            kind=std::move(k);pct=progress;label=line.substr(two+1);return true;
        }
    };
    std::shared_ptr<Task> active;
    static std::wstring quote(const std::wstring& s){
        std::wstring out=L"\"";std::size_t slashes=0;
        for(auto ch:s){
            if(ch==L'\\'){++slashes;continue;}
            if(ch==L'"')out.append(2*slashes+1,L'\\');else out.append(slashes,L'\\');
            out+=ch;slashes=0;
        }
        out.append(2*slashes,L'\\');out+=L'"';return out;
    }
    static bool hashOk(const std::string& v){
        return v.size()==64&&v.find_first_not_of("0123456789abcdefABCDEF")==std::string::npos;
    }
    static bool pkgOk(const std::wstring& v){
        return !v.empty()&&v.size()<=255&&v.front()!=L'.'&&v.back()!=L'.'&&
            v.find(L"..")==std::wstring::npos&&v.find_first_not_of(
                L"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._")==std::wstring::npos;
    }
    static bool drain(HANDLE in,std::string& result){
        constexpr size_t limit=8*1024*1024;
        if(!in||in==INVALID_HANDLE_VALUE)return true;
        DWORD avail=0;
        while(PeekNamedPipe(in,nullptr,0,nullptr,&avail,nullptr)&&avail){
            char buf[8192];DWORD n=0;
            DWORD want=avail>sizeof(buf)?DWORD(sizeof(buf)):avail;
            if(!ReadFile(in,buf,want,&n,nullptr)||!n)break;
            if(result.size()+n>limit)return false;
            result.append(buf,n);
        }
        return true;
    }
    static void run(Task& t,const Path& base,const std::string& verb,
                    const std::wstring& arg,const std::string& hash){
        bool java=verb=="sync"||verb=="download";
        auto exe=java?aether::java():(base/L"Apk.exe");
        auto store=base/L"store";auto jar=base/L"Store.jar";auto status=store/L"status.tsv";
        if(!std::filesystem::is_regular_file(exe))return t.fail(java?"找不到商店所需的 Java 环境":"找不到 APK 安装助手");
        if(java&&!std::filesystem::is_regular_file(jar))return t.fail("找不到商店组件 Store.jar");
        Status old,last;
        std::wstring cmd=quote(exe.native());
        if(java){
            std::filesystem::create_directories(store);old.read(status);
            cmd+=L" -Xmx512m -jar "+quote(jar.native());
        }
        cmd+=L" "+std::wstring(verb.begin(),verb.end());
        if(java)cmd+=L" "+quote(store.native());
        if(verb=="download"||verb=="probe"||verb=="install")cmd+=L" "+quote(arg);
        if(verb=="download"||verb=="install")cmd+=L" "+std::wstring(hash.begin(),hash.end());
        if(cmd.size()>32760)return t.fail("文件路径过长");
        Handle readEnd,writeEnd,nullIn,nullOut,process,thread;
        SECURITY_ATTRIBUTES sa{sizeof(sa),nullptr,TRUE};
        STARTUPINFOEXW si{};si.StartupInfo.cb=sizeof(si);
        si.StartupInfo.dwFlags=STARTF_USESHOWWINDOW|STARTF_USESTDHANDLES;
        si.StartupInfo.wShowWindow=SW_HIDE;
        nullIn.h=CreateFileW(L"NUL",GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,&sa,OPEN_EXISTING,0,nullptr);
        nullOut.h=CreateFileW(L"NUL",GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,&sa,OPEN_EXISTING,0,nullptr);
        if(!nullIn.valid()||!nullOut.valid())return t.fail("无法建立进程通道");
        if(!java&&(!CreatePipe(&readEnd.h,&writeEnd.h,&sa,65536)||
                   !SetHandleInformation(readEnd.h,HANDLE_FLAG_INHERIT,0)))return t.fail("无法建立安装助手通道");
        si.StartupInfo.hStdInput=nullIn.h;si.StartupInfo.hStdError=nullOut.h;
        si.StartupInfo.hStdOutput=java?nullOut.h:writeEnd.h;
        HANDLE keep[]={nullIn.h,nullOut.h,writeEnd.h};
        Attr attr;if(!attr.init(keep,java?2:3))return t.fail("无法限制进程句柄");
        si.lpAttributeList=attr.p;
        PROCESS_INFORMATION pi{};
        if(!CreateProcessW(exe.c_str(),cmd.data(),nullptr,nullptr,TRUE,
            CREATE_NO_WINDOW|EXTENDED_STARTUPINFO_PRESENT,nullptr,base.c_str(),&si.StartupInfo,&pi)){
            DWORD err=GetLastError();
            return t.fail("无法启动组件，Windows 错误码 "+std::to_string(err));
        }
        process.h=pi.hProcess;thread.h=pi.hThread;
        thread.close();writeEnd.close();nullIn.close();nullOut.close();
        std::string result,kind,note;int percent=-1;
        for(;;){
            auto state=WaitForSingleObject(process.h,java?100:30);
            if(java){
                Status next;
                if(next.read(status)&&!next.same(old)&&!next.same(last)&&next.parse(kind,percent,note)){
                    last=std::move(next);
                    if(kind=="busy")t.update(percent,note);
                }
            }else if(!drain(readEnd.h,result))return t.fail("安装助手返回的列表过大");
            if(state==WAIT_OBJECT_0)break;
            if(state!=WAIT_TIMEOUT)return t.fail("无法获得进程状态，请检查结果");
        }
        DWORD rc=1;
        if(!GetExitCodeProcess(process.h,&rc))return t.fail("无法核对进程结果");
        if(java){
            if(kind.empty()||kind=="busy")return t.fail("商店未返回完成状态，请重试");
            bool ok=rc==0&&kind=="ok";
            if(note.empty())note=ok?"已完成":"商店操作失败";
            return t.finish(ok?0:(rc==0?1:int(rc)),ok?100:percent,std::move(note),std::move(last.raw));
        }
        if(result.empty())return t.fail("未收到安装助手的结果，请检查设备状态");
        auto line=result.substr(0,result.find_first_of("\r\n"));
        bool success=rc==0&&(line=="OK"||line.rfind("OK\t",0)==0);
        std::string label;
        if(success){
            label=verb=="list"?"文件列表已刷新":verb=="probe"?"安装包已读取":"安装完成";
            if(verb=="install"){
                auto second=line.find('\t',3);
                if(second!=std::string::npos)label=line.substr(second+1);
            }
        }else label=line.rfind("ERR\t",0)==0?line.substr(4):"安装助手操作失败";
        t.finish(success?0:(rc?int(rc):1),success?100:-1,std::move(label),std::move(result));
    }
public:
    int percent=-1;
    std::string message,output;
    int exitCode=-1;
    StoreJob()=default;
    StoreJob(const StoreJob&)=delete;
    StoreJob& operator=(const StoreJob&)=delete;
    bool running()const{return bool(active);}
    bool start(const Path& base,const std::string& verb,const std::wstring& arg=L"",const std::string& hash=""){
#ifdef DESK_FEATURE_DLL
        return deskhot::services->storeStart(this,base.native(),verb,arg,hash);
#else
        if(active)return false;
        output.clear();percent=exitCode=-1;
        bool useFile=verb=="probe"||verb=="install";
        if(!base.is_absolute()||base.native().find(wchar_t(0))!=std::wstring::npos||
           (!useFile&&verb!="list"&&verb!="download"&&verb!="sync")||
           (useFile&&arg.empty())||arg.find_first_of(L"\r\n\t")!=std::wstring::npos||
           arg.find(wchar_t(0))!=std::wstring::npos||
           (verb=="download"&&!pkgOk(arg))||((verb=="install"||verb=="download")&&!hashOk(hash))){
            message="无效的操作参数";exitCode=1;return false;
        }
        message=verb=="probe"?"正在检查安装包":verb=="install"?"正在安装并核对结果":
                verb=="list"?"正在读取头显下载目录":verb=="sync"?"正在更新商店目录":"正在下载应用";
        try{
            active=std::make_shared<Task>();
            // The thread never accesses this object. Closing the VR view cannot
            // cancel or partially roll back a user-confirmed package install.
            std::thread([task=active,base,verb,arg,hash](){
                try{run(*task,base,verb,arg,hash);}
                catch(...){task->fail("操作失败，请检查目录和设备连接");}
            }).detach();
        }catch(...){active.reset();exitCode=1;message="无法启动后台任务";return false;}
        return true;
#endif
    }
    bool poll(){
#ifdef DESK_FEATURE_DLL
        return deskhot::services->storePoll(this);
#else
        auto task=active;
        if(!task)return false;
        std::unique_lock<std::mutex> guard(task->lock,std::try_to_lock);
        if(!guard||!task->changed)return false;
        task->changed=false;
        percent=task->progress;message=task->msg;
        if(task->done){exitCode=task->code;output=std::move(task->data);active.reset();}
        return true;
#endif
    }
};
