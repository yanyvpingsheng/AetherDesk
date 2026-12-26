using System;
using System.Collections.Generic;
using System.IO;
using System.Text.RegularExpressions;

internal sealed class AppEntry
{
    public string Package, Component, Label;
    public bool System;
    public override string ToString() { return Label; }
}

internal static class AppCatalog
{
    const string LauncherQuery = "cmd package query-activities --components --user 0 -a android.intent.action.MAIN -c ";
    const string PackagePattern = @"[A-Za-z][A-Za-z0-9_]*(?:\.[A-Za-z][A-Za-z0-9_]*)+";
    static readonly Regex Component = new Regex(@"\A(" + PackagePattern + @")/\.?[A-Za-z_][A-Za-z0-9_]*(?:\.[A-Za-z_][A-Za-z0-9_]*)*\z");
    static readonly Regex ValidPackage = new Regex(@"\A" + PackagePattern + @"\z");
    static readonly Regex LabelRow = new Regex(@"\A[*-]\s+(.+?)\s+(" + PackagePattern + @")\z");
    const string MainQuery = LauncherQuery+"android.intent.category.LAUNCHER";

    static IEnumerable<string> Lines(string text)
    {
        using(var reader = new StringReader(text ?? "")) {
            string line;
            while((line=reader.ReadLine())!=null) yield return line.Trim();
        }
    }
    static bool BuiltIn(string pkg)
    {
        return pkg=="com.android.documentsui" || pkg=="com.google.android.documentsui" || pkg=="com.android.settings";
    }
    // A single read-only query. Changes in the order or repetition of rows do
    // not trigger a refresh, but a changed main activity for the same app does.
    public static string Signature(Func<string,string> shell)
    {
        var rows=new SortedSet<string>(StringComparer.Ordinal);
        foreach(string line in Lines(shell(MainQuery)))
            if(Component.IsMatch(line)) rows.Add(line);
        return String.Join("\n",rows);
    }
    public static List<AppEntry> Load(Func<string,string> shell)
    {
        var apps=new List<AppEntry>();
        var external=new HashSet<string>(StringComparer.Ordinal);
        foreach(string line in Lines(shell("pm list packages -3 --user 0"))) {
            if(line.StartsWith("package:",StringComparison.Ordinal) && ValidPackage.IsMatch(line.Substring(8)))
                external.Add(line.Substring(8));
        }
        var excluded=new HashSet<string>(StringComparer.Ordinal) {
            "com.valvesoftware.steamlinkvr", "com.facebook.arvr.quillplayer"
        };
        foreach(string category in new[]{"com.oculus.intent.category.VR","org.khronos.openxr.intent.category.IMMERSIVE_HMD","com.google.intent.category.DAYDREAM"}) {
            foreach(string line in Lines(shell(LauncherQuery+category))) {
                var match=Component.Match(line);
                if(match.Success) excluded.Add(match.Groups[1].Value);
            }
        }
        foreach(string line in Lines(shell(MainQuery))) {
            var match=Component.Match(line);
            if(!match.Success) continue;
            var pkg=match.Groups[1].Value;
            bool system=BuiltIn(pkg);
            if(!system && (!external.Contains(pkg) || pkg.StartsWith("com.oculus.",StringComparison.Ordinal)
                    || pkg.StartsWith("com.meta.environment.",StringComparison.Ordinal))) continue;
            if(!excluded.Add(pkg)) continue;
            string label=system ? (pkg=="com.android.settings" ? "设置" : "文件") : pkg.Substring(pkg.LastIndexOf('.')+1);
            apps.Add(new AppEntry {Package=pkg, Component=line, Label=label, System=system});
        }
        return apps;
    }

    // Only labels can come from scrcpy. Neither component names nor package IDs are
    // derived from display text. Long labels can wrap onto a separate row.
    public static void UpdateNames(List<AppEntry> apps, string scrcpyText)
    {
        if(apps==null || String.IsNullOrEmpty(scrcpyText)) return;
        var byPkg=new Dictionary<string,AppEntry>(StringComparer.Ordinal);
        foreach(var app in apps) byPkg[app.Package]=app;
        // Group before parsing so a wrapped label ending with a dotted word still
        // resolves against the correct package on the next line.
        string pending=null;
        foreach(string line in Lines(scrcpyText+"\n\n")) {
            if(pending!=null) {
                string row=(line.Length<=255 && ValidPackage.IsMatch(line)) ? pending+" "+line : pending;
                Match match=LabelRow.Match(row);
                AppEntry app;
                if(match.Success && byPkg.TryGetValue(match.Groups[2].Value,out app)) {
                    string label=Regex.Replace(match.Groups[1].Value,@"[\p{Cc}\p{Cf}]","").Trim();
                    if(label.Length>0 && label.Length<=160) app.Label=label;
                }
            }
            pending=(line.Length<=1024 && (line.StartsWith("- ",StringComparison.Ordinal) || line.StartsWith("* ",StringComparison.Ordinal))) ? line : null;
        }
    }
}
