#include "DirectTouch.h"
#include "RuntimeTools.h"
#include <dwmapi.h>
#include <tlhelp32.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <filesystem>
#include <mutex>
#include <thread>
#include <utility>
#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "user32.lib")

namespace {
namespace fs = std::filesystem;
using namespace std::chrono_literals;

constexpr int AndroidW=480, AndroidH=768;

struct Handle {
    HANDLE h=nullptr;
    Handle()=default;
    explicit Handle(HANDLE v):h(v) {}
    Handle(const Handle&)=delete;
    Handle& operator=(const Handle&)=delete;
    ~Handle(){reset();}
    void reset(HANDLE v=nullptr){if(h && h!=INVALID_HANDLE_VALUE) CloseHandle(h); h=v;}
};
// No local server or extra app_process. The persistent shell verifies the same
// overlay lease used by Display.cs and its matching scrcpy reader. The only
// selectable ID comes from this check. No fallback to the default display.
constexpr char Guard[]=R"sh(q2check() {
 q2id=
 candidate=$(dumpsys display | sed -n 's/^ *mBaseDisplayInfo=DisplayInfo{[^"]*"[^"]*", displayId \([1-9][0-9]*\)".*FLAG_TRUSTED.*real 480 x 768,.*rotation 0, state ON, type OVERLAY, uniqueId "overlay:1",.*density 192 (.*/\1/p')
 case "$candidate" in ""|*[!0-9]*|0) return 1;; esac
 [ "$(settings get global overlay_display_devices)" = "480x768/192,own_content_only" ] || return 1
 ps -A -o NAME,ARGS | grep -qE "^app_process +app_process / com[.]genymobile[.]scrcpy[.]Server 2[.]7 .* display_id=$candidate( |$)" || return 1
 q2id=$candidate
}
q2event() {
 case "$q2id" in ""|*[!0-9]*|0) return 1;; esac
 cmd input touchscreen -d "$q2id" "$@"
}
)sh";
struct Shell {
    Handle process,in,out;
    ~Shell(){close();}
    void close(){
        in.reset();
        if(process.h && WaitForSingleObject(process.h,240)==WAIT_TIMEOUT)
            TerminateProcess(process.h,1); // only our own short-lived adb shell client
        process.reset();out.reset();
    }
    bool write(const std::string& line){
        DWORD written=0;
        return in.h && WriteFile(in.h,line.c_str(),static_cast<DWORD>(line.size()),&written,nullptr)
            && written==line.size();
    }
    bool open(){
        if(process.h && WaitForSingleObject(process.h,0)==WAIT_TIMEOUT)return true;
        close();
        SECURITY_ATTRIBUTES sa{sizeof(sa),nullptr,TRUE};
        Handle readEnd,writeEnd;
        if(!CreatePipe(&readEnd.h,&in.h,&sa,4096) || !CreatePipe(&out.h,&writeEnd.h,&sa,4096) ||
           !SetHandleInformation(in.h,HANDLE_FLAG_INHERIT,0) || !SetHandleInformation(out.h,HANDLE_FLAG_INHERIT,0))return false;
        STARTUPINFOEXW si{};
        si.StartupInfo.cb=sizeof(si);
        si.StartupInfo.dwFlags=STARTF_USESTDHANDLES|STARTF_USESHOWWINDOW;
        si.StartupInfo.wShowWindow=SW_HIDE;
        si.StartupInfo.hStdInput=readEnd.h;
        si.StartupInfo.hStdOutput=si.StartupInfo.hStdError=writeEnd.h;
        SIZE_T bytes=0;
        InitializeProcThreadAttributeList(nullptr,1,0,&bytes);
        auto storage=std::make_unique<unsigned char[]>(bytes);
        si.lpAttributeList=reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(storage.get());
        if(!InitializeProcThreadAttributeList(si.lpAttributeList,1,0,&bytes))return false;
        HANDLE list[]={readEnd.h,writeEnd.h};
        PROCESS_INFORMATION pi{};
        auto cmd=aether::quest(L"shell -T");
        bool created=UpdateProcThreadAttribute(si.lpAttributeList,0,PROC_THREAD_ATTRIBUTE_HANDLE_LIST,
                         list,sizeof(list),nullptr,nullptr) &&
            !cmd.empty()&&CreateProcessW(aether::adb().c_str(),cmd.data(),nullptr,nullptr,TRUE,CREATE_NO_WINDOW|EXTENDED_STARTUPINFO_PRESENT,
                           nullptr,nullptr,&si.StartupInfo,&pi);
        DeleteProcThreadAttributeList(si.lpAttributeList);
        if(!created)return false;
        CloseHandle(pi.hThread);
        process.reset(pi.hProcess);
        return write(Guard);
    }
    bool call(std::string command){
        if(!write(command+" </dev/null && echo Q2_OK || echo Q2_FAIL\n")){close();return false;}
        ULONGLONG start=GetTickCount64();
        std::string answer;
        while(GetTickCount64()-start<1600 && answer.size()<4096){
            DWORD available=0;
            if(!PeekNamedPipe(out.h,nullptr,0,nullptr,&available,nullptr))break;
            if(!available){if(WaitForSingleObject(process.h,2)!=WAIT_TIMEOUT)break;continue;}
            char buf[512];
            DWORD n=0;
            if(!ReadFile(out.h,buf,(std::min)(available,DWORD(sizeof(buf))),&n,nullptr)||!n)break;
            answer.append(buf,n);
            if(answer.find("Q2_OK")!=std::string::npos)return true;
            if(answer.find("Q2_FAIL")!=std::string::npos)return false;
        }
        close();return false;
    }
    bool check(int expected){
        return expected>0 && open() && call("q2check && [ \"$q2id\" = "+std::to_string(expected)+" ]");
    }
};

