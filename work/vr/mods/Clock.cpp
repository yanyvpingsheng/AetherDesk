#include "ModApi.h"
#include <new>
#include <cwchar>
namespace {
using namespace deskmod;
bool create(ID3D11Device*,void** p) noexcept{*p=new(std::nothrow) bool(false);return *p!=nullptr;}
void destroy(void* p) noexcept{delete static_cast<bool*>(p);}
bool tick(void* p,const Frame* frame,Output* out)noexcept{
    auto& date=*static_cast<bool*>(p);
    if(frame->clicked)date=!date;
    SYSTEMTIME t;GetLocalTime(&t);
    if(date)swprintf_s(out->status,L"%u 月 %u 日",t.wMonth,t.wDay);
    else swprintf_s(out->status,L"%02u:%02u:%02u",t.wHour,t.wMinute,t.wSecond);
    wcscpy_s(out->button,date?L"时间":L"日期");
    return true;
}
const Api api{"clock",create,destroy,tick,nullptr};
}
DESK_MOD(api)
