#pragma once
#include <windows.h>
#include <d3d11.h>
#include <wrl/client.h>
#include <objidl.h>
#include <algorithm>
#include <chrono>
#include <cstring>
#include <cwchar>
#include <filesystem>
#include <future>
#include <memory>
#include <string>
#ifdef NOMINMAX
namespace Gdiplus { using std::min; using std::max; }
#endif
#include <gdiplus.h>

// Only request() and poll() touch the D3D context. A single pending capture
// bounds GPU and CPU memory and lets the source be released after request().
class Snap {
    using Path=std::filesystem::path;
    using Pixels=std::unique_ptr<unsigned char[]>;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> staging_;
    std::future<std::wstring> writer_;
    Path directory_;
    std::wstring stem_,error_;
    UINT width_=0,height_=0;
    bool rgba_=false;
    ULONGLONG started_=0;

    static std::wstring stem(const std::wstring& label){
        SYSTEMTIME t{};GetLocalTime(&t);
        wchar_t buf[48]{};
        swprintf_s(buf,L"%04u-%02u-%02u_%02u-%02u-%02u-%03u_",t.wYear,t.wMonth,t.wDay,
                   t.wHour,t.wMinute,t.wSecond,t.wMilliseconds);
        auto s=label.substr(0,72);
        for(auto& c:s)if(c<32||std::wcschr(L"<>:\"/\\|?*",c))c=L'_';
        while(!s.empty()&&(s.back()==L' '||s.back()==L'.'||IS_HIGH_SURROGATE(s.back())))s.pop_back();
        return buf+(s.empty()?std::wstring(L"截图"):s);
    }
    static std::wstring encode(Path dir,std::wstring name,Pixels px,UINT w,UINT h,bool rgba){
        // Both the sRGB eye RTV and the regular BGRA sources already contain
        // display-encoded bytes. Alpha in a desktop capture can be undefined.
        for(size_t i=0;i<size_t(w)*h*4;i+=4){
            if(rgba)std::swap(px[i],px[i+2]);
            px[i+3]=255;
        }
        std::error_code ec;
        std::filesystem::create_directories(dir,ec);
        if(ec)return L"截图失败，无法创建保存目录";
        // Publish only complete files. Never overwrite a same-name capture.
        struct Temp {
            wchar_t path[MAX_PATH+1]{};
            ~Temp(){if(*path)DeleteFileW(path);}
        } temp;
        if(!GetTempFileNameW(dir.c_str(),L"qds",0,temp.path)){
            temp.path[0]=0;return L"截图失败，无法写入保存目录";
        }
        {
            Gdiplus::Bitmap bmp(int(w),int(h),int(w*4),PixelFormat32bppARGB,px.get());
            const CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
            if(bmp.GetLastStatus()!=Gdiplus::Ok||bmp.Save(temp.path,&png,nullptr)!=Gdiplus::Ok)
                return L"截图失败，无法保存 PNG";
        }
        for(int n=0;n<100;++n){
            auto file=name+(n?L"_"+std::to_wstring(n):std::wstring())+L".png";
            if(MoveFileW(temp.path,(dir/file).c_str())){temp.path[0]=0;return file;}
            auto e=GetLastError();
            if(e!=ERROR_ALREADY_EXISTS&&e!=ERROR_FILE_EXISTS)break;
        }
        return L"截图失败，无法写入文件";
    }
    bool fail(const wchar_t* reason){staging_.Reset();error_=reason;return false;}
public:
    Snap()=default;
    Snap(const Snap&)=delete;
    Snap& operator=(const Snap&)=delete;
    ~Snap(){if(writer_.valid())writer_.wait();}
    bool busy()const{return staging_||writer_.valid()||!error_.empty();}
    bool request(ID3D11DeviceContext* ctx,ID3D11Texture2D* source,const Path& dir,
                 const std::wstring& label,int leftCrop=0){
        if(busy())return false;
        if(!ctx||!source||dir.empty()||ctx->GetType()!=D3D11_DEVICE_CONTEXT_IMMEDIATE)
            return fail(L"截图失败，画面或保存目录不可用");
        D3D11_TEXTURE2D_DESC src{};source->GetDesc(&src);
        if(leftCrop<0||UINT(leftCrop)>=src.Width||!src.Height)
            return fail(L"截图失败，画面范围无效");
        if(src.SampleDesc.Count!=1)return fail(L"截图失败，暂不支持多重采样");
        switch(src.Format){
            case DXGI_FORMAT_R8G8B8A8_TYPELESS:case DXGI_FORMAT_R8G8B8A8_UNORM:
            case DXGI_FORMAT_R8G8B8A8_UNORM_SRGB:rgba_=true;break;
            case DXGI_FORMAT_B8G8R8A8_TYPELESS:case DXGI_FORMAT_B8G8R8A8_UNORM:
            case DXGI_FORMAT_B8G8R8A8_UNORM_SRGB:case DXGI_FORMAT_B8G8R8X8_TYPELESS:
            case DXGI_FORMAT_B8G8R8X8_UNORM:case DXGI_FORMAT_B8G8R8X8_UNORM_SRGB:rgba_=false;break;
            default:return fail(L"截图失败，不支持的画面格式");
        }
        Microsoft::WRL::ComPtr<ID3D11Device> gpu,owner;
        ctx->GetDevice(&gpu);source->GetDevice(&owner);
        if(gpu.Get()!=owner.Get())return fail(L"截图失败，画面不属于当前显卡");
        try{directory_=dir;stem_=stem(label);}
        catch(...){return fail(L"截图失败，文件名无效");}
        D3D11_TEXTURE2D_DESC dst{};
        dst.Width=width_=src.Width-UINT(leftCrop);dst.Height=height_=src.Height;
        dst.MipLevels=dst.ArraySize=dst.SampleDesc.Count=1;dst.Format=src.Format;
        dst.Usage=D3D11_USAGE_STAGING;dst.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
        if(FAILED(gpu->CreateTexture2D(&dst,nullptr,&staging_)))return fail(L"截图失败，无法申请显存");
        const D3D11_BOX box{UINT(leftCrop),0,0,src.Width,src.Height,1};
        ctx->CopySubresourceRegion(staging_.Get(),0,0,0,0,source,0,&box);
        started_=GetTickCount64();
        return true;
    }
    std::wstring poll(ID3D11DeviceContext* ctx){
        if(!error_.empty()){std::wstring s;s.swap(error_);return s;}
        if(writer_.valid()){
            if(writer_.wait_for(std::chrono::seconds(0))!=std::future_status::ready)return {};
            try{return writer_.get();}
            catch(...){return L"截图失败，保存文件时出错";}
        }
        if(!staging_)return {};
        if(!ctx){staging_.Reset();return L"截图失败，显卡不可用";}
        D3D11_MAPPED_SUBRESOURCE read{};
        HRESULT hr=ctx->Map(staging_.Get(),0,D3D11_MAP_READ,D3D11_MAP_FLAG_DO_NOT_WAIT,&read);
        if(hr==DXGI_ERROR_WAS_STILL_DRAWING){
            if(GetTickCount64()-started_<8000)return {};
            staging_.Reset();return L"截图失败，等待画面超时";
        }
        if(FAILED(hr)){staging_.Reset();return L"截图失败，无法读取画面";}
        // Copy unpadded rows before unmapping. Never pass mapped GPU memory to
        // a worker or pay for conversion and PNG encoding on the frame thread.
        const size_t row=size_t(width_)*4;
        Pixels px(new(std::nothrow) unsigned char[row*height_]);
        if(px)for(UINT y=0;y<height_;++y)
            std::memcpy(px.get()+row*y,static_cast<unsigned char*>(read.pData)+size_t(y)*read.RowPitch,row);
        ctx->Unmap(staging_.Get(),0);staging_.Reset();
        if(!px)return L"截图失败，可用内存不足";
        try{writer_=std::async(std::launch::async,encode,directory_,stem_,std::move(px),width_,height_,rgba_);}
        catch(...){return L"截图失败，无法启动保存任务";}
        return {};
    }
};
