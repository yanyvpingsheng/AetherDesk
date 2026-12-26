using System;
using System.Diagnostics;
using System.Globalization;
using System.IO;
using System.IO.Compression;
using System.Reflection;
using System.Windows.Forms;
[assembly:AssemblyTitle("AetherDesk Setup")]
[assembly:AssemblyProduct("AetherDesk")]
[assembly:AssemblyVersion("0.1.0.0")]

static class Setup {
    const string Version="0.1.0";
    static readonly bool Chinese=CultureInfo.CurrentUICulture.TwoLetterISOLanguageName=="zh";
    static string T(string en,string zh){return Chinese?zh:en;}
    const string Title="AetherDesk  "+Version;
    static void Extract(string target) {
        if(File.Exists(target)||Directory.Exists(target))throw new IOException(
            T("The destination exists. Move it aside to preserve your settings, then retry.","目标目录已存在。请先将原目录移到别处以保留设置，再重试。")+"\n"+target);
        var tmp=target+".install-"+Guid.NewGuid().ToString("N");
        Directory.CreateDirectory(tmp);
        try{
            using(var stream=Assembly.GetExecutingAssembly().GetManifestResourceStream("AetherDesk.zip"))
            using(var zip=new ZipArchive(stream,ZipArchiveMode.Read)){
                foreach(var entry in zip.Entries){
                    var name=entry.FullName.Replace('/','\\');
                    string file=Path.GetFullPath(Path.Combine(tmp,name));
                    if(name.Contains(":")||Path.IsPathRooted(name)||!file.StartsWith(tmp+"\\",StringComparison.OrdinalIgnoreCase))
                        throw new InvalidDataException("Invalid package path.");
                    if(name.EndsWith("\\"))continue;
                    Directory.CreateDirectory(Path.GetDirectoryName(file));
                    using(var src=entry.Open())
                    using(var dst=File.Open(file,FileMode.CreateNew,FileAccess.Write))src.CopyTo(dst);
                }
            }
            if(!File.Exists(Path.Combine(tmp,"AetherHub.exe")))throw new InvalidDataException("Incomplete package.");
            Directory.Move(tmp,target);
        } finally {
            if(Directory.Exists(tmp))Directory.Delete(tmp,true);
        }
    }
    static void Shortcut(string dir){
        string programs=Environment.GetFolderPath(Environment.SpecialFolder.Programs);
        string link=Path.Combine(programs,"AetherDesk "+Version+".lnk");
        if(File.Exists(link))return;
        dynamic shell=Activator.CreateInstance(Type.GetTypeFromProgID("WScript.Shell"));
        dynamic item=shell.CreateShortcut(link);
        item.TargetPath=Path.Combine(dir,"AetherHub.exe");item.WorkingDirectory=dir;item.Save();
    }
    [STAThread] static int Main(string[] args){
        bool unpack=args.Length==2&&args[0]=="--extract";
        try{
            if(unpack){Extract(Path.GetFullPath(args[1]));return 0;}
            string target=Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),"AetherDesk",Version);
            string msg=T("Install AetherDesk for this Windows user?","为当前 Windows 用户安装以太桌面？")+
              "\n\n"+target+"\n\n"+T("Setup adds a Start menu shortcut. The hub can download Android tools on first use (about 17 MiB).",
              "安装将创建开始菜单快捷方式。首次使用时可在启动器中下载约 17 MiB 的安卓组件。")+
              "\n\n"+T("Source available under MITNC-1.1. Third-party terms are included.","项目采用 MITNC-1.1 源码公开许可，附带第三方声明。");
            if(MessageBox.Show(msg,Title,MessageBoxButtons.OKCancel,MessageBoxIcon.Information)!=DialogResult.OK)return 0;
            Extract(target);
            try{Shortcut(target);}catch(Exception){MessageBox.Show(T("Installed without a shortcut. Start AetherHub.exe from ","未能创建快捷方式，可从此目录打开 AetherHub.exe\n")+target,Title);}
            Process.Start(new ProcessStartInfo(Path.Combine(target,"AetherHub.exe")){WorkingDirectory=target,UseShellExecute=false});
            return 0;
        }catch(Exception e){
            if(!unpack)MessageBox.Show(e.Message,Title,MessageBoxButtons.OK,MessageBoxIcon.Error);
            return 1;
        }
    }
}
