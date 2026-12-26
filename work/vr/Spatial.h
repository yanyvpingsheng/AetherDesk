#pragma once
#include "Session.h"
#include "Layout.h"
#include <d3dcompiler.h>
#include <cmath>
#include <cstring>
#include <stdexcept>
#include <string>
#pragma comment(lib,"d3dcompiler.lib")

// All screens share this depth attachment for one eye. The other eye clears it
// before drawing. The color attachment already contains the room background.
class Spatial {
    struct Brush {
        float extent[4];       // source pixels, sRGB output, fallback
        float points[4];       // left and right controller UV
        float buttons[4];      // left/right trigger, left/right grip
        float center[4];       // eye-space center
        float uAxis[4];        // eye-space offset per unit U
        float vAxis[4];        // eye-space offset per unit V
        float lens[4];         // scales and forward offsets from off-axis FOV
    };
    static_assert(sizeof(Brush)==112,"Unexpected D3D11 constant buffer packing");
    ComPtr<ID3D11Device> gpu_;
    ComPtr<ID3D11DeviceContext> ctx_;
    ComPtr<ID3D11VertexShader> vert_;
    ComPtr<ID3D11PixelShader> pixels_;
    ComPtr<ID3D11Buffer> constants_;
    ComPtr<ID3D11SamplerState> sampler_;
    ComPtr<ID3D11RasterizerState> raster_;
    ComPtr<ID3D11DepthStencilState> state_;
    ComPtr<ID3D11DepthStencilView> dsv_;
    UINT dw_=0,dh_=0;
    Q eyeInverse_=IQ;
    V eyePosition_{};
    Brush p_{};
    bool drawing_=false;

    static constexpr const char code_[]=R"HLSL(
cbuffer Brush : register(b0) {
    float4 extent, points, buttons, center, uAxis, vAxis, lens;
};
Texture2D<float4> picture : register(t0);
SamplerState linearClamp : register(s0);
struct Varying { float4 pos : SV_POSITION; float2 uv : TEXCOORD0; };

Varying project(uint id : SV_VertexID) {
    Varying o;
    o.uv = float2(id & 1u, id >> 1u);
    float3 v = center.xyz + (o.uv.x-.5)*uAxis.xyz + (o.uv.y-.5)*vAxis.xyz;
    // OpenXR looks down -Z. Leave W homogeneous until rasterization to let
    // the GPU clip straddling geometry and interpolate the panel UVs correctly.
    const float n=.04, f=64.;
    float d=-v.z;
    o.pos=float4(v.xy*lens.xy+d*lens.zw,(d-n)*(f/(f-n)),d);
    return o;
}
float3 outputColor(float3 rgb) {
    rgb=saturate(rgb);
    if(extent.z<.5) return rgb;
    return lerp(rgb/12.92,pow((rgb+.055)/1.055,2.4),step(.04045,rgb));
}
float disc(float d,float r,float a) { return 1.-smoothstep(r-a,r+a,d); }
float3 pointerAt(float3 bg,float2 p,float2 uv,float r,float3 color,float held,float aa) {
    if(uv.x<0||uv.y<0)return bg;
    float d=length(p-uv*extent.xy);
    if(d>r*2.)return bg;
    r*=lerp(1.,.8,held);
    const float3 ink=float3(.008,.038,.083),white=float3(.985,1,1);
    bg=lerp(bg,color,.26*(1-smoothstep(r,r*1.85,d)));
    bg=lerp(bg,ink,.92*disc(d,1.18*r,aa));
    bg=lerp(bg,color,disc(d,1.01*r,aa));
    bg=lerp(bg,white,.95*disc(d,.81*r,aa));
    bg=lerp(bg,ink,disc(d,.675*r,aa));
    return lerp(bg,lerp(white,color,held),disc(d,lerp(.285,.535,held)*r,aa));
}
float3 samplePanel(float2 uv,float2 dx,float2 dy,float footprint) {
    if(extent.w>.5)
        return lerp(float3(.065,.16,.23),float3(.025,.055,.106),saturate(uv.y+.2*uv.x));
    // Desktop capture has just one mip. Use a rotated four-tap filter when
    // many desktop pixels map to a single eye pixel, reducing text shimmer.
    if(footprint<1.45)return picture.SampleLevel(linearClamp,uv,0).rgb;
    float2 a=dx*.35+dy*.12, b=dx*-.12+dy*.35;
    return .25*(picture.SampleLevel(linearClamp,uv+a,0).rgb+
                picture.SampleLevel(linearClamp,uv-a,0).rgb+
                picture.SampleLevel(linearClamp,uv+b,0).rgb+
                picture.SampleLevel(linearClamp,uv-b,0).rgb);
}
float4 panel(Varying i) : SV_Target {
    float2 dx=ddx(i.uv),dy=ddy(i.uv);
    float footprint=max(length(dx*extent.xy),length(dy*extent.xy));
    float aa=clamp(.54*footprint,.55,3.);
    float2 p=i.uv*extent.xy;
    float scale=clamp(min(extent.x,extent.y)/880.,.72,2.25);
    float radius=min(6.5*scale,min(extent.x,extent.y)*.25);
    float2 q=abs(p-.5*extent.xy)-.5*extent.xy+radius;
    float inset=radius-length(max(q,0))-min(max(q.x,q.y),0);
    // A transparent corner must leave both color and depth untouched.
    clip(inset);
    float3 rgb=samplePanel(i.uv,dx,dy,footprint);
    const float3 leftColor=float3(.15,.64,1.), rightColor=float3(.11,1.,.82);
    float left=step(0,points.x),right=step(0,points.z);
    float grabbed=max(buttons.z,buttons.w);
    float focus=max(max(left,right),grabbed);
    float3 accent=lerp(leftColor,rightColor,grabbed>.5?buttons.w:right);
    float border=disc(inset,scale*(1.20+focus*.64+grabbed*1.4),aa);
    float fade=1.-smoothstep(0,scale*(8.+grabbed*8.),inset);
    rgb=lerp(rgb,accent,fade*fade*(.09*focus+.22*grabbed));
    rgb=lerp(rgb,lerp(float3(.36,.54,.71),accent,focus),border*(.36+.52*focus+.12*grabbed));
    float r=clamp(extent.y*.0125,8.5,25.);
    rgb=pointerAt(rgb,p,points.xy,r,leftColor,buttons.x,aa);
    rgb=pointerAt(rgb,p,points.zw,r,rightColor,buttons.y,aa);
    return float4(outputColor(rgb),1);
}
)HLSL";
    static ComPtr<ID3DBlob> compile(const char* proc,const char* profile) {
        ComPtr<ID3DBlob> result,errors;
        auto hr=D3DCompile(code_,sizeof(code_)-1,"Spatial.hlsl",nullptr,nullptr,proc,profile,
            D3DCOMPILE_ENABLE_STRICTNESS|D3DCOMPILE_OPTIMIZATION_LEVEL3,0,&result,&errors);
        if(FAILED(hr)&&errors)throw std::runtime_error(std::string("Spatial shader ")+proc+" "+
            static_cast<const char*>(errors->GetBufferPointer()));
        checkhr(hr,proc);return result;
    }
    void depth(int w,int h){
        if(dw_==UINT(w)&&dh_==UINT(h)&&dsv_)return;
        D3D11_TEXTURE2D_DESC d{};
        d.Width=UINT(w);d.Height=UINT(h);d.MipLevels=d.ArraySize=d.SampleDesc.Count=1;
        d.Format=DXGI_FORMAT_D32_FLOAT;d.BindFlags=D3D11_BIND_DEPTH_STENCIL;
        ComPtr<ID3D11Texture2D> z;
        checkhr(gpu_->CreateTexture2D(&d,nullptr,&z),"Spatial depth texture");
        checkhr(gpu_->CreateDepthStencilView(z.Get(),nullptr,dsv_.ReleaseAndGetAddressOf()),"Spatial DSV");
        dw_=d.Width;dh_=d.Height;
    }
    static void store(float* dst,V v) { dst[0]=v.x;dst[1]=v.y;dst[2]=v.z; }
