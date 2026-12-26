#requires -Version 7.0
[CmdletBinding()]
param()
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$out=Join-Path $root 'outputs'
$dist=Join-Path $root 'dist'
$stage=Join-Path $root ('cache\package-'+[guid]::NewGuid().ToString('N'))
$tag='AetherDesk-0.1.0-windows-x64'
$zip=Join-Path $dist "$tag.zip"
$setup=Join-Path $dist "$tag-setup.exe"
$bin='Link工具\VR'
foreach($dir in $stage,$dist){ [void][IO.Directory]::CreateDirectory($dir) }
function Add-Payload([string]$base,[string]$file,[string]$to=$file){
    $source=Join-Path $base $file
    $target=Join-Path $stage $to
    if(!(Test-Path -LiteralPath $source -PathType Leaf) -or ([IO.File]::GetAttributes($source) -band [IO.FileAttributes]::ReparsePoint)){throw "Invalid package file $file"}
    [void][IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($target))
    [IO.File]::Copy($source,$target)
}
# Use a fresh staging area. Never archive the user's writable install directory.
foreach($file in 'AetherDesk.exe','AetherHub.exe','AetherPhone.exe',"$bin\Host.exe","$bin\Apk.exe","$bin\QuestText.jar","$bin\Store.jar",
                 "$bin\openxr_loader.dll","$bin\OpenXR-LICENSE.txt"){Add-Payload $out $file}
foreach($file in 'README.md','README.zh-CN.md','LICENSE','THIRD_PARTY.md','docs\USAGE.md','docs\PLUGINS.md','docs\SCENES.md',
                 'licenses\scrcpy-2.7.txt','licenses\FFmpeg-LGPL-2.1.txt','scripts\Dependencies.ps1',
                 'examples\evening\name.txt','examples\evening\enabled.txt','examples\evening\preset.ini'){Add-Payload $root $file}
foreach($name in 'Clock.cpp','ModApi.h'){Add-Payload $root "work\vr\mods\$name" "examples\$name"}
foreach($file in 'pinyin.bin','THIRD-PARTY-NOTICES.txt'){Add-Payload $root "work\vr\pinyin\$file" "$bin\pinyin\$file"}
Add-Payload $root 'work\vr\scene\sample.obj' '场景\model.obj'
Add-Payload $root 'work\vr\scene\assets\scene.ini' '场景\scene.ini'
foreach($pack in '暖金','冰蓝','像素'){
    foreach($file in 'tile.png','look.ini'){ Add-Payload $root "work\vr\scene\assets\packs\$pack\$file" "场景\packs\$pack\$file" }
}
foreach($path in "$bin\features",'插件\clock','插件\focus','插件\fireflies'){
    $id=[IO.File]::ReadAllText((Join-Path $out "$path\current.txt"))
    if($id -cnotmatch '^[0-9a-f]{64}$' -or $id -ine (Get-FileHash -LiteralPath (Join-Path $out "$path\$id.dll")).Hash){ throw "Invalid module $path" }
    foreach($part in 'current.txt',"$id.dll","$id.sig"){Add-Payload $out "$path\$part"}
    if($path.StartsWith('插件')){
        Add-Payload $out "$path\name.txt"
        [IO.File]::WriteAllText((Join-Path $stage "$path\enabled.txt"),[string][int]($path -ne '插件\fireflies'))
    }
}
& "$root\work\vr\hot\pinned\Flow.exe" "$stage\$bin\features"
if($LASTEXITCODE){throw 'Signed module preflight failed'}
if([IO.File]::Exists($zip)){[IO.File]::Delete($zip)}
[IO.Compression.ZipFile]::CreateFromDirectory($stage,$zip,[IO.Compression.CompressionLevel]::Optimal,$false,[Text.Encoding]::UTF8)
$cs="$env:windir\Microsoft.NET\Framework64\v4.0.30319\csc.exe"
& $cs /nologo /target:winexe /platform:x64 /optimize+ /codepage:65001 /r:System.Windows.Forms.dll /r:System.IO.Compression.dll /r:Microsoft.CSharp.dll "/win32icon:$root\art\AetherDesk.ico" "/resource:$zip,AetherDesk.zip" "/out:$setup" "$root\launcher\Setup.cs"
if($LASTEXITCODE){throw 'Installer compilation failed'}
$verify=$stage+' verify 以太'
$process=Start-Process -FilePath $setup -ArgumentList @('--extract',('"'+$verify+'"')) -Wait -PassThru -WindowStyle Hidden
if($process.ExitCode){throw 'Installer extraction failed'}
$sourceFiles=@(Get-ChildItem $stage -File -Recurse)
if($sourceFiles.Count -ne @(Get-ChildItem $verify -File -Recurse).Count){throw 'Installer content count mismatch'}
foreach($item in $sourceFiles){
    $dest=Join-Path $verify ([IO.Path]::GetRelativePath($stage,$item.FullName))
    if((Get-FileHash -LiteralPath $item.FullName).Hash -ne (Get-FileHash -LiteralPath $dest).Hash){throw "Installer mismatch $dest"}
}
$hashes=foreach($f in $zip,$setup){"$((Get-FileHash -LiteralPath $f).Hash.ToLowerInvariant())  $([IO.Path]::GetFileName($f))"}
[IO.File]::WriteAllLines((Join-Path $dist 'SHA256SUMS.txt'),[string[]]$hashes,[Text.Encoding]::ASCII)
Write-Host "Verified $($sourceFiles.Count) package files, setup and ZIP are identical."
Write-Host "Test directory: $verify"
$hashes
