using System;
using System.IO;
using System.Reflection;
using System.Diagnostics;
using System.Globalization;
using System.Threading;
using System.Windows.Forms;
using System.ComponentModel;
[assembly:AssemblyTitle("AetherDesk Update")]
[assembly:AssemblyProduct("AetherDesk")]
[assembly:AssemblyVersion("0.1.1.0")]

internal sealed class Update {
    const string Request=".updates/check", Status=".updates/status.txt";
    readonly Install disk;
    bool interactive;
    Update(Install install,bool show){disk=install;interactive=show;}
    static string T(string en,string zh){return CultureInfo.CurrentUICulture.TwoLetterISOLanguageName=="zh"?zh:en;}
    static void Message(string text){MessageBox.Show(text,"AetherDesk",MessageBoxButtons.OK,MessageBoxIcon.Information);}
    void Report(string code,string version=""){
        var value=code+"\n"+version+"\n";
        if(disk.Text(Status)!=value)disk.WriteText(Status,value);
    }
    bool Running(string key){
        var path=disk.PathFor(key);
        var list=Process.GetProcessesByName(Path.GetFileNameWithoutExtension(path));
        try{
            foreach(var app in list){
                try{
                    if(string.Equals(app.MainModule.FileName,path,StringComparison.OrdinalIgnoreCase))return true;
                }catch(InvalidOperationException){}catch(Win32Exception){return true;}
            }
        }finally{foreach(var app in list)app.Dispose();}
        return false;
    }
    bool MainOpen(){return Running("AetherHub.exe")||Running("AetherDesk.exe");}
    bool HelpersOpen(UpdatePlan plan){
        foreach(var path in new[]{"AetherPhone.exe","Link工具/VR/Host.exe","Link工具/VR/Apk.exe"})
            if(Running(path)&&plan.Changes(path))return true;
        return false;
    }
    bool Enabled(){return !File.Exists(disk.PathFor("update-off.txt"));}
    bool Requested(){
        if(!File.Exists(disk.PathFor(Request)))return false;
        disk.Delete(Request);return true;
    }
    UpdatePlan Check(bool manual,UpdatePlan waiting){
        Report("checking");
        var installed=waiting==null?disk.Current():new Version(waiting.Release.Version);
        Feed feed=Feed.Latest(installed);
        if(feed==null){
            if(waiting==null){
                Report("current",installed.ToString());
                if(interactive)Message(T("AetherDesk is up to date.","以太桌面已是最新版本。"));
            }
            return null;
        }
        if(!manual&&!Enabled())return null;
        Report("downloading",feed.Version);
        var zip=feed.Download();
        if(!manual&&!Enabled())return null;
        var plan=new UpdatePlan(disk,feed,zip);
        plan.Stage(zip);
        return plan;
    }
    void DiscardBadPending(){
        // Keep the last good installation. Never treat an unpacked cache as trusted.
        disk.Delete(Install.Pending);
    }
    int Loop(bool once){
        UpdatePlan pending=null;
        bool changed=false,failed=false,automatic=false,waited=false,deferred=false,first=true;
        DateTime next=DateTime.MinValue;
        try{pending=UpdatePlan.Resume(disk);}
        catch(InvalidDataException){DiscardBadPending();}
        catch(System.Security.Cryptography.CryptographicException){DiscardBadPending();}
        // A previous download can finish before any network I/O. Keep polling
        // for newer live changes even if an older core must wait for exit.
        if(pending!=null){automatic=Enabled();next=DateTime.UtcNow.AddHours(1);}
        for(;;){
            bool enabled=Enabled(),manual=Requested();
            bool open=MainOpen();
            bool switchedOff=!enabled&&(first||automatic);
            first=false;
            if(enabled&&!automatic)next=DateTime.MinValue;
            automatic=enabled;
            if(manual||(enabled&&(open||pending==null)&&DateTime.UtcNow>=next)){
                try{
                    var newer=Check(manual,pending);
                    if(newer!=null){
                        var older=pending;pending=newer;waited=false;
                        if(older!=null)try{disk.Delete(older.CachePath);}catch(IOException){}
                    }else if(!manual&&!Enabled()&&pending==null)Report("disabled");
                    failed=false;
                    next=DateTime.UtcNow.AddHours(1);
                }catch(Exception){
                    failed=true;Report("error");
                    if(interactive)Message(T("The update could not be verified or downloaded. Try again later.","未能下载或验证更新，请稍后重试。"));
                    next=DateTime.UtcNow.AddMinutes(15);
                }
                interactive=interactive&&pending!=null;
            } else if(pending==null&&switchedOff)Report("disabled");
            open=MainOpen();
            if(pending!=null){
                string v=pending.Release.Version;
                if(!waited){
                    changed|=pending.PublishLive();
                    deferred=pending.NeedsExit;
                    waited=true;
                }
                if(!deferred||(!open&&!HelpersOpen(pending))){
                    if(deferred)Report("applying",v);
                    // Reload and verify cached bytes before a deferred commit.
                    if(deferred){
                        var again=UpdatePlan.Resume(disk);
                        if(again==null||again.Release.Version!=v||again.Release.Hash!=pending.Release.Hash)
                            throw new InvalidDataException("Staged update changed.");
                        if(MainOpen()||HelpersOpen(again)){Thread.Sleep(1500);continue;}
                        pending=again;
                    }
                    pending.Complete();
                    Report(changed&&!deferred?"hot":"current",v);
                    if(interactive)Message(T("Updated to v","已更新到 v")+v);
                    if(deferred)return 0;
                    pending=null;changed=false;waited=false;interactive=false;failed=false;
                    next=DateTime.UtcNow.AddHours(1);
                }else{
                    Report(changed?"mixed":"pending",v);
                    if(interactive){
                        Message(T("Update verified. Close the desktop, hub and phone helper when convenient to finish.",
                                  "更新已验证。方便时退出桌面、启动器和手机助手，即可自动完成安装。"));
                        interactive=false;
                    }
                }
            }
            // No scheduled tasks, login items or always-on Windows service.
            if(once)return failed?1:0;
            if(!open&&pending==null)return failed?1:0;
            Thread.Sleep(open?2000:4000);
        }
    }
    [STAThread] static int Main(string[] args){
        bool interactive=args.Length==0;
        if(!interactive&&(args.Length!=1||(args[0]!="--watch"&&args[0]!="--check"&&args[0]!="--once")))return 2;
        Update worker=null;
        try{
            var disk=new Install(AppDomain.CurrentDomain.BaseDirectory);
            var installed=disk.Current();
            if(interactive&&MessageBox.Show(T("Check GitHub for updates to this copy of AetherDesk v","检查 GitHub 并更新当前以太桌面 v")+
                installed+"?\n\n"+disk.Root,"AetherDesk",MessageBoxButtons.OKCancel,MessageBoxIcon.Question)!=DialogResult.OK)return 0;
            Directory.CreateDirectory(disk.PathFor(".updates"));
            if(interactive||args[0]!="--watch")disk.WriteText(Request,"check");
            FileStream owner;
            try{owner=File.Open(disk.PathFor(".updates/worker.lock"),FileMode.OpenOrCreate,FileAccess.ReadWrite,FileShare.None);}
            catch(IOException){
                if(interactive)Message(T("Check the update status in AetherHub.","请在启动器中查看更新状态。"));
                return 0;
            }
            using(owner){
                worker=new Update(disk,interactive);
                return worker.Loop(!interactive&&args[0]=="--once");
            }
        }catch(Exception){
            if(worker!=null)try{worker.Report("error");}catch{}
            if(interactive)Message(T("Place AetherUpdate.exe next to AetherDesk.exe in a writable folder. If necessary, close the app and try again.",
                                     "请把 AetherUpdate.exe 放到可写的 AetherDesk.exe 同级目录。如已放好，请退出应用后重试。"));
            return 1;
        }
    }
}
