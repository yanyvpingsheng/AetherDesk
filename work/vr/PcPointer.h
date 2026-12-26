#pragma once
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <type_traits>
#pragma comment(lib,"advapi32.lib")

// Only called on the active OpenXR frame thread, with desktop-panel UVs.
// No hooks, pointer warping outside intentional desktop events, or retries.
namespace quest_pc {
struct Desktop {
    LONG x, y, width, height;
};

inline bool project(Desktop virtualScreen, RECT monitor, float u, float v,
                    POINT& physical, POINT& absolute) {
    if (!std::isfinite(u) || !std::isfinite(v) || u < 0 || u > 1 || v < 0 || v > 1)
        return false;
    using I = std::int64_t;
    const auto& d = virtualScreen;
    if (d.width <= 0 || d.height <= 0 || d.width > 65536 || d.height > 65536 ||
        monitor.left < d.x || monitor.top < d.y ||
        monitor.right > I(d.x) + d.width || monitor.bottom > I(d.y) + d.height ||
        monitor.right <= monitor.left || monitor.bottom <= monitor.top) return false;
    const auto pixel = [](LONG first, LONG last, float unit) {
        return first + (std::min)(last-first-1L, LONG(double(unit)*(last-first)));
    };
    physical = {pixel(monitor.left, monitor.right, u), pixel(monitor.top, monitor.bottom, v)};
    // The Windows desktop origin can be negative. Pick the center of the
    // destination pixel's 16-bit interval to avoid crossing monitor seams.
    const auto encode = [](LONG pixelIndex, LONG origin, LONG size) {
        return LONG(((I(pixelIndex) - origin)*2 + 1) * 32768 / size);
    };
    absolute = {encode(physical.x,d.x,d.width),encode(physical.y,d.y,d.height)};
    return true;
}

struct Win32 {
    // Diagnostics are limited to elevation flags. Do not collect process names,
    // window text, screen contents, or controller coordinates.
    static const char* elevated(HANDLE process) {
        HANDLE token{};
        if(!process || !OpenProcessToken(process,TOKEN_QUERY,&token))return "?";
        TOKEN_ELEVATION info{};
        DWORD bytes{};
        const BOOL ok=GetTokenInformation(token,TokenElevation,&info,sizeof(info),&bytes);
        CloseHandle(token);
        return !ok?"?":(info.TokenIsElevated?"1":"0");
    }
    static const char* elevatedWindow(HWND window) {
        DWORD pid{};
        if(!window || !GetWindowThreadProcessId(window,&pid))return "?";
        HANDLE h=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);
        if(!h)return "?";
        const char* state=elevated(h);
        CloseHandle(h);
        return state;
    }
    static std::string context(POINT pixel) {
        POINT pos{};
        const bool cursor=GetCursorPos(&pos)!=FALSE;
        return std::string(" elevated(self/foreground/target)=")+elevated(GetCurrentProcess())+
            "/"+elevatedWindow(GetForegroundWindow())+"/"+elevatedWindow(WindowFromPoint(pixel))+
            " cursor-match="+(cursor?(pos.x==pixel.x&&pos.y==pixel.y?"1":"0"):"?");
    }
    static Desktop desktop() {
        return {GetSystemMetrics(SM_XVIRTUALSCREEN),GetSystemMetrics(SM_YVIRTUALSCREEN),
                GetSystemMetrics(SM_CXVIRTUALSCREEN),GetSystemMetrics(SM_CYVIRTUALSCREEN)};
    }
    static bool matches(RECT expected, POINT target) {
        HMONITOR screen=MonitorFromPoint(target,MONITOR_DEFAULTTONULL);
        MONITORINFO data{};
        data.cbSize=sizeof(data);
        return screen && GetMonitorInfoW(screen,&data) && EqualRect(&expected,&data.rcMonitor);
    }
    static bool permitted(POINT target) {
        RECT clip{};
        return GetClipCursor(&clip) && PtInRect(&clip,target);
    }
    static UINT send(INPUT* batch, UINT count, DWORD& code) {
        SetLastError(ERROR_SUCCESS);
        const UINT sent=SendInput(count,batch,sizeof(INPUT));
        code=GetLastError();
        return sent;
    }
};

