#include <winsock2.h>
#include <windows.h>
#include <fstream>
#include <iostream>
#include <string>
#include <atomic>
// All child process starts are intercepted. Even if production code changes,
// only this test executable can be run, with one synthetic device identity.
static std::atomic<int> attempts{0};
static BOOL onlyMock(LPCWSTR exe,LPWSTR cmd,LPSECURITY_ATTRIBUTES a,LPSECURITY_ATTRIBUTES b,BOOL inherit,
                      DWORD flags,PVOID env,LPCWSTR dir,LPSTARTUPINFOW si,LPPROCESS_INFORMATION pi){
    wchar_t self[2048]{};GetModuleFileNameW(nullptr,self,2048);
    const std::wstring adb=self;
    const std::wstring prefix=L"\""+adb+L"\"";
    const std::wstring args=cmd;
    if(adb!=exe||args.rfind(prefix+L" -s 192.168.11.111:41000 ",0)!=0)std::abort();
    wchar_t path[2048]{};GetModuleFileNameW(nullptr,path,2048);
    std::wstring mock=L"\""+std::wstring(path)+L"\""+args.substr(prefix.size());++attempts;
    return CreateProcessW(path,mock.data(),a,b,inherit,flags,env,dir,si,pi);
}
#define CreateProcessW onlyMock
#include "../Mobile.cpp"
#undef CreateProcessW
static int testPort(){
    wchar_t val[32]{};GetEnvironmentVariableW(L"QDSK_PHONE_TEST_PORT",val,32);return _wtoi(val);
}
static void videoFrame(Socket& client,const char* name,int w,int h,bool first){
    std::ifstream f(name,std::ios::binary);Bytes bytes((std::istreambuf_iterator<char>(f)),{});
    check(bytes.size()>100,"Missing local H264 sample");
    unsigned split=0;
    for(unsigned i=1;i+4<bytes.size();i++)
        if(!bytes[i]&&!bytes[i+1]&&bytes[i+2]==1&&((bytes[i+3]&31)==5||(bytes[i+3]&31)==6)){split=i;break;}
    check(split>0,"No config block");
    auto val=[&](uint32_t v){uint32_t big=htonl(v);client.sendAll((unsigned char*)&big,4);};
    if(first)val(0x68323634);
    val(first?0x80000000:0x80000001);val(w);val(h);
    val(0x40000000);val(0);val(split);client.sendAll(bytes.data(),split);
    val(0x20000000);val(1234);val(unsigned(bytes.size()-split));
    client.sendAll(bytes.data()+split,int(bytes.size()-split));
}
static void expectControl(Socket& channel,int kind,unsigned x,unsigned y,int w,int h){
    unsigned char p[32]{};int at=0,n=kind==4?21:32;
    while(at<n){
        int got=recv(channel.s,(char*)p+at,n-at,0);check(got>0,"missing control");at+=got;
    }
    auto q=p+(kind==4?1:10);
    check(word(q)==x&&word(q+4)==y,"coordinates");
    check(word(q+8)==(unsigned(w)<<16|unsigned(h)),"touch size");
    if(kind==4){
        check(p[0]==3&&word(p+13)==0xf800&&word(p+17)==0,"scroll");
    }else{
        check(p[0]==2&&p[1]==kind&&word(p+2)==0&&word(p+6)==0,"touch");
        check((p[22]*256+p[23])==(kind==1||kind==3?0:65535),"pressure");
        check(word(p+24)==0&&word(p+28)==0,"touch buttons");
    }
}
static int mockAdb(int argc,wchar_t** argv){
    if(argc<5||wcscmp(argv[1],L"-s")||wcscmp(argv[2],L"192.168.11.111:41000"))return 2;
    std::wstring verb=argv[3],param=argv[4];
    if(verb==L"forward"){
        if(param==L"tcp:0")std::cout<<testPort()<<std::endl;
        else if(param!=L"--remove")return 2;
        return 0;
    }
    if(verb==L"push")return param.find(L"辅助屏")==param.npos?0:3;
    if(verb!=L"shell"||param!=L"-T"||argc<6)return 4;
    std::wstring cmd=argv[5];
    if(cmd==L"rm")return 0;
    if(cmd.rfind(L"getprop ro.serialno;",0)==0){
        std::cout<<"UNIT775\nMock Phone\nBrand\nPhone\nmobile\ndefault\n";return 0;
    }
    for(auto need:{L"com.genymobile.scrcpy.Server 5.2 ",L"control=true",L"audio=false",L"max_size=1280",
                   L"tunnel_forward=true",L"send_stream_meta=true",L"clipboard_autosync=false",L"power_on=false",L"display_id=0"})
        if(cmd.find(need)==cmd.npos)return 5;
    Network net;Socket listener;
    listener.s=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
    sockaddr_in addr{};addr.sin_family=AF_INET;addr.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
    addr.sin_port=htons(static_cast<unsigned short>(testPort()));
    BOOL one=TRUE;setsockopt(listener.s,SOL_SOCKET,SO_REUSEADDR,(char*)&one,sizeof(one));
    if(bind(listener.s,(sockaddr*)&addr,sizeof(addr))||listen(listener.s,2))return 6;
    Socket video,control;
    video.s=accept(listener.s,nullptr,nullptr);unsigned char marker=0;video.sendAll(&marker,1);
    control.s=accept(listener.s,nullptr,nullptr);listener.close();
    videoFrame(video,"red.h264",480,768,true);
    expectControl(control,0,120,384,480,768);
    expectControl(control,2,479,0,480,768);
    expectControl(control,1,479,0,480,768);
    expectControl(control,4,240,384,480,768);
    videoFrame(video,"green.h264",960,432,false);
    expectControl(control,0,480,216,960,432);
    std::ofstream("fixture/down.ok")<<"ok";
    expectControl(control,3,480,216,960,432);
    std::ofstream("fixture/cancel.ok")<<"ok";
    return 0; // Simulate a transport loss for the reconnect test.
}

