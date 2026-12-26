#pragma once
#include "Types.h"
#include <d3d11.h>
#include <string>
struct Control;
class Hands;
namespace qscene {
inline constexpr uint32_t apiId=0x53434E01;
struct Source {
    ID3D11Device* device;
    const Options& options;
    const fs::path& folder;
    const std::string& obj;
    const std::string& extra;
    const Look& look;
    const std::vector<unsigned char>& rgba;
    unsigned textureW,textureH;
};
struct Frame {
    const Control& controls;
    const Hands& hands;
    Pose head;
    float seconds;
};
struct Eye {
    ID3D11RenderTargetView* target;
    int w,h,index;
    XrView view;
    float seconds;
};
// All GPU creation and model parsing happen off the frame thread. After
// prepare returns, the render thread owns the state until both eyes finish.
// No private renderer types or allocation responsibilities cross the DLL ABI.
struct Api {
    int (*prepare)(const Source&,void** state) noexcept;
    bool (*frame)(void*,const Frame&) noexcept;
    bool (*draw)(void*,const Eye&) noexcept;
    void (*destroy)(void*) noexcept;
};
using Query=const Api* (__cdecl *)(uint32_t,size_t) noexcept;
}
