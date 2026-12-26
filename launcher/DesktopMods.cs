using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Runtime.InteropServices;
using System.Text;
using System.Web.Script.Serialization;
using Microsoft.Win32.SafeHandles;
using JsonMap = System.Collections.Generic.Dictionary<string, object>;

// A desktop mod is data. The launcher owns all controls and action handlers.
public sealed class DesktopCard {
    internal DesktopText Heading, Detail, Button;
    public string Action;
    public string Title(bool zh){return Heading.Get(zh);}
    public string Description(bool zh){return Detail.Get(zh);}
    public string Label(bool zh){return Button.Get(zh);}
}

public sealed class DesktopMod {
    internal DesktopText Heading, Detail;
    internal string Source;
    public string Id;
    public bool Enabled, Pin;
    public List<DesktopCard> Cards = new List<DesktopCard>();
    public string Title(bool zh){return Heading.Get(zh);}
    public string Description(bool zh){return Detail.Get(zh);}
}

internal sealed class DesktopText {
    internal readonly string En, Zh;
    internal DesktopText(string en, string zh){
        En = en.Length == 0 ? zh : en;
        Zh = zh.Length == 0 ? en : zh;
    }
    internal string Get(bool zh){return zh ? Zh : En;}
}

public sealed class DesktopMods {
    // Keep the shipped four-scene template exactly reproducible. Only the
    // original filename and unmodified UTF-8 contents opt into newer cards.
    const string FirstCards = @"{
  ""title"": {""zh"":""场景切换器"",""en"":""Scene switcher""},
  ""description"": {""zh"":""在桌面上切换 VR 环境。"",""en"":""Change your VR surroundings from the desktop.""},
  ""pin"": true,
  ""cards"": [
    {""title"":{""zh"":""灯笼街"",""en"":""Lantern Lane""},""description"":{""zh"":""漫步灯火映照的长街。"",""en"":""A street lit by lanterns.""},""action"":""scene:lane"",""label"":{""zh"":""切换"",""en"":""Switch""}},
    {""title"":{""zh"":""祭典"",""en"":""Festival""},""description"":{""zh"":""点亮节庆的街景。"",""en"":""Festive lights along the street.""},""action"":""scene:festival"",""label"":{""zh"":""切换"",""en"":""Switch""}},
    {""title"":{""zh"":""山林溪谷"",""en"":""Forest Creek""},""description"":{""zh"":""到林间的溪水旁歇一会。"",""en"":""A quiet spot by the stream.""},""action"":""scene:forest"",""label"":{""zh"":""切换"",""en"":""Switch""}},
    {""title"":{""zh"":""星穹书阁"",""en"":""Astral Library""},""description"":{""zh"":""在星穹下的书架间阅读。"",""en"":""Read beneath the observatory dome.""},""action"":""scene:library"",""label"":{""zh"":""切换"",""en"":""Switch""}},
";
    const string ExtraCards = @"    {""title"":{""zh"":""农家小院"",""en"":""Farmyard""},""description"":{""zh"":""坐在葡萄架下，看小鸡在院里觅食。"",""en"":""Watch chicks explore the courtyard from the grape arbor.""},""action"":""scene:courtyard"",""label"":{""zh"":""切换"",""en"":""Switch""}},
    {""title"":{""zh"":""云端大平层"",""en"":""Sky Loft""},""description"":{""zh"":""从高处眺望城市夜景。"",""en"":""Look out over the city lights.""},""action"":""scene:penthouse"",""label"":{""zh"":""切换"",""en"":""Switch""}},
    {""title"":{""zh"":""酒店泳池"",""en"":""Poolside""},""description"":{""zh"":""在泳池边看落日。"",""en"":""Catch the sunset by the pool.""},""action"":""scene:resort"",""label"":{""zh"":""切换"",""en"":""Switch""}},
    {""title"":{""zh"":""极光木屋"",""en"":""Aurora""},""description"":{""zh"":""在木屋里欣赏窗外的极光。"",""en"":""Watch the northern lights from a cabin.""},""action"":""scene:cabin"",""label"":{""zh"":""切换"",""en"":""Switch""}},
    {""title"":{""zh"":""魔法画室"",""en"":""Atelier""},""description"":{""zh"":""伴着纸鹤和星光，在拱窗前画晚霞。"",""en"":""Paint the sunset with paper cranes floating overhead.""},""action"":""scene:atelier"",""label"":{""zh"":""切换"",""en"":""Switch""}},
    {""title"":{""zh"":""晴海车站"",""en"":""Station""},""description"":{""zh"":""在海边站台等下一班列车。"",""en"":""Wait for the next train by the sea.""},""action"":""scene:station"",""label"":{""zh"":""切换"",""en"":""Switch""}},
    {""title"":{""zh"":""风车浮岛"",""en"":""Sky Mill""},""description"":{""zh"":""登上云间的小岛，远望风车。"",""en"":""Visit a windmill on an island in the clouds.""},""action"":""scene:skies"",""label"":{""zh"":""切换"",""en"":""Switch""}},
    {""title"":{""zh"":""鲸海水族馆"",""en"":""Whales""},""description"":{""zh"":""在水族馆里近距离看鲸鱼。"",""en"":""See whales up close at the aquarium.""},""action"":""scene:aquarium"",""label"":{""zh"":""切换"",""en"":""Switch""}},
";
    const string LastCard = @"    {""title"":{""zh"":""关闭场景模型"",""en"":""Hide scenery""},""description"":{""zh"":""隐藏周围的场景模型。"",""en"":""Hide the surrounding scenery.""},""action"":""scene:off"",""label"":{""zh"":""切换"",""en"":""Switch""}}
  ]
}";
    internal const string OriginalSample=FirstCards+LastCard;
    public const string Sample=FirstCards+ExtraCards+LastCard;
    public readonly string Folder;
    public List<DesktopMod> Pages = new List<DesktopMod>();
    public int Errors;

    const int MaxFiles = 32, MaxBytes = 32768, MaxCards = 16;
    static readonly UTF8Encoding Utf8 = new UTF8Encoding(false, true);
    static readonly HashSet<string> Actions = new HashSet<string>(StringComparer.Ordinal){
        "", "home", "screenshots", "phone", "plugins", "updates", "folder", "shots-folder",
        "scenes-folder", "plugins-folder", "check-updates", "scene:lane", "scene:festival",
        "scene:forest", "scene:library", "scene:courtyard", "scene:penthouse", "scene:resort",
        "scene:cabin", "scene:atelier", "scene:station", "scene:skies", "scene:aquarium",
        "scene:off", "weather:clear", "weather:rain",
        "weather:snow", "sky:day", "sky:sunset", "sky:night"
    };
    readonly string root;
    readonly JavaScriptSerializer json = new JavaScriptSerializer{MaxJsonLength=MaxBytes, RecursionLimit=8};
    string previousErrors = "";
    bool dirty;

    public DesktopMods(string root){
        this.root = Path.GetFullPath(root);
        Folder = Path.Combine(this.root, "桌面插件");
        try{using(OpenFolder()){}}
        catch(Exception e){if(!FileProblem(e))throw; Errors=1;}
    }

    static bool ValidId(string s){
        if(String.IsNullOrEmpty(s) || s.Length>32)return false;
        foreach(char ch in s)
            if(!(ch>='a' && ch<='z' || ch>='0' && ch<='9' || ch=='_' || ch=='-'))return false;
        if(s=="con" || s=="nul" || s=="prn" || s=="aux")return false;
        return !(s.Length==4 && (s.StartsWith("com", StringComparison.Ordinal) ||
                   s.StartsWith("lpt", StringComparison.Ordinal)) && s[3]>='0' && s[3]<='9');
    }

    static void Require(bool condition){
        if(!condition)throw new InvalidDataException("Invalid desktop mod.");
    }
    static JsonMap Fields(object value, params string[] names){
        var obj = value as JsonMap;
        Require(obj!=null);
        foreach(string key in obj.Keys)Require(Array.IndexOf(names,key)>=0);
        return obj;
    }
    static string StringValue(JsonMap row,string key,int max){
        object v;
        if(!row.TryGetValue(key,out v))return "";
        string s = v as string;
        Require(s!=null && s.Length<=max);
        // Reject unpaired surrogates, control characters and direction overrides.
        Utf8.GetByteCount(s);
        foreach(char c in s)
            Require(!Char.IsControl(c) && !(c>='\u202a' && c<='\u202e') && !(c>='\u2066' && c<='\u2069'));
        return s;
    }
    static DesktopText Text(JsonMap row,string key,int max,bool required=false){
        object v;
        DesktopText result;
        if(row.TryGetValue(key,out v) && v is JsonMap){
            var map = Fields(v,"zh","en");
            result = new DesktopText(StringValue(map,"en",max).Trim(),StringValue(map,"zh",max).Trim());
        }else{
            string s = StringValue(row,key,max).Trim();
            result = new DesktopText(s,s);
        }
        Require(!required || result.En.Length!=0);
        return result;
    }
    DesktopMod Parse(string id,string source){
        string view=id=="scene-switcher" && source==OriginalSample ? Sample : source;
        if(view.Length>0 && view[0]=='\ufeff')view=view.Substring(1);
        var row = Fields(json.DeserializeObject(view),"title","description","pin","cards");
        object pin,cards;
        Require(!row.TryGetValue("pin",out pin) || pin is bool);
        Require(row.TryGetValue("cards",out cards));
        object[] array = cards as object[];
        Require(array!=null && array.Length>0 && array.Length<=MaxCards);
        var page = new DesktopMod{
            Id=id, Source=source, Pin=pin!=null && (bool)pin,
            Heading=Text(row,"title",64,true), Detail=Text(row,"description",256)
        };
        foreach(object item in array){
            var card = Fields(item,"title","description","action","label");
            string action = StringValue(card,"action",39);
            Require(Actions.Contains(action) ||
                    action.StartsWith("signal:",StringComparison.Ordinal) && ValidId(action.Substring(7)));
            var label = Text(card,"label",32);
            if(action.Length!=0 && label.En.Length==0)
                label = action.StartsWith("scene:",StringComparison.Ordinal) ||
                        action.StartsWith("weather:",StringComparison.Ordinal) ||
                        action.StartsWith("sky:",StringComparison.Ordinal)
                    ? new DesktopText("Apply","应用") : new DesktopText("Open","打开");
            page.Cards.Add(new DesktopCard{Heading=Text(card,"title",80,true),
                Detail=Text(card,"description",384), Action=action, Button=label});
        }
        return page;
    }

    // Open the directory itself, without following a junction. Do not share
    // delete access while an enumeration, read or atomic replacement is in flight.
    [DllImport("kernel32.dll", CharSet=CharSet.Unicode, SetLastError=true)]
    static extern SafeFileHandle CreateFile(string name, uint access, FileShare share,
        IntPtr security, FileMode mode, uint flags, IntPtr template);
    [StructLayout(LayoutKind.Sequential)]
    struct FileInfoByHandle {
        internal FileAttributes Attributes;
        internal System.Runtime.InteropServices.ComTypes.FILETIME Creation, Access, Write;
        internal uint Volume, SizeHigh, SizeLow, Links, IndexHigh, IndexLow;
    }
    [DllImport("kernel32.dll", SetLastError=true)]
    static extern bool GetFileInformationByHandle(SafeFileHandle handle,out FileInfoByHandle info);
    static SafeFileHandle OpenLocal(string path,bool directory){
        const uint OpenReparsePoint=0x00200000, BackupSemantics=0x02000000;
        var h=CreateFile(path,directory?0x80u:0x80000000u,
            directory?FileShare.ReadWrite:FileShare.Read|FileShare.Delete, IntPtr.Zero,
            FileMode.Open,OpenReparsePoint|(directory?BackupSemantics:0u),IntPtr.Zero);
        FileInfoByHandle info;
        if(h.IsInvalid || !GetFileInformationByHandle(h,out info) ||
            (info.Attributes&FileAttributes.ReparsePoint)!=0 ||
            ((info.Attributes&FileAttributes.Directory)!=0)!=directory || (!directory && info.Links!=1)){
            h.Dispose();
            throw new IOException("Desktop mod path unavailable.");
        }
        return h;
    }
    static bool Present(string path){
        FileAttributes a;
        try{a=File.GetAttributes(path);}
        catch(FileNotFoundException){return false;}
        catch(DirectoryNotFoundException){return false;}
        if((a&(FileAttributes.ReparsePoint|FileAttributes.Directory))!=0)
            throw new InvalidDataException("Expected a regular file.");
        return true;
    }
    static SafeFileHandle DirectoryHandle(string path){
        if(!Directory.Exists(path))Directory.CreateDirectory(path);
        return OpenLocal(path,true);
    }
    SafeFileHandle OpenFolder(){
        if(root.Length<3 || root[1]!=':' || new DriveInfo(root.Substring(0,3)).DriveType==DriveType.Network)
            throw new IOException("Desktop mods need a local folder.");
        for(var dir=new DirectoryInfo(root);dir!=null;dir=dir.Parent)
            if((dir.Attributes&FileAttributes.ReparsePoint)!=0)throw new IOException("Redirected app path.");
        using(OpenLocal(root,true))return DirectoryHandle(Folder);
    }
    static string Read(string path){
        using(var h=OpenLocal(path,false))
        using(var stream=new FileStream(h,FileAccess.Read)){
            long size=stream.Length;
            Require(size>0 && size<=MaxBytes);
            var bytes=new byte[(int)size];
            for(int pos=0;pos<bytes.Length;){
                int n=stream.Read(bytes,pos,bytes.Length-pos);
                if(n==0)throw new EndOfStreamException();
                pos+=n;
            }
            return Utf8.GetString(bytes);
        }
    }
    static void Write(string path,string value,bool replace){
        string temp=Path.Combine(Path.GetDirectoryName(path),".ad-"+Guid.NewGuid().ToString("N")+".tmp");
        using(var f=new FileStream(temp,FileMode.CreateNew,FileAccess.Write,FileShare.None)){
            byte[] bytes=Utf8.GetBytes(value);
            f.Write(bytes,0,bytes.Length);
        }
        try{
            if(Present(path) && replace)File.Replace(temp,path,null);
            else File.Move(temp,path);
        }finally{
            if(File.Exists(temp))File.Delete(temp);
        }
    }
    static bool FileProblem(Exception e){
        return e is IOException || e is InvalidDataException || e is UnauthorizedAccessException ||
            e is ArgumentException || e is NotSupportedException || e is System.Security.SecurityException;
    }
    string Off(string id){return Path.Combine(Folder,id+".off");}
    DesktopMod Find(string id){return Pages.Find(delegate(DesktopMod p){return p.Id==id;});}

    // Bounded reads detect same-size rewrites even when timestamps are preserved.
    // Reuse parsed pages and their UI bindings until the actual bytes change.
    public bool Refresh(){
        var next=new List<DesktopMod>();
        var errors=new List<string>();
        bool changed=dirty;
        try{
            using(OpenFolder()){
                var files=new List<string>();
                foreach(string path in Directory.EnumerateFiles(Folder,"*.json",SearchOption.TopDirectoryOnly)){
                    if(files.Count==MaxFiles){errors.Add("limit");break;}
                    files.Add(Path.GetFileName(path));
                }
                files.Sort(StringComparer.Ordinal);
                foreach(string file in files){
                    string id=Path.GetFileNameWithoutExtension(file);
                    if(!ValidId(id) || file!=id+".json"){errors.Add(file);continue;}
                    string path=Path.Combine(Folder,file);
                    DesktopMod old=Find(id),page=old;
                    bool enabled;
                    try{
                        if(!Present(path))continue;
                        enabled=!Present(Off(id));
                    }catch(Exception e){
                        if(!FileProblem(e))throw;
                        errors.Add(file);
                        continue;
                    }
                    try{
                        string s=Read(path);
                        if(old==null || old.Source!=s)page=Parse(id,s);
                    }catch(Exception e){
                        // The JSON serializer can report syntax/depth failures
                        // with several exception types, including FormatException.
                        if(!FileProblem(e) && !(e is InvalidOperationException) &&
                           !(e is FormatException) && !(e is OverflowException))throw;
                        errors.Add(file);
                        if(page==null)continue;
                    }
                    if(page!=old || page.Enabled!=enabled)changed=true;
                    page.Enabled=enabled;
                    next.Add(page);
                }
            }
        }catch(Exception e){
            if(!FileProblem(e))throw;
            errors.Add("folder");
        }
        string problemSet=String.Join("\n",errors);
        changed|=Pages.Count!=next.Count || previousErrors!=problemSet;
        previousErrors=problemSet;
        Errors=errors.Count;
        if(changed)Pages=next;
        dirty=false;
        return changed;
    }

    public void SetEnabled(string id,bool enabled){
        Require(ValidId(id));
        var page=Find(id);
        Require(page!=null);
        using(OpenFolder()){
            string marker=Off(id);
            bool off=Present(marker);
            if(enabled && off)File.Delete(marker);
            if(!enabled && !off)Write(marker,"",false);
        }
        dirty|=page.Enabled!=enabled;
        page.Enabled=enabled;
    }

    public bool InstallSample(){
        using(OpenFolder()){
            string path=Path.Combine(Folder,"scene-switcher.json");
            if(Present(path))return false;
            Write(path,Sample,false);
            return true;
        }
    }

    public void Signal(string id,string name){
        Require(ValidId(id) && ValidId(name));
        var page=Find(id);
        Require(page!=null && page.Enabled && page.Cards.Exists(
            delegate(DesktopCard c){return c.Action=="signal:"+name;}));
        using(OpenFolder()){
            Require(!Present(Off(id)) && Read(Path.Combine(Folder,id+".json"))==page.Source);
            string events=Path.Combine(Folder,"events");
            using(DirectoryHandle(events)){
                var data=new {id=id,name=name,utc=DateTime.UtcNow.ToString("o",CultureInfo.InvariantCulture),
                              nonce=Guid.NewGuid().ToString("N")};
                Write(Path.Combine(events,id+".json"),json.Serialize(data),true);
            }
        }
    }
}
