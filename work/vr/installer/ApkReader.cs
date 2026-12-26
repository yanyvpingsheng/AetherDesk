using System;
using System.IO;
using System.IO.Compression;
using System.Text;
using System.Text.RegularExpressions;
using System.Collections.Generic;

// Derived from work/ApkReader.cs. Only the bounded manifest and native library
// names are inspected. Android's package manager verifies the APK signature.
internal static class ApkReader
{
    const int Limit = 8 * 1024 * 1024;
    public sealed class Info {
        public string Package="",Version="",Label="";
        public int MinSdk,VersionCode;
        public readonly HashSet<string> Abis=new HashSet<string>(StringComparer.Ordinal);
    }

    public static string GetPackage(string filePath) { return Describe(filePath).Package; }
    public static Info Describe(string filePath)
    {
        if (String.IsNullOrWhiteSpace(filePath) ||
            !String.Equals(Path.GetExtension(filePath), ".apk", StringComparison.OrdinalIgnoreCase))
            throw new InvalidDataException("请选择单个 .apk 文件。");
        try
        {
            using (var zip = ZipFile.OpenRead(filePath))
            {
                ZipArchiveEntry manifest = null;
                var result=new Info();
                foreach (var item in zip.Entries)
                {
                    if(item.FullName.StartsWith("lib/",StringComparison.Ordinal)){
                        var m=Regex.Match(item.FullName,@"\Alib/([a-zA-Z0-9_-]{1,32})/[^/]+\.so\z");
                        if(m.Success)result.Abis.Add(m.Groups[1].Value);
                    }
                    if (item.FullName != "AndroidManifest.xml") continue;
                    if (manifest != null) throw new InvalidDataException("APK 中的应用清单重复。");
                    manifest = item;
                }
                if (manifest == null || manifest.Length < 8 || manifest.Length > Limit)
                    throw new InvalidDataException("APK 缺少应用清单或清单大小异常。");
                var data = new byte[(int)manifest.Length];
                using (var s = manifest.Open())
                {
                    int n = 0;
                    while (n < data.Length)
                    {
                        int count = s.Read(data, n, data.Length - n);
                        Require(count > 0);
                        n += count;
                    }
                    Require(s.ReadByte() < 0);
                }
                result.Package=new Manifest(data,result).Read();
                return result;
            }
        }
        catch (UnauthorizedAccessException e) { throw new IOException("没有权限读取该 APK。", e); }
        catch (IOException e) { throw new IOException("无法读取 APK，请检查文件是否完整且可访问。", e); }
        catch (ArgumentException e) { throw new InvalidDataException("APK 文件路径或清单编码无效。", e); }
    }

    static void Require(bool ok)
    {
        if (!ok) throw new InvalidDataException("APK 应用清单无效或已损坏。");
    }

    sealed class Manifest
    {
        readonly byte[] b;
        int table, strings, end, count;
        bool utf8;
        readonly Info info;
        public Manifest(byte[] bytes,Info output) { b = bytes; info=output; }
        int U16(int i) { return BitConverter.ToUInt16(b, i); }
        int I32(int i) { return BitConverter.ToInt32(b, i); }

        int Len(ref int p)
        {
            int step = utf8 ? 1 : 2, mask = utf8 ? 128 : 32768;
            Require(p <= end - step);
            int x = utf8 ? b[p] : U16(p);
            p += step;
            if (x < mask) return x;
            Require(p <= end - step);
            int y = utf8 ? b[p] : U16(p);
            p += step;
            return ((x - mask) << (utf8 ? 8 : 16)) | y;
        }

        string Text(int id)
        {
            Require(id >= 0 && id < count);
            int off = I32(table + 4 * id);
            Require(off >= 0 && off < end - strings);
            int p = strings + off;
            int chars = Len(ref p);
            Require(chars <= 1024);
            int bytes = utf8 ? Len(ref p) : 2 * chars;
            Require(bytes <= 4096 && bytes <= end - p - (utf8 ? 1 : 2));
            Require((utf8 ? b[p + bytes] : U16(p + bytes)) == 0);
            Encoding encoding = utf8 ? (Encoding)new UTF8Encoding(false, true) : new UnicodeEncoding(false, false, true);
            string result = encoding.GetString(b, p, bytes);
            Require(result.Length == chars);
            return result;
        }

