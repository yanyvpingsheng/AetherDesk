// Build with MSVC x64: cl /nologo /EHsc /utf-8 /std:c++17 /O2 /MD /LD Fireflies.cpp
#include "ModApi.h"
#include <d3dcompiler.h>
#include <wrl/client.h>
#include <cmath>
#include <cstring>
#include <cwchar>
#include <memory>
#pragma comment(lib,"d3dcompiler.lib")

namespace {
using namespace deskmod;
using Microsoft::WRL::ComPtr;

// A single instanced draw, with no particle buffers, textures or CPU simulation.
// Instance i follows the same trajectory in either eye and at any frame rate.
constexpr char code[]=R"FLY(
cbuffer View:register(b0){
    float4 eye;          // xyz position, seconds
    float4 rotation;     // inverse eye rotation
    float4 lens;         // projection scale and principal point
    float4 light;        // sRGB, density fade, metres/pixel at one metre, daylight
    float4 listener;     // head centre, seed phase
};
float3 turn(float3 p){
    float3 t=2.*cross(rotation.xyz,p);
    return p+rotation.w*t+cross(rotation.xyz,t);
}
float random(uint i){
    i^=i>>16;i*=0x7feb352du;i^=i>>15;i*=0x846ca68bu;i^=i>>16;
    return float(i>>8)*(1./16777216.);
}
struct Sprite {
    float4 pos:SV_POSITION;
    float2 q:TEXCOORD0;
    nointerpolation float4 emission:TEXCOORD1;
};
Sprite vertex(uint corner:SV_VertexID,uint i:SV_InstanceID){
    const float tau=6.283185307;
    uint seed=i*19+289;
    float4 r=float4(random(seed),random(seed+1),random(seed+2),random(seed+3));
    // Low-discrepancy spacing lets a denser swarm keep every existing insect.
    float az=tau*frac(i*.61803398875+.053*r.y+listener.w);
    float3 outward=float3(sin(az),0,-cos(az));
    float3 tangent=float3(-outward.z,0,outward.x);
    float3 rate=float3(.39+.31*r.y,.58+.36*r.z,1.24+.42*r.x);
    float3 phase=eye.w*rate+tau*r.zxy;
    float3 wave=sin(phase),speed=cos(phase)*rate;
    float radius=3.46+3.76*r.x;
    float3 center=outward*(radius+.29*wave.y)+tangent*(.62*wave.x+.096*wave.z);
    center.y=-1.055+2.52*r.w*r.w+.154*wave.y+.065*wave.z;
    // Project the path tangent to orient a tiny head and paired translucent wings.
    float3 velocity=outward*(.29*speed.y)+tangent*(.62*speed.x+.096*speed.z);
    velocity.y=.154*speed.y+.065*speed.z;
    float3 p=turn(center-eye.xyz),v=turn(velocity);
    float depth=-p.z;
    float2 heading=v.xy*depth+p.xy*v.z;
    heading=dot(heading,heading)>.000001?normalize(heading):float2(1,0);
    float size=.070+.022*r.z;
    float pixel=light.z*max(.1,depth)/size;
    float2 q=float2(corner&1,corner>>1)*2.-1.;
    p.xy+=size*(heading*q.x+float2(-heading.y,heading.x)*q.y);
    const float nearZ=.04,farZ=32.;
    Sprite o;
    o.pos=float4(p.xy*lens.xy+depth*lens.zw,(depth-nearZ)*(farZ/(farZ-nearZ)),depth);
    o.q=q;
    float distanceFromHead=length(center-listener.xyz);
    float visibility=smoothstep(1.75,2.88,distanceFromHead)*(1.-smoothstep(7.,9.,distanceFromHead));
    visibility*=i<48?1.:smoothstep(.0,.65,light.y-.33*r.y);
    // Staggered, smooth bioluminescence with both short and long pauses.
    float clock=eye.w*(1.53+1.09*r.y)+r.x*31.+.65*wave.x;
    float a=saturate(.5+.5*sin(clock));
    float pulse=.13+.87*a*a*a;
    o.emission=float4(pulse,visibility,pixel,r.z);
    return o;
}
float ellipse(float2 uv,float2 axis){
    float2 a=uv/axis;
    return 1.-smoothstep(.12,1.35,dot(a,a));
}
float4 fragment(Sprite i):SV_TARGET{
    float2 q=i.q;
    float squared=dot(q,q);
    float pulse=i.emission.x;
    float fade=i.emission.y;
    float pixel=i.emission.z;
    float variation=i.emission.w;
    float3 tint=lerp(float3(1.,.73,.144),float3(.683,1.,.226),variation);
    float coreRadius=max(.059,.86*pixel);
    float core=1.-smoothstep(.0,coreRadius*coreRadius*1.88,squared);
    float bloom=(.34*exp2(-squared*86.)+.102*exp2(-squared*9.4))*
                 (1.-smoothstep(.55,1.,squared));
    float body=ellipse(q-float2(.116,0),float2(.10,.034));
    float2 wing=float2(q.x-.061,abs(q.y)-.064);
    float wings=ellipse(float2(wing.x-wing.y*.62,wing.y+wing.x*.62),float2(.038,.096));
    float opacity=saturate(core*(.72+.28*pulse)+body*.68+wings*.175);
    float3 lamp=lerp(tint,float3(1.,1.,.795),pulse*.76);
    float3 rgb=core*lamp*(.62+.38*pulse)+tint*bloom*(.15+1.32*pulse);
    rgb+=float3(.13,.138,.061)*body*.53+float3(.76,.83,.54)*wings*.102;
    // Premultiplied light with a small additive halo. Blend occurs in linear
    // space on sRGB eye targets, so reduce the power in the faint outer glow.
    if(light.x>.5)rgb*=max(.117.xxx,saturate(rgb));
    return float4(rgb*fade,opacity*fade);
}
)FLY";

