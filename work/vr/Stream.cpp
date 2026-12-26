#include <winsock2.h>
#include <ws2tcpip.h>
#include "Stream.h"
#include <windows.h>
#include "RuntimeTools.h"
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
#include "vendor/ffmpeg/libavcodec/avcodec.h"
#include "vendor/ffmpeg/libavutil/frame.h"
}
#pragma warning(pop)
#pragma comment(lib,"ws2_32.lib")
#pragma comment(lib,"d3d11.lib")
#pragma comment(lib,"ole32.lib")
namespace {
using Microsoft::WRL::ComPtr;
namespace fs=std::filesystem;
constexpr int W=480,H=768;
using Bytes=std::vector<unsigned char>;
[[noreturn]] void fail(const char* why){throw std::runtime_error(why);}
void check(bool pass,const char* why){if(!pass)fail(why);}
struct Lifetime {
    std::atomic<unsigned>& generation; unsigned run;
    bool active() const{return generation.load()==run;}
    void checkRun() const{if(!active())fail("Stream stopped");}
};
struct Dll {
    HMODULE module;
    explicit Dll(const fs::path& path) : module(LoadLibraryExW(path.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32)){
        check(module!=nullptr,"Cannot load the scrcpy 2.7 video libraries");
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
        context->max_pixels=1024*1024;
        check(avcodec_open2(context,dec,nullptr)>=0,"Unable to start H264 decoder");
    }
    ~Decoder(){
        if(frame)av_frame_free(&frame);if(packet)av_packet_free(&packet);if(context)avcodec_free_context(&context);
    }
    static void convert(const AVFrame& f,Bytes& out){
        check(f.width==W&&f.height==H,"Unexpected auxiliary display size");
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
            convert(*frame,pixels);av_frame_unref(frame);publish(pixels);
        }
    }
};
struct Handle {
    HANDLE h{};
    ~Handle(){close();}
    void close(){if(h&&h!=INVALID_HANDLE_VALUE)CloseHandle(h);h=nullptr;}
};
struct AdbProcess {
    Handle proc,writePipe,readPipe;
    void open(std::wstring args){
        SECURITY_ATTRIBUTES sa{sizeof(sa),nullptr,TRUE};Handle input,output;
        check(CreatePipe(&input.h,&writePipe.h,&sa,4096)&&CreatePipe(&readPipe.h,&output.h,&sa,4096)
            &&SetHandleInformation(writePipe.h,HANDLE_FLAG_INHERIT,0)&&SetHandleInformation(readPipe.h,HANDLE_FLAG_INHERIT,0),"ADB pipe creation");
        STARTUPINFOEXW si{};si.StartupInfo.cb=sizeof(si);si.StartupInfo.dwFlags=STARTF_USESTDHANDLES|STARTF_USESHOWWINDOW;
        si.StartupInfo.hStdInput=input.h;si.StartupInfo.hStdOutput=si.StartupInfo.hStdError=output.h;si.StartupInfo.wShowWindow=SW_HIDE;
        SIZE_T bytes=0;InitializeProcThreadAttributeList(nullptr,1,0,&bytes);
        auto attrs=std::make_unique<unsigned char[]>(bytes);
        si.lpAttributeList=reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(attrs.get());
        check(InitializeProcThreadAttributeList(si.lpAttributeList,1,0,&bytes)!=FALSE,"ADB process attributes");
        auto cmd=aether::quest(args);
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
        writePipe.close();if(proc.h&&wait(650)==WAIT_TIMEOUT)TerminateProcess(proc.h,1);
    }
};
std::string adb(const std::wstring& cmd,DWORD timeout=4000,const Lifetime* life=nullptr){
    if(life)life->checkRun();
    AdbProcess p;p.open(cmd);p.writePipe.close();auto end=GetTickCount64()+timeout;
    std::string s;
    do {
        p.drain(s);if(life)life->checkRun();
        check(GetTickCount64()<end,"Quest USB timeout");
    }while(p.wait(8)==WAIT_TIMEOUT);
    p.drain(s);DWORD code=1;GetExitCodeProcess(p.proc.h,&code);
    check(!code,"Quest ADB command failed");return s;
}
bool exactDisplay(const std::string& text,int id){
    if(id<=0)return false;
    bool setting=false,overlay=false;
    auto needle="displayId "+std::to_string(id)+"\"";
    auto screen=" display_id="+std::to_string(id)+" ";
    std::istringstream lines(text);std::string line;
    while(std::getline(lines,line)){
        if(!line.empty()&&line.back()=='\r')line.pop_back();
        if(line=="480x768/192,own_content_only")setting=true;
        auto has=[&](const std::string& x){return line.find(x)!=std::string::npos;};
        if(has("mBaseDisplayInfo=DisplayInfo{")&&has(needle)&&has("FLAG_TRUSTED")&&has("real 480 x 768,")
           &&has("rotation 0, state ON, type OVERLAY, uniqueId \"overlay:1\"")&&has("density 192 (")){
            if(overlay)return false;overlay=true;
        }
        if(has("com.genymobile.scrcpy.Server ")&&(line+" ").find(screen)!=std::string::npos)return false;
    }
    return setting&&overlay;
}
constexpr wchar_t VerifyCmd[]=LR"(shell -T "settings get global overlay_display_devices; dumpsys display | grep mBaseDisplayInfo | grep 'type OVERLAY'; ps -A -o NAME,ARGS | grep '^app_process' | grep 'com.genymobile.scrcpy.Server' || true")";

