using System;
using System.IO;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Diagnostics;
using System.Globalization;
using System.Windows.Forms;
using System.Linq;
using System.Collections.Generic;
using QuestPhone;

// The desktop host stays separate from the elevated OpenXR renderer. Local
// panel manifests add controls, never code inside the VR or desktop process.
sealed partial class Hub {
    sealed class Surface : Panel {
        public Surface(){DoubleBuffered=true;BackColor=Style.Ground;}
    }
    static readonly Color Rail=Style.C(0x12293c),Faded=Style.C(0x9cb9cb),Mint=Style.C(0x97edd1);
    readonly Surface rail=new Surface(),body=new Surface(),nav=new Surface(),home=new Surface(),settings=new Surface();
    readonly Surface hero=new Surface();
    readonly Label name=new Label(),subtitle=new Label(),headline=new Label(),env=new Label(),pinText=new Label(),running=new Label(),notes=new Label();
    readonly Dictionary<string,ActionButton> links=new Dictionary<string,ActionButton>();
    readonly Image[] photos=new Image[5];
    Gallery gallery;
    QuestPhone.Window mobile;
    System.Threading.Mutex phoneMutex;
    Surface dynamicPage;
    ActionButton docs,tools,homePhone,homeGallery,homeMods;
    string active="",pinned="",lastNotice="";
    int backdrop=-1;
    DateTime noticeUntil;
    bool vrOpen;
    readonly DesktopMods mods=new DesktopMods(Root);

