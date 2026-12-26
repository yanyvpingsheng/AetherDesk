#pragma once
#include <windows.h>
#include "MetaRuntime.h"
#include <d3d11.h>
#define XR_NO_PROTOTYPES
#include <openxr/openxr.h>
#include <openxr/openxr_loader_negotiation.h>
#include <stdexcept>
#include <string>
inline PFN_xrGetInstanceProcAddr xrGetInstanceProcAddr{};
inline PFN_xrCreateInstance xrCreateInstance{};
inline PFN_xrCreateSwapchain xrCreateSwapchain{};
inline PFN_xrEnumerateViewConfigurationViews xrEnumerateViewConfigurationViews{};
inline PFN_xrEnumerateSwapchainImages xrEnumerateSwapchainImages{};
inline PFN_xrAcquireSwapchainImage xrAcquireSwapchainImage{};
inline PFN_xrWaitSwapchainImage xrWaitSwapchainImage{};
inline PFN_xrReleaseSwapchainImage xrReleaseSwapchainImage{};
inline PFN_xrDestroySwapchain xrDestroySwapchain{};
inline PFN_xrCreateReferenceSpace xrCreateReferenceSpace{};
inline PFN_xrGetInstanceProperties xrGetInstanceProperties{};
inline PFN_xrGetSystem xrGetSystem{};
inline PFN_xrGetSystemProperties xrGetSystemProperties{};
inline PFN_xrCreateSession xrCreateSession{};
inline PFN_xrEnumerateSwapchainFormats xrEnumerateSwapchainFormats{};
inline PFN_xrPollEvent xrPollEvent{};
inline PFN_xrBeginSession xrBeginSession{};
inline PFN_xrEndSession xrEndSession{};
inline PFN_xrDestroySpace xrDestroySpace{};
inline PFN_xrDestroySession xrDestroySession{};
inline PFN_xrDestroyInstance xrDestroyInstance{};
inline PFN_xrWaitFrame xrWaitFrame{};
inline PFN_xrBeginFrame xrBeginFrame{};
inline PFN_xrLocateViews xrLocateViews{};
inline PFN_xrLocateSpace xrLocateSpace{};
inline PFN_xrEndFrame xrEndFrame{};
inline PFN_xrRequestExitSession xrRequestExitSession{};
inline PFN_xrStringToPath xrStringToPath{};
inline PFN_xrCreateActionSet xrCreateActionSet{};
inline PFN_xrCreateAction xrCreateAction{};
inline PFN_xrSuggestInteractionProfileBindings xrSuggestInteractionProfileBindings{};
inline PFN_xrCreateActionSpace xrCreateActionSpace{};
inline PFN_xrAttachSessionActionSets xrAttachSessionActionSets{};
inline PFN_xrGetActionStatePose xrGetActionStatePose{};
inline PFN_xrGetActionStateFloat xrGetActionStateFloat{};
inline PFN_xrGetActionStateBoolean xrGetActionStateBoolean{};
inline PFN_xrGetActionStateVector2f xrGetActionStateVector2f{};
inline PFN_xrSyncActions xrSyncActions{};
inline PFN_xrDestroyActionSet xrDestroyActionSet{};

