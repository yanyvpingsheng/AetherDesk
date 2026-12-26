#pragma once
#include <d3d11.h>
#include <d3dcompiler.h>
#include <wrl/client.h>
#include <openxr/openxr.h>
#include <cmath>
#include <cstdio>
#include <stdexcept>
#include <string>

#pragma comment(lib, "d3dcompiler.lib")

// Draws one full subimage into a single-slice XR render target. All desktop
// colors and brush colors are expressed in display space; only an sRGB render
// target needs conversion to linear before the hardware encodes it.
class Paint {
    template<class T> using Ptr = Microsoft::WRL::ComPtr<T>;
    Ptr<ID3D11DeviceContext> ctx_;
    Ptr<ID3D11VertexShader> vs_;
    Ptr<ID3D11PixelShader> panel_, sky_;
    Ptr<ID3D11SamplerState> sampler_;
    Ptr<ID3D11RasterizerState> raster_;
    Ptr<ID3D11Buffer> params_;

    struct Params {
        float viewport[4]; // width, height, sRGB target, empty source
        float points[4];   // two top-left-origin pointer UVs
        float buttons[4];  // left/right trigger, left/right grip
        float rotation[4]; // xyzw, eye space to reference space
        float tangents[4]; // left, right, up, down
    };
    static_assert(sizeof(Params)==80, "Shader constants must match");
    static constexpr const char shader_[] = R"HLSL(
cbuffer Brush : register(b0) {
    float4 viewport, points, buttons, rotation, tangents;
};
Texture2D<float4> picture : register(t0);
SamplerState smoothClamp : register(s0);
struct Varying { float4 pos : SV_POSITION; float2 uv : TEXCOORD0; };
Varying fullscreen(uint index : SV_VertexID) {
    Varying o;
    o.uv = float2((index << 1) & 2, index & 2);
    o.pos = float4(o.uv * float2(2,-2) + float2(-1,1), 0, 1);
    return o;
}
float3 outputColor(float3 rgb) {
    rgb = saturate(rgb);
    if (viewport.z < 0.5) return rgb;
    return lerp(rgb / 12.92, pow((rgb + .055) / 1.055, 2.4), step(.04045, rgb));
}
float disc(float d, float radius) {
    return 1.0 - smoothstep(radius - .65, radius + .65, d);
}
float3 pointerAt(float3 bg, float2 pixel, float2 uv, float radius, float3 color, float held) {
    if (uv.x < 0 || uv.y < 0) return bg;
    float2 delta = pixel - uv * viewport.xy;
    float d = length(delta);
    if (d > radius * 2.0) return bg;
    float r = radius * lerp(1.0, .80, held);
    float3 ink = float3(.008,.038,.083);
    float3 white = float3(.985,1,1);
    // A double keyline stays visible over bright pages and dark video.
    bg = lerp(bg,color,.26 * (1-smoothstep(r,r*1.85,d)));
    bg = lerp(bg,ink, .92 * disc(d, 1.18*r));
    bg = lerp(bg,color, disc(d,1.01*r));
    bg = lerp(bg,white, .95 * disc(d,.81*r));
    bg = lerp(bg,ink, disc(d,.675*r));
    return lerp(bg,lerp(white,color,held),disc(d,lerp(.285,.535,held)*r));
}
float4 drawPanel(Varying i) : SV_Target {
    const float3 leftColor  = float3(.15,.64,1.0);
    const float3 rightColor = float3(.11,1,.82);
    float2 extent = viewport.xy;
    float2 p = i.pos.xy;
    float scale = clamp(min(extent.x,extent.y)/880., .72, 2.25);
    float radius = 6.5*scale;
    float2 q = abs(p - .5*extent) - .5*extent + radius;
    float inset = radius - length(max(q,0)) - min(max(q.x,q.y),0);
    float alpha = smoothstep(-.5,.5,inset);
    float3 rgb;
    if (viewport.w > .5)
        rgb = lerp(float3(.065,.16,.23),float3(.025,.055,.106),saturate(i.uv.y+.2*i.uv.x));
    else
        rgb = picture.SampleLevel(smoothClamp, i.uv, 0).rgb;

    float left = step(0,points.x);
    float right = step(0,points.z);
    float grabbed = max(buttons.z,buttons.w);
    float focus = max(max(left,right),grabbed);
    float3 accent = lerp(leftColor,rightColor,grabbed > .5 ? buttons.w : right);
    float border = disc(inset,scale*(1.20+focus*.64+grabbed*1.4));
    float fade = 1-smoothstep(0,scale*(8+grabbed*8),inset);
    rgb = lerp(rgb,accent,fade*fade*(.09*focus+.22*grabbed));
    rgb = lerp(rgb,lerp(float3(.36,.54,.71),accent,focus),border*(.36+.52*focus+.12*grabbed));
    float r = clamp(extent.y * .0125,8.5,25.);
    rgb = pointerAt(rgb,p,points.xy,r,leftColor,buttons.x);
    rgb = pointerAt(rgb,p,points.zw,r,rightColor,buttons.y);
    return float4(outputColor(rgb),alpha);
}

float3 scatter(float3 cell) {
    float3 h = frac(cell*float3(.1031,.1030,.0973));
    h += dot(h,h.yxz+33.33);
    return frac((h.xxy+h.yxx)*h.zyx);
}
float stars(float3 dir) {
    // A thin spherical slice through spatial noise is seamless at the poles.
    float3 pos = dir*92.;
    float3 h = scatter(floor(pos));
    float3 d = frac(pos) - .20 - .60*h;
    float flare = saturate(1.-dot(d,d)*44.);
    float strength = saturate((frac(h.x*17.73+h.y*9.7)-.81)/.19);
    return flare*flare*strength*(.27+.51*strength);
}
float gridLine(float2 uv) {
    float2 span = max(fwidth(uv),.0002);
    float2 dist = abs(frac(uv+.5)-.5)/span;
    float2 lines = (1-smoothstep(.05,1.06,dist))*(1-smoothstep(.12,.45,span));
    return max(lines.x,lines.y);
}
float4 drawSky(Varying i) : SV_Target {
    // OpenXR tangent-space rays point down -Z. The quaternion rotates them
    // into a fixed world, leaving the horizon still as the user turns.
    float3 v = normalize(float3(lerp(tangents.x,tangents.y,i.uv.x),
                                lerp(tangents.z,tangents.w,i.uv.y),-1.0));
    float3 t = 2*cross(rotation.xyz,v);
    float3 dir = v + rotation.w*t + cross(rotation.xyz,t);
    float h = abs(dir.y);
    float3 horizon = float3(.075,.165,.255);
    float3 color = lerp(horizon, float3(.014,.034,.087),1-exp2(-6.6*h));
    float mist = exp2(-22*h);
    float west = saturate(dot(dir,float3(-.73,.10,-.67)));
    float east = saturate(dot(dir,float3(.81,.08,-.58)));
    color += mist * float3(.014,.040,.057);
    color += pow(west,8.) * float3(.003,.080,.091) * exp2(-4*h);
    color += pow(east,7.) * float3(.048,.022,.092) * exp2(-3*h);
    // Fine floor lines fade before the vanishing point. Derivatives are
    // evaluated for the entire quad of pixels to avoid horizon artifacts.
    float2 plane = dir.xz * (2.6/max(-dir.y,.025));
    float grid = gridLine(plane);
    float floorWeight = smoothstep(.0,.33,-dir.y);
    color = lerp(color,float3(.028,.063,.104),floorWeight*.89);
    color += grid*smoothstep(.07,.40,-dir.y)*float3(.027,.058,.077);
    color += stars(dir)*smoothstep(.04,.39,dir.y)*float3(.78,.93,1.);
    return float4(outputColor(color),1);
}
)HLSL";

    static void require(HRESULT hr,const char* op) {
        if (FAILED(hr)) {
            char message[160]{};
            std::snprintf(message,sizeof(message),"Paint %s failed (0x%08X)",op,unsigned(hr));
            throw std::runtime_error(message);
        }
    }
    static Ptr<ID3DBlob> compile(const char* entry,const char* profile) {
        Ptr<ID3DBlob> blob, errors;
        HRESULT hr = D3DCompile(shader_,sizeof(shader_)-1,"QuestDesk.hlsl",nullptr,nullptr,
                     entry,profile,D3DCOMPILE_ENABLE_STRICTNESS|D3DCOMPILE_OPTIMIZATION_LEVEL3,
                     0,blob.GetAddressOf(),errors.GetAddressOf());
        if (FAILED(hr) && errors)
            throw std::runtime_error(std::string("Paint ")+entry+": "+
                static_cast<const char*>(errors->GetBufferPointer()));
        require(hr,entry);
        return blob;
    }
    void render(ID3D11RenderTargetView* dest,ID3D11ShaderResourceView* src,
                int width,int height,ID3D11PixelShader* shader,Params& p) {
        if (!dest || width<=0 || height<=0 || !ctx_ || !shader) return;
        D3D11_RENDER_TARGET_VIEW_DESC desc{};
        dest->GetDesc(&desc);
        p.viewport[0] = float(width);
        p.viewport[1] = float(height);
        p.viewport[2] = (desc.Format == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB ||
                         desc.Format == DXGI_FORMAT_B8G8R8A8_UNORM_SRGB ||
                         desc.Format == DXGI_FORMAT_B8G8R8X8_UNORM_SRGB) ? 1.f : 0.f;
        p.viewport[3] = src ? 0.f : 1.f;
        ctx_->UpdateSubresource(params_.Get(),0,nullptr,&p,0,0);
        const D3D11_VIEWPORT vp{0,0,float(width),float(height),0,1};
        ctx_->RSSetViewports(1,&vp);
        ctx_->RSSetState(raster_.Get());
        ctx_->OMSetRenderTargets(1,&dest,nullptr);
        ctx_->OMSetBlendState(nullptr,nullptr,0xffffffff);
        ctx_->OMSetDepthStencilState(nullptr,0);
        ctx_->IASetInputLayout(nullptr);
        ctx_->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        ctx_->VSSetShader(vs_.Get(),nullptr,0);
        ctx_->GSSetShader(nullptr,nullptr,0);
        ctx_->PSSetShader(shader,nullptr,0);
        ctx_->PSSetConstantBuffers(0,1,params_.GetAddressOf());
        ctx_->PSSetShaderResources(0,1,&src);
        ctx_->PSSetSamplers(0,1,sampler_.GetAddressOf());
        ctx_->Draw(3,0);
        ID3D11ShaderResourceView* none = nullptr;
        ctx_->PSSetShaderResources(0,1,&none);
        ctx_->OMSetRenderTargets(0,nullptr,nullptr);
    }