    static void ClearPanel(Control panel){
        while(panel.Controls.Count>0)panel.Controls[0].Dispose();
    }
    static Label Caption(Control parent,int x,int y,int w,int h,int size,Color color,bool bold,string value,Label label=null){
        Label c=label??new Label();
        c.SetBounds(x,y,w,h);c.BackColor=Color.Transparent;c.ForeColor=color;
        c.Text=value;c.Font=Style.Font(c,size,bold);
        c.TextAlign=ContentAlignment.MiddleLeft;c.AutoEllipsis=true;c.UseMnemonic=false;
        parent.Controls.Add(c);return c;
    }
    ActionButton ButtonAt(Control parent,int x,int y,int w,int h,string text,Action action,bool primary=false){
        var b=new ActionButton(text,primary?Accent:Style.Sea,primary?Color.White:Accent);
        b.SetBounds(x,y,w,h);parent.Controls.Add(b);
        b.Click+=(s,e)=>{
            try{action();}
#if PREVIEW
            catch{throw;}
#else
            catch{Error(T("Action unavailable. Check the file or folder and try again.","操作未完成，请检查文件和目录后重试。"));}
#endif
        };
        return b;
    }
    static Surface Card(Control parent,int x,int y,int w,int h){
        var p=new Surface();p.SetBounds(x,y,w,h);
        p.Paint+=(s,e)=>{
            e.Graphics.SmoothingMode=SmoothingMode.AntiAlias;
            Style.Box(e.Graphics,0,0,p.Width-1,p.Height-1,16,Color.White,Style.Edge);
        };
        parent.Controls.Add(p);return p;
    }
    static void ShowDir(string path){
        if(!Directory.Exists(path))Directory.CreateDirectory(path);
        using(Process.Start(new ProcessStartInfo(path){UseShellExecute=true})){}
    }
    static void ShowDoc(string file){
        string path=Path.Combine(Root,"docs",file);
        // Older update workers expect a fixed archive inventory. Carry the
        // plugin guide in the hub as well for installations without a copy.
        if(file=="DESKTOP-MODS.md"&&!File.Exists(path)){
            var dir=Directory.CreateDirectory(Path.GetDirectoryName(path));
            if((dir.Attributes&FileAttributes.ReparsePoint)!=0)throw new IOException();
            using(var doc=typeof(Hub).Assembly.GetManifestResourceStream(file))
            using(var output=new FileStream(path,FileMode.CreateNew,FileAccess.Write))doc.CopyTo(output);
        }
        if(!File.Exists(path))throw new FileNotFoundException();
        using(Process.Start(new ProcessStartInfo(Path.Combine(Environment.SystemDirectory,"notepad.exe"),"\""+path+"\""){UseShellExecute=false})){}
    }
    static bool DesktopOpen(){
        int session;using(var self=Process.GetCurrentProcess())session=self.SessionId;
        bool open=false;
        foreach(var p in Process.GetProcessesByName("AetherDesk")){
            using(p){try{if(p.SessionId==session&&!p.HasExited)open=true;}catch{}}
        }
        return open;
    }
    void BuildRail(){
        rail.BackColor=nav.BackColor=Rail;rail.Width=204;rail.Dock=DockStyle.Left;
        var logo=new PictureBox{Image=Icon.ToBitmap(),SizeMode=PictureBoxSizeMode.Zoom,Bounds=new Rectangle(20,24,39,39)};
        rail.Controls.Add(logo);logo.Disposed+=(s,e)=>logo.Image.Dispose();
        Caption(rail,65,20,136,29,18,Color.White,true,"AetherDesk");
        Caption(rail,66,46,132,20,11,Faded,false,"",tag);
        nav.SetBounds(0,100,204,440);nav.AutoScroll=true;rail.Controls.Add(nav);
        Caption(rail,22,563,165,31,13,Mint,true,"",running);
        lang=ButtonAt(rail,18,612,165,39,"",ChangeLanguage);lang.Fill=Style.C(0x233e53);lang.Ink=Color.White;
        rail.Resize+=(s,e)=>{
            int h=rail.ClientSize.Height;
            lang.Top=h-63;running.Top=h-105;nav.Height=Math.Max(170,h-213);
        };
    }
    void BuildLinks(){
        nav.SuspendLayout();ClearPanel(nav);links.Clear();pinned="";
        int y=0;
        Action<string,string> add=(id,caption)=>{
            var b=ButtonAt(nav,13,y,164,46,caption,()=>Go(id));b.Name="nav:"+id;
            links.Add(id,b);y+=53;
        };
        add("home",T("Overview","总览"));add("screenshots",T("Screenshots","截图相册"));
        add("phone",T("Android phone","安卓手机"));add("plugins",T("Desktop plugins","桌面插件"));add("updates",T("Updates & tools","更新与工具"));
        foreach(var page in mods.Pages.Where(p=>p.Enabled&&p.Pin)){
            if(pinned==""){
                pinned="mod:"+page.Id;
                Caption(nav,23,y+9,152,28,12,Faded,false,T("PINNED","常用页面"));y+=43;
            }
            add("mod:"+page.Id,page.Title(zh));
        }
        nav.ResumeLayout();SelectLink();
        homeMods.Text=pinned==""?T("Desktop plugins","桌面插件"):links[pinned].Text;
        pinText.Text=pinned==""?T("Manage extensions","管理插件和扩展页面"):T("Pinned plugin","来自桌面插件");
    }
    void SelectLink(){
        foreach(var entry in links){
            bool on=entry.Key==active;
            entry.Value.Fill=on?Style.C(0x21515b):Rail;
            entry.Value.Ink=on?Mint:Style.C(0xdceaf4);entry.Value.Invalidate();
        }
    }
    void BuildHome(){
        Caption(home,26,16,540,46,26,Ink,true,"",name);
        Caption(home,27,59,776,27,15,Muted,false,"",subtitle);
        hero.SetBounds(25,101,794,247);home.Controls.Add(hero);
        for(int i=1;i<=4;i++){
            using(var src=typeof(Hub).Assembly.GetManifestResourceStream("scene-"+i+".jpg"))
            using(var img=Image.FromStream(src))photos[i]=new Bitmap(img);
        }
        hero.Paint+=(s,e)=>{
            var g=e.Graphics;g.SmoothingMode=SmoothingMode.AntiAlias;
            using(var path=Style.Shape(0,0,hero.Width,hero.Height,18)){
                g.SetClip(path);g.Clear(Style.Ground);
                using(var b=new SolidBrush(Rail))g.FillPath(b,path);
                if(backdrop>=1)g.DrawImage(photos[backdrop],0,-94,794,447);
                using(var shade=new LinearGradientBrush(hero.ClientRectangle,Color.FromArgb(251,10,29,47),Color.FromArgb(12,12,21,39),0f)){
                    shade.Blend=new Blend{Factors=new[]{0f,.10f,1f},Positions=new[]{0f,.29f,1f}};
                    g.FillPath(shade,path);
                }
            }
        };
        Caption(hero,27,23,300,24,14,Mint,true,"",env);
        Caption(hero,25,51,481,55,32,Color.White,true,"",headline);
        Caption(hero,27,109,599,26,14,Color.White,false,"",hint);
        start=ButtonAt(hero,28,166,199,49,"",()=>{if(!Installed())Restore();else Open("AetherDesk.exe");});
        start.Fill=Mint;start.Ink=Rail;
        quit=ButtonAt(hero,239,166,138,49,"",()=>Open("AetherDesk.exe","--exit"));quit.Fill=Style.C(0x284054);quit.Ink=Color.White;
        homeGallery=Shortcut(25,()=>Go("screenshots"),new Label{Name="shots"});
        homePhone=Shortcut(295,()=>Go("phone"),new Label{Name="phone"});
        homeMods=Shortcut(565,()=>Go(pinned==""?"plugins":pinned),pinText);
        var toolsCard=Card(home,25,518,794,133);
        Caption(toolsCard,23,16,480,39,18,Ink,true,"",state);
        Caption(toolsCard,23,59,492,53,14,Muted,false,"",homeTip);
        homeTools=ButtonAt(toolsCard,551,44,215,45,"",()=>Go("updates"));
    }
    readonly Label homeTip=new Label();
    ActionButton homeTools;
    ActionButton Shortcut(int x,Action action,Label info){
        var c=Card(home,x,367,254,132);
        Caption(c,19,13,214,35,14,Muted,false,"",info);
        return ButtonAt(c,18,57,218,50,"",action);
    }
    void UpdateScene(){
        HubScene o;
        try{o=new HubScene(Root);}catch{headline.Text=T("Scene unavailable","场景设置暂不可读");return;}
        if(backdrop!=o.Theme){backdrop=o.Theme;hero.Invalidate(true);}
        env.Text=T("CURRENT SCENE","当前场景");
        headline.Text=(zh?new[]{"纯净空间","灯笼街","祭典","山林溪谷","星穹书阁"}:new[]{"Open space","Lantern Lane","Festival","Forest Creek","Astral Library"})[o.Theme];
        hint.Text=(zh?new[]{"原有天空","晴昼","落日","星夜"}:new[]{"Original sky","Day","Sunset","Night"})[o.Sky]
            +"      /      "+(o.Theme==4?T("Indoors","室内"):(zh?new[]{"无降水","雨","雪"}:new[]{"Clear","Rain","Snow"})[o.Weather]);
    }
    readonly Label prefTitle=new Label(),updateTitle=new Label(),toolsTitle=new Label(),notesTitle=new Label(),toolsInfo=new Label();
    void BuildSettings(){
        Caption(settings,26,13,746,60,26,Ink,true,"",prefTitle);
        var card=Card(settings,24,86,796,158);
        Caption(card,22,16,290,45,19,Ink,true,"",updateTitle);
        autoUpdate.SetBounds(326,19,235,40);autoUpdate.Font=Style.Font(autoUpdate,15);
        autoUpdate.BackColor=Color.White;autoUpdate.ForeColor=Ink;autoUpdate.Cursor=Cursors.Hand;
        autoUpdate.Click+=(s,e)=>ChangeUpdates();card.Controls.Add(autoUpdate);
        check=ButtonAt(card,575,17,196,45,"",()=>RequestUpdate(true),true);
        Caption(card,23,70,740,65,15,Muted,false,"",updateNote);
        var note=Card(settings,24,260,796,187);
        Caption(note,23,10,742,41,18,Ink,true,"",notesTitle);
        Caption(note,23,51,746,119,14,Muted,false,"",notes);notes.TextAlign=ContentAlignment.TopLeft;
        var util=Card(settings,24,463,796,198);
        Caption(util,23,12,744,39,18,Ink,true,"",toolsTitle);
        Caption(util,23,54,744,50,14,Muted,false,"",toolsInfo);
        docs=ButtonAt(util,22,126,231,45,"",()=>ShowDoc("USAGE.md"));
        tools=ButtonAt(util,279,126,232,45,"",()=>ShowDir(Root));
        repair=ButtonAt(util,536,126,232,45,"",Restore);
    }
    void RefreshNotes(){
        string file=Path.Combine(Root,@".updates\notes.txt");
        string value=T("No release notes available.","暂时没有版本说明。");
        try{
            var info=new FileInfo(file);
            if(info.Exists&&info.Length<=65536&&(info.Attributes&FileAttributes.ReparsePoint)==0){
                string[] items=File.ReadAllLines(file);
                if(items.Length>1&&VersionLabel(items[0])!="")
                    value=String.Join(Environment.NewLine,items.Skip(1).Take(6));
            }
        }catch(IOException){}catch(UnauthorizedAccessException){}
        notes.Text=value;
    }
    void UpdateText(){
        bool ready=Installed();
        name.Text=T("Overview","总览");subtitle.Text=T("Your spatial desktop, devices and captures.","管理 VR 桌面、设备连接和截图。");
        Text=T("AetherDesk  ·  Desktop hub","AetherDesk  ·  以太桌面");
        lang.Text=zh?"English":"简体中文";
        quit.Text=T("Stop VR","退出 VR");
        state.Text=busy?T("Preparing Android tools…","正在准备安卓组件…"):ready?T("Android tools ready","安卓组件已就绪"):T("Android tools required","首次使用，请安装安卓组件");
        homeTip.Text=busy?T("Keep this window open during setup.","安装期间请保持窗口开启。"):ready?
            T("Use a USB cable, allow debugging, then enter Quest Link.","用 USB 连接 Quest，允许调试，然后进入有线 Quest Link。"):
            T("Prepare ADB and video tools from GitHub before pairing.","请先从 GitHub 下载 ADB 和投屏组件，再连接手机。");
        start.Text=ready?T("Start VR desktop","进入 VR 桌面"):T("Set up tools","安装组件");
        start.Enabled=repair.Enabled=!busy;
        homeGallery.Text=T("Screenshots","截图相册");homePhone.Text=T("Android phone","安卓手机");
        home.Controls.Find("shots",true)[0].Text=T("Browse and locate files","浏览图片，定位文件");
        home.Controls.Find("phone",true)[0].Text=T("Wireless pairing","无线配对和投屏");
        homeTools.Text=prefTitle.Text=T("Updates & tools","更新与工具");
        updateTitle.Text=T("GitHub updates","GitHub 更新");autoUpdate.Text=T("Automatic updates","自动更新");
        check.Text=T("Check now","立即检查");notesTitle.Text=T("Release notes","版本说明");
        toolsTitle.Text=T("Tools and help","工具与帮助");
        toolsInfo.Text=T("The F-Droid catalog requires Java 17 or later. See the guide for setup and controls.","F-Droid 目录需要 Java 17 或更高版本。安装与手柄操作详见使用指南。");
        docs.Text=T("Guide","使用指南");tools.Text=T("Application folder","打开程序目录");repair.Text=T("Verify tools","校验组件");
        UpdateScene();UpdateStatus();RefreshUpdates();RefreshNotes();BuildLinks();
    }
    void UpdateStatus(){
        vrOpen=DesktopOpen();
        running.Text=vrOpen?T("●   VR running","●   VR 桌面运行中"):T("○   VR stopped","○   VR 桌面未启动");
        running.ForeColor=vrOpen?Mint:Faded;quit.Enabled=vrOpen;
        if(Installed()&&!busy){
            start.Enabled=!vrOpen;
            start.Text=vrOpen?T("VR is running","VR 运行中"):T("Start VR desktop","进入 VR 桌面");
        }
    }
    static int ArtIndex(string action){
        return Array.IndexOf(new[]{"scene:off","scene:lane","scene:festival","scene:forest","scene:library"},action);
    }
    Label pluginStatus;
    void Feedback(string text){
        lastNotice=text;noticeUntil=DateTime.UtcNow.AddSeconds(4);ShowFeedback();
    }
    void ShowFeedback(){
        if(pluginStatus==null||pluginStatus.IsDisposed)return;
        pluginStatus.ForeColor=mods.Errors>0?Style.C(0xa44b0c):Accent;
        pluginStatus.Text=mods.Errors>0?T("Invalid plugins. Last good pages retained.","部分插件格式有误，已保留可用页面。")+"  ("+mods.Errors+")":
            DateTime.UtcNow<noticeUntil?lastNotice:T("Live reload enabled","热加载已开启");
    }
    void RunCard(DesktopMod page,DesktopCard item){
        string cmd=item.Action;
        switch(cmd){
            case "home": case "phone": case "screenshots": case "plugins": case "updates":Go(cmd);return;
            case "folder":ShowDir(Root);return;
            case "shots-folder":ShowDir(Path.Combine(Root,"截图"));return;
            case "scenes-folder":ShowDir(Path.Combine(Root,"场景"));return;
            case "plugins-folder":ShowDir(mods.Folder);return;
            case "check-updates":Go("updates");RequestUpdate(true);return;
        }
        if(cmd.StartsWith("signal:",StringComparison.Ordinal)){
            mods.Signal(page.Id,cmd.Substring(7));Feedback(T("Event saved locally.","已写入本地事件。"));return;
        }
        new HubScene(Root).Apply(cmd);UpdateScene();Feedback(T("Saved","已保存")+"   ·   "+item.Title(zh));
    }
    void ShowDynamic(DesktopMod page){
        if(dynamicPage!=null)dynamicPage.Dispose();
        var p=new Surface{AutoScroll=true};dynamicPage=p;
        var content=new Surface();content.Width=824;p.Controls.Add(content);
        p.Resize+=(s,e)=>content.Left=Math.Max(0,(p.ClientSize.Width-content.Width)/2);
        bool list=page==null;
        Caption(content,18,15,465,44,24,Ink,true,list?T("Desktop plugins","桌面插件"):page.Title(zh));
        pluginStatus=Caption(content,478,15,324,44,14,Accent,true,"");
        pluginStatus.TextAlign=ContentAlignment.MiddleRight;ShowFeedback();
        Caption(content,20,61,774,47,15,Muted,false,list?T("Add or edit a JSON file in this folder to update the hub.","在插件目录添加或编辑 JSON 文件，即可更新这里的页面和操作。"):page.Description(zh));
        int y=122;
        if(list){
            ButtonAt(content,18,y,234,41,T("Open plugin folder","打开插件目录"),()=>ShowDir(mods.Folder),true);
            ButtonAt(content,267,y,239,41,T("Plugin guide","查看编写指南"),()=>ShowDoc("DESKTOP-MODS.md"));
            ButtonAt(content,521,y,280,41,T("Add scene switcher","添加场景切换器"),()=>{
                var added=mods.InstallSample();ReloadMods();
                Feedback(added?T("Plugin added.","已添加插件。"):T("Already installed.","已安装，保留现有文件。"));
            });
            y+=62;
            if(mods.Pages.Count==0)Caption(content,19,y,761,80,16,Muted,false,T("Add the scene switcher to try a live page.","还没有桌面插件。可添加场景切换器，试试在电脑端切换 VR 场景。"));
            foreach(var mod in mods.Pages){
                Surface row=Card(content,16,y,786,115);y+=129;
                Caption(row,18,10,465,35,18,Ink,true,mod.Title(zh));
                Caption(row,18,47,447,55,14,Muted,false,mod.Description(zh));
                var open=ButtonAt(row,479,35,131,42,T("Open","打开页面"),()=>Go("mod:"+mod.Id),true);open.Enabled=mod.Enabled;
                ButtonAt(row,627,35,139,42,mod.Enabled?T("Disable","停用"):T("Enable","启用"),()=>{
                    mods.SetEnabled(mod.Id,!mod.Enabled);ReloadMods();
                });
            }
        }else{
            foreach(var item in page.Cards){
                var row=Card(content,16,y,786,96);y+=106;
                int art=ArtIndex(item.Action),x=21;
                if(art>0){
                    var box=new PictureBox{Bounds=new Rectangle(12,12,128,72),Image=photos[art],SizeMode=PictureBoxSizeMode.Zoom};
                    row.Controls.Add(box);x=158;
                }
                string text=item.Description(zh);
                Caption(row,x,text.Length==0?26:7,583-x,39,17,Ink,true,item.Title(zh));
                if(text.Length!=0)Caption(row,x,42,583-x,45,14,Muted,false,text);
                string label=item.Label(zh);
                if(!String.IsNullOrEmpty(item.Action))ButtonAt(row,603,26,162,44,String.IsNullOrEmpty(label)?T("Open","打开"):label,()=>RunCard(page,item),true);
            }
        }
        content.Height=Math.Max(273,y+12);
        Present(p);
    }
    void ReloadMods(){
        if(!mods.Refresh())return;
        BuildLinks();
        if(active=="plugins"||active.StartsWith("mod:",StringComparison.Ordinal))Go(active);
    }
    Control current;
    void Arrange(){
        if(current==null||current.IsDisposed)return;
        if(current==home||current==settings){
            current.SetBounds(Math.Max(0,(body.ClientSize.Width-844)/2),Math.Max(0,(body.ClientSize.Height-686)/2),844,686);
        }else current.Bounds=body.ClientRectangle;
    }
    void Present(Control view){
        if(current!=null&&current!=view&&!current.IsDisposed)current.Hide();
        current=view;
        if(!body.Controls.Contains(view))body.Controls.Add(view);
        Arrange();view.Show();view.BringToFront();
    }
    bool BusyPhone(){
        if(mobile==null||!mobile.IsBusy)return false;
        Error(T("Please wait until pairing is finished.","请等手机操作完成后再切换。"));return true;
    }
    void CloseMobile(){
        if(mobile!=null){mobile.Close();mobile.Dispose();mobile=null;}
        if(phoneMutex!=null){phoneMutex.Dispose();phoneMutex=null;}
    }
    bool GetPhone(){
        if(mobile!=null)return true;
        bool created;
        phoneMutex=new System.Threading.Mutex(false,QuestPhone.Store.SessionName(),out created);
        if(!created){
            CloseMobile();Error(T("The pairing window is already open.","手机配对窗口已经打开，请在任务栏中切换到它。"));return false;
        }
        try{
            mobile=new QuestPhone.Window{TopLevel=false,FormBorderStyle=FormBorderStyle.None,ShowInTaskbar=false};
            return true;
        }catch{CloseMobile();throw;}
    }
    internal void Go(string id){
        if(BusyPhone())return;
        if(id=="phone"&&!GetPhone()){if(current==null)Go("home");return;}
        if(id!="phone"&&mobile!=null)CloseMobile();
        DesktopMod page=mods.Pages.FirstOrDefault(p=>"mod:"+p.Id==id&&p.Enabled);
        if(page==null&&id.StartsWith("mod:",StringComparison.Ordinal))id="plugins";
        if(dynamicPage!=null){dynamicPage.Dispose();dynamicPage=null;pluginStatus=null;}
        if(active!=id)noticeUntil=DateTime.MinValue;
        active=id;SelectLink();
        switch(id){
            case "screenshots":
                if(gallery==null)gallery=new Gallery(Root,zh);
                Present(gallery);break;
            case "updates":RefreshNotes();RefreshUpdates();Present(settings);break;
            case "phone":Present(mobile);break;
            case "home":UpdateScene();Present(home);break;
            default:ShowDynamic(page);break;
        }
    }
    void ChangeLanguage(){
        if(BusyPhone())return;
        CloseMobile();zh=!zh;Lang.English=!zh;noticeUntil=DateTime.MinValue;
        if(gallery!=null)gallery.SetLanguage(zh);
        UpdateText();Go(active);File.WriteAllText(Preference,zh?"zh":"en");
    }
    internal Hub(string first){
        var pref=Environment.GetEnvironmentVariable("AETHERDESK_LANG");
        if(String.IsNullOrEmpty(pref))pref=ReadSmall(Preference);
        zh=pref=="zh"||(pref!="en"&&CultureInfo.CurrentUICulture.TwoLetterISOLanguageName=="zh");
        Lang.English=!zh;
        StartPosition=FormStartPosition.CenterScreen;AutoScaleMode=AutoScaleMode.None;
        Icon=Icon.ExtractAssociatedIcon(Application.ExecutablePath);
        BackColor=Style.Ground;AutoScroll=true;
        var area=Screen.FromPoint(Cursor.Position).WorkingArea;
        ClientSize=new Size(Math.Max(660,Math.Min(1048,area.Width-36)),Math.Max(390,Math.Min(686,area.Height-64)));
        MinimumSize=new Size(660,380);
        var content=new Surface{MinimumSize=new Size(1048,686)};
        Controls.Add(content);
        Resize+=delegate{content.Size=new Size(Math.Max(1048,ClientSize.Width),Math.Max(686,ClientSize.Height));};
        content.Size=ClientSize;body.Dock=DockStyle.Fill;
        BuildRail();content.Controls.Add(body);content.Controls.Add(rail);
        body.Resize+=(s,e)=>Arrange();
        BuildHome();BuildSettings();
        try{
            // Seed only new profiles. Removing an installed page must stick.
            if(!Directory.Exists(mods.Folder)||!Directory.EnumerateFileSystemEntries(mods.Folder).Any()){
                var marker=Path.Combine(mods.Folder,".initialized");
                if(!File.Exists(marker)&&mods.InstallSample())File.WriteAllText(marker,"1");
            }
        }catch(IOException){}catch(UnauthorizedAccessException){}
        mods.Refresh();UpdateText();Go(first);
        poll.Tick+=(s,e)=>{
            if(WindowState==FormWindowState.Minimized)return;
            ReloadMods();ShowFeedback();UpdateStatus();RefreshUpdates();
            if(active=="home")UpdateScene();
            if(active=="updates")RefreshNotes();
        };
        Shown+=(s,e)=>{
            poll.Start();
#if !PREVIEW
            RequestUpdate(false);
#endif
        };
        FormClosing+=(s,e)=>{
            if(e.CloseReason==CloseReason.UserClosing&&(busy||BusyPhone())){e.Cancel=true;return;}
            poll.Stop();CloseMobile();
        };
        FormClosed+=(s,e)=>{
            poll.Dispose();
            foreach(var image in photos)if(image!=null)image.Dispose();
            if(!home.IsDisposed)home.Dispose();
            if(!settings.IsDisposed)settings.Dispose();
        };
    }
}
