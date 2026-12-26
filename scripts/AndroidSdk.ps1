#requires -Version 5.1
<#
.SYNOPSIS
Prepare build-only inputs for the Android text helper. Review Google's Android
SDK terms at https://developer.android.com/studio#terms before downloading.
.EXAMPLE
.\scripts\AndroidSdk.ps1 -AcceptAndroidSdkLicense
.EXAMPLE
.\scripts\AndroidSdk.ps1 -Offline -Cache 'D:\Android build inputs'
#>
[CmdletBinding()]
param(
    [switch]$AcceptAndroidSdkLicense,
    [switch]$Offline,
    [string]$Cache = (Join-Path $env:LOCALAPPDATA 'AetherDesk\Cache\dependencies')
)
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
if (!$Offline -and !$AcceptAndroidSdkLicense) {
    throw 'Review https://developer.android.com/studio#terms first. Only if you agree, rerun with -AcceptAndroidSdkLicense. For existing licensed inputs only, use -Offline.'
}
$Cache = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Cache)
$folder = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\work\vr\adbtext'))
if (![IO.File]::Exists((Join-Path $folder 'QuestText.java'))) { throw 'Run this script from the AetherDesk source tree.' }

$platformUrl = 'https://dl.google.com/android/repository/platform-32_r01.zip'
$platformSha = '01D8DA1C900E70FCF5DA39767D5444E39928935B1A5927055CE749FC348CA7AE'
$androidSha = '173D24A7B972769008D3C789073C21B3BE6A8ECDBF946BACB9EF261B70FDFA54'
$r8Url = 'https://dl.google.com/dl/android/maven2/com/android/tools/r8/8.7.18/r8-8.7.18.jar'
$r8Sha = '58366F77067207C39A17D469DE7B05701D2877212A9C55201BCB0AF43E59E903'
$android = Join-Path $folder 'android.jar'
$r8 = Join-Path $folder 'r8.jar'

function Test-JarInput([string]$File, [string]$Digest) {
    return [IO.File]::Exists($File) -and (Get-FileHash -LiteralPath $File -Algorithm SHA256).Hash -eq $Digest
}

function Get-GoogleInput([string]$Uri, [string]$Digest) {
    $name = ($Uri -split '/')[-1]
    $file = Join-Path $Cache $name
    if (Test-JarInput $file $Digest) { return $file }
    if ($Offline) { throw "Missing or mismatched offline archive $file." }
    [void][IO.Directory]::CreateDirectory($Cache)
    $partial = Join-Path $Cache ([guid]::NewGuid().ToString('N')+'.tmp')
    try {
        Write-Host "Downloading $name from Google"
        Invoke-WebRequest -Uri $Uri -OutFile $partial -UseBasicParsing -TimeoutSec 300
        if (!(Test-JarInput $partial $Digest)) { throw "SHA-256 mismatch for $name." }
        [IO.File]::Copy($partial,$file,$true)
    } finally { [IO.File]::Delete($partial) }
    if (!(Test-JarInput $file $Digest)) { throw "Could not verify cached $name." }
    return $file
}

# Keep any locally supplied SDK version intact. A new version needs coordination
# with Build.ps1, which checks these same two digests before running D8.
$needAndroid = !(Test-JarInput $android $androidSha)
$needR8 = !(Test-JarInput $r8 $r8Sha)
if (($needAndroid -and [IO.File]::Exists($android)) -or ($needR8 -and [IO.File]::Exists($r8))) {
    throw "The local SDK jars differ from the pinned versions. Move the mismatched files out of $folder before restoring."
}
if ($needAndroid) {
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $archive = Get-GoogleInput $platformUrl $platformSha
    $tmp = Join-Path $folder ([guid]::NewGuid().ToString('N')+'.tmp')
    try {
        $zip = [IO.Compression.ZipFile]::OpenRead($archive)
        try {
            $entry = $zip.GetEntry('android-12/android.jar')
            if (!$entry) { throw 'Android SDK platform archive has no android.jar.' }
            [IO.Compression.ZipFileExtensions]::ExtractToFile($entry,$tmp)
        } finally { $zip.Dispose() }
        if (!(Test-JarInput $tmp $androidSha)) { throw 'Unexpected android.jar SHA-256.' }
        [IO.File]::Move($tmp,$android)
    } finally { [IO.File]::Delete($tmp) }
}
if ($needR8) {
    $source = Get-GoogleInput $r8Url $r8Sha
    [IO.File]::Copy($source,$r8,$false)
}
if (!(Test-JarInput $android $androidSha) -or !(Test-JarInput $r8 $r8Sha)) { throw 'SDK restore verification failed.' }
Write-Host 'Verified Android API 32 r1 and R8 8.7.18 for the local text-helper build.'
