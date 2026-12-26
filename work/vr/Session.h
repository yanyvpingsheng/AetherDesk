#pragma once
#include <windows.h>
#include <d3d11.h>
#include <dxgi1_2.h>
#include <wrl/client.h>
#define XR_USE_PLATFORM_WIN32
#define XR_USE_GRAPHICS_API_D3D11
#include "DispatchXR.h"
#include <openxr/openxr_platform.h>
#include <string>
#include <stdexcept>
#include <vector>
#include <array>
#include <sstream>
#include <iostream>
#include <functional>
#include "Hands.h"
#include "Layout.h"
using Microsoft::WRL::ComPtr;
#ifdef DESK_FEATURE_DLL
inline std::ofstream* featureEvents=nullptr;
#define TRACE(x) do { if(featureEvents)(*featureEvents)<<GetTickCount64()<<" "<<x<<std::endl; }while(0)
#else
extern std::ofstream events;
#define TRACE(x) do { events<<GetTickCount64()<<" "<<x<<std::endl; }while(0)
#endif
inline void checkxr(XrResult r,const char* stage){
  if(XR_FAILED(r))throw std::runtime_error(std::string(stage)+" "+std::to_string(r));
}
#define XRDO(x) checkxr((x),#x)
inline void checkhr(HRESULT hr,const char* s){
  if(FAILED(hr)){std::ostringstream os;os<<s<<" HRESULT 0x"<<std::hex<<unsigned(hr);throw std::runtime_error(os.str());}
}
struct Chain{
  XrSwapchain swap{};
  int w=0,h=0;
  std::vector<ComPtr<ID3D11RenderTargetView>> views;
  XrSwapchainSubImage sub()const{return {swap,{{0,0},{w,h}},0};}
  void make(XrSession session,ID3D11Device* device,DXGI_FORMAT fmt,int width,int height){
    if(w==width&&h==height&&swap)return;
    close();w=width;h=height;
    XrSwapchainCreateInfo ci{XR_TYPE_SWAPCHAIN_CREATE_INFO};
    ci.usageFlags=XR_SWAPCHAIN_USAGE_COLOR_ATTACHMENT_BIT|XR_SWAPCHAIN_USAGE_SAMPLED_BIT|XR_SWAPCHAIN_USAGE_TRANSFER_SRC_BIT;
    ci.format=fmt;ci.sampleCount=ci.faceCount=ci.arraySize=ci.mipCount=1;ci.width=w;ci.height=h;
    XRDO(xrCreateSwapchain(session,&ci,&swap));
    uint32_t n=0;XRDO(xrEnumerateSwapchainImages(swap,0,&n,nullptr));
    std::vector<XrSwapchainImageD3D11KHR> images(n,{XR_TYPE_SWAPCHAIN_IMAGE_D3D11_KHR});
    XRDO(xrEnumerateSwapchainImages(swap,n,&n,reinterpret_cast<XrSwapchainImageBaseHeader*>(images.data())));
    views.resize(n);D3D11_RENDER_TARGET_VIEW_DESC rd{};rd.Format=fmt;rd.ViewDimension=D3D11_RTV_DIMENSION_TEXTURE2D;
    for(unsigned i=0;i<n;i++)checkhr(device->CreateRenderTargetView(images[i].texture,&rd,&views[i]),"XR texture");
  }
  template<class F>void draw(const F& render){
    uint32_t index=0;XrSwapchainImageAcquireInfo ai{XR_TYPE_SWAPCHAIN_IMAGE_ACQUIRE_INFO};
    XRDO(xrAcquireSwapchainImage(swap,&ai,&index));
    XrSwapchainImageWaitInfo wi{XR_TYPE_SWAPCHAIN_IMAGE_WAIT_INFO};wi.timeout=XR_INFINITE_DURATION;
    XRDO(xrWaitSwapchainImage(swap,&wi));render(views[index].Get());
    XrSwapchainImageReleaseInfo ri{XR_TYPE_SWAPCHAIN_IMAGE_RELEASE_INFO};XRDO(xrReleaseSwapchainImage(swap,&ri));
  }
  void close(){views.clear();if(swap)xrDestroySwapchain(swap);swap={};}
  ~Chain(){close();}
};
constexpr XrViewConfigurationType stereo=XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;
struct Runtime {
  XrInstance instance{};XrSystemId system{};XrSession session{};XrSpace local{},viewSpace{};
  ComPtr<ID3D11Device> gpu;
  ComPtr<ID3D11DeviceContext> ctx;
  DXGI_FORMAT format=DXGI_FORMAT_UNKNOWN;
  int limit=4096;
  Hands hands;
  Chain sky[2];
  XrSessionState state=XR_SESSION_STATE_UNKNOWN;
  bool running=false,closing=false,resetView=true;
  XrSpace space(XrReferenceSpaceType t){
    XrReferenceSpaceCreateInfo sci{XR_TYPE_REFERENCE_SPACE_CREATE_INFO};
    sci.referenceSpaceType=t;sci.poseInReferenceSpace.orientation.w=1;XrSpace p{};
    XRDO(xrCreateReferenceSpace(session,&sci,&p));return p;
  }
  void initialize(bool probe){
    // Scope the Khronos loader override to this process. Do not alter system OpenXR settings.
    aether::selectMeta();
    bool direct=adminApp();TRACE("elevated="<<direct);prepareXR(direct);
    XrInstanceCreateInfo ii{XR_TYPE_INSTANCE_CREATE_INFO};
    strcpy_s(ii.applicationInfo.applicationName,"AetherDesk");ii.applicationInfo.applicationVersion=7;
    strcpy_s(ii.applicationInfo.engineName,"Direct3D 11");ii.applicationInfo.apiVersion=XR_MAKE_VERSION(1,0,0);
    const char* ext=XR_KHR_D3D11_ENABLE_EXTENSION_NAME;ii.enabledExtensionCount=1;ii.enabledExtensionNames=&ext;
    XRDO(xrCreateInstance(&ii,&instance));bindXR(instance);XrInstanceProperties info{XR_TYPE_INSTANCE_PROPERTIES};
    XRDO(xrGetInstanceProperties(instance,&info));TRACE("runtime="<<info.runtimeName);
    if(!strstr(info.runtimeName,"Oculus")&&!strstr(info.runtimeName,"Meta"))throw std::runtime_error("OpenXR did not select Meta");
    XrSystemGetInfo si{XR_TYPE_SYSTEM_GET_INFO};si.formFactor=XR_FORM_FACTOR_HEAD_MOUNTED_DISPLAY;
    XRDO(xrGetSystem(instance,&si,&system));XrSystemProperties sys{XR_TYPE_SYSTEM_PROPERTIES};
    XRDO(xrGetSystemProperties(instance,system,&sys));limit=std::min({4096,(int)sys.graphicsProperties.maxSwapchainImageHeight,(int)sys.graphicsProperties.maxSwapchainImageWidth});
    TRACE("headset="<<sys.systemName<<" limit="<<limit);
    PFN_xrGetD3D11GraphicsRequirementsKHR req=nullptr;
    XRDO(xrGetInstanceProcAddr(instance,"xrGetD3D11GraphicsRequirementsKHR",reinterpret_cast<PFN_xrVoidFunction*>(&req)));
    XrGraphicsRequirementsD3D11KHR need{XR_TYPE_GRAPHICS_REQUIREMENTS_D3D11_KHR};XRDO(req(instance,system,&need));
    ComPtr<IDXGIFactory1> fac;checkhr(CreateDXGIFactory1(IID_PPV_ARGS(&fac)),"DXGI");
    ComPtr<IDXGIAdapter1> adapter;
    for(UINT i=0;;++i){
      if(FAILED(fac->EnumAdapters1(i,adapter.ReleaseAndGetAddressOf())))throw std::runtime_error("VR GPU not found");
      DXGI_ADAPTER_DESC1 desc{};adapter->GetDesc1(&desc);
      if(!memcmp(&desc.AdapterLuid,&need.adapterLuid,sizeof(LUID)))break;
    }
    D3D_FEATURE_LEVEL level{};
    checkhr(D3D11CreateDevice(adapter.Get(),D3D_DRIVER_TYPE_UNKNOWN,nullptr,D3D11_CREATE_DEVICE_BGRA_SUPPORT,nullptr,0,D3D11_SDK_VERSION,&gpu,&level,&ctx),"VR GPU");
    if(level<need.minFeatureLevel)throw std::runtime_error("D3D11 level");
    if(probe)return;
    XrGraphicsBindingD3D11KHR graphics{XR_TYPE_GRAPHICS_BINDING_D3D11_KHR};graphics.device=gpu.Get();
    XrSessionCreateInfo ci{XR_TYPE_SESSION_CREATE_INFO};ci.next=&graphics;ci.systemId=system;
    XRDO(xrCreateSession(instance,&ci,&session));TRACE("session ready");
    local=space(XR_REFERENCE_SPACE_TYPE_LOCAL);viewSpace=space(XR_REFERENCE_SPACE_TYPE_VIEW);
    hands.setup(instance,session);TRACE("Touch actions attached");
    uint32_t n=0;XRDO(xrEnumerateSwapchainFormats(session,0,&n,nullptr));std::vector<int64_t> formats(n);
    XRDO(xrEnumerateSwapchainFormats(session,n,&n,formats.data()));
    for(auto f:{DXGI_FORMAT_R8G8B8A8_UNORM_SRGB,DXGI_FORMAT_B8G8R8A8_UNORM_SRGB,DXGI_FORMAT_R8G8B8A8_UNORM,DXGI_FORMAT_B8G8R8A8_UNORM}){
      if(std::find(formats.begin(),formats.end(),f)!=formats.end()){format=f;break;}
    }
    if(format==DXGI_FORMAT_UNKNOWN)throw std::runtime_error("No compatible OpenXR color format");
    TRACE("format="<<format);
    XrViewConfigurationView rec[2]={{XR_TYPE_VIEW_CONFIGURATION_VIEW},{XR_TYPE_VIEW_CONFIGURATION_VIEW}};uint32_t eyes=0;
    XRDO(xrEnumerateViewConfigurationViews(instance,system,stereo,2,&eyes,rec));
    if(eyes!=2)throw std::runtime_error("Expected two views");
    for(int i=0;i<2;i++){
      auto& v=rec[i];
      int w=std::min({int(v.maxImageRectWidth),limit,std::clamp(int(v.recommendedImageRectWidth),1952,2848)});
      int h=std::min({int(v.maxImageRectHeight),limit,std::clamp(int(v.recommendedImageRectHeight),2080,3040)});
      TRACE("depth eye="<<i<<" resolution="<<w<<"x"<<h);
      sky[i].make(session,gpu.Get(),format,w,h);
    }
  }
  void poll(){
    XrEventDataBuffer e{XR_TYPE_EVENT_DATA_BUFFER};
    while(xrPollEvent(instance,&e)==XR_SUCCESS){
      if(e.type==XR_TYPE_EVENT_DATA_INSTANCE_LOSS_PENDING)closing=true;
      if(e.type==XR_TYPE_EVENT_DATA_REFERENCE_SPACE_CHANGE_PENDING)resetView=true;
      if(e.type==XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED){
        state=reinterpret_cast<XrEventDataSessionStateChanged*>(&e)->state;
        TRACE("XR state="<<int(state));
        if(state==XR_SESSION_STATE_READY&&!running){
          XrSessionBeginInfo b{XR_TYPE_SESSION_BEGIN_INFO};b.primaryViewConfigurationType=stereo;
          XRDO(xrBeginSession(session,&b));running=true;
        }else if(state==XR_SESSION_STATE_STOPPING){
          if(running){xrEndSession(session);running=false;}closing=true;
        }else if(state==XR_SESSION_STATE_EXITING||state==XR_SESSION_STATE_LOSS_PENDING)closing=true;
      }
      e={XR_TYPE_EVENT_DATA_BUFFER};
    }
  }
  ~Runtime(){
    if(ctx)ctx->ClearState();
    for(auto& s:sky)s.close();
    hands.destroy();
    if(viewSpace)xrDestroySpace(viewSpace);if(local)xrDestroySpace(local);
    if(session)xrDestroySession(session);if(instance&&xrDestroyInstance)xrDestroyInstance(instance);
  }
};
