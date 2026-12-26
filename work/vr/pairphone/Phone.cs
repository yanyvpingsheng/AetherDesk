using System;
using System.IO;
using System.Text;
using System.Text.RegularExpressions;
using System.Linq;
using System.Collections.Generic;
using System.Diagnostics;
using System.Threading;
using System.Threading.Tasks;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Windows.Forms;

namespace QuestPhone {
sealed class Friendly : Exception { public Friendly(string message):base(message){} }
sealed class Device {
    public string Serial, Address, Name;
    public string Label{get{return Discovery.Mdns(Address)?Lang.Pick("已保存的无线连接","Saved wireless connection"):Address;}}
    public override string ToString(){return Name+"   ·   "+Label;}
}
sealed class Identity {
    public string Serial, Number, Model;
    public string Encoded {get{return Serial+"\n"+Number+"\n"+Model+"\n";}}
}
sealed class Discovery {
    public readonly Dictionary<string,string> QR=new Dictionary<string,string>(StringComparer.Ordinal);
    public readonly Dictionary<string,string> Pins=new Dictionary<string,string>(StringComparer.Ordinal);
    public string Matched(string address,string guid) {
        string dest;
        if(!String.IsNullOrEmpty(guid)&&Services.TryGetValue(guid,out dest))return dest;
        if(!Private(address))return null;
        var ip=address.Split(':')[0]+":";
        var possible=Connect.Concat(Devices.Select(x=>x.Address)).Distinct().Where(x=>x.StartsWith(ip,StringComparison.Ordinal)&&x!=address).ToArray();
        return possible.Length==1 ? possible[0] : null;
    }
    public readonly List<string> Pair=new List<string>(), Connect=new List<string>();
    public readonly List<Device> Devices=new List<Device>();
    public readonly Dictionary<string,string> Services=new Dictionary<string,string>(StringComparer.OrdinalIgnoreCase);
    static readonly Regex mdns=new Regex(@"\Aadb-[A-Za-z0-9_-]{1,160}\._adb-tls-connect\._tcp(?:\.local)?\.?\z",RegexOptions.IgnoreCase|RegexOptions.CultureInvariant);
    public static bool Private(string text){
        if(String.IsNullOrEmpty(text)||text.Length>21||!Regex.IsMatch(text,@"\A(?:[0-9]{1,3}\.){3}[0-9]{1,3}:[0-9]{1,5}\z"))return false;
        var a=text.Split('.',':');
        if(a.Any(x=>x.Length>1&&x[0]=='0'))return false;
        var p=a.Select(int.Parse).ToArray();
        return p.Take(4).All(v=>v<=255)&&p[4]>=1&&p[4]<=65535&&
            (p[0]==10||p[0]==192&&p[1]==168||p[0]==172&&p[1]>=16&&p[1]<=31);
    }
    public static bool Mdns(string serial){return serial!=null&&mdns.IsMatch(serial);}
    public static bool Allowed(string s){return Private(s)||Mdns(s);}
    public static bool Clean(string s){return !String.IsNullOrWhiteSpace(s)&&s.Length<=128&&!Regex.IsMatch(s,@"[\p{C}\p{Zl}\p{Zp}]");}
    static string ServiceId(string serial){return serial.Substring(0,serial.IndexOf('.'));}
    static bool Headset(string s){return Regex.IsMatch(s,@"quest|oculus|hollywood",RegexOptions.IgnoreCase|RegexOptions.CultureInvariant);}
    public static void Validate(Identity d,string brand,string manufacturer,string device,string characteristics){
        if(!Allowed(d.Serial)||!Regex.IsMatch(d.Number,@"\A[A-Za-z0-9_.-]{1,128}\z")||
           Regex.IsMatch(d.Number,@"\A(unknown|null)\z",RegexOptions.IgnoreCase)||!Clean(d.Model)||
           Regex.IsMatch(d.Model,@"\A(unknown|null)\z",RegexOptions.IgnoreCase))
            throw new Friendly(Lang.Pick("无法读取手机身份，请解锁手机并确认无线调试授权。","Unlock the phone and allow wireless debugging to verify its identity."));
        if(new[]{d.Model,d.Serial,d.Number,brand,manufacturer,device}.Any(Headset) ||
           new[]{brand,manufacturer}.Any(s=>s.Equals("Meta",StringComparison.OrdinalIgnoreCase))||
           Regex.IsMatch(characteristics,@"vr|television|watch|automotive|emulator",RegexOptions.IgnoreCase))
            throw new Friendly(Lang.Pick("这不是可投屏的安卓手机，已保留原设置。","This device is not a supported Android phone. Your selection was kept."));
    }
    public static Discovery Parse(string mdnsText,string devicesText,Identity saved=null){
        var d=new Discovery();
        var bad=new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        foreach(string line in mdnsText.Split('\n')){
            var f=Regex.Split(line.Trim(),@"\s+");
            if(f.Length<3||!Private(f[2])||Headset(f[0]))continue;
            var service=f[1].TrimEnd('.');
            if(service=="_adb-tls-pairing._tcp"&&Regex.IsMatch(f[0],@"\Astudio-[a-f0-9]{16}\z")){
                string other;d.QR[f[0]]=d.QR.TryGetValue(f[0],out other)&&other!=f[2]?"":f[2];continue;
            }
            if(!Regex.IsMatch(f[0],@"\Aadb-[A-Za-z0-9_-]{1,160}\z"))continue;
            if(service=="_adb-tls-pairing._tcp"){if(!d.Pair.Contains(f[2]))d.Pair.Add(f[2]);d.Pins[f[2]]=f[0];}
            if(service!="_adb-tls-connect._tcp")continue;
            if(!d.Connect.Contains(f[2]))d.Connect.Add(f[2]);
            string existing;
            if(d.Services.TryGetValue(f[0],out existing)&&existing!=f[2])bad.Add(f[0]);
            else d.Services[f[0]]=f[2];
        }
        foreach(string key in bad)d.Services.Remove(key);
        foreach(string line in devicesText.Split('\n')){
            var f=Regex.Split(line.Trim(),@"\s+");
            if(f.Length<2||f[1]!="device"||f.Any(t=>t.StartsWith("usb:"))||!Allowed(f[0])||Headset(line))continue;
            var addr=f[0];
            if(Mdns(f[0])&&!d.Services.TryGetValue(ServiceId(f[0]),out addr)){
                // Sleeping phones can stop advertising while their authenticated
                // ADB transport stays online. Keep only the user's saved alias.
                if(saved==null||f[0]!=saved.Serial||bad.Contains(ServiceId(f[0])))continue;
                addr=f[0];
            }
            var label=f.FirstOrDefault(t=>t.StartsWith("model:"));
            var model=label==null?"":label.Substring(6).Replace('_',' ');
            d.Devices.Add(new Device{Serial=f[0],Address=addr,Name=Clean(model)?model:Lang.Pick("待核验设备","Unverified device")});
        }
        // ADB may expose both the auto-connected service and a numeric transport.
        // Prefer the service name so a new wireless debugging port still works.
        var unique=d.Devices.GroupBy(x=>x.Address,StringComparer.Ordinal)
            .Select(g=>g.FirstOrDefault(x=>Mdns(x.Serial))??g.First()).ToArray();
        d.Devices.Clear();d.Devices.AddRange(unique);
        return d;
    }
    public Device Find(string endpoint,string serial){
        if(Mdns(serial)){
            var alias=Devices.FirstOrDefault(x=>x.Serial==serial);
            if(alias!=null&&(alias.Address==serial||endpoint==serial))return alias;
        }
        var found=Devices.FirstOrDefault(x=>x.Address==endpoint&&x.Serial==(serial??endpoint));
        if(found!=null)return found;
        var matches=Devices.Where(x=>x.Address==endpoint).ToList();
        if((serial==null||serial==endpoint)&&matches.Count==1)return matches[0];
        throw new Friendly(Lang.Pick("未找到对应的在线手机，请解锁、检查连接端口并刷新列表。","Phone offline. Unlock it and check the connection port."));
    }
}
static class Adb {
    // The hub can finish installing tools while this page is still open.
    // Resolve once per invocation so the working directory and file agree.
    internal static string ToolPath { get { return AdbTools.Resolve(); } }
    public static bool IsCode(string code){return code!=null&&Regex.IsMatch(code,@"\A[0-9]{6}\z");}
    static string Run(string args,string code=null,int timeout=6500){
#if PREVIEW
        throw new InvalidOperationException("No ADB calls in the preview.");
#else
        var exe=ToolPath;
        if(!File.Exists(exe))throw new Friendly(Lang.Pick("未找到电脑上的 ADB 工具，请检查 platform-tools 目录。","ADB not found. Check your Android platform tools installation."));
        var info=new ProcessStartInfo(exe,args){
            WorkingDirectory=Path.GetDirectoryName(exe),
            UseShellExecute=false,CreateNoWindow=true,RedirectStandardInput=true,RedirectStandardOutput=true,
            RedirectStandardError=true,StandardOutputEncoding=Encoding.UTF8,StandardErrorEncoding=Encoding.UTF8
        };
        using(var process=Process.Start(info)){
            var text=process.StandardOutput.ReadToEndAsync();
            var errors=process.StandardError.ReadToEndAsync();
            try{
                if(code!=null){process.StandardInput.WriteLine(code);process.StandardInput.Flush();}
                process.StandardInput.Close();
            }catch(IOException){}
            if(!process.WaitForExit(timeout)){
                try{process.Kill();}catch{}
                throw new Friendly(Lang.Pick("操作超时，请确认电脑和手机在同一局域网，且无线调试仍开启。","Timed out. Check that your devices share a local network and wireless debugging is on."));
            }
            if(!Task.WaitAll(new Task[]{text,errors},1800))throw new Friendly(Lang.Pick("ADB 未返回结果，请刷新后重试。","No response from ADB. Refresh and try again."));
            if(process.ExitCode!=0){
                if(args.StartsWith("pair "))throw new Friendly(Lang.Pick("配对失败，请重新打开配对码弹窗，使用其中的新端口和六位码。","Pairing failed. Reopen the pairing dialog on your phone and use its new port and six-digit code."));
                if(args.StartsWith("connect "))throw new Friendly(Lang.Pick("连接失败，请使用无线调试主页的 IP 和端口，并检查配对是否有效。","Connection failed. Check the IP and port on the Wireless debugging screen and confirm pairing."));
                throw new Friendly(Lang.Pick("无法读取设备，请确认无线调试授权，解锁后刷新列表。","Unlock the phone and authorize wireless debugging, then refresh the list."));
            }
            return text.Result.Trim();
        }
#endif
    }
    static readonly Dictionary<string,string> checkedIds=new Dictionary<string,string>(StringComparer.Ordinal);
    public static void MergeSaved(Discovery list,Identity saved,Func<string,string> number){
        if(saved==null||!Discovery.Mdns(saved.Serial))return;
        var service=list.Devices.FirstOrDefault(x=>x.Serial==saved.Serial&&x.Address==saved.Serial);
        if(service==null)return;
        foreach(var candidate in list.Devices.Where(x=>Discovery.Private(x.Serial)&&x.Name==service.Name).ToArray()){
            if(number(candidate.Serial)!=saved.Number)continue;
            list.Devices.Remove(candidate);
        }
    }
    public static Discovery Scan(){
        string mdns="";
        try{mdns=Run("mdns services");}catch(Friendly){}
        var devices=Run("devices -l");
        var saved=Store.Selected();
        var list=Discovery.Parse(mdns,devices,saved);
        MergeSaved(list,saved,address=>{
            var line=devices.Split('\n').FirstOrDefault(x=>x.StartsWith(address+" ",StringComparison.Ordinal)||x.StartsWith(address+"\t",StringComparison.Ordinal));
            if(line==null||!line.Contains("transport_id:"))return "";
            string sn;
            lock(checkedIds){if(checkedIds.TryGetValue(line,out sn))return sn;}
            try{sn=Run("-s "+address+" shell getprop ro.serialno",null,2200);}catch(Friendly){return "";}
            lock(checkedIds){if(checkedIds.Count>=64)checkedIds.Clear();checkedIds[line]=sn;}
            return sn;
        });
        return list;
    }
    public static string Pair(string address,string code,bool qr){
        if(!Discovery.Private(address)||!(qr?Regex.IsMatch(code??"",@"\A[a-f0-9]{24}\z"):IsCode(code)))
            throw new Friendly(Lang.Pick("配对信息无效，请重新发起配对。","Invalid pairing details. Start pairing again."));
        string reply=Run("pair "+address,code,20000);
        if(reply.IndexOf("Successfully paired",StringComparison.OrdinalIgnoreCase)<0)
            throw new Friendly(Lang.Pick("配对失败，请刷新二维码重新扫描，或用新的六位码。","Pairing failed. Scan a new QR code or enter a new six-digit code."));
        var match=Regex.Match(reply,@"guid=(adb-[A-Za-z0-9_-]{1,160})");
        return match.Success ? match.Groups[1].Value : "";
    }
    public static void Connect(string address){
        if(!Discovery.Private(address))throw new Friendly(Lang.Pick("请填写无线调试主页的局域网 IP 和端口。","Enter the local IP and port from the Wireless debugging screen."));
        string result=Run("connect "+address,null,16000);
        if(!Regex.IsMatch(result,@"(?im)^(already )?connected to "))
            throw new Friendly(Lang.Pick("连接失败，请检查主页端口。已自动连接的手机可从下方列表选择。","Check the connection port, or choose a connected phone from the list."));
    }
    public static Identity Read(Device target){
        var s=target.Serial;
        var previous=Store.Selected();
        bool known=Discovery.Mdns(s)&&target.Address==s&&previous!=null&&s==previous.Serial;
        if(!Discovery.Allowed(s)||(!known&&!Discovery.Private(target.Address)))throw new Friendly(Lang.Pick("请选择局域网中的无线设备。","Choose a wireless device on the local network."));
        Func<string,string> property=k=>Run("-s "+s+" shell getprop "+k);
        var d=new Identity{Serial=s,Number=property("ro.serialno"),Model=property("ro.product.model")};
        if(known&&(d.Number!=previous.Number||d.Model!=previous.Model))throw new Friendly(Lang.Pick("手机身份有变化，请重新选择。","Device identity changed. Select your phone again."));
        Discovery.Validate(d,property("ro.product.brand"),property("ro.product.manufacturer"),property("ro.product.device"),property("ro.build.characteristics"));
        return d;
    }
}
static class Store {
    // One pairing UI per installation, shared by the hub and phone helper.
    // A portable copy has its own mobile.txt and must not block this one.
    public static string SessionName(){
        var root=Path.GetFullPath(AppDomain.CurrentDomain.BaseDirectory).TrimEnd('\\').ToUpperInvariant();
        using(var hash=System.Security.Cryptography.SHA256.Create())
            return @"Local\AetherDesk.PhonePicker."+BitConverter.ToString(hash.ComputeHash(Encoding.UTF8.GetBytes(root)));
    }
    public static string FileName=Path.Combine(AppDomain.CurrentDomain.BaseDirectory,@"Link工具\VR\mobile.txt");
    public static Identity Selected(){
        if(!File.Exists(FileName))return null;
        try{
            string[] rows=File.ReadAllLines(FileName,new UTF8Encoding(false,true));
            if(rows.Length==3){
                var saved=new Identity{Serial=rows[0],Number=rows[1],Model=rows[2]};
                Discovery.Validate(saved,"","","","");
                return saved;
            }
        }catch{}
        return null;
    }
    public static string Current(){var saved=Selected();return saved==null?"":saved.Model;}
    public static void Save(Identity d){
        Discovery.Validate(d,"","","","");
        var folder=Path.GetDirectoryName(FileName);
        Directory.CreateDirectory(folder);
        string tmp=Path.Combine(folder,".mobile-"+Guid.NewGuid().ToString("N")+".tmp");
        try{
            using(var file=new FileStream(tmp,FileMode.CreateNew,FileAccess.Write,FileShare.None)){
                var b=new UTF8Encoding(false,true).GetBytes(d.Encoded);
                file.Write(b,0,b.Length);file.Flush(true);
            }
            if(File.Exists(FileName))File.Replace(tmp,FileName,null);
            else File.Move(tmp,FileName);
        }finally{if(File.Exists(tmp))File.Delete(tmp);}
    }
    public static void Stop(){File.Delete(FileName);}
}
}
