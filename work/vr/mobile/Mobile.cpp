#include <winsock2.h>
#include <ws2tcpip.h>
#include "Mobile.h"
#include <charconv>
#include <cmath>
#include <deque>
#include <string_view>
#include <windows.h>
#include "../RuntimeTools.h"
#include <wrl/client.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <mutex>
#include <sstream>
#include <stdexcept>
#include <thread>
#include <utility>
#include <vector>
#pragma warning(push)
#pragma warning(disable:4244)
extern "C" {
#include "../vendor/ffmpeg/libavcodec/avcodec.h"
#include "../vendor/ffmpeg/libavutil/frame.h"
}
#pragma warning(pop)
#pragma comment(lib,"ws2_32.lib")
#pragma comment(lib,"d3d11.lib")
#pragma comment(lib,"ole32.lib")
namespace {
using Microsoft::WRL::ComPtr;
namespace fs=std::filesystem;
constexpr int maxDim=1280;

using Bytes=std::vector<unsigned char>;
[[noreturn]] void fail(const char* why){throw std::runtime_error(why);}
void check(bool pass,const char* why){if(!pass)fail(why);}

bool dimensions(int w,int h){return w>=16&&w<=maxDim&&h>=16&&h<=maxDim&&!(w%2||h%2);}
struct Dll {
    HMODULE module;
    explicit Dll(const fs::path& path) : module(LoadLibraryExW(path.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32)){
        check(module!=nullptr,"缺少手机解码库");
    }
    ~Dll(){FreeLibrary(module);}
    template<class F> F api(const char* name) const{
        auto proc=GetProcAddress(module,name);check(proc!=nullptr,"Missing FFmpeg entry point");
        F f{};static_assert(sizeof(f)==sizeof(proc));std::memcpy(&f,&proc,sizeof(f));return f;
    }
};
struct Decoder {
    Dll util,codec;
#define Q2PROC(lib,f) decltype(&::f) f=lib.api<decltype(&::f)>(#f);
    Q2PROC(codec,avcodec_version) Q2PROC(util,avutil_version)
    Q2PROC(codec,avcodec_find_decoder) Q2PROC(codec,avcodec_alloc_context3)
    Q2PROC(codec,avcodec_open2) Q2PROC(codec,avcodec_send_packet)
    Q2PROC(codec,avcodec_receive_frame) Q2PROC(codec,avcodec_free_context)
    Q2PROC(codec,av_packet_alloc) Q2PROC(codec,av_packet_free)
    Q2PROC(codec,av_new_packet) Q2PROC(codec,av_packet_unref)
    Q2PROC(util,av_frame_alloc) Q2PROC(util,av_frame_unref) Q2PROC(util,av_frame_free)
#undef Q2PROC
    AVCodecContext* context=nullptr;
    AVPacket* packet=nullptr;
    AVFrame* frame=nullptr;
    explicit Decoder(const fs::path& bin) : util(bin/L"avutil-59.dll"),codec(bin/L"avcodec-61.dll"){
        check(avcodec_version()==LIBAVCODEC_VERSION_INT && avutil_version()==LIBAVUTIL_VERSION_INT,"Unexpected FFmpeg library version");
    }
    void open(){
        auto dec=avcodec_find_decoder(AV_CODEC_ID_H264);check(dec!=nullptr,"H264 decoder unavailable");
        context=avcodec_alloc_context3(dec);packet=av_packet_alloc();frame=av_frame_alloc();
        check(context&&packet&&frame,"Video allocator");
        context->flags|=AV_CODEC_FLAG_LOW_DELAY;context->thread_count=1;
        context->max_pixels=1536*1536;
        check(avcodec_open2(context,dec,nullptr)>=0,"Unable to start H264 decoder");
    }
    ~Decoder(){
        if(frame)av_frame_free(&frame);if(packet)av_packet_free(&packet);if(context)avcodec_free_context(&context);
    }
    static void convert(const AVFrame& f,Bytes& out){
        const int W=f.width,H=f.height;
        check(dimensions(W,H),"不支持的手机画面尺寸");
        check(f.format==AV_PIX_FMT_YUV420P||f.format==AV_PIX_FMT_YUVJ420P,"Unexpected H264 pixel format");
        check(f.data[0]&&f.data[1]&&f.data[2],"Invalid H264 picture data");
        out.resize(W*H*4);
        bool full=f.color_range==AVCOL_RANGE_JPEG||f.format==AV_PIX_FMT_YUVJ420P;
        bool hd=f.colorspace==AVCOL_SPC_BT709;
        const int yc=full?256:298,y0=full?0:16;
        const int r=full?(hd?403:359):(hd?459:409),b=full?(hd?475:454):(hd?541:516);
        const int gu=full?(hd?48:88):(hd?55:100),gv=full?(hd?120:183):(hd?136:208);
        auto clip=[](int v){return static_cast<unsigned char>(std::clamp(v>>8,0,255));};
        for(int y=0;y<H;y++){
            auto luma=f.data[0]+y*f.linesize[0],u=f.data[1]+(y/2)*f.linesize[1],v=f.data[2]+(y/2)*f.linesize[2];
            auto pixel=out.data()+y*W*4;
            for(int x=0;x<W;x+=2){
                int cb=(int)u[x/2]-128,cr=(int)v[x/2]-128;
                int blue=b*cb,green=-gu*cb-gv*cr,red=r*cr;
                for(int k=0;k<2;k++){
                    int y8=yc*((int)luma[x+k]-y0)+128;
                    pixel[0]=clip(y8+blue);pixel[1]=clip(y8+green);pixel[2]=clip(y8+red);pixel[3]=255;pixel+=4;
                }
            }
        }
    }
    template<class Publish>void decode(const Bytes& data,bool key,Bytes& pixels,Publish& publish){
        check(!data.empty()&&data.size()<=4194304,"Invalid H264 packet");
        check(av_new_packet(packet,static_cast<int>(data.size()))>=0,"AV packet allocation");
        std::memcpy(packet->data,data.data(),data.size());if(key)packet->flags|=AV_PKT_FLAG_KEY;
        int sent=avcodec_send_packet(context,packet);av_packet_unref(packet);
        check(sent>=0,"scrcpy H264 packet decoding");
        for(;;){
            int received=avcodec_receive_frame(context,frame);
            if(received==AVERROR(EAGAIN)||received==AVERROR_EOF)return;
            check(received>=0,"H264 frame decoding");
            int w=frame->width,h=frame->height;
            convert(*frame,pixels);av_frame_unref(frame);publish(pixels,w,h);
        }
    }
};
struct Handle {
    HANDLE h{};
    ~Handle(){close();}
    void close(){if(h&&h!=INVALID_HANDLE_VALUE)CloseHandle(h);h=nullptr;}
};

std::string lower(std::string s){for(char& c:s)if(c>='A'&&c<='Z')c+=32;return s;}
bool digits(std::string_view s,int maxLen,int& result){
    if(s.empty()||s.size()>size_t(maxLen)||s.find_first_not_of("0123456789")!=s.npos)return false;
    auto end=s.data()+s.size();auto r=std::from_chars(s.data(),end,result);
    return r.ec==std::errc()&&r.ptr==end;
}
bool headset(const std::string& text){
    auto s=lower(text);
    return s.find("quest")!=s.npos||s.find("oculus")!=s.npos||
           s.find("hollywood")!=s.npos;
}
bool endpoint(const std::string& raw){
    if(raw.empty()||raw.size()>200||headset(raw))return false;
    auto folded=lower(raw);std::string_view s=folded;
    if(s.substr(0,4)=="adb-"){
        if(s.back()=='.')s.remove_suffix(1);
        if(s.size()>6&&s.substr(s.size()-6)==".local")s.remove_suffix(6);
        constexpr std::string_view suffix="._adb-tls-connect._tcp";
        if(s.size()<=4+suffix.size()||s.substr(s.size()-suffix.size())!=suffix)return false;
        s.remove_suffix(suffix.size());
        return s.size()<=164&&s.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")==s.npos;
    }
    int ip[4]{},port=0;
    for(int i=0;i<4;i++){
        auto d=s.find(i==3?':':'.');
        if(d==s.npos||(d>1&&s.front()=='0')||!digits(s.substr(0,d),3,ip[i])||ip[i]>255)return false;
        s.remove_prefix(d+1);
    }
    return (ip[0]==10||(ip[0]==172&&ip[1]>=16&&ip[1]<=31)||(ip[0]==192&&ip[1]==168))
           &&digits(s,5,port)&&s.front()!='0'&&port>=1&&port<=65535;
}
bool serialOk(const std::string& s){
    auto test=lower(s);
    return !s.empty()&&s.size()<=128&&s.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_.-")==s.npos
        &&test!="unknown"&&test!="null"&&!headset(s);
}
std::string line(std::istream& in){
    std::string l;std::getline(in,l);
    if(!l.empty()&&l.back()=='\r')l.pop_back();
    return l;
}
struct Peer {
    std::string address,serial;
    bool valid()const{return endpoint(address)&&serialOk(serial);}
    bool matches(const std::string& output)const{
        if(!valid())return false;
        std::istringstream in(output);
        if(line(in)!=serial)return false;
        auto model=lower(line(in)),maker=lower(line(in)),brand=lower(line(in)),product=lower(line(in));
        auto features=lower(line(in));
        return !model.empty()&&!maker.empty()&&!brand.empty()&&!product.empty()&&!in.fail()
            &&model!="null"&&model!="unknown"&&maker!="meta"&&brand!="meta"
            &&!headset(model)&&!headset(maker)&&!headset(brand)&&!headset(product)&&features.find("vr")==features.npos;
    }
};
Peer parsePeer(const std::string& raw){
    if(raw.empty()||raw.size()>1024||raw.find('\0')!=raw.npos)return {};
    std::istringstream in(raw);
    Peer p{line(in),line(in)};
    if(p.address.rfind("\xef\xbb\xbf",0)==0)p.address.erase(0,3);
    line(in); // optional model for the pairing UI; never passed to any process
    if(in.peek()!=std::char_traits<char>::eof())return {};
    return p.valid()?p:Peer{};
}
std::string readConfig(const fs::path& path){
    Handle file;
    file.h=CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
                       nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
    if(file.h==INVALID_HANDLE_VALUE||GetFileType(file.h)!=FILE_TYPE_DISK)return {};
    char data[1025];DWORD n=0;
    if(!ReadFile(file.h,data,sizeof(data),&n,nullptr)||n>=sizeof(data))return {};
    return std::string(data,n);
}
struct Lifetime {
    std::atomic<bool>& stop;
    const fs::path& file;
    const std::string& config;
    ULONGLONG next=0;
    void checkRun(bool force=false){
        if(stop.load())fail("已停止");
        auto now=GetTickCount64();
        if(force||now>=next){
            if(readConfig(file)!=config)fail("手机连接已变更");
            next=now+125;
        }
    }
};
struct AdbProcess {
    Handle proc,writePipe,readPipe;
    void open(const Peer& peer,const std::wstring& args){
        check(peer.valid(),"手机授权信息无效");
        check(!aether::adb().empty(),"ADB executable missing");
        SECURITY_ATTRIBUTES sa{sizeof(sa),nullptr,TRUE};Handle input,output;
        check(CreatePipe(&input.h,&writePipe.h,&sa,4096)&&CreatePipe(&readPipe.h,&output.h,&sa,4096)
            &&SetHandleInformation(writePipe.h,HANDLE_FLAG_INHERIT,0)&&SetHandleInformation(readPipe.h,HANDLE_FLAG_INHERIT,0),"ADB pipe creation");
        STARTUPINFOEXW si{};si.StartupInfo.cb=sizeof(si);si.StartupInfo.dwFlags=STARTF_USESTDHANDLES|STARTF_USESHOWWINDOW;
        si.StartupInfo.hStdInput=input.h;si.StartupInfo.hStdOutput=si.StartupInfo.hStdError=output.h;si.StartupInfo.wShowWindow=SW_HIDE;
        SIZE_T bytes=0;InitializeProcThreadAttributeList(nullptr,1,0,&bytes);
        auto attrs=std::make_unique<unsigned char[]>(bytes);
        si.lpAttributeList=reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(attrs.get());
        check(InitializeProcThreadAttributeList(si.lpAttributeList,1,0,&bytes)!=FALSE,"ADB process attributes");
        std::wstring cmd=std::wstring(L"\"")+aether::adb().native()+L"\""+L" -s "+std::wstring(peer.address.begin(),peer.address.end())+L" "+args;
        HANDLE list[2]={input.h,output.h};PROCESS_INFORMATION pi{};
        bool success=UpdateProcThreadAttribute(si.lpAttributeList,0,PROC_THREAD_ATTRIBUTE_HANDLE_LIST,list,sizeof(list),nullptr,nullptr)
            &&!cmd.empty()&&CreateProcessW(aether::adb().c_str(),cmd.data(),nullptr,nullptr,TRUE,CREATE_NO_WINDOW|EXTENDED_STARTUPINFO_PRESENT,nullptr,nullptr,&si.StartupInfo,&pi);
        DeleteProcThreadAttributeList(si.lpAttributeList);
        check(success,"Cannot run bundled ADB command");
        proc.h=pi.hProcess;CloseHandle(pi.hThread);
    }
    DWORD wait(DWORD ms){return WaitForSingleObject(proc.h,ms);}
    void drain(std::string& s){
        DWORD n=0;
        while(PeekNamedPipe(readPipe.h,nullptr,0,nullptr,&n,nullptr)&&n){
            char buf[2048];DWORD got=0;
            if(!ReadFile(readPipe.h,buf,std::min<DWORD>(sizeof(buf),n),&got,nullptr)||!got)return;
            if(s.size()<32768)s.append(buf,got);
        }
    }
    ~AdbProcess(){
        writePipe.close();if(proc.h&&wait(80)==WAIT_TIMEOUT)TerminateProcess(proc.h,1);
    }
};
std::string adb(const Peer& peer,const std::wstring& cmd,DWORD timeout=4000,Lifetime* life=nullptr){
    if(life)life->checkRun();
    AdbProcess p;p.open(peer,cmd);p.writePipe.close();auto end=GetTickCount64()+timeout;
    std::string s;
    do {
        p.drain(s);if(life)life->checkRun();
        check(GetTickCount64()<end,"手机连接超时");
    }while(p.wait(8)==WAIT_TIMEOUT);
    p.drain(s);DWORD code=1;GetExitCodeProcess(p.proc.h,&code);
    check(!code,"手机未连接，请检查无线调试和配对");return s;
}
struct Network {
    Network(){WSADATA data{};check(!WSAStartup(MAKEWORD(2,2),&data),"Cannot initialize Windows sockets");}
    ~Network(){WSACleanup();}
};

struct Socket {
    SOCKET s=INVALID_SOCKET;
    ~Socket(){close();}
    void close(){if(s!=INVALID_SOCKET)closesocket(s);s=INVALID_SOCKET;}
    bool connectTo(int port,bool dummy,Lifetime& life){
        close();s=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);if(s==INVALID_SOCKET)return false;
        u_long block=1;check(!ioctlsocket(s,FIONBIO,&block),"设置手机视频连接失败");
        sockaddr_in addr{};addr.sin_family=AF_INET;addr.sin_port=htons(static_cast<u_short>(port));
        addr.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
        if(connect(s,reinterpret_cast<sockaddr*>(&addr),sizeof(addr))!=0){
            if(WSAGetLastError()!=WSAEWOULDBLOCK)return false;
            fd_set wr{},ex{};FD_SET(s,&wr);FD_SET(s,&ex);timeval tv{0,90000};
            if(select(0,nullptr,&wr,&ex,&tv)<=0||!FD_ISSET(s,&wr))return false;
        }
        block=0;check(!ioctlsocket(s,FIONBIO,&block),"手机连接失败");
        DWORD ms=120;BOOL one=TRUE;
        setsockopt(s,SOL_SOCKET,SO_SNDTIMEO,reinterpret_cast<char*>(&ms),sizeof(ms));
        setsockopt(s,SOL_SOCKET,SO_RCVTIMEO,reinterpret_cast<char*>(&ms),sizeof(ms));
        setsockopt(s,IPPROTO_TCP,TCP_NODELAY,reinterpret_cast<char*>(&one),sizeof(one));
        if(!dummy)return true;
        // A successful TCP connect may precede the phone's localabstract
        // listener. Only the video socket receives the dummy byte.
        auto deadline=GetTickCount64()+1500;
        while(GetTickCount64()<deadline){
            life.checkRun();char marker=1;int n=recv(s,&marker,1,0);
            if(n==SOCKET_ERROR&&WSAGetLastError()==WSAETIMEDOUT)continue;
            return n==1&&marker==0;
        }
        return false;
    }
    void sendAll(const unsigned char* data,int size){
        while(size){
            int n=send(s,reinterpret_cast<const char*>(data),size,0);
            check(n>0,"手机控制连接已断开");
            data+=n;size-=n;
        }
    }
};
struct Forward {
    const Peer& peer;
    int port=0;
    void begin(const std::wstring& id,Lifetime& life){
        auto reply=adb(peer,L"forward tcp:0 localabstract:scrcpy_"+id,3500,&life);
        std::istringstream in(reply);
        while(in.good()){
            auto value=line(in);int p=0;
            if(digits(value,5,p)&&p>0&&p<=65535)port=p;
        }
        check(port!=0,"未能建立手机专用转发");
    }
    void close()noexcept{
        if(port){
            int mine=std::exchange(port,0);
            try{adb(peer,L"forward --remove tcp:"+std::to_wstring(mine),240);}catch(...){}
        }
    }
    ~Forward(){close();}
};
struct Jar {
    const Peer& peer;
    std::wstring path;
    bool owned=false;
    ~Jar(){if(owned)try{adb(peer,L"shell -T rm -f "+path,260);}catch(...){}}
};
constexpr wchar_t probe[]=LR"(shell -T "getprop ro.serialno; getprop ro.product.model; getprop ro.product.manufacturer; getprop ro.product.brand; getprop ro.product.device; getprop ro.build.characteristics")";
std::wstring serverCommand(const Peer& peer,const std::wstring& sid,const std::wstring& jar){
    check(peer.valid(),"手机授权无效");
    const auto sn=std::wstring(peer.serial.begin(),peer.serial.end());
    return L"shell -T \"[ $(getprop ro.serialno) = '"+sn+L"' ] || exit 1; CLASSPATH="+jar+
        L" app_process / com.genymobile.scrcpy.Server 5.2 scid="+sid+
        L" log_level=warn video_bit_rate=4800000 audio=false max_size=1280 max_fps=30 display_id=0"
        L" clipboard_autosync=false cleanup=false power_on=false power_off_on_close=false stay_awake=false"
        L" control=true video_codec=h264 tunnel_forward=true send_device_meta=false"
        L" send_frame_meta=true send_stream_meta=true send_dummy_byte=true"
        L" </dev/null & svc=$!; trap 'kill $svc 2>/dev/null; wait $svc 2>/dev/null; rm -f "+jar+
        L"' EXIT; trap 'exit 0' HUP INT TERM; read quit\"";
}
uint32_t word(const unsigned char* p){
    return uint32_t(p[0])<<24|uint32_t(p[1])<<16|uint32_t(p[2])<<8|p[3];
}
// scrcpy 5.2: codec id once, then interleaved session headers (bit 63),
// H.264 configuration (bit 62), and data with key-frame flag in bit 61.
template<class Reader,class Resize,class Publish>
void pump(Decoder& decoder,Reader read,Resize resize,Publish publish){
    unsigned char head[12]{};read(head,4);
    check(word(head)==0x68323634u,"手机不支持 H.264 投屏");
    Bytes data,pixels;
    int w=0,h=0;
    for(;;){
        read(head,12);
        unsigned tag=word(head);
        if(tag&0x80000000u){
            check(tag==0x80000000u||tag==0x80000001u,"不支持的手机视频会话");
            w=int(word(head+4));h=int(word(head+8));
            check(dimensions(w,h),"手机画面大小异常");
            data.clear();resize(w,h);continue;
        }
        unsigned n=word(head+8);
        check(w>0&&n&&n<=4194304u&&data.size()+n<=4194304u,"手机视频数据异常");
        auto offset=data.size();data.resize(offset+n);read(data.data()+offset,n);
        if(tag&0x40000000u)continue;
        auto deliver=[&](Bytes& frame,int width,int height){
            check(width==w&&height==h,"手机画面方向已变更");
            publish(frame,w,h);
        };
        decoder.decode(data,(tag&0x20000000u)!=0,pixels,deliver);data.clear();
    }
}
struct Action {
    int kind,x,y,w,h,delta;
    // ControlMessageReader parses network order. Use pointer 0 (finger),
    // not the reserved -1 mouse id. Scroll units are signed Q15 scaled by 16.
    struct Packet {
        std::array<unsigned char,32> bytes{};
        int size=0;
        void u8(int n){bytes[size++]=static_cast<unsigned char>(n);}
        void u16(int n){u8(n>>8);u8(n);}
        void u32(int n){u16(n>>16);u16(n);}
    };
    Packet encode()const{
        Packet p;
        const bool wheel=kind==4;
        p.u8(wheel?3:2);
        if(!wheel){p.u8(kind);p.u32(0);p.u32(0);}
        p.u32(x);p.u32(y);p.u16(w);p.u16(h);
        if(wheel){
            int units=std::clamp(delta,-1800,1800)*2048/120;
            p.u16(0);p.u16(units&65535);p.u32(0);
        }else{
            p.u16((kind==0||kind==2)?65535:0);p.u32(0);p.u32(0);
        }
        return p;
    }
};
} // anonymous namespace

