using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Globalization;
using System.IO;
using System.Net;
using System.Net.Cache;
using System.Security.Cryptography;
using System.Text;
using System.Web.Script.Serialization;

// Public GitHub releases only. No asset URL, algorithm or key is supplied by
// the network. Local builds trust the public key generated for their host.
internal sealed class Feed {
    const string Repo = "yanyvpingsheng/AetherDesk";
    const string LatestUrl = "https://api.github.com/repos/" + Repo + "/releases/latest";
    const string Assets = "https://github.com/" + Repo + "/releases/download/v";
    const int MaxArchive = 64 * 1024 * 1024, MaxManifest = 1024;
    internal readonly string Version, Abi, Hash;
    internal readonly long Size;
    internal readonly byte[] Manifest;

    Feed(string version, string abi, string hash, long size, byte[] manifest) {
        Version = version;
        Abi = abi;
        Hash = hash;
        Size = size;
        Manifest = (byte[])manifest.Clone();
    }

    static void Require(bool condition) {
        if (!condition) throw new InvalidDataException("Invalid AetherDesk release.");
    }

    static System.Version Canonical(string text) {
        System.Version v;
        Require(System.Version.TryParse(text, out v) && v.Build >= 0 && v.Revision < 0 &&
                v.Major <= 65534 && v.Minor <= 65534 && v.Build <= 65534 &&
                v.ToString(3) == text);
        return v;
    }

    static bool Hex(string text) {
        if (text.Length != 64) return false;
        foreach (char c in text)
            if (!(c >= '0' && c <= '9' || c >= 'a' && c <= 'f')) return false;
        return true;
    }

    internal static void Verify(byte[] data, byte[] signature) {
        Require(data != null && signature != null && signature.Length == 384);
        using (var rsa = new RSACryptoServiceProvider(new CspParameters(24) {
            Flags = CspProviderFlags.CreateEphemeralKey
        }))
        using (var digest = SHA256.Create()) {
            rsa.FromXmlString(ReleaseKey.Xml);
            if (rsa.KeySize != 3072 || !rsa.VerifyHash(digest.ComputeHash(data),
                    CryptoConfig.MapNameToOID("SHA256"), signature))
                throw new CryptographicException("AetherDesk signature verification failed.");
        }
    }

    internal static Feed Parse(byte[] manifest) {
        Require(manifest != null && manifest.Length > 0 && manifest.Length <= MaxManifest);
        foreach (byte b in manifest) Require(b == 10 || (b >= 33 && b <= 126));
        var rows = Encoding.ASCII.GetString(manifest).Split('\n');
        Require(rows.Length == 7 && rows[6] == "" && rows[0] == "AetherDesk-Update-1");
        Canonical(rows[1]);
        long size;
        Require(long.TryParse(rows[2], NumberStyles.None, CultureInfo.InvariantCulture, out size) &&
                size > 0 && size <= MaxArchive && size.ToString(CultureInfo.InvariantCulture) == rows[2]);
        Require(Hex(rows[3]) && Hex(rows[4]) && rows[5].Length == 512);
        byte[] signature;
        try { signature = Convert.FromBase64String(rows[5]); }
        catch (FormatException) { throw new InvalidDataException("Invalid AetherDesk signature encoding."); }
        Require(Convert.ToBase64String(signature) == rows[5]);
        Verify(Encoding.ASCII.GetBytes(string.Join("\n", rows, 0, 5) + "\n"), signature);
        return new Feed(rows[1], rows[4], rows[3], size, manifest);
    }

    static string NewVersion(byte[] json, System.Version installed) {
        var parser = new JavaScriptSerializer { MaxJsonLength = 512 * 1024, RecursionLimit = 20 };
        var release = parser.DeserializeObject(new UTF8Encoding(false, true).GetString(json))
                      as IDictionary<string,object>;
        Require(release != null && release.ContainsKey("draft") &&
                release.ContainsKey("prerelease") && release.ContainsKey("tag_name"));
        if (!object.Equals(release["draft"], false) || !object.Equals(release["prerelease"], false)) return null;
        var tag = release["tag_name"] as string;
        Require(tag != null && tag.StartsWith("v", StringComparison.Ordinal));
        string version = tag.Substring(1);
        return Canonical(version).CompareTo(installed) > 0 ? version : null;
    }

