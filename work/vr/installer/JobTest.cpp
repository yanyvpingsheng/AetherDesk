#include "StoreJob.h"
#include <fstream>
#include <iostream>
#include <chrono>
namespace fs=std::filesystem;
int n=0;
void check(bool v){if(!v){std::cerr<<"error #"<<n<<std::endl;exit(1);}++n;}
bool waitFor(StoreJob& s){
  bool progress=false;auto stop=GetTickCount64()+15000;
  while(s.running()){
    if(GetTickCount64()>stop)exit(3);
    if(s.poll()&&s.running())progress=true;
    Sleep(8);
  }
  std::cout<<s.exitCode<<" "<<s.message<<std::endl;
  check(!s.poll());return progress;
}
int main(){
  // Prevent even read-only discovery against a real device from this fixture.
  SetEnvironmentVariableW(L"AETHERDESK_ADB",L"disabled");
  auto dir=fs::current_path();
  auto apk=fs::absolute(dir/L"fixture/sample.apk").lexically_normal();
  StoreJob s;
  check(!s.start(dir,"install",apk.native(),"BAD"));
  check(!s.start(dir,"download",L"com.example/../../path",std::string(64,'a')));
  check(!s.start(dir,"other"));
  check(s.start(dir,"probe",apk.native()));check(s.running());check(!s.start(dir,"list"));waitFor(s);
  check(s.output.rfind("OK\torg.example.player\t",0)==0);check(s.percent==100);
  check(s.output.find("\tSample\t1.2.3\t")!=std::string::npos);
  check(s.start(dir,"probe",L"C:\\file \"bad\" 中文.apk"));waitFor(s);check(s.exitCode==1&&s.output.rfind("ERR\t",0)==0);
  auto fake=dir/L"fixture"/L"Java 中文";
  if(fs::exists(fake/L"Store.jar")){
    check(s.start(fake,"sync"));check(waitFor(s));check(s.exitCode==0&&s.percent==100&&s.message=="已更新");
    check(s.start(fake,"download",L"org.test",std::string(64,'a')));check(waitFor(s));check(s.exitCode==11&&s.message=="测试失败");
  }
  std::cout<<n<<" checks passed."<<std::endl;
}
