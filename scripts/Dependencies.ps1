#requires -Version 5.1
<#
.SYNOPSIS
Restore the Windows x64 SDK inputs or the optional Android runtime.
.EXAMPLE
.\scripts\Dependencies.ps1 -Build -Runtime -Destination '.\outputs'
.EXAMPLE
.\scripts\Dependencies.ps1 -LoaderOnly -Destination '.\release staging'
#>
[CmdletBinding()]
param(
    [switch]$Build,
    [switch]$Runtime,
    [switch]$LoaderOnly,
    [string]$Destination = (Join-Path $PSScriptRoot '..\outputs'),
    [string]$Cache = (Join-Path $env:LOCALAPPDATA 'AetherDesk\Cache\dependencies')
)
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
if (!$Build -and !$Runtime -and !$LoaderOnly) {
    throw 'Select -Build for SDKs, -LoaderOnly for packaging, or -Runtime for a local installation.'
}
if ($LoaderOnly -and $Runtime) { throw '-Runtime already includes the loader.' }
if ($PSVersionTable.PSVersion.Major -eq 5) {
    [Net.ServicePointManager]::SecurityProtocol = [Net.ServicePointManager]::SecurityProtocol -bor [Net.SecurityProtocolType]::Tls12
}
Add-Type -AssemblyName System.IO.Compression.FileSystem
$root = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$vr = Join-Path $root 'work\vr'
$Destination = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Destination)
$Cache = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Cache)
$link = Join-Path $Destination 'Link工具'
$loaderPath = Join-Path $link 'VR\openxr_loader.dll'
$loaderNotice = Join-Path $link 'VR\OpenXR-LICENSE.txt'
$aux = Join-Path $link '辅助屏'
$tools = Join-Path $Destination 'tools'

function Test-AssetHash([string]$File, [string]$Digest) {
    return [IO.File]::Exists($File) -and (Get-FileHash -LiteralPath $File -Algorithm SHA256).Hash -eq $Digest
}

function Get-PinnedArchive([string]$Uri, [string]$Digest) {
    $name = ($Uri -split '/')[-1]
    $archive = Join-Path $Cache $name
    if (!(Test-AssetHash $archive $Digest)) {
        [void][IO.Directory]::CreateDirectory($Cache)
        $partial = Join-Path $Cache ([guid]::NewGuid().ToString('N')+'.tmp')
        try {
            Write-Host "Downloading $name"
            Invoke-WebRequest -UseBasicParsing -Uri $Uri -TimeoutSec 240 -OutFile $partial
            if (!(Test-AssetHash $partial $Digest)) { throw "SHA-256 mismatch for $name. Download discarded." }
            [IO.File]::Copy($partial,$archive,$true)
        } finally { [IO.File]::Delete($partial) }
        if (!(Test-AssetHash $archive $Digest)) { throw "Could not verify cached archive $archive." }
    }
    return $archive
}

# Each archive entry has a fixed destination. No path is derived from archive contents.
function Install-ZipFiles([string]$File, [hashtable]$Files) {
    $zip = [IO.Compression.ZipFile]::OpenRead($File)
    try {
        foreach ($name in $Files.Keys) {
            $entry = $zip.GetEntry($name)
            if (!$entry) { throw "Missing $name in $File" }
            $target = $Files[$name]
            $parent = [IO.Path]::GetDirectoryName($target)
            [void][IO.Directory]::CreateDirectory($parent)
            $tmp = Join-Path $parent ([guid]::NewGuid().ToString('N')+'.tmp')
            try {
                [IO.Compression.ZipFileExtensions]::ExtractToFile($entry,$tmp)
                if (!(Test-AssetHash $target (Get-FileHash -LiteralPath $tmp -Algorithm SHA256).Hash)) {
                    [IO.File]::Copy($tmp,$target,$true)
                }
            } finally { [IO.File]::Delete($tmp) }
        }
    } finally { $zip.Dispose() }
}

$needLoader = ($Runtime -or $LoaderOnly) -and (
    !(Test-AssetHash $loaderPath 'b0d0eed4e2b6aeb3ce529d82daf3daa5db104857d65c872884b4661142366ce2') -or
    !(Test-AssetHash $loaderNotice '3ddf9be5c28fe27dad143a5dc76eea25222ad1dd68934a047064e56ed2fa40c5')
)
if ($Build -or $needLoader) {
    $sdk = Get-PinnedArchive 'https://github.com/KhronosGroup/OpenXR-SDK-Source/releases/download/release-1.1.65/openxr_loader_windows-1.1.65.zip' '859d7de35b7a968112db770b09ed8bddeed3cb16fd8ae070643a857676bea6fd'
    if ($Build) {
        $sdkFiles = @{}
        $relativePaths = @('x64/bin/openxr_loader.dll','x64/lib/openxr_loader.lib','share/doc/openxr/LICENSE')
        foreach ($header in 'openxr','openxr_platform','openxr_platform_defines','openxr_loader_negotiation','openxr_reflection','openxr_reflection_parent_structs','openxr_reflection_structs') {
            $relativePaths += "include/openxr/$header.h"
        }
        foreach ($name in $relativePaths) { $sdkFiles[$name] = Join-Path $vr "xr/$name" }
        Install-ZipFiles $sdk $sdkFiles
    }
    if ($needLoader) {
        Install-ZipFiles $sdk @{
            'x64/bin/openxr_loader.dll' = $loaderPath
            'share/doc/openxr/LICENSE' = $loaderNotice
        }
    }
}