    internal static Feed Latest(System.Version installed) {
        if (installed == null) throw new ArgumentNullException("installed");
        string version = NewVersion(Fetch(LatestUrl, 512 * 1024, false), installed);
        if (version == null) return null;
        Feed feed = Parse(Fetch(Assets + version + "/AetherDesk-update.txt", MaxManifest, true));
        Require(feed.Version == version);
        return feed;
    }

    internal byte[] Download() {
        var archive = Fetch(Assets + Version + "/AetherDesk-" + Version + "-windows-x64.zip", (int)Size, true);
        CheckArchive(archive);
        return archive;
    }

    internal void CheckArchive(byte[] archive) {
        Require(archive != null && archive.LongLength == Size);
        using (var sha = SHA256.Create()) {
            var actual = BitConverter.ToString(sha.ComputeHash(archive)).Replace("-", "").ToLowerInvariant();
            Require(Hash == actual);
        }
    }

    static bool AssetHost(Uri url) {
        if (url == null || !url.IsAbsoluteUri || url.Scheme != Uri.UriSchemeHttps ||
            url.Port != 443 || url.UserInfo != "" || url.Fragment != "") return false;
        return url.Host == "release-assets.githubusercontent.com" ||
               url.Host == "objects.githubusercontent.com" ||
               url.Host == "github-releases.githubusercontent.com";
    }

    static byte[] Fetch(string address, int limit, bool asset) {
        ServicePointManager.SecurityProtocol = SecurityProtocolType.Tls12;
        var uri = new Uri(address);
        var timer = Stopwatch.StartNew();
        int budget = limit > 512 * 1024 ? 150000 : 40000;
        for (int hop = 0; hop <= 3; ++hop) {
            if (timer.ElapsedMilliseconds >= budget) throw new TimeoutException();
            var req = (HttpWebRequest)WebRequest.Create(uri);
            req.Method = "GET";
            req.UserAgent = "AetherDesk-Update";
            req.Accept = asset ? "application/octet-stream" : "application/vnd.github+json";
            req.AllowAutoRedirect = false;
            req.CachePolicy = new RequestCachePolicy(RequestCacheLevel.NoCacheNoStore);
            req.UseDefaultCredentials = false;
            req.Credentials = null;
            req.PreAuthenticate = false;
            req.Timeout = Math.Max(1, Math.Min(25000, budget - (int)timer.ElapsedMilliseconds));
            req.ReadWriteTimeout = Math.Min(20000, req.Timeout);
            req.MaximumResponseHeadersLength = 64;
            req.KeepAlive = false;
            try {
                using (var response = (HttpWebResponse)req.GetResponse()) {
                    var code = (int)response.StatusCode;
                    if (asset && (code == 301 || code == 302 || code == 303 || code == 307 || code == 308)) {
                        Uri next;
                        Require(Uri.TryCreate(response.Headers["Location"], UriKind.Absolute, out next) &&
                                AssetHost(next));
                        uri = next;
                        continue;
                    }
                    Require(code == 200 && response.ContentLength <= limit);
                    using (var stream = response.GetResponseStream())
                    using (var output = new MemoryStream()) {
                        var block = new byte[64 * 1024];
                        for (;;) {
                            if (timer.ElapsedMilliseconds >= budget) throw new TimeoutException();
                            int n = stream.Read(block, 0, block.Length);
                            if (n == 0) break;
                            Require(output.Length + n <= limit);
                            output.Write(block, 0, n);
                        }
                        Require(output.Length != 0 && (response.ContentLength < 0 ||
                                response.ContentLength == output.Length));
                        return output.ToArray();
                    }
                }
            } catch (WebException ex) {
                if (ex.Response != null) ex.Response.Close();
                // Keep pre-signed redirect URLs out of logs and UI exceptions.
                throw new WebException("AetherDesk update request failed.", ex.Status);
            }
        }
        throw new InvalidDataException("Too many GitHub redirects.");
    }
}
