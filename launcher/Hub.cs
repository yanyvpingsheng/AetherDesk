using System;
using System.IO;
using System.Drawing;
using System.Diagnostics;
using System.Globalization;
using System.Threading.Tasks;
using System.Windows.Forms;
using System.Reflection;
[assembly:AssemblyTitle("AetherDesk")]
[assembly:AssemblyProduct("AetherDesk")]
[assembly:AssemblyVersion("0.1.1.0")]

sealed class Hub : Form {
    static readonly string Root=AppDomain.CurrentDomain.BaseDirectory;
    static readonly string Preference=Path.Combine(Root,"language.txt");
    static readonly string Updater=Path.Combine(Root,"AetherUpdate.exe");
    static readonly string UpdateOff=Path.Combine(Root,"update-off.txt");
    static readonly string UpdateFile=Path.Combine(Root,@".updates\status.txt");
    static readonly string VersionFile=Path.Combine(Root,"version.txt");
    static readonly Color Ground=Color.FromArgb(16,25,44), Ink=Color.FromArgb(242,247,255),
        Muted=Color.FromArgb(171,194,220), PanelColor=Color.FromArgb(31,47,73), Accent=Color.FromArgb(113,237,215);
    readonly Label tag=new Label(),state=new Label(),hint=new Label(),detail=new Label();
    readonly Button start=new Button(),phone=new Button(),guide=new Button(),repair=new Button(),
                    quit=new Button(),lang=new Button(),folder=new Button(),check=new Button();
    readonly Label updateTitle=new Label(),updateNote=new Label();
    readonly CheckBox autoUpdate=new CheckBox();
    readonly Timer poll=new Timer{Interval=1200};
    bool zh,busy,sending,launchFailed,preferenceFailed;
    DateTime checkUntil;
    string T(string en,string cn){return zh?cn:en;}
    static bool Installed(){
        foreach(string file in new[]{@"tools\adb.exe",@"tools\AdbWinApi.dll",@"tools\AdbWinUsbApi.dll",
                                     @"Link工具\辅助屏\avcodec-61.dll",@"Link工具\辅助屏\avutil-59.dll",
                                     @"Link工具\辅助屏\swresample-5.dll",@"Link工具\辅助屏\scrcpy-server",
                                     @"Link工具\scrcpy-server",@"Link工具\VR\openxr_loader.dll"})
            if(!File.Exists(Path.Combine(Root,file)))return false;
        return true;
    }
    void Place(Control c,int x,int y,int w,int h,int px,Color color,bool bold=false){
        c.SetBounds(x,y,w,h);c.ForeColor=color;c.BackColor=Ground;
        c.Font=new Font("Microsoft YaHei UI",px,bold?FontStyle.Bold:FontStyle.Regular,GraphicsUnit.Pixel);
        var l=c as Label;
        if(l!=null){l.TextAlign=ContentAlignment.MiddleLeft;l.UseMnemonic=false;}
        Controls.Add(c);
    }
    void Action(Button b,int x,int y,int w,int h,Action fn,bool main=false){
        Place(b,x,y,w,h,main?17:14,main?Ground:Ink,true);
        b.Cursor=Cursors.Hand;b.BackColor=main?Accent:PanelColor;b.FlatStyle=FlatStyle.Flat;b.FlatAppearance.BorderSize=0;
        b.Click+=(s,e)=>{try{fn();}catch{Error(T("Could not complete this action. Check the installation folder.","操作未完成，请检查安装目录。"));}};
    }
    void Error(string text){MessageBox.Show(this,text,"AetherDesk",MessageBoxButtons.OK,MessageBoxIcon.Warning);}
    void Open(string file,string args=""){
        var psi=new ProcessStartInfo(Path.Combine(Root,file),args){UseShellExecute=false,WorkingDirectory=Root};
        psi.EnvironmentVariables["AETHERDESK_LANG"]=zh?"zh":"en";
        using(Process.Start(psi)){}
    }
    // The worker atomically replaces these small files. Read without locking it
    // out, and never display raw file contents, command lines or network errors.
    static string ReadSmall(string path){
        try{
            if(!File.Exists(path))return "";
            using(var f=new FileStream(path,FileMode.Open,FileAccess.Read,FileShare.ReadWrite|FileShare.Delete)){
                if(f.Length>512)return "";
                using(var r=new StreamReader(f,System.Text.Encoding.UTF8)){
                    var buf=new char[512];
                    return new string(buf,0,r.ReadBlock(buf,0,buf.Length)).Trim();
                }
            }
        }catch(IOException){}catch(UnauthorizedAccessException){}
        return "";
    }
    static string VersionLabel(string value){
        string s=value.Trim().TrimStart('v','V');
        Version v;
        if(s.Length>20||!Version.TryParse(s,out v)||v.Build<0||v.Revision>=0||v.ToString()!=s)return "";
        return s;
    }
    static bool StaleProgress(){
        // A process that was interrupted must not leave Check now disabled.
        try{return DateTime.UtcNow-File.GetLastWriteTimeUtc(UpdateFile)>TimeSpan.FromMinutes(5);}
        catch(IOException){return true;}catch(UnauthorizedAccessException){return true;}
    }
    void RefreshUpdates(){
        string local=VersionLabel(ReadSmall(VersionFile));
        tag.Text=T("Spatial desktop","以太桌面")+"   /   OpenXR   •   "+(local==""?"0.1.1":local);
        bool available=File.Exists(Updater),enabled=available&&!File.Exists(UpdateOff);
        autoUpdate.Checked=enabled;
        autoUpdate.Enabled=available&&!sending;
        string[] rows=ReadSmall(UpdateFile).Split('\n');
        string stateName=rows[0].Trim(),remote=rows.Length>1?VersionLabel(rows[1]):"";
        string prefix=remote==""?"":"v"+remote+"   ·   ";
        if(!available)stateName="dev";
        else if(preferenceFailed)stateName="preference";
        else if(launchFailed)stateName="error";
        else if(DateTime.UtcNow<checkUntil)stateName="checking";
        else if((stateName=="checking"||stateName=="downloading"||stateName=="applying")&&StaleProgress())
            stateName=enabled?"error":"disabled";
        else if(stateName=="disabled"&&enabled)stateName="idle";
        else if(!enabled&&(stateName=="idle"||stateName==""))stateName="disabled";
        bool working=stateName=="checking"||stateName=="downloading"||stateName=="applying";
        check.Enabled=available&&!sending&&!working;
        Color color=Muted;
        string text;
        switch(stateName){
            case "dev": text=T("Developer build. GitHub updates are unavailable.","开发构建，未启用 GitHub 更新。");break;
            case "preference": color=Color.FromArgb(255,199,115);text=T("Could not save the update setting. Check folder permissions.","无法保存更新设置，请检查文件夹的写入权限。");break;
            case "disabled": text=T("Automatic checks are off. You can still check manually.","自动更新已关闭，仍可手动检查。");break;
            case "checking": text=T("Checking GitHub for a newer release…","正在从 GitHub 检查新版本…");break;
            case "current": color=Accent;text=prefix+T("Up to date.","已是最新版本。");break;
            case "downloading": text=prefix+T("Downloading and verifying update…","正在下载并校验更新…");break;
            case "hot": color=Accent;text=prefix+T("Live update ready. Release the triggers and grips to load it.","热更新已就绪，松开扳机和握把即可加载。");break;
            case "pending": color=Accent;text=prefix+T("Ready to install after you close VR, the phone assistant and this window.","已准备好更新。退出 VR 桌面、手机助手和本窗口后自动安装。");break;
            case "mixed": color=Accent;text=prefix+T("Live update ready. Close VR, the phone assistant and this window to finish.","热更新已就绪。其余部分会在退出 VR 桌面、手机助手和本窗口后安装。");break;
            case "applying": color=Accent;text=prefix+T("Installing verified files…","正在安装已校验的文件…");break;
            case "error": color=Color.FromArgb(255,199,115);text=T("Update failed. Check your connection and try again.","更新未完成，请检查网络后重试。");break;
            default: text=T("Compatible updates can load while your VR desktop is running.","兼容的功能和插件可在 VR 桌面运行时直接更新。");break;
        }
        updateNote.ForeColor=color;updateNote.Text=text;
    }
    async void RequestUpdate(bool manual){
        if(sending||!File.Exists(Updater))return;
        sending=true;launchFailed=preferenceFailed=false;
        checkUntil=manual?DateTime.UtcNow.AddSeconds(1.5):DateTime.MinValue;
        RefreshUpdates();
        try{
            var psi=new ProcessStartInfo(Updater,manual?"--check":"--watch"){
                UseShellExecute=false,CreateNoWindow=true,WindowStyle=ProcessWindowStyle.Hidden,WorkingDirectory=Root};
            await Task.Run(()=>{using(Process.Start(psi)){}});
        }catch{launchFailed=true;}
        finally{sending=false;if(!IsDisposed&&!Disposing)RefreshUpdates();}
    }
    void ChangeUpdates(){
        try{
            if(autoUpdate.Checked)File.Delete(UpdateOff);
            else using(File.Open(UpdateOff,FileMode.OpenOrCreate,FileAccess.Write,FileShare.Read)){}
            RequestUpdate(false);
        }catch{preferenceFailed=true;RefreshUpdates();}
    }
    void UpdateText(){
        bool ready=Installed();
        updateTitle.Text=T("GitHub updates","GitHub 更新");
        check.Text=T("Check now","立即检查");
        autoUpdate.Text=T("Automatic updates","自动更新");
        RefreshUpdates();
        lang.Text=T("简体中文","English");
        state.Text=busy?T("Preparing Android tools…","正在准备安卓组件…"):ready?T("Android tools ready","安卓组件已就绪"):T("Set up Android tools","首次使用，请安装安卓组件");
        state.ForeColor=busy||ready?Accent:Color.FromArgb(255,199,115);
        hint.Text=busy?T("Downloading and verifying the official scrcpy packages. Keep this window open.","正在下载并校验官方 scrcpy 组件，请保持窗口开启。"):ready?
          T("Connect one Quest by USB, allow debugging, then enter wired Quest Link.","通过 USB 连接一台 Quest，允许调试，再进入有线 Quest Link。"):
          T("Download ADB and video tools from GitHub (about 17 MiB). Files stay in this folder.","从 GitHub 下载 ADB 和投屏组件，约 17 MiB。运行文件保存在本目录。");
        detail.Text=T("The F-Droid catalog also needs Java 17 or later. See the guide for setup and controls.","F-Droid 目录还需要 Java 17 或更高版本。安装与手柄操作详见使用指南。");
        start.Text=ready?T("Start VR desktop","进入 VR 桌面"):T("Download && prepare","下载并安装组件");
        phone.Text=T("Connect phone","连接安卓手机");guide.Text=T("Guide","使用指南");
        repair.Text=T("Verify tools","校验组件");quit.Text=T("Stop VR","退出 VR");
        folder.Text=T("Open folder","打开文件夹");
        phone.Enabled=ready&&!busy;start.Enabled=repair.Enabled=!busy;
    }
    async void Restore(){
        if(busy)return;
        busy=true;UpdateText();
        try{
            var pi=new ProcessStartInfo(Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.System),@"WindowsPowerShell\v1.0\powershell.exe"),
                "-NoProfile -NonInteractive -ExecutionPolicy RemoteSigned -File \"scripts\\Dependencies.ps1\" -Runtime -Destination \".\""){
                    UseShellExecute=false,CreateNoWindow=true,WorkingDirectory=Root,RedirectStandardError=true};
            using(var p=Process.Start(pi)){
                var error=p.StandardError.ReadToEndAsync();
                await Task.Run(()=>p.WaitForExit());
                await error;
                if(p.ExitCode!=0||!Installed())Error(T("Setup failed. See docs/USAGE.md for the manual command.","安装失败，请查看 docs/USAGE.md 中的手动安装方法。"));
            }
        }catch{Error(T("Could not start setup. See docs/USAGE.md.","未能启动组件安装，请查看 docs/USAGE.md。"));}
        finally{busy=false;UpdateText();}
    }
    Hub(){
        var pref=Environment.GetEnvironmentVariable("AETHERDESK_LANG");
        if(String.IsNullOrEmpty(pref))pref=ReadSmall(Preference);
        zh=pref=="zh"||(pref!="en"&&CultureInfo.CurrentUICulture.TwoLetterISOLanguageName=="zh");
        Text="AetherDesk";FormBorderStyle=FormBorderStyle.FixedSingle;MaximizeBox=false;StartPosition=FormStartPosition.CenterScreen;
        Icon=Icon.ExtractAssociatedIcon(Application.ExecutablePath);
        BackColor=Ground;ClientSize=new Size(606,548);AutoScaleMode=AutoScaleMode.None;
        var logo=new PictureBox{Image=Icon.ToBitmap(),SizeMode=PictureBoxSizeMode.Zoom};
        Place(logo,30,30,56,56,14,Ink);
        Place(new Label{Text="AetherDesk"},100,23,330,42,29,Ink,true);
        Place(tag,102,64,350,26,14,Muted);
        Action(lang,460,36,116,37,()=>{zh=!zh;UpdateText();File.WriteAllText(Preference,zh?"zh":"en");});
        Place(new Label(),30,113,546,1,10,Ink);Controls[Controls.Count-1].BackColor=PanelColor;
        Place(state,30,131,540,31,19,Ink,true);Place(hint,30,163,546,54,15,Muted);
        Action(start,30,230,321,56,()=>{if(!Installed())Restore();else Open("AetherDesk.exe");},true);
        Action(phone,363,230,213,56,()=>Open("AetherPhone.exe"));
        Action(folder,30,302,142,43,()=>Process.Start(new ProcessStartInfo(Root){UseShellExecute=true}));
        Action(guide,182,302,112,43,()=>Process.Start(Path.Combine(Environment.SystemDirectory,"notepad.exe"),"\""+Path.Combine(Root,@"docs\USAGE.md")+"\""));
        Action(repair,304,302,148,43,Restore);
        Action(quit,462,302,114,43,()=>Open("AetherDesk.exe","--exit"));
        Place(detail,30,362,546,52,13,Muted);
        Place(new Label(),30,427,546,1,10,Ink);Controls[Controls.Count-1].BackColor=PanelColor;
        Place(updateTitle,30,440,192,40,18,Ink,true);
        Place(autoUpdate,232,440,177,40,14,Ink);
        autoUpdate.Cursor=Cursors.Hand;autoUpdate.FlatStyle=FlatStyle.Flat;
        autoUpdate.Click+=(s,e)=>ChangeUpdates();
        Action(check,420,440,156,40,()=>RequestUpdate(true));
        Place(updateNote,30,484,546,51,14,Muted);
        poll.Tick+=(s,e)=>RefreshUpdates();
        Shown+=(s,e)=>{poll.Start();RequestUpdate(false);};
        FormClosed+=(s,e)=>poll.Dispose();
        FormClosing+=(s,e)=>{if(busy&&e.CloseReason==CloseReason.UserClosing)e.Cancel=true;};
        UpdateText();
    }
    [STAThread] static int Main(string[] args){
        if(args.Length==1&&args[0]=="--verify-runtime")return Installed()?0:1;
        Application.EnableVisualStyles();Application.SetCompatibleTextRenderingDefault(false);
        Application.Run(new Hub());return 0;
    }
}