static void verifyPixel(ID3D11Device* gpu,ID3D11DeviceContext* ctx,ID3D11ShaderResourceView* view,int w,int h,int channel){
    ComPtr<ID3D11Resource> resource;view->GetResource(&resource);
    ComPtr<ID3D11Texture2D> image;check(SUCCEEDED(resource.As(&image)),"texture");
    D3D11_TEXTURE2D_DESC d{};image->GetDesc(&d);check(d.Width==unsigned(w)&&d.Height==unsigned(h),"texture dimensions");
    d.Usage=D3D11_USAGE_STAGING;d.BindFlags=0;d.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
    ComPtr<ID3D11Texture2D> stage;check(SUCCEEDED(gpu->CreateTexture2D(&d,nullptr,&stage)),"stage");
    ctx->CopyResource(stage.Get(),image.Get());
    D3D11_MAPPED_SUBRESOURCE map{};check(SUCCEEDED(ctx->Map(stage.Get(),0,D3D11_MAP_READ,0,&map)),"read back");
    for(int y=0;y<h;y++){
        auto p=(unsigned char*)map.pData+y*map.RowPitch;
        for(int x=0;x<w;x++,p+=4)
            check(p[channel]>240&&p[0]<8&&p[3-channel]<8&&p[3]==255,"pixel verification");
    }
    ctx->Unmap(stage.Get(),0);
}
int wmain(int argc,wchar_t** argv){
    try{
        if(argc>1)return mockAdb(argc,argv);
        wchar_t self[2048]{};GetModuleFileNameW(nullptr,self,2048);SetEnvironmentVariableW(L"AETHERDESK_ADB",self);
        Network net;
        SOCKET probeSocket=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
        sockaddr_in a{};a.sin_family=AF_INET;a.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
        check(bind(probeSocket,(sockaddr*)&a,sizeof(a))==0,"test socket bind");
        int len=sizeof(a);getsockname(probeSocket,(sockaddr*)&a,&len);closesocket(probeSocket);
        SetEnvironmentVariableW(L"QDSK_PHONE_TEST_PORT",std::to_wstring(ntohs(a.sin_port)).c_str());
        for(auto s:{"10.11.12.13:4444","192.168.1.3:65535","172.31.20.2:4444","adb-mock_91-x._adb-tls-connect._tcp.local."})
            check(endpoint(s),"valid endpoint");
        for(auto s:{"QUEST_FIXTURE_1","192.168.3.1:0","10.1.1.1:0123","8.8.8.8:4444","127.0.0.1:3001",
                    "10.256.255.1:5555","172.32.0.1:1000","10.0.0.1:12345 shell","adb-x._adb-tls-pairing._tcp",
                    "adb-X._adb-tls-connect._tcp.bad","adb-QUEST_FIXTURE_1._adb-tls-connect._tcp","adb-a/b._adb-tls-connect._tcp"})
            check(!endpoint(s),"unsafe address");
        const std::string valid="192.168.11.111:41000\nUNIT775\nMock Phone\n";
        auto peer=parsePeer(valid);
        check(peer.valid()&&parsePeer("10.1.2.3:41414\nUNIT775").valid(),"config records");
        check(!parsePeer(valid+"extra").valid(),"multiple records");
        for(auto sn:{"","UNKNOWN","null","AA'1","A$B","QUEST_FIXTURE_1"})check(!serialOk(sn),"bad serial");
        for(auto s:{"UNIT775\nQuest 2\nBrand\nBrand\nphone\ndefault\n","DIFF\nPhone\nBrand\nBrand\nphone\ndefault\n",
                  "UNIT775\nPhone\nMeta\nBrand\nphone\ndefault\n","UNIT775\nPhone\nBrand\nBrand\nhollywood\ndefault\n",
                  "UNIT775\nPhone\nBrand\nBrand\nphone\nvr\n"})
            check(!peer.matches(s),"wrong device accepted");
        std::cout<<"Target allowlist, serial mismatch and headset rejection passed.\n";
        fs::path base=fs::current_path()/"fixture",bin=base/L"Link工具",config=bin/L"VR"/L"mobile.txt";
        fs::create_directories(config.parent_path());fs::create_directories(bin/L"辅助屏");
        auto folder=aether::absolute(aether::env(L"AETHERDESK_TEST_FFMPEG"));
        if(folder.empty())folder=fs::absolute(L"../../../../outputs/Link工具/辅助屏");
        for(auto dll:{L"avutil-59.dll",L"avcodec-61.dll",L"swresample-5.dll"}){
            fs::copy_file(folder/dll,bin/L"辅助屏"/dll,fs::copy_options::overwrite_existing);
        }
        std::ofstream(bin/"scrcpy-server")<<"mock";
        fs::remove("fixture/down.ok");fs::remove("fixture/cancel.ok");fs::remove(config);
        ComPtr<ID3D11Device> gpu;ComPtr<ID3D11DeviceContext> context;
        check(SUCCEEDED(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_WARP,nullptr,0,nullptr,0,D3D11_SDK_VERSION,&gpu,nullptr,&context)),"WARP");
        auto app=std::make_unique<Mobile>();app->start(gpu.Get(),base.wstring());
        auto wait=[&](auto condition,const char* message,int ms=6500){
            auto end=GetTickCount64()+ms;
            while(!condition()){
                if(GetTickCount64()>=end){
                    std::cerr<<"status="<<app->error()<<" attempts="<<attempts<<"\n";fail(message);
                }Sleep(8);
            }
        };
        auto write=[&](std::string txt){std::ofstream(config,std::ios::binary)<<txt;};
        check(!app->update()&&!app->down(.1f,.3f),"input without frame");
        write("QUEST_FIXTURE_1\nUNIT775\n");wait([&]{return !app->error().empty();},"bad config");
        check(attempts==0,"ADB spawned for invalid target");
        write("192.168.11.111:41000\nDIFFERENT\n");
        wait([&]{return app->error().find("身份不符")!=std::string::npos;},"mismatched peer");
        check(attempts==1,"unauthorized push");
        write(valid);
        wait([&]{return app->update()!=nullptr;},"no red frame");
        check(app->width()==480&&app->height()==768,"red frame size");
        verifyPixel(gpu.Get(),context.Get(),app->update(),480,768,2);
        check(!app->down(-1,0)&&app->down(.25f,.5f)&&!app->down(.5f,.5f),"pointer down");
        app->move(1.f,-.1f);app->up();app->scroll(.5f,.5f,-120);
        wait([&]{return app->update()&&app->width()==960&&app->height()==432;},"missing rotated frame");
        verifyPixel(gpu.Get(),context.Get(),app->update(),960,432,1);
        std::cout<<"5.2 framed H.264, WARP BGRA verification 480x768 and 960x432, touch/move/up/scroll passed.\n";
        check(app->down(.5f,.5f),"landscape click");
        wait([]{return fs::exists("fixture/down.ok");},"landscape down");
        app->cancel();wait([]{return fs::exists("fixture/cancel.ok");},"cancel");
        wait([&]{return !app->update();},"disconnect");
        wait([&]{return app->update()!=nullptr;},"automatic reconnect");
        fs::remove(config);wait([&]{return !app->update();},"disable on removal",1200);
        check(!app->down(.5f,.5f)&&!app->width()&&!app->height(),"stale display");
        const auto t=GetTickCount64();app.reset();
        std::cout<<"Cancel, socket drop, reconnect and configuration removal passed. Join "<<GetTickCount64()-t<<" ms.\n";
        return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<std::endl;return 1;}
}
