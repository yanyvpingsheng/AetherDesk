#pragma once
#include <windows.h>
#include <memory>
#ifdef DESK_FEATURE_DLL
#include "HostBridge.h"
#endif
class DirectTouch {
public:
    // Construction/destruction and ownership of State stay in DirectTouch.cpp
    // in the executable. The feature module only borrows existing objects.
    DirectTouch();
    ~DirectTouch();
#ifdef DESK_FEATURE_DLL
    void attach(int display){deskhot::services->touchAttach(this,display);}
    bool probe(){return deskhot::services->touchProbe(this);}
    bool down(POINT p){return deskhot::services->touchDown(this,p);}
    void move(POINT p){deskhot::services->touchMove(this,p);}
    void up(){deskhot::services->touchUp(this);}
    void cancel(){deskhot::services->touchCancel(this);}
    void scroll(POINT p,int delta){deskhot::services->touchScroll(this,p,delta);}
#else
    void attach(int display);
    bool probe();
    bool down(POINT p);
    void move(POINT p);
    void up();
    void cancel();
    void scroll(POINT p,int delta);
#endif
private:
    struct State;
    std::unique_ptr<State> st;
};
