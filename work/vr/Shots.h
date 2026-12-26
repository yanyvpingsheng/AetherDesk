#pragma once
#include "Feeds.h"
#include "Snap.h"
struct Shots {
  Snap writer;
  int digit=0,confirm=0;
  ULONGLONG until=0;
  bool view=false;
  void save(Feeds& f,ID3D11View* src,const std::wstring& name,int crop=0){
    auto& c=f.input;
    if(src){
      ComPtr<ID3D11Resource> res;src->GetResource(&res);
      ComPtr<ID3D11Texture2D> texture;
      if(res&&SUCCEEDED(res.As(&texture))&&writer.request(f.xr.ctx.Get(),texture.Get(),f.root/L"截图",name,crop)){
        c.shutter.busy=true;return;
      }
    }
    c.notice(L"截图失败，画面暂不可用");
  }
  void update(Feeds& f,bool focused){
    auto& c=f.input;auto& s=c.shutter;
    view=false;
    auto result=writer.poll(f.xr.ctx.Get());
    if(!result.empty()){
      until=GetTickCount64()+1600;confirm=result.find(L"截图失败")==0?-2:-1;
      if(result.find(L"截图失败")==0)c.notice(result);
      else c.notice(L"已保存到「截图」   "+result);
    }
    s.busy=writer.busy();
    if(!focused){s.cancel();digit=0;return;}
    if(s.panel>=0){
      int p=s.panel;s.cancel();
      if(p==1&&c.phone.market.shown)save(f,f.tex[1],L"应用商店");
      else if(p==1&&c.ready[1])save(f,f.tex[1],L"安卓应用",c.phone.width());
      else if(p==MobilePanel&&c.ready[p])save(f,f.tex[p],L"手机");
      else if(isPc(p)&&c.ready[p])save(f,f.tex[p],p==0?L"主屏":L"副屏"+std::to_wstring(p-2));
      else c.notice(L"请等画面连接后再截图");
    }
    auto n=s.countdown(GetTickCount64());
    if(s.mode==Shutter::Countdown&&n==0){view=true;s.cancel();c.pcWarn=0;}
    if(!view&&GetTickCount64()<until&&s.mode==Shutter::Closed)n=confirm;
    if(digit!=n){
      digit=n;
      if(n!=0){std::vector<unsigned char> buf;f.ui.panel(c,deskhot::Task::Badge,buf,n);f.upload(5,buf,672,144);}
    }
  }
  void drawBadge(Feeds& f,Spatial& renderer,Pose head){
    if(!digit)return;
    Board board{{head.orientation,head.position+rot(head.orientation,{0,.268f,-.95f})},.426f,.0913f};
    renderer.draw(f.still[5].Get(),board,672,144,-1,-1,-1,-1,0,0);
  }
};
