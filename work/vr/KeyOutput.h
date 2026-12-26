#pragma once
#include <windows.h>
#include "RuntimeTools.h"
#include <wincrypt.h>
#include <algorithm>
#include <condition_variable>
#include <deque>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <sstream>
#include <thread>
#include <utility>
#include <vector>
#include <chrono>
#ifdef DESK_FEATURE_DLL
#include "HostBridge.h"
#endif
#pragma comment(lib,"user32.lib")
#pragma comment(lib,"crypt32.lib")

namespace qdesk_keys {

struct Handle {
    HANDLE h=nullptr;
    Handle()=default;
    explicit Handle(HANDLE v):h(v) {}
    Handle(const Handle&)=delete;
    Handle& operator=(const Handle&)=delete;
    ~Handle(){reset();}
    bool valid() const { return h && h!=INVALID_HANDLE_VALUE; }
    void reset(HANDLE v=nullptr){if(h && h!=INVALID_HANDLE_VALUE) CloseHandle(h); h=v;}
};
// No permanent service. The persistent shell verifies the same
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
q2guard() {
 q2check && [ "$q2id" = "$1" ] || return 1
 app=$(am stack list | sed -n '/^RootTask id=[0-9][0-9]* .*displayId='"$q2id"' userId=0/,/^RootTask /s/^ *taskId=[0-9][0-9]*: [A-Za-z0-9_.]*\/.*userId=0 visible=true topActivity=ComponentInfo{\([A-Za-z0-9_.]*\)\/.*/\1/p' | head -n 1)
 [ -n "$app" ] && [ "$app" = "$2" ]
}
q2event() {
 case "$q2id" in ""|*[!0-9]*|0) return 1;; esac
 cmd input keyboard -d "$q2id" "$@"
}
q2line() {
 # Android mksh may resolve printf to an external toybox applet. In that
 # case use its built-in print, so the payload never becomes process argv.
 case "$(type printf 2>/dev/null)" in
  *builtin*|*built-in*) printf '%s\n' "$1";;
  *) case "$(type print 2>/dev/null)" in
      *builtin*|*built-in*) print -r -- "$1";;
      *) return 1;;
     esac;;
 esac
}
q2text() {
 case "$q2id" in ""|*[!0-9]*|0) return 1;; esac
 [ "$q2id" = "$1" ] && [ -n "$app" ] && [ "$app" = "$2" ] || return 1
 q2line "$3" | CLASSPATH=/data/local/tmp/questdesk-text-3.jar app_process / QuestText put "$1" "$2" >/dev/null 2>&1
}
)sh";
inline const std::filesystem::path& binPath(){
    static const std::filesystem::path path=[](){
        namespace fs=std::filesystem;
        wchar_t buf[4096]{};auto n=GetModuleFileNameW(nullptr,buf,4096);
        if(!n||n>=4096)return fs::path();
        auto dir=fs::path(buf).parent_path();
        std::error_code ec;
        if(fs::is_directory(dir/L"Link工具"/L"VR",ec))dir=dir/L"Link工具"/L"VR";
        return dir;
    }();
    return path;
}
inline bool pushTextHelper(){
    if(binPath().empty())return false;
    auto jar=binPath()/L"QuestText.jar";
    if(!std::filesystem::is_regular_file(jar))return false;
    auto cmd=aether::quest(L"push \""+jar.native()+L"\" /data/local/tmp/questdesk-text-3.jar");
    STARTUPINFOW si{};si.cb=sizeof(si);
    PROCESS_INFORMATION pi{};
    if(cmd.empty()||!CreateProcessW(aether::adb().c_str(),cmd.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,
                       nullptr,nullptr,&si,&pi))return false;
    Handle process(pi.hProcess),thread(pi.hThread);
    if(WaitForSingleObject(process.h,5000)!=WAIT_OBJECT_0){
        TerminateProcess(process.h,1);return false;
    }
    DWORD rc=1;
    return GetExitCodeProcess(process.h,&rc)&&rc==0;
}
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
    static std::string frame(const std::string& command){
        return command+" </dev/null && echo Q2_OK || echo Q2_FAIL\n";
    }
    bool call(const std::string& command,ULONGLONG timeout=1600){
        if(!write(frame(command))){close();return false;}
        return reply(timeout);
    }
    bool reply(ULONGLONG timeout){
        ULONGLONG start=GetTickCount64();
        std::string answer;
        while(GetTickCount64()-start<timeout && answer.size()<4096){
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

};


struct Special {const wchar_t* name;WORD vk;unsigned android;bool extended;};
inline constexpr Special special[]={
    {L"@back",VK_BACK,67,false},{L"@enter",VK_RETURN,66,false},{L"@tab",VK_TAB,61,false},
    {L"@left",VK_LEFT,21,true},{L"@right",VK_RIGHT,22,true}
};
inline const Special* key(const std::wstring& s){
    for(const auto& k:special)if(s==k.name)return &k;
    return nullptr;
}
inline bool printable(const std::wstring& s){
    if(s.empty()||s.size()>1024)return false;
    for(std::size_t i=0;i<s.size();++i){
        wchar_t c=s[i];
        if(c<32||(c>=0x7f&&c<=0x9f))return false;
        if(c>=0xd800&&c<=0xdbff){
            if(++i>=s.size()||s[i]<0xdc00||s[i]>0xdfff)return false;
        }else if(c>=0xdc00&&c<=0xdfff)return false;
    }
    return true;
}
inline bool ascii(const std::wstring& s){
    return !s.empty()&&s.size()<=96&&std::all_of(s.begin(),s.end(),[](wchar_t v){return v>=32&&v<=126;});
}
inline std::vector<INPUT> pcEvents(const std::wstring& s){
    std::vector<INPUT> result;
    if(!printable(s))return result;
    auto pair=[&](WORD vk,WORD unit,DWORD flags){
        INPUT a{};a.type=INPUT_KEYBOARD;
        a.ki.wVk=vk;a.ki.wScan=unit;a.ki.dwFlags=flags;
        result.push_back(a);a.ki.dwFlags|=KEYEVENTF_KEYUP;result.push_back(a);
    };
    if(auto k=key(s))pair(k->vk,0,k->extended?KEYEVENTF_EXTENDEDKEY:0);
    else for(wchar_t ch:s)pair(0,static_cast<WORD>(ch),KEYEVENTF_UNICODE);
    return result;
}
inline std::string encoded(const std::wstring& s){
    if(!ascii(s))return {};
    if(auto k=key(s))return "q2event keyevent "+std::to_string(k->android);
    // Only ASCII octal digits appear in generated shell literals. printf %b
    // reconstructs a single quoted argument, never shell program text.
    std::string command;
    for(std::size_t i=0;i<s.size();){
        if(i)command+=" && ";
        command+="q2event text \"$(printf '%b' '";
        int n=0;
        while(i<s.size()&&n<64){
            auto ch=static_cast<unsigned>(s[i++]);++n;
            command+="\\0";command+=char('0'+(ch>>6));
            command+=char('0'+((ch>>3)&7));command+=char('0'+(ch&7));
            // Android cmd input text reserves "%s" for a blank. Keep the
            // percent at the end of one argument to preserve literal "%s".
            if(ch=='%'&&i<s.size()&&s[i]=='s')break;
        }
        command+="')\"";
    }
    return command;
}
inline bool pkgOk(const std::string& p){
    return p.size()>2&&p.size()<=255&&p.front()!='.'&&p.back()!='.'&&
       p.find('.')!=std::string::npos&&p.find("..")==std::string::npos&&
       p.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._")==std::string::npos;
}
inline std::string textCommand(const std::wstring& s,int display,const std::string& pkg){
    if(display<=0||display>100000||!pkgOk(pkg)||s.size()>96||!printable(s)||ascii(s))return {};
    char utf8[96*3]{},b64[96*4+1]{};
    int n=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,s.data(),static_cast<int>(s.size()),
                              utf8,sizeof(utf8),nullptr,nullptr);
    DWORD count=sizeof(b64);
    if(n<=0||!CryptBinaryToStringA(reinterpret_cast<const BYTE*>(utf8),n,
            CRYPT_STRING_BASE64|CRYPT_STRING_NOCRLF,b64,&count))return {};
    return "q2text "+std::to_string(display)+" "+pkg+" '"+b64+"'";
}
inline std::string activePackage(int display){
    if(display<1||binPath().empty())return {};
    static const auto state=binPath()/L"live"/L"state.txt";
    Handle f(CreateFileW(state.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
        nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr));
    if(!f.valid())return {};
    char bytes[4096]{};DWORD n=0;if(!ReadFile(f.h,bytes,4095,&n,nullptr)||!n)return {};
    std::string row(bytes,n);auto lf=row.find_first_of("\r\n");
    if(lf==std::string::npos)return {};
    std::istringstream in(row.substr(0,lf));std::string cols[8];
    for(auto& c:cols)if(!std::getline(in,c,'\t'))return {};
    if(cols[0]=="0"||cols[2]!=std::to_string(display)||cols[5]!="0"||cols[7]!="1"||!pkgOk(cols[3]))return {};
    return cols[3];
}
} // namespace qdesk_keys

