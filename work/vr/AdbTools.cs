using System;
using System.IO;
using System.Collections.Generic;
using System.Text.RegularExpressions;

// Shared by the headset host, APK installer and wireless phone picker.
internal static class AdbTools {
    static string Absolute(string raw){
        if(String.IsNullOrWhiteSpace(raw))return "";
        var path=raw.Trim().Trim('"');
        // Never search the current working directory or a relative PATH entry.
        if(!Regex.IsMatch(path,@"\A[A-Za-z]:[\\/]")||path.IndexOf('"')>=0)return "";
        return path;
    }
    internal static string Resolve(){
        var custom=Environment.GetEnvironmentVariable("AETHERDESK_ADB");
        if(!String.IsNullOrWhiteSpace(custom))return Absolute(custom);
        var root=new DirectoryInfo(AppDomain.CurrentDomain.BaseDirectory);
        if(root.Name=="VR"&&root.Parent!=null&&root.Parent.Name=="Link工具"&&root.Parent.Parent!=null)
            root=root.Parent.Parent;
        var dirs=new List<string>{Path.Combine(root.FullName,"tools"),root.FullName};
        foreach(string name in new[]{"ANDROID_HOME","ANDROID_SDK_ROOT"}){
            var sdk=Absolute(Environment.GetEnvironmentVariable(name));
            if(sdk!="")dirs.Add(Path.Combine(sdk,"platform-tools"));
        }
        string local=Absolute(Environment.GetEnvironmentVariable("LOCALAPPDATA"));
        if(local!="")dirs.Add(Path.Combine(local,"Android","Sdk","platform-tools"));
        dirs.AddRange((Environment.GetEnvironmentVariable("PATH")??"").Split(';'));
        foreach(string raw in dirs){
            var folder=Absolute(raw);
            if(folder=="")continue;
            try{
                string adb=Path.Combine(folder,"adb.exe");
                if(File.Exists(adb))return adb;
            }catch(ArgumentException){}
        }
        return "";
    }
    internal static readonly string Exe=Resolve();

    // Windows ADB does not always include a usb: column. TCP endpoints and
    // mDNS names never match this hardware serial allowlist.
    internal static bool UsbId(string value){
        return Regex.IsMatch(value??"",@"\A[A-Za-z0-9][A-Za-z0-9_-]{0,127}\z")&&
            !value.StartsWith("emulator-",StringComparison.OrdinalIgnoreCase)&&
            !value.StartsWith("adb-",StringComparison.OrdinalIgnoreCase)&&
            !value.Equals("unknown",StringComparison.OrdinalIgnoreCase);
    }
    internal static bool QuestModel(string name){
        return Regex.IsMatch(name??"", @"\A(?:(?:Oculus|Meta)[ _]+)?Quest(?:[ _]?(?:Pro|[0-9]+S?))?\z",RegexOptions.IgnoreCase|RegexOptions.CultureInvariant);
    }
    internal static bool QuestDevice(string value){
        return Regex.IsMatch(value??"", @"\A(?:hollywood|eureka|panther|seacliff|monterey)\z",RegexOptions.IgnoreCase|RegexOptions.CultureInvariant);
    }
    internal static string Choose(string listing,string expected){
        var found=new HashSet<string>(StringComparer.Ordinal);
        foreach(string line in listing.Split('\n')){
            var fields=Regex.Split(line.Trim(),@"\s+");
            if(fields.Length<3||fields[1]!="device"||!UsbId(fields[0]))continue;
            string model="",device="";
            foreach(var value in fields){
                if(value.StartsWith("model:"))model=value.Substring(6);
                if(value.StartsWith("device:"))device=value.Substring(7);
            }
            // Some unrelated phones share Android product codenames.
            if(QuestModel(model)||(model==""&&QuestDevice(device)))found.Add(fields[0]);
        }
        if(found.Count>1)throw new IOException("连接了多台 Quest，请只保留一台。");
        foreach(string selected in found){
            if(!String.IsNullOrEmpty(expected)&&expected!=selected)throw new IOException("头显已更换，请重启桌面。");
            return selected;
        }
        throw new IOException("请连接一台 Quest 并允许 USB 调试。");
    }
    internal sealed class Profile {
        public string Serial,Sdk,Abis;
    }
    internal static Profile Verify(string serial, string reply){
        var rows=reply.Trim().Replace("\r","").Split('\n');
        if(!UsbId(serial)||rows.Length!=6||(!QuestModel(rows[0])&&!QuestDevice(rows[1]))||
           !Regex.IsMatch(rows[2],@"\A(?:Oculus|Meta|Meta Platforms, Inc\.)\z",RegexOptions.IgnoreCase|RegexOptions.CultureInvariant)||
           !Regex.IsMatch(rows[4],@"\A[1-9][0-9]{0,2}\z")||
           !Regex.IsMatch(rows[5],@"\A[a-zA-Z0-9_,.-]{1,160}\z"))
            throw new IOException("无法确认 Quest 身份，请检查 USB 调试。");
        if(rows[3]!="0")throw new IOException("请使用 Quest 的主账号。");
        return new Profile{Serial=serial,Sdk=rows[4],Abis=rows[5]};
    }
    internal static Profile Detect(Func<string,string> run,string previous){
        string wanted=Environment.GetEnvironmentVariable("AETHERDESK_SESSION_USB");
        string id=Choose(run("devices -l"),String.IsNullOrEmpty(previous)?wanted:previous);
        return Verify(id,run("-s "+id+" shell -T \"getprop ro.product.model; getprop ro.product.device; getprop ro.product.manufacturer; am get-current-user; getprop ro.build.version.sdk; getprop ro.product.cpu.abilist\""));
    }
}
