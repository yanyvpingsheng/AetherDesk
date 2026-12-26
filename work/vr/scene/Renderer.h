#pragma once
#include "Types.h"
#include "ShaderScene.h"
#include <d3d11.h>
#include <d3dcompiler.h>
#include <wrl/client.h>
#include <mutex>
#include <stdexcept>
#include <cstring>
#include <climits>
#pragma comment(lib,"d3dcompiler.lib")

namespace qscene {
class Renderer {
    template<class T> using Ptr=Microsoft::WRL::ComPtr<T>;
    using Bytes=std::vector<unsigned char>;
    struct Constants {
        Q orientation;
        float eye[4],lens[4],vp[4];
        unsigned mode[4];
        Look look;
        float shadow[4];
    };
    static_assert(sizeof(Constants)==144 && sizeof(Vertex)==40,"Shader ABI mismatch");
    Ptr<ID3D11Device> gpu;
    struct Geometry {
        Ptr<ID3D11Buffer> vertices;
        Ptr<ID3D11DepthStencilView> shadowDepth;
        Ptr<ID3D11ShaderResourceView> shadowMap;
        UINT count=0,revision=0;
        unsigned size=1;
        float radius=1;
    } model;
    unsigned shadowRevision=0;
    int shadowSky=-1;
    struct Material {Look look;Ptr<ID3D11ShaderResourceView> albedo;} surface;
    std::mutex change;
    Ptr<ID3D11Buffer> params;
    Ptr<ID3D11VertexShader> skyVS,buildingVS,reflectionVS,dropsVS,shadowVS;
    Ptr<ID3D11PixelShader> skyPS,buildingPS,reflectionPS,dropsPS,glarePS,finishPS;
    Ptr<ID3D11InputLayout> layout;
    Ptr<ID3D11ShaderResourceView> noise,ridge;
    Ptr<ID3D11SamplerState> repeat,edge,filter,compare;
    Ptr<ID3D11DepthStencilState> opaque,transparent;
    Ptr<ID3D11RasterizerState> raster;
    Ptr<ID3D11BlendState> translucent;
    struct Targets {
        int w=0,h=0;
        Ptr<ID3D11DepthStencilView> z;
        Ptr<ID3D11RenderTargetView> rt;
        Ptr<ID3D11ShaderResourceView> image,depth;
    } full,lake,bloom;
    static void check(HRESULT hr,const char* label){
        if(FAILED(hr))throw std::runtime_error(std::string("Scene ")+label+" "+std::to_string(hr));
    }
    static Bytes compile(const char* entry,const char* profile){
        Ptr<ID3DBlob> blob,error;
        HRESULT hr=D3DCompile(backdropCode,sizeof(backdropCode)-1,"Scene.hlsl",nullptr,nullptr,entry,profile,
                 D3DCOMPILE_OPTIMIZATION_LEVEL3|D3DCOMPILE_ENABLE_STRICTNESS,0,&blob,&error);
        if(FAILED(hr)&&error)throw std::runtime_error(std::string(entry)+" "+static_cast<const char*>(error->GetBufferPointer()));
        check(hr,entry);
        auto p=static_cast<const unsigned char*>(blob->GetBufferPointer());
        return Bytes(p,p+blob->GetBufferSize());
    }
    void shaders(){
        // Thread-safe per-module cache of plain bytecode, never COM objects.
        static const Bytes sv=compile("skyVS","vs_5_0"),sp=compile("skyPS","ps_5_0"),
            bv=compile("buildingVS","vs_5_0"),bp=compile("buildingPS","ps_5_0"),
            rv=compile("reflectionVS","vs_5_0"),rp=compile("reflectionPS","ps_5_0"),
            dv=compile("dropsVS","vs_5_0"),dp=compile("dropsPS","ps_5_0"),depth=compile("shadowVS","vs_5_0");
        auto vs=[&](const Bytes& b,Ptr<ID3D11VertexShader>& out){
            check(gpu->CreateVertexShader(b.data(),b.size(),nullptr,&out),"vertex shader");
        };
        auto ps=[&](const Bytes& b,Ptr<ID3D11PixelShader>& out){
            check(gpu->CreatePixelShader(b.data(),b.size(),nullptr,&out),"pixel shader");
        };
        vs(sv,skyVS);ps(sp,skyPS);vs(bv,buildingVS);ps(bp,buildingPS);
        vs(rv,reflectionVS);ps(rp,reflectionPS);vs(dv,dropsVS);ps(dp,dropsPS);
        vs(depth,shadowVS);
        static const Bytes gp=compile("glarePS","ps_5_0"),fp=compile("finishPS","ps_5_0");
        ps(gp,glarePS);ps(fp,finishPS);
        D3D11_INPUT_ELEMENT_DESC elements[]={
            {"POSITION",0,DXGI_FORMAT_R32G32B32_FLOAT,0,0,D3D11_INPUT_PER_VERTEX_DATA,0},
            {"NORMAL",0,DXGI_FORMAT_R32G32B32_FLOAT,0,12,D3D11_INPUT_PER_VERTEX_DATA,0},
            {"COLOR",0,DXGI_FORMAT_R32G32B32_FLOAT,0,24,D3D11_INPUT_PER_VERTEX_DATA,0},
            {"TEXCOORD",0,DXGI_FORMAT_R32_FLOAT,0,36,D3D11_INPUT_PER_VERTEX_DATA,0}};
        check(gpu->CreateInputLayout(elements,4,bv.data(),bv.size(),&layout),"vertex layout");
    }
    static uint32_t hash(uint32_t i){
        i^=i>>16;i*=0x7feb352d;i^=i>>15;i*=0x846ca68b;i^=i>>16;return i;
    }
    static float ring(float u,int cells,unsigned seed){
        auto value=[&](int i){return float(hash(seed+unsigned(i%cells))>>8)*(1.f/16777216.f);};
        float x=u*cells;int i=int(x);
        float t=x-i;t=t*t*(3-2*t);
        return (1-t)*value(i)+t*value(i+1);
    }
    void patterns(){
        auto make=[&](UINT w,UINT h,DXGI_FORMAT fmt,const void* src,UINT stride,Ptr<ID3D11ShaderResourceView>& target){
            D3D11_TEXTURE2D_DESC td{};td.Width=w;td.Height=h;td.Format=fmt;
            td.MipLevels=td.ArraySize=td.SampleDesc.Count=1;
            td.BindFlags=D3D11_BIND_SHADER_RESOURCE;td.Usage=D3D11_USAGE_IMMUTABLE;
            D3D11_SUBRESOURCE_DATA data{src,stride,0};
            Ptr<ID3D11Texture2D> t;check(gpu->CreateTexture2D(&td,&data,&t),"pattern");
            check(gpu->CreateShaderResourceView(t.Get(),nullptr,&target),"pattern SRV");
        };
        std::vector<uint32_t> pixels(256*256);
        for(unsigned i=0;i<pixels.size();++i)pixels[i]=hash(i+821);
        make(256,256,DXGI_FORMAT_R8G8B8A8_UNORM,pixels.data(),1024,noise);
        constexpr unsigned count=4096;
        std::vector<uint16_t> ridgePixels(count*4);
        for(unsigned i=0;i<count;++i){
            float u=float(i)/float(count);
            for(int layer=0;layer<3;++layer){
                float v=0,weight=.53f;
                for(int octave=0;octave<8;++octave){
                    unsigned seed=hash(unsigned(layer*17+octave));
                    v+=weight*ring(u,(9+layer*3)<<octave,seed);
                    weight*=.53f;
                }
                float h=layer==0?.128f+.97f*v:layer==1?.053f+.547f*v:.026f+.266f*v;
                ridgePixels[4*i+layer]=uint16_t(std::clamp(h,0.f,1.f)*65535.f);
            }
            ridgePixels[4*i+3]=uint16_t(65535.f*ring(u,382,1475));
        }
        make(count,1,DXGI_FORMAT_R16G16B16A16_UNORM,ridgePixels.data(),count*8,ridge);
    }
    void targets(Targets& old,int w,int h,bool reflection){
        if(w==old.w&&h==old.h)return;
        Targets next;next.w=w;next.h=h;
        D3D11_TEXTURE2D_DESC td{};td.Width=w;td.Height=h;
        td.ArraySize=td.MipLevels=td.SampleDesc.Count=1;td.Format=DXGI_FORMAT_R32_TYPELESS;
        Ptr<ID3D11Texture2D> t;
        if(&old!=&bloom){
            td.BindFlags=D3D11_BIND_DEPTH_STENCIL|D3D11_BIND_SHADER_RESOURCE;
            check(gpu->CreateTexture2D(&td,nullptr,&t),"depth image");
            D3D11_DEPTH_STENCIL_VIEW_DESC z{};z.ViewDimension=D3D11_DSV_DIMENSION_TEXTURE2D;
            z.Format=DXGI_FORMAT_D32_FLOAT;
            check(gpu->CreateDepthStencilView(t.Get(),&z,&next.z),"depth view");
            if(!reflection){
                D3D11_SHADER_RESOURCE_VIEW_DESC view{};
                view.Format=DXGI_FORMAT_R32_FLOAT;view.ViewDimension=D3D11_SRV_DIMENSION_TEXTURE2D;
                view.Texture2D.MipLevels=1;
                check(gpu->CreateShaderResourceView(t.Get(),&view,&next.depth),"readable depth");
            }
        }
        td.Format=DXGI_FORMAT_R8G8B8A8_UNORM;
        td.BindFlags=D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE;
        check(gpu->CreateTexture2D(&td,nullptr,&t),"scene color");
        check(gpu->CreateRenderTargetView(t.Get(),nullptr,&next.rt),"scene target");
        check(gpu->CreateShaderResourceView(t.Get(),nullptr,&next.image),"scene SRV");
        old=std::move(next);
    }
public:
    void init(ID3D11Device* device){
        if(!device)throw std::invalid_argument("Scene has no device");
        gpu=device;shaders();patterns();
        D3D11_BUFFER_DESC buf{};buf.ByteWidth=sizeof(Constants);buf.Usage=D3D11_USAGE_DYNAMIC;
        buf.BindFlags=D3D11_BIND_CONSTANT_BUFFER;buf.CPUAccessFlags=D3D11_CPU_ACCESS_WRITE;
        check(gpu->CreateBuffer(&buf,nullptr,&params),"view constants");
        D3D11_SAMPLER_DESC s{};s.Filter=D3D11_FILTER_MIN_MAG_MIP_LINEAR;s.MaxAnisotropy=1;
        s.AddressU=s.AddressV=s.AddressW=D3D11_TEXTURE_ADDRESS_WRAP;s.ComparisonFunc=D3D11_COMPARISON_NEVER;
        check(gpu->CreateSamplerState(&s,&repeat),"noise sampler");
        s.AddressU=s.AddressV=s.AddressW=D3D11_TEXTURE_ADDRESS_CLAMP;
        check(gpu->CreateSamplerState(&s,&edge),"reflection sampler");
        s.AddressU=s.AddressV=s.AddressW=D3D11_TEXTURE_ADDRESS_WRAP;
        s.MaxAnisotropy=8;s.Filter=D3D11_FILTER_ANISOTROPIC;s.MaxLOD=D3D11_FLOAT32_MAX;
        check(gpu->CreateSamplerState(&s,&filter),"texture sampler");
        s.Filter=D3D11_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT;s.MaxAnisotropy=1;
        s.AddressU=s.AddressV=s.AddressW=D3D11_TEXTURE_ADDRESS_CLAMP;
        s.ComparisonFunc=D3D11_COMPARISON_GREATER_EQUAL;
        check(gpu->CreateSamplerState(&s,&compare),"sun depth sampler");
        D3D11_DEPTH_STENCIL_DESC ds{};ds.DepthEnable=TRUE;
        ds.DepthWriteMask=D3D11_DEPTH_WRITE_MASK_ALL;ds.DepthFunc=D3D11_COMPARISON_GREATER;
        check(gpu->CreateDepthStencilState(&ds,&opaque),"opaque depth");
        ds.DepthWriteMask=D3D11_DEPTH_WRITE_MASK_ZERO;
        check(gpu->CreateDepthStencilState(&ds,&transparent),"particle depth");
        D3D11_RASTERIZER_DESC rs{};rs.CullMode=D3D11_CULL_NONE;
        rs.FillMode=D3D11_FILL_SOLID;rs.DepthClipEnable=TRUE;
        check(gpu->CreateRasterizerState(&rs,&raster),"raster");
        D3D11_BLEND_DESC blend{};auto& b=blend.RenderTarget[0];
        b.BlendEnable=TRUE;b.SrcBlend=D3D11_BLEND_SRC_ALPHA;b.DestBlend=D3D11_BLEND_INV_SRC_ALPHA;
        b.BlendOp=b.BlendOpAlpha=D3D11_BLEND_OP_ADD;b.SrcBlendAlpha=D3D11_BLEND_ONE;b.DestBlendAlpha=D3D11_BLEND_ZERO;
        b.RenderTargetWriteMask=D3D11_COLOR_WRITE_ENABLE_RED|D3D11_COLOR_WRITE_ENABLE_GREEN|D3D11_COLOR_WRITE_ENABLE_BLUE;
        check(gpu->CreateBlendState(&blend,&translucent),"particle blending");
    }
    void material(const Look& look,const std::vector<unsigned char>& rgba,unsigned width,unsigned height){
        Material next;next.look=look;
        if(width||height||!rgba.empty()){
            if(!gpu||!width||!height||width>16384||height>16384||rgba.size()!=size_t(width)*height*4)
                throw std::invalid_argument("Scene material size");
            // Device-only creation on the loading worker. Build all mips here
            // rather than requesting GenerateMips on the frame context.
            std::vector<Bytes> levels;
            std::vector<D3D11_SUBRESOURCE_DATA> mips{{rgba.data(),width*4,0}};
            UINT w=width,h=height;
            while(w>1||h>1){
                UINT nw=(std::max)(1u,w/2),nh=(std::max)(1u,h/2);
                auto src=static_cast<const unsigned char*>(mips.back().pSysMem);
                levels.emplace_back(size_t(nw)*nh*4);auto dst=levels.back().data();
                for(UINT y=0;y<nh;++y)for(UINT x=0;x<nw;++x){
                    unsigned sum[4]{},samples=0;
                    for(UINT j=2*y;j<(y+1==nh?h:y*2+2);++j)
                        for(UINT i=2*x;i<(x+1==nw?w:x*2+2);++i){
                            for(int ch=0;ch<4;++ch)sum[ch]+=src[(j*w+i)*4+ch];
                            ++samples;
                        }
                    for(int ch=0;ch<4;++ch)dst[(y*nw+x)*4+ch]=static_cast<unsigned char>((sum[ch]+samples/2)/samples);
                }
                w=nw;h=nh;mips.push_back({dst,w*4,0});
            }
            D3D11_TEXTURE2D_DESC td{};td.Width=width;td.Height=height;td.MipLevels=UINT(mips.size());
            td.ArraySize=td.SampleDesc.Count=1;td.Format=DXGI_FORMAT_R8G8B8A8_UNORM;
            td.BindFlags=D3D11_BIND_SHADER_RESOURCE;td.Usage=D3D11_USAGE_IMMUTABLE;
            Ptr<ID3D11Texture2D> t;check(gpu->CreateTexture2D(&td,mips.data(),&t),"material");
            check(gpu->CreateShaderResourceView(t.Get(),nullptr,&next.albedo),"material SRV");
        }else next.look.texture=0;
        std::lock_guard<std::mutex> guard(change);std::swap(surface,next);
    }
    void upload(const Mesh& triangles){
        Geometry next;
        if(!triangles.empty()){
            if(!gpu||triangles.size()%3||triangles.size()>UINT_MAX/sizeof(Vertex))throw std::invalid_argument("Scene mesh size");
            next.count=UINT(triangles.size());
            D3D11_BUFFER_DESC b{};b.ByteWidth=next.count*sizeof(Vertex);b.Usage=D3D11_USAGE_IMMUTABLE;
            b.BindFlags=D3D11_BIND_VERTEX_BUFFER;
            D3D11_SUBRESOURCE_DATA src{triangles.data(),0,0};
            check(gpu->CreateBuffer(&b,&src,&next.vertices),"mesh buffer");
            float extent=1;
            for(auto& v:triangles)extent=(std::max)(extent,dot(v.p,v.p));
            next.radius=std::sqrt(extent)*1.015f;
            next.size=next.radius>24?2048:1024;
            D3D11_TEXTURE2D_DESC td{};td.Width=td.Height=next.size;
            td.ArraySize=td.SampleDesc.Count=td.MipLevels=1;td.Format=DXGI_FORMAT_R16_TYPELESS;
            td.BindFlags=D3D11_BIND_DEPTH_STENCIL|D3D11_BIND_SHADER_RESOURCE;
            Ptr<ID3D11Texture2D> t;check(gpu->CreateTexture2D(&td,nullptr,&t),"sun depth");
            D3D11_DEPTH_STENCIL_VIEW_DESC dsv{};dsv.Format=DXGI_FORMAT_D16_UNORM;
            dsv.ViewDimension=D3D11_DSV_DIMENSION_TEXTURE2D;
            check(gpu->CreateDepthStencilView(t.Get(),&dsv,&next.shadowDepth),"sun depth DSV");
            D3D11_SHADER_RESOURCE_VIEW_DESC srv{};srv.Format=DXGI_FORMAT_R16_UNORM;
            srv.ViewDimension=D3D11_SRV_DIMENSION_TEXTURE2D;srv.Texture2D.MipLevels=1;
            check(gpu->CreateShaderResourceView(t.Get(),&srv,&next.shadowMap),"sun depth SRV");
        }
        // Publish a complete immutable buffer. No device-context calls or GPU
        // creation while holding the lock shared with the eye thread.
        std::lock_guard<std::mutex> guard(change);next.revision=model.revision+1;std::swap(model,next);
    }
    void draw(ID3D11RenderTargetView* rt,int w,int h,const XrView& view,const Options& opt,float seconds){
        if(!rt||w<1||h<1||!gpu)return;
        Geometry mesh;Material mat;
        {std::lock_guard<std::mutex> guard(change);if(opt.city||opt.model)mesh=model;mat=surface;}
        const auto place=theme(opt);
        const bool sky=opt.sky!=0,rain=opt.weather!=0&&!indoor(place),
                   reflect=sky&&mesh.count&&(place==Theme::Lane||place==Theme::Festival||place==Theme::Forest||place==Theme::Resort||place==Theme::Station);
        const bool petals=sky&&!rain&&(place==Theme::Lane||place==Theme::Festival)&&mesh.count;
        if(!sky&&!rain&&!mesh.count)return;
        const auto& f=view.fov;
        float l=std::tan(f.angleLeft),r=std::tan(f.angleRight),d=std::tan(f.angleDown),u=std::tan(f.angleUp);
        if(!(r>l&&u>d))return;
        const bool finish=sky&&opt.city&&mesh.count;
        if(mesh.count)targets(full,w,h,false);
        if(finish)targets(bloom,(w+3)/4,(h+3)/4,true);
        auto target=finish?full.rt.Get():rt;
        if(reflect)targets(lake,(w+3)/4,(h+3)/4,true);
        Ptr<ID3D11DeviceContext> c;gpu->GetImmediateContext(&c);
        D3D11_RENDER_TARGET_VIEW_DESC fmt{};rt->GetDesc(&fmt);
        bool srgb=fmt.Format==DXGI_FORMAT_B8G8R8A8_UNORM_SRGB||fmt.Format==DXGI_FORMAT_R8G8B8A8_UNORM_SRGB||
                  fmt.Format==DXGI_FORMAT_B8G8R8X8_UNORM_SRGB;
        auto p=view.pose.position;
        Constants k{view.pose.orientation,{p.x,p.y,p.z,seconds},{2/(r-l),2/(u-d),-(r+l)/(r-l),-(u+d)/(u-d)},
                    {1.f/w,1.f/h,srgb&&!finish?1.f:0.f,float(hash(opt.seed)>>8)/16777216.f},
                    {unsigned(opt.sky),rain?unsigned(opt.weather):0u,unsigned(place),variation(opt)},mat.look,
                    {1.f/mesh.radius,2.f*mesh.radius/float(mesh.size),srgb?1.f:0.f,0}};
        D3D11_MAPPED_SUBRESOURCE map{};
        check(c->Map(params.Get(),0,D3D11_MAP_WRITE_DISCARD,0,&map),"constants map");
        std::memcpy(map.pData,&k,sizeof(k));c->Unmap(params.Get(),0);
        c->VSSetConstantBuffers(0,1,params.GetAddressOf());c->PSSetConstantBuffers(0,1,params.GetAddressOf());
        c->RSSetState(raster.Get());c->GSSetShader(nullptr,nullptr,0);
        c->OMSetBlendState(nullptr,nullptr,~0u);
        auto viewport=[&](int x,int y){
            const D3D11_VIEWPORT vp{0,0,float(x),float(y),0,1};c->RSSetViewports(1,&vp);
        };
        auto shadersFor=[&](ID3D11VertexShader* vs,ID3D11PixelShader* ps){
            c->VSSetShader(vs,nullptr,0);c->PSSetShader(ps,nullptr,0);
        };
        if(mesh.count){
            UINT stride=sizeof(Vertex),offset=0;
            c->IASetVertexBuffers(0,1,mesh.vertices.GetAddressOf(),&stride,&offset);
            c->PSSetShaderResources(3,1,mat.albedo.GetAddressOf());c->PSSetSamplers(2,1,filter.GetAddressOf());
        }
        c->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        if(sky&&mesh.count){
            // Static direct-light visibility is shared by both eyes and all
            // subsequent frames until a new mesh or sun position is supplied.
            if(shadowSky!=opt.sky||shadowRevision!=mesh.revision){
                viewport(mesh.size,mesh.size);
                c->ClearDepthStencilView(mesh.shadowDepth.Get(),D3D11_CLEAR_DEPTH,0,0);
                c->OMSetRenderTargets(0,nullptr,mesh.shadowDepth.Get());
                c->OMSetDepthStencilState(opaque.Get(),0);c->IASetInputLayout(layout.Get());
                shadersFor(shadowVS.Get(),nullptr);c->Draw(mesh.count,0);
                c->OMSetRenderTargets(0,nullptr,nullptr);
                shadowSky=opt.sky;shadowRevision=mesh.revision;
            }
            c->PSSetShaderResources(4,1,mesh.shadowMap.GetAddressOf());c->PSSetSamplers(3,1,compare.GetAddressOf());
        }
        c->PSSetShaderResources(0,1,noise.GetAddressOf());
        c->PSSetSamplers(0,1,repeat.GetAddressOf());
        if(reflect){
            // One sixteenth of the main image. Ripples conceal low-resolution
            // edges while the mirrored geometry respects each eye's parallax.
            viewport(lake.w,lake.h);
            const float blank[4]{};
            c->ClearRenderTargetView(lake.rt.Get(),blank);c->ClearDepthStencilView(lake.z.Get(),D3D11_CLEAR_DEPTH,0,0);
            c->OMSetRenderTargets(1,lake.rt.GetAddressOf(),lake.z.Get());
            c->OMSetDepthStencilState(opaque.Get(),0);c->IASetInputLayout(layout.Get());
            shadersFor(reflectionVS.Get(),reflectionPS.Get());c->Draw(mesh.count,0);
        }
        viewport(w,h);
        if(sky){
            c->OMSetRenderTargets(1,&target,nullptr);
            ID3D11ShaderResourceView* images[]={noise.Get(),ridge.Get(),reflect?lake.image.Get():nullptr};
            ID3D11SamplerState* samplers[]={repeat.Get(),edge.Get()};
            c->PSSetShaderResources(0,3,images);c->PSSetSamplers(0,2,samplers);
            c->IASetInputLayout(nullptr);shadersFor(skyVS.Get(),skyPS.Get());c->Draw(3,0);

        }
        if(mesh.count){
            c->ClearDepthStencilView(full.z.Get(),D3D11_CLEAR_DEPTH,0,0);
            c->OMSetRenderTargets(1,&target,full.z.Get());c->OMSetDepthStencilState(opaque.Get(),0);
            c->IASetInputLayout(layout.Get());shadersFor(buildingVS.Get(),buildingPS.Get());c->Draw(mesh.count,0);
            UINT zero=0;ID3D11Buffer* empty=nullptr;c->IASetVertexBuffers(0,1,&empty,&zero,&zero);
            ID3D11ShaderResourceView* clear[2]{};c->PSSetShaderResources(3,2,clear);
        }
        ID3D11ShaderResourceView* none[3]{};c->PSSetShaderResources(0,3,none);
        if(rain||petals){
            if(!mesh.count)c->OMSetRenderTargets(1,&target,nullptr);
            c->OMSetDepthStencilState(transparent.Get(),0);c->OMSetBlendState(translucent.Get(),nullptr,~0u);
            c->IASetInputLayout(nullptr);c->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
            shadersFor(dropsVS.Get(),dropsPS.Get());c->DrawInstanced(4,petals?325:opt.weather==1?5900:3100,0,0);
            c->OMSetBlendState(nullptr,nullptr,~0u);
        }
        if(finish){
            // Resolve only the environment. Text, cursor, camera and desktop
            // pixels are composed later by the host and retain their contrast.
            c->OMSetBlendState(nullptr,nullptr,~0u);c->OMSetDepthStencilState(nullptr,0);
            c->IASetInputLayout(nullptr);c->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
            viewport(bloom.w,bloom.h);
            c->OMSetRenderTargets(1,bloom.rt.GetAddressOf(),nullptr);
            ID3D11ShaderResourceView* inputs[]={full.image.Get(),full.depth.Get()};
            c->PSSetShaderResources(5,2,inputs);
            shadersFor(skyVS.Get(),glarePS.Get());c->Draw(3,0);
            viewport(w,h);
            c->OMSetRenderTargets(1,&rt,nullptr);
            c->PSSetShaderResources(7,1,bloom.image.GetAddressOf());
            shadersFor(skyVS.Get(),finishPS.Get());c->Draw(3,0);
            c->PSSetShaderResources(5,3,none);
        }
        c->OMSetRenderTargets(0,nullptr,nullptr);c->OMSetDepthStencilState(nullptr,0);
    }
};
}
