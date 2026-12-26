#if FEED_TEST
using System;
using System.Diagnostics;
using System.IO;
using System.Reflection;
using System.Security.Cryptography;
using System.Text;

// No access to the signing key. This stand-in exists only in the test build.
internal static class ReleaseKey {
    internal static string Xml;
}

internal static class FeedTest {
    static int checks;
    static readonly BindingFlags Flags = BindingFlags.Static | BindingFlags.NonPublic;
    static readonly MethodInfo AssetHost = typeof(Feed).GetMethod("AssetHost", Flags);
    static void Check(bool ok) {
        if (!ok) throw new Exception("Feed check failed: " + (checks + 1));
        ++checks;
    }
    static void Reject(Action action) {
        try { action(); }
        catch (InvalidDataException) { Check(true); return; }
        catch (CryptographicException) { Check(true); return; }
        catch (TargetInvocationException e) {
            if (!(e.InnerException is InvalidDataException)) throw;
            Check(true); return;
        }
        throw new Exception("Accepted invalid input at " + (checks + 1));
    }
    static string Candidate(string tag, bool draft, bool prerelease) {
        string doc = "{\"draft\":" + (draft ? "true" : "false") +
            ",\"prerelease\":" + (prerelease ? "true" : "false") + ",\"tag_name\":\"" + tag + "\"}";
        return Feed.NewVersion(Encoding.UTF8.GetBytes(doc), new Version(0, 1, 9), null);
    }
    static bool Allowed(string address) {
        return (bool)AssetHost.Invoke(null, new object[]{ new Uri(address) });
    }
    static byte[] Signed(RSACryptoServiceProvider rsa, string body) {
        var signature = rsa.SignData(Encoding.UTF8.GetBytes(body), CryptoConfig.MapNameToOID("SHA256"));
        return Encoding.UTF8.GetBytes(body + Convert.ToBase64String(signature) + "\n");
    }
    sealed class SlowFirstRead : MemoryStream {
        internal SlowFirstRead() : base(new byte[17]) {}
        public override int Read(byte[] buffer, int offset, int count) {
            if (Position == 0) {
                System.Threading.Thread.Sleep(410);
                count = 3;
            }
            return base.Read(buffer,offset,count);
        }
    }
    static void DisplayTests() {
        string doc = "{\"draft\":false,\"prerelease\":false,\"tag_name\":\"v0.1.2\",\"body\":\"- **新功能**　显示真实下载进度\"}";
        string seen = null;
        Action<string,string> notes = (version,body) => seen = version + "\n" + body;
        Check(Feed.NewVersion(Encoding.UTF8.GetBytes(doc), new Version(0,1,2), notes) == null);
        Check(seen == "0.1.2\n新功能 显示真实下载进度");
        seen = null;
        Check(Feed.NewVersion(Encoding.UTF8.GetBytes(doc),new Version(0,1,1),notes) == "0.1.2");
        Check(seen == "0.1.2\n新功能 显示真实下载进度");
        seen = null;
        Check(Feed.NewVersion(Encoding.UTF8.GetBytes(doc.Replace("false","true")),new Version(0,1,1),notes) == null && seen == null);
        string fence = new string((char)96,3);
        Check(Feed.Notes("## Title\r\n- **保留**　中文\r\n- 保留 中文\n[Link](file://app)\n" +
                         "Open https://github.com/now\nInstaller.exe 下载\n请下载更新.zip。\n" +
                         "<script>\nunsafe\n</script>\n" + fence + "cs\nExample\n" + fence +
                         "\n    Indented\n\u0060inline\u0060\nHTML <a>example</a>\n" +
                         "Control\u0001char\nRTL\u202eoverride\n* English") == "保留 中文\nEnglish");
        Check(Feed.Notes(null) == "" && Feed.Notes("https://example.org") == "");
        string longNotes = "";
        for(int i=0;i<20;i++)longNotes += i + new string('新',500) + "\n";
        string bounded = Feed.Notes(longNotes);
        Check(Encoding.UTF8.GetByteCount(bounded) <= 4000 && bounded.Split('\n').Length <= 12);
        Check(bounded.StartsWith("0新") && bounded.Split('\n')[0].Length == 120);
        string progress = "";
        Action<long,long> report = (at,total) => progress += at + "/" + total + " ";
        Check(Feed.ReadBody(new SlowFirstRead(),17,-1,Stopwatch.StartNew(),5000,report).Length == 17);
        Check(progress == "3/17 17/17 ");
        progress = "";
        Feed.ReadBody(new MemoryStream(new byte[524288]),524288,524288,Stopwatch.StartNew(),5000,report);
        Check(progress == "524288/524288 ");
        Reject(() => Feed.ReadBody(new MemoryStream(new byte[8]),9,8,Stopwatch.StartNew(),5000,report));
        Reject(() => Feed.ReadBody(new MemoryStream(new byte[8]),9,-1,Stopwatch.StartNew(),5000,report));
        Reject(() => Feed.ReadBody(new MemoryStream(new byte[9]),8,-1,Stopwatch.StartNew(),5000,report));
        Check(Feed.ReadBody(new MemoryStream(new byte[8]),9,8,Stopwatch.StartNew(),5000,null).Length == 8);
    }
    static void Main() {
        DisplayTests();
        Check(Candidate("v0.1.10",false,false) == "0.1.10");
        Check(Candidate("v0.1.9",false,false) == null);
        Check(Candidate("v0.0.15",false,false) == null);
        Check(Candidate("v0.2.0",true,false) == null);
        Check(Candidate("v0.2.0",false,true) == null);
        foreach (var bad in new[]{"0.1.10","vv0.1.10","v1.2","v1.2.3.4","v1.2.3-beta","v2.03.1",
                                    "v1.2.3/other","v1.2.65535","v2.-3.0","v65535.1.3"})
            Reject(() => Candidate(bad,false,false));
        Check(Allowed("https://release-assets.githubusercontent.com/github-production-release-asset/test"));
        foreach (var bad in new[]{"http://release-assets.githubusercontent.com/a","file:///C:/a",
                                    "https://release-assets.githubusercontent.com.invalid/a","https://example.org/a",
                                    "https://user@release-assets.githubusercontent.com/a",
                                    "https://release-assets.githubusercontent.com:8443/a"})
            Check(!Allowed(bad));

        using (var rsa = new RSACryptoServiceProvider(3072, new CspParameters(24) {
            Flags = CspProviderFlags.CreateEphemeralKey
        }))
        using (var sha = SHA256.Create()) {
            ReleaseKey.Xml = rsa.ToXmlString(false);
            var archive = new byte[]{ 0x50, 0x4b, 3, 4 };
            string hash = BitConverter.ToString(sha.ComputeHash(archive)).Replace("-", "").ToLowerInvariant();
            string abi = new string('b',64);
            string body = "AetherDesk-Update-1\n0.1.10\n4\n" + hash + "\n" + abi + "\n";
            byte[] data = Signed(rsa,body);
            Feed feed = Feed.Parse(data);
            Check(feed.Version == "0.1.10" && feed.Hash == hash && feed.Abi == abi && feed.Size == 4);
            feed.CheckArchive(archive);
            Reject(() => feed.CheckArchive(new byte[3]));
            Reject(() => feed.CheckArchive(new byte[4]));
            Reject(() => Feed.Parse(null));
            Reject(() => Feed.Parse(new byte[1025]));
            // A valid signature cannot legitimize a noncanonical update.
            foreach (var bad in new[]{body.Replace("-1\n","-2\n"),body.Replace("\n","\r\n"),
                "\ufeff" + body,body.Replace("0.1.10","0.01.10"),body.Replace(hash,hash.ToUpperInvariant()),
                body.Replace(abi,"ff"),body.Replace("\n4\n","\n0\n"),body.Replace("\n4\n","\n04\n"),
                body.Replace("\n4\n","\n67108865\n"),body+"\n",body.TrimEnd('\n')})
                Reject(() => Feed.Parse(Signed(rsa,bad)));
            var tampered = (byte[])data.Clone();
            tampered[body.IndexOf(hash,StringComparison.Ordinal)] = (byte)(hash[0] == '0' ? '1' : '0');
            Reject(() => Feed.Parse(tampered));
            data[data.Length-2] = (byte)(data[data.Length-2] == 'A' ? 'B' : 'A');
            Reject(() => Feed.Parse(data));
            Check(feed.Manifest[feed.Manifest.Length-2] != data[data.Length-2]);
        }
        Console.WriteLine("PASS " + checks + " offline feed checks (notes, progress, version, hosts, signatures, payload integrity).");
    }
}
#endif
