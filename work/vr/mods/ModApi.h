#pragma once
#include <windows.h>
#include <d3d11.h>
#include <cstdint>
// AetherDesk mod API v1. MSVC x64. Host owns all input pointers. No XR SDK
// or private application structures required. 1 unit = 1 m, forward is -Z.
namespace deskmod {
inline constexpr uint32_t Version=1;
struct Frame {
    uint64_t nowMs;               // monotonic milliseconds
    float seconds;                // elapsed session time
    int sky,weather,city;
    bool model;
    bool clicked;                 // one plugin action on this frame
    uint32_t seed;
    float head[3];                // seat-relative
};
struct Output {
    wchar_t status[48];           // toolbar / plugin menu
    wchar_t button[16];           // empty if no action
    wchar_t message[64];          // set only to notify once
    int sky,weather,city,model;    // -1 means unchanged
    bool nextCity;
};
struct Eye {
    ID3D11RenderTargetView* target;
    int width,height,index;
    float position[3];
    float orientation[4];          // xyzw eye to seat
    float fov[4];                  // radians left right up down
    float seconds;                 // same instant for both eyes
};
struct Api {
    const char* id;                // ASCII lowercase, digits, underscore or -
    bool (*create)(ID3D11Device*,void**) noexcept; // worker; no immediate context
    void (*destroy)(void*) noexcept;
    bool (*tick)(void*,const Frame*,Output*) noexcept;
    bool (*draw)(void*,const Eye*) noexcept;     // optional; after scene, before desktop
};
using Query=const Api* (__cdecl *)(uint32_t version,uint32_t size) noexcept;
}
#define DESK_MOD(api) extern "C" __declspec(dllexport) const deskmod::Api* __cdecl QuestDeskMod(uint32_t v,uint32_t n) noexcept { return v==deskmod::Version&&n==sizeof(deskmod::Api)?&(api):nullptr; }
