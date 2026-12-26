#include "../Verify.h"
#include <iostream>
#include <cctype>

int tests=0;
static void check(bool ok){
    ++tests;
    if(!ok){std::cerr<<"check "<<tests<<" failed\n";std::exit(1);}
}
int main(int argc,char** argv){
    if(argc!=4)return 2;
    namespace fs=std::filesystem;
    const std::string old=argv[1],cur=argv[2],changed=argv[3];
    fs::path dir=L"trial";
    using deskhot::authentic;
    auto sig=dir/(cur+".sig");
    auto priorSig=dir/(old+".sig");
    auto open=[](const fs::path& path){
        HANDLE h=CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
        check(h!=INVALID_HANDLE_VALUE);
        return h;
    };
    const fs::path path=dir/(cur+".dll");
    auto dll=open(path);
    HANDLE attempt=CreateFileW(path.c_str(),GENERIC_WRITE,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
    check(attempt==INVALID_HANDLE_VALUE);
    LARGE_INTEGER off{},zero{},position{};off.QuadPart=7;
    check(SetFilePointerEx(dll,off,nullptr,FILE_BEGIN));
    check(authentic(dll,sig,cur));
    check(SetFilePointerEx(dll,zero,&position,FILE_CURRENT)&&position.QuadPart==7);
    auto upper=cur;
    for(auto& c:upper)c=char(std::toupper(static_cast<unsigned char>(c)));
    check(!authentic(dll,sig,upper));
    check(!authentic(dll,sig,cur+"\n"));
    check(!authentic(dll,sig,cur.substr(1)));
    check(!authentic(dll,sig,old));
    check(!authentic(dll,priorSig,cur));
    check(!authentic(dll,L"flipped.sig",cur));
    check(!authentic(dll,L"trailing.sig",cur));
    check(!authentic(dll,L"short.sig",cur));
    check(!authentic(dll,L"missing.sig",cur));
    check(!authentic(dll,{},cur));
    check(!authentic(nullptr,sig,cur));
    check(!authentic(INVALID_HANDLE_VALUE,sig,cur));
    check(SetFilePointerEx(dll,zero,&position,FILE_CURRENT)&&position.QuadPart==7);
    CloseHandle(dll);
    auto prior=open(dir/(old+".dll"));
    check(authentic(prior,priorSig,old));
    CloseHandle(prior);
    auto altered=open(L"altered.bin");
    check(!authentic(altered,sig,cur));
    check(!authentic(altered,sig,changed));
    CloseHandle(altered);
    std::cout<<tests<<" CNG checks passed. No sample module loaded or executed.\n";
}
