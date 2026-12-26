void paint(std::vector<unsigned char>& pixels){
    using namespace deskbar;using namespace Gdiplus;
    pixels.resize(W*H*4);Bitmap bitmap(W,H,W*4,PixelFormat32bppARGB,pixels.data());Graphics g(&bitmap);prepare(g);
    g.Clear(color(0x0c1828));boxes.clear();
    auto print=[&](const std::wstring& s,float x,float y,int pts,unsigned ink,int max,bool bold=false,bool localize=true){
       text(g,s.c_str(),x,y,pts,ink,bold,max,localize);
    };
    auto left=[&](const std::wstring& s,int x,int y,int pts,unsigned ink,int max,bool bold=false,int lines=1){
      FontFamily family(deskui::choose(L"Microsoft YaHei UI",L"Segoe UI"));
      auto f=family.GetLastStatus()==Ok?&family:FontFamily::GenericSansSerif();
      Font font(f,float(pts),bold?FontStyleBold:FontStyleRegular,UnitPixel);
      SolidBrush brush(color(ink));StringFormat fmt;
      fmt.SetTrimming(StringTrimmingEllipsisCharacter);fmt.SetLineAlignment(StringAlignmentNear);
      fmt.SetFormatFlags(lines==1?StringFormatFlagsNoWrap:StringFormatFlagsLineLimit);
      g.DrawString(s.c_str(),-1,&font,RectF(float(x),float(y),float(max),float(pts*1.64f*lines)),&fmt,&brush);
    };
    auto tile=[&](int k,int x,int y,int w,int h,bool active=false,bool emphasis=false){
      bool hot=k>=0&&hover==k,press=k>=0&&held==k;
      if(k>=0)boxes.push_back({x,y,w,h,k});
      unsigned fill=emphasis?(press?0x52bca8:hot?0xa0ffea:0x71edd4):press?0x376473:hot?0x264962:active?0x17473f:0x17283e;
      rect(g,float(x),float(y),float(w),float(h),float(std::min(14,h/3)),fill,hot||active?mint:emphasis?0x87ffe0:0x294057,hot?2.4f:1.f);
    };
    auto button=[&](int k,int x,int y,int w,int h,const std::wstring& label,bool active=false,bool emphasis=false,int pts=21){
      tile(k,x,y,w,h,active,emphasis);print(label,x+w*.5f,y+h*.5f,pts,emphasis?0x09221e:k<0?0x8094a9:active?mint:ice,w-14,active||emphasis);
    };
    int tab=page==Files||((page==Confirm||page==Done||page==Busy||page==Error)&&origin==Files)?1:0;
    if(page==Catalog||page==Files){
      button(2,18,14,205,55,L"F-Droid 商店",tab==0);
      button(3,232,14,205,55,L"安装 APK",tab==1);
    }else{
      print(tab?L"安装 APK":L"F-Droid 商店",133,42,26,mint,224,true);
    }
    button(1,462,14,192,55,L"返回安卓应用");
    auto pages=[&](int n,int total){
      int step=pageSize();button(n>0?20:-1,18,694,143,56,L"‹  上一页");
      button(n+step<total?21:-1,511,694,143,56,L"下一页  ›");
      print(std::to_wstring(total)+deskui::choose(L" 项    ",L" items    ")+std::to_wstring(total?n/step+1:0)+L" / "+std::to_wstring((total+step-1)/step),336,721,20,muted,326);
    };
    auto badge=[&](int x,int y,const std::wstring& title,int i,int size=48){
      unsigned fills[]={0x315381,0x684791,0x286666,0x805335,0x31627c,0x71445d};
      auto fill=fills[i%6];
      rect(g,float(x),float(y),float(size),float(size),12,fill,fill,0);
      int n=title.empty()?0:(title[0]>=0xD800&&title[0]<=0xDBFF?2:1);
      print(title.substr(0,n),x+size*.5f,y+size*.5f,int(size*.56f),ice,size-6,true,false);
    };
    if(page==Catalog){
      tile(5,18,84,425,56,keys);
      left(query.empty()?deskui::label(L"搜索应用名、功能或包名"):query,32,95,21,query.empty()?muted:ice,390);
      button(6,453,84,74,56,L"清空",false,false,18);
      button(4,537,84,117,56,L"更新目录",false,false,19);
      std::wstring groups[]={L"全部",L"影音",L"网络",L"阅读",L"工具",L"游戏",L"已装"};
      for(int i=0;i<7;i++)button(10+i,18+i*92,152,84,43,groups[i],category==i,false,19);
      if(match.empty()){
        print(catalog.valid()?L"正在读取目录":all.empty()?L"点“更新目录”获取开源应用":L"没有匹配的应用",336,296,26,ice,604,true);
        print(all.empty()?L"仅使用 F-Droid 官方仓库":L"试试英文名、包名或其他分类",336,352,21,muted,606);
      }
      for(int i=0;i<pageSize()&&first+i<(int)match.size();i++){
        int y=208+76*i;auto& app=all[match[first+i]];
        tile(30+i,18,y,636,69);
        badge(30,y+10,app.name,match[first+i]);
        left(app.name,89,y+2,21,ice,422,true);
        left(app.summary.empty()?app.categories:app.summary,89,y+35,17,muted,441);
        print(installed.count(app.pkg)?L"已安装":mb(app.bytes),586,y+34,18,mint,118,true);
      }
      if(keys){
        int y=443;
        std::string row[]={"1234567890","qwertyuiop","asdfghjkl","zxcvbnm"};
        for(int j=0;j<4;j++){
          int x=18;
          for(char c:row[j]){std::wstring letter(1,wchar_t(c));button(100+c,x,y,58,49,letter,false,false,21);x+=64;}
          if(j==2)button(60,x,y,58,49,L"删");
          if(j==3){button(132,x,y,78,49,L"空格",false,false,18);button(5,x+84,y,104,49,L"完成",false,true,18);}
          y+=57;
        }
      }else{
        print(deskui::choose(L"官方目录  ",L"Official catalog  ")+stamp+deskui::choose(L"     ·     点击应用查看详情",L"     ·     Select an app for details"),336,676,15,0x92afca,610);
      }
      pages(first,(int)match.size());
    }else if(page==Files){
      const wchar_t* dirs[]={L"下载",L"桌面",L"电脑磁盘",L"头显下载"};
      for(int i=0;i<4;i++)button(50+i,18+161*i,84,153,52,dirs[i],false,false,20);
      button(54,18,147,100,47,L"上一级",false,false,19);
      auto location=folder.empty()?deskui::label(L"这台电脑"):folder.wstring();
      if(location.size()>36)location=L"…"+location.substr(location.size()-35);
      left(location,132,156,18,muted,515);
      if(files.empty()){
        print(scan.valid()?L"正在读取文件":note.empty()?L"这里没有 APK 或子文件夹":note,336,337,24,ice,608,true);
        print(L"请选择完整的 .apk 文件，暂不支持分包",336,391,19,muted,600);
      }
      for(int j=0;j<6&&index+j<(int)files.size();j++){
        auto& f=files[index+j];int y=209+j*77;
        tile(30+j,18,y,636,70);
        print(f.folder?L"目录":L"APK",68,y+35,19,f.folder?0xaac9fa:mint,80,true);
        left(folder.empty()?deskui::message(f.name):f.name,116,y+17,21,ice,494);print(L"›",628,y+35,29,muted,26);
      }
      pages(index,(int)files.size());
    }else if(page==Details||page==Confirm){
      bool view=page==Details;
      auto title=view?chosen.name:header;
      badge(24,105,title,2,80);
      left(title,120,104,29,ice,525,true);left(wide(view?chosen.pkg:pkg),121,151,18,muted,517);
      auto info=[&](int y,const wchar_t* key,const std::wstring& value){
        left(deskui::label(key),43,y,18,muted,111);left(value,158,y-3,21,ice,456,true);
      };
      rect(g,19,217,634,163,17,0x16283c,0x283f56,1);
      info(237,L"版本",view?chosen.version:version==L"未知"?deskui::label(L"未知"):version);info(284,L"文件大小",mb(view?chosen.bytes:size));
      info(331,view?L"许可":L"安装方式",view?chosen.license:deskui::label(updating?L"更新现有应用":L"安装到 Quest"));
      if(view){
        left(chosen.summary,24,404,22,ice,621,false,3);
        left(chosen.categories,24,518,17,muted,620);
        left(deskui::label(L"将从 F-Droid 下载并校验安装包。下载完成后由你确认安装，部分手机应用可能无法在头显上正常使用。"),24,568,18,muted,618,false,2);
      }else{
        left(deskui::label(L"来源"),24,405,19,mint,115,true);left(fromRepo?deskui::message(source):source.size()>58?source.substr(0,13)+L"…"+source.substr(source.size()-44):source,24,441,18,ice,621,false,2);
        left(L"SHA-256   "+wide(digest.substr(0,16))+L"…"+wide(digest.substr(56)),24,516,17,muted,620);
        left(deskui::label(fromRepo?L"文件与官方签名目录一致。点确认后会安装到当前通过 USB 连接的 Quest。":L"这是自行选择的安装包，请先确认来源可信。安装或更新可能会更改应用数据。"),24,570,19,0xf7cd89,623,false,2);
      }
      button(40,20,672,200,70,view?L"返回列表":L"取消");
      button(view?41:42,234,672,418,70,view?L"下载并校验":updating?L"确认更新":L"确认安装",false,true,24);
    }else if(page==Busy){
      std::wstring op=command=="sync"?L"正在更新目录":command=="download"?L"正在下载并校验":command=="install"?L"正在安装到头显":command=="list"?L"读取头显下载目录":L"检查安装包";
      print(op,336,248,32,mint,612,true);
      print(ell(deskui::message(wide(job.message)),57),336,318,20,ice,615);
      rect(g,66,379,540,16,8,0x253e55,0x253e55,0);
      if(job.percent>=0){
        int n=std::clamp(job.percent,0,100);
        if(n>0)rect(g,66,379,float(std::max(16,n*54/10)),16,8,mint,mint,0);
        print(std::to_wstring(n)+L"%",336,446,30,ice,232,true);
      }
      print(L"可以先返回安卓应用，任务会在后台继续",336,558,19,muted,612);
    }else if(page==Done){
      print(L"✓  安装成功",336,209,36,mint,602,true);
      print(header,336,308,27,ice,617,true,false);
      print(wide(pkg),336,369,19,muted,612);
      print(mayLaunch?L"打开新应用会按单应用设置退出上一个应用":L"应用已安装，系统组件可能没有启动入口",336,526,19,muted,627);
      button(44,20,672,288,70,L"回到安卓应用");button(mayLaunch?43:-1,321,672,331,70,L"打开应用",false,mayLaunch);
    }else{
      print(L"暂时无法完成",336,222,31,0xffb8a6,610,true);
      left(ell(deskui::message(note),184),48,312,21,ice,577,false,7);
      button(40,145,660,382,74,L"返回列表",false,true);
    }
    dirty=false;
  }