struct Mobile::State {
    // The worker owns the decoder, sockets and command process. The D3D
    // context and view are used exclusively by the application's render thread.
    fs::path bin,file;
    std::atomic<bool> stop{false};
    std::mutex lock;
    std::condition_variable cv;
    std::thread worker;
    std::string why;
    Bytes latest,presenting;
    uint64_t epoch=1,shown=0;
    int w=0,h=0,shownW=0,shownH=0;
    bool dirty=false,ready=false,held=false;
    std::deque<Action> pending;
    Action last{};
    ComPtr<ID3D11Device> gpu;
    ComPtr<ID3D11DeviceContext> context;
    ComPtr<ID3D11Texture2D> image;
    ComPtr<ID3D11ShaderResourceView> srv;
    ~State(){
        stop.store(true);cv.notify_one();
        if(worker.joinable())worker.join();
    }
    void reset(std::string message){
        std::lock_guard<std::mutex> guard(lock);
        why=std::move(message);
        ++epoch;dirty=ready=held=false;w=h=0;pending.clear();
    }
    void submit(Bytes& pixels,int width,int height){
        std::lock_guard<std::mutex> guard(lock);
        latest.swap(pixels);w=width;h=height;ready=dirty=true;why.clear();
    }
    bool enqueue(int kind,float u=0,float v=0,int delta=0){
        std::lock_guard<std::mutex> guard(lock);
        if(!ready||shown!=epoch||shownW!=w||shownH!=h||!srv)return false;
        if(kind==1||kind==3){
            if(!held)return false;
            held=false;
            if(kind==3){
                // A press cancelled before its first write is never delivered.
                while(!pending.empty()&&pending.back().kind==2)pending.pop_back();
                if(!pending.empty()&&pending.back().kind==0){pending.pop_back();return true;}
            }
            auto a=last;a.kind=kind;pending.push_back(a);return true;
        }
        if(!std::isfinite(u)||!std::isfinite(v))return false;
        if(kind==0&&(held||u<0||u>1||v<0||v>1||pending.size()>=24))return false;
        if(kind==2&&!held)return false;
        if(kind==4&&(held||delta==0||pending.size()>=24))return false;
        auto coord=[](float v,int n){return std::min(n-1,int(std::clamp(v,0.f,1.f)*n));};
        Action a{kind,coord(u,w),coord(v,h),w,h,delta};
        if(kind==0)held=true;
        if(kind==2&&a.x==last.x&&a.y==last.y)return true;
        if(kind==0||kind==2)last=a;
        if(kind==2&&!pending.empty()&&pending.back().kind==2)pending.back()=a;
        else pending.push_back(a);
        return true;
    }
    void dispatch(Socket& ctrl,Lifetime& life){
        for(int i=0;i<32;++i){
            Action a;
            {
                std::lock_guard<std::mutex> guard(lock);
                if(pending.empty())return;
                a=pending.front();pending.pop_front();
            }
            life.checkRun(i==0);
            auto p=a.encode();ctrl.sendAll(p.bytes.data(),p.size);
        }
    }
    void connectPhone(Lifetime& life,const Peer& peer){
        life.checkRun(true);
        check(peer.matches(adb(peer,probe,4000,&life)),"手机身份不符，请重新配对");
        auto serverFile=bin/L"scrcpy-server";
        check(fs::is_regular_file(serverFile),"缺少手机投屏服务");
        // Reuse our shipped 7.0 FFmpeg ABI and headers, not the incompatible
        // FFmpeg 9 DLLs shipped with the newer 5.2 Android server.
        Decoder decoder(bin/L"辅助屏");decoder.open();
        Network net;
        GUID guid{};check(SUCCEEDED(CoCreateGuid(&guid)),"无法创建手机投屏会话");
        wchar_t tag[16]{};swprintf_s(tag,L"%08x",unsigned(guid.Data1)&0x7fffffffU);
        std::wstring id(tag);
        Jar jar{peer,L"/data/local/tmp/deskphone-"+id+L".jar"};
        life.checkRun(true);
        jar.owned=true;
        adb(peer,L"push \""+serverFile.native()+L"\" "+jar.path,12000,&life);
        check(peer.matches(adb(peer,probe,4000,&life)),"手机已切换，请重新配对");
        Forward route{peer};route.begin(id,life);
        AdbProcess server;
        life.checkRun(true);server.open(peer,serverCommand(peer,id,jar.path));
        Socket video,ctrl;
        auto until=GetTickCount64()+9000;
        for(;;){
            life.checkRun();
            if(video.connectTo(route.port,true,life))break;
            check(GetTickCount64()<until&&server.wait(60)==WAIT_TIMEOUT,"连接手机视频失败");
        }
        check(ctrl.connectTo(route.port,false,life),"连接手机控制通道失败");
        route.close(); // the two live socket streams retain their own transport
        std::string diagnostic;
        until=GetTickCount64()+11000;
        auto receive=[&](void* buf,unsigned size){
            char* dest=static_cast<char*>(buf);
            while(size){
                life.checkRun();dispatch(ctrl,life);
                check(!until||GetTickCount64()<until,"等待手机首帧超时，请确认手机屏幕已解锁");
                fd_set rd{};FD_SET(video.s,&rd);FD_SET(ctrl.s,&rd);
                timeval wait{0,9000};
                int count=select(0,&rd,nullptr,nullptr,&wait);
                check(count>=0,"手机连接已断开");
                if(!count){
                    server.drain(diagnostic);diagnostic.clear();
                    check(server.wait(0)==WAIT_TIMEOUT,"手机投屏已结束");continue;
                }
                if(FD_ISSET(ctrl.s,&rd)){
                    char ignored[1024];
                    check(recv(ctrl.s,ignored,sizeof(ignored),0)>0,"手机控制通道已断开");
                }
                if(FD_ISSET(video.s,&rd)){
                    int received=recv(video.s,dest,int(size),0);
                    check(received>0,"手机视频已断开");
                    dest+=received;size-=received;
                }
            }
        };
        auto resize=[&](int,int){
            reset("正在同步手机画面");until=GetTickCount64()+10000;
        };
        auto publish=[&](Bytes& pixels,int width,int height){
            life.checkRun();until=0;submit(pixels,width,height);
        };
        // Once running, the remote shell's EXIT handler owns its unique jar.
        jar.owned=false;
        pump(decoder,receive,resize,publish);
    }
    void run(){
        using namespace std::chrono_literals;
        while(!stop.load()){
            auto cfg=readConfig(file);
            Peer peer=parsePeer(cfg);
            int wait=1;
            if(!peer.valid())reset(cfg.empty()?"":"手机授权信息无效，请重新配对");
            else {
                reset("正在连接手机");
                Lifetime life{stop,file,cfg};
                try{connectPhone(life,peer);}
                catch(const std::exception& e){reset(e.what());}
                catch(...){reset("手机投屏暂不可用");}
                wait=14;
            }
            for(int i=0;i<wait&&!stop.load();i++){
                std::unique_lock<std::mutex> g(lock);
                cv.wait_for(g,160ms,[this]{return stop.load();});g.unlock();
                if(readConfig(file)!=cfg)break;
            }
        }
    }
    ID3D11ShaderResourceView* present(){
        int width,height;uint64_t tag;
        {
            std::lock_guard<std::mutex> guard(lock);
            if(!ready){shown=0;shownW=shownH=0;return nullptr;}
            if(!dirty)return shown==epoch?srv.Get():nullptr;
            latest.swap(presenting);dirty=false;
            width=w;height=h;tag=epoch;
        }
        if(!srv||shownW!=width||shownH!=height){
            srv.Reset();image.Reset();
            D3D11_TEXTURE2D_DESC d{};d.Width=width;d.Height=height;
            d.MipLevels=d.ArraySize=d.SampleDesc.Count=1;
            d.Format=DXGI_FORMAT_B8G8R8A8_UNORM;d.BindFlags=D3D11_BIND_SHADER_RESOURCE;
            if(FAILED(gpu->CreateTexture2D(&d,nullptr,&image))||
               FAILED(gpu->CreateShaderResourceView(image.Get(),nullptr,&srv))){
                shown=0;shownW=shownH=0;
                std::lock_guard<std::mutex> guard(lock);
                why="无法创建手机画面纹理";return nullptr;
            }
        }
        context->UpdateSubresource(image.Get(),0,nullptr,presenting.data(),width*4,0);
        {
            std::lock_guard<std::mutex> guard(lock);
            if(tag!=epoch){shown=0;shownW=shownH=0;return nullptr;}
            shownW=width;shownH=height;shown=tag;
        }
        return srv.Get();
    }
};

