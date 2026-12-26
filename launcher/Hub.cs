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
[assembly:AssemblyVersion("0.1.0.0")]

sealed class Hub : Form {
    static readonly string Root=AppDomain.CurrentDomain.BaseDirectory;
    static readonly string Preference=Path.Combine(Root,"language.txt");
    static readonly Color Ground=Color.FromArgb(16,25,44), Ink=Color.FromArgb(242,247,255),
        Muted=Color.FromArgb(171,194,220), PanelColor=Color.FromArgb(31,47,73), Accent=Color.FromArgb(113,237,215);
    readonly Label tag=new Label(),state=new Label(),hint=new Label(),detail=new Label();
    readonly Button start=new Button(),phone=new Button(),guide=new Button(),repair=new Button(),
                    quit=new Button(),lang=new Button(),folder=new Button();
    bool zh,busy;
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
        b.Click+=(s,e)=>{try{fn();}catch(Exception ex){Error(ex.Message);}};
    }
    void Error(string text){MessageBox.Show(this,text,"AetherDesk",MessageBoxButtons.OK,MessageBoxIcon.Warning);}
    void Open(string file,string args=""){
        var psi=new ProcessStartInfo(Path.Combine(Root,file),args){UseShellExecute=false,WorkingDirectory=Root};
        psi.EnvironmentVariables["AETHERDESK_LANG"]=zh?"zh":"en";
        Process.Start(psi);
    }
    void UpdateText(){
        bool ready=Installed();
        tag.Text=T("Spatial desktop   /   OpenXR   •   0.1.0","以太桌面   /   OpenXR   •   0.1.0");
        lang.Text=T("简体中文","English");
        state.Text=busy?T("Preparing Android tools…","正在准备安卓组件…"):ready?T("Android tools ready","安卓组件已就绪"):T("Set up Android tools","首次使用，请安装安卓组件");
        state.ForeColor=busy||ready?Accent:Color.FromArgb(255,199,115);
        hint.Text=busy?T("Downloading and verifying the official scrcpy packages. Keep this window open.","正在下载并校验官方 scrcpy 组件，请保持窗口开启。"):ready?
          T("Connect one Quest by USB, allow debugging, then enter wired Quest Link.","通过 USB 连接一台 Quest，允许调试，再进入有线 Quest Link。"):
          T("Download ADB and video tools from GitHub (about 17 MiB). Files stay in this folder.","从 GitHub 下载 ADB 和投屏组件，约 17 MiB。运行文件保存在本目录。");
        detail.Text=T("The F-Droid catalog also needs Java 17 or later. See the guide for setup and controls.","F-Droid 目录还需要 Java 17 或更高版本。安装与手柄操作详见使用指南。");
        start.Text=ready?T("Start VR desktop","进入 VR 桌面"):T("Download & prepare","下载并安装组件");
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
                string msg=await error;
                if(p.ExitCode!=0||!Installed())Error(T("Setup failed. See docs/USAGE.md for the manual command.","安装失败，请查看 docs/USAGE.md 中的手动安装方法。")+"\n\n"+msg.Substring(0,Math.Min(msg.Length,520)));
            }
        }catch(Exception e){Error(e.Message);}
        finally{busy=false;UpdateText();}
    }
    Hub(){
        var pref=Environment.GetEnvironmentVariable("AETHERDESK_LANG");
        if(String.IsNullOrEmpty(pref)&&File.Exists(Preference))pref=File.ReadAllText(Preference).Trim();
        zh=pref=="zh"||(pref!="en"&&CultureInfo.CurrentUICulture.TwoLetterISOLanguageName=="zh");
        Text="AetherDesk";FormBorderStyle=FormBorderStyle.FixedSingle;MaximizeBox=false;StartPosition=FormStartPosition.CenterScreen;
        Icon=Icon.ExtractAssociatedIcon(Application.ExecutablePath);
        BackColor=Ground;ClientSize=new Size(606,435);AutoScaleMode=AutoScaleMode.None;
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
        FormClosing+=(s,e)=>{if(busy&&e.CloseReason==CloseReason.UserClosing)e.Cancel=true;};
        UpdateText();
    }
    [STAThread] static int Main(string[] args){
        if(args.Length==1&&args[0]=="--verify-runtime")return Installed()?0:1;
        Application.EnableVisualStyles();Application.SetCompatibleTextRenderingDefault(false);
        Application.Run(new Hub());return 0;
    }
}
