using System;
using System.IO;
using System.Text;
using System.Linq;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Text.RegularExpressions;
using System.Globalization;
using System.Threading;

internal class VrInstall : Quest {
    const string Remote="/sdcard/Download/";
    static readonly Regex Hex=new Regex(@"\A[0-9a-fA-F]{64}\z");
    static readonly Regex Ctl=new Regex(@"[\p{Cc}\p{Cf}\p{Zl}\p{Zp}]");
    static readonly StringComparer Paths=StringComparer.OrdinalIgnoreCase;
    internal readonly string Base;
    internal VrInstall(string root){Base=Path.GetFullPath(root);}
    static string Clean(string s,int limit){
        string v=Ctl.Replace(s??""," ").Trim();
        return v.Length<=limit?v:v.Substring(0,limit-1)+"…";
    }
    internal static string Message(Exception ex) {
        string text=ex.Message??"";
        if(text.Contains("INSTALL_FAILED_OLDER_SDK"))text="安装包要求更高的安卓版本。";
        else if(text.Contains("INSTALL_FAILED_INVALID_APK")||text.Contains("INSTALL_PARSE_FAILED"))text="安装包无效、签名异常或文件损坏。";
        else if(text.Contains("INSTALL_FAILED_CONFLICTING_PROVIDER"))text="与现有应用的内容提供程序冲突，原应用已保留。";
        else if(text.Contains("INSTALL_FAILED_DEPRECATED_SDK_VERSION"))text="该应用适配的安卓版本过旧，头显禁止安装。";
        else if(text.Contains("INSTALL_FAILED_MISSING_SHARED_LIBRARY"))text="头显缺少此应用所需的共享库。";
        else if(text.Contains("INSTALL_FAILED_TEST_ONLY"))text="这是专供测试的安装包，请使用正式版本。";
        else if(text.Contains("No such file")||text.Contains("does not exist"))text="安装包不存在，请刷新文件列表。";
        else if(text.Contains("Permission denied"))text="无法读取该文件，请检查访问权限。";
        else if(text.Contains("No space left"))text="空间不足，请检查电脑和头显的剩余空间。";
        else if(text.Contains("device offline")||text.Contains("device '"))text="头显已断开，请检查 USB 连接。";
        else if(ex is UnauthorizedAccessException)text="没有权限访问安装包或临时目录。";
        else if(ex is FileNotFoundException||ex is DirectoryNotFoundException)text="找不到文件，请刷新列表后重试。";
        else if(ex is PathTooLongException)text="文件路径太长，请移动到较短的目录。";
        return Clean(text.Length>0?text:"无法处理这个 APK。",200);
    }
    internal static bool RemotePath(string path){
        if(path==null||!path.StartsWith(Remote,StringComparison.Ordinal))return false;
        string name=path.Substring(Remote.Length);
        return name.Length>4&&name.Length<=255&&!Ctl.IsMatch(name)&&name.IndexOfAny(new[]{'"','\\','/'})<0
               &&name.EndsWith(".apk",StringComparison.OrdinalIgnoreCase);
    }
    internal static string Local(string path){
        if(String.IsNullOrWhiteSpace(path)||Ctl.IsMatch(path)||!Regex.IsMatch(path,@"\A[A-Za-z]:[\\/]")||
           path.IndexOfAny(new[]{'"','*','?','<','>','|'})>=0||path.IndexOf(':',2)>=0||
           !path.EndsWith(".apk",StringComparison.OrdinalIgnoreCase))
            throw new IOException("请选择本地独立 APK，或头显 Download 里的 APK。");
        string result=Path.GetFullPath(path);
        if(!File.Exists(result))throw new IOException("文件不存在，请重新选择安装包。");
        return result;
    }
    void Connected(){
        var state=State();
        if(state=="unauthorized")throw new IOException("请在头显内允许这台电脑进行 USB 调试。");
        if(state!="device")throw new IOException("未连接 Quest，请检查 USB 连接。");
    }
    // Device path arguments never enter an Android shell or a Windows command shell.
    string List(){
        Connected();
        var files=new SortedSet<string>(StringComparer.Ordinal);
        var data=Run(Target+"shell -T \"if [ -d /sdcard/Download ]; then find /sdcard/Download -maxdepth 1 -type f -iname '*.apk' -print0; fi\"",25);
        foreach(string name in data.Split('\0'))if(RemotePath(name))files.Add(name);
        return files.Count==0?"OK":"OK\n"+String.Join("\n",files);
    }
    string CheckDevice(ApkReader.Info apk,bool install){
        string values;
        try {
            Connected();
            values=Run(Target+"shell -T \"getprop ro.product.model; am get-current-user; getprop ro.build.version.sdk; getprop ro.product.cpu.abilist; pm list packages --user 0 "+apk.Package+"\"",25);
        }catch(Exception){
            if(install)throw;return "unknown";
        }
        string[] rows=values.Replace("\r","").Split('\n');
        if(rows.Length<2 || !AdbTools.QuestModel(rows[0].Trim()) || rows[1].Trim()!="0")
            throw new IOException("请连接 Quest 并切回主账号。");
        int sdk;
        if(rows.Length>=3&&int.TryParse(rows[2],out sdk)&&sdk>0&&apk.MinSdk>sdk)
            throw new IOException("需要安卓 API "+apk.MinSdk+"，头显当前为 API "+sdk+"。");
        if(rows.Length>=4&&apk.Abis.Count!=0){
            var supported=rows[3].Trim().Split(',');
            if(supported.Length!=0&&supported[0].Length>0&&!apk.Abis.Overlaps(supported))
                throw new IOException("CPU 架构不匹配，请选择支持 "+supported[0]+" 的独立 APK。");
        }
        bool installed=rows.Any(x=>x.Trim()=="package:"+apk.Package);
        return installed?"update":"new";
    }
    string Handle(string path,string source,string requiredHash) {
        bool install=requiredHash!=null;
        using(var file=File.Open(path,FileMode.Open,FileAccess.Read,FileShare.Read)){
            var apk=ApkReader.Describe(path);
            string digest=Quest.Hash(file);
            string stem=Path.GetFileNameWithoutExtension(source);
            if(Hex.IsMatch(stem)&&Paths.Equals(Path.GetDirectoryName(source),Path.Combine(Base,"store","apk"))&&
               !Paths.Equals(digest,stem))
                throw new IOException("下载文件与商店校验值不符，请重新下载。");
            if(install&&!Paths.Equals(digest,requiredHash))
                throw new IOException("文件已变化，未安装。请重新选择并确认。");
            string state=CheckDevice(apk,install);
            if(!install){
                var label=Clean(apk.Label,80);
                if(label.Length==0)label=Hex.IsMatch(stem)?apk.Package:Clean(stem,80);
                string version=Clean(apk.Version,50);
                if(version==""&&apk.VersionCode>0)version=apk.VersionCode.ToString(CultureInfo.InvariantCulture);
                if(version=="")version="—";
                return String.Join("\t","OK",apk.Package,digest,file.Length.ToString(CultureInfo.InvariantCulture),label,version,state);
            }
            // Keep the hashed file locked throughout -r and the original helper's
            // package verification. ADB accepts this path as one quoted argument.
            string result=Install(path,apk.Package);
            return "OK\t"+apk.Package+"\t"+Clean(result,180);
        }
    }
    string Stage(string path,bool remote,string requiredHash) {
        string dir=Path.Combine(Base,"live","apk-"+Guid.NewGuid().ToString("N"));
        string staged=Path.Combine(dir,"verified.apk");
        Directory.CreateDirectory(dir);
        try{
            if(remote){
                Connected();
                Run(Target+"pull \""+path+"\" \""+staged+"\"",180);
            }else{
                // Snapshot on PC before hashing. This also isolates an install
                // from renames or changes to the original directory.
                File.Copy(path,staged,false);
            }
            return Handle(staged,path,requiredHash);
        }finally{
            try{
                if(File.Exists(staged)){
                    if((File.GetAttributes(staged)&FileAttributes.ReadOnly)!=0)
                        File.SetAttributes(staged,FileAttributes.Normal);
                    File.Delete(staged);
                }
                Directory.Delete(dir,false);
            }catch(IOException){}catch(UnauthorizedAccessException){}
        }
    }
    public string Execute(string[] args){
        if(args.Length==1&&args[0]=="list")return List();
        bool install=args.Length==3&&args[0]=="install"&&Hex.IsMatch(args[2]??"");
        if(!install&&!(args.Length==2&&args[0]=="probe"))throw new IOException("请选择文件并确认安装。");
        bool remote=RemotePath(args[1]);
        string path=remote?args[1]:Local(args[1]);
        if(!install)return remote?Stage(path,true,null):Handle(path,path,null);
        bool first;
        using(var gate=new Mutex(true,@"Local\AetherDesk-VR-Install",out first)){
            if(!first)throw new IOException("已有安装任务正在进行。");
            return Stage(path,remote,args[2]);
        }
    }
}
internal static class Apk {
    [DllImport("kernel32.dll")]static extern IntPtr GetStdHandle(int id);
    [DllImport("kernel32.dll",SetLastError=true)]
    static extern bool WriteFile(IntPtr handle,byte[] buffer,int bytes,out int written,IntPtr o);
    static void Reply(string line){
        var data=new UTF8Encoding(false).GetBytes(line+"\n");int n;
        WriteFile(GetStdHandle(-11),data,data.Length,out n,IntPtr.Zero);
    }
    static int Main(string[] args){
        try{
            var helper=new VrInstall(AppDomain.CurrentDomain.BaseDirectory);
            Reply(helper.Execute(args));return 0;
        }catch(Exception ex){
            Reply("ERR\t"+VrInstall.Message(ex));return 1;
        }
    }
}
