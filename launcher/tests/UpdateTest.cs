using System;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Text;

static class UpdateTest {
    static int n;
    static void Test(bool ok){n++;if(!ok)throw new Exception("Check "+n);}
    static void Denied(Action action){
        try{action();}catch(InvalidDataException){Test(true);return;}
        catch(System.Security.Cryptography.CryptographicException){Test(true);return;}
        throw new Exception("Rejection expected");
    }
    static int Main(string[] args){
        byte[] bytes=File.ReadAllBytes(args[0]);
        var feed=Feed.Parse(File.ReadAllBytes(args[1]));
        feed.CheckArchive(bytes);
        var folder=Path.Combine(args[2],"test-"+Guid.NewGuid().ToString("N"));
        ZipFile.ExtractToDirectory(args[0],folder);
        var fs=new Install(folder);
        const string marker="Link工具/VR/features/current.txt";
        const string phone="Link工具/VR/mobile.txt";
        const string active="插件/focus/enabled.txt";
        const string scene="场景/scene.ini";
        const string art="场景/packs/冰蓝/look.ini";
        const string custom="插件/local/preset.ini";
        string initial=fs.Text(marker);
        Denied(()=>new UpdatePlan(fs,feed,bytes));
        fs.WriteText("version.txt","0.1.0");
        fs.WriteText(phone,"SIMULATED_PHONE");
        fs.WriteText(scene,"sky=3");
        fs.WriteText("Link工具/VR/layout-2.txt","layout fixture");
        fs.WriteText(active,"0");fs.WriteText(art,"red=0.9");fs.WriteText(custom,"model=0");
        fs.WriteText("update-off.txt","1");
        fs.WriteText("language.txt","zh");
        fs.WriteText("截图/private.png","placeholder");
        fs.WriteText(marker,new string('a',64));
        var bad=(byte[])bytes.Clone();bad[120]^=1;
        Denied(()=>new UpdatePlan(fs,feed,bad));
        Test(fs.Text(marker)!=initial);
        var plan=new UpdatePlan(fs,feed,bytes);
        Test(plan.Compatible&&!plan.NeedsExit);
        plan.Stage(bytes);
        fs.Write(plan.CachePath,bad);
        Denied(()=>UpdatePlan.Resume(fs));
        Test(fs.Text(marker)!=initial);
        plan.Stage(bytes);
        var resumed=UpdatePlan.Resume(fs);
        Test(resumed.PublishLive()&&fs.Text(marker)==initial);
        resumed.Complete();
        Test(fs.Current().ToString()==feed.Version&&UpdatePlan.Resume(fs)==null);
        Test(fs.Text(active)=="0"&&fs.Text(art)=="red=0.9"&&fs.Text(scene)=="sky=3");
        Test(fs.Text(phone)=="SIMULATED_PHONE"&&fs.Text(custom)=="model=0");
        fs.WriteText("version.txt","0.1.0");fs.WriteText("abi.txt",new string('b',64));
        fs.WriteText(marker,new string('c',64));
        fs.WriteText("AetherDesk.exe","old binary");
        fs.WriteText("AetherHub.exe","old hub");
        var cold=new UpdatePlan(fs,feed,bytes);
        Test(cold.NeedsExit&&!cold.Compatible&&!cold.PublishLive());
        Test(fs.Text(marker)==new string('c',64));
        cold.Stage(bytes);
        bool locked=false;
        using(File.Open(fs.PathFor("AetherHub.exe"),FileMode.Open,FileAccess.Read,FileShare.Read)){
            try{cold.Complete();}
            catch(IOException){locked=true;}
            catch(UnauthorizedAccessException){locked=true;}
        }
        Test(locked&&fs.Text("AetherDesk.exe")=="old binary"&&fs.Text("AetherHub.exe")=="old hub");
        Test(fs.Text("version.txt")=="0.1.0"&&UpdatePlan.Resume(fs)!=null);
        UpdatePlan.Resume(fs).Complete();
        Test(fs.Text(marker)==initial&&fs.Current().ToString()==feed.Version);
        Test(fs.Text("Link工具/VR/layout-2.txt")=="layout fixture"&&fs.Text("截图/private.png")=="placeholder");
        Test(fs.Text("language.txt")=="zh"&&fs.Text("update-off.txt")=="1");
        Test(fs.Text(active)=="0"&&fs.Text(art)=="red=0.9"&&fs.Text(scene)=="sky=3");
        Test(fs.Text(phone)=="SIMULATED_PHONE"&&fs.Text(custom)=="model=0");
        Denied(()=>fs.PathFor("../escape"));Denied(()=>fs.PathFor("a/b:other"));
        Console.WriteLine("{0} package checks passed: hash, live, incompatible ABI, cache, rollback, retry, user data",n);
        return 0;
    }
}
