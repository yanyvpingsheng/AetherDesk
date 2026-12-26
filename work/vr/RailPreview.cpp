#include "Apps.h"
#include <cstdio>
std::ofstream events;
int main(){
  ULONG_PTR token{};Gdiplus::GdiplusStartupInput gdip;
  if(Gdiplus::GdiplusStartup(&token,&gdip,nullptr)!=Gdiplus::Ok)return 2;
  {
    Apps a;
    a.base=fs::absolute(L"../../outputs/Link工具/VR").lexically_normal();a.live=a.base/L"live";
    if(!a.read()){printf("No active host\n");return 1;}
    for(int j=0;j<2;j++){
      a.compact=(j==1);std::vector<unsigned char> pix;
      a.paint(pix);
      int w=a.width();
      Gdiplus::Bitmap b(w,768,w*4,PixelFormat32bppARGB,pix.data());
      CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
      if(b.Save(j?L"compact.png":L"rail.png",&png,nullptr)!=Gdiplus::Ok)return 3;
      if(a.hit(32,32)!=0 ||a.hit(32,100)!=4||a.hit(32,140)!=5||a.hit(32,190)!=1||a.hit(32,651)!=2||a.hit(32,722)!=3)return 4;
      for(int i=0;i<std::min<int>(a.list.size(),Apps::rows);i++)if(a.hit(32,240+60*i)!=10+i)return 5;
      if(a.local(w,0).x!=0||a.local(w+479,767).y!=767||a.local(w+479,767).x!=479)return 6;
    }
    printf("Both VR sidebar modes and %u live apps verified without sending input\n",unsigned(a.list.size()));
  }
  Gdiplus::GdiplusShutdown(token);return 0;
}
