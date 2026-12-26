using System;
using System.IO;
using System.IO.Compression;
using System.Collections.Generic;
using System.Linq;
using System.Text;
using System.Text.RegularExpressions;
using System.Security.Cryptography;

// All destinations are relative to the app. Incoming names must additionally
// belong to the distribution allowlist. No ZIP entries are extracted by name.
internal sealed class Install {
    internal readonly string Root;
    internal const string Pending=".updates/pending.txt";
    internal const string Stock="stock.txt";
    const string Legacy="4419a01c34cf50eb9d4faff98b822c3f35f1d11b1237e152e7e791e36293b41a";
    internal Install(string folder){
        Root=Path.GetFullPath(folder).TrimEnd('\\')+"\\";
        if((File.GetAttributes(Root)&FileAttributes.ReparsePoint)!=0)throw new IOException();
    }
    internal static string Digest(byte[] bytes){
        using(var sha=SHA256.Create())return BitConverter.ToString(sha.ComputeHash(bytes)).Replace("-","").ToLowerInvariant();
    }
    internal string PathFor(string key){
        var item=Root;
        foreach(string part in key.Split('/')){
            if(part.Length==0||part=="."||part==".."||part.EndsWith(" ")||part.EndsWith(".")||
               part.IndexOfAny(Path.GetInvalidFileNameChars())>=0)throw new InvalidDataException("Invalid path.");
            item=Path.Combine(item,part);
            try{
                if((File.GetAttributes(item)&FileAttributes.ReparsePoint)!=0)throw new IOException("Redirected path.");
            }catch(FileNotFoundException){}catch(DirectoryNotFoundException){}
        }
        return item;
    }
    internal byte[] Read(string key,int max=64*1024*1024){
        string path=PathFor(key);
        if(!File.Exists(path))return null;
        using(var stream=new FileStream(path,FileMode.Open,FileAccess.Read,FileShare.Read|FileShare.Delete)){
            if(stream.Length>max)throw new InvalidDataException("Unexpected file size.");
            byte[] bytes=new byte[(int)stream.Length];
            int at=0;
            while(at<bytes.Length){
                int n=stream.Read(bytes,at,bytes.Length-at);
                if(n==0)throw new EndOfStreamException();
                at+=n;
            }
            return bytes;
        }
    }
    internal string Text(string key,int max=1024){
        var bytes=Read(key,max);
        return bytes==null?"":new UTF8Encoding(false,true).GetString(bytes);
    }
    internal Version Current(){
        var raw=Text("version.txt",32);
        if(raw==""&&Digest(Read("AetherDesk.exe"))==Legacy)return new Version(0,1,0);
        Version installed;
        if(!Version.TryParse(raw,out installed)||installed.Build<0||installed.Revision>=0||
           installed.ToString()!=raw||!File.Exists(PathFor("AetherDesk.exe")))throw new InvalidDataException("Not an AetherDesk install.");
        return installed;
    }
    internal void WriteText(string key,string value){Write(key,Encoding.UTF8.GetBytes(value));}
    internal void Delete(string key){File.Delete(PathFor(key));}
    internal void Write(string key,byte[] bytes){
        var path=PathFor(key);
        var dir=Path.GetDirectoryName(path);
        Directory.CreateDirectory(dir);
        var tmp=Path.Combine(dir,".ad-"+Guid.NewGuid().ToString("N")+".tmp");
        try{
            using(var s=new FileStream(tmp,FileMode.CreateNew,FileAccess.Write,FileShare.None)){
                s.Write(bytes,0,bytes.Length);s.Flush(true);
            }
            if(!File.Exists(path))File.Move(tmp,path);
            else File.Replace(tmp,path,null);
        } finally { if(File.Exists(tmp))File.Delete(tmp); }
    }
}

