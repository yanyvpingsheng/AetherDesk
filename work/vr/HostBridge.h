#pragma once
#include <string>

// No project or Windows headers here. All object/string references are borrowed
// for the duration of a synchronous call. The EXE owns the table and copies any
// data needed later. The two modules already share the same /MD C++ object ABI.
class Market;
class StoreJob;
class KeyOutput;
class DirectTouch;
struct Apps;
struct tagPOINT;
namespace Gdiplus { class Bitmap; }

namespace deskhot {
struct Services {
    void (*marketLoad)(Market*);
    void (*marketFolder)(Market*,const std::wstring&);
    void (*marketStart)(Market*,const std::string&,const std::wstring&,const std::string&);
    bool (*marketPoll)(Market*);
    bool (*storeStart)(StoreJob*,const std::wstring&,const std::string&,const std::wstring&,const std::string&);
    bool (*storePoll)(StoreJob*);
    bool (*sendKey)(KeyOutput*,int,const std::wstring&,int);
    bool (*repeatBackspace)(KeyOutput*,int);
    void (*touchAttach)(DirectTouch*,int);
    bool (*touchProbe)(DirectTouch*);
    bool (*touchDown)(DirectTouch*,tagPOINT);
    void (*touchMove)(DirectTouch*,tagPOINT);
    void (*touchUp)(DirectTouch*);
    void (*touchCancel)(DirectTouch*);
    void (*touchScroll)(DirectTouch*,tagPOINT,int);
    Gdiplus::Bitmap* (*appIcon)(Apps*,const std::string&);

    constexpr bool ready()const noexcept{
        return marketLoad&&marketFolder&&marketStart&&marketPoll&&storeStart&&storePoll&&
               sendKey&&repeatBackspace&&touchAttach&&touchProbe&&touchDown&&touchMove&&
               touchUp&&touchCancel&&touchScroll&&appIcon;
    }
};
// Set once by the DLL's initializer before publishing its entry points.
inline const Services* services=nullptr;
}
