#include "Layout.h"
#include <cstdio>
int n=0;
void valid(bool b,int row){++n;if(!b) {printf("FAILED check %d line %d\n",n,row);exit(1);}}
#define ok(x) valid((x),__LINE__)
int main(){
  Layout desk;
  for(int sign=0;sign<2;sign++){
    desk.reset(sign);
    for(int spin=-4;spin<=4;spin++){
      desk.center({yaw(spin*.75f),{.1f,1.68f,-.10f}});
      for(int i=0;i<3;i++){
        auto b=desk.board(i);auto c=b.pose.position;
        Pose ray{facing(c-desk.anchor.position),desk.anchor.position};
        auto hit=desk.pick(ray);ok(hit.panel==i&&fabs(hit.u-.5f)<.0001f&&fabs(hit.v-.5f)<.0001f);
        for(float u:{.005f,.35f,.97f})for(float v:{.02f,.6f,.95f}){
          auto p=c+rot(b.pose.orientation,{(u-.5f)*b.w,(.5f-v)*b.h,0});
          auto h=b.pick({facing(p-ray.position),ray.position},i);
          ok(h.valid()&&std::abs(h.u-u)+std::abs(h.v-v)<.0001f);
          auto nearest=desk.pick({facing(p-ray.position),ray.position});if(nearest.panel!=i)printf("swap %d spin %d panel %d u=%f v=%f got=%d near=%f expected=%f\n",sign,spin,i,u,v,nearest.panel,nearest.t,h.t); ok(nearest.panel==i);
        }
      }
    }
  }
  desk.reset();desk.center({IQ,{0,0,0}});
  Pose ray{facing(desk.tiles[1].c),{0,0,0}};
  auto original=desk.tiles[0];ok(desk.grab(1,ray,desk.pick(ray)));
  ok(!desk.grab(0,ray,desk.pick(ray)));
  auto before=desk.tiles[1];ray.orientation=mul(yaw(.33f),pitch(.2f));
  for(int i=0;i<75;i++)desk.move(1,ray,0,1,1.f/90);
  ok(len(desk.tiles[1].c)>len(before.c)+.89f);ok(desk.board(1).pick(ray,1).valid());ok(desk.pick(ray).panel==0);
  for(int i=0;i<75;i++)desk.move(1,ray,1,0,1.f/90);
  ok(desk.tiles[1].h>before.h*1.4f);ok(len(desk.tiles[0].c-original.c)<.0001f);
  desk.release(1);ok(desk.mask(1)==0);
  auto f=fs::path("test-layout.txt");ok(desk.save(f));Layout b;ok(b.load(f));ok(len(b.tiles[1].c-desk.tiles[1].c)<1e-5f);
  std::ofstream(f)<<"QDesk2 0 1 2 1";ok(!b.load(f));
  fs::path live=fs::path(L"../../outputs/Link工具/VR/layout.txt");
  if(fs::exists(live)){
    Layout check;ok(check.load(live));Layout restored;
    ok(check.save("test-saved-layout.tmp"));ok(restored.load("test-saved-layout.tmp"));
    ok(restored.order==check.order);
    for(int i=0;i<3;i++){
      auto saved=restored.board(i);auto original=check.board(i);
      ok(len(saved.pose.position-original.pose.position)<.00001f);
      ok(std::abs(saved.w-original.w)<.00001f&&std::abs(saved.h-original.h)<.00001f);
      auto center=saved.pick({facing(saved.pose.position),{}},i);
      ok(center.panel==i&&fabs(center.u-.5f)<.0001f&&fabs(center.v-.5f)<.0001f);
    }
    puts("Live layout read-only check: restored all three poses and hit points");
  }
  desk.topology({3,0});
  desk.center({IQ,{}});
  for(int flip=0;flip<2;flip++){
    desk.reset(flip);
    for(int i=0;i<4;++i){
      auto x=desk.board(i);
      for(float u:{.005f,.5f,.995f})for(float v:{.005f,.5f,.995f}){
        auto rel=x.pose.position+rot(x.pose.orientation,{(u-.5f)*x.w,(.5f-v)*x.h,0});
        auto target=desk.pick({facing(rel),{}});
        ok(target.panel==i&&fabs(target.u-u)<.0001f&&fabs(target.v-v)<.0001f);
      }
    }
    ok(desk.save(f));Layout copy;copy.topology({3,0});ok(copy.load(f));
    ok(copy.count==4&&copy.order==desk.order&&copy.swapped==desk.swapped);
    Layout single;ok(!single.load(f));
  }
  fs::path multisave=fs::path(L"../../outputs/Link工具/VR/layout-2.txt");
  if(fs::exists(multisave)){
    Layout l;l.topology({3,0});ok(l.load(multisave));
    ok(l.count==4);ok(l.save("multireload.tmp"));
    Layout m;m.topology({3,0});ok(m.load("multireload.tmp"));ok(l.order==m.order);
    for(int i=0;i<4;i++){
      auto p=m.board(i),q=l.board(i);
      ok(len(p.pose.position-q.pose.position)<.00001f);
      ok(std::abs(p.w-q.w)<.00001f&&std::abs(p.h-q.h)<.00001f);
      auto center=p.pick({facing(p.pose.position),{}},i);
      ok(center.panel==i&&fabs(center.u-.5f)<.0001f&&fabs(center.v-.5f)<.0001f);
    }
    puts("Live four-panel layout restored via round trip; no live edits");
  }
  {
    Layout deep;deep.tiles[0]={{0,0,-1.25f},1};deep.tiles[1]={{0,0,-2.5f},1.8f};
    Pose p{IQ,{}};
    for(int i=0;i<6;i++){
      std::next_permutation(deep.order.begin(),deep.order.end());
      ok(deep.pick(p).panel==0);
      auto saved=deep.order;ok(deep.grab(1,p,deep.board(1).pick(p,1)));ok(deep.order==saved);
      ok(deep.pick(p).panel==0);deep.release(1);
    }
    deep.tiles[1].c={0,0,-.78f};ok(deep.pick(p).panel==1);
    deep.tiles[0].c={-.34f,0,-1.45f};deep.tiles[1].c={.34f,0,-1.45f};
    deep.tiles[0].orientation=facing(deep.tiles[0].c);deep.tiles[1].orientation=facing(deep.tiles[1].c);
    deep.tiles[1].h=2.0f;
    ok(deep.pick({yaw(.12f),{}}).panel==0);ok(deep.pick({yaw(-.12f),{}}).panel==1);
    puts("Depth picks independent of layout order and grab state, crossing planes passed");
  }
  printf("%d geometry, hand, drag, size, depth and persistence checks passed\n",n);
}
