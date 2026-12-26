#ifndef DESK_FEATURE_DLL
#error Compile this file only as a reloadable module
#endif
#include "Contract.h"

namespace deskhot {
static bool dispatch(Request& r) noexcept {
    try {feature(r);return true;}catch(...){return false;}
}
// The loader calls this on its worker before the module sees any live state.
static bool preflight(){
    Pixels pixels;
    paintBar(pixels,-1,-1,false,false,true,true);
    deskbattery::footer(pixels,{},deskbattery::Health::Waiting);
    if(pixels.size()!=2048*312*4||pixels[3]!=255)return false;
    Keyboard keys;
    keys.paint(pixels);
    return pixels.size()==1600*700*4;
}
}
extern "C" __declspec(dllexport) deskhot::Run __cdecl QuestDeskFeature(
    const uint32_t* schema,size_t bytes,const deskhot::Services* host,std::ofstream* log) noexcept {
    using namespace deskhot;
    if(!schema||sizeof(contract)!=bytes||std::memcmp(contract,schema,bytes)||
       !host||!host->ready()||!log)return nullptr;
    try{
        if(!services){
            if(!preflight())return nullptr;
            services=host;featureEvents=log;
        }
        return services==host&&featureEvents==log ? &dispatch : nullptr;
    }catch(...){return nullptr;}
}