public:
    void init(ID3D11Device* device) {
        if (!device) throw std::invalid_argument("Paint requires a D3D11 device");
        device->GetImmediateContext(ctx_.ReleaseAndGetAddressOf());
        auto vertex = compile("fullscreen","vs_5_0");
        auto panelPS = compile("drawPanel","ps_5_0");
        auto skyPS = compile("drawSky","ps_5_0");
        require(device->CreateVertexShader(vertex->GetBufferPointer(),vertex->GetBufferSize(),
                nullptr,vs_.ReleaseAndGetAddressOf()),"vertex shader");
        require(device->CreatePixelShader(panelPS->GetBufferPointer(),panelPS->GetBufferSize(),
                nullptr,panel_.ReleaseAndGetAddressOf()),"panel shader");
        require(device->CreatePixelShader(skyPS->GetBufferPointer(),skyPS->GetBufferSize(),
                nullptr,sky_.ReleaseAndGetAddressOf()),"sky shader");
        D3D11_BUFFER_DESC cb{};
        cb.ByteWidth = sizeof(Params);
        cb.Usage = D3D11_USAGE_DEFAULT;
        cb.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
        require(device->CreateBuffer(&cb,nullptr,params_.ReleaseAndGetAddressOf()),"constants");
        D3D11_SAMPLER_DESC sampler{};
        sampler.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
        sampler.AddressU = sampler.AddressV = sampler.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
        sampler.MaxAnisotropy = 1;
        sampler.ComparisonFunc = D3D11_COMPARISON_NEVER;
        sampler.MaxLOD = D3D11_FLOAT32_MAX;
        require(device->CreateSamplerState(&sampler,sampler_.ReleaseAndGetAddressOf()),"sampler");
        D3D11_RASTERIZER_DESC rs{};
        rs.FillMode = D3D11_FILL_SOLID;
        rs.CullMode = D3D11_CULL_NONE;
        rs.DepthClipEnable = TRUE;
        require(device->CreateRasterizerState(&rs,raster_.ReleaseAndGetAddressOf()),"rasterizer");
    }
    void panel(ID3D11RenderTargetView* dest,ID3D11ShaderResourceView* src,
               int width,int height,float u0,float v0,float u1,float v1,int pressed,int grabbed) {
        Params p{};
        p.points[0]=u0; p.points[1]=v0; p.points[2]=u1; p.points[3]=v1;
        for (int hand=0;hand<2;++hand) {
            p.buttons[hand]=(pressed & (1<<hand)) ? 1.f : 0.f;
            p.buttons[hand+2]=(grabbed & (1<<hand)) ? 1.f : 0.f;
        }
        render(dest,src,width,height,panel_.Get(),p);
    }
    void sky(ID3D11RenderTargetView* dest,int width,int height,
             XrQuaternionf orientation,XrFovf fov) {
        Params p{};
        p.rotation[0]=orientation.x; p.rotation[1]=orientation.y;
        p.rotation[2]=orientation.z; p.rotation[3]=orientation.w;
        p.tangents[0]=std::tan(fov.angleLeft);
        p.tangents[1]=std::tan(fov.angleRight);
        p.tangents[2]=std::tan(fov.angleUp);
        p.tangents[3]=std::tan(fov.angleDown);
        render(dest,nullptr,width,height,sky_.Get(),p);
    }
};
