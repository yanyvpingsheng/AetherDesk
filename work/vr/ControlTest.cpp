#include "Session.h"
#include "PcPointer.h"
struct OfflinePC {
  bool move(RECT,float,float){return true;}
  bool down(RECT,float,float,bool){return false;}
  bool scroll(RECT,float,float,int){return false;}
  void up(){}
  std::string error(){return "";}
};
#define PcPointer OfflinePC
#define MOCK_PC
#include "Input.h"
std::ofstream events;
static int count=0;
void must(bool v){if(!v){printf("failed at %d\n",count);exit(1);}count++;}
int main(){
 Control c;Hands h;auto& s=h.right;Pose head{IQ,{}};
 auto frame=[&](){c.advance(head,h,1.f/90);};
 s.tracked=true;
 c.layout.topology({3,0});
 for(int i:{0,1,2,3}){
  c.cancel();
  auto before=c.layout.tiles[i];
  s.aim={facing(before.c),{}};
  s.stickX=s.stickY=s.grip=0;frame();must(c.finger[1].hit.panel==i);
  s.grip=.8f;frame();must(c.layout.mask(i)==2);
  s.stickY=.9f;
  for(int j=0;j<26;j++)frame();
  must(len(c.layout.tiles[i].c)>len(before.c)+.20f);
  s.stickY=0;s.stickX=1;
  for(int j=0;j<25;j++)frame();
  must(c.layout.tiles[i].h>1.15f*before.h);
  s.stickX=-1;
  for(int j=0;j<36;j++)frame();
  must(c.layout.tiles[i].h<before.h);
  s.grip=0;frame();must(c.layout.mask(i)==0);
  s.secondary=true;frame();c.finger[1].heldAt=GetTickCount64()-1600;
  frame();s.secondary=false;frame();
  must(len(c.layout.tiles[i].c-before.c)<.00001f);
 }
 c.cancel();
 h.left.tracked=true;
 h.left.aim={facing(c.layout.tiles[0].c),{}};
 s.aim={facing(c.layout.tiles[1].c),{}};
 frame();h.left.grip=s.grip=1;frame();
 must(c.layout.mask(0)==1&&c.layout.mask(1)==2);
 h.left.tracked=false;frame();must(c.layout.mask(0)==0&&c.layout.mask(1)==2);
 c.cancel();must(c.layout.mask(1)==0);
 printf("%d controller integration checks for panels, toolbar, scaling, distance, reset and tracking loss passed\n",count);
}