// The elevated desktop always uses the installed Meta runtime from Program Files.
// No user-controlled manifest or registry changes. One runtime for this instance.
inline bool adminApp(){
  HANDLE token{};if(!OpenProcessToken(GetCurrentProcess(),TOKEN_QUERY,&token))return false;
  TOKEN_ELEVATION info{};DWORD size{};
  BOOL ok=GetTokenInformation(token,TokenElevation,&info,sizeof(info),&size);
  CloseHandle(token);return ok&&info.TokenIsElevated!=0;
}
template<class Fn>inline void resolveXR(XrInstance instance,const char* name,Fn& output){
  if(XR_FAILED(xrGetInstanceProcAddr(instance,name,reinterpret_cast<PFN_xrVoidFunction*>(&output)))||!output)
    throw std::runtime_error(std::string("OpenXR runtime missing ")+name);
}
inline void prepareXR(bool direct){
  if(direct){
    auto lib=LoadLibraryExW((aether::metaFolder()/L"LibOVRRTImpl64_1.dll").c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
    if(!lib)throw std::runtime_error("Meta PC runtime unavailable");
    auto negotiate=reinterpret_cast<PFN_xrNegotiateLoaderRuntimeInterface>(GetProcAddress(lib,"xrNegotiateLoaderRuntimeInterface"));
    if(!negotiate)throw std::runtime_error("Meta runtime handshake unavailable");
    XrNegotiateLoaderInfo info{XR_LOADER_INTERFACE_STRUCT_LOADER_INFO,XR_LOADER_INFO_STRUCT_VERSION,sizeof(XrNegotiateLoaderInfo),
      1,XR_CURRENT_LOADER_RUNTIME_VERSION,XR_MAKE_VERSION(1,0,0),XR_MAKE_VERSION(1,1,0xffff)};
    XrNegotiateRuntimeRequest reply{XR_LOADER_INTERFACE_STRUCT_RUNTIME_REQUEST,XR_RUNTIME_INFO_STRUCT_VERSION,sizeof(XrNegotiateRuntimeRequest)};
    auto result=negotiate(&info,&reply);
    if(XR_FAILED(result)||!reply.getInstanceProcAddr||reply.runtimeInterfaceVersion!=1)
       throw std::runtime_error("Meta runtime incompatible "+std::to_string(result));
    xrGetInstanceProcAddr=reply.getInstanceProcAddr;
  }else{
    auto dll=GetModuleHandleW(L"openxr_loader.dll");
    if(!dll)throw std::runtime_error("OpenXR loader not loaded");
    xrGetInstanceProcAddr=reinterpret_cast<PFN_xrGetInstanceProcAddr>(GetProcAddress(dll,"xrGetInstanceProcAddr"));
  }
  if(!xrGetInstanceProcAddr)throw std::runtime_error("OpenXR dispatch unavailable");
  resolveXR(XR_NULL_HANDLE,"xrCreateInstance",xrCreateInstance);
}
inline void bindXR(XrInstance instance){
  resolveXR(instance,"xrDestroyInstance",xrDestroyInstance);
  resolveXR(instance,"xrCreateSwapchain",xrCreateSwapchain);
  resolveXR(instance,"xrEnumerateViewConfigurationViews",xrEnumerateViewConfigurationViews);
  resolveXR(instance,"xrEnumerateSwapchainImages",xrEnumerateSwapchainImages);
  resolveXR(instance,"xrAcquireSwapchainImage",xrAcquireSwapchainImage);
  resolveXR(instance,"xrWaitSwapchainImage",xrWaitSwapchainImage);
  resolveXR(instance,"xrReleaseSwapchainImage",xrReleaseSwapchainImage);
  resolveXR(instance,"xrDestroySwapchain",xrDestroySwapchain);
  resolveXR(instance,"xrCreateReferenceSpace",xrCreateReferenceSpace);
  resolveXR(instance,"xrGetInstanceProperties",xrGetInstanceProperties);
  resolveXR(instance,"xrGetSystem",xrGetSystem);
  resolveXR(instance,"xrGetSystemProperties",xrGetSystemProperties);
  resolveXR(instance,"xrCreateSession",xrCreateSession);
  resolveXR(instance,"xrEnumerateSwapchainFormats",xrEnumerateSwapchainFormats);
  resolveXR(instance,"xrPollEvent",xrPollEvent);
  resolveXR(instance,"xrBeginSession",xrBeginSession);
  resolveXR(instance,"xrEndSession",xrEndSession);
  resolveXR(instance,"xrDestroySpace",xrDestroySpace);
  resolveXR(instance,"xrDestroySession",xrDestroySession);
  resolveXR(instance,"xrWaitFrame",xrWaitFrame);
  resolveXR(instance,"xrBeginFrame",xrBeginFrame);
  resolveXR(instance,"xrLocateViews",xrLocateViews);
  resolveXR(instance,"xrLocateSpace",xrLocateSpace);
  resolveXR(instance,"xrEndFrame",xrEndFrame);
  resolveXR(instance,"xrRequestExitSession",xrRequestExitSession);
  resolveXR(instance,"xrStringToPath",xrStringToPath);
  resolveXR(instance,"xrCreateActionSet",xrCreateActionSet);
  resolveXR(instance,"xrCreateAction",xrCreateAction);
  resolveXR(instance,"xrSuggestInteractionProfileBindings",xrSuggestInteractionProfileBindings);
  resolveXR(instance,"xrCreateActionSpace",xrCreateActionSpace);
  resolveXR(instance,"xrAttachSessionActionSets",xrAttachSessionActionSets);
  resolveXR(instance,"xrGetActionStatePose",xrGetActionStatePose);
  resolveXR(instance,"xrGetActionStateFloat",xrGetActionStateFloat);
  resolveXR(instance,"xrGetActionStateBoolean",xrGetActionStateBoolean);
  resolveXR(instance,"xrGetActionStateVector2f",xrGetActionStateVector2f);
  resolveXR(instance,"xrSyncActions",xrSyncActions);
  resolveXR(instance,"xrDestroyActionSet",xrDestroyActionSet);
}
