#pragma once
#include "HostBridge.h"
#ifdef DESK_FEATURE_DLL
#error HostBindings.h belongs only in the permanent executable.
#endif

// Include after Feeds.h. Nothing in this table points into a replaceable DLL.
namespace deskhot {
inline const Services hostServices{
    [](Market* m){m->load();},
    [](Market* m,const std::wstring& path){m->openFolder(path);},
    [](Market* m,const std::string& op,const std::wstring& arg,const std::string& hash){
        m->start(op,arg,hash);
    },
    [](Market* m){return m->pollWorkers();},
    [](StoreJob* j,const std::wstring& path,const std::string& op,const std::wstring& arg,const std::string& hash){
        return j->start(path,op,arg,hash);
    },
    [](StoreJob* j){return j->poll();},
    [](KeyOutput* k,int target,const std::wstring& text,int display){return k->send(target,text,display);},
    [](KeyOutput* k,int display){return k->repeatBackspace(display);},
    [](DirectTouch* t,int display){t->attach(display);},
    [](DirectTouch* t){return t->probe();},
    [](DirectTouch* t,POINT p){return t->down(p);},
    [](DirectTouch* t,POINT p){t->move(p);},
    [](DirectTouch* t){t->up();},
    [](DirectTouch* t){t->cancel();},
    [](DirectTouch* t,POINT p,int delta){t->scroll(p,delta);},
    [](Apps* a,const std::string& pkg){return a->icon(pkg);}
};
}