// A complete archive must pass all checks before any live pointer changes.
// Hold validated bytes in memory, including on offline retries.
internal sealed class UpdatePlan {
    const string Feature="Link工具/VR/features/";
    static readonly string[] Modules={Feature,"插件/clock/","插件/focus/","插件/fireflies/"};
    static readonly string[] Core={"AetherDesk.exe","AetherHub.exe","AetherPhone.exe","AetherUpdate.exe",
        "Link工具/VR/Apk.exe","Link工具/VR/Host.exe","Link工具/VR/QuestText.jar","Link工具/VR/Store.jar",
        "Link工具/VR/openxr_loader.dll","Link工具/VR/pinyin/pinyin.bin","scripts/Dependencies.ps1"};
    static readonly string[] Docs={"README.md","README.zh-CN.md","THIRD_PARTY.md","LICENSE","docs/USAGE.md",
        "docs/PLUGINS.md","docs/SCENES.md","licenses/scrcpy-2.7.txt","licenses/FFmpeg-LGPL-2.1.txt",
        "Link工具/VR/OpenXR-LICENSE.txt","Link工具/VR/pinyin/THIRD-PARTY-NOTICES.txt"};
    static readonly string[] Examples={"examples/Clock.cpp","examples/ModApi.h","examples/evening/name.txt",
        "examples/evening/enabled.txt","examples/evening/preset.ini"};
    static readonly string[] Art={"场景/model.obj","场景/packs/暖金/tile.png","场景/packs/暖金/look.ini",
        "场景/packs/冰蓝/tile.png","场景/packs/冰蓝/look.ini","场景/packs/像素/tile.png","场景/packs/像素/look.ini"};
    readonly Dictionary<string,byte[]> files=new Dictionary<string,byte[]>(StringComparer.Ordinal);
    readonly List<string> moduleData=new List<string>(),markers=new List<string>();
    internal readonly Feed Release;
    readonly Install disk;
    static void Require(bool ok){if(!ok)throw new InvalidDataException("Inconsistent update payload.");}
    string Value(string key){return new UTF8Encoding(false,true).GetString(files[key]);}
    static Dictionary<string,string> Baseline(string raw){
        var result=new Dictionary<string,string>();
        foreach(var line in raw.Split(new[]{'\n','\r'},StringSplitOptions.RemoveEmptyEntries)){
            Require(line.Length>66&&line.Substring(64,2)=="  ");
            var name=line.Substring(66);
            Require(Art.Contains(name)&&!result.ContainsKey(name));
            result.Add(name,line.Substring(0,64));
        }
        return result;
    }
    internal UpdatePlan(Install install,Feed release,byte[] archive){
        Release=release;disk=install;
        release.CheckArchive(archive);
        Require(new Version(release.Version)>disk.Current());
        var allowed=new HashSet<string>(Core.Concat(Docs).Concat(Examples).Concat(Art),StringComparer.Ordinal);
        allowed.UnionWith(new[]{"场景/scene.ini","version.txt","abi.txt",Install.Stock});
        foreach(string prefix in Modules){
            allowed.Add(prefix+"current.txt");
            if(prefix!=Feature){allowed.Add(prefix+"enabled.txt");allowed.Add(prefix+"name.txt");}
        }
        long limit=96*1024*1024;
        using(var memory=new MemoryStream(archive,false))
        using(var zip=new ZipArchive(memory,ZipArchiveMode.Read,false,Encoding.UTF8)){
            Require(zip.Entries.Count==allowed.Count+2*Modules.Length);
            foreach(var entry in zip.Entries){
                string name=entry.FullName;
                Require(name.Length<=128&&!files.ContainsKey(name)&&entry.Length>0&&entry.Length<=32*1024*1024);
                if(!allowed.Contains(name)){
                    var prefix=Modules.FirstOrDefault(p=>name.StartsWith(p,StringComparison.Ordinal));
                    Require(prefix!=null&&Regex.IsMatch(name.Substring(prefix.Length),@"\A[0-9a-f]{64}\.(dll|sig)\z"));
                }
                Require((limit-=entry.Length)>=0);
                var data=new byte[(int)entry.Length];
                using(var s=entry.Open()){
                    int at=0;
                    while(at<data.Length){
                        int n=s.Read(data,at,data.Length-at);
                        if(n<=0)throw new EndOfStreamException();
                        at+=n;
                    }
                    Require(s.ReadByte()==-1);
                }
                files.Add(name,data);
            }
        }
        Require(allowed.All(files.ContainsKey)&&Value("version.txt")==release.Version&&Value("abi.txt")==release.Abi);
        var stock=Baseline(Value(Install.Stock));
        foreach(var name in Art)Require(stock.ContainsKey(name)&&stock[name]==Install.Digest(files[name]));
        foreach(var prefix in Modules){
            var marker=prefix+"current.txt";
            string hash=Value(marker);
            Require(Regex.IsMatch(hash,@"\A[0-9a-f]{64}\z"));
            var dll=prefix+hash+".dll";var sig=prefix+hash+".sig";
            Require(files.ContainsKey(dll)&&files.ContainsKey(sig)&&Install.Digest(files[dll])==hash);
            Feed.Verify(files[dll],files[sig]);
            // Leave intentionally removed or replaced built-ins alone.
            if(prefix!=Feature&&(!File.Exists(disk.PathFor(marker))||File.Exists(disk.PathFor(prefix+"preset.ini"))))continue;
            moduleData.Add(dll);moduleData.Add(sig);markers.Add(marker);
        }
    }
    internal bool Compatible {get{return disk.Text("abi.txt",128)==Release.Abi;}}
    bool Equal(string path){
        byte[] current=disk.Read(path);
        return current!=null&&current.Length==files[path].Length&&Install.Digest(current)==Install.Digest(files[path]);
    }
    internal bool Changes(string key){return !Equal(key);}
    internal bool NeedsExit {get{return !Compatible||Core.Any(p=>!Equal(p));}}
    internal bool HotChanged {get;private set;}
    internal string CachePath {get{return ".updates/"+Release.Hash+".zip";}}
    internal void Stage(byte[] archive){
        Release.CheckArchive(archive);
        disk.Write(CachePath,archive);
        disk.Write(Install.Pending,Release.Manifest);
    }
    internal static UpdatePlan Resume(Install disk){
        var pending=disk.Read(Install.Pending,1024);
        if(pending==null)return null;
        var release=Feed.Parse(pending);
        if(new Version(release.Version)<=disk.Current()){
            disk.Delete(Install.Pending);
            disk.Delete(".updates/"+release.Hash+".zip");
            return null;
        }
        return new UpdatePlan(disk,release,disk.Read(".updates/"+release.Hash+".zip"));
    }
    // Atomically replace individual files. A failed commit restores previous
    // contents in reverse order. On process interruption the signed pending
    // record remains, version.txt changes last, and retry is idempotent.
    bool Commit(IEnumerable<string> order){
        var undo=new Stack<KeyValuePair<string,byte[]>>();
        try{
            foreach(string key in order){
                if(Equal(key))continue;
                var original=disk.Read(key);
                disk.Write(key,files[key]);
                undo.Push(new KeyValuePair<string,byte[]>(key,original));
            }
            return undo.Count!=0;
        }catch{
            foreach(var item in undo){
                try{if(item.Value==null)disk.Delete(item.Key);else disk.Write(item.Key,item.Value);}
                catch(IOException){}catch(UnauthorizedAccessException){}
            }
            throw;
        }
    }
    List<string> LiveFiles(){
        var order=new List<string>(moduleData);
        var original=Baseline(disk.Text(Install.Stock,8192));
        foreach(string name in Art){
            var path=disk.PathFor(name);
            var info=new FileInfo(path);
            if(info.Exists&&info.Length<=32*1024*1024&&original.ContainsKey(name)&&original[name]==Install.Digest(disk.Read(name)))
                order.Add(name);
        }
        order.AddRange(markers);
        return order;
    }
    internal bool PublishLive(){
        if(!Compatible)return false;
        HotChanged|=Commit(LiveFiles());
        return HotChanged;
    }
    internal void Complete(){
        var baseVersion=disk.Current();
        Require(new Version(Release.Version)>baseVersion);
        // The first public build had no version marker. Keep a verified base
        // identity on disk even if power fails after replacing its executable.
        if(!File.Exists(disk.PathFor("version.txt")))disk.WriteText("version.txt",baseVersion.ToString());
        var order=new List<string>();
        // The worker replacing itself is deliberately the last executable.
        order.AddRange(Core.Where(k=>k!="AetherUpdate.exe"));
        order.AddRange(Docs);
        foreach(var name in Examples)if(!File.Exists(disk.PathFor(name)))order.Add(name);
        order.AddRange(LiveFiles());
        order.Add("AetherUpdate.exe");
        order.Add(Install.Stock);order.Add("abi.txt");order.Add("version.txt");
        Commit(order);
        Require(disk.Current().ToString()==Release.Version);
        disk.Delete(Install.Pending);
        disk.Delete(CachePath);
    }
}
