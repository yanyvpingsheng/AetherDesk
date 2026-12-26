#pragma once
#include "Session.h"
#include "Apps.h"
#include "PcPointer.h"
#include "Bar.h"
#include "Keyboard.h"
#include "Shutter.h"
#include "KeyOutput.h"
#include "Pinyin.h"
#include "scene/Menu.h"
#include "mods/Menu.h"
#include "UpdatePanel.h"
struct Control {
  Apps phone;
  Shutter shutter;
  PcPointer pc;
  Layout layout;
  fs::path file;
  RECT monitor[MaxPanels]{};
  int sw[PanelSlots]{},sh[PanelSlots]{};
  bool ready[PanelSlots]{};
  enum class MobileAction {Down,Move,Up,Cancel,Scroll};
  struct MobileTouch {
    void* context=nullptr;
    bool (*event)(void*,MobileAction,float,float,int)=nullptr;
    bool send(MobileAction a,float u=0,float v=0,int delta=0){
      return event&&event(context,a,std::clamp(u,0.f,.999999f),std::clamp(v,0.f,.999999f),delta);
    }
  } mobile;
  ULONGLONG pcWarn=0,pressAt=0,nextAim=0;
  bool checked=false,powerDetails=false,barDirty=false;
  int preferred=1,aimPanel=-1;
  float prevU=-1,prevV=-1;
  float peak=0;
  void verifyPc(const char* phase){
#ifndef MOCK_PC
    if(!isPc(down))return;
    auto result=pc.context(monitor[down],udown,vdown);
    TRACE(phase<<" panel="<<down<<" drag="<<drag<<" peak="<<int(peak)
          <<" hold="<<(GetTickCount64()-pressAt)<<" right="<<right<<result);
    if(!drag&&result.find("cursor-match=0")!=std::string::npos){
      warning=L"鼠标未到达目标，请检查前台窗口权限";pcWarn=GetTickCount64()+2600;
    }
#endif
  }
  void follow(ULONGLONG now){
    if(shutter.mode!=Shutter::Closed||shutter.panel>=0||owner>=0||layout.grip[0].id>=0||layout.grip[1].id>=0)return;
    int k=finger[preferred].hit.valid()?preferred:1-preferred;
    const auto& f=finger[k];auto h=f.hit;
    if(!f.tracked||f.trigger||f.primary||f.grip||!h.valid()||!isPc(h.panel)||!ready[h.panel]){
      aimPanel=-1;return;
    }
    if(now<nextAim)return;
    float dx=(h.u-prevU)*sw[h.panel],dy=(h.v-prevV)*sh[h.panel];
    if(aimPanel==h.panel&&dx*dx+dy*dy<2.5f)return;
    aimPanel=h.panel;prevU=h.u;prevV=h.v;nextAim=now+13;
    if(!pc.move(monitor[h.panel],h.u,h.v)&&pcWarn<=now)rejected(h.panel,pc.error());
  }
  std::wstring warning;
  struct Finger {
    Hit hit;
    bool tracked=false,trigger=false,grip=false,secondary=false,primary=false,didReset=false;
    unsigned long long heldAt=0,scrolled=0;
    Pose pose{};
  } finger[2];
  int owner=-1,down=-1,pressed=-1,hover=-1;
  bool right=false,drag=false,quit=false,changed=false;
  float udown=0,vdown=0;
  ULONGLONG exitAt=0;
  Pose head{IQ,{}};
  // Session-owned, versioned values for new tools, without growing the shared ABI.
  std::map<std::string,std::wstring> featureState;
#include "TextEntry.inl"
  qscene::Options scene{};
  bool sceneMenu=false,sceneDirty=false;
  std::vector<std::wstring> scenePacks;
  deskmods::Panel mods;
  ~Control(){cancel();persist();}
  void persist(){
    if(!changed||file.empty())return;
    auto temp=file;temp+=L".tmp";
    if(layout.save(temp)&&MoveFileExW(temp.c_str(),file.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)){
      TRACE("layout saved");changed=false;
    }
  }
  int toolbarHit(float u,float v)const{
    if(shutter.mode!=Shutter::Closed)return shutter.hit(u,v);
    if(updateui::open(featureState))return updateui::hit(featureState,u,v);
    if(sceneMenu&&v*312<deskbar::height){
      int id=qscene::menu::hit(u,v,qscene::menu::group(featureState,scene));
      return id>=qscene::menu::Classic&&pcWarn>GetTickCount64()?-1:id;
    }
    if(mods.open&&v*312<deskbar::height)return deskmods::menu::hit(mods,u,v);
    int i=barHit(u,v);
    if(i==deskbar::updatesButton&&(powerDetails||pcWarn>GetTickCount64()))return -1;
    if((i==deskbar::sceneButton||i==deskbar::modsButton)&&powerDetails&&pcWarn<=GetTickCount64())return -1;
    return i;
  }
  void action(int i){
    if(i>=updateui::Open&&i<=updateui::Close){
      exitAt=0;powerDetails=sceneMenu=mods.open=false;
      updateui::apply(featureState,i,GetTickCount64());barDirty=true;return;
    }
    if(i>=deskmods::menu::Open&&i<=deskmods::menu::Last){
      exitAt=0;
      if(i==deskmods::menu::Open){powerDetails=false;sceneMenu=false;}
      deskmods::menu::apply(mods,i);barDirty=true;return;
    }
    if((i>=deskbar::sceneButton&&i<=qscene::menu::Pack)||(i>=qscene::menu::Woods&&i<=qscene::menu::Anime)){
      exitAt=0;
      if(i==deskbar::sceneButton){powerDetails=false;mods.open=false;sceneMenu=true;featureState.erase("scene.tab");}
      else if(i==qscene::menu::Close)sceneMenu=false;
      else if(sceneMenu&&i>=qscene::menu::Classic)featureState["scene.tab"]=std::to_wstring(i-qscene::menu::Classic);
      else if(sceneMenu&&qscene::menu::apply(scene,i,scenePacks))sceneDirty=true;
      else if(sceneMenu&&i==qscene::menu::Pack&&scenePacks.empty())notice(L"尚未发现光影包");
      barDirty=true;return;
    }
    if(i==11){exitAt=0;sceneMenu=mods.open=false;powerDetails=!powerDetails;barDirty=true;return;}
    if(i==5&&!shutter.busy&&(sceneMenu||mods.open)){sceneMenu=mods.open=false;barDirty=true;}
    if(i>=5){exitAt=0;if(shutter.busy){notice(L"正在保存上一张截图");return;}shutter.action(i,GetTickCount64());return;}
    if(i==4){exitAt=0;toggleKeys();return;}
    if(i==3){
      if(GetTickCount64()<exitAt)quit=true;
      else exitAt=GetTickCount64()+4000;
      return;
    }
    if(i<0)return;
    exitAt=0;
    if(i==1||i==2){layout.reset(i==1&&!layout.swapped);changed=true;persist();}
    layout.center(head);
    TRACE("layout command "<<i);
  }
  void rejected(int i,const std::string& why){
    TRACE("pc input panel="<<i<<" rejected "<<why);
    pcWarn=GetTickCount64()+3500;
    warning=why.find("blocked")!=std::string::npos?L"Windows 未接受点击，请检查窗口权限":L"屏幕暂不可操作，请检查显示器";
  }
  POINT local(Hit h) const {
    return {std::clamp(int(h.u*phone.total()),0,phone.total()-1),std::clamp(int(h.v*768),0,767)};
  }
  void release(bool abort){
    if(back.next)endBack();
    if(isPc(down)){verifyPc("before up");pc.up();nextAim=GetTickCount64()+90;if(!pc.error().empty())rejected(down,pc.error());}
    else if(down==1)phone.up(abort||(phone.market.shown&&phone.market.held==60));
    else if(down==MobilePanel)mobile.send(abort?MobileAction::Cancel:MobileAction::Up);
    else if(down==KeyPanel&&!abort&&pressed>=0&&!kb.backspace(pressed)&&pressed==keyHover)typeKey(kb.key(pressed));
    else if(down==2&&!abort&&pressed>=0&&pressed==hover){
      if(pressed<deskmods::menu::Toggle||pressed>deskmods::menu::Last||
         featureState["mods.held"]==deskmods::menu::target(mods,pressed))action(pressed);
    }
    if(down!=-1)TRACE("release target="<<down<<" cancelled="<<abort);
    down=owner=pressed=-1;right=drag=false;
  }
  void cancel(){
    shutter.cancel();release(true);forget();output.clear();
    if(layout.grip[0].id!=-1||layout.grip[1].id!=-1){layout.cancel();persist();}
    for(auto& f:finger)f={};hover=-1;aimPanel=-1;
  }
  void press(int k,Hit h,bool secondary){
    if(!h.valid()||down!=-1||layout.mask(h.panel))return;
    preferred=k;
    if(shutter.mode!=Shutter::Closed&&h.panel!=2){
      if(shutter.mode==Shutter::Select&&!secondary&&(isPc(h.panel)||h.panel==1||h.panel==MobilePanel)){
        shutter.panel=h.panel;shutter.mode=Shutter::Closed;
      }
      return;
    }
    if(shutter.panel>=0)return;
    if(isPc(h.panel)){
      if(!ready[h.panel]){rejected(h.panel,"capture not ready");return;}
      if(!pc.down(monitor[h.panel],h.u,h.v,secondary)){
        rejected(h.panel,pc.error());return;
      }
      selectTarget(0);pcWarn=0;pressAt=GetTickCount64();checked=false;peak=0;
    }else if(secondary)return;
    else if(h.panel==1){
      POINT p=local(h);if(!phone.down(p.x,p.y))return;
      if(phone.inImage)selectTarget(1);
      else if(phone.market.shown&&phone.market.page==Market::Catalog&&kb.visible)selectTarget(2);
    }else if(h.panel==MobilePanel){
      if(!ready[MobilePanel]||!mobile.send(MobileAction::Down,h.u,h.v))return;
    }else if(h.panel==KeyPanel){
      pressed=kb.hit(h.u,h.v);if(pressed<0)return;
    }else{
      pressed=toolbarHit(h.u,h.v);if(pressed<0)return;
      if(pressed>=deskmods::menu::Toggle&&pressed<=deskmods::menu::Last)
        featureState["mods.held"]=deskmods::menu::target(mods,pressed);
    }
    if(h.panel!=2)exitAt=0;
    owner=k;down=h.panel;right=secondary;drag=false;udown=h.u;vdown=h.v;
    if(down==KeyPanel&&kb.backspace(pressed)){
      keyHover=pressed;beginBack(false,GetTickCount64());
    }else if(down==1&&phone.market.shown&&phone.market.held==60){
      auto pt=local(h);phone.market.point(pt.x,pt.y);beginBack(true,GetTickCount64());
    }
    TRACE("press target="<<down<<" by hand="<<k);
  }
  void advance(Pose headNow,Hands& hands,float dt){
    head=headNow;ULONGLONG now=GetTickCount64();hover=-1;keyHover=-1;int appX=-1,appY=-1;
    if(updateui::open(featureState)&&updateui::refresh(featureState,now))barDirty=true;
    for(int k=0;k<2;k++){
      auto& s=k==0?hands.left:hands.right;auto& f=finger[k];
      if(!s.tracked){
        if(owner==k)release(true);if(layout.grip[k].id!=-1){layout.release(k);persist();}f={};continue;
      }
      if(!f.tracked){
        f.tracked=true;f.trigger=s.trigger>.1f;f.grip=s.grip>.1f;
        f.primary=s.primary;f.secondary=s.secondary;f.pose=s.aim;
        f.didReset=s.secondary;
      }
      auto& ray=f.pose;
      float a=1-expf(-55*dt);
      ray.position=ray.position+(s.aim.position-ray.position)*a;
      auto q=s.aim.orientation;auto& p=ray.orientation;
      float b=p.x*q.x+p.y*q.y+p.z*q.z+p.w*q.w<0?-a:a;
      p={p.x*(1-a)+q.x*b,p.y*(1-a)+q.y*b,p.z*(1-a)+q.z*b,p.w*(1-a)+q.w*b};
      float il=1.f/std::sqrt(p.x*p.x+p.y*p.y+p.z*p.z+p.w*p.w);p={p.x*il,p.y*il,p.z*il,p.w*il};
      bool tr=s.trigger>(f.trigger?.24f:.59f),gr=s.grip>(f.grip?.26f:.60f);
      if(s.secondary&&!f.secondary){f.heldAt=now;f.didReset=false;release(true);
        if(shutter.mode!=Shutter::Closed){shutter.cancel();f.didReset=true;notice(L"已取消截图");}
        else if(updateui::open(featureState)){action(updateui::Close);f.didReset=true;}
        else if(sceneMenu){action(qscene::menu::Close);f.didReset=true;}
        else if(mods.open){action(deskmods::menu::Close);f.didReset=true;}
        else action(0);}
      if(s.secondary&&!f.didReset&&now-f.heldAt>=1550){release(true);action(2);f.didReset=true;}
      Hit h=layout.pick(ray);
      if(gr&&!f.grip&&owner<0&&!s.secondary&&layout.grab(k,ray,h))TRACE("grip panel="<<h.panel<<" hand="<<k);
      if(layout.grip[k].id!=-1){
        if(!gr){layout.release(k);persist();}
        else{
          int i=layout.grip[k].id;layout.move(k,ray,s.stickX,s.stickY,dt);
          h=layout.board(i).pick(ray,i);changed=true;
        }
      }
      if(owner==k&&down>=0){
        h=layout.board(down).pick(ray,down);
        if(h.panel>=0&&down!=2&&down!=KeyPanel&&!(down==1&&phone.market.shown)){
          h.u=std::clamp(h.u,0.f,.99999f);h.v=std::clamp(h.v,0.f,.99999f);
        }
      }
      f.hit=h.valid()?h:Hit{};
      if(f.hit.panel==1&&(owner<0||owner==k)){auto pt=local(f.hit);appX=pt.x;appY=pt.y;}
      if(f.hit.panel==KeyPanel&&(owner<0||owner==k))keyHover=kb.hit(h.u,h.v);
      if(owner==k&&down==1&&phone.market.shown)phone.market.point(appX,appY);
      if(f.hit.panel==2&&(owner<0||owner==k))hover=toolbarHit(h.u,h.v);
      if(owner==k){
        if(!(right?s.primary:tr))release(false);
        else if(back.next){
          if(gr)endBack();else continueBack(now);
        }
        else if(h.valid()&&down!=2&&down!=KeyPanel){
          float du=(h.u-udown)*sw[down],dv=(h.v-vdown)*sh[down];
          float dist=std::sqrt(du*du+dv*dv);
          if(isPc(down)){
            peak=std::max(peak,dist);
            if(!checked&&now-pressAt>=32){verifyPc("after down");checked=true;}
            if(dist>48.f||(dist>19.f&&now-pressAt>=165))drag=true;
          }else if(dist>7.f)drag=true;
          if(drag){
            if(isPc(down)){if(!pc.move(monitor[down],h.u,h.v)){auto why=pc.error();int was=down;release(true);rejected(was,why);}}
            else if(down==MobilePanel)mobile.send(MobileAction::Move,h.u,h.v);
            else {auto pt=local(h);phone.move(pt.x,pt.y);}
          }
        }
      }else if(owner<0&&!gr&&!s.secondary&&h.valid()&&!layout.mask(h.panel)){
        if(tr&&!f.trigger)press(k,h,false);
        else if(s.primary&&!f.primary)press(k,h,true);
        else if(shutter.mode==Shutter::Closed&&!tr&&!s.primary&&std::abs(s.stickY)>.44f&&now-f.scrolled>(h.panel==1||h.panel==2?310:90)){
          int d=s.stickY>0?120:-120;f.scrolled=now;
          if(h.panel==2&&updateui::open(featureState))action(d>0?updateui::Previous:updateui::Next);
          if(isPc(h.panel)&&ready[h.panel]&&!pc.scroll(monitor[h.panel],h.u,h.v,d))rejected(h.panel,pc.error());
          if(h.panel==1){auto pt=local(h);phone.scroll(pt.x,pt.y,d);}
          if(h.panel==MobilePanel&&ready[MobilePanel])mobile.send(MobileAction::Scroll,h.u,h.v,d);
        }
      }
      f.trigger=tr;f.grip=gr;f.secondary=s.secondary;f.primary=s.primary;
    }
    if(kb.visible)kb.pointer(keyHover);
    phone.pointer(appX,appY);follow(now);
  }
};
