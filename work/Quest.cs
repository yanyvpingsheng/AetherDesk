using System;
using System.Diagnostics;
using System.IO;
using System.Security.Cryptography;
using System.Text;
using System.Text.RegularExpressions;
using System.Threading.Tasks;

internal class Quest
{
    static readonly string Adb=AdbTools.Exe;
    protected string Serial="";
    protected string Target {
        get{
            if(!AdbTools.UsbId(Serial))throw new IOException("请连接一台 Quest 并允许 USB 调试。");
            return "-s "+Serial+" ";
        }
    }
    protected virtual string Run(string args, int seconds=10)
    {
        if (!File.Exists(Adb)) throw new IOException("缺少 ADB，请将平台工具放入 tools 文件夹。");
        var pinfo=new ProcessStartInfo(Adb,args){
            RedirectStandardOutput=true, RedirectStandardError=true, UseShellExecute=false,
            StandardOutputEncoding=Encoding.UTF8, StandardErrorEncoding=Encoding.UTF8,
            CreateNoWindow=true, WorkingDirectory=Path.GetDirectoryName(Adb)
        };
        using (var p=Process.Start(pinfo)) {
            Task<string> output=p.StandardOutput.ReadToEndAsync(), error=p.StandardError.ReadToEndAsync();
            if (!p.WaitForExit(seconds*1000)) {
                try { p.Kill(); } catch (InvalidOperationException) {}
                throw new IOException("ADB 等待超时，请检查 USB 连接和头显内的提示。");
            }
            var text=output.Result.Trim();
            if (p.ExitCode!=0) throw new IOException(Friendly((error.Result+" "+text).Trim()));
            return text;
        }
    }
    public static string Friendly(string text)
    {
        if(text.Contains("INSTALL_FAILED_UPDATE_INCOMPATIBLE")) return "已装应用的签名不同，无法更新。已保留原应用。";
        if(text.Contains("INSTALL_FAILED_VERSION_DOWNGRADE")) return "头显中已有更高版本，已保留原应用。";
        if(text.Contains("INSTALL_FAILED_NO_MATCHING_ABIS")) return "安装包架构不兼容，请选择支持 ARM64 的 APK。";
        if(text.Contains("INSTALL_FAILED_INSUFFICIENT_STORAGE")) return "头显储存空间不足，请释放空间后重试。";
        if(text.Contains("INSTALL_FAILED_USER_RESTRICTED")) return "头显限制了安装操作，请查看头显内的提示。";
        if(text.Contains("INSTALL_FAILED_MISSING_SPLIT")) return "此 APK 缺少分包，请选择完整的独立 APK。";
        if(text.Contains("unauthorized")) return "请在头显中允许这台电脑进行 USB 调试。";
        if(text.Length==0) return "未收到 ADB 的结果，请检查头显。";
        return text;
    }
    public virtual string State()
    {
        Serial=AdbTools.Detect(args=>Run(args),Serial).Serial;
        return "device";
    }
    public static string Hash(Stream source)
    {
        using (var sha=SHA256.Create()) return BitConverter.ToString(sha.ComputeHash(source)).Replace("-","");
    }
    public string Install(string path,string package)
    {
        using (var locked=File.Open(path, FileMode.Open, FileAccess.Read, FileShare.Read)) {
            if (ApkReader.GetPackage(path)!=package) throw new IOException("安装包已变化，请重新选择。");
            if (State()!="device") throw new IOException("请连接一台 Quest 并允许 USB 调试。");
            var result=Run(Target+"install -r \""+path+"\"",600);
            if(!Regex.IsMatch(result,@"(?m)^Success\s*$")) throw new IOException(Friendly(result));
            try {
                var pm=Run(Target+"shell pm path "+package,25);
                if (!Regex.IsMatch(pm,@"(?m)^package:/[^\r\n]+\.apk\s*$")) throw new IOException("未查到对应的安装路径。");
            } catch (Exception e) { throw new IOException("安装命令已成功，但未能完成核对。"+e.Message); }
            return "安装成功，已在头显核对包名。";
        }
    }
}
