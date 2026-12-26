#include "../Pinyin.h"
#include <iostream>
#include <chrono>
#include <codecvt>
int main(){
    using namespace std::chrono;
    Pinyin p;
    auto t = steady_clock::now();
    if(!p.load(".")) return 1;
    std::cout<<"load time ms "<<duration<double,std::milli>(steady_clock::now()-t).count()<<'\n';
    int n=0; 
    auto check=[&](std::wstring in,std::wstring ex){
        std::wstring_convert<std::codecvt_utf8<wchar_t>> conv;
        auto r=p.lookup(in);
        std::cout<<conv.to_bytes(in)<<" -> ";
        for(size_t i=0;i<r.size()&&i<6;i++) std::cout<<conv.to_bytes(r[i])<<' ';
        std::cout<<'\n';
        if(!ex.empty() && (r.empty()||r[0]!=ex)) ++n;
    };
    check(L"nihao",L"你好");check(L"zhongguo",L"中国");check(L"yingyong",L"应用");check(L"shangdian",L"商店");
    check(L"yingyongshangdian",L"应用商店");check(L"shurufa",L"输入法");check(L"ni",L"你");check(L"nv",L"女");
    check(L"nü",L"女");check(L"wo ai ni",L"我爱你");check(L"Xi'An",L"");check(L"niha",L"");
    check(L"woyaoxiazai",L"我要下载");check(L"zhongwen",L"中文");check(L"yinyue",L"音乐");check(L"chongqing",L"重庆");
    check(L"yinhang",L"银行"); check(L"ceshi",L"测试");check(L"y",L"");check(L"xia",L"下");
    t = steady_clock::now();
    for(int i=0;i<1000;i++) p.lookup(L"y");
    std::cout<<"lookup avg us "<<duration<double,std::milli>(steady_clock::now()-t).count()<<'\n';
    std::cout<<"failures "<<n<<'\n';return n;
}
