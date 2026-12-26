#requires -Version 7.0
[CmdletBinding()]
param([switch]$Offline,[switch]$Runtime,[switch]$Test)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$out=Join-Path $root 'outputs'
$vr=Join-Path $root 'work\vr'
$bin=Join-Path $out 'Link工具\VR'
function Invoke-Compiler([string]$file,[string[]]$options=@()){
    & $file @options
    if($LASTEXITCODE){ throw "Build failed at $file with exit code $LASTEXITCODE" }
}
function Get-JavaTool([string]$name){
    if ($env:JAVA_HOME -and (Test-Path -LiteralPath "$env:JAVA_HOME\bin\$name.exe")) { return "$env:JAVA_HOME\bin\$name.exe" }
    return (Get-Command "$name.exe" -CommandType Application -ErrorAction Stop).Source
}
function Confirm-SdkFile([string]$file,[string]$expected){
    if(!(Test-Path -LiteralPath $file -PathType Leaf) -or (Get-FileHash -LiteralPath $file).Hash -ne $expected) {
        throw "Missing or mismatched $file. See docs/BUILD.md for the pinned SDK input."
    }
}
Push-Location -LiteralPath $vr
try {
    if(!$Offline){ & "$PSScriptRoot\Dependencies.ps1" -Build }
    Confirm-SdkFile .\adbtext\android.jar '173D24A7B972769008D3C789073C21B3BE6A8ECDBF946BACB9EF261B70FDFA54'
    Confirm-SdkFile .\adbtext\r8.jar '58366F77067207C39A17D469DE7B05701D2877212A9C55201BCB0AF43E59E903'
    $javac=Get-JavaTool javac
    $jar=Get-JavaTool jar
    $cs="$env:windir\Microsoft.NET\Framework64\v4.0.30319\csc.exe"
    foreach($dir in $bin,"$bin\pinyin","$out\场景","$out\scripts","$out\examples","$out\docs","$vr\hot\pinned"){
        [void][IO.Directory]::CreateDirectory($dir)
    }
    . .\hot\Signing.ps1
    Initialize-DeskSigner
    . "$PSScriptRoot\UpdateAssets.ps1"
    New-UpdateInputs -Destination $out -Version '0.1.2'
    # Keep locally signed development builds separate from the distribution channel.
    if(!(Test-Path "$out\AetherUpdate.exe") -and !(Test-Path "$out\update-off.txt")){
        [IO.File]::WriteAllText("$out\update-off.txt",'Local build')
    }
    Invoke-Compiler '.\compile.cmd' @('build')
    Copy-Item -LiteralPath .\Desk.exe -Destination "$out\AetherDesk.exe" -Force
    Invoke-Compiler '.\hot\tests\compile-check.cmd'
    Copy-Item -LiteralPath .\hot\build\Flow.exe -Destination .\hot\pinned\Flow.exe -Force
    [IO.File]::WriteAllText("$vr\hot\pinned\host.sha256",(Get-FileHash -LiteralPath "$out\AetherDesk.exe").Hash)
    & .\hot\Update.ps1
    & .\host\build.ps1
    & .\installer\build.ps1
    Invoke-Compiler '.\pairphone\build.cmd'
    Copy-Item -LiteralPath .\pairphone\AetherPhone.exe -Destination $out -Force
    Copy-Item -LiteralPath .\host\Host.exe,.\installer\Apk.exe -Destination $bin -Force
    $classes=Join-Path $vr "fdroid\build-$([guid]::NewGuid().ToString('N'))"
    [void][IO.Directory]::CreateDirectory($classes)
    Invoke-Compiler $javac @('--release','17','-g:none','-encoding','UTF-8','-d',$classes,'fdroid\Store.java')
    Invoke-Compiler $jar @('--create','--file',"$bin\Store.jar",'--main-class','Store','-C',$classes,'.')
    Invoke-Compiler '.\adbtext\build.cmd' @('QuestText.java',"$bin\QuestText.jar")
    Copy-Item -LiteralPath .\pinyin\pinyin.bin,.\pinyin\THIRD-PARTY-NOTICES.txt -Destination "$bin\pinyin" -Force
    if(!(Test-Path -LiteralPath "$out\场景\model.obj")){Copy-Item -LiteralPath .\scene\sample.obj -Destination "$out\场景\model.obj"}
    if(!(Test-Path -LiteralPath "$out\场景\scene.ini")){Copy-Item -LiteralPath .\scene\assets\scene.ini -Destination "$out\场景"}
    if(!(Test-Path -LiteralPath "$out\场景\packs")){Copy-Item -LiteralPath .\scene\assets\packs -Destination "$out\场景" -Recurse}
    foreach($mod in @(@('clock','本地时钟'),@('focus','专注计时'),@('fireflies','萤火虫'))){
        & .\mods\Publish.ps1 -Id $mod[0] -Name $mod[1] -On:($mod[0] -ne 'fireflies')
    }
    Copy-Item -LiteralPath "$root\examples\evening" -Destination "$out\examples" -Recurse -Force
    Copy-Item -LiteralPath .\mods\ModApi.h,.\mods\Clock.cpp -Destination "$out\examples" -Force
    Copy-Item -LiteralPath "$PSScriptRoot\Dependencies.ps1" -Destination "$out\scripts" -Force
    Copy-Item -LiteralPath "$root\LICENSE" -Destination $out -Force
    foreach($doc in @('README.md','README.zh-CN.md','THIRD_PARTY.md','docs\PLUGINS.md','docs\USAGE.md','docs\SCENES.md')){
        if(Test-Path -LiteralPath "$root\$doc"){Copy-Item -LiteralPath "$root\$doc" -Destination "$out\$doc" -Force}
    }
    Invoke-Compiler $cs @('/nologo','/target:winexe','/platform:x64','/optimize+','/codepage:65001',
        '/r:System.Windows.Forms.dll','/r:System.Drawing.dll',"/win32icon:$root\art\AetherDesk.ico","/out:$out\AetherHub.exe","$root\launcher\Hub.cs")
    Invoke-Compiler $cs @('/nologo','/target:winexe','/platform:x64','/optimize+','/codepage:65001',
        '/r:System.IO.Compression.dll','/r:System.Web.Extensions.dll','/r:System.Windows.Forms.dll',
        "/win32icon:$root\art\AetherDesk.ico","/out:$out\AetherUpdate.exe","$vr\hot\keys\ReleaseKey.cs",
        "$root\launcher\Feed.cs","$root\launcher\UpdatePlan.cs","$root\launcher\Update.cs")
    if($Runtime){ & "$PSScriptRoot\Dependencies.ps1" -Runtime -Destination $out }
    elseif($Offline){
        Copy-Item -LiteralPath .\xr\x64\bin\openxr_loader.dll -Destination $bin -Force
        Copy-Item -LiteralPath .\xr\share\doc\openxr\LICENSE -Destination "$bin\OpenXR-LICENSE.txt" -Force
        if(Test-Path -LiteralPath "$root\licenses"){Copy-Item -LiteralPath "$root\licenses" -Destination $out -Recurse -Force}
    } else { & "$PSScriptRoot\Dependencies.ps1" -LoaderOnly -Destination $out }
    Invoke-Compiler '.\hot\pinned\Flow.exe' @("$bin\features")
    if($Test){ & "$PSScriptRoot\Test.ps1" }
    Write-Host "AetherDesk build ready in $out"
} finally { Pop-Location }
