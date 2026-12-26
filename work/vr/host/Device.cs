using System;
using System.IO;
using System.Text;
using System.Text.RegularExpressions;
using System.Linq;
using System.Diagnostics;
using System.Threading;
using System.Collections.Generic;

internal sealed partial class Device {
    static readonly string Adb=AdbTools.Exe;
    internal AdbTools.Profile Profile;
    string Serial {get{if(Profile==null)throw new IOException("请连接一台 Quest 并允许 USB 调试。");return Profile.Serial;}}
    public string Panel="", Active="";
    public volatile bool Stopping=false;
    public List<AppEntry> Apps=new List<AppEntry>();
    string signature;
    DateTime nextScan, nextTrim;
    public int AvailableMB;
    public bool CatalogReady;
    public bool LowMemory {get{return AvailableMB>0 && AvailableMB<1280;}}
    readonly Dictionary<string,string> myTasks=new Dictionary<string,string>();
    public bool Attached {get{return HasLease && Panel!="" && Panel!="0";}}
    static ProcessStartInfo Config(string file,string args) {
        var psi=new ProcessStartInfo(file,args) {UseShellExecute=false,CreateNoWindow=true,WorkingDirectory=Path.GetDirectoryName(file)};
        psi.EnvironmentVariables["ADB"]=Adb;
        return psi;
    }
    static string Run(string exe,string cmd,int limit) {
        var pi=Config(exe,cmd);
        pi.RedirectStandardOutput=pi.RedirectStandardError=true;
        pi.StandardOutputEncoding=pi.StandardErrorEncoding=Encoding.UTF8;
        using(var p=Process.Start(pi)) {
            var r=p.StandardOutput.ReadToEndAsync();var e=p.StandardError.ReadToEndAsync();
            if(!p.WaitForExit(limit)) { try{p.Kill();}catch{} throw new IOException("头显未响应，请检查 USB 连接。"); }
            if(p.ExitCode!=0) throw new IOException(e.Result.Contains("unauthorized")?"请在头显中允许 USB 调试。":"无法连接，请检查数据线和 USB 调试。");
            return r.Result;
        }
    }
    string Shell(string cmd) {
        if(Stopping) throw new OperationCanceledException();
#if HOST_TEST
        return HostTests.Shell(cmd);
#else
        return Run(Adb,"-s "+Serial+" shell "+cmd,6500);
#endif
    }
    public void RefreshApps() {
        string sign=AppCatalog.Signature(Shell);
        var list=AppCatalog.Load(Shell);
        // Optional user-created aliases. Never compile a private package list.
        var aliases=Path.Combine(AppDomain.CurrentDomain.BaseDirectory,"labels.txt");
        if(File.Exists(aliases)&&new FileInfo(aliases).Length<=256*1024)
            AppCatalog.UpdateNames(list,File.ReadAllText(aliases,Encoding.UTF8));
        Apps=list.OrderBy(a=>a.System?1:0).ThenBy(a=>a.Label,StringComparer.CurrentCultureIgnoreCase).ToList();
        signature=sign;nextScan=DateTime.UtcNow.AddSeconds(8);CatalogReady=true;
    }
    public void Browse() {
#if !HOST_TEST
        if(!File.Exists(Adb)) throw new IOException("缺少 ADB，请将平台工具放入 tools 文件夹。");
        Profile=AdbTools.Detect(args=>Run(Adb,args,6500),Profile==null?null:Profile.Serial);
#else
        Profile=AdbTools.Verify("TEST_USB","Quest 2\nhollywood\nOculus\n0\n32\narm64-v8a");
#endif
        if(Shell("am get-current-user").Trim()!="0")throw new IOException("请使用 Quest 的主账号。");
        RefreshApps();
        Measure();
    }
    public void Connect() {
        if(!CatalogReady)Browse();
        else if(Shell("am get-current-user").Trim()!="0")throw new IOException("请使用头显的主账号。");
        if(!Attached) OpenPanel();
        if(!Attached) throw new IOException("无法建立投屏，请唤醒头显后重试。");
        var top=ReadTasks().FirstOrDefault(t=>t.Display==Panel && t.Visible);
        if(top!=null) {Active=top.App;myTasks[Active]=top.Id;}
    }
    internal sealed class Item {public string Id,Display,App,Top;public bool Visible;}
    static readonly Regex root=new Regex(@"^RootTask id=(\d+) .*?displayId=(\d+) userId=0\b");
    static readonly Regex task=new Regex(@"^\s*taskId=(\d+): ([A-Za-z0-9_.]+)/.*?userId=0 visible=(true|false) topActivity=ComponentInfo\{([A-Za-z0-9_.]+)/");
    internal static List<Item> Parse(string s) {
        var result=new List<Item>();
        string id="",display="";
        foreach(string line in s.Split('\n')){
            if(line.StartsWith("RootTask ")) {
                var r=root.Match(line);id=r.Groups[1].Value;display=r.Groups[2].Value;continue;
            }
            var m=task.Match(line);
            if(!m.Success || id=="" || m.Groups[1].Value!=id) continue;
            result.Add(new Item{Id=id,Display=display,App=m.Groups[2].Value,Visible=m.Groups[3].Value=="true",Top=m.Groups[4].Value});
        }
        return result;
    }
    List<Item> ReadTasks() { return Parse(Shell("am stack list")); }
    void Measure(){
        var m=Regex.Match(Shell("grep '^MemAvailable:' /proc/meminfo"),@"MemAvailable:\s+(\d+)");
        int kb;
        AvailableMB=m.Success && int.TryParse(m.Groups[1].Value,out kb)?kb/1024:0;
    }
    void CheckCatalog(){
        if(DateTime.UtcNow<nextScan)return;
        nextScan=DateTime.UtcNow.AddSeconds(8);
        Measure();
        if(!CatalogReady || AppCatalog.Signature(Shell)!=signature)RefreshApps();
        if(!Attached)return;
        VerifyDisplay();
        if(LowMemory && DateTime.UtcNow>=nextTrim && IsUserApp(Active) && myTasks.ContainsKey(Active)){
            nextTrim=DateTime.UtcNow.AddSeconds(60);
            try{Shell("am send-trim-memory --user 0 "+Active+" RUNNING_LOW");}catch(IOException){}
        }
    }
    public bool IsUserApp(string pkg) {
        return Apps.Any(a=>!a.System && a.Package==pkg) && AllowedPackage(pkg);
    }
    internal static bool AllowedPackage(string pkg){
        return !String.IsNullOrEmpty(pkg) && Regex.IsMatch(pkg,@"\A[A-Za-z][A-Za-z0-9_]*(?:\.[A-Za-z][A-Za-z0-9_]*)+\z")
            && !Regex.IsMatch(pkg,@"^(?:com\.(?:oculus|android|meta\.environment)|android)(?:\.|$)");
    }
    // Only end a third-party task that we actually hosted. Android's
    // force-stop acts per package, so skip if it has another task anywhere.
    internal static bool CanRetire(string listing,string panel,string pkg,string id) {
        if(String.IsNullOrEmpty(panel) || !Regex.IsMatch(panel,@"\A[1-9]\d*\z") || !AllowedPackage(pkg))return false;
        int count=0;
        foreach(var s in listing.Split('\n')){
            if(!s.TrimStart().StartsWith("taskId="))continue;
            if(s.Contains(": "+pkg+"/")||s.Contains("{"+pkg+"/"))count++;
        }
        return count==1 && Parse(listing).Any(t=>t.Display==panel && t.Id==id && t.App==pkg && t.Top==pkg);
    }
    public bool ExitSelected(string pkg){
        string id;
        if(!Attached || !IsUserApp(pkg) || !myTasks.TryGetValue(pkg,out id))return false;
        VerifyDisplay();
        if(Shell("am get-current-user").Trim()!="0" || !CanRetire(Shell("am stack list"),Panel,pkg,id))return false;
        string answer=Shell("am force-stop --user 0 "+pkg);
        if(answer.Contains("Error")||answer.Contains("Exception"))throw new IOException("头显未允许关闭应用。");
        myTasks.Remove(pkg);
        if(Active==pkg)Active="";
        return true;
    }
    bool Drawn(string package,string taskId) {
        foreach(string block in Regex.Split(Shell("dumpsys window windows"),@"(?m)^\s*Window #\d+ Window\{")) {
            if(Regex.IsMatch(block,@"^[^\r\n]*u0 "+Regex.Escape(package)+"/") && block.Contains("mDisplayId="+Panel+" rootTaskId="+taskId+" ") &&
               block.Contains("mHasSurface=true") && block.Contains("mDrawState=HAS_DRAWN") &&
               block.Contains("isOnScreen=true") && block.Contains("isVisible=true")) return true;
        }
        return false;
    }
    void Place(Item t) {
        if(!Attached || t.App!=t.Top) return;
        if(t.Display!=Panel) {
            VerifyDisplay();
            string result=Shell("am display move-stack "+t.Id+" "+Panel);
            if(result.Contains("Error") || result.Contains("Exception")) throw new IOException("头显未允许这个应用切换到独立屏幕。");
        }
        else if(!t.Visible) Shell("am task focus "+t.Id);
        myTasks[t.App]=t.Id;
    }
    public void Switch(AppEntry app) {
        if(!Attached) throw new IOException("投屏已断开，请重新连接。");
        VerifyDisplay();
        app=Apps.FirstOrDefault(x=>x.Package==app.Package);
        if(app==null) throw new IOException("应用列表已变化，请重新选择。");
        var pkg=app.Package;
        var snapshot=ReadTasks();
        var t=snapshot.Where(x=>x.App==pkg && x.Top==pkg).OrderByDescending(x=>x.Display==Panel).FirstOrDefault();
        // Validate the new target before exiting anything. Release the old
        // app before the new app allocates its startup and decode buffers.
        if(Active!="" && Active!=pkg && IsUserApp(Active)){
            if(t==null && !AppCatalog.Signature(Shell).Split('\n').Contains(app.Component))
                throw new IOException("应用列表已变化，请先刷新。");
            if(snapshot.Any(x=>x.App==Active && x.Display==Panel && x.Visible))
                ExitSelected(Active);
        }
        if(t==null) {
            VerifyDisplay();
            var answer=Shell("am start --user 0 --display "+Panel+" -a android.intent.action.MAIN -c android.intent.category.LAUNCHER -n "+app.Component);
            if(answer.Contains("Error:") || answer.Contains("Exception")) throw new IOException("头显没有允许启动此应用。");
            Thread.Sleep(100);
        }
        else if(!t.Visible || t.Display!=Panel) Place(t);
        var last=""; int same=0;
        for(int i=0;i<32 && !Stopping;i++) {
            if(!Attached) throw new IOException("投屏已断开。");
            var tasks=ReadTasks();
            t=tasks.Where(x=>x.App==pkg && x.Top==pkg).OrderByDescending(x=>x.Display==Panel).FirstOrDefault();
            if(t!=null) {
                var key=t.Id+"/"+t.Display;
                if(last==key) same++;else { same=0;last=key; }
                if(t.Display==Panel && t.Visible && Drawn(pkg,t.Id)) {
                    Active=pkg;myTasks[pkg]=t.Id;return;
                }
                if((!t.Visible || t.Display!=Panel) && (same==0 || same==6 || same==14)) Place(t);
            }
            Thread.Sleep(i<6?100:240);
        }
        throw new IOException("未能显示 "+app.Label+"，可在头显内检查启动提示。");
    }
    public void Back() {
        if(!Attached)return;
        VerifyDisplay();
        if(ReadTasks().Any(t=>t.Display==Panel && t.Visible))
            Shell("input -d "+Panel+" keyevent KEYCODE_BACK");
    }
    public void Poll() {
        if(!Attached){
            if(Panel!="" || HasLease){DetachLost();throw new IOException("辅助屏已断开，请检查 USB。");}
            CheckCatalog();return;
        }
        var tasks=ReadTasks();
        var curr=tasks.FirstOrDefault(t=>t.Display==Panel && t.Visible);
        // Only recover the selected app's own task if Android moved it onto the headset display.
        string last;
        if(myTasks.TryGetValue(Active,out last)) {
            var lost=tasks.FirstOrDefault(t=>t.Id==last && t.Display=="0" && t.App==Active && t.Top==Active);
            if(lost!=null) {Place(lost);return;}
        }
        if(curr!=null) { Active=curr.App;myTasks[curr.App]=curr.Id; }
        else if(!tasks.Any(t=>t.Display==Panel)) Active="";
        CheckCatalog();
    }
}
