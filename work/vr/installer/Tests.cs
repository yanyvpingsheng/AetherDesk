using System;
using System.Collections.Generic;
using System.IO;
using System.IO.Compression;
using System.Text;
using System.Text.RegularExpressions;
using System.Linq;
internal sealed class FakeQuest : VrInstall {
    internal const string Package="org.example.player";
    internal string sample,listed="",abis="arm64-v8a,armeabi-v7a",sdk="32",state="device",model="Quest 2",account="0";
    internal int pulls,installs;
    internal bool installed=true,fail=false,verify=true;
    internal FakeQuest(string baseDir,string apk):base(baseDir){sample=apk;Serial="USBTEST";}
    public override string State(){return state;}
    protected override string Run(string args,int seconds=10){
        if (!args.StartsWith("-s "+Serial+" "))throw new Exception("not serial selected");
        args=args.Substring(("-s "+Serial+" ").Length);
        if(args.StartsWith("pull ")){
            var m=Regex.Match(args,@"^pull ""(/sdcard/Download/.+\.apk)"" ""([^""]+\.apk)""$",RegexOptions.IgnoreCase);
            if(!m.Success||!VrInstall.RemotePath(m.Groups[1].Value))throw new Exception("unsafe pull");
            pulls++;
            File.Copy(sample,m.Groups[2].Value,false);return "copied";
        }
        if(args.StartsWith("shell -T \"if [ -d /sdcard/Download ]"))return listed;
        if(args.StartsWith("shell -T \"getprop ro.product.model;")){
            if(!args.EndsWith("pm list packages --user 0 "+Package+"\""))throw new Exception("unexpected package");
            return model+"\n"+account+"\n"+sdk+"\n"+abis+"\npackage:"+Package+".other\n"+(installed?"package:"+Package+"\n":"");
        }
        if(args.StartsWith("install ")){
            if(!Regex.IsMatch(args,@"^install -r ""[^""]*\\verified.apk""$"))throw new Exception("bad install flags");
            installs++;
            string path=args.Split('"')[1];
            bool locked;
            try { using(var rw=File.Open(path,FileMode.Open,FileAccess.Write,FileShare.ReadWrite)){} locked=false; }
            catch(IOException){locked=true;}
            if(!locked)throw new Exception("staged file not locked");
            using(var opened=File.OpenRead(path))if(Quest.Hash(opened)!=Tests.Digest)throw new Exception("bad payload");
            if(fail)return "Failure [INSTALL_FAILED_UPDATE_INCOMPATIBLE]";
            installed=true;return "Performing Streamed Install\nSuccess";
        }
        if(args=="shell pm path "+Package)return verify?"package:/data/app/sample/base.apk":"";
        throw new Exception("unknown ADB command "+args);
    }
}
internal static class Tests {
    internal static string Digest;
    // A tiny, unsigned parser fixture. No network downloads, vendor APK, or
    // redistribution of an installed application is needed to run these tests.
    static string Sample(string dir){
        Directory.CreateDirectory(dir);
        string path=Path.Combine(dir,"sample.apk");
        using(var output=new FileStream(path,FileMode.Create,FileAccess.Write))
        using(var zip=new ZipArchive(output,ZipArchiveMode.Create)){
            zip.CreateEntry("lib/arm64-v8a/libexample.so");
            using(var data=new MemoryStream())
            using(var w=new BinaryWriter(data)){
                string[] words={"manifest","package",FakeQuest.Package,"http://schemas.android.com/apk/res/android","versionName","1.2.3","uses-sdk","minSdkVersion","application","label","Sample"};
                w.Write(0x00080003);w.Write(0);
                w.Write(0x001c0001);w.Write(0);w.Write(words.Length);w.Write(0);w.Write(256);w.Write(28+4*words.Length);w.Write(0);
                int offset=0;
                foreach(string word in words){w.Write(offset);offset+=3+word.Length;}
                foreach(string word in words){
                    w.Write((byte)word.Length);w.Write((byte)word.Length);
                    w.Write(Encoding.UTF8.GetBytes(word));w.Write((byte)0);
                }
                while(data.Position%4!=0)w.Write((byte)0);
                var end=data.Position;data.Position=12;w.Write((int)end-8);data.Position=end;
                Action<int,int> start=(name,count)=>{
                    w.Write(0x00100102);w.Write(36+count*20);w.Write(1);w.Write(-1);w.Write(-1);w.Write(name);
                    w.Write(0x00140014);w.Write(count);w.Write(0);
                };
                Action<int> close=name=>{
                    w.Write(0x00100103);w.Write(24);w.Write(1);w.Write(-1);w.Write(-1);w.Write(name);
                };
                Action<int,int,int,int> attr=(ns,name,kind,value)=>{
                    w.Write(ns);w.Write(name);w.Write(-1);w.Write(8|(kind<<24));w.Write(value);
                };
                start(0,2);attr(-1,1,3,2);attr(3,4,3,5);
                start(6,1);attr(3,7,16,24);close(6);
                start(8,1);attr(3,9,3,10);close(8);close(0);
                data.Position=4;w.Write((int)data.Length);data.Position=0;
                using(var manifest=zip.CreateEntry("AndroidManifest.xml").Open())data.CopyTo(manifest);
            }
        }
        using(var input=File.OpenRead(path))Digest=Quest.Hash(input);
        return path;
    }
    static int n;
    static void Check(bool good,string what){++n;if(!good)throw new Exception("test "+n+" "+what);}
    static void Deny(FakeQuest q,string expected,params string[] args){
        try{q.Execute(args);}
        catch(Exception e){
            Check(e.Message.Contains(expected),expected+" got "+e.Message);
            return;
        }
        throw new Exception("expected failure "+expected);
    }
    static int Main(){
        string baseDir=Path.GetFullPath("fixture");
        string apk=Sample(baseDir);
        string hash=Digest,bad=new string('A',64);
        var q=new FakeQuest(baseDir,apk);
        string remote="/sdcard/Download/例子 (1).apk";
        string info="OK\t"+FakeQuest.Package+"\t"+hash+"\t"+new FileInfo(apk).Length+"\tSample\t1.2.3\t";
        Check(ApkReader.Describe(apk).Abis.Count>0,"abi");
        Check(ApkReader.Describe(apk).MinSdk>0,"min");
        Check(q.Execute(new[]{"probe",apk})==info+"update","probe update");
        q.installed=false;
        Check(q.Execute(new[]{"probe",apk})==info+"new","probe new");
        q.state="unauthorized";
        Check(q.Execute(new[]{"probe",apk})==info+"unknown","probe disconnected");
        Deny(q,"调试","install",apk,hash);
        Deny(q,"调试","list");
        q.state="device";
        q.model="wrong";Deny(q,"主账号","probe",apk);q.model="Quest 2";
        q.account="14";Deny(q,"主账号","probe",apk);q.account="0";
        q.sdk="5";Deny(q,"API","probe",apk);q.sdk="32";
        q.abis="arm-none";Deny(q,"架构","probe",apk);q.abis="arm64-v8a,armeabi-v7a";
        foreach(string invalid in new[]{"/data/tmp/evil.apk","/sdcard/Download/../dir/name.apk","/sdcard/Download/../evil.apk",
                    "/sdcard/Download/cat\t.apk","/sdcard/Download/a.apk\nbad.apk","/sdcard/Download/\".apk",
                    "/sdcard/Download/a\\b.apk","/sdcard/Download/app.apk.obb", "/sdcard/Download/app.apks", 
                    "/sdcard/Download/x\u202e.apk", "/sdcard/Download/.apk", "/storage/emulated/0/Download/name.apk"}){
            Check(!VrInstall.RemotePath(invalid),"remote reject");
        }
        Check(q.Execute(new[]{"list"})=="OK","empty list");
        q.listed=remote+"\0"+remote+"\0/sdcard/Download/b.apk\0/sdcard/Download/folder/c.apk\0/sdcard/Download/e.aab\0";
        Check(q.Execute(new[]{"list"})=="OK\n/sdcard/Download/b.apk\n"+remote,"list");
        Check(q.Execute(new[]{"probe",remote})==info+"new"&&q.pulls==1,"probe quest");
        Deny(q,"变化","install",remote,bad);
        Deny(q,"变化","install",apk,bad);
        Deny(q,"确认","install",apk,"");
        Deny(q,"确认","install",apk,hash+"x");
        Deny(q,"确认","install",apk);
        Deny(q,"本地独立","probe",@".\a.apk");
        Deny(q,"本地独立","probe",@"C:\folder\app.apk:evil.apk");
        Deny(q,"本地独立","probe",@"\\machine\folder\file.apk");
        Check(q.installs==0,"denial sent no install");
        Check(q.Execute(new[]{"install",apk,hash.ToLowerInvariant()}).StartsWith("OK\t"+FakeQuest.Package+"\t")&&q.installs==1,"install local");
        Check(q.Execute(new[]{"install",remote,hash}).StartsWith("OK\t"+FakeQuest.Package+"\t")&&q.pulls==3&&q.installs==2,"install quest");
        q.fail=true;Deny(q,"签名","install",apk,hash);q.fail=false;
        q.verify=false;Deny(q,"未能完成核对","install",apk,hash);q.verify=true;
        Check(Directory.GetDirectories(Path.Combine(baseDir,"live"),"apk-*").Length==0,"staging cleaned");
        string store=Path.Combine(baseDir,"store","apk");Directory.CreateDirectory(store);
        string swapped=Path.Combine(store,bad+".apk");
        File.Copy(apk,swapped,false);
        try{Deny(q,"校验","probe",swapped);}finally{File.Delete(swapped);}
        Console.WriteLine(n+" VR APK protocol, ABI, device, immutable snapshot and simulated install checks passed. No device writes.");
        return 0;
    }
}
