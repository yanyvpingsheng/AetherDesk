using System;
using System.IO;
using System.Windows.Forms;
using System.Drawing;
using System.Linq;
using System.Threading;
using System.Reflection;
using System.Collections.Generic;

// BuildHub.ps1 -Test uses a disposable root, mock phone and no update worker.
static class HubTest {
    static int n;
    static string root=AppDomain.CurrentDomain.BaseDirectory;
    static void Check(bool condition,string label){
        if(!condition)throw new Exception(label);
        n++;
    }
    static void Pump(int ms){
        var end=DateTime.UtcNow.AddMilliseconds(ms);
        do{Application.DoEvents();Thread.Sleep(10);}while(DateTime.UtcNow<end);
    }
    static void Log(string message){File.AppendAllText(Path.Combine(root,"progress.log"),message+"\n");}
    static void Shot(Form f,string name){
        Log("drawing "+name);
        Pump(135);
        using(var b=new Bitmap(f.ClientSize.Width,f.ClientSize.Height)){
            Check(!All(f).Any(c=>c.InvokeRequired),"all controls belong to UI thread");
            f.Controls[0].DrawToBitmap(b,new Rectangle(Point.Empty,b.Size));
            b.Save(Path.Combine(root,name+".png"));Log("saved "+name);
        }
    }
    static IEnumerable<Control> All(Control c){
        foreach(Control child in c.Controls){
            if(!child.Visible)continue;
            yield return child;
            foreach(var sub in All(child))yield return sub;
        }
    }
    static void Click(Form h,string name){
        Log("button "+name);var b=All(h).OfType<Button>().FirstOrDefault(c=>c.Text==name||c.Name==name);
        Check(b!=null&&b.Enabled,name);b.PerformClick();Pump(95);if(name.StartsWith("nav:")){
            string actual=(string)typeof(Hub).GetField("active",BindingFlags.NonPublic|BindingFlags.Instance).GetValue(h);
            Log("actual "+actual+" phone visible "+All(h).OfType<QuestPhone.Window>().Any());
            Check(actual==name.Substring(4),"expected "+name+" vs "+actual);
            if(name=="nav:phone")Check(All(h).OfType<QuestPhone.Window>().Any(),"visible phone child");
        }
    }
    static void ClickScene(Hub h,string expected){
        var button=All(h).OfType<Button>().First(c=>c.Text=="切换");
        button.PerformClick();
        Check(File.ReadAllText(Path.Combine(root,@"场景\scene.ini")).Contains(expected),"save from live scene card");
    }
    [STAThread] public static int Main(){
        new Thread(()=>{Thread.Sleep(40000);Console.Error.WriteLine("Test timeout");Environment.Exit(4);}){IsBackground=true}.Start();
        Application.EnableVisualStyles();Application.SetCompatibleTextRenderingDefault(false);
        Application.SetUnhandledExceptionMode(UnhandledExceptionMode.ThrowException);
        Control.CheckForIllegalCrossThreadCalls=true;
        int result=1;
        using(var runner=new Control()){
            runner.CreateControl();
            runner.BeginInvoke((Action)(()=>{
                try{Run();result=0;}catch(Exception e){Log(e.ToString());Console.Error.WriteLine(e.ToString());}
                finally{Application.ExitThread();}
            }));
            Application.Run();
        }
        return result;
    }
    static void Run(){
        Environment.SetEnvironmentVariable("AETHERDESK_LANG","zh");
        // Resolve twice inside the same process. Do not launch either stub.
        string custom=Path.Combine(root,"custom-adb.exe"),local=Path.Combine(root,@"tools\adb.exe");
        string pref=Environment.GetEnvironmentVariable("AETHERDESK_ADB");
        try{
            Environment.SetEnvironmentVariable("AETHERDESK_ADB",null);
            Check(QuestPhone.Adb.ToolPath!=local,"no bundled ADB before setup");
            Directory.CreateDirectory(Path.GetDirectoryName(local));
            File.WriteAllText(local,"test stub");
            Check(QuestPhone.Adb.ToolPath==local,"discover tools without restarting the hub");
            Environment.SetEnvironmentVariable("AETHERDESK_ADB",custom);
            Check(QuestPhone.Adb.ToolPath==custom,"explicit ADB override retained");
        }finally{Environment.SetEnvironmentVariable("AETHERDESK_ADB",pref);}
        string dir=Path.Combine(root,"场景"),shots=Path.Combine(root,"截图");
        Directory.CreateDirectory(dir);Directory.CreateDirectory(shots);
        var ini=Path.Combine(dir,"scene.ini");
        File.WriteAllText(ini,"# hello\ncity=1\nseed=51\nsky=3\nweather=0\nmodel=1\npack=暖金\nangle=15\n");
        foreach(var cmd in new[]{"forest","library","off","lane","festival"}){
            new HubScene(root).Apply("scene:"+cmd);
            int target=Array.IndexOf(new[]{"off","lane","festival","forest","library"},cmd);
            var data=new HubScene(root);
            Check(data.Theme==target,"theme readback");
            Check(File.ReadAllText(ini).Contains("model=1\npack=暖金\nangle=15"),"preserve model");
        }
        new HubScene(root).Apply("sky:day");new HubScene(root).Apply("weather:rain");
        Check(new HubScene(root).Sky==1&&new HubScene(root).Weather==1,"weather");
        Check(File.ReadAllText(ini).Contains("seed=51\n"),"seed");
        new HubScene(root).Apply("scene:library");
        using(var h=new Hub("home")){
            h.StartPosition=FormStartPosition.Manual;h.Location=new Point(-25000,-23000);h.ShowInTaskbar=false;
            h.ClientSize=new Size(1048,686);h.Show();Pump(300);Log("context "+SynchronizationContext.Current);
            Shot(h,"home");
            Click(h,"nav:screenshots");Shot(h,"empty");
            using(var s=typeof(Hub).Assembly.GetManifestResourceStream("scene-3.jpg"))
            using(var img=Image.FromStream(s))img.Save(Path.Combine(shots,"2026-12-26_19-21-23-020_VR视野.png"),System.Drawing.Imaging.ImageFormat.Png);
            Click(h,"刷新");Pump(450);
            Check(All(h).Any(c=>c.Text=="打开原图"&&c.Enabled),"gallery loaded");Shot(h,"gallery");
            Click(h,"nav:phone");Shot(h,"phone");
            Click(h,"nav:updates");Shot(h,"tools");
            Click(h,"nav:plugins");Shot(h,"plugins");
            Click(h,"nav:mod:scene-switcher");Shot(h,"scenes");ClickScene(h,"city=1");
            var path=Path.Combine(root,@"桌面插件\demo.json");
            File.WriteAllText(path,@"{""title"":""Test A"",""pin"":true,""cards"":[{""title"":""Open"",""action"":""screenshots""}]}");
            Pump(1600);Click(h,"nav:mod:demo");
            File.WriteAllText(path,File.ReadAllText(path).Replace("Test A","Test B"));
            Pump(1600);Check(All(h).OfType<Label>().Any(l=>l.Text=="Test B"),"live replacement");
            File.WriteAllText(path,"{");Pump(1500);
            Check(All(h).OfType<Label>().Any(l=>l.Text=="Test B"),"last known good");
            File.Delete(path);Pump(1500);Check(!All(h).Any(c=>c.Name=="nav:mod:demo"),"unload");
            Click(h,"停用");Check(!All(h).Any(c=>c.Name=="nav:mod:scene-switcher"),"disabled");
            Click(h,"启用");Click(h,"nav:home");Click(h,"English");Shot(h,"english");
            h.ClientSize=new Size(1400,823);Click(h,"nav:screenshots");Shot(h,"wide");
            h.ClientSize=new Size(1048,686);Click(h,"nav:phone");Click(h,"简体中文");
            Click(h,"nav:home");h.Close();
        }
        using(var h=new Hub("screenshots")){
            h.StartPosition=FormStartPosition.Manual;h.Location=new Point(-25000,-23000);h.ShowInTaskbar=false;
            h.Show();Pump(550);
            Check(All(h).Any(c=>c.Text=="打开所在位置"&&c.Enabled),"direct launch with an existing screenshot");
            Check(All(h).Any(c=>c.Text=="打开原图"&&c.Enabled),"preview decoded on direct launch");
            Check(!All(h).Any(c=>c.InvokeRequired),"gallery buttons on UI thread");
            string first=Directory.GetFiles(shots,"*.png")[0];
            using(var check=File.Open(first,FileMode.Open,FileAccess.ReadWrite,FileShare.None))Check(check.Length>0,"PNG not locked");
            File.Copy(first,Path.Combine(shots,"2026-12-26_19-22-01-010_手机.png"));
            Pump(2650);
            var page=All(h).OfType<Gallery>().Single();
            Check(page.AccessibleDescription.EndsWith("_手机.png"),"live refresh after capture");
            All(h).OfType<Button>().First(c=>c.AccessibleName=="下一张").PerformClick();
            Pump(300);
            Check(page.AccessibleDescription.EndsWith("_VR视野.png"),"previous capture selectable");
            h.Close();
        }
        Console.WriteLine("PASS "+n+" checks for desktop hub, gallery, phone page, scene settings and plugin lifecycle");
    }
}
