#pragma once
#include "Session.h"
#include "RuntimeTools.h"
#include "Bar.h"
#include "Market.h"
#include "DirectTouch.h"
#ifdef DESK_FEATURE_DLL
#include "HostBridge.h"
#endif
#include <cctype>
#include <limits>
#include <map>
#include <memory>
#include <vector>
struct Apps {
  fs::path base,live;
  DirectTouch touch;
  Market market;
  struct Entry {std::string pkg;std::wstring label;bool system;};
  std::vector<Entry> list;
  std::map<std::string,std::unique_ptr<Gdiplus::Bitmap>> icons;
  std::string nonce,active,previous;
  std::wstring status=L"连接中";
  bool online=false,busy=false,compact=false,video=false,inImage=false,dirty=true;
  int id=0,offset=0,available=0,hover=-1;
  DWORD hostId=0;
  ULONGLONG pending=0,exitCheck=0,checkAt=0;
  int width() const {return compact?62:192;}
  int total() const {return market.shown?Market::W:width()+480;}
  static constexpr int rows=6;
  static std::wstring widen(const std::string& s){
    int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),(int)s.size(),nullptr,0);
    std::wstring out(n,0);if(n)MultiByteToWideChar(CP_UTF8,0,s.data(),(int)s.size(),out.data(),n);return out;
  }
  static std::vector<std::string> split(const std::string& line){
    std::istringstream in(line);std::string v;std::vector<std::string> items;
    while(getline(in,v,'\t'))items.push_back(v);return items;
  }
  static bool pkgName(const std::string& n){
    return !n.empty()&&n.size()<230&&n.find("..")==std::string::npos&&n[0]!='.'&&
        n.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._")==std::string::npos;
  }
  static bool process(DWORD pid,const fs::path& path){
    HANDLE h=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION|SYNCHRONIZE,FALSE,pid);
    if(!h)return false;
    wchar_t buffer[4096]{};DWORD n=4096;
    bool ok=WaitForSingleObject(h,0)==WAIT_TIMEOUT&&QueryFullProcessImageNameW(h,0,buffer,&n)&&!_wcsicmp(path.c_str(),buffer);
    CloseHandle(h);return ok;
  }
  bool started()const{return hostId&&process(hostId,base/L"Host.exe");}
  bool launch(){
    auto exe=base/L"Host.exe";
    if(!fs::is_regular_file(exe))return false;
    STARTUPINFOW si{sizeof(si)};PROCESS_INFORMATION pi{};
    if(!CreateProcessW(exe.c_str(),nullptr,nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,base.c_str(),&si,&pi))return false;
    CloseHandle(pi.hThread);CloseHandle(pi.hProcess);return true;
  }
  bool read(){
    auto path=live/L"state.txt";
    HANDLE h=CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(h==INVALID_HANDLE_VALUE)return false;
    std::string bytes(128*1024,0);DWORD n=0;auto ok=ReadFile(h,bytes.data(),(DWORD)bytes.size(),&n,nullptr);CloseHandle(h);
    if(!ok||!n||n==bytes.size())return false;
    bytes.resize(n);bytes.erase(std::remove(bytes.begin(),bytes.end(),'\r'),bytes.end());
    if(bytes==previous&&started())return true;
    std::istringstream in(bytes);std::string line;
    if(!getline(in,line))return false;
    auto cols=split(line);
    if(cols.size()<8||cols[1].size()!=32||cols[1].find_first_not_of("0123456789abcdef")!=std::string::npos)return false;
    DWORD pid=std::strtoul(cols[0].c_str(),nullptr,10);
    if(!pid||!process(pid,base/L"Host.exe"))return false;
    int next=std::atoi(cols[2].c_str());if(next<0||next>100000)return false;
    if(cols[7]=="1"&&(cols.size()!=11||!aether::bindQuest(cols[8],cols[9],cols[10]))){
      touch.cancel();touch.attach(0);id=0;online=video=inImage=false;dirty=true;
      status=L"头显已更换，请重启桌面。";return true;
    }
    if(cols[7]!="1")next=0;
    bool identity=hostId!=pid||nonce!=cols[1];
    if(identity||id!=next){touch.cancel();touch.attach(0);inImage=false;video=false;}
    hostId=pid;nonce=cols[1];id=next;
    busy=cols[5]=="1";online=cols[7]=="1";status=widen(cols[6]);available=std::atoi(cols[4].c_str());
    bool reveal=active!=cols[3];active=cols[3];previous=bytes;dirty=true;
    list.clear();
    while(getline(in,line)){
      auto c=split(line);if(c.size()<3||!pkgName(c[0]))continue;
      if(reveal&&active==c[0])offset=std::max(0,int(list.size())-rows+1);
      list.push_back({c[0],widen(c[1]),c[2]=="1"});
    }
    std::set<std::string> names;for(auto& app:list)names.insert(app.pkg);
    if(names!=market.installed){market.installed=std::move(names);market.dirty=true;if(market.category==6)market.fill();}
    limit();return true;
  }
  void poll(bool allowStart){
    auto now=GetTickCount64();
    market.tick();
    if(checkAt>now)return;
    checkAt=now+265;
    if(exitCheck&&now>exitCheck){exitCheck=0;dirty=true;}
    if(pending&&now>pending){pending=0;dirty=true;}
    if(read()||started()){
      bool can=online&&!busy&&!pending&&market.installed.count(market.pkg)&&
         std::any_of(list.begin(),list.end(),[&](const Entry& e){return e.pkg==market.pkg;});
      if(market.mayLaunch!=can){market.mayLaunch=can;market.dirty=true;}
      if(!busy&&online&&!pending){
        if(market.needRefresh){if(command("refresh"))market.needRefresh=false;}
        else if(!market.wantOpen.empty()){
          if(can&&market.wantOpen==market.pkg&&pkgName(market.pkg)&&command("switch\t"+market.pkg))market.wantOpen.clear();
          else {market.wantOpen.clear();market.shown=true;market.fail(L"无法打开，请刷新安卓应用列表");}
        }
      }
      return;
    }
    if(hostId){touch.cancel();touch.attach(0);hostId=0;previous.clear();id=0;online=false;dirty=true;video=false;status=L"重新连接中";list.clear();}
    if(allowStart&&now>=relaunch){relaunch=now+9000;TRACE("launch host="<<launch());}
  }
  ULONGLONG relaunch=0;
  bool command(std::string value){
    if(!started()||nonce.size()!=32)return false;
    static unsigned counter=0;
    auto f=live/("cmd-"+nonce+"-"+std::to_string(GetTickCount64())+"-"+std::to_string(counter++)+".txt");
    auto tmp=f;tmp+=L".tmp";
    {std::ofstream out(tmp,std::ios::binary);out<<value;if(!out.flush())return false;}
    if(!MoveFileExW(tmp.c_str(),f.c_str(),MOVEFILE_WRITE_THROUGH))return false;
    dirty=true;pending=GetTickCount64()+700;return true;
  }
  void limit(){offset=std::clamp(offset,0,std::max(0,int(list.size())-rows));}
  int hit(int x,int y)const{
    if(x<0||x>=width()||y<0||y>=768)return -1;
    if(y<69)return 0;
    if(y<120)return 4;
    if(y<171)return 5;
    if(y<211)return 1;
    if(y>=628&&y<692)return 2;
    if(y>=692)return 3;
    if(y>=211&&y<211+rows*60){int n=(y-211)/60+offset;return n<(int)list.size()?10+n:-1;}
    return -1;
  }
  void pointer(int x=-1,int y=-1){
    if(market.shown){market.point(x,y);return;}
    int next=hit(x,y);if(hover!=next){hover=next;dirty=true;}
  }
  POINT local(int x,int y)const{return {std::clamp(x-width(),0,479),std::clamp(y,0,767)};}
  bool canExit()const{for(auto& e:list)if(e.pkg==active)return !e.system;return false;}
  bool down(int x,int y){
    inImage=false;
    if(market.shown)return market.press(x,y);
    if(x>=width()){
      if(!video||!online||busy||id<1||pending)return false;
      inImage=touch.down(local(x,y));return inImage;
    }
    int button=hit(x,y);if(button!=2)exitCheck=0;
    if(button==0){compact=!compact;dirty=true;return true;}
    if(button==4||button==5){market.show(button==5);return true;}
    if(busy||pending)return false;
    if(button==1)return command("refresh");
    if(button==2&&canExit()){
      if(exitCheck>GetTickCount64()){exitCheck=0;return command("exit\t"+active);}
      exitCheck=GetTickCount64()+3200;dirty=true;return true;
    }
    if(button==3&&id)return command("back");
    if(button>=10&&online)return command("switch\t"+list[button-10].pkg);
    return false;
  }
  void move(int x,int y){if(inImage)touch.move(local(x,y));}
  void up(bool abort){if(market.shown){market.up(abort);return;}if(abort)touch.cancel();else touch.up();inImage=false;}
  void scroll(int x,int y,int d){
    if(market.shown){market.scroll(d);return;}
    if(x<width()){offset+=d>0?-1:1;limit();dirty=true;return;}
    if(video&&online&&!busy&&!pending)touch.scroll(local(x,y),d);
  }
  Gdiplus::Bitmap* icon(const std::string& pkg){
#ifdef DESK_FEATURE_DLL
    // Cached Bitmap objects have a virtual destructor. Their vtables must
    // belong to the EXE even after the module that painted them is unloaded.
    return deskhot::services->appIcon(this,pkg);
#else
    auto found=icons.find(pkg);
    if(found!=icons.end())return found->second.get();
    auto path=base/L"icons"/(pkg+".png");
    std::unique_ptr<Gdiplus::Bitmap> b;
    if(fs::is_regular_file(path)){
      b.reset(Gdiplus::Bitmap::FromFile(path.c_str()));
      if(b&&b->GetLastStatus()!=Gdiplus::Ok)b.reset();
    }
    return icons.emplace(pkg,std::move(b)).first->second.get();
#endif
  }
  void paint(std::vector<unsigned char>& dst){
    using namespace deskbar;using namespace Gdiplus;
    int w=width();dst.resize(w*768*4);
    Bitmap bmp(w,768,w*4,PixelFormat32bppARGB,dst.data());
    Graphics g(&bmp);prepare(g);g.Clear(color(0x101e31));
    auto label=[&](const wchar_t* s,int y,int size,unsigned c,bool strong=false){text(g,s,float(w)/2,y,size,c,strong,w-14);};
    auto bg=[&](int key,int y,int h,bool selected=false){
      auto hot=key==hover;
      rect(g,6.f,float(y),w-12.f,float(h),12,hot?0x285772:selected?0x144c57:0x192b42,selected?mint:hot?0x84b9ed:0x213955,selected?1.7f:1.f);
    };
    if(hover==0)bg(0,5,57);
    if(!compact){
      text(g,L"安卓应用",67,24,22,ice,true,113);text(g,L"‹",163,32,36,mint,true,28);
      auto sub=(busy||pending)?L"处理中…":online?L"USB  ·  单应用模式":L"待连接";
      text(g,sub,77,48,14,online?mint:muted,false,140);
    }else label(L"›",31,38,mint,true);
    bg(4,70,46,true);label(compact?L"店":L"开源商店",93,20,mint,true);
    bg(5,121,46);label(compact?L"装":L"安装 APK",144,19,ice,true);
    bg(1,172,37);label(compact?L"刷":L"刷新列表",190,17,muted);
    for(int j=0;j<rows&&j+offset<(int)list.size();++j){
      auto& app=list[j+offset];bool on=active==app.pkg;int y=211+60*j;
      bg(j+offset+10,y+3,55,on);
      auto b=icon(app.pkg);
      if(b)g.DrawImage(b,compact?13:15,y+14,36,36);
      else{
        rect(g,14.f,y+15.f,34.f,34.f,10,0x304b71,0x476b90,1);
        text(g,app.label.substr(0,1).c_str(),31,y+32,18,ice,true,28,false);
      }
      if(!compact)text(g,app.label.c_str(),117,y+32,18,on?mint:ice,on,123,false);
    }
    if(!compact){
      auto summary=std::to_wstring(list.size())+deskui::choose(L" 个应用    ",L" apps   ")+std::to_wstring(available)+deskui::choose(L" MB 可用",L" MB free");
      label(summary.c_str(),585,14,muted);
      label((list.size()>rows?L"摇杆上下翻页":deskui::message(status).c_str()),608,14,mint);
    }else if(list.size()>rows)label(L"↕",596,19,mint);
    bg(2,631,54);label(exitCheck?(compact?L"确认":L"再点退出应用"):(compact?L"退":L"退出当前应用"),658,18,canExit()?0xffbaa6:0x63748c,true);
    bg(3,697,62);label(compact?L"←":L"←   返回上一页",727,18,ice,true);
    dirty=false;
  }
};
