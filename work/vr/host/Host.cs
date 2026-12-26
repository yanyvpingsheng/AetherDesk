using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Runtime.InteropServices;
using System.Text;
using System.Text.RegularExpressions;
using System.Threading;
internal sealed class AppHost {
    readonly string home;
    internal readonly string Nonce=Guid.NewGuid().ToString("N");
    readonly int pid=Process.GetCurrentProcess().Id;
    internal readonly Device device=new Device();
    int empty;
    bool online;
    string error="";
    DateTime errorUntil;
    readonly UTF8Encoding utf8=new UTF8Encoding(false,true);
    internal AppHost(string home){this.home=home;}
    string PathFor(string file){return Path.Combine(home,file);}
    internal static string Safe(string s){return Regex.Replace(s??"",@"[\p{Cc}\p{Cf}\p{Zl}\p{Zp}]","").Trim();}
    [DllImport("kernel32.dll",CharSet=CharSet.Unicode,SetLastError=true)]
    static extern bool MoveFileEx(string from,string to,int flags);
    internal string State(bool busy,string note,bool stopped=false){
        string msg=note;
        bool live=!stopped&&online;
        bool panel=live&&device.Attached;
        if(String.IsNullOrEmpty(msg))msg=DateTime.UtcNow<errorUntil?error:live?(panel?"USB · 单应用模式":"USB · 省内存待机"):"请连接头显并允许 USB 调试";
        var text=new StringBuilder();
        text.Append(stopped?0:pid).Append('\t').Append(Nonce).Append('\t').Append(panel?device.Panel:"0").Append('\t')
            .Append(panel?device.Active:"").Append('\t').Append(live?device.AvailableMB:0).Append('\t')
            .Append(busy?"1":"0").Append('\t').Append(Safe(msg)).Append('\t').Append(live?"1":"0");
        if(live&&device.Profile!=null)text.Append('\t').Append(device.Profile.Serial).Append('\t').Append(device.Profile.Sdk).Append('\t').Append(device.Profile.Abis);
        text.Append('\n');
        if(!stopped)foreach(var app in device.Apps)
            text.Append(app.Package).Append('\t').Append(Safe(app.Label)).Append('\t').Append(app.System?"1":"0").Append('\n');
        return text.ToString();
    }
    string previous="";
    DateTime lastWrite;
    internal void Save(bool busy=false,string note="",bool stopped=false){
        string body=State(busy,note,stopped);
        if(body==previous && (DateTime.UtcNow-lastWrite).TotalSeconds<3)return;
        var temp=PathFor("state-"+Nonce+".tmp");
        try{
            File.WriteAllText(temp,body,utf8);
            for(int i=0;i<8;i++){
                if(MoveFileEx(temp,PathFor("state.txt"),1)){
                    previous=body;lastWrite=DateTime.UtcNow;return;
                }
                Thread.Sleep(8);
            }
        }catch(IOException){}catch(UnauthorizedAccessException){}
    }
    static bool IsVrActive(){
        foreach(var name in new[]{"AetherDesk","Desk"}){
            var processes=Process.GetProcessesByName(name);
            if(processes.Length>0){
                foreach(var p in processes)p.Dispose();
                return true;
            }
        }
        return false;
    }
    // Commands are never shell fragments. Every target is checked again
    // against the live catalog or the verified staging list before acting.
    internal string Next(){
        var mask="cmd-"+Nonce+"-";
        try{
            foreach(var path in Directory.GetFiles(home,mask+"*.txt").OrderBy(x=>File.GetLastWriteTimeUtc(x)).ThenBy(x=>x,StringComparer.Ordinal)){
                var info=new FileInfo(path);
                if(!info.Name.StartsWith(mask,StringComparison.Ordinal)||!Regex.IsMatch(info.Name.Substring(mask.Length),@"\A[A-Za-z0-9_-]{1,96}\.txt\z"))continue;
                if((info.Attributes&FileAttributes.ReparsePoint)!=0)continue;
                string cmd="";
                if(info.Length>0&&info.Length<=1024&&Math.Abs((DateTime.UtcNow-info.LastWriteTimeUtc).TotalSeconds)<30){
                    try{cmd=File.ReadAllText(path,utf8).TrimEnd('\r','\n');}catch(DecoderFallbackException){}
                }
                File.Delete(path);
                if(cmd!="")return cmd;
            }
        }catch(IOException){}catch(UnauthorizedAccessException){}
        return null;
    }
    internal void Browse(){
        device.Browse();
        online=true;
    }
    void Fail(Exception ex){
        error=ex is IOException?Safe(ex.Message):"暂时无法处理，请重试";
        errorUntil=DateTime.UtcNow.AddSeconds(5);
    }
    internal bool Execute(string cmd){
        string[] words=cmd.Split('\t');
        if(words.Length>2 || (words.Length==2&&words[1].Length==0))return false;
        string action=words[0],arg=words.Length==2?words[1]:"";
        errorUntil=DateTime.MinValue;
        if(action=="stop"&&arg==""){
            if(!device.EndIdle())throw new IOException("请先退出当前应用。");
            return true;
        }
        if(action=="refresh"&&arg==""){
            Save(true,"正在刷新");Browse();return false;
        }
        if(!online||!device.CatalogReady)throw new IOException("正在连接头显。");
        if(action=="migrate"&&Device.Id(arg)){
            Save(true,"正在接回应用");device.Migrate(arg);empty=0;
        }else if(action=="export"&&Device.Id(arg)){
            Save(true,"正在转移应用");device.Export(arg);empty=0;
        }else if(action=="switch"&&arg!=""){
            var app=device.Apps.SingleOrDefault(a=>a.Package==arg);
            if(app==null)throw new IOException("应用列表已变化，请重新选择。");
            if(device.Attached&&arg==device.Active)return false;
            Save(true,"正在打开 "+app.Label);
            if(!device.Attached)device.Connect();
            empty=0;device.Switch(app);
        }else if(action=="exit"&&arg!=""){
            if(!device.Attached || arg!=device.Active || !device.IsUserApp(arg))
                throw new IOException("仅可退出当前第三方应用。");
            Save(true,"正在退出应用");
            if(!device.ExitSelected(arg))throw new IOException("应用还有其他窗口，已保留。");
            device.Poll();
            if(device.Active==""&&device.Attached&&device.PanelEmpty)device.EndIdle();
        }else if(action=="back"&&arg==""){
            if(device.Attached){device.Back();Thread.Sleep(160);device.Poll();}
        }
        return false;
    }
    internal void Tick(){
        if(!device.HasLease&&device.Panel!="")device.DetachLost();
        if(!online||!device.CatalogReady)Browse();
        device.Poll();online=true;
        empty=device.Attached&&device.Active==""?empty+1:0;
        if(empty>=2&&device.EndIdle())empty=0;
    }
    void Run(string migration){
        Directory.CreateDirectory(home);
        Save(true,"正在读取头显应用");
        DateTime poll=DateTime.MinValue,checkVr=DateTime.MinValue;
        long idle=0;
        var elapsed=Stopwatch.StartNew();
        while(true){
            if(DateTime.UtcNow>=poll){
                try{
                    Tick();
                    if(migration!=""){
                        string move=migration;migration="";
                        try{Execute("migrate\t"+move);}catch(Exception ex){Fail(ex);}
                    }
                }catch(Exception ex){
                    online=false;
                    if(!device.HasLease)device.DetachLost();
                    Fail(ex);
                }
                poll=DateTime.UtcNow.AddMilliseconds(online?1350:2800);
            }
            string cmd=Next();
            if(cmd!=null){
                idle=elapsed.ElapsedMilliseconds;
                try{if(Execute(cmd))break;}catch(Exception ex){Fail(ex);}
                poll=DateTime.MinValue;
            }
            Save();
            if(DateTime.UtcNow>=checkVr){
                checkVr=DateTime.UtcNow.AddSeconds(1);
                if(IsVrActive() || (device.Attached && device.Active!="" && online))
                    idle=elapsed.ElapsedMilliseconds;
                else if(elapsed.ElapsedMilliseconds-idle>=20000){
                    try{
                        if(device.EndIdle())break;
                    }catch(IOException){
                        if(!online&&!device.HasLease)break;
                    }
                }
            }
            Thread.Sleep(75);
        }
        Save(false,"已停止",true);
    }
    public static int Main(string[] args){
        string stage="";
        if(args.Length==2&&args[0]=="--migrate"&&Device.Id(args[1]))stage=args[1];
        else if(args.Length!=0)return 2;
        bool own;
        using(var one=new Mutex(true,@"Local\AetherDesk-VR-Host",out own)){
            if(!own)return 0;
            try{
                new AppHost(Path.Combine(AppDomain.CurrentDomain.BaseDirectory,"live")).Run(stage);
                return 0;
            }catch(Exception){return 1;}
        }
    }
}
