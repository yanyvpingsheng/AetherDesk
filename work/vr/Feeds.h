#pragma once
#include "Session.h"
#include "Paint.h"
#include "Capture.h"
#include "Input.h"
#include "Stream.h"
#include "Battery.h"
#include "Features.h"
struct Screen {
  HMONITOR handle{};
  RECT area{};
  bool primary=false;
  int id=-1;
  static BOOL CALLBACK inspect(HMONITOR h,HDC,LPRECT,LPARAM p){
    MONITORINFO m{sizeof(m)};
    if(GetMonitorInfoW(h,&m)&&m.rcMonitor.right>m.rcMonitor.left&&m.rcMonitor.bottom>m.rcMonitor.top){
      auto& v=*reinterpret_cast<std::vector<Screen>*>(p);
      for(auto& other:v)if(EqualRect(&m.rcMonitor,&other.area))return TRUE;
      v.push_back({h,m.rcMonitor,(m.dwFlags&MONITORINFOF_PRIMARY)!=0});
    }
    return TRUE;
  }
  static std::vector<Screen> scan(){
    std::vector<Screen> v;
    EnumDisplayMonitors(nullptr,nullptr,inspect,reinterpret_cast<LPARAM>(&v));
    std::sort(v.begin(),v.end(),[](auto& a,auto& b){return a.area.left==b.area.left?a.area.top<b.area.top:a.area.left<b.area.left;});
    while(v.size()>MaxScreens)v.erase(v.back().primary?v.begin():v.end()-1);
    int id=3;
    for(auto& s:v)s.id=s.primary?0:id++;
    return v;
  }
  bool operator==(const Screen& b)const{return handle==b.handle&&id==b.id&&EqualRect(&area,&b.area);}
};
struct Feeds {
  Runtime& xr;Control& input;
  deskhot::UI ui;
  void refreshUI(){
    lastBar=lastHint=-1;
    input.kb.dirty=input.phone.dirty=input.phone.market.dirty=true;
    input.hover=input.keyHover=-1;
  }
  Capture cap[MaxPanels];Stream stream;Battery power;
  std::vector<Screen> screens;
  ULONGLONG nextPoll=0,retry=0,lastWarn=0;
  int lastBar=-1,liveId=0,railWidth=0,lastHint=-1;
  bool test=false,restored=false;
  fs::path root;
  ComPtr<ID3D11ShaderResourceView> still[MaxPanels],combo;
  ComPtr<ID3D11Texture2D> merged;
  ID3D11ShaderResourceView* tex[PanelSlots]{};
  Feeds(Runtime& rt,Control& c):xr(rt),input(c){}
  ~Feeds(){input.cancel();stream.stop();}
  void upload(int i,std::vector<unsigned char>& data,int w,int h){
    D3D11_TEXTURE2D_DESC td{};
    td.Width=w;td.Height=h;td.MipLevels=1;td.ArraySize=1;td.Format=DXGI_FORMAT_B8G8R8A8_UNORM;
    td.SampleDesc.Count=1;td.Usage=D3D11_USAGE_IMMUTABLE;td.BindFlags=D3D11_BIND_SHADER_RESOURCE;
    D3D11_SUBRESOURCE_DATA src{data.data(),UINT(w*4),0};
    ComPtr<ID3D11Texture2D> t;checkhr(xr.gpu->CreateTexture2D(&td,&src,&t),"make texture");
    checkhr(xr.gpu->CreateShaderResourceView(t.Get(),nullptr,still[i].ReleaseAndGetAddressOf()),"make texture view");
  }

