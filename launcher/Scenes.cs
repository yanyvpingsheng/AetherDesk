using System;
using System.IO;
using System.Collections.Generic;
using System.Globalization;
using System.Text;

// Mirror scene/Types.h and Menu.h. Only touch keys affected by a deliberate
// button press. Preserve the user's model placement, look, comments and seed.
internal sealed class HubScene {
    public int Theme,Sky,Weather;
    uint seed;
    readonly string path;
    readonly string[] lines;
    readonly string original;
    readonly Dictionary<string,int> indices=new Dictionary<string,int>();
    static string Read(string path){
        if(!File.Exists(path))return "";
        if((File.GetAttributes(path)&FileAttributes.ReparsePoint)!=0)throw new IOException();
        using(var f=new FileStream(path,FileMode.Open,FileAccess.Read,FileShare.ReadWrite|FileShare.Delete)){
            if(f.Length>16384)throw new IOException();
            using(var r=new StreamReader(f,new UTF8Encoding(false,true)))return r.ReadToEnd();
        }
    }
    public HubScene(string root){
        string dir=Path.Combine(root,"场景");
        if(Directory.Exists(dir)&&(File.GetAttributes(dir)&FileAttributes.ReparsePoint)!=0)throw new IOException();
        path=Path.Combine(dir,"scene.ini");
        original=Read(path);lines=original.Split('\n');
        for(int i=0;i<lines.Length;i++){
            string line=lines[i].Split('#')[0].Trim();
            if(line.Length==0)continue;
            int eq=line.IndexOf('=');
            if(eq<=0)throw new InvalidDataException();
            indices.Add(line.Substring(0,eq).Trim(),i);
        }
        seed=Number("seed",42,UInt32.MaxValue);
        Theme=(int)Number("city",0,2);
        if(Theme==2)Theme=(seed>>20)==0xae1?3:(seed>>20)==0xae2?4:2;
        Sky=(int)Number("sky",0,3);
        Weather=(int)Number("weather",0,2);
    }
    uint Number(string key,uint fallback,uint limit){
        int line;if(!indices.TryGetValue(key,out line))return fallback;
        string s=lines[line].Split('#')[0];uint n;
        if(!UInt32.TryParse(s.Substring(s.IndexOf('=')+1).Trim(),NumberStyles.None,CultureInfo.InvariantCulture,out n)||n>limit)
            throw new InvalidDataException();
        return n;
    }
    public void Apply(string command){
        var changes=new Dictionary<string,uint>();
        var scenes=new[]{"scene:off","scene:lane","scene:festival","scene:forest","scene:library"};
        int t=Array.IndexOf(scenes,command);
        if(t>=0){
            uint variation=Theme>=3?seed&0xfffff:seed;
            if(t==3||t==4)variation=(t==3?0xae100000u:0xae200000u)|(variation&0xfffff);
            else if(t==2&&((variation>>20)==0xae1||(variation>>20)==0xae2))variation&=0xfffff;
            changes["city"]=(uint)Math.Min(2,t);changes["seed"]=variation;
            if(t!=Theme){
                if(t==3)changes["sky"]=1;
                else if(t==4||(t!=0&&(Sky==0||Theme>=3)))changes["sky"]=3;
            }
        }else{
            int sky=Array.IndexOf(new[]{"sky:day","sky:sunset","sky:night"},command);
            int weather=Array.IndexOf(new[]{"weather:clear","weather:rain","weather:snow"},command);
            if(sky>=0)changes["sky"]=(uint)(sky+1);
            else if(weather>=0)changes["weather"]=(uint)weather;
            else throw new ArgumentException();
        }
        var result=new List<string>(lines);
        foreach(var item in changes){
            int i;string value=item.Key+"="+item.Value.ToString(CultureInfo.InvariantCulture);
            if(indices.TryGetValue(item.Key,out i)){
                string old=lines[i];int hash=old.IndexOf('#');
                result[i]=value+(hash<0?(old.EndsWith("\r")?"\r":""):" "+old.Substring(hash));
            }else result.Add(value);
        }
        string next=String.Join("\n",result).TrimEnd('\n','\r')+"\n";
        if(Encoding.UTF8.GetByteCount(next)>16384)throw new IOException();
        Directory.CreateDirectory(Path.GetDirectoryName(path));
        string temp=path+"."+Guid.NewGuid().ToString("N")+".tmp";
        try{
            File.WriteAllText(temp,next,new UTF8Encoding(false));
            if(Read(path)!=original)throw new IOException();
            if(File.Exists(path))File.Replace(temp,path,null);
            else File.Move(temp,path);
        }finally{if(File.Exists(temp))File.Delete(temp);}
    }
}