struct View {
    float eye[4],rotation[4],lens[4],light[4],head[4];
};
static_assert(sizeof(View)==80);
struct Fireflies {
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11Buffer> constants;
    ComPtr<ID3D11VertexShader> vs;
    ComPtr<ID3D11PixelShader> ps;
    ComPtr<ID3D11BlendState> blending;
    ComPtr<ID3D11DepthStencilState> noDepth;
    ComPtr<ID3D11RasterizerState> raster;
    bool dense=false;
    float density=0;
    uint64_t stamp=0;
    float head[4]{};
    static bool compile(const char* name,const char* profile,ComPtr<ID3DBlob>& out){
        return SUCCEEDED(D3DCompile(code,sizeof(code)-1,"Fireflies.hlsl",nullptr,nullptr,name,profile,
            D3DCOMPILE_ENABLE_STRICTNESS|D3DCOMPILE_OPTIMIZATION_LEVEL3,0,&out,nullptr));
    }
    bool initialize(ID3D11Device* gpu){
        device=gpu;
        ComPtr<ID3DBlob> v,p;
        if(!compile("vertex","vs_5_0",v)||!compile("fragment","ps_5_0",p))return false;
        if(FAILED(gpu->CreateVertexShader(v->GetBufferPointer(),v->GetBufferSize(),nullptr,&vs))||
           FAILED(gpu->CreatePixelShader(p->GetBufferPointer(),p->GetBufferSize(),nullptr,&ps)))return false;
        D3D11_BUFFER_DESC b{};b.ByteWidth=sizeof(View);b.Usage=D3D11_USAGE_DYNAMIC;
        b.BindFlags=D3D11_BIND_CONSTANT_BUFFER;b.CPUAccessFlags=D3D11_CPU_ACCESS_WRITE;
        if(FAILED(gpu->CreateBuffer(&b,nullptr,&constants)))return false;
        D3D11_BLEND_DESC mix{};auto& t=mix.RenderTarget[0];
        t.BlendEnable=TRUE;t.SrcBlend=D3D11_BLEND_ONE;t.DestBlend=D3D11_BLEND_INV_SRC_ALPHA;
        t.BlendOp=t.BlendOpAlpha=D3D11_BLEND_OP_ADD;
        t.SrcBlendAlpha=D3D11_BLEND_ONE;t.DestBlendAlpha=D3D11_BLEND_ZERO;
        t.RenderTargetWriteMask=D3D11_COLOR_WRITE_ENABLE_RED|D3D11_COLOR_WRITE_ENABLE_GREEN|D3D11_COLOR_WRITE_ENABLE_BLUE;
        if(FAILED(gpu->CreateBlendState(&mix,&blending)))return false;
        D3D11_DEPTH_STENCIL_DESC z{};z.DepthEnable=FALSE;z.DepthWriteMask=D3D11_DEPTH_WRITE_MASK_ZERO;
        z.DepthFunc=D3D11_COMPARISON_ALWAYS;
        if(FAILED(gpu->CreateDepthStencilState(&z,&noDepth)))return false;
        D3D11_RASTERIZER_DESC r{};r.FillMode=D3D11_FILL_SOLID;r.CullMode=D3D11_CULL_NONE;r.DepthClipEnable=TRUE;
        return SUCCEEDED(gpu->CreateRasterizerState(&r,&raster));
    }
    void tick(const Frame& f,Output& o){
        o.status[0]=o.message[0]=0;o.sky=o.weather=o.city=o.model=-1;o.nextCity=false;
        auto ms=f.nowMs>=stamp?f.nowMs-stamp:0;
        stamp=f.nowMs;
        if(f.clicked){
            dense=!dense;
            wcscpy_s(o.message,dense?L"萤火虫 · 繁密":L"萤火虫 · 疏朗");
        }
        wcscpy_s(o.button,dense?L"更疏":L"更密");
        const float step=float(ms>100?100:ms)/620.f;
        density+=dense?step:-step;
        density=density<0?0:density>1?1:density;
        std::memcpy(head,f.head,sizeof(f.head));
        head[3]=float(f.seed%1009u)/1009.f;
    }
    bool render(const Eye& e){
        if(!e.target||e.width<=0||e.height<=0)return false;
        float l=std::tan(e.fov[0]),r=std::tan(e.fov[1]),u=std::tan(e.fov[2]),d=std::tan(e.fov[3]);
        if(!(r>l&&u>d))return false;
        D3D11_RENDER_TARGET_VIEW_DESC fmt{};e.target->GetDesc(&fmt);
        bool srgb=fmt.Format==DXGI_FORMAT_B8G8R8A8_UNORM_SRGB||fmt.Format==DXGI_FORMAT_R8G8B8A8_UNORM_SRGB||
                  fmt.Format==DXGI_FORMAT_B8G8R8X8_UNORM_SRGB;
        auto q=e.orientation;
        View p{{e.position[0],e.position[1],e.position[2],e.seconds},{-q[0],-q[1],-q[2],q[3]},
               {2/(r-l),2/(u-d),-(r+l)/(r-l),-(u+d)/(u-d)},
               {srgb?1.f:0.f,density,(u-d)/float(e.height),0},{head[0],head[1],head[2],head[3]}};
        ComPtr<ID3D11DeviceContext> c;device->GetImmediateContext(&c);
        D3D11_MAPPED_SUBRESOURCE m{};
        if(FAILED(c->Map(constants.Get(),0,D3D11_MAP_WRITE_DISCARD,0,&m)))return false;
        std::memcpy(m.pData,&p,sizeof(p));c->Unmap(constants.Get(),0);
        D3D11_VIEWPORT viewport{0,0,float(e.width),float(e.height),0,1};
        c->RSSetViewports(1,&viewport);c->RSSetState(raster.Get());
        c->OMSetRenderTargets(1,&e.target,nullptr);c->OMSetDepthStencilState(noDepth.Get(),0);
        c->OMSetBlendState(blending.Get(),nullptr,~0u);
        c->IASetInputLayout(nullptr);c->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
        c->GSSetShader(nullptr,nullptr,0);c->VSSetShader(vs.Get(),nullptr,0);c->PSSetShader(ps.Get(),nullptr,0);
        c->VSSetConstantBuffers(0,1,constants.GetAddressOf());c->PSSetConstantBuffers(0,1,constants.GetAddressOf());
        c->DrawInstanced(4,density>0?136:48,0,0);
        c->OMSetRenderTargets(0,nullptr,nullptr);c->OMSetDepthStencilState(nullptr,0);c->OMSetBlendState(nullptr,nullptr,~0u);
        c->RSSetState(nullptr);
        ID3D11Buffer* none=nullptr;
        c->VSSetConstantBuffers(0,1,&none);c->PSSetConstantBuffers(0,1,&none);
        c->VSSetShader(nullptr,nullptr,0);c->PSSetShader(nullptr,nullptr,0);
        return true;
    }
};
bool create(ID3D11Device* gpu,void** result)noexcept{
    if(!result)return false;
    *result=nullptr;
    if(!gpu)return false;
    try{
        auto f=std::make_unique<Fireflies>();
        if(!f->initialize(gpu))return false;
        *result=f.release();return true;
    }catch(...){return false;}
}
void destroy(void* state)noexcept{delete static_cast<Fireflies*>(state);}
bool tick(void* state,const Frame* f,Output* out)noexcept{
    if(!state||!f||!out)return false;
    static_cast<Fireflies*>(state)->tick(*f,*out);return true;
}
bool draw(void* state,const Eye* e)noexcept{
    return state&&e&&static_cast<Fireflies*>(state)->render(*e);
}
constexpr Api api{"fireflies",create,destroy,tick,draw};
}
DESK_MOD(api)
