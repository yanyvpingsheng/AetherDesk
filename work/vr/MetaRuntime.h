#pragma once
#include "RuntimeTools.h"
#include <stdexcept>
#pragma comment(lib,"advapi32.lib")
namespace aether {
// Do not rely on a user's runtime override in an elevated process. Prefer
// machine registrations and the system's real Program Files directory.
inline Path machinePath(const wchar_t* subkey,const wchar_t* key,DWORD view=RRF_SUBKEY_WOW6464KEY){
    std::wstring buffer(32768,0);DWORD bytes=DWORD(buffer.size()*sizeof(wchar_t));
    if(RegGetValueW(HKEY_LOCAL_MACHINE,subkey,key,RRF_RT_REG_SZ|view,nullptr,buffer.data(),&bytes)!=ERROR_SUCCESS)return {};
    buffer.resize(wcslen(buffer.c_str()));return absolute(buffer);
}
inline Path metaFolder(){
    const auto active=machinePath(L"SOFTWARE\\Khronos\\OpenXR\\1",L"ActiveRuntime");
    const auto field=L"SOFTWARE\\Oculus VR, LLC\\Oculus";
    const auto fallback=machinePath(L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion",L"ProgramFilesDir");
    auto valid=[](const Path& dir){
        return file(dir/L"oculus_openxr_64.json")&&file(dir/L"LibOVRRTImpl64_1.dll");
    };
    if(!_wcsicmp(active.filename().c_str(),L"oculus_openxr_64.json")&&valid(active.parent_path()))return active.parent_path();
    for(auto root:{machinePath(field,L"Base"),machinePath(field,L"Base",RRF_SUBKEY_WOW6432KEY),fallback/L"Oculus"}){
        auto dir=root/L"Support"/L"oculus-runtime";
        if(valid(dir))return dir;
    }
    throw std::runtime_error("Meta Quest Link runtime not found");
}
inline void selectMeta(){
    auto manifest=metaFolder()/L"oculus_openxr_64.json";
    _wputenv_s(L"XR_RUNTIME_JSON",manifest.c_str());
    SetEnvironmentVariableW(L"XR_RUNTIME_JSON",manifest.c_str());
}
}