public:
    void init(ID3D11Device* device){
        if(!device)throw std::invalid_argument("Spatial requires a D3D11 device");
        gpu_=device;gpu_->GetImmediateContext(ctx_.ReleaseAndGetAddressOf());
        dsv_.Reset();
        auto vs=compile("project","vs_5_0"),ps=compile("panel","ps_5_0");
        checkhr(gpu_->CreateVertexShader(vs->GetBufferPointer(),vs->GetBufferSize(),nullptr,vert_.ReleaseAndGetAddressOf()),"Spatial VS");
        checkhr(gpu_->CreatePixelShader(ps->GetBufferPointer(),ps->GetBufferSize(),nullptr,pixels_.ReleaseAndGetAddressOf()),"Spatial PS");
        D3D11_BUFFER_DESC buf{};buf.ByteWidth=sizeof(Brush);buf.Usage=D3D11_USAGE_DYNAMIC;
        buf.BindFlags=D3D11_BIND_CONSTANT_BUFFER;buf.CPUAccessFlags=D3D11_CPU_ACCESS_WRITE;
        checkhr(gpu_->CreateBuffer(&buf,nullptr,constants_.ReleaseAndGetAddressOf()),"Spatial constants");
        D3D11_SAMPLER_DESC sample{};sample.Filter=D3D11_FILTER_MIN_MAG_MIP_LINEAR;
        sample.AddressU=sample.AddressV=sample.AddressW=D3D11_TEXTURE_ADDRESS_CLAMP;
        sample.MaxAnisotropy=1;sample.ComparisonFunc=D3D11_COMPARISON_NEVER;sample.MaxLOD=D3D11_FLOAT32_MAX;
        checkhr(gpu_->CreateSamplerState(&sample,sampler_.ReleaseAndGetAddressOf()),"Spatial sampler");
        D3D11_RASTERIZER_DESC rs{};rs.FillMode=D3D11_FILL_SOLID;rs.CullMode=D3D11_CULL_BACK;
        rs.FrontCounterClockwise=FALSE;rs.DepthClipEnable=TRUE;
        checkhr(gpu_->CreateRasterizerState(&rs,raster_.ReleaseAndGetAddressOf()),"Spatial rasterizer");
        D3D11_DEPTH_STENCIL_DESC ds{};ds.DepthEnable=TRUE;
        ds.DepthWriteMask=D3D11_DEPTH_WRITE_MASK_ALL;ds.DepthFunc=D3D11_COMPARISON_LESS;
        checkhr(gpu_->CreateDepthStencilState(&ds,state_.ReleaseAndGetAddressOf()),"Spatial depth state");
    }
    void begin(ID3D11RenderTargetView* eye,int w,int h,const XrView& view){
        if(drawing_)end();
        if(!eye||w<1||h<1||!ctx_)throw std::invalid_argument("Spatial invalid eye");
        float l=std::tan(view.fov.angleLeft),r=std::tan(view.fov.angleRight);
        float u=std::tan(view.fov.angleUp),d=std::tan(view.fov.angleDown);
        if(!(r>l&&u>d))throw std::invalid_argument("Spatial invalid FOV");
        p_.lens[0]=2/(r-l);p_.lens[1]=2/(u-d);
        p_.lens[2]=-(r+l)/(r-l);p_.lens[3]=-(u+d)/(u-d);
        eyeInverse_=inv(view.pose.orientation);eyePosition_=view.pose.position;
        D3D11_RENDER_TARGET_VIEW_DESC fmt{};eye->GetDesc(&fmt);
        p_.extent[2]=(fmt.Format==DXGI_FORMAT_R8G8B8A8_UNORM_SRGB||fmt.Format==DXGI_FORMAT_B8G8R8A8_UNORM_SRGB||
                       fmt.Format==DXGI_FORMAT_B8G8R8X8_UNORM_SRGB)?1.f:0.f;
        depth(w,h);
        ctx_->ClearDepthStencilView(dsv_.Get(),D3D11_CLEAR_DEPTH,1.f,0);
        ctx_->OMSetRenderTargets(1,&eye,dsv_.Get());
        ctx_->OMSetDepthStencilState(state_.Get(),0);ctx_->OMSetBlendState(nullptr,nullptr,0xffffffff);
        D3D11_VIEWPORT vp{0,0,float(w),float(h),0,1};
        ctx_->RSSetViewports(1,&vp);ctx_->RSSetState(raster_.Get());
        ctx_->IASetInputLayout(nullptr);ctx_->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
        ctx_->VSSetShader(vert_.Get(),nullptr,0);ctx_->GSSetShader(nullptr,nullptr,0);ctx_->PSSetShader(pixels_.Get(),nullptr,0);
        ctx_->VSSetConstantBuffers(0,1,constants_.GetAddressOf());ctx_->PSSetConstantBuffers(0,1,constants_.GetAddressOf());
        ctx_->PSSetSamplers(0,1,sampler_.GetAddressOf());drawing_=true;
    }
    void draw(ID3D11ShaderResourceView* src,const Board& board,int textureWidth,int textureHeight,
              float u0,float v0,float u1,float v1,int pressed,int grabbed){
        if(!drawing_||board.w<=0||board.h<=0||textureWidth<1||textureHeight<1)return;
        p_.extent[0]=float(textureWidth);p_.extent[1]=float(textureHeight);p_.extent[3]=src?0.f:1.f;
        p_.points[0]=u0;p_.points[1]=v0;p_.points[2]=u1;p_.points[3]=v1;
        for(int k=0;k<2;k++){
            p_.buttons[k]=pressed&(1<<k)?1.f:0.f;
            p_.buttons[k+2]=grabbed&(1<<k)?1.f:0.f;
        }
        Q orientation=mul(eyeInverse_,board.pose.orientation);
        store(p_.center,rot(eyeInverse_,board.pose.position-eyePosition_));
        store(p_.uAxis,rot(orientation,{board.w,0,0}));
        store(p_.vAxis,rot(orientation,{0,-board.h,0}));
        D3D11_MAPPED_SUBRESOURCE mapped{};
        checkhr(ctx_->Map(constants_.Get(),0,D3D11_MAP_WRITE_DISCARD,0,&mapped),"Spatial map");
        std::memcpy(mapped.pData,&p_,sizeof(p_));ctx_->Unmap(constants_.Get(),0);
        ctx_->PSSetShaderResources(0,1,&src);ctx_->Draw(4,0);
    }
    void end(){
        if(!drawing_)return;
        ID3D11ShaderResourceView* none=nullptr;
        ctx_->PSSetShaderResources(0,1,&none);ctx_->OMSetRenderTargets(0,nullptr,nullptr);
        ctx_->OMSetDepthStencilState(nullptr,0);
        drawing_=false;
    }
};
