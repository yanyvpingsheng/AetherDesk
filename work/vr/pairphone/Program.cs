using System;
using System.Drawing;
using System.IO;
using System.Text;
using System.Windows.Forms;
using System.Threading;
using System.Linq;

namespace QuestPhone {
static class Program {
    [STAThread] static void Main(){
        Application.EnableVisualStyles();Application.SetCompatibleTextRenderingDefault(false);
#if PREVIEW
        Test();Store.FileName=Path.GetFullPath("test.mobile");
        using(var w=new Window()){
            w.StartPosition=FormStartPosition.Manual;w.Location=new Point(-29000,-29000);
            w.ShowInTaskbar=false;w.Show();Application.DoEvents();
            var list=Discovery.Parse("adb-demo-x _adb-tls-pairing._tcp 192.168.1.20:39981\nadb-demo-y _adb-tls-connect._tcp 192.168.1.20:41305","192.168.1.20:41305 device product:demo model:Demo_Phone transport_id:4");
            w.Fill(list);
            using(var bitmap=new Bitmap(w.Width,w.Height)){
                w.DrawToBitmap(bitmap,new Rectangle(Point.Empty,w.Size));
                bitmap.Save("preview.png");
            }
            w.Close();
        }
#else
        bool created;
        using(var mutex=new Mutex(true,@"Local\QuestDesk.PhonePicker.1",out created)){
            if(!created){MessageBox.Show(Lang.Pick("连接安卓手机窗口已经打开，请在任务栏中切换到它。","AetherDesk phone pairing is already open. Select it on the taskbar."),Lang.Pick("连接安卓手机","Connect Android phone"));return;}
            Application.Run(new Window());
        }
#endif
    }
#if PREVIEW
    static int n;
    static void Check(bool ok){n++;if(!ok)throw new Exception("Failure "+n);}
    static void Block(Action action){try{action();}catch(Friendly){Check(true);return;}Check(false);}
    static void Test(){
        foreach(string p in new[]{"192.168.1.5:5678","172.16.0.5:1","10.255.255.253:65535","172.31.1.5:5111"})Check(Discovery.Private(p));
        foreach(string p in new[]{"192.167.1.5:5678","8.8.8.8:1234","127.0.0.1:5555","172.32.0.5:1","10.255.255.300:65535","172.15.1.5:5111","10.2.3.4:0","10.2.3.4:65536","10.2.3.4:-1","10.2.3.4:5555 shell","10.2.3.4:5555\n","usbserial","adb-a._adb-tls-connect._tcp.evil","adb-a._adb-tls-pairing._tcp"})Check(!Discovery.Allowed(p));
        Check(Adb.IsCode("015293"));Check(!Adb.IsCode(" 012345 "));Check(!Adb.IsCode("1234567"));Check(!Adb.IsCode("12 345"));
        string x="adb-ABC-ef";
        string s=x+"._adb-tls-connect._tcp";
        var d=Discovery.Parse(x+" _adb-tls-pairing._tcp 192.168.1.5:5333\n"+x+" _adb-tls-connect._tcp 192.168.1.5:3222\nadb-b _adb-tls-connect._tcp 8.8.8.8:4444",
          "List of devices attached\n"+s+"\tdevice model:Android_Phone transport_id:1\n192.168.1.9:9999 device model:Quest_2\n12ABC device usb:12 model:Pixel\n192.168.1.40:5555 offline model:NA\nadb-X._adb-tls-connect._tcp device model:invalid");
        Check(d.Devices.Count==1&&d.Connect.Count==1&&d.Pair.Count==1);
        Check(Discovery.Parse("","192.168.1.8:1111 device model:Pixel_7 device:panther").Devices.Count==1);
        Check(d.Find(d.Connect.First(),null).Serial==s);
        Check(d.Matched("10.0.0.2:8888",x)=="192.168.1.5:3222");
        var both=Discovery.Parse(x+" _adb-tls-connect._tcp 192.168.1.5:3222",
            "192.168.1.5:3222 device model:Phone\n"+s+" device model:Phone\n192.168.1.6:3333 device model:Phone");
        Check(both.Devices.Count==2);
        Check(both.Find("192.168.1.5:3222","192.168.1.5:3222").Serial==s);
        Check(both.Find("192.168.1.6:3333",null).Serial=="192.168.1.6:3333");
        var moved=Discovery.Parse(x+" _adb-tls-connect._tcp 192.168.1.40:43765",s+" device model:Phone");
        Check(moved.Matched("192.168.1.5:5333",x)=="192.168.1.40:43765");
        Check(moved.Find("192.168.1.40:43765",s).Serial==s);
        Block(()=>moved.Find("192.168.1.5:3222",s));
        var qr=Discovery.Parse("studio-0011aabb2233ccdd _adb-tls-pairing._tcp 192.168.1.30:56789\nadb-idtest _adb-tls-connect._tcp 192.168.1.30:34441",""); 
        Check(qr.QR["studio-0011aabb2233ccdd"]=="192.168.1.30:56789"&&qr.Pair.Count==0);
        Check(qr.Matched("192.168.1.30:56789","")=="192.168.1.30:34441");
        Check(qr.Matched("192.168.1.32:56789","")==null);
        var conflict=Discovery.Parse("studio-0011aabb2233ccdd _adb-tls-pairing._tcp 192.168.1.30:55555\nstudio-0011aabb2233ccdd _adb-tls-pairing._tcp 10.0.0.1:6666","");
        Check(conflict.QR["studio-0011aabb2233ccdd"]=="");
        Block(()=>d.Find(d.Connect.First(),"wrong"));
        var phone=new Identity{Serial=s,Model="测试手机",Number="W35EXA02"};
        var silent=Discovery.Parse("",s+" device model:Phone\n192.168.1.5:3222 device model:Phone\n192.168.1.6:3333 device model:Phone\nadb-new-x._adb-tls-connect._tcp device model:Phone",phone);
        Check(silent.Devices.Count==3);
        Adb.MergeSaved(silent,phone,addr=>addr=="192.168.1.5:3222"?phone.Number:"Other");
        Check(silent.Devices.Count==2&&silent.Find("192.168.1.6:3333",null).Serial=="192.168.1.6:3333");
        Check(silent.Find("192.168.1.5:3222",s).Serial==s&&silent.Find(s,s).Label==Lang.Pick("已保存的无线连接","Saved wireless connection"));
        Check(moved.Find(s,s).Address=="192.168.1.40:43765");
        Check(!Discovery.Parse("",s+" offline model:Phone",phone).Devices.Any());
        Block(()=>silent.Find("192.168.1.5:3222","192.168.1.5:3222"));
        Discovery.Validate(phone,"Brand","OEM","demo","phone");
        Block(()=>Discovery.Validate(phone,"","Meta","demo","phone"));
        Block(()=>Discovery.Validate(phone,"","","hollywood","phone"));
        Block(()=>Discovery.Validate(phone,"","","demo","vr"));
        phone.Number="unknown";Block(()=>Discovery.Validate(phone,"","","",""));
        phone.Number="W35EXA02";
        Store.FileName=Path.GetFullPath("test.mobile");
        Store.Save(phone);Check(File.ReadAllBytes(Store.FileName).SequenceEqual(new UTF8Encoding(false).GetBytes(phone.Encoded)));
        phone.Model="Android Phone";Store.Save(phone);Check(Store.Current()==phone.Model);Store.Stop();Check(!File.Exists(Store.FileName));
        Console.WriteLine(n+" offline checks passed");
    }
#endif
}
}
