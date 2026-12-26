using System;
using System.Collections.Generic;
using System.Linq;
using System.IO;
using System.Text;
internal sealed class HostTests {
    const string F="org.example.reader",S="org.example.camera",Other="org.example.editor",Spec="480x768/192,own_content_only";
    static int n,held,backs;
    static bool extra,available,stage=true;
    static string task=F,display="15";
    static List<string> retired=new List<string>();
    static string Overlay{
        get{
            return "  mBaseDisplayInfo=DisplayInfo{\"叠加视图 #1\", displayId 17\", displayGroupId 0, FLAG_PRESENTATION, FLAG_TRUSTED, real 480 x 768, largest app 480 x 768, rotation 0, state ON, type OVERLAY, uniqueId \"overlay:1\", density 192 (192 x 192) dpi}\n";
        }
    }
    static string Staging{get{return "  mBaseDisplayInfo=DisplayInfo{\"Quest2-Apps-74123\", displayId 15\", displayGroupId 0}\n";}}
    static void Check(bool ok){if(!ok)throw new Exception("Failed check "+n);n++;}
    static void Reject(Action attempt){try{attempt();}catch(IOException){n++;return;}throw new Exception("Unexpected success "+n);}
    public static void Acquire(){if(held!=0)throw new IOException("busy");held++;}
    public static void Release(){held--;if(display=="17"&&task!="")throw new Exception("overlay released with live task");}
    static string Row(string a,string id,string d){
        return "RootTask id="+id+" bounds=[0,0][480,768] displayId="+d+" userId=0\n  taskId="+id+": "+a+"/.Main bounds=[0,0][480,768] userId=0 visible=true topActivity=ComponentInfo{"+a+"/.Main}\n";
    }
    public static string Shell(string cmd){
        if(cmd=="getprop ro.product.device")return "hollywood";
        if(cmd=="am get-current-user")return "0";
        if(cmd.StartsWith("grep '^MemAvailable:'"))return "MemAvailable: 1638400 kB\n";
        if(cmd.StartsWith("pm list"))return "package:"+F+"\npackage:"+S+"\npackage:"+Other+"\n";
        if(cmd.StartsWith("cmd package query-activities"))return !cmd.EndsWith("LAUNCHER")?"":
            F+"/.Main\n"+S+"/.Main\ncom.android.settings/.Main\n"+(available?Other+"/.Main\n":"");
        if(cmd=="settings get global overlay_display_devices")return held==1?Spec:"null";
        if(cmd.StartsWith("dumpsys display"))return (stage?Staging:"")+(held==1?Overlay:"");
        if(cmd=="am stack list")return Row("com.oculus.xrstreamingclient","111","0")+
            (task==""?"":Row(task,"114",display))+(extra?Row(task,"119","44"):"");
        if(cmd.StartsWith("am display move-stack 114 ")){
            display=cmd.Split(' ').Last();
            Check(display=="15"||display=="17");return "";
        }
        if(cmd=="dumpsys window windows")return "Window #1 Window{abc u0 "+task+"/.Main}\n mDisplayId="+display+" rootTaskId=114 isVisible=true mHasSurface=true mDrawState=HAS_DRAWN isOnScreen=true";
        if(cmd=="input -d 17 keyevent KEYCODE_BACK"){backs++;return "";}
        if(cmd.StartsWith("am force-stop --user 0 ")){
            Check(!extra&&task!=""&&display=="17"&&cmd.EndsWith(task));
            retired.Add(task);task="";return "";
        }
        if(cmd.StartsWith("am start --user 0 --display 17 ")){
            Check(task=="");display="17";task=cmd.Split(' ').Last().Split('/')[0];return "";
        }
        throw new Exception("unexpected "+cmd);
    }
    static void Main(){
        string row="UNIT_123 device product:generic model:Quest_2 device:hollywood transport_id:4";
        string others="emulator-5554 device model:Quest_2\nadb-a._adb-tls-connect._tcp device model:Quest_2\n192.168.1.2:45555 device model:Quest_2\nPHONE device model:Pixel_7 device:panther\n";
        Check(AdbTools.Choose(others+row,null)=="UNIT_123");
        Reject(()=>AdbTools.Choose(others,null));
        Reject(()=>AdbTools.Choose(row.Replace(" device "," unauthorized "),null));
        Reject(()=>AdbTools.Choose(row+"\nUSB2 device model:Quest_3",null));
        Reject(()=>AdbTools.Choose(row,"OTHER"));
        Reject(()=>AdbTools.Choose("id;cmd device model:Quest_2",null));
        Reject(()=>AdbTools.Verify("UNIT","Quest 2\nhollywood\nOther\n0\n32\narm64-v8a"));
        Reject(()=>AdbTools.Verify("UNIT","Quest 3\neureka\nMeta\n12\n35\narm64-v8a"));
        Check(AdbTools.Verify("UNIT","Quest 3S\npanther\nMeta\n0\n35\narm64-v8a").Sdk=="35");
        string dir=Path.Combine(AppDomain.CurrentDomain.BaseDirectory,"fixture");
        Directory.CreateDirectory(dir);
        var h=new AppHost(dir);
        var d=h.device;
        Check(Device.FindOverlay(Overlay)=="17");
        foreach(var bad in new[]{Overlay.Replace("17","0"),Overlay.Replace("overlay:1","overlay:2"),Overlay.Replace("density 192","density 320"),Overlay+Overlay})
            Check(Device.FindOverlay(bad)=="");
        Check(Device.Staging(Staging,"15")&&!Device.Staging(Staging,"0")&&!Device.Staging(Staging,"15;id"));
        Check(AppHost.Safe("x\tY\r\nZ\u2028")=="xYZ");
        h.Tick();Check(d.CatalogReady&&d.AvailableMB==1600&&!d.Attached&&held==0);
        Check(d.Apps.Count==3&&d.Apps.Any(x=>x.Label=="reader")&&d.Apps.Any(x=>x.Label=="camera"));
        h.Save();var file=Path.Combine(dir,"state.txt");
        var bytes=File.ReadAllBytes(file);
        var text=Encoding.UTF8.GetString(bytes);
        Check(!text.Contains("\r")&&bytes[0]>='0'&&bytes[0]<='9');
        Check(text.Split('\n')[0].Split('\t').Length==11&&text.Contains("\t0\t\t1600\t0\t"));
        Check(text.Contains("\n"+F+"\treader\t0\n"));
        var request=Path.Combine(dir,"cmd-"+h.Nonce+"-1.txt");
        File.WriteAllText(request,"migrate\t15");
        Check(h.Next()=="migrate\t15"&&h.Next()==null);
        File.WriteAllText(request,"stop");File.SetLastWriteTimeUtc(request,DateTime.UtcNow.AddMinutes(-3));
        Check(h.Next()==null);
        stage=false;Reject(()=>h.Execute("migrate\t15"));stage=true;
        Check(held==0&&task==F);
        h.Execute("migrate\t15");h.Save();
        Check(d.Panel=="17"&&d.Active==F&&held==1&&display=="17");
        Check(File.ReadAllText(file).Contains("\t17\t"+F+"\t1600\t0\t"));
        Reject(()=>h.Execute("stop"));
        Reject(()=>h.Execute("switch\tcom.android.settings;id"));
        Reject(()=>h.Execute("exit\t"+S));
        Reject(()=>h.Execute("switch\tcom.oculus.xrstreamingclient"));
        h.Execute("switch\t"+F);h.Execute("back");Check(backs==1&&retired.Count==0);
        h.Execute("export\t15");Check(display=="15"&&task==F&&held==0&&d.Panel=="");
        h.Execute("migrate\t15");Check(display=="17"&&held==1);
        extra=true;Reject(()=>h.Execute("exit\t"+F));extra=false;
        Check(task==F&&retired.Count==0);
        h.Execute("switch\t"+S);Check(d.Active==S&&retired.Single()==F);
        available=true;h.Execute("refresh");
        Check(d.Apps.Any(a=>a.Package==Other&&a.Label=="editor"));
        h.Execute("exit\t"+S);Check(held==0&&d.Active==""&&retired.Last()==S&&task=="");
        h.Execute("switch\t"+Other);Check(task==Other&&held==1);
        task="";h.Tick();Check(held==1);h.Tick();Check(held==0);
        Check(h.Execute("stop"));
        h.Save(false,"已停止",true);Check(File.ReadAllText(file).StartsWith("0\t"));
        Console.WriteLine(n+" host protocol, migration, task ownership and lifecycle checks passed");
    }
}
