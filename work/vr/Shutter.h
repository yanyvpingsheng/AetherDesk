#pragma once
#include "Bar.h"
struct Shutter {
  enum { Closed, Menu, Select, Countdown };
  int mode=Closed,panel=-1;
  ULONGLONG due=0;
  bool busy=false;
  void cancel(){mode=Closed;due=0;panel=-1;}
  int hit(float u,float v)const{
    if(mode==Closed)return barHit(u,v);
    int x=int(u*2048),y=int(v*312);
    if(x>=14&&x<187&&y>=218&&y<300)return 10;
    if(y>=30&&y<178&&x>=598&&x<2038){
      int i=(x-598)/288;
      if((x-598)%288<272)return i+6;
    }
    return -1;
  }
  void action(int n,ULONGLONG now){
    if(n==5){if(!busy)mode=Menu;return;}
    if(mode==Closed)return;
    if(n==10){cancel();return;}
    if(n==9){mode=Select;due=0;return;}
    if(n>=6&&n<=8){mode=Countdown;due=now+(n==6?3000:n==7?5000:10000);}
  }
  int countdown(ULONGLONG now)const{
    return mode==Countdown&&due>now?int((due-now+999)/1000):0;
  }
  void top(std::vector<unsigned char>& buf,int hover,int press)const{
    using namespace Gdiplus;using namespace deskbar;
    Bitmap bitmap(2048,208,8192,PixelFormat32bppARGB,buf.data());
    Graphics g(&bitmap);prepare(g);g.Clear(color(0x0c192b));
    const wchar_t* title=mode==Select?L"点一下要截的屏幕":mode==Countdown?L"调整视角，等待截图":L"选择截图方式";
    text(g,title,295,71,46,ice,true,540);
    text(g,mode==Menu?L"视野倒计时  ·  或单独截屏":L"B / Y   取消截图",295,141,32,muted,false,540);
    const wchar_t* names[]={L"视野 3 秒",L"视野 5 秒",L"视野 10 秒",L"选一块屏",L"取消"};
    for(int j=0;j<5;++j){
      int x=598+288*j;bool on=hover==j+6||press==j+6||(j==3&&mode==Select);
      rect(g,float(x),30,272,148,25,on?0x1c5259:0x1a2a40,on?mint:0x314965,on?4:2);
      text(g,names[j],x+136,103,38,j==4?0xffb09e:on?mint:ice,true,246);
    }
  }
  static void badge(std::vector<unsigned char>& buf,int n){
    using namespace Gdiplus;using namespace deskbar;
    buf.resize(672*144*4);Bitmap bmp(672,144,672*4,PixelFormat32bppARGB,buf.data());
    Graphics g(&bmp);prepare(g);g.Clear(color(0x0c192b));
    rect(g,12,12,172,120,20,0x134841,0x235b52);
    if(n<0){
      text(g,n==-1?L"已保存":L"失败",98,71,40,n==-1?mint:0xffb09e,true,151);
      text(g,n==-1?L"截图已保存":L"截图保存失败",415,46,42,ice,true,446);
      text(g,n==-1?L"电脑  ·  截图文件夹":L"请查看工具栏提示",415,102,32,muted,false,446);
      return;
    }
    text(g,std::to_wstring(n).c_str(),98,71,83,mint,true,151);
    text(g,L"即将截取 VR 视野",415,46,42,ice,true,446);
    text(g,L"B / Y  取消",415,102,34,muted,false,446);
  }
};
