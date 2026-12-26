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
[assembly:AssemblyVersion("0.1.4.0")]

sealed partial class Hub : Form {
    static readonly string Root=AppDomain.CurrentDomain.BaseDirectory;
    static readonly string Preference=Path.Combine(Root,"language.txt");
    static readonly string Updater=Path.Combine(Root,"AetherUpdate.exe");
    static readonly string UpdateOff=Path.Combine(Root,"update-off.txt");
    static readonly string UpdateFile=Path.Combine(Root,@".updates\status.txt");
    static readonly string VersionFile=Path.Combine(Root,"version.txt");
    static readonly Color Ink=QuestPhone.Style.Ink,Muted=QuestPhone.Style.Muted,Accent=QuestPhone.Style.Active;
    readonly Label tag=new Label(),state=new Label(),hint=new Label(),updateNote=new Label();
    readonly CheckBox autoUpdate=new CheckBox();
    readonly Timer poll=new Timer{Interval=1200};
    QuestPhone.ActionButton start,repair,check,quit,lang;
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
    void Error(string text){
#if PREVIEW
        throw new InvalidOperationException(text);
#else
        MessageBox.Show(this,text,"AetherDesk",MessageBoxButtons.OK,MessageBoxIcon.Warning);
#endif
    }
    static bool RunAsAdmin(string path){
        // Honor the Windows compatibility setting for this installation only.
        const string key=@"Software\Microsoft\Windows NT\CurrentVersion\AppCompatFlags\Layers";
        using(var layers=Microsoft.Win32.Registry.CurrentUser.OpenSubKey(key)){
            string flags=layers==null?null:layers.GetValue(path) as string;
            if(flags!=null)foreach(var flag in flags.Split(' ','\t'))
                if(String.Equals(flag,"RUNASADMIN",StringComparison.OrdinalIgnoreCase))return true;
        }
        return false;
    }
    static ProcessStartInfo LaunchInfo(string file,string args,string language){
        string path=Path.Combine(Root,file);
        bool elevate=file=="AetherDesk.exe"&&RunAsAdmin(path);
        var psi=new ProcessStartInfo(path,args){UseShellExecute=elevate,WorkingDirectory=Root};
        if(elevate){
            psi.Verb="runas";
            // ShellExecute has no custom environment block. Only pass a fixed
            // language option for the desktop, leaving --exit unchanged.
            if(args.Length==0)psi.Arguments=language=="zh"?"--lang=zh":"--lang=en";
        }else psi.EnvironmentVariables["AETHERDESK_LANG"]=language;
        return psi;
    }
    void Open(string file,string args=""){
        var psi=LaunchInfo(file,args,zh?"zh":"en");
        try{using(Process.Start(psi)){}}
        catch(System.ComponentModel.Win32Exception ex){
            if(ex.NativeErrorCode!=1223)throw;
            // The user cancelled the UAC dialog. Never start a second copy.
        }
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
        tag.Text="OpenXR     /     v"+(local==""?"0.1.4":local);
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
            case "preference": color=Color.FromArgb(164,75,12);text=T("Could not save the update setting. Check folder permissions.","无法保存更新设置，请检查文件夹的写入权限。");break;
            case "disabled": text=T("Automatic checks are off. You can still check manually.","自动更新已关闭，仍可手动检查。");break;
            case "checking": text=T("Checking GitHub for a newer release…","正在从 GitHub 检查新版本…");break;
            case "current": color=Accent;text=prefix+T("Up to date.","已是最新版本。");break;
            case "downloading": text=prefix+T("Downloading and verifying update…","正在下载并校验更新…");break;
            case "hot": color=Accent;text=prefix+T("Live update ready. Release the triggers and grips to load it.","热更新已就绪，松开扳机和握把即可加载。");break;
            case "pending": color=Accent;text=prefix+T("Ready to install after you close VR, the phone assistant and this window.","已准备好更新。退出 VR 桌面、手机助手和本窗口后自动安装。");break;
            case "mixed": color=Accent;text=prefix+T("Live update ready. Close VR, the phone assistant and this window to finish.","热更新已就绪。其余部分会在退出 VR 桌面、手机助手和本窗口后安装。");break;
            case "applying": color=Accent;text=prefix+T("Installing verified files…","正在安装已校验的文件…");break;
            case "error": color=Color.FromArgb(164,75,12);text=T("Update failed. Check your connection and try again.","更新未完成，请检查网络后重试。");break;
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
    [STAThread] static int Main(string[] args){
        if(args.Length==1&&args[0]=="--verify-runtime")return Installed()?0:1;
        Application.EnableVisualStyles();Application.SetCompatibleTextRenderingDefault(false);
        var page=args.Length==1?args[0]:"";
        using(var app=new Hub(page=="--screenshots"?"screenshots":page=="--plugins"?"plugins":page=="--phone"?"phone":"home"))
            Application.Run(app);
        return 0;
    }
}
