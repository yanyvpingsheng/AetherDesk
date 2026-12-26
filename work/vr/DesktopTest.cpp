#include "Session.h"
#include "PcPointer.h"
#include <sstream>
struct FakePlatform {
    inline static int down=0,up=0,move=0,scroll=0;
    inline static POINT dest{};
    static quest_pc::Desktop desktop(){return {-2560,0,5120,1440};}
    static bool matches(RECT m,POINT p){return PtInRect(&m,p)!=FALSE;}
    static bool permitted(POINT){return true;}
    static std::string context(POINT){return {};}
    static UINT send(INPUT* batch,UINT n,DWORD& code){
        code=0;
        for(UINT i=0;i<n;i++){
            auto m=batch[i].mi;
            if(m.dwFlags&MOUSEEVENTF_MOVE){
                ++move;dest={LONG(5120LL*m.dx/65536)-2560,LONG(1440LL*m.dy/65536)};
            }
            if(m.dwFlags&(MOUSEEVENTF_LEFTDOWN|MOUSEEVENTF_RIGHTDOWN))++down;
            if(m.dwFlags&(MOUSEEVENTF_LEFTUP|MOUSEEVENTF_RIGHTUP))++up;
            if(m.dwFlags&MOUSEEVENTF_WHEEL)++scroll;
        }
        return n;
    }
};
using MockPointer=quest_pc::Pointer<FakePlatform>;
#define PcPointer MockPointer
#define MOCK_PC
#include "KeyOutput.h"
struct FakeKeys {
   int count=0,target=-1,display=-1;
   std::wstring value;
   void bind(int,const std::string&){}
   void clear(){}
   int repeats=0,stops=0;
   void stopRepeat(){++stops;}
   bool repeatBackspace(int d){++repeats;return send(1,L"@back",d);}
   std::wstring status(){return {};}
   bool send(int t,std::wstring v,int d){++count;target=t;value=v;display=d;return true;}
};
#define KeyOutput FakeKeys
#include "Input.h"
#include "Battery.h"
#undef KeyOutput
#undef PcPointer
std::ofstream events;
static int checks=0;
#define OK(x) do{++checks;if(!(x)){printf("FAIL line %d: %s\n",__LINE__,#x);exit(2);}}while(0)
static void save(std::vector<unsigned char>& img,const wchar_t* name,int w,int h) {
    Gdiplus::Bitmap b(w,h,w*4,PixelFormat32bppARGB,img.data());
    CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
    OK(b.Save(name,&png,nullptr)==Gdiplus::Ok);
}
static void test(){
  aether::clearSession();
  SetEnvironmentVariableW(L"AETHERDESK_ADB",L"Z:\\Aether Test\\mock adb.exe");
  OK(aether::quest(L"shell -T").empty());
  OK(!aether::bindQuest("192.168.1.9:45678","32","arm64-v8a"));
  OK(!aether::bindQuest("adb-id._adb-tls-connect._tcp","32","arm64-v8a"));
  OK(!aether::bindQuest("USB_DEMO","32 &bad","arm64-v8a"));
  OK(!aether::bindQuest("USB_DEMO","32","arm64;injected"));
  OK(aether::bindQuest("USB_DEMO","32","arm64-v8a"));
  OK(aether::quest(L"shell -T")==L"\"Z:\\Aether Test\\mock adb.exe\" -s USB_DEMO shell -T");
  OK(!aether::bindQuest("OTHER","32","arm64-v8a"));
  aether::clearSession();
  Control c;Hands hands;
  auto& s=hands.right;s.tracked=true;
  auto& l=c.layout;l.topology({3,0});
  auto& m=c.phone.market;
  c.hasDict=c.dictionary.load(L"pinyin");OK(c.hasDict);
  // Keep the test independent of the user's catalogue and installed apps.
  m.cache=fs::absolute(L"fixture/desktop");
  fs::create_directories(m.cache);
  {
    std::ofstream out(m.cache/L"catalog.tsv",std::ios::binary);
    auto item=[&](const std::string& id,const std::string& name){
      out<<id<<'\t'<<name<<"\tFixture\t1\t1234\t"<<std::string(64,'a')<<"\tMedia\tMIT\tdemo.apk\t"<<name<<'\n';
    };
    item("org.videolan.vlc","VLC");
    for(int i=0;i<4600;i++)item("org.example.app"+std::to_string(i),"Player "+std::to_string(i));
    OK(out.flush().good());
  }
  auto xray=[&](int i,float u,float v){
    auto b=l.board(i);
    return Pose{facing(b.pose.position+rot(b.pose.orientation,{(u-.5f)*b.w,(.5f-v)*b.h,0})),{}};
  };
  auto frame=[&](){c.advance({IQ,{}},hands,.026f);};
  auto click=[&](int i,float u,float v){
    s.aim=xray(i,u,v);for(int j=0;j<12;++j)frame();
    OK(c.finger[1].hit.panel==i);s.trigger=1;frame();s.trigger=0;frame();
  };
  auto bar=[&](float x,float y){click(2,x/2048,y/312);};
  auto key=[&](float x,float y){click(KeyPanel,x/1600,y/700);};
  auto app=[&](float x,float y){click(1,x/c.phone.total(),y/768);};
  std::vector<unsigned char> pix;
  Battery power;
  paintBar(pix,0,-1,false,false,true,true);power.paint(pix);save(pix,L"mainbar.png",2048,312);
  OK(!c.powerDetails);
  bar(672,257);OK(c.powerDetails&&c.shutter.mode==Shutter::Closed&&!c.kb.visible);
  bar(823,255);OK(!c.powerDetails&&!c.quit&&c.shutter.mode==Shutter::Closed);
  OK(barHit(510.f/2048,256.f/312)==-1&&barHit(865.f/2048,256.f/312)==-1);
  bar(1890,255);OK(c.kb.visible&&l.keyboardShown);
  key(975,51);OK(m.shown&&c.kb.target==2);for(int i=0;i<1000&&m.catalog.valid();i++){m.tick();Sleep(2);}
  OK(m.all.size()>4500);
  key(735,535);key(1325,435);key(605,535);
  if(m.query!=L"vlc")printf("query=%ls\n",m.query.c_str());
  OK(m.query==L"vlc"&&m.match.size()>0&&m.all[m.match.front()].pkg=="org.videolan.vlc");
  m.paint(pix);
  app(500,113);OK(m.query.empty());m.paint(pix);
  key(135,630);OK(c.kb.chinese);
  for(auto ch:std::wstring(L"nihao"))c.typeKey(std::wstring(1,ch));
  OK(!c.kb.candidates.empty()&&c.kb.candidates[0]==L"你好");
  key(791,624);OK(m.query==L"你好"&&c.kb.composition.empty());OK(!c.output.count);
  key(630,55);OK(c.kb.target==1&&!m.shown);
  c.phone.online=c.phone.video=true;c.phone.id=19;c.phone.active="org.example.reader";
  for(auto ch:std::wstring(L"zhongguo"))c.typeKey(std::wstring(1,ch));
  key(394,139);OK(c.output.value==L"中国"&&c.output.target==1&&c.output.display==19);
  key(330,54);c.typeKey(L"n");c.typeKey(L"i");key(390,140);OK(c.output.target==0&&c.output.count==2);
  auto startDel=[&](){
    s.aim=xray(KeyPanel,1450.f/1600,240.f/700);
    for(int j=0;j<12;j++)frame();s.trigger=1;frame();
    OK(c.owner==1&&c.down==KeyPanel&&c.kb.backspace(c.pressed));
  };
  auto stopDel=[&](){s.trigger=0;frame();OK(c.down==-1&&!c.back.next&&!c.kb.deleting);};
  // Full controller routing, including the release frame. No OS input.
  int n=c.output.count;
  startDel();OK(c.output.count==n+1&&c.output.value==L"@back");
  auto due=c.back.next;OK(due>=GetTickCount64()+350);c.continueBack(due-1);OK(c.output.count==n+1);
  stopDel();OK(c.output.count==++n);
  startDel();due=c.back.next;OK(c.output.count==++n);
  c.continueBack(due);OK(c.output.count==++n&&c.kb.deleting);
  c.continueBack(due+84);OK(c.output.count==n);
  c.continueBack(due+85);OK(c.output.count==++n);
  c.continueBack(due+3000);OK(c.output.count==++n); // one event, never a burst
  stopDel();c.continueBack(due+5000);OK(c.output.count==n);
  c.kb.chinese=true;c.typeKey(L"n");c.typeKey(L"i");startDel();OK(c.kb.composition==L"n");
  c.continueBack(c.back.next);OK(c.kb.composition.empty()&&!c.back.next);
  c.continueBack(due+6000);stopDel();OK(c.output.count==n);
  c.typeKey(L"@target1");startDel();OK(c.output.count==++n&&c.output.target==1);
  c.back.next=1;frame();OK(c.output.count==++n&&c.output.repeats==1);
  int prev=c.output.stops;stopDel();OK(c.output.stops==prev+1&&c.output.count==n);
  startDel();OK(c.output.count==++n);c.phone.id=20;c.back.next=1;frame();
  OK(!c.back.next&&c.output.count==n);c.phone.id=19;stopDel();
  startDel();OK(c.output.count==++n);s.tracked=false;frame();OK(!c.back.next&&c.owner==-1);
  s.tracked=true;s.trigger=0;frame();
  startDel();OK(c.output.count==++n);s.aim=xray(KeyPanel,.45f,.40f);frame();
  OK(!c.back.next&&c.output.count==n);stopDel();
  c.typeKey(L"@target2");m.query=L"ABCD";m.fill();startDel();OK(m.query==L"ABC");c.back.next=1;frame();OK(m.query==L"AB");stopDel();OK(m.query==L"AB");
  m.query=L"1234";m.keys=true;m.fill();m.paint(pix);
  s.aim=xray(1,620.f/672,580.f/768);for(int j=0;j<12;++j)frame();s.trigger=1;frame();OK(c.back.mini&&m.query==L"123");
  c.back.next=1;frame();OK(m.query==L"12");stopDel();OK(m.query==L"12");
  m.keys=false;m.shown=false;c.selectTarget(0);
  startDel();s.trigger=0;c.cancel();OK(!c.back.next&&c.owner==-1&&!c.kb.deleting);
  key(1460,55);OK(!l.keyboardShown&&!c.kb.visible);
  app(100,93);OK(m.shown);m.paint(pix);app(531,41);OK(!m.shown);
  // Simulate a pending folder scan instead of enumerating the user's Downloads.
  m.scan=std::async(std::launch::deferred,[]{return Market::Directory{};});
  app(100,135);OK(m.shown&&m.page==Market::Files);m.paint(pix);Sleep(170);app(533,42);OK(!m.shown);
  bar(99,252);OK(c.shutter.mode==Shutter::Menu);
  paintBar(pix,-1,-1,false,false,true,true);c.shutter.top(pix,7,-1);power.paint(pix);save(pix,L"snapbar.png",2048,312);
  c.shutter.badge(pix,10);save(pix,L"timer.png",672,144);
  for(int i=0;i<3;i++){
    bar(736+288*i,89);auto& sh=c.shutter;int d=i==0?3:i==1?5:10;
    OK(sh.mode==Shutter::Countdown&&sh.countdown(GetTickCount64())==d);
    OK(sh.countdown(sh.due-1)==1&&sh.countdown(sh.due)==0&&sh.countdown(sh.due+500)==0);
    s.secondary=true;frame();s.secondary=false;frame();OK(sh.mode==Shutter::Closed);bar(99,252);
  }
  bar(1609,111);OK(c.shutter.mode==Shutter::Select);
  c.ready[3]=true;int nd=FakePlatform::down;
  click(3,.5f,.5f);OK(c.shutter.panel==3&&FakePlatform::down==nd);c.shutter.cancel();
  OK(!FakePlatform::down&&!FakePlatform::scroll);
  c.cancel();l.topology({3,0});
  OK(l.save(m.cache/L"layout.tmp")&&l.load(m.cache/L"layout.tmp"));l.keyboardShown=true;
  for(int i=0;i<3;i++){int p=i<2?2:KeyPanel;float u=i==0?.05f:i==1?.92f:.5f,v=i<2?.83f:.50f;printf("test layout %d target=%d hit=%d\n",i,p,l.pick(xray(p,u,v)).panel);}
  l.tiles[KeyPanel].c={.4f,-1.1f,-.8f};l.tiles[KeyPanel].h=.54f;
  OK(l.save(L"test-desk-layout.tmp"));l.reset();OK(l.load(L"test-desk-layout.tmp"));
  OK(std::abs(l.tiles[KeyPanel].c.x-.4f)<.001&&std::abs(l.tiles[KeyPanel].h-.54f)<.001);
  printf("passed %d integrated checks without actual input or screen capture\n",checks);
}
int main(){
  ULONG_PTR gd{};Gdiplus::GdiplusStartupInput in;
  if(Gdiplus::GdiplusStartup(&gd,&in,nullptr)!=Gdiplus::Ok)return 3;
  test();Gdiplus::GdiplusShutdown(gd);return 0;
}