template<class Platform> class Pointer {
    DWORD release_=0;
    std::string error_;
    bool fail(const char* reason) {error_=reason;return false;}
    bool submit(INPUT* batch, UINT count) {
        DWORD code=0;
        const UINT sent=Platform::send(batch,count,code);
        if(sent!=count) {
            // SendInput cannot disambiguate UIPI from other desktop blocks.
            error_="SendInput blocked or incomplete ("+std::to_string(sent)+"/"+
                std::to_string(count)+", Win32="+std::to_string(code)+")";
            return false;
        }
        error_.clear();
        return true;
    }
    bool aim(RECT monitor, float u, float v, DWORD flags, int delta=0) {
        POINT pixel{},norm{};
        if(!project(Platform::desktop(),monitor,u,v,pixel,norm))
            return fail("invalid desktop bounds or pointer UV");
        if(!Platform::matches(monitor,pixel))return fail("monitor layout changed");
        if(!Platform::permitted(pixel))return fail("desktop cursor is clipped or inaccessible");
        // Establish PC hover on the input desktop even before a button is
        // pressed. Never send a button if the cursor did not reach this pixel.
        if constexpr (std::is_same_v<Platform,Win32>) {
            POINT actual{};
            if(!GetCursorPos(&actual)||actual.x!=pixel.x||actual.y!=pixel.y){
                SetLastError(0);
                BOOL ok=SetCursorPos(pixel.x,pixel.y);
                DWORD err=GetLastError();
                if(!ok||!GetCursorPos(&actual)||actual.x!=pixel.x||actual.y!=pixel.y){
                    error_="position blocked Win32="+std::to_string(err)+Win32::context(pixel);
                    return false;
                }
            }
            if(!flags){error_.clear();return true;}
        }
        INPUT batch[2]{};
        batch[0].type=INPUT_MOUSE;
        batch[0].mi.dx=norm.x;
        batch[0].mi.dy=norm.y;
        batch[0].mi.dwFlags=MOUSEEVENTF_MOVE|MOUSEEVENTF_ABSOLUTE|MOUSEEVENTF_VIRTUALDESK;
        if(!flags)return submit(batch,1);
        batch[1].type=INPUT_MOUSE;
        batch[1].mi.dwFlags=flags;
        batch[1].mi.mouseData=DWORD(delta);
        if(submit(batch,2))return true;
        error_+=Platform::context(pixel);
        return false;
    }
public:
    Pointer()=default;
    Pointer(const Pointer&)=delete;
    Pointer& operator=(const Pointer&)=delete;
    ~Pointer(){cancel();}

    bool move(RECT monitor,float u,float v) {return aim(monitor,u,v,0);}
    bool down(RECT monitor,float u,float v,bool right) {
        if(release_)return fail("desktop button already held");
        if(!aim(monitor,u,v,right?MOUSEEVENTF_RIGHTDOWN:MOUSEEVENTF_LEFTDOWN))return false;
        release_=right?MOUSEEVENTF_RIGHTUP:MOUSEEVENTF_LEFTUP;
        return true;
    }
    bool scroll(RECT monitor,float u,float v,int delta) {
        if(release_||!delta)return fail("scroll unavailable during drag or zero delta");
        return aim(monitor,u,v,MOUSEEVENTF_WHEEL,delta);
    }
    void up() {
        if(!release_)return;
        INPUT ev{};
        ev.type=INPUT_MOUSE;
        ev.mi.dwFlags=release_;
        release_=0;
        submit(&ev,1);
    }
    void cancel(){up();}
    std::string error() const {return error_;}
    static std::string context(RECT monitor,float u,float v){
        POINT pixel{},norm{};
        if(!project(Platform::desktop(),monitor,u,v,pixel,norm))return " invalid desktop bounds";
        return Platform::context(pixel);
    }
};
}
class PcPointer final : public quest_pc::Pointer<quest_pc::Win32> {};
