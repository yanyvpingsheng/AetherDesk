#pragma once
#include <windows.h>
#include <string>

// Local IPC only. Never fetch or parse a GitHub response on the frame thread.
// Use the EXE's directory. A hot module can run from a versioned subdirectory.
struct UpdatePanelData {
    std::wstring version, status, notes;
    bool available=false, automatic=false;
};
namespace updatepanelio {
inline std::wstring root(){
    wchar_t buf[4096]{};
    DWORD n=GetModuleFileNameW(nullptr,buf,_countof(buf));
    if(!n||n>=_countof(buf))return {};
    std::wstring file(buf,n);
    auto pos=file.find_last_of(L"\\/");
    return pos==std::wstring::npos?std::wstring{}:file.substr(0,pos+1);
}
inline bool regular(const std::wstring& path){
    DWORD attr=GetFileAttributesW(path.c_str());
    return attr!=INVALID_FILE_ATTRIBUTES && !(attr&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT));
}
inline std::wstring read(const std::wstring& path,DWORD limit){
    if(limit>8192)return {};
    HANDLE h=CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
        nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL|FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
    if(h==INVALID_HANDLE_VALUE)return {};
    char bytes[8193];
    DWORD got=0;
    bool ok=ReadFile(h,bytes,limit+1,&got,nullptr)!=FALSE;
    CloseHandle(h);
    if(!ok||!got||got>limit)return {};
    std::wstring text(got,L'\0');
    int len=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,bytes,got,text.data(),got);
    if(!len)return {};
    text.resize(len);
    if(text.front()==0xfeff)text.erase(0,1);
    if(text.find(L'\0')!=std::wstring::npos)return {};
    while(!text.empty()&&(text.back()==L'\n'||text.back()==L'\r'))text.pop_back();
    return text;
}
inline UpdatePanelData readAll(const std::wstring& base){
    UpdatePanelData result;
    if(base.empty())return result;
    result.version=read(base+L"version.txt",32);
    result.available=!result.version.empty()&&regular(base+L"AetherUpdate.exe");
    result.automatic=result.available&&!regular(base+L"update-off.txt");
    if(!result.available)return result;
    auto folder=base+L".updates\\";
    result.status=read(folder+L"status.txt",512);
    result.notes=read(folder+L"notes.txt",8192);
    return result;
}
}
inline UpdatePanelData ReadUpdatePanel(){
    return updatepanelio::readAll(updatepanelio::root());
}
inline bool RequestPanelUpdate(){
    auto path=updatepanelio::root();
    if(path.empty())return false;
    const auto exe=path+L"AetherUpdate.exe";
    if(!updatepanelio::regular(exe)||!updatepanelio::regular(path+L"version.txt"))return false;
    // Same manual action as the hub. --check wakes an existing worker through
    // .updates/check, or takes the per-install lock and checks on its own.
    std::wstring args=L"\""+exe+L"\" --check";
    STARTUPINFOW si{};si.cb=sizeof(si);
    PROCESS_INFORMATION pi{};
    if(!CreateProcessW(exe.c_str(),args.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,
                       nullptr,path.c_str(),&si,&pi))return false;
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return true;
}