enum class Op {Down,Move,Up,Cancel,Wheel};
struct Event {
    Op op;
    POINT pixel;
    int display;
    unsigned long long epoch;
    int wheel=0;
    bool valid()const {return display>0;}
};
std::string xy(POINT p){return std::to_string(p.x)+" "+std::to_string(p.y);}
struct Dispatch {
    std::mutex lock;
    std::condition_variable next;
    std::deque<Event> pending;
    bool closing=false;
    std::thread runner;
    ~Dispatch(){
        {std::lock_guard<std::mutex> guard(lock);closing=true;pending.clear();}
        next.notify_one();
        if(runner.joinable())runner.join();
    }
    void add(const Event& e){
        std::lock_guard<std::mutex> guard(lock);
        if(!runner.joinable()) runner=std::thread(&Dispatch::run,this);
        if(e.op==Op::Cancel || pending.size()>=32){
            pending.clear();auto stop=e;stop.op=Op::Cancel;pending.push_back(stop);
        } else if(!pending.empty() && e.op==pending.back().op && (e.op==Op::Move || e.op==Op::Wheel)) {
            pending.back()=e;
        } else pending.push_back(e);
        next.notify_one();
    }
    void run(){
        Shell shell;
        bool held=false;
        Event prev{};
        auto release=[&](){
            if(held) shell.call("q2event motionevent CANCEL "+xy(prev.pixel));
            held=false;
        };
        for(;;){
            Event e{};
            {
                std::unique_lock<std::mutex> guard(lock);
                if(!next.wait_for(guard,held?250ms:5000ms,[&]{return closing||!pending.empty();})){
                    guard.unlock();
                    if(!held)shell.close();else if(!prev.valid())release();
                    continue;
                }
                if(closing)break;
                e=pending.front();pending.pop_front();
            }
            if(e.op==Op::Cancel || !e.valid()){release();continue;}
            if(e.op==Op::Down || e.op==Op::Wheel){
                release();
                if(!shell.check(e.display) || !e.valid())continue;
                {
                    std::lock_guard<std::mutex> guard(lock);
                    if(closing || (!pending.empty() && pending.front().op==Op::Cancel))continue;
                }
                if(e.op==Op::Wheel){
                    // A brief finger scroll. Positive wheel motion pulls the content down.
                    LONG y=std::clamp(e.pixel.y,92L,675L);
                    std::string x=std::to_string(e.pixel.x);
                    shell.call("q2event swipe "+x+" "+std::to_string(y)+" "+x+" "+
                        std::to_string(y+(e.wheel>0?88:-88))+" 98");
                }else{
                    prev=e;
                    held=shell.call("q2event motionevent DOWN "+xy(e.pixel));
                }
            }else if(held && prev.epoch==e.epoch && prev.display==e.display){
                prev=e;
                if(e.op==Op::Move) {
                    if(!shell.call("q2event motionevent MOVE "+xy(e.pixel)))release();
                }else{
                    if(!shell.call("q2event motionevent UP "+xy(e.pixel)))release();
                    held=false;
                }
            }
        }
        release();
    }
};


}
struct DirectTouch::State {
    Dispatch dispatch;
    int display=0;
    bool held=false;
    ULONGLONG epoch=0;
    POINT last{};
    void send(Op op,POINT p,int wheel=0){dispatch.add({op,p,display,epoch,wheel});}
};
DirectTouch::DirectTouch():st(new State){}
DirectTouch::~DirectTouch(){cancel();}
void DirectTouch::attach(int id){
    if(id==st->display)return;
    cancel();st->epoch++;st->display=id;
}
bool DirectTouch::probe(){Shell sh;return sh.check(st->display);}
bool DirectTouch::down(POINT p){
    if(st->display<=0||st->held)return false;
    st->held=true;st->last=p;st->send(Op::Down,p);return true;
}
void DirectTouch::move(POINT p){
    if(!st->held||(st->last.x==p.x&&st->last.y==p.y))return;
    st->last=p;st->send(Op::Move,p);
}
void DirectTouch::up(){if(st->held){st->send(Op::Up,st->last);st->held=false;}}
void DirectTouch::cancel(){if(st->held){st->send(Op::Cancel,{});st->held=false;}}
void DirectTouch::scroll(POINT p,int delta){if(!st->held&&st->display>0&&delta)st->send(Op::Wheel,p,delta);}