  void connect(){
    auto now=GetTickCount64();if(now<nextPoll)return;
    nextPoll=now+1350;
    auto found=Screen::scan();
    if(found.empty()||std::none_of(found.begin(),found.end(),[](auto& m){return m.primary;})){
      if(screens.empty())throw std::runtime_error("No active PC display");
      return;
    }
    if(screens!=found){
      input.cancel();input.persist();
      for(auto& screen:screens){cap[screen.id]=Capture();input.ready[screen.id]=false;}
      screens=std::move(found);
      std::vector<int> ids;
      for(auto& m:screens){
        input.monitor[m.id]=m.area;ids.push_back(m.id);
        input.layout.aspect(m.id,m.area.right-m.area.left,m.area.bottom-m.area.top);
        TRACE("monitor panel="<<m.id<<" rect="<<m.area.left<<","<<m.area.top<<" "<<m.area.right<<","<<m.area.bottom);
      }
      input.layout.topology(ids);
      input.file=input.phone.base/(screens.size()==1?"layout.txt":"layout-"+std::to_string(screens.size())+".txt");
      restored=input.layout.load(input.file);TRACE("saved layout="<<restored<<" monitors="<<screens.size());
      if(!test&&!restored){input.changed=true;input.persist();}
    }
    for(auto& m:screens){
      if(cap[m.id].closed()&&!cap[m.id].startMonitor(xr.gpu.Get(),m.handle))
        TRACE("monitor unavailable id="<<m.id<<" "<<cap[m.id].error());
    }
  }
  void init(bool probe,const fs::path& home){
    root=home;test=probe;power.start();
    auto& m=input.phone.market;m.base=input.phone.base;m.cache=m.base/L"store";
    input.hasDict=input.dictionary.load(m.base/L"pinyin");
    TRACE("v6 hotUpdates=true netPower=true handRotation=true keyRepeat=true depth=true keyboard="<<input.hasDict<<" store="<<fs::is_regular_file(m.cache/L"catalog.tsv"));
    input.sw[KeyPanel]=1600;input.sh[KeyPanel]=700;
    std::vector<unsigned char> pix;
    paintHint(pix,1280,720,L"正在连接显示器",L"请确认电脑显示器已开启");upload(0,pix,1280,720);
    update();bar();
  }
  bool desktopOk()const{
    for(auto& m:screens)if(!input.ready[m.id])return false;
    return !screens.empty();
  }
  void bar(){
    input.checkOutput();
    if(input.kb.visible&&(input.kb.dirty||!still[4])){
      std::vector<unsigned char> pix;ui.panel(input,deskhot::Task::Keyboard,pix);upload(4,pix,1600,700);
      tex[KeyPanel]=still[4].Get();
    }
    auto now=GetTickCount64();bool armed=input.exitAt>now,warn=input.pcWarn>now;
    int key=(input.hover+1)+64*(input.down==2?input.pressed+1:0)+4096*input.layout.swapped+8192*armed+16384*desktopOk()+32768*input.ready[1]+65536*warn+131072*input.kb.visible+262144*input.shutter.mode+1048576*input.powerDetails+2097152*input.sceneMenu;
    key+=4194304*input.mods.open;
    if(warn&&input.pcWarn!=lastWarn){lastWarn=input.pcWarn;lastBar=-1;}
    if(input.barDirty){lastBar=-1;input.barDirty=false;}
    if(power.update()){lastBar=-1;TRACE("power "<<power.summary());}
    if(key!=lastBar){
      std::vector<unsigned char> pix;
      ui.bar(input,pix,power,armed,warn,desktopOk());
      upload(2,pix,2048,312);lastBar=key;
    }
    tex[2]=still[2].Get();
  }
  void android(){
    auto& a=input.phone;
    ui.poll(input,test);
    auto now=GetTickCount64();
    if(liveId!=a.id){
      if(input.down==1)input.release(true);
      a.touch.attach(0);stream.stop();liveId=a.id;retry=0;
      TRACE("direct feed display="<<a.id);
    }
    if(liveId>0&&stream.closed()&&now>=retry){
      auto reason=stream.error();
      if(!reason.empty())TRACE("retry direct feed "<<reason);
      retry=now+3200;
      stream.start(xr.gpu.Get(),root.wstring(),liveId);
    }
    auto src=stream.update();
    if(input.ready[1]!=(src!=nullptr)){
      if(input.down==1)input.release(true);
      TRACE("direct Android ready="<<bool(src)<<" "<<stream.width()<<"x"<<stream.height());
      input.ready[1]=src!=nullptr;
    }
    a.video=src!=nullptr;
    a.touch.attach(src?liveId:0);
    input.sw[1]=a.total();input.sh[1]=768;input.layout.aspect(1,a.total(),768);
    if(a.market.shown){
      if(a.market.dirty||!still[3]){
        std::vector<unsigned char> pix;ui.panel(input,deskhot::Task::Shop,pix);upload(3,pix,Market::W,Market::H);
      }
      tex[1]=still[3].Get();return;
    }
    auto w=a.width();
    if(!merged||railWidth!=w){
      railWidth=w;
      D3D11_TEXTURE2D_DESC desc{};desc.Width=w+480;desc.Height=768;
      desc.Format=DXGI_FORMAT_B8G8R8A8_UNORM;desc.SampleDesc.Count=desc.MipLevels=desc.ArraySize=1;
      desc.Usage=D3D11_USAGE_DEFAULT;desc.BindFlags=D3D11_BIND_SHADER_RESOURCE;
      checkhr(xr.gpu->CreateTexture2D(&desc,nullptr,merged.ReleaseAndGetAddressOf()),"Android surface");
      checkhr(xr.gpu->CreateShaderResourceView(merged.Get(),nullptr,combo.ReleaseAndGetAddressOf()),"Android view");
      input.sw[1]=w+480;input.sh[1]=768;input.layout.aspect(1,w+480,768);a.dirty=true;
    }
    if(a.dirty){
      std::vector<unsigned char> pix;ui.panel(input,deskhot::Task::Rail,pix);D3D11_BOX box{0,0,0,UINT(w),768,1};
      xr.ctx->UpdateSubresource(merged.Get(),0,&box,pix.data(),w*4,0);
    }
    if(!src){
      int hint=liveId?(stream.error().empty()?2:3):a.online?1:0;
      if(lastHint!=hint){
        lastHint=hint;std::vector<unsigned char> pix;
        paintHint(pix,480,768,hint==3?L"正在重连安卓画面":hint==2?L"正在接入应用":hint==1?L"选择安卓应用":L"正在连接头显",
           hint>1?L"视频将通过 USB 直接显示":hint==1?L"用扳机点击左边的应用":L"请确认 USB 调试已开启");
        upload(1,pix,480,768);
      }
      src=still[1].Get();
    }
    ComPtr<ID3D11Resource> resource;src->GetResource(&resource);
    xr.ctx->CopySubresourceRegion(merged.Get(),0,w,0,0,resource.Get(),0,nullptr);
    tex[1]=combo.Get();
  }
  void update(){
    connect();
    for(auto& m:screens){
      int i=m.id;auto src=cap[i].update();bool ok=src!=nullptr;
      if(ok!=input.ready[i]||ok&&(input.sw[i]!=cap[i].width()||input.sh[i]!=cap[i].height())){
        TRACE("source "<<i<<" available="<<ok<<" size="<<cap[i].width()<<"x"<<cap[i].height());
        if(input.down==i)input.release(true);
      }
      input.ready[i]=ok;
      if(ok){
        input.sw[i]=cap[i].width();input.sh[i]=cap[i].height();input.layout.aspect(i,input.sw[i],input.sh[i]);
      }
      tex[i]=ok?src:still[0].Get();
    }
    android();
  }
};
