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
#include "Input.h"
#undef PcPointer
std::ofstream events;
int main(){
    Control ctl;Hands hands;
    ctl.monitor[3]={-2560,0,0,1440};ctl.monitor[0]={0,0,2560,1440};
    ctl.ready[0]=ctl.ready[3]=true;ctl.layout.topology({3,0});
    int checks=0;
    for(int i:{0,3})for(int k:{0,1})for(float u:{.03f,.44f,.98f})for(float v:{.045f,.51f,.982f}){
        hands.clear();ctl.cancel();
        auto& s=k?hands.right:hands.left;auto b=ctl.layout.board(i);
        s.tracked=true;s.aim={facing(b.pose.position+rot(b.pose.orientation,{b.w*(u-.5f),b.h*(.5f-v),0})),{}};
        auto frame=[&](){ctl.advance({IQ,{}},hands,1.f/120);};frame();
        if(ctl.finger[k].hit.panel!=i)return 1;
        auto n=FakePlatform::down;
        s.trigger=.8f;frame();frame();if(FakePlatform::down!=n+1||ctl.owner!=k||ctl.down!=i)return 2;
        auto pt=FakePlatform::dest;
        if(std::abs(pt.x-(ctl.monitor[i].left+int(u*2560)))>1||std::abs(pt.y-int(v*1440))>1)return 3;
        s.trigger=0;frame();if(FakePlatform::up!=n+1)return 4;
        s.primary=true;frame();s.primary=false;frame();if(FakePlatform::up!=n+2)return 5;
        s.stickY=1;frame();++checks;if(FakePlatform::scroll!=checks)return 6;
    }
    puts("36 end-to-end simulated left/right hand rays through click, right click, scroll on both monitors passed; no desktop events");
}