class KeyOutput final {
    struct Event {
        int display=0;
        std::string pkg;
        std::wstring text;
        ULONGLONG when=0,epoch=0,id=0,repeatOf=0;
    };
    std::mutex mutex;
    std::condition_variable queueReady;
    std::deque<Event> pending;
    std::thread worker;
    bool quit=false,bound=false,inFlight=false;
    std::wstring error;
    std::string app;
    int panel=0,lastTarget=-1;
    ULONGLONG epoch=0,sequence=0;
    // A hold belongs to exactly one explicit Android backspace press. A
    // subsequent press must never re-enable a cancelled/validating repeat.
    ULONGLONG hold=0;
    int holdPanel=0;
    std::string holdApp;
    void cancelHold(){
        hold=0;holdPanel=0;holdApp.clear();
        // A repeat is admitted only to an empty queue, so it is always first.
        if(!pending.empty()&&pending.front().repeatOf)pending.pop_front();
    }
    bool valid(const Event& e)const{
        return !quit&&e.epoch==epoch&&(!e.repeatOf||e.repeatOf==hold);
    }
    void discard(){
        cancelHold();++epoch;pending.clear();error.clear();
    }
    void work(){
        using namespace qdesk_keys;
        qdesk_keys::Shell shell;
        bool helperReady=false;
        while(true){
            Event e;
            {
                std::unique_lock<std::mutex> lock(mutex);
                if(!queueReady.wait_for(lock,std::chrono::seconds(5),[&](){return quit||!pending.empty();})){
                    lock.unlock();shell.close();continue;
                }
                if(quit)break;
                e=std::move(pending.front());pending.pop_front();inFlight=true;
                // Preserve each IME commit, including boundaries with ASCII keys.
                if(ascii(e.text)&&!key(e.text)){
                    while(!pending.empty()){
                        auto& next=pending.front();
                        if(next.epoch!=e.epoch||next.display!=e.display||next.pkg!=e.pkg||
                           !ascii(next.text)||key(next.text)||next.text.size()+e.text.size()>64||key(e.text+next.text))break;
                        e.text+=next.text;e.id=next.id;pending.pop_front();
                    }
                }
            }
            std::wstring result;
            try{
                const auto current=activePackage(e.display);
                const bool unicode=!ascii(e.text);
                const bool needsPush=unicode&&!helperReady;
                const auto guardCmd="q2guard "+std::to_string(e.display)+" "+e.pkg;
                if(current.empty()||current!=e.pkg||!pkgOk(e.pkg)||e.display<=0||
                    GetTickCount64()-e.when>4500)result=L"安卓目标已改变，请重新点选输入框";
                else if(!shell.open()||!shell.call(guardCmd))
                    result=L"没有检测到当前安卓应用，请重新点选输入框";
                else if(needsPush&&!pushTextHelper())
                    result=L"无法传送中文输入组件，请检查 USB 后重试";
                else if(needsPush&&!shell.call(guardCmd))
                    result=L"安卓目标已改变，请重新点选输入框";
                else {
                    if(needsPush)helperReady=true;
                    auto command=unicode?textCommand(e.text,e.display,e.pkg):encoded(e.text);
                    bool agreed=activePackage(e.display)==e.pkg;
                    auto lifetime=e.repeatOf?1200ULL:needsPush?8000ULL:4500ULL;
                    if(!agreed||command.empty()||GetTickCount64()-e.when>lifetime)
                        result=L"安卓输入已取消，请重新点选输入框";
                    else {
                        // The guard reply has drained the command pipe. Serialize
                        // only the small repeat write with release, never its ACK.
                        const auto line=e.repeatOf?shell.frame(command):std::string{};
                        bool sendNow=false,written=false;
                        {
                            std::lock_guard<std::mutex> guard(mutex);
                            sendNow=valid(e);
                            if(sendNow&&e.repeatOf)written=shell.write(line);
                        }
                        if(sendNow&&!(e.repeatOf?(written&&shell.reply(1600)):shell.call(command,unicode?4000:1600))){
                            if(unicode){
                                helperReady=false;
                                result=L"中文输入未确认，请检查安卓输入框和 USB 连接";
                            }else result=L"安卓输入失败，请检查 USB 连接";
                        }
                    }
                }
            }catch(...){result=L"安卓键盘暂时不可用";}
            if(!result.empty())shell.close();
            {
                std::lock_guard<std::mutex> guard(mutex);
                inFlight=false;
                if(valid(e)){
                    if(!result.empty()){
                        if(e.repeatOf)cancelHold();else discard();
                        error=std::move(result);
                    }
                    else if(e.id==sequence)error.clear();
                }
            }
        }
    }
public:
    KeyOutput()=default;
    KeyOutput(const KeyOutput&)=delete;
    KeyOutput& operator=(const KeyOutput&)=delete;
    ~KeyOutput(){
        {std::lock_guard<std::mutex> guard(mutex);quit=true;discard();}
        queueReady.notify_one();if(worker.joinable())worker.join();
    }
    void bind(int display,const std::string& package){
        std::lock_guard<std::mutex> guard(mutex);
        if(bound&&panel==display&&app==package)return;
        if(lastTarget==1)discard();
        bound=true;panel=display;app=package;
    }
    void clear(){
        std::lock_guard<std::mutex> guard(mutex);
        discard();lastTarget=-1;panel=0;app.clear();bound=false;
    }
    // Call at the UI repeat cadence. False means skipped; there is no backlog,
    // catch-up, or automatic retry. A new explicit @back press re-arms repeat.
    bool repeatBackspace(int display){
#ifdef DESK_FEATURE_DLL
        return deskhot::services->repeatBackspace(this,display);
#else
        std::lock_guard<std::mutex> guard(mutex);
        if(!hold)return false;
        if(quit||lastTarget!=1||display!=holdPanel||
           (bound&&(panel!=display||app!=holdApp))){
            cancelHold();return false;
        }
        if(inFlight||!pending.empty())return false;
        pending.push_back({display,holdApp,L"@back",GetTickCount64(),epoch,++sequence,hold});
        queueReady.notify_one();return true;
#endif
    }
    void stopRepeat(){
        std::lock_guard<std::mutex> guard(mutex);
        cancelHold();
    }
    std::wstring status(){
        std::lock_guard<std::mutex> guard(mutex);return error;
    }
    bool send(int target,const std::wstring& value,int display){
#ifdef DESK_FEATURE_DLL
        return deskhot::services->sendKey(this,target,value,display);
#else
        using namespace qdesk_keys;
        std::lock_guard<std::mutex> guard(mutex);
        cancelHold();
        if(lastTarget!=target){discard();lastTarget=target;}
        ++sequence;
        auto fail=[&](const wchar_t* why){error=why;return false;};
        if(target!=0&&target!=1)return fail(L"请选择输入目标");
        if(!printable(value))return fail(L"不支持此输入内容");
        if(target==0){
            auto inputs=pcEvents(value);
            if(inputs.empty()||!GetForegroundWindow())return fail(L"请先点选电脑输入框");
            auto count=static_cast<UINT>(inputs.size());
            if(SendInput(count,inputs.data(),sizeof(INPUT))!=count)
                return fail(L"电脑未接受输入，请检查前台窗口权限");
            error.clear();return true;
        }
        if(display<=0||display>100000)return fail(L"请先点选安卓应用输入框");
        if(value.size()>96)return fail(L"请分段输入，每次最多 96 个字符");
        auto current=bound?app:activePackage(display);
        if((bound&&panel!=display)||!pkgOk(current))return fail(L"请先点选安卓应用输入框");
        if(pending.size()>=32){discard();return fail(L"输入太快，请稍后重试");}
        if(!worker.joinable()){
            try{worker=std::thread(&KeyOutput::work,this);}catch(...){return fail(L"安卓键盘未能启动");}
        }
        pending.push_back({display,current,value,GetTickCount64(),epoch,sequence});
        if(value==L"@back"){hold=sequence;holdPanel=display;holdApp=current;}
        queueReady.notify_one();return true;
#endif
    }
};
