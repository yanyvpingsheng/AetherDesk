#include "Feeds.h"
#include "RuntimeTools.h"
#include "Spatial.h"
#include "Shots.h"
#include "hot/Loader.h"
#include "scene/World.h"
#include "mobile/Mobile.h"
#include "mobile/Panel.h"
#include "mods/Registry.h"
#include <roapi.h>
#include <shellapi.h>
#include <cstdio>
#include <utility>
#include <cstdlib>
#include <chrono>
#include <thread>
#include <cstring>
#include <system_error>
#include <iomanip>
#include <limits>
std::ofstream events;
constexpr wchar_t title[]=L"AetherDesk · 以太桌面";
constexpr wchar_t haltName[]=L"Local\\AetherDesk-Exit";
static fs::path home,bin;
// Diagnostic mode: count signal in the Android video region, with no pixels
// recorded, no input events, no changes to either Android or PC focus.
static bool hasVideo(Runtime& xr,ID3D11ShaderResourceView* src){
  ComPtr<ID3D11Resource> res;src->GetResource(&res);
  ComPtr<ID3D11Texture2D> t,s;checkhr(res.As(&t),"texture view");
  D3D11_TEXTURE2D_DESC d{};t->GetDesc(&d);d.Usage=D3D11_USAGE_STAGING;d.BindFlags=0;d.CPUAccessFlags=D3D11_CPU_ACCESS_READ;d.MiscFlags=0;
  checkhr(xr.gpu->CreateTexture2D(&d,nullptr,&s),"verify texture");xr.ctx->CopyResource(s.Get(),t.Get());
  D3D11_MAPPED_SUBRESOURCE m{};checkhr(xr.ctx->Map(s.Get(),0,D3D11_MAP_READ,0,&m),"verify signal");
  int low=255,hi=0;
  for(unsigned y=d.Height/6;y<d.Height*5/6;y+=8)for(unsigned x=d.Width*4/10;x<d.Width*9/10;x+=8){
    auto p=(unsigned char*)m.pData+m.RowPitch*y+x*4;int g=(p[0]+p[1]+p[2])/3;
    low=std::min(g,low);hi=std::max(g,hi);
  }
  xr.ctx->Unmap(s.Get(),0);return hi-low>12;
}
static int desk(bool test,HANDLE stop){
  Runtime xr;xr.initialize(test);
  Paint paint;paint.init(xr.gpu.Get());
  Spatial spatial;spatial.init(xr.gpu.Get());
  Control input;input.phone.base=bin;input.phone.live=bin/L"live";
  Feeds src(xr,input);
  deskhot::Loader updates;
  updates.start(bin/L"features",src);
  src.init(test,home);
  if(test){
    for(int j=0;j<300;j++){Sleep(30);src.update();if(j>=12&&src.desktopOk()&&input.ready[1])break;if(j>55&&!src.liveId&&src.desktopOk())break;}
    bool valid=input.ready[1]&&input.phone.touch.probe();
    bool visible=input.ready[1]&&hasVideo(xr,src.tex[1]);
    src.bar();TRACE("battery "<<src.power.summary());
    TRACE("probe allPC="<<src.desktopOk()<<" n="<<src.screens.size()<<" host="<<input.phone.started()<<" overlay="<<valid<<" video="<<visible<<" error="<<src.stream.error());
    return src.desktopOk()&&(!src.liveId||valid)?0:4;
  }
  qscene::World world;world.start(home/L"场景",xr.gpu.Get());
  deskmods::Registry plugins;plugins.start(home/L"插件",xr.gpu.Get());
  Mobile wireless;PersonalPanel<Mobile> personal(wireless,src);
  try{wireless.start(xr.gpu.Get(),home.wstring());}catch(...){input.notice(L"手机投屏暂不可用");}
  Shots shots;bool wasFocused=false;
  ULONGLONG twoSec=GetTickCount64()+2000,frames=0,summary=0;int lastTrack=-1;
  auto previous=std::chrono::steady_clock::now();
  while(!xr.closing&&!input.quit&&WaitForSingleObject(stop,0)!=WAIT_OBJECT_0){
    xr.poll();if(xr.closing)break;
    updates.tick(src);
    if(!xr.running){Sleep(20);continue;}
    XrFrameWaitInfo wi{XR_TYPE_FRAME_WAIT_INFO};XrFrameState state{XR_TYPE_FRAME_STATE};
    XRDO(xrWaitFrame(xr.session,&wi,&state));XrFrameBeginInfo bi{XR_TYPE_FRAME_BEGIN_INFO};XRDO(xrBeginFrame(xr.session,&bi));
    auto t=state.predictedDisplayTime;
    XrFrameEndInfo ei{XR_TYPE_FRAME_END_INFO};ei.displayTime=t;ei.environmentBlendMode=XR_ENVIRONMENT_BLEND_MODE_OPAQUE;
    XrCompositionLayerProjection layer{XR_TYPE_COMPOSITION_LAYER_PROJECTION};
    XrCompositionLayerProjectionView proj[2]{};
    const XrCompositionLayerBaseHeader* layers[1]{};
    auto now=std::chrono::steady_clock::now();float dt=std::clamp(std::chrono::duration<float>(now-previous).count(),.001f,.04f);previous=now;
    auto focused=xr.state==XR_SESSION_STATE_FOCUSED&&state.shouldRender;
    if(!focused){if(wasFocused)input.cancel();xr.hands.clear();}
    wasFocused=focused;
    if(state.shouldRender){
      XrViewLocateInfo vi{XR_TYPE_VIEW_LOCATE_INFO};vi.viewConfigurationType=stereo;vi.space=xr.local;vi.displayTime=t;
      XrViewState vs{XR_TYPE_VIEW_STATE};XrView eyes[2]={{XR_TYPE_VIEW},{XR_TYPE_VIEW}};uint32_t count=0;
      XRDO(xrLocateViews(xr.session,&vi,&vs,2,&count,eyes));
      if(count==2&&(vs.viewStateFlags&XR_VIEW_STATE_ORIENTATION_VALID_BIT)){
        Pose head=eyes[0].pose;head.position=(eyes[0].pose.position+eyes[1].pose.position)*.5f;
        XrSpaceLocation loc{XR_TYPE_SPACE_LOCATION};
        if(XR_SUCCEEDED(xrLocateSpace(xr.viewSpace,xr.local,t,&loc))&&(loc.locationFlags&3)==3)head=loc.pose;
        src.update();personal.update();
        if(xr.resetView){
          input.cancel();input.layout.center(head);xr.resetView=false;

        }
        if(focused){
          xr.hands.update(xr.local,t);src.ui.advance(input,head,xr.hands,dt);
          int track=int(xr.hands.left.tracked)+2*int(xr.hands.right.tracked);
          if(lastTrack!=track){TRACE("tracked hands mask="<<track);lastTrack=track;}
        }
        plugins.update(input,head);
        world.update(input,updates.module());world.begin(input,xr.hands,head);
        shots.update(src,focused);src.bar();
        layer.space=xr.local;layer.viewCount=2;layer.views=proj;
        for(int i=0;i<2;i++){
          auto& chain=xr.sky[i];
          chain.draw([&](auto rt){
            if(world.original())paint.sky(rt,chain.w,chain.h,eyes[i].pose.orientation,eyes[i].fov);
            if(!world.draw(input,rt,chain.w,chain.h,i,eyes[i]))
              paint.sky(rt,chain.w,chain.h,eyes[i].pose.orientation,eyes[i].fov);
            plugins.draw(input,rt,chain.w,chain.h,i,eyes[i]);
            spatial.begin(rt,chain.w,chain.h,eyes[i]);
            for(int n=0;n<input.layout.visibleCount();n++){
              int p=input.layout.visibleId(n);
              auto board=input.layout.board(p);
              Hit a=input.finger[0].hit,b=input.finger[1].hit;
              if(a.panel!=p||shots.view)a={};if(b.panel!=p||shots.view)b={};
              int pressed=input.down==p?1<<input.owner:0;
              int w=p==2?2048:input.sw[p],h=p==2?312:input.sh[p];
              spatial.draw(src.tex[p],board,w>0?w:1280,h>0?h:720,a.u,a.v,b.u,b.v,pressed,input.layout.mask(p));
            }
            if(shots.digit){
              spatial.end();spatial.begin(rt,chain.w,chain.h,eyes[i]);
              shots.drawBadge(src,spatial,head);
            }
            spatial.end();
            if(shots.view&&i==0)shots.save(src,rt,L"VR视野");
          });
          proj[i]={XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW};proj[i].pose=eyes[i].pose;proj[i].fov=eyes[i].fov;proj[i].subImage=chain.sub();
        }
        layers[0]=reinterpret_cast<XrCompositionLayerBaseHeader*>(&layer);
        ei.layers=layers;ei.layerCount=1;
      }else input.cancel();
    }
    XRDO(xrEndFrame(xr.session,&ei));if(ei.layerCount)frames++;
    if(GetTickCount64()>=twoSec){
      TRACE("rendered frames="<<frames<<" focused="<<focused<<" pc="<<src.desktopOk()<<" monitorCount="<<src.screens.size()<<" android="<<input.ready[1]);
      twoSec=GetTickCount64()+(summary++<3?5000:30000);
    }
  }
  input.cancel();input.persist();TRACE("leaving desktop");
  if(xr.running&&!xr.closing){
    xrRequestExitSession(xr.session);for(int k=0;k<50&&xr.running;k++){xr.poll();Sleep(10);}
  }
  return 0;
}
int WINAPI wWinMain(HINSTANCE,HINSTANCE,LPWSTR cmd,int){
  SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
  if(!wcscmp(cmd,L"--lang=zh"))SetEnvironmentVariableW(L"AETHERDESK_LANG",L"zh");
  if(!wcscmp(cmd,L"--lang=en"))SetEnvironmentVariableW(L"AETHERDESK_LANG",L"en");
  const bool test=wcsstr(cmd,L"--check")!=nullptr;
  if(wcsstr(cmd,L"--exit")){
    HANDLE s=OpenEventW(EVENT_MODIFY_STATE,FALSE,haltName);if(s){SetEvent(s);CloseHandle(s);}return 0;
  }
  aether::clearSession();
  HANDLE one=CreateMutexW(nullptr,TRUE,L"Local\\AetherDesk-Desktop");
  if(!one||GetLastError()==ERROR_ALREADY_EXISTS){
    if(!test)MessageBoxW(nullptr,deskui::choose(L"以太桌面已经在运行。请戴上头显，按一次 Meta 键收起 Link 菜单。",
        L"AetherDesk is already running. Put on your headset and press the Meta button to hide the Link menu."),title,MB_OK|MB_ICONINFORMATION);
    return 0;
  }
  HANDLE stop=CreateEventW(nullptr,TRUE,FALSE,haltName);
  wchar_t name[MAX_PATH*4]{};GetModuleFileNameW(nullptr,name,_countof(name));
  auto dir=fs::path(name).parent_path();home=dir;bin=dir;
  // Also cover direct launches outside the hub. The worker owns network I/O,
  // signature checks and downloads. Neither XR initialization nor frames wait.
  if(!test){
    auto updater=dir/L"AetherUpdate.exe";
    std::wstring args=L"\""+updater.native()+L"\" --watch";
    STARTUPINFOW si{};si.cb=sizeof(si);PROCESS_INFORMATION pi{};
    if(CreateProcessW(updater.c_str(),args.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,
                      nullptr,dir.c_str(),&si,&pi)){
      CloseHandle(pi.hThread);CloseHandle(pi.hProcess);
    }
  }
  if(fs::exists(dir/L"Link工具"/L"VR"))bin=dir/L"Link工具"/L"VR";
  else if(dir.parent_path().filename()==L"Link工具")home=dir.parent_path().parent_path();
  else if(dir.parent_path().filename()==L"work")home=dir.parent_path().parent_path()/L"outputs";
  events.open(bin/(test?L"check.log":L"session.log"),std::ios::trunc);
  int result=2;ULONG_PTR token{};Gdiplus::GdiplusStartupInput gdip;
  HRESULT init=RoInitialize(RO_INIT_MULTITHREADED);
  try{
    checkhr(init,"Windows runtime");
    if(!adminApp()&&!LoadLibraryExW((bin/L"openxr_loader.dll").c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32))
      throw std::runtime_error("OpenXR loader missing");
    if(Gdiplus::GdiplusStartup(&token,&gdip,nullptr)!=Gdiplus::Ok)throw std::runtime_error("GDI startup");
    result=desk(test,stop);
  }catch(const std::exception& e){
    TRACE("error="<<e.what());
    if(!test){
      std::string err=e.what();std::wstring text=deskui::choose(L"未能打开以太桌面。请先连接有线 Link 并唤醒头显。安卓后台会保留。\n\n",
          L"AetherDesk could not start. Connect wired Link and wake your headset. Your Android session is preserved.\n\n");
      text+=deskui::message(Apps::widen(err));MessageBoxW(nullptr,text.c_str(),title,MB_OK|MB_ICONWARNING);
    }
  }
  if(token)Gdiplus::GdiplusShutdown(token);
  if(SUCCEEDED(init))RoUninitialize();CloseHandle(stop);CloseHandle(one);
  return result;
}
