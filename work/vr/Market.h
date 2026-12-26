#pragma once
#include "Session.h"
#include "Bar.h"
#ifdef DESK_FEATURE_DLL
#include "HostBridge.h"
#endif
#include "installer/StoreJob.h"
#include <shlobj.h>
#include <future>
#include <cwctype>
#include <chrono>
#include <set>
#include <cstdlib>
#include <sstream>
#include <algorithm>
#include <functional>
#pragma comment(lib,"shell32.lib")
#pragma comment(lib,"uuid.lib")

class Market {
 public:
  enum Page { Catalog, Files, Details, Confirm, Done, Busy, Error };
  struct Item {
    std::string pkg,hash;
    std::wstring name,summary,version,categories,license,english,find;
    unsigned long long bytes=0;
    int rank=99;
  };
  struct File {fs::path path;std::wstring name;bool folder;};
  struct Box {int x,y,w,h,key;};
  struct Directory {std::vector<File> rows;std::wstring error;};
  static constexpr int W=672,H=768;
  StoreJob job;
  fs::path base,cache;
  bool shown=false,dirty=true,needRefresh=false,keys=false;
  std::string wantOpen;
  std::set<std::string> installed;
  bool mayLaunch=false;
  Page page=Catalog,origin=Catalog;
  std::vector<Item> all;
  std::vector<int> match;
  std::vector<File> files;
  std::vector<Box> boxes;
  std::future<std::vector<Item>> catalog;
  std::future<Directory> scan;
  int first=0,index=0,category=0,hover=-1,held=-1;
  ULONGLONG unlock=0,lastScroll=0;
  std::wstring query,note,header,sub,source,version,action,stamp;
  std::string command,pkg,digest;
  bool fromRepo=false,updating=false;
  unsigned long long size=0;
  fs::path folder,selected;
  Item chosen;
  static std::wstring wide(const std::string& s){
    int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),(int)s.size(),nullptr,0);
    std::wstring out(n,0);if(n)MultiByteToWideChar(CP_UTF8,0,s.data(),(int)s.size(),out.data(),n);return out;
  }
  static std::string lower(std::string s){for(auto& c:s)if(c>='A'&&c<='Z')c+=32;return s;}
  static std::wstring fold(std::wstring s){for(auto& c:s)c=towlower(c);return s;}
  static std::wstring ell(std::wstring s,size_t n){
    if(s.size()>n){s.resize(n-1);if(!s.empty()&&s.back()>=0xD800&&s.back()<=0xDBFF)s.pop_back();s+=L"…";}return s;
  }
  static std::wstring mb(unsigned long long n){
    wchar_t b[50]{};if(n<1048576)swprintf_s(b,L"%llu KB",(n+1023)/1024);
    else swprintf_s(b,L"%.1f MB",double(n)/1048576.);return b;
  }
  static std::vector<std::string> parts(std::string line,char sep='\t'){
    line.erase(std::remove(line.begin(),line.end(),'\r'),line.end());
    std::vector<std::string> v;size_t start=0,pos;
    while((pos=line.find(sep,start))!=std::string::npos){v.push_back(line.substr(start,pos-start));start=pos+1;}
    v.push_back(line.substr(start));return v;
  }
  static bool valid(const std::string& pkg,const std::string& hash){
    return !pkg.empty()&&pkg.size()<230&&pkg.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._")==std::string::npos&&
      hash.size()==64&&hash.find_first_not_of("0123456789abcdefABCDEF")==std::string::npos;
  }
  static std::vector<Item> parse(const fs::path& path){
    std::ifstream in(path,std::ios::binary);
    std::vector<Item> out;std::string line;
    const std::vector<std::string> highlights={"org.videolan.vlc","org.schabi.newpipe","org.fossify.filemanager","org.fossify.gallery","org.koreader.launcher.fdroid","org.fossify.calculator","de.danoeh.antennapod","org.mozilla.fennec_fdroid","eu.faircode.email","com.artifex.mupdf.viewer.app","org.kiwix.kiwixmobile","org.breezyweather","org.fossify.notes","de.markusfisch.android.binaryeye","org.tasks","com.termux","org.telegram.messenger","org.jellyfin.mobile","org.libreoffice.viewer","de.westnordost.streetcomplete","net.osmand.plus"};
    while(getline(in,line)&&out.size()<40000){
      if(line.size()>98304)continue;auto c=parts(line);
      if(c.size()<9||!valid(c[0],c[5]))continue;
      Item x;x.pkg=c[0];x.name=wide(c[1]);x.summary=wide(c[2]);x.version=wide(c[3]);x.bytes=std::strtoull(c[4].c_str(),nullptr,10);
      x.hash=lower(c[5]);x.categories=wide(c[6]);x.license=wide(c[7]);if(c.size()>=10)x.english=wide(c[9]);
      if(x.name.empty())x.name=wide(x.pkg);
      x.find=fold(x.name+L" "+x.english+L" "+wide(x.pkg)+L" "+x.categories+L" "+x.summary);
      if(c.size()>10&&!c[10].empty()){
        auto summary=wide(c[10]);
        x.find+=L" "+fold(summary);
        if(deskui::english())x.summary=std::move(summary);
      }
      if(deskui::english()&&!x.english.empty())x.name=x.english;
      auto p=std::find(highlights.begin(),highlights.end(),x.pkg);
      if(p!=highlights.end())x.rank=int(p-highlights.begin());
      out.push_back(std::move(x));
    }
    std::stable_sort(out.begin(),out.end(),[](const Item& a,const Item& b){if(a.rank!=b.rank)return a.rank<b.rank;return a.name<b.name;});return out;
  }
  void fill(){
    first=0;match.clear();auto q=fold(query);
    static const std::vector<std::vector<std::wstring>> groups={{},{L"Media",L"Audio",L"Video",L"Music",L"Player",L"Radio",L"Podcast",L"Photo"},{L"Internet",L"Browser",L"Connectivity",L"Messaging",L"Network",L"Social"},{L"Reading",L"Book",L"Education",L"News",L"Literature"},{L"Tool",L"System",L"File",L"Office",L"Productiv",L"Writing",L"Calculator",L"Note"},{L"Game",L"Puzzle",L"Arcade",L"Strategy",L"Board"}};
    for(int i=0;i<(int)all.size();i++){
      const auto& x=all[i];
      if(category>0&&category<(int)groups.size()){
        bool hit=false;
        for(auto& word:groups[category])if(x.categories.find(word)!=std::wstring::npos){hit=true;break;}
        if(!hit)continue;
      }
      if(category==6&&!installed.count(x.pkg))continue;
      if(!q.empty()&&x.find.find(q)==std::wstring::npos)continue;
      match.push_back(i);
    }
    if(!q.empty())std::stable_partition(match.begin(),match.end(),[&](int i){auto& x=all[i];return x.find.rfind(q,0)==0||fold(x.english).rfind(q,0)==0;});
    dirty=true;
  }
  void load(){
#ifdef DESK_FEATURE_DLL
    deskhot::services->marketLoad(this);
#else
    if(catalog.valid())return;
    auto p=cache/L"catalog.tsv";
    catalog=std::async(std::launch::async,[p]{return parse(p);});dirty=true;
#endif
  }
  static fs::path known(REFKNOWNFOLDERID id){
    PWSTR path=nullptr;fs::path result;
    if(SUCCEEDED(SHGetKnownFolderPath(id,KF_FLAG_DONT_VERIFY,nullptr,&path))){result=path;CoTaskMemFree(path);}return result;
  }
  static Directory browse(const fs::path& p){
    Directory d;std::error_code ec;
    if(p.empty()){
      auto drives=GetLogicalDrives();
      for(int i=0;i<26;i++)if(drives&(1<<i)){
        std::wstring name=L"A:\\";name[0]=wchar_t(L'A'+i);
        auto type=GetDriveTypeW(name.c_str());
        if(type==DRIVE_FIXED||type==DRIVE_REMOVABLE)d.rows.push_back({fs::path(name),L"磁盘  "+name,true});
      }
      return d;
    }
    std::vector<File> dirs;
    for(fs::directory_iterator it(p,ec),end;it!=end&&!ec;it.increment(ec)){
      const auto& item=*it;auto path=item.path();
      std::wstring leaf=path.filename().wstring();
      if(leaf.empty()||leaf[0]==L'.')continue;
      DWORD attr=GetFileAttributesW(path.c_str());
      if(attr==INVALID_FILE_ATTRIBUTES||(attr&(FILE_ATTRIBUTE_SYSTEM|FILE_ATTRIBUTE_HIDDEN|FILE_ATTRIBUTE_REPARSE_POINT)))continue;
      if(attr&FILE_ATTRIBUTE_DIRECTORY)dirs.push_back({path,leaf,true});
      else if(fold(path.extension().wstring())==L".apk")d.rows.push_back({path,leaf,false});
    }
    if(ec)d.error=L"无法打开此文件夹";
    auto sort=[](const File& x,const File& y){return x.name<y.name;};
    std::sort(d.rows.begin(),d.rows.end(),sort);std::sort(dirs.begin(),dirs.end(),sort);
    d.rows.insert(d.rows.end(),dirs.begin(),dirs.end());return d;
  }
  void openFolder(fs::path p){
#ifdef DESK_FEATURE_DLL
    deskhot::services->marketFolder(this,p.native());
#else
    if(scan.valid())return;
    page=origin=Files;index=0;files.clear();folder=p;dirty=true;note.clear();
    scan=std::async(std::launch::async,[p]{return browse(p);});
#endif
  }
  void show(bool local){
    shown=true;dirty=true;held=hover=-1;
    if(job.running()){page=Busy;return;}
    if(page==Done||page==Confirm||page==Error)return;
    if(local){if(scan.valid()){page=origin=Files;return;}openFolder(known(FOLDERID_Downloads));return;}
    page=origin=Catalog;if(all.empty())load();else if(category==6)fill();
  }
  void go(Page p){
    page=p;held=hover=-1;dirty=true;boxes.clear();unlock=GetTickCount64()+150;
  }
  void fail(std::wstring msg){note=msg.empty()?L"未能完成操作，请重试":msg;go(Error);}
  void start(std::string op,std::wstring arg=L"",std::string hash=""){
#ifdef DESK_FEATURE_DLL
    deskhot::services->marketStart(this,op,arg,hash);
#else
    command=op;
    if(!job.start(base,op,arg,hash)){fail(L"已有任务正在处理");return;}
    go(Busy);
#endif
  }
  void probe(){start("probe",selected.wstring());}
  // Consume and destroy async state in the same module that created it.
  // Result handling and follow-up commands below remain hot-reloadable.
  bool pollWorkers(){
#ifdef DESK_FEATURE_DLL
    return deskhot::services->marketPoll(this);
#else
    if(catalog.valid()&&catalog.wait_for(std::chrono::milliseconds(0))==std::future_status::ready){
      try{all=catalog.get();}catch(...){all.clear();}
      std::string when;std::ifstream in(cache/L"index-time.txt");std::getline(in,when);stamp=wide(when.substr(0,10));
      fill();
    }
    if(scan.valid()&&scan.wait_for(std::chrono::milliseconds(0))==std::future_status::ready){
      try{auto d=scan.get();files=std::move(d.rows);note=d.error;}catch(...){note=L"文件夹暂时不可用";}dirty=true;
    }
    return job.poll();
#endif
  }
  void tick(){
    if(!pollWorkers())return;
    dirty=true;if(job.running())return;
    auto result=parts(job.output,'\n');auto c=parts(result[0]);
    if(job.exitCode!=0){
      fail(wide(c.size()>=2&&c[0]=="ERR"?c[1]:job.message));return;
    }
    if(command=="sync"){load();go(Catalog);return;}
    if(command=="list"){
      files.clear();index=0;folder=L"/sdcard/Download";note=L"头显下载目录没有独立 APK";
      for(auto& s:result)if(s.rfind("/sdcard/Download/",0)==0){
        auto path=fs::path(wide(s));files.push_back({path,path.filename().wstring(),false});
      }
      go(Files);return;
    }
    if(command=="download"){selected=cache/L"apk"/(chosen.hash+".apk");probe();return;}
    if(command=="probe"){
      if(c.size()<7||c[0]!="OK"||!valid(c[1],c[2])){fail(L"无法读取 APK 的包名和版本");return;}
      if(fromRepo&&(chosen.hash!=lower(c[2])||chosen.pkg!=c[1])){fail(L"包名或文件摘要与商店目录不符，已停止");return;}
      pkg=c[1];digest=c[2];size=std::strtoull(c[3].c_str(),nullptr,10);
      header=fromRepo?chosen.name:wide(c[4]);if(header.empty())header=selected.filename().wstring();
      version=wide(c[5]);if(version.empty())version=fromRepo?chosen.version:L"未知";
      updating=c[6]=="update";
      source=fromRepo?L"F-Droid 官方仓库":selected.wstring();
      go(Confirm);unlock=GetTickCount64()+600;return;
    }
    if(command=="install"){
      if(c.size()<2||c[0]!="OK"||c[1]!=pkg){fail(L"安装返回异常，请在应用列表中核对");return;}
      needRefresh=true;installed.insert(pkg);go(Done);return;
    }
  }
  int find(int x,int y)const{for(auto& b:boxes)if(x>=b.x&&x<b.x+b.w&&y>=b.y&&y<b.y+b.h)return b.key;return -1;}
  void point(int x,int y){int k=find(x,y);if(hover!=k){hover=k;dirty=true;}}
  bool press(int x,int y){held=GetTickCount64()>=unlock?find(x,y):-1;dirty=true;return held>=0;}
  int pageSize()const{return page==Files?6:keys?3:6;}
  void scroll(int d){
    if(page!=Catalog&&page!=Files)return;
    auto now=GetTickCount64();if(now-lastScroll<140)return;lastScroll=now;
    int& n=page==Files?index:first;
    int total=int(page==Files?files.size():match.size());
    n=std::clamp(n+(d>0?-1:1),0,std::max(0,total-pageSize()));dirty=true;
  }
  void eraseSearch(){
    if(query.empty())return;
    query.pop_back();fill();
  }
  void up(bool abort){
    int k=held;held=-1;dirty=true;if(abort||k<0||k!=hover)return;
    if(k==1){if(!job.running()&&page!=Done&&page!=Error)go(origin);shown=false;return;}
    if(job.running())return;
    if(k==2){show(false);return;}
    if(k==3){show(true);return;}
    if(k==4){start("sync");return;}
    if(k==5){keys=!keys;first=0;return;}
    if(k==6){query.clear();fill();return;}
    if(k>=10&&k<=16){category=k-10;fill();return;}
    if(k==20||k==21){
      int& n=page==Files?index:first;int total=int(page==Files?files.size():match.size());
      int step=pageSize();n=std::clamp(n+(k==20?-step:step),0,total?((total-1)/step)*step:0);return;
    }
    if(k>=30&&k<36){
      int pos=k-30;
      if(page==Catalog&&pos+first<(int)match.size()){chosen=all[match[first+pos]];fromRepo=true;go(Details);}
      else if(page==Files&&pos+index<(int)files.size()){
        auto f=files[pos+index];if(f.folder){openFolder(f.path);return;}
        selected=f.path;fromRepo=false;probe();
      }
      return;
    }
    if(k==40){go(origin);return;}
    if(k==41&&page==Details){start("download",wide(chosen.pkg),chosen.hash);return;}
    if(k==42&&page==Confirm&&valid(pkg,digest)){start("install",selected.wstring(),digest);return;}
    if(k==43&&page==Done&&mayLaunch){wantOpen=pkg;go(origin);shown=false;return;}
    if(k==44&&page==Done){go(origin);shown=false;return;}
    if(k==50){openFolder(known(FOLDERID_Downloads));return;}
    if(k==51){openFolder(known(FOLDERID_Desktop));return;}
    if(k==52){openFolder({});return;}
    if(k==53&&!scan.valid()){start("list");return;}
    if(k==54){openFolder(folder==folder.root_path()||folder.wstring()==L"/sdcard/Download"?fs::path{}:folder.parent_path());return;}
    if(k==60){eraseSearch();return;}
    if(k>=100&&k<=227&&query.size()<64){query.push_back(wchar_t(k-100));fill();return;}
  }
#include "MarketPaint.inl"
};