if ($Build) {
    $src = Get-PinnedArchive 'https://ffmpeg.org/releases/ffmpeg-7.0.tar.xz' '4426a94dd2c814945456600c8adfc402bee65ec14a70e8c531ec9a2cd651da7b'
    $include = Join-Path $vr 'vendor\ffmpeg'
    [void][IO.Directory]::CreateDirectory($include)
    $headers = @(
        foreach ($name in 'avcodec codec_desc codec_id codec_par codec defs packet version_major version'.Split(' ')) { "libavcodec/$name.h" }
        foreach ($name in 'attributes avutil buffer channel_layout common dict error frame hwcontext intfloat log macros mathematics mem pixfmt rational samplefmt version'.Split(' ')) { "libavutil/$name.h" }
    )
    $members = @('ffmpeg-7.0/COPYING.LGPLv2.1') + @($headers | ForEach-Object { "ffmpeg-7.0/$_" })
    & "$env:SystemRoot\System32\tar.exe" -xf $src -C $include --strip-components 1 @members
    if ($LASTEXITCODE -ne 0) { throw 'Unable to extract FFmpeg headers with Windows tar.exe.' }
    # Headers are consumed from an isolated tree. Only the include prefixes and
    # the two platform constants generated by FFmpeg configure need adjustment.
    $encoding = [Text.UTF8Encoding]::new($false)
    foreach ($header in $headers) {
        $file = Join-Path $include $header
        $text = [IO.File]::ReadAllText($file).Replace('#include "libav','#include "../libav')
        [IO.File]::WriteAllText($file,$text,$encoding)
    }
    $config = @('#ifndef AVUTIL_AVCONFIG_H','#define AVUTIL_AVCONFIG_H','#define AV_HAVE_BIGENDIAN 0','#define AV_HAVE_FAST_UNALIGNED 1','#endif')
    [IO.File]::WriteAllLines((Join-Path $include 'libavutil\avconfig.h'),$config,$encoding)
    Write-Host 'OpenXR 1.1.65 and FFmpeg 7.0 headers ready.'
}

if ($Runtime -or $LoaderOnly) {
    $licenseDir = Join-Path $Destination 'licenses'
    [void][IO.Directory]::CreateDirectory($licenseDir)
    foreach ($notice in 'FFmpeg-LGPL-2.1.txt','scrcpy-2.7.txt') {
        $source = Join-Path $root "licenses\$notice"
        $target = Join-Path $licenseDir $notice
        if (![IO.File]::Exists($source)) { throw "Missing license $source" }
        if (![string]::Equals($source,$target,[StringComparison]::OrdinalIgnoreCase)) {
            [IO.File]::Copy($source,$target,$true)
        }
    }
    Write-Host 'OpenXR loader and notices ready.'
}

if ($Runtime) {
    $quest = Get-PinnedArchive 'https://github.com/Genymobile/scrcpy/releases/download/v2.7/scrcpy-win64-v2.7.zip' '5910bc18d5a16f42d84185ddc7e16a4cee6a6f5f33451559c1a1d6d0099bd5f5'
    $phone = Get-PinnedArchive 'https://github.com/Genymobile/scrcpy/releases/download/v5.2/scrcpy-win64-v5.2.zip' 'f5f70ed1f7fa09577f1b6d79743623bfd52f325c5e4d3c37eec6771d8234e0fa'
    $questFiles = @{}
    foreach ($name in 'scrcpy-server','avcodec-61.dll','avutil-59.dll','swresample-5.dll') {
        $questFiles["scrcpy-win64-v2.7/$name"] = Join-Path $aux $name
    }
    $phoneFiles = @{
        'scrcpy-win64-v5.2/scrcpy-server' = Join-Path $link 'scrcpy-server'
        'scrcpy-win64-v5.2/LICENSE.txt' = Join-Path $licenseDir 'scrcpy-5.2.txt'
    }
    foreach ($name in 'adb.exe','AdbWinApi.dll','AdbWinUsbApi.dll') {
        $phoneFiles["scrcpy-win64-v5.2/$name"] = Join-Path $tools $name
    }
    Install-ZipFiles $quest $questFiles
    Install-ZipFiles $phone $phoneFiles
    Write-Host 'Android video libraries, servers and local ADB ready.'
}