Mobile::Mobile():state(std::make_unique<State>()){}
Mobile::~Mobile()=default;
void Mobile::start(ID3D11Device* gpu,const std::wstring& outputs){
    auto& s=*state;
    if(s.worker.joinable())return;
    if(!gpu||outputs.empty()||!fs::path(outputs).is_absolute()){
        s.reset("手机投屏未初始化");return;
    }
    s.gpu=gpu;gpu->GetImmediateContext(&s.context);
    s.bin=fs::path(outputs)/L"Link工具";s.file=s.bin/L"VR"/L"mobile.txt";
    try{s.worker=std::thread(&State::run,&s);}catch(...){s.reset("手机投屏线程未启动");}
}
ID3D11ShaderResourceView* Mobile::update(){return state->present();}
int Mobile::width()const{return state->shownW;}
int Mobile::height()const{return state->shownH;}
bool Mobile::down(float u,float v){return state->enqueue(0,u,v);}
void Mobile::move(float u,float v){state->enqueue(2,u,v);}
void Mobile::up(){state->enqueue(1);}
void Mobile::cancel(){state->enqueue(3);}
void Mobile::scroll(float u,float v,int delta){state->enqueue(4,u,v,delta);}
std::string Mobile::error()const{std::lock_guard<std::mutex> guard(state->lock);return state->why;}
