#pragma once
#include "../Features.h"
#include "../HostBridge.h"
#include <cstddef>
#include <cstdint>
#include <cstring>
#if !defined(_DLL) || !defined(_M_X64) || _ITERATOR_DEBUG_LEVEL!=0
#error Both components require the same x64 release /MD runtime
#endif
namespace deskhot {
// Bump the contract for changes to semantics, field types/order, or service
// callbacks. Offsets, sizes and toolset mismatches also fail automatically.
inline constexpr uint32_t contract[]={
    0x51445237,2,_MSC_FULL_VER,_MSVC_STL_UPDATE,_ITERATOR_DEBUG_LEVEL,
    sizeof(qscene::Options),offsetof(Control,scene),offsetof(Control,sceneMenu),offsetof(Control,sceneDirty),offsetof(Control,scenePacks),
    MobilePanel,PanelSlots,sizeof(Control::MobileTouch),offsetof(Control,mobile),offsetof(Layout,mobileShown),
    sizeof(deskmods::Panel),sizeof(deskmods::Row),offsetof(Control,mods),
    sizeof(void*),sizeof(std::string),sizeof(std::wstring),sizeof(fs::path),
    sizeof(Services),sizeof(Request),sizeof(Task),sizeof(Pose),sizeof(Hands),sizeof(Hands::State),
    sizeof(Control),alignof(Control),sizeof(Control::Finger),sizeof(Control::BackHold),
    sizeof(Layout),sizeof(Tile),sizeof(Layout::Grip),sizeof(Hit),sizeof(Board),MaxPanels,KeyPanel,
    sizeof(Battery),sizeof(deskbattery::Sample),sizeof(deskbattery::Hand),
    sizeof(Keyboard),sizeof(Pinyin),sizeof(KeyOutput),sizeof(Shutter),sizeof(PcPointer),
    sizeof(Apps),sizeof(Apps::Entry),sizeof(DirectTouch),sizeof(Market),sizeof(Market::Item),
    sizeof(Market::Box),sizeof(Market::Directory),sizeof(Market::File),sizeof(StoreJob),
    Market::W,Market::H,Apps::rows,
    offsetof(Request,c),offsetof(Request,head),offsetof(Request,digit),
    offsetof(Control,phone),offsetof(Control,shutter),offsetof(Control,pc),offsetof(Control,layout),
    offsetof(Control,monitor),offsetof(Control,ready),offsetof(Control,powerDetails),offsetof(Control,barDirty),
    offsetof(Control,finger),offsetof(Control,owner),offsetof(Control,exitAt),offsetof(Control,head),
    offsetof(Control,featureState),offsetof(Control,kb),offsetof(Control,output),
    offsetof(Control,dictionary),offsetof(Control,back),offsetof(Control,warning),
    offsetof(Apps,market),offsetof(Apps,icons),offsetof(Apps,active),offsetof(Apps,id),
    offsetof(Market,shown),offsetof(Market,boxes),offsetof(Market,catalog),offsetof(Market,query),
    offsetof(Market,chosen),offsetof(Keyboard,composition),offsetof(Keyboard,candidates),
    offsetof(Layout,tiles),offsetof(Layout,screenIds),offsetof(Layout,grip)
};
using Entry=Run (__cdecl *)(const uint32_t*,size_t,const Services*,std::ofstream*) noexcept;
} // namespace deskhot
