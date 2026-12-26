// This test runs under scripts/Test.ps1 in an isolated temporary directory.
// Its own copy named AetherUpdate.exe is a stub. No headset or network access.
#include "../UpdatePanelIO.h"
#include <filesystem>
#include <fstream>
#include <iostream>
namespace fs=std::filesystem;
static void put(const fs::path& path,const std::string& s){std::ofstream(path,std::ios::binary)<<s;}
#define CHECK(expr) do{if(!(expr)){std::cerr<<"Failed line "<<__LINE__<<": "<<#expr<<"\n";return 1;}}while(false)
int wmain(int argc,wchar_t** argv){
    const fs::path base=updatepanelio::root();
    if(argc==2&&std::wstring(argv[1])==L"--check"){
        if(fs::equivalent(fs::current_path(),base))
            put(base/L"worker.ok","manual");
        return 0;
    }
    CHECK(base.filename().empty()&&base.parent_path().filename().wstring().find(L"Panel test ")==0);
    CHECK(!ReadUpdatePanel().available&&!RequestPanelUpdate());
    fs::copy_file(base/"PanelIO.exe",base/"AetherUpdate.exe");
    CHECK(!ReadUpdatePanel().available&&!RequestPanelUpdate());
    put(base/"version.txt","0.1.2");
    auto a=ReadUpdatePanel();
    CHECK(a.available&&a.automatic&&a.version==L"0.1.2"&&a.notes.empty()&&a.status.empty());
    const auto dir=base/".updates";
    fs::create_directory(dir);
    put(dir/"status.txt","current\n0.1.2\n");
    CHECK(ReadUpdatePanel().status==L"current\n0.1.2");
    put(base/"update-off.txt","");
    put(dir/"status.txt","downloading\n0.1.3\n1536\n2048\n");
    put(dir/"notes.txt",u8"\ufeff0.1.3\n更新工具栏\nNew toolbar\n");
    a=ReadUpdatePanel();
    CHECK(!a.automatic&&a.status==L"downloading\n0.1.3\n1536\n2048"&&a.notes==L"0.1.3\n更新工具栏\nNew toolbar");
    put(dir/"notes.txt",std::string(8193,'a'));
    put(dir/"status.txt",std::string(1,char(0xff)));
    CHECK(ReadUpdatePanel().notes.empty()&&ReadUpdatePanel().status.empty());
    put(dir/"notes.txt",std::string("ab\0c",4));
    CHECK(ReadUpdatePanel().notes.empty());
    CHECK(RequestPanelUpdate());
    for(int i=0;i<240&&!fs::exists(base/"worker.ok");++i)Sleep(20);
    CHECK(fs::exists(base/"worker.ok"));
    std::cout<<"VR panel IPC passed (legacy, progress, UTF-8, bounds, manual check with automatic updates off).\n";
}
