#include <windows.h>
#include "MetaRuntime.h"
#include <openxr/openxr.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
int main(){
  FILE* log = fopen("probe.log","w");
  try{aether::selectMeta();}catch(...){fclose(log);return 1;}
  uint32_t n=0; auto r=xrEnumerateInstanceExtensionProperties(nullptr,0,&n,nullptr);
  fprintf(log,"extensions %d %u\n",r,n);fflush(log);
  if(XR_FAILED(r))return 2;
  std::vector<XrExtensionProperties> props(n,{XR_TYPE_EXTENSION_PROPERTIES});xrEnumerateInstanceExtensionProperties(nullptr,n,&n,props.data());
  for(auto& p:props)if(strstr(p.extensionName,"D3D11")||strstr(p.extensionName,"overlay")||strstr(p.extensionName,"OCULUS"))fprintf(log,"%s\n",p.extensionName);
  XrInstanceCreateInfo ci{XR_TYPE_INSTANCE_CREATE_INFO};ci.applicationInfo.apiVersion=XR_MAKE_VERSION(1,0,0);strcpy_s(ci.applicationInfo.applicationName,"AetherDesk");
  const char *ext="XR_KHR_D3D11_enable";ci.enabledExtensionCount=1;ci.enabledExtensionNames=&ext;
  XrInstance x{};r=xrCreateInstance(&ci,&x);fprintf(log,"create %d\n",r);fflush(log);
  if(XR_FAILED(r))return 3;XrInstanceProperties rt{XR_TYPE_INSTANCE_PROPERTIES};xrGetInstanceProperties(x,&rt);fprintf(log,"runtime %s\n",rt.runtimeName);
  XrSystemGetInfo si{XR_TYPE_SYSTEM_GET_INFO};si.formFactor=XR_FORM_FACTOR_HEAD_MOUNTED_DISPLAY;XrSystemId id{};
  r=xrGetSystem(x,&si,&id);fprintf(log,"system %d\n",r);
  if(XR_SUCCEEDED(r)){XrSystemProperties sys{XR_TYPE_SYSTEM_PROPERTIES};xrGetSystemProperties(x,id,&sys);fprintf(log,"headset %s, max W=%d H=%d layers=%d\n",sys.systemName,sys.graphicsProperties.maxSwapchainImageWidth,sys.graphicsProperties.maxSwapchainImageHeight,sys.graphicsProperties.maxLayerCount);}
  fclose(log);xrDestroyInstance(x);return 0;
}