struct Network {
    Network(){WSADATA data{};check(!WSAStartup(MAKEWORD(2,2),&data),"Cannot initialize Windows sockets");}
    ~Network(){WSACleanup();}
};
struct Socket {
    SOCKET s=INVALID_SOCKET;
    ~Socket(){close();}
    void close(){if(s!=INVALID_SOCKET)closesocket(s);s=INVALID_SOCKET;}
    bool connectTo(int port){
        close();s=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);if(s==INVALID_SOCKET)return false;
        DWORD timeout=120;setsockopt(s,SOL_SOCKET,SO_RCVTIMEO,reinterpret_cast<char*>(&timeout),sizeof(timeout));
        sockaddr_in addr{};addr.sin_family=AF_INET;addr.sin_port=htons(static_cast<unsigned short>(port));addr.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
        if(connect(s,reinterpret_cast<sockaddr*>(&addr),sizeof(addr)))return false;
        char marker=1;return recv(s,&marker,1,0)==1&&marker==0;
    }
    void read(const Lifetime& life,void* dest,unsigned size,ULONGLONG limit){
        auto p=static_cast<char*>(dest);
        while(size){
            life.checkRun();
            if(limit&&GetTickCount64()>=limit)fail("Timeout waiting for scrcpy headers");
            int n=recv(s,p,size,0);
            if(n==SOCKET_ERROR&&WSAGetLastError()==WSAETIMEDOUT)continue;
            check(n>0,"Quest direct video socket closed");
            p+=n;size-=n;
        }
    }
};
struct Forward {
    int port=0;
    void begin(const std::wstring& id){
        auto reply=adb(L"forward tcp:0 localabstract:scrcpy_"+id);
        std::istringstream lines(reply);std::string line;
        while(std::getline(lines,line)){
            if(!line.empty()&&line.back()=='\r')line.pop_back();
            if(!line.empty()&&line.size()<=5&&line.find_first_not_of("0123456789")==std::string::npos)port=std::stoi(line);
        }
        check(port>0&&port<=65535,"Cannot establish USB video forward");
    }
    void close()noexcept{
        if(port>0&&port<=65535){
            try{adb(L"forward --remove tcp:"+std::to_wstring(port),1400);port=0;}catch(...){}
        }
    }
    ~Forward(){close();}
};
struct RemoteJar {
    std::wstring path;
    bool owned=false;
    ~RemoteJar(){
        if(owned)try{adb(L"shell -T rm -f "+path,1500);}catch(...){}
    }
};
uint32_t word(const unsigned char *p){
    return (uint32_t(p[0])<<24)|(uint32_t(p[1])<<16)|(uint32_t(p[2])<<8)|p[3];
}
template<class Reader,class Publish>void pump(Decoder& decoder,Reader& read,Publish& publish){
    unsigned char head[12]{};read(head,12);
    check(word(head)==0x68323634u&&word(head+4)==W&&word(head+8)==H,"Expected a 480x768 H264 stream");
    Bytes bytes,pixels;
    for(;;){
        read(head,12);unsigned n=word(head+8);
        check(n&&n<=4194304&&n+bytes.size()<=4194304,"Invalid scrcpy packet length");
        auto offset=bytes.size();bytes.resize(offset+n);read(bytes.data()+offset,n);
        if((head[0]&0x80)!=0)continue;
        decoder.decode(bytes,(head[0]&0x40)!=0,pixels,publish);bytes.clear();
    }
}
template<class Publish>void streamTo(const Lifetime& life,const fs::path& root,int id,Publish publish){
    check(id>0&&root.is_absolute(),"Missing Quest overlay");
    fs::path bin=root/L"Link工具"/L"辅助屏";life.checkRun();
    Decoder decoder(bin);decoder.open();
    check(exactDisplay(adb(VerifyCmd,5000,&life),id),"Overlay missing, busy or no longer matches its lease");
    Network net;
    GUID guid{};check(SUCCEEDED(CoCreateGuid(&guid)),"Cannot create scrcpy ID");
    wchar_t tag[16]{};swprintf_s(tag,L"%08x",unsigned(guid.Data1)&0x7fffffffU);
    std::wstring sid(tag);
    RemoteJar jar{L"/data/local/tmp/questdesk-"+sid+L".jar"};
    Forward f;f.begin(sid);life.checkRun();
    jar.owned=true;
    adb(L"push \""+(bin/L"scrcpy-server").native()+L"\" "+jar.path,5000,&life);
    check(exactDisplay(adb(VerifyCmd,5000,&life),id),"Overlay changed or already in use");
    std::wstring cmd=L"shell -T \"CLASSPATH="+jar.path+L" app_process / com.genymobile.scrcpy.Server 2.7 scid="+sid+
        L" log_level=warn video_bit_rate=2500000 audio=false max_fps=24 display_id="+std::to_wstring(id)+
        L" clipboard_autosync=false cleanup=false power_on=false control=false video_codec=h264"
        L" tunnel_forward=true send_device_meta=false send_frame_meta=true send_codec_meta=true send_dummy_byte=true"
        L" </dev/null & svc=$!; trap 'kill $svc 2>/dev/null; wait $svc 2>/dev/null; rm -f "+jar.path+
        L"' EXIT; trap 'exit 0' HUP INT TERM; read quit\"";
    AdbProcess server;server.open(cmd);
    Socket channel;
    auto limit=GetTickCount64()+7000;
    for(;;){
        life.checkRun();
        if(channel.connectTo(f.port))break;
        check(GetTickCount64()<limit&&server.wait(55)==WAIT_TIMEOUT,"Cannot connect to Quest video encoder");
    }
    f.close();
    limit=GetTickCount64()+7000;
    auto receive=[&](void* data,unsigned n){channel.read(life,data,n,limit);};
    auto submit=[&](Bytes& pixels){limit=0;publish(pixels);};
    pump(decoder,receive,submit);
}
}
struct Stream::State {
    std::atomic<unsigned> generation{0};
    std::mutex lock;
    std::condition_variable cv;
    bool quit=false,queued=false,finished=true,dirty=false,hasTexture=false;
    int id=0;
    fs::path folder;
    std::string why;
    Bytes latest,presenting;
    ComPtr<ID3D11DeviceContext> context;
    ComPtr<ID3D11Texture2D> image;
    ComPtr<ID3D11ShaderResourceView> srv;
    std::thread worker;
    ~State(){
        {std::lock_guard<std::mutex> g(lock);++generation;quit=true;}
        cv.notify_one();
        if(worker.joinable())worker.join();
    }
    void run(){
        for(;;){
            std::unique_lock<std::mutex> g(lock);
            cv.wait(g,[&](){return queued||quit;});if(quit)return;
            queued=false;int display=id;auto output=folder;Lifetime life{generation,generation.load()};
            g.unlock();
            std::string error;
            try{
                streamTo(life,output,display,[&](Bytes& frame){
                    std::lock_guard<std::mutex> guard(lock);
                    if(life.active()){latest.swap(frame);dirty=true;}
                });
            }catch(const std::exception& e){error=e.what();}
            g.lock();if(life.active()){why=error;finished=true;dirty=false;}
        }
    }
};
Stream::Stream():state(std::make_unique<State>()){}
Stream::~Stream()=default;
void Stream::start(ID3D11Device* gpu,const std::wstring& root,int id){
    stop();auto& s=*state;
    std::lock_guard<std::mutex> guard(s.lock);
    if(!gpu||id<=0||root.empty()){s.why="No validated overlay or VR renderer";return;}
    D3D11_TEXTURE2D_DESC d{};d.Width=W;d.Height=H;d.MipLevels=d.ArraySize=d.SampleDesc.Count=1;
    d.Format=DXGI_FORMAT_B8G8R8A8_UNORM;d.BindFlags=D3D11_BIND_SHADER_RESOURCE;d.Usage=D3D11_USAGE_DEFAULT;
    gpu->GetImmediateContext(&s.context);
    if(FAILED(gpu->CreateTexture2D(&d,nullptr,&s.image))||FAILED(gpu->CreateShaderResourceView(s.image.Get(),nullptr,&s.srv))){
        s.why="Quest video D3D11 texture allocation";return;
    }
    s.folder=root;s.id=id;s.queued=true;s.finished=false;s.why.clear();
    if(!s.worker.joinable())s.worker=std::thread(&State::run,&s);
    s.cv.notify_one();
}
void Stream::stop(){
    auto& s=*state;
    {std::lock_guard<std::mutex> guard(s.lock);++s.generation;s.queued=false;s.finished=true;s.dirty=s.hasTexture=false;s.why.clear();}
    s.srv.Reset();s.image.Reset();s.context.Reset();
}
ID3D11ShaderResourceView* Stream::update(){
    auto& s=*state;
    {
        std::lock_guard<std::mutex> guard(s.lock);
        if(s.finished)return nullptr;
        if(!s.dirty)return s.hasTexture?s.srv.Get():nullptr;
        s.latest.swap(s.presenting);s.dirty=false;
    }
    s.context->UpdateSubresource(s.image.Get(),0,nullptr,s.presenting.data(),W*4,0);
    s.hasTexture=true;return s.srv.Get();
}
int Stream::width()const{return state->hasTexture?W:0;}
int Stream::height()const{return state->hasTexture?H:0;}
std::string Stream::error()const{std::lock_guard<std::mutex> guard(state->lock);return state->why;}
bool Stream::closed()const{std::lock_guard<std::mutex> guard(state->lock);return state->finished;}
