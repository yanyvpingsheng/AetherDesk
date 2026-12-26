#pragma once
#include <windows.h>
#include <filesystem>
#include <string>
#include <sstream>

namespace aether {
using Path=std::filesystem::path;
inline std::wstring env(const wchar_t* key){
    DWORD need=GetEnvironmentVariableW(key,nullptr,0);
    if(!need||need>32768)return {};
    std::wstring value(need,0);
    auto length=GetEnvironmentVariableW(key,value.data(),need);
    if(!length||length>=need)return {};
    value.resize(length);
    return value;
}
inline Path absolute(std::wstring s){
    auto start=s.find_first_not_of(L" \t\"");
    if(start==s.npos)return {};
    s=s.substr(start,s.find_last_not_of(L" \t\"")-start+1);
    if(s.size()<3||s[1]!=L':'||(s[2]!=L'\\'&&s[2]!=L'/')||s.find(L'"')!=s.npos)return {};
    Path result(s);
    return result.is_absolute()?result:Path{};
}
inline bool file(const Path& path){
    std::error_code ec;
    return path.is_absolute()&&std::filesystem::is_regular_file(path,ec);
}
inline Path installRoot(){
    std::wstring path(32768,0);
    auto n=GetModuleFileNameW(nullptr,path.data(),DWORD(path.size()));
    if(!n||n>=path.size())return {};
    path.resize(n);
    auto root=Path(path).parent_path();
    if(root.filename()==L"VR"&&root.parent_path().filename()==L"Link工具")root=root.parent_path().parent_path();
    return root;
}
inline Path inPath(const wchar_t* name){
    std::wistringstream paths(env(L"PATH"));
    std::wstring part;
    while(std::getline(paths,part,L';')){
        auto dir=absolute(part);
        if(!dir.empty()&&file(dir/name))return dir/name;
    }
    return {};
}
inline Path findAdb(){
    auto custom=env(L"AETHERDESK_ADB");
    if(!custom.empty())return absolute(custom);
    auto root=installRoot();
    for(auto folder:{root/L"tools",root,absolute(env(L"ANDROID_HOME"))/L"platform-tools",
                     absolute(env(L"ANDROID_SDK_ROOT"))/L"platform-tools",
                     absolute(env(L"LOCALAPPDATA"))/L"Android"/L"Sdk"/L"platform-tools"}){
        if(file(folder/L"adb.exe"))return folder/L"adb.exe";
    }
    return inPath(L"adb.exe");
}
inline const Path& adb(){
    static const auto result=findAdb();
    return result;
}
inline Path java(){
    auto custom=env(L"AETHERDESK_JAVA");
    if(!custom.empty())return absolute(custom);
    for(auto folder:{installRoot()/L"runtime"/L"bin",absolute(env(L"JAVA_HOME"))/L"bin"})
        for(auto name:{L"javaw.exe",L"java.exe"})if(file(folder/name))return folder/name;
    auto path=inPath(L"javaw.exe");
    return path.empty()?inPath(L"java.exe"):path;
}

// The host is the only selector. It checks USB transport, model, manufacturer,
// and Android user before posting the target in its live state. Pin that choice
// for this process and its APK helper. Missing identity never means "any device".
inline constexpr auto usbKey=L"AETHERDESK_SESSION_USB";
inline constexpr auto sdkKey=L"AETHERDESK_SESSION_SDK";
inline constexpr auto abiKey=L"AETHERDESK_SESSION_ABIS";
inline bool usbId(const std::wstring& id){
    return !id.empty()&&id.size()<=128&&id[0]!=L'-'&&id[0]!=L'_'&&
        id.find_first_not_of(L"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")==id.npos&&
        _wcsnicmp(id.c_str(),L"emulator-",9)&&_wcsnicmp(id.c_str(),L"adb-",4)&&_wcsicmp(id.c_str(),L"unknown");
}
inline void clearSession(){
    for(auto key:{usbKey,sdkKey,abiKey})SetEnvironmentVariableW(key,nullptr);
}
inline bool bindQuest(const std::string& serial,const std::string& sdk,const std::string& abis){
    if(serial.size()>128||sdk.empty()||sdk.size()>3||sdk[0]=='0'||sdk.find_first_not_of("0123456789")!=sdk.npos||
       abis.empty()||abis.size()>160||abis.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_,.-")!=abis.npos)return false;
    const std::wstring id(serial.begin(),serial.end());
    if(!usbId(id))return false;
    auto old=env(usbKey);
    if(!old.empty()&&old!=id)return false;
    return SetEnvironmentVariableW(sdkKey,std::wstring(sdk.begin(),sdk.end()).c_str())&&
           SetEnvironmentVariableW(abiKey,std::wstring(abis.begin(),abis.end()).c_str())&&
           SetEnvironmentVariableW(usbKey,id.c_str());
}
inline std::wstring quest(const std::wstring& args){
    auto serial=env(usbKey);
    if(adb().empty()||!usbId(serial))return {};
    return L"\""+adb().native()+L"\" -s "+serial+L" "+args;
}
}
