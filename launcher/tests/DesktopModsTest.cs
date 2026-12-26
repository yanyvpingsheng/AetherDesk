using System;
using System.IO;
using System.Text;
using System.Web.Script.Serialization;
using System.Collections.Generic;

internal static class DesktopModsTest {
    static int checks;
    static void Check(bool ok){
        if(!ok)throw new Exception("Desktop mod check failed: "+(checks+1));
        checks++;
    }
    static void Reject(Action f){
        try{f();}catch(InvalidDataException){Check(true);return;}catch(IOException){Check(true);return;}
        throw new Exception("Accepted invalid input at "+(checks+1));
    }
    static string Page(string action){
        return "{\"title\":\"Tools\",\"cards\":[{\"title\":{\"zh\":\"记录\"},\"action\":\""+action+"\"}]}";
    }
    static void Main(){
        string root=Path.Combine(Path.GetTempPath(),"AetherDesk-mods-"+Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(root);
        try{
            var mods=new DesktopMods(root);
            Check(Directory.Exists(mods.Folder) && mods.Errors==0);
            Check(!mods.Refresh());
            Check(mods.InstallSample() && !mods.InstallSample());
            Check(mods.Refresh() && mods.Pages.Count==1 && mods.Errors==0);
            var sample=mods.Pages[0];
            Check(sample.Id=="scene-switcher" && sample.Enabled && sample.Pin);
            Check(sample.Title(true)=="场景切换器" && sample.Title(false)=="Scene switcher");
            Check(sample.Cards[3].Action=="scene:library" && sample.Cards[0].Label(true)=="切换");
            Check(sample.Cards[3].Title(true)=="星穹书阁" && sample.Cards[3].Label(false)=="Switch");
            string[] extra={"courtyard","penthouse","resort","cabin","atelier","station","skies","aquarium"};
            Check(sample.Cards.Count==13 && sample.Cards[12].Action=="scene:off");
            for(int i=0;i<extra.Length;i++){
                var card=sample.Cards[4+i];
                Check(card.Action=="scene:"+extra[i] && card.Title(true)!=card.Title(false));
            }
            Check(!mods.Refresh());
            string sampleFile=Path.Combine(mods.Folder,"scene-switcher.json");
            string legacy=DesktopMods.OriginalSample;
            File.WriteAllText(sampleFile,legacy,new UTF8Encoding(false));
            var unchanged=File.GetLastWriteTimeUtc(sampleFile);
            Check(mods.Refresh() && !mods.Refresh() && mods.Pages[0].Cards.Count==13);
            Check(!mods.InstallSample() && File.ReadAllText(sampleFile)==legacy &&
                File.GetLastWriteTimeUtc(sampleFile)==unchanged);
            string copy=Path.Combine(mods.Folder,"user-copy.json");
            File.Copy(sampleFile,copy);
            Check(mods.Refresh() && mods.Pages[1].Cards.Count==5);
            File.Delete(copy);
            foreach(var custom in new[]{legacy+" ",legacy.Replace("灯笼街","我的街道"),"\ufeff"+legacy}){
                File.WriteAllText(sampleFile,custom,new UTF8Encoding(false));
                Check(mods.Refresh() && !mods.Refresh() && mods.Pages[0].Cards.Count==5);
                Check(!mods.InstallSample() && File.ReadAllBytes(sampleFile).Length==Encoding.UTF8.GetByteCount(custom));
            }
            File.WriteAllText(sampleFile,legacy,new UTF8Encoding(false));
            Check(mods.Refresh() && mods.Pages[0].Cards.Count==13);
            mods.SetEnabled(sample.Id,false);
            Check(mods.Refresh() && !mods.Pages[0].Enabled && !mods.Refresh());
            mods=new DesktopMods(root);
            Check(mods.Refresh() && !mods.Pages[0].Enabled && mods.Pages[0].Cards.Count==13);
            string file=Path.Combine(mods.Folder,"tools.json");
            string events=Path.Combine(mods.Folder,"events");
            string log=Path.Combine(events,"tools.json");
            string valid=Page("signal:snap");
            File.WriteAllText(file,valid,Encoding.UTF8);
            Check(mods.Refresh() && mods.Pages.Count==2 && mods.Errors==0);
            Check(mods.Pages[1].Cards[0].Title(false)=="记录" && !File.Exists(log));
            var stamp=File.GetLastWriteTimeUtc(file);
            File.WriteAllText(file,Page("signal:mark"),Encoding.UTF8);
            File.SetLastWriteTimeUtc(file,stamp);
            Check(mods.Refresh() && !mods.Refresh() && mods.Pages[1].Cards[0].Action=="signal:mark");
            Reject(()=>mods.Signal("tools","snap"));
            Reject(()=>mods.Signal("../x","mark"));
            Reject(()=>mods.Signal("tools","../x"));
            Reject(()=>mods.SetEnabled("nul",false));
            Reject(()=>mods.SetEnabled("..\\escape",false));
            mods.Signal("tools","mark");
            string first=File.ReadAllText(log);
            var data=new JavaScriptSerializer().Deserialize<Dictionary<string,string>>(first);
            Check(data["name"]=="mark" && data["id"]=="tools" && data["utc"].EndsWith("Z"));
            mods.Signal("tools","mark");
            Check(first!=File.ReadAllText(log) && !mods.Refresh());
            mods.SetEnabled("tools",false);
            Reject(()=>mods.Signal("tools","mark"));
            mods.SetEnabled("tools",true);
            Check(mods.Refresh());
            using(new FileStream(file,FileMode.Open,FileAccess.Write,FileShare.None)){
                Check(mods.Refresh() && mods.Errors==1 && mods.Pages.Count==2);
            }
            Check(mods.Refresh() && mods.Errors==0);
            foreach(string bad in new[]{"{",Page("cmd.exe"),Page("signal:con"),Page("signal:.."),
                Page("signal:"+new string('x',33)),Page("sky:blue"),Page("SCENE:lane"),Page("home "),
                Page("scene:penthouse "),Page("scene:future"),
                "{\"title\":\"x\",\"cards\":[]}",Page("home").Replace("title","command"),
                new string('x',32769),new string('[',10000),"{\"__type\":\"System.IO.File\"}"}){
                File.WriteAllText(file,bad);
                mods.Refresh();
                Check(mods.Errors==1 && mods.Pages.Count==2 && !mods.Refresh());
                Check(mods.Pages[1].Cards[0].Action=="signal:mark");
                Reject(()=>mods.Signal("tools","mark"));
            }
            File.WriteAllBytes(file,new byte[]{0xc0,0xff});
            mods.Refresh();
            Check(mods.Errors==1 && mods.Pages.Count==2);
            File.WriteAllText(file,Page(""));
            Check(mods.Refresh() && mods.Errors==0 && mods.Pages[1].Cards[0].Action=="");
            File.Delete(file);
            Check(mods.Refresh() && mods.Pages.Count==1 && !mods.Refresh());
            File.WriteAllText(Path.Combine(mods.Folder,"Bad Name.json"),valid);
            Check(mods.Refresh() && mods.Errors==1 && mods.Pages.Count==1);
            for(int i=0;i<36;i++)File.WriteAllText(Path.Combine(mods.Folder,"a"+i+".json"),valid);
            Check(mods.Refresh() && mods.Errors>=1 && mods.Pages.Count<=32);
            Console.WriteLine("Desktop mods: "+checks+" checks passed.");
        }finally{
            Directory.Delete(root,true);
        }
    }
}
