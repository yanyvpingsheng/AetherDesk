Keyboard kb;
  KeyOutput output;
  Pinyin dictionary;
  bool hasDict=false;
  std::vector<std::wstring> words;
  int firstWord=0,keyHover=-1;
  std::wstring lastFailure;
  void notice(std::wstring s){
    warning=std::move(s);pcWarn=GetTickCount64()+3200;
  }
  void checkOutput(){
    if(kb.target==1&&kb.visible)output.bind(phone.id,phone.active);
    auto err=output.status();
    if(!err.empty()&&lastFailure!=err)notice(err);
    lastFailure=err;
  }
  void candidates(int amount=0){
    if(amount==0){words=dictionary.lookup(kb.composition);firstWord=0;}
    else if(!words.empty())firstWord=std::clamp(firstWord+amount,0,6*((int(words.size())-1)/6));
    kb.candidates.assign(words.begin()+firstWord,words.begin()+std::min(firstWord+6,int(words.size())));
    kb.dirty=true;
  }
  void forget(){
    kb.composition.clear();words.clear();kb.candidates.clear();firstWord=0;kb.dirty=true;
  }
  struct BackHold {
    ULONGLONG next=0;
    bool mini=false,spelling=false;
    int target=-1,screen=-1;
    std::string app;
    HWND foreground{},focus{};
  } back;
  static HWND focusedField(){
#ifdef MOCK_PC
    return nullptr;
#else
    GUITHREADINFO info{sizeof(info)};
    return GetGUIThreadInfo(0,&info)?info.hwndFocus:nullptr;
#endif
  }
  static HWND activeWindow(){
#ifdef MOCK_PC
    return nullptr;
#else
    return GetForegroundWindow();
#endif
  }
  void endBack(){
    if(back.target==1&&!back.spelling)output.stopRepeat();
    back={};
    if(kb.deleting){kb.deleting=false;kb.dirty=true;}
  }
  bool validBack()const{
    const auto& m=phone.market;
    if(back.mini)return m.shown&&m.page==Market::Catalog&&m.keys&&m.held==60&&m.hover==60;
    if(!kb.visible||kb.target!=back.target||!kb.backspace(keyHover))return false;
    if(back.spelling&&kb.composition.empty())return false;
    if(back.target==2)return m.shown&&m.page==Market::Catalog;
    if(back.target==1)return !m.shown&&phone.online&&phone.video&&!phone.busy&&!phone.pending&&
      phone.id==back.screen&&phone.active==back.app&&!phone.active.empty();
    return back.foreground==activeWindow()&&back.focus==focusedField();
  }
  void beginBack(bool mini,ULONGLONG now){
    endBack();
    back.mini=mini;back.target=mini?2:kb.target;
    back.spelling=!mini&&kb.chinese&&!kb.composition.empty();
    if(back.target==1){back.screen=phone.id;back.app=phone.active;}
    if(back.target==0){back.foreground=activeWindow();back.focus=focusedField();}
    // Press deletes once, release only disarms. No catch-up if a frame stalls.
    back.next=now+420;
    if(mini)phone.market.eraseSearch();
    else typeKey(L"@back");
    if(!validBack()||(!back.spelling&&back.target==0&&!output.status().empty()))endBack();
  }
  void continueBack(ULONGLONG now){
    if(!back.next)return;
    if(!validBack()){endBack();return;}
    if(now<back.next)return;
    if(!back.mini&&!kb.deleting){kb.deleting=true;kb.dirty=true;}
    back.next=now+85;
    if(back.mini)phone.market.eraseSearch();
    else if(back.spelling)typeKey(L"@back");
    else if(back.target==1){
      if(!output.repeatBackspace(back.screen))back.next=now+24;
    }
    else typeKey(L"@back");
    if((back.spelling&&kb.composition.empty())||
       (back.target==2&&!back.spelling&&phone.market.query.empty())||
       (back.target!=2&&!back.spelling&&!output.status().empty()))endBack();
  }
  void selectTarget(int n){
    if(n==kb.target)return;
    endBack();forget();output.clear();lastFailure.clear();kb.target=n;
  }
  void toggleKeys(){
    layout.keyboardShown=kb.visible=!kb.visible;
    if(!kb.visible){
      for(int k=0;k<2;k++)if(layout.grip[k].id==KeyPanel)layout.release(k);
      forget();output.clear();persist();
    }else{
      auto& m=phone.market;
      if(m.shown&&m.page==Market::Catalog){selectTarget(2);m.keys=false;m.dirty=true;}
      kb.dirty=true;
    }
  }
  bool storeFocus(){
    auto& m=phone.market;
    if(m.job.running()||m.page==Market::Confirm||m.page==Market::Done||m.page==Market::Error){
      notice(L"请先完成或取消商店任务");return false;
    }
    if(!m.shown||m.page!=Market::Catalog)m.show(false);
    m.keys=false;m.dirty=true;return true;
  }
  void typeKey(std::wstring v){
    if(v.empty())return;
    auto& m=phone.market;
    if(v==L"@close"){toggleKeys();return;}
    if(v==L"@target0"||v==L"@target1"||v==L"@target2"){
      int n=v.back()-L'0';
      if(n==2&&!storeFocus())return;
      if(n==1)m.shown=false;
      selectTarget(n);return;
    }
    if(v==L"@ime"){
      if(!hasDict){notice(L"未能载入拼音词库");return;}
      kb.chinese=!kb.chinese;forget();return;
    }
    if(kb.target==2&&(!m.shown||m.page!=Market::Catalog)){
      notice(L"请先点键盘顶部的「商店搜索」");return;
    }
    if(kb.target==1&&(m.shown||!phone.online||!phone.video||phone.busy||phone.pending||phone.active.empty())){
      notice(L"请先打开安卓应用并点选输入框");return;
    }
    if(kb.chinese){
      if(v.size()==1&&((v[0]>='a'&&v[0]<='z')||(v[0]>='A'&&v[0]<='Z'))){
        if(kb.composition.size()<32){kb.composition+=wchar_t(towlower(v[0]));candidates();}return;
      }
      if(v==L"@prev"||v==L"@next"){candidates(v==L"@prev"?-6:6);return;}
      if(!kb.composition.empty()){
        if(v==L"@back"){kb.composition.pop_back();candidates();return;}
        if(v.size()==3&&v[0]=='@'&&v[1]=='c'){
          int n=v[2]-L'0';if(n<0||n>=int(kb.candidates.size()))return;
          v=kb.candidates[n];
        }else if(v==L" "||v==L"@enter")v=kb.candidates.empty()?kb.composition:kb.candidates.front();
        else if(v==L"@left"||v==L"@right"){candidates(v==L"@left"?-6:6);return;}
        else if(v==L"@tab")return;
        else v=(kb.candidates.empty()?kb.composition:kb.candidates.front())+v;
        forget();
      }
    }
    if(kb.target==2){
      m.keys=false;
      if(v==L"@back"){if(!m.query.empty())m.query.pop_back();}
      else if(v==L"@enter"){m.first=0;m.dirty=true;return;}
      else if(v==L"@tab"||v==L"@left"||v==L"@right")return;
      else if(v.size()+m.query.size()<=64)m.query+=v;
      m.fill();return;
    }
    if(kb.target==1)output.bind(phone.id,phone.active);
    if(!output.send(kb.target,v,phone.id))notice(output.status());
  }
