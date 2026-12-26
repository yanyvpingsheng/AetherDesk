using System;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Threading;
using System.Text.RegularExpressions;
using System.Collections.Generic;

// The host owns the Android overlay's stdin lease. Video belongs exclusively
// to the OpenXR client. Leaving the desktop never tears down an active app.
internal sealed partial class Device {
    const string Spec="480x768/192,own_content_only";
    Process lease;
    bool owns;
    public bool HasLease {
        get {
#if HOST_TEST
            return owns;
#else
            return owns && lease!=null && !lease.HasExited;
#endif
        }
    }
    internal static bool Id(string s){
        int n;return !String.IsNullOrEmpty(s)&&Regex.IsMatch(s,@"\A[1-9][0-9]*\z")&&Int32.TryParse(s,out n)&&n>0;
    }
    internal static string FindOverlay(string listing){
        var found=Regex.Matches(listing,@"(?m)^\s*mBaseDisplayInfo=DisplayInfo\{[^\r\n]*?displayId ([1-9]\d*)""[^\r\n]*FLAG_TRUSTED[^\r\n]*real 480 x 768,[^\r\n]*rotation 0, state ON, type OVERLAY, uniqueId ""overlay:1""[^\r\n]*density 192 ");
        return found.Count==1 && Id(found[0].Groups[1].Value)?found[0].Groups[1].Value:"";
    }
    internal static bool Staging(string listing,string id) {
        return Id(id) && Regex.IsMatch(listing,@"(?m)^\s*mBaseDisplayInfo=DisplayInfo\{""Quest2-(?:YYB|Apps)-[\d-]+"", displayId "+id+@"""");
    }
    string DisplayList(){return Shell("dumpsys display | grep mBaseDisplayInfo | grep -E 'type OVERLAY|Quest2-' || true");}
    void VerifyDisplay(){
        if(!Attached || !Id(Panel) || FindOverlay(DisplayList())!=Panel ||
           Shell("settings get global overlay_display_devices").Trim()!=Spec ||
           Shell("am get-current-user").Trim()!="0")
            throw new IOException("安卓辅助屏已变化，请检查连接。");
    }
    public bool PanelEmpty{
        get {
            if(!Attached)return true;
            VerifyDisplay();
            return !Regex.IsMatch(Shell("am stack list"),@"(?m)^RootTask id=\d+ [^\r\n]*displayId="+Panel+@" userId=");
        }
    }
    public void DetachLost(){
        if(HasLease&&Panel!="")return;
        Release();
    }
    void StartLease(){
        if(HasLease)return;
        if(lease!=null)Release();
        owns=false;Panel=Active="";myTasks.Clear();
#if HOST_TEST
        HostTests.Acquire();owns=true;
#else
        string command="if [ $(settings get global overlay_display_devices) != null ]; then echo busy; exit 1; fi; "+
            "cleanup() { if [ $(settings get global overlay_display_devices) = "+Spec+" ]; then settings delete global overlay_display_devices >/dev/null; fi; }; "+
            "trap cleanup EXIT; trap 'exit 0' HUP TERM INT; "+
            "settings put global overlay_display_devices "+Spec+" && echo ready; read line; exit 0";
        var pi=Config(Adb,"-s "+Serial+" shell -T \""+command+"\"");
        pi.RedirectStandardInput=pi.RedirectStandardOutput=pi.RedirectStandardError=true;
        lease=Process.Start(pi);
        var reply=lease.StandardOutput.ReadLineAsync();
        if(!reply.Wait(4500))throw new IOException("建立安卓辅助屏超时。");
        if(reply.Result=="busy")throw new IOException("已有安卓辅助屏，请先退出旧窗口。");
        if(reply.Result!="ready")throw new IOException("无法创建安卓辅助屏，请检查 USB 调试。");
        owns=true;
        Thread.Sleep(650);
#endif
    }
    void Release(){
#if HOST_TEST
        if(owns)HostTests.Release();
#endif
        if(lease!=null){
            try{
                if(!lease.HasExited){
                    lease.StandardInput.WriteLine("stop");
                    lease.StandardInput.Close();
                    lease.WaitForExit(3000);
                }
            }catch{}
            // Never clear a newer display after replugging the cable.
            try{
                if(owns && lease.HasExited && Id(Panel) &&
                    Shell("settings get global overlay_display_devices").Trim()==Spec &&
                    FindOverlay(DisplayList())==Panel &&
                    !Regex.IsMatch(Shell("am stack list"),@"(?m)^RootTask id=\d+ [^\r\n]*displayId="+Panel+@" userId="))
                    Shell("settings delete global overlay_display_devices");
            }catch{}
            lease.Dispose();lease=null;
        }
        owns=false;Panel=Active="";myTasks.Clear();
    }
    void OpenPanel(){
        if(Stopping)return;
        try{
            StartLease();
            for(int i=0;i<14;i++){
                Panel=FindOverlay(DisplayList());
                if(Panel!="")break;
                Thread.Sleep(220);
            }
            if(Panel==""||Stopping)throw new IOException("未检测到有效的安卓辅助屏。");
            VerifyDisplay();
        }catch{Release();throw;}
    }
    public bool EndIdle(){
        if(Attached&&!PanelEmpty)return false;
        Release();
        return true;
    }
    // Reject arbitrary display ids and shell arguments. Only this project's
    // transient staging displays may participate in an upgrade or handoff.
    public void Migrate(string source){
        if(!Id(source)||source==Panel||!Staging(DisplayList(),source))
            throw new IOException("找不到指定的临时屏幕。");
        var tasks=ReadTasks().Where(t=>t.Display==source).ToList();
        if(tasks.Count==0 || tasks.Any(t=>t.App!=t.Top || !Apps.Any(a=>a.Package==t.App)))
            throw new IOException("没有可接回的应用，已保留临时屏幕。");
        if(Attached&&!PanelEmpty)throw new IOException("当前辅助屏正在使用。");
        if(!Attached)Connect();
        VerifyDisplay();
        var target=tasks.FirstOrDefault(x=>x.Visible)??tasks.First();
        foreach(var t in tasks.OrderBy(x=>x.Visible)){
            if(!Staging(DisplayList(),source)||!ReadTasks().Any(now=>now.Id==t.Id&&now.Display==source&&now.App==t.App&&now.Top==t.Top))
                throw new IOException("临时屏幕内的任务已变化。");
            Place(t);Active=t.App;
        }
        for(int i=0;i<18;i++){
            var now=ReadTasks();
            if(tasks.All(t=>now.Any(a=>a.Id==t.Id&&a.Display==Panel&&a.App==t.App)) &&
               now.Any(a=>a.Id==target.Id&&a.Display==Panel&&a.Visible)){
                Active=target.App;return;
            }
            Thread.Sleep(150);
        }
        throw new IOException("接回应用超时，请保留临时屏幕。");
    }
    public void Export(string dest){
        VerifyDisplay();
        if(!Id(dest)||dest==Panel||!Staging(DisplayList(),dest))throw new IOException("目标临时屏幕无效。");
        var listing=ReadTasks();
        var tasks=listing.Where(x=>x.Display==Panel).ToList();
        if(listing.Any(t=>t.Display==dest)||tasks.Count==0||tasks.Any(t=>t.App!=t.Top||!myTasks.ContainsKey(t.App)||myTasks[t.App]!=t.Id||!Apps.Any(a=>a.Package==t.App)))
            throw new IOException("仅可转移当前辅助屏的已知任务。");
        foreach(var t in tasks.OrderBy(x=>x.Visible)){
            VerifyDisplay();
            if(!Staging(DisplayList(),dest)||!ReadTasks().Any(x=>x.Id==t.Id&&x.Display==Panel&&x.App==t.App&&x.Top==t.Top))
                throw new IOException("准备转移的应用已变化。");
            string answer=Shell("am display move-stack "+t.Id+" "+dest);
            if(answer.Contains("Error")||answer.Contains("Exception"))throw new IOException("无法转移应用。");
        }
        for(int i=0;i<18;i++){
            var now=ReadTasks();
            if(tasks.All(t=>now.Any(a=>a.Id==t.Id&&a.Display==dest&&a.App==t.App)) && EndIdle())return;
            Thread.Sleep(150);
        }
        throw new IOException("应用转移未完成。");
    }
}
