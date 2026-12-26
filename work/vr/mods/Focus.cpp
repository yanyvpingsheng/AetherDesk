#include "ModApi.h"
#include <new>
#include <cwchar>
namespace{
using namespace deskmod;
struct Timer{uint64_t until=0,left=1500000;};
bool create(ID3D11Device*,void** p) noexcept{*p=new(std::nothrow) Timer;return *p!=nullptr;}
void destroy(void* p) noexcept{delete static_cast<Timer*>(p);}
bool tick(void* p,const Frame* f,Output* out)noexcept{
    auto& t=*static_cast<Timer*>(p);
    if(t.until){
        if(t.until>f->nowMs)t.left=t.until-f->nowMs;
        else{
            t.until=0;t.left=0;
            wcscpy_s(out->message,L"专注计时结束，休息一下吧");
        }
    }
    if(f->clicked){
        if(t.until)t.until=0;
        else{if(!t.left)t.left=1500000;t.until=f->nowMs+t.left;}
    }
    unsigned s=unsigned((t.left+999)/1000);
    swprintf_s(out->status,L"专注 %02u:%02u",s/60,s%60);
    wcscpy_s(out->button,t.until?L"暂停":!t.left||t.left==1500000?L"开始":L"继续");
    return true;
}
const Api api{"focus",create,destroy,tick,nullptr};
}
DESK_MOD(api)
