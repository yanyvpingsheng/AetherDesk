#include "../Spatial.h"
#include "../Paint.h"
#include <cstdint>
#include <vector>
#include <iostream>
#include <limits>
#include <algorithm>
std::ofstream events;
using Frame=std::vector<uint32_t>;
constexpr unsigned W=512,H=512;
constexpr uint32_t red=0xff0000ffu, green=0xff00ff00u;
int asserts=0;
static void must(bool ok,const char* why){++asserts;if(!ok)throw std::runtime_error(why);}
struct Test {
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> ctx;
    ComPtr<ID3D11Texture2D> target,readback;
    ComPtr<ID3D11RenderTargetView> screen;
    ComPtr<ID3D11ShaderResourceView> a,b,grad;
    Spatial drawing;
    Paint room;
    XrView v{XR_TYPE_VIEW};
    ComPtr<ID3D11ShaderResourceView> image(uint32_t color){
        Frame src(W*H,color);
        if(!color)for(UINT y=0;y<H;++y)for(UINT x=0;x<W;++x)
            src[x+y*W]=0xff000000u|((y*255u/(H-1))<<8)|((x*255u)/(W-1));
        D3D11_TEXTURE2D_DESC d{};
        d.Width=W;d.Height=H;d.MipLevels=d.ArraySize=d.SampleDesc.Count=1;
        d.Format=DXGI_FORMAT_R8G8B8A8_UNORM;d.BindFlags=D3D11_BIND_SHADER_RESOURCE;
        D3D11_SUBRESOURCE_DATA initial{src.data(),W*4,0};
        ComPtr<ID3D11Texture2D> texture;
        checkhr(device->CreateTexture2D(&d,&initial,&texture),"test source");
        ComPtr<ID3D11ShaderResourceView> result;
        checkhr(device->CreateShaderResourceView(texture.Get(),nullptr,&result),"test SRV");
        return result;
    }
    void begin(bool srgb){
        D3D11_TEXTURE2D_DESC d{};
        d.Width=W;d.Height=H;d.MipLevels=d.ArraySize=d.SampleDesc.Count=1;
        d.Format=srgb?DXGI_FORMAT_R8G8B8A8_UNORM_SRGB:DXGI_FORMAT_R8G8B8A8_UNORM;
        d.BindFlags=D3D11_BIND_RENDER_TARGET;
        checkhr(device->CreateTexture2D(&d,nullptr,target.ReleaseAndGetAddressOf()),"test target");
        checkhr(device->CreateRenderTargetView(target.Get(),nullptr,screen.ReleaseAndGetAddressOf()),"test RTV");
        d.Usage=D3D11_USAGE_STAGING;d.BindFlags=0;d.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
        checkhr(device->CreateTexture2D(&d,nullptr,readback.ReleaseAndGetAddressOf()),"test readback");
        v.pose={IQ,{}};v.fov={-PI/4,PI/4,PI/4,-PI/4};
    }
    Test(){
        auto driver=D3D_DRIVER_TYPE_HARDWARE;
        if(FAILED(D3D11CreateDevice(nullptr,driver,nullptr,D3D11_CREATE_DEVICE_BGRA_SUPPORT,nullptr,0,D3D11_SDK_VERSION,&device,nullptr,&ctx))){
            driver=D3D_DRIVER_TYPE_WARP;
            checkhr(D3D11CreateDevice(nullptr,driver,nullptr,D3D11_CREATE_DEVICE_BGRA_SUPPORT,nullptr,0,D3D11_SDK_VERSION,&device,nullptr,&ctx),"test D3D");
        }
        std::cout<<(driver==D3D_DRIVER_TYPE_HARDWARE?"D3D11 hardware":"WARP")<<std::endl;
        room.init(device.Get());drawing.init(device.Get());a=image(red);b=image(green);grad=image(0);
    }
    Frame capture(){
        ctx->CopyResource(readback.Get(),target.Get());
        D3D11_MAPPED_SUBRESOURCE m{};checkhr(ctx->Map(readback.Get(),0,D3D11_MAP_READ,0,&m),"test map");
        Frame result(W*H);
        for(UINT y=0;y<H;++y)std::memcpy(&result[y*W],static_cast<unsigned char*>(m.pData)+y*m.RowPitch,W*4);
        ctx->Unmap(readback.Get(),0);return result;
    }
    void draw(ID3D11ShaderResourceView* src,Board p){drawing.draw(src,p,W,H,-1,-1,-1,-1,0,0);}
    void background(){
        room.sky(screen.Get(),W,H,v.pose.orientation,v.fov);
        drawing.begin(screen.Get(),W,H,v);
    }
    Frame render(Board p,Board q,bool reverse){
        background();
        if(reverse){draw(b.Get(),q);draw(a.Get(),p);}
        else {draw(a.Get(),p);draw(b.Get(),q);}
        drawing.end();
        return capture();
    }
    Pose ray(UINT x,UINT y){
        auto& f=v.fov;
        float u=(x+.5f)/W,t=(y+.5f)/H;
        V dir{(1-u)*std::tan(f.angleLeft)+u*std::tan(f.angleRight),
            (1-t)*std::tan(f.angleUp)+t*std::tan(f.angleDown),-1};
        return {facing(rot(v.pose.orientation,dir)),v.pose.position};
    }
    void test(){
        Board nearPlane{{IQ,{0,0,-1}},1,1}, farPlane{{IQ,{0,0,-2}},3,3};
        auto f1=render(nearPlane,farPlane,false);
        auto f2=render(nearPlane,farPlane,true);
        must(f1==f2,"order changed simple occlusion");
        must(f1[256+256*W]==red,"near plane did not occlude");
        must(f1[95+256*W]==green,"occluded far edge lost");
        must(f1[128+128*W]==green,"rounded corner wrote depth");
        must(render(farPlane,nearPlane,false)[256+256*W]==green,"depth not cleared next eye");
        for(float z:{-.01f,1.f,-65.f}){
            Board p{{IQ,{0,0,z}},120,120};
            must(render(p,farPlane,false)[256+256*W]==green,"invalid clip depth");
        }
        Board p{{yaw(.61f),{.016f,0,-1.52f}},2.42f,1.7f};
        Board q{{yaw(-.48f),{-.01f,.05f,-1.41f}},2.53f,1.9f};
        auto cross=render(p,q,false);
        must(cross==render(p,q,true),"intersecting planes changed by order");
        must(cross[174+256*W]==red&&cross[322+256*W]==green,"intersection did not flip depth");
        Board slice{{yaw(1.3f),{-.12f,0,-.38f}},2,2};
        auto clipped=render(slice,farPlane,false);
        must(clipped==render(slice,farPlane,true),"near clip ordering");
        must(std::count(clipped.begin(),clipped.end(),red)>1000,"straddling triangle invisible");
        int matches=0;
        for(int side:{-1,1}){
            v.pose={mul(yaw(.13f),pitch(-.117f)),{.033f*side,.058f,-.118f}};
            v.fov={-.78f+.08f*side,.74f+.08f*side,.70f,-.95f};
            auto out=render(p,q,false);auto alt=render(p,q,true);
            background();draw(grad.Get(),p);drawing.end();
            auto uv=capture();
            for(UINT y=0;y<H;y+=3)for(UINT x=0;x<W;x+=3){
                auto r=ray(x,y);
                Hit hp=p.pick(r,0),hq=q.pick(r,1);
                auto in=[](Hit h){return h.valid()&&h.u>.055f&&h.u<.945f&&h.v>.055f&&h.v<.945f;};
                if(in(hp)){
                    auto pixel=uv[x+y*W];
                    must(std::abs(float(pixel&255)-hp.u*255)<2,"perspective U");
                    must(std::abs(float((pixel>>8)&255)-hp.v*255)<2,"perspective V");
                }
                if(in(hp)&&in(hq)&&std::abs(hp.t-hq.t)>.001f){
                    auto pixel=out[x+y*W];
                    must(pixel==alt[x+y*W],"stereo order dependence");
                    must(pixel==(hp.t<hq.t?red:green),"wrong stereo depth");
                    ++matches;
                }
            }
        }
        must(matches>3000,"not enough intersection coverage");
        std::cout<<matches<<" stereo pixel comparisons matched analytic eye rays"<<std::endl;
    }
};
int main(){
    try{
        Test t;
        for(bool srgb:{false,true}){t.begin(srgb);t.test();}
        std::cout<<asserts<<" checks passed (UNORM and sRGB)"<<std::endl;
        return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<" check #"<<asserts<<std::endl;return 1;}
}
