#requires -Version 7.0
[CmdletBinding()]
param([string]$Destination, [switch]$Test)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
if(!$Destination){$Destination=Join-Path $root 'outputs'}
$Destination=$ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Destination)
[void][IO.Directory]::CreateDirectory($Destination)
$out=(Resolve-Path -LiteralPath $Destination).Path
$files=@('launcher\Hub.cs','launcher\Desktop.cs','launcher\Scenes.cs','launcher\Gallery.cs','launcher\DesktopMods.cs',
    'work\vr\pairphone\Window.cs','work\vr\pairphone\Phone.cs','work\vr\pairphone\Qr.cs','work\vr\AdbTools.cs')
$common=@('/nologo','/platform:x64','/optimize+','/codepage:65001','/r:System.Core.dll','/r:System.Web.Extensions.dll',
    '/r:System.Drawing.dll','/r:System.Windows.Forms.dll',"/win32icon:$root\art\AetherDesk.ico")
$common+="/resource:$root\docs\DESKTOP-MODS.md,DESKTOP-MODS.md"
foreach($i in 1..12){$common+="/resource:$root\art\scene-$i.jpg,scene-$i.jpg"}
foreach($file in $files){$common+=Join-Path $root $file}
$csc="$env:windir\Microsoft.NET\Framework64\v4.0.30319\csc.exe"
& $csc /target:winexe /main:Hub "/out:$out\AetherHub.exe" @common
if($LASTEXITCODE){throw 'AetherHub compilation failed'}
if($Test){
    $testDir=Join-Path $root ('cache\hub-'+[guid]::NewGuid().ToString('N'))
    [void][IO.Directory]::CreateDirectory($testDir)
    & $csc /define:PREVIEW /target:exe /main:HubTest "/out:$testDir\HubTest.exe" @common "$root\launcher\tests\HubTest.cs"
    if($LASTEXITCODE){throw 'AetherHub test compilation failed'}
    & "$testDir\HubTest.exe"
    if($LASTEXITCODE){throw 'AetherHub tests failed'}
    & $csc /nologo /target:exe /optimize+ /codepage:65001 /r:System.Web.Extensions.dll "/out:$testDir\ModTests.exe" "$root\launcher\DesktopMods.cs" "$root\launcher\tests\DesktopModsTest.cs"
    if($LASTEXITCODE){throw 'Desktop mod test compilation failed'}
    & "$testDir\ModTests.exe"
    if($LASTEXITCODE){throw 'Desktop mod tests failed'}
    Write-Host "Test renders in $testDir"
}
