#pragma once
#include "Types.h"
#include <windows.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <charconv>
#include <string>
#include <sstream>
#include <locale>
#include <set>
#pragma comment(lib,"windowscodecs.lib")
namespace qscene::data {
struct Error {const wchar_t* text;};
inline bool validPack(const std::wstring& s){
    if(s.empty()||s.size()>32)return false;
    for(wchar_t c:s)if(!(c>=L'0'&&c<=L'9')&&!(c>=L'a'&&c<=L'z')&&!(c>=L'A'&&c<=L'Z')&&
        !(c>=0x3400&&c<=0x9fff)&&c!=L'-'&&c!=L'_')return false;
    return true;
}
inline std::string utf8(const std::wstring& s){
    int n=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,s.data(),int(s.size()),nullptr,0,nullptr,nullptr);
    std::string r(n,0);if(n)WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,s.data(),int(s.size()),r.data(),n,nullptr,nullptr);
    return r;
}
inline std::wstring wide(const std::string& s){
    int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),int(s.size()),nullptr,0);
    std::wstring r(n,0);if(n)MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),int(s.size()),r.data(),n);
    return r;
}
inline bool folder(const fs::path& p){
    auto a=GetFileAttributesW(p.c_str());
    return a!=INVALID_FILE_ATTRIBUTES&&(a&FILE_ATTRIBUTE_DIRECTORY)&&!(a&FILE_ATTRIBUTE_REPARSE_POINT);
}
inline std::vector<std::wstring> packs(const fs::path& root){
    std::vector<std::wstring> result;
    auto base=root/L"packs";
    if(!folder(base))return result;
    std::error_code ec;
    for(fs::directory_iterator it(base,ec),end;!ec&&it!=end&&result.size()<64;it.increment(ec)){
        const auto& p=it->path();
        if(!validPack(p.filename().wstring())||!folder(p))continue;
        auto a=GetFileAttributesW((p/L"look.ini").c_str());
        if(a!=INVALID_FILE_ATTRIBUTES&&!(a&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)))
            result.push_back(p.filename().wstring());
    }
    std::sort(result.begin(),result.end());return result;
}
inline uint64_t stamp(const fs::path& path){
    WIN32_FILE_ATTRIBUTE_DATA a{};
    if(!GetFileAttributesExW(path.c_str(),GetFileExInfoStandard,&a))return 0;
    return ((uint64_t(a.ftLastWriteTime.dwHighDateTime)<<32)|a.ftLastWriteTime.dwLowDateTime)^
        (uint64_t(a.nFileSizeLow)*0x9e3779b185ebca87ULL);
}
struct Handle {
    HANDLE h=INVALID_HANDLE_VALUE;
    explicit Handle(HANDLE file):h(file){}
    ~Handle(){close();}
    void close(){if(h!=INVALID_HANDLE_VALUE){CloseHandle(h);h=INVALID_HANDLE_VALUE;}}
    Handle(const Handle&)=delete;
};
inline std::string read(const fs::path& path,unsigned max,const wchar_t* error){
    Handle f(CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,
                         FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_SEQUENTIAL_SCAN,nullptr));
    BY_HANDLE_FILE_INFORMATION a{};
    if(f.h==INVALID_HANDLE_VALUE||!GetFileInformationByHandle(f.h,&a)||a.nFileSizeHigh||a.nFileSizeLow>max||
       (a.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)))throw Error{error};
    DWORD n=0;std::string out(a.nFileSizeLow,0);
    if(!ReadFile(f.h,out.data(),a.nFileSizeLow,&n,nullptr)||n!=a.nFileSizeLow)throw Error{error};
    return out;
}
inline std::string trim(const std::string& s){
    auto b=s.find_first_not_of(" \r\t");if(b==std::string::npos)return {};
    return s.substr(b,s.find_last_not_of(" \r\t")-b+1);
}
template<class F>inline void ini(const std::string& raw,F set,const wchar_t* err){
    std::set<std::string> seen;
    std::istringstream in(raw.compare(0,3,"\xef\xbb\xbf")==0?raw.substr(3):raw);
    for(std::string line;std::getline(in,line);){
        line=trim(line.substr(0,line.find('#')));if(line.empty())continue;
        size_t split=line.find('=');
        if(split==std::string::npos)throw Error{err};
        auto key=trim(line.substr(0,split)),value=trim(line.substr(split+1));
        if(!seen.insert(key).second||!set(key,value))throw Error{err};
    }
    if(seen.empty())throw Error{err};
}
template<class T>inline bool number(const std::string& s,T& out,T lo,T hi){
    T n{};auto r=std::from_chars(s.data(),s.data()+s.size(),n);
    if(r.ec!=std::errc()||r.ptr!=s.data()+s.size()||!(n>=lo&&n<=hi))return false;
    out=n;return true;
}
inline Options parse(const std::string& raw){
    Options o;
    ini(raw,[&](const std::string& k,const std::string& v){
        if(k=="sky")return number(v,o.sky,0,3);
        if(k=="weather")return number(v,o.weather,0,2);
        if(k=="city")return number(v,o.city,0,2);
        if(k=="model"){o.model=v=="1";return o.model||v=="0";}
        if(k=="seed")return number(v,o.seed,0u,0xffffffffu);
        if(k=="x")return number(v,o.x,-50.f,50.f);
        if(k=="y")return number(v,o.y,-25.f,50.f);
        if(k=="z")return number(v,o.z,-50.f,50.f);
        if(k=="size")return number(v,o.size,.01f,30.f);
        if(k=="angle")return number(v,o.angle,-360.f,360.f);
        if(k=="pack"){o.pack=wide(v);return v.empty()||validPack(o.pack);}
        return false;
    },L"场景参数无效，请检查 scene.ini");
    return o;
}
inline std::string encode(const Options& o){
    std::ostringstream out;out.imbue(std::locale::classic());out.precision(9);
    out<<"sky="<<o.sky<<"\nweather="<<o.weather<<"\ncity="<<o.city<<"\nmodel="<<o.model<<
        "\nseed="<<o.seed<<"\npack="<<utf8(o.pack)<<"\nx="<<o.x<<"\ny="<<o.y<<
        "\nz="<<o.z<<"\nsize="<<o.size<<"\nangle="<<o.angle<<"\n";
    return out.str();
}
inline bool save(const fs::path& root,const Options& o){
    if(!folder(root))return false;
    const auto raw=encode(o);
    auto dest=root/L"scene.ini";
    auto tmp=root/(L"settings-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64())+L".tmp");
    Handle out(CreateFileW(tmp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr));
    if(out.h==INVALID_HANDLE_VALUE)return false;
    DWORD n=0;bool ok=WriteFile(out.h,raw.data(),DWORD(raw.size()),&n,nullptr)&&n==raw.size()&&FlushFileBuffers(out.h);
    out.close();
    if(ok&&MoveFileExW(tmp.c_str(),dest.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))return true;
    DeleteFileW(tmp.c_str());return false;
}
inline Look parseLook(const std::string& raw){
    Look a;
    ini(raw,[&](const std::string& k,const std::string& v){
        if(k=="exposure")return number(v,a.exposure,.35f,2.f);
        if(k=="contrast")return number(v,a.contrast,.35f,2.f);
        if(k=="saturation")return number(v,a.saturation,0.f,2.f);
        if(k=="fog")return number(v,a.fog,0.f,4.f);
        if(k=="red")return number(v,a.red,.25f,2.f);
        if(k=="green")return number(v,a.green,.25f,2.f);
        if(k=="blue")return number(v,a.blue,.25f,2.f);
        if(k=="glow")return number(v,a.glow,0.f,3.f);
        if(k=="sunlight")return number(v,a.sunlight,0.f,3.f);
        if(k=="reflection")return number(v,a.reflection,0.f,2.f);
        if(k=="texture")return number(v,a.texture,0.f,1.f);
        if(k=="scale")return number(v,a.scale,.05f,32.f);
        return false;
    },L"光影参数无效，请检查 look.ini");
    return a;
}
inline bool decode(std::string& file,std::vector<unsigned char>& pixels,unsigned& w,unsigned& h){
    using Microsoft::WRL::ComPtr;
    if(file.size()<32||memcmp(file.data(),"\x89PNG\r\n\x1a\n",8)!=0)return false;
    ComPtr<IWICImagingFactory> factory;
    ComPtr<IWICStream> stream;
    ComPtr<IWICBitmapDecoder> png;
    ComPtr<IWICBitmapFrameDecode> frame;
    ComPtr<IWICFormatConverter> converter;
    if(FAILED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory)))||
       FAILED(factory->CreateStream(&stream))||FAILED(stream->InitializeFromMemory((BYTE*)file.data(),DWORD(file.size())))||
       FAILED(CoCreateInstance(CLSID_WICPngDecoder,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&png)))||
       FAILED(png->Initialize(stream.Get(),WICDecodeMetadataCacheOnDemand))||FAILED(png->GetFrame(0,&frame))||
       FAILED(frame->GetSize(&w,&h))||!w||!h||w>2048||h>2048||FAILED(factory->CreateFormatConverter(&converter))||
       FAILED(converter->Initialize(frame.Get(),GUID_WICPixelFormat32bppRGBA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom)))return false;
    pixels.resize(size_t(w)*h*4);
    return SUCCEEDED(converter->CopyPixels(nullptr,w*4,UINT(pixels.size()),pixels.data()));
}
} // namespace qscene::data