        void Metadata(int p,int size,int level)
        {
            Require(size>=20);
            string tag=Text(I32(p+4));
            if(level==2 && tag!="application" && tag!="uses-sdk")return;
            int first=U16(p+8),width=U16(p+10),number=U16(p+12);
            Require(first>=20&&first<=size&&width>=20&&number<=1024&&number<=(size-first)/width);
            for(int i=0,a=p+first;i<number;i++,a+=width){
                int ns=I32(a);
                if(ns<0||Text(ns)!="http://schemas.android.com/apk/res/android")continue;
                string name=Text(I32(a+4));
                if(U16(a+12)!=8)continue;
                int type=b[a+15],value=I32(a+16);
                bool integer=type==16||type==17;
                if(level==1&&name=="versionCode"&&integer)info.VersionCode=value;
                if(level==1&&name=="versionName"&&type==3)info.Version=Text(value);
                if(level==2&&tag=="application"&&name=="label"&&type==3)info.Label=Text(value);
                if(level==2&&tag=="uses-sdk"&&name=="minSdkVersion"&&integer)info.MinSdk=value;
            }
        }

        string Root(int p, int size)
        {
            Require(I32(p) == -1 && Text(I32(p + 4)) == "manifest");
            int first = U16(p + 8), width = U16(p + 10), number = U16(p + 12);
            Require(first >= 20 && first <= size && width >= 20 && number <= 1024 && number <= (size-first)/width);
            string package = null;
            for (int i = 0, a = p + first; i < number; ++i, a += width)
            {
                string name = Text(I32(a + 4));
                if (name == "isSplitRequired" && b[a + 15] == 18 && I32(a + 16) != 0)
                    throw new InvalidDataException("此应用需要配套分包，请改用完整的独立 APK。");
                if (I32(a) != -1) continue;
                if (name == "split") throw new InvalidDataException("这是 APK 分包，请选择完整的独立 APK。");
                if (name != "package") continue;
                Require(package == null && U16(a + 12) == 8 && b[a + 15] == 3);
                package = Text(I32(a + 16));
                Require(I32(a + 8) == -1 || Text(I32(a + 8)) == package);
            }
            if (package == null || package.Length > 255 ||
                !Regex.IsMatch(package, @"\A[A-Za-z][A-Za-z0-9_]*(?:\.[A-Za-z][A-Za-z0-9_]*)+\z"))
                throw new InvalidDataException("APK 包名缺失或格式不正确。");
            return package;
        }

        public string Read()
        {
            Require(U16(0) == 3 && U16(2) == 8 && I32(4) == b.Length);
            int depth = 0;
            string package = null;
            for (int p = 8; p < b.Length; )
            {
                Require(p <= b.Length - 8);
                int type = U16(p), header = U16(p + 2), size = I32(p + 4);
                Require(header >= 8 && size >= header && size <= b.Length - p);
                if (type == 1) // ResStringPool
                {
                    Require(header >= 28 && table == 0);
                    count = I32(p + 8);
                    int off = I32(p + 20), styles = I32(p + 24);
                    Require(off >= header && off < size && count > 0 && count <= (off - header)/4);
                    Require(styles == 0 || (styles > off && styles <= size));
                    table = p + header;
                    strings = p + off;
                    end = p + (styles == 0 ? size : styles);
                    utf8 = (I32(p + 16) & 256) != 0;
                }
                else if (type == 0x102) // RES_XML_START_ELEMENT_TYPE
                {
                    Require(header >= 16 && size - header >= 20 && table != 0);
                    if (depth++ == 0)
                    {
                        Require(package == null);
                        package = Root(p + header, size - header);
                    }
                    if(depth<=2)Metadata(p+header,size-header,depth);
                }
                else if (type == 0x103)
                {
                    Require(header >= 16 && size - header >= 8 && depth > 0);
                    if (--depth == 0) Require(Text(I32(p + header + 4)) == "manifest");
                }
                p += size;
            }
            Require(depth == 0 && package != null);
            return package;
        }
    }
}
