#requires -Version 7.0
[CmdletBinding()]
param(
    [Parameter(Mandatory)][ValidatePattern('^[a-z][a-z0-9_-]{0,39}$')][string]$Id,
    [Parameter(Mandatory)][ValidateLength(1,24)][string]$Name,
    [switch]$On,
    [switch]$Stage
)
$ErrorActionPreference='Stop'
. "$PSScriptRoot\..\hot\Signing.ps1"
$root=if($Stage){Join-Path $PSScriptRoot 'build\fixture'}else{[IO.Path]::GetFullPath("$PSScriptRoot\..\..\..\outputs\插件")}
$target=Join-Path $root $Id
& "$PSScriptRoot\build.cmd" $Id
if($LASTEXITCODE){throw 'Plugin compilation failed'}
if(!(Test-Path -LiteralPath "$PSScriptRoot\..\hot\keys\signer.dpapi")){throw 'Missing project signing key'}
[void][IO.Directory]::CreateDirectory($target)
if([IO.File]::GetAttributes($target) -band [IO.FileAttributes]::ReparsePoint){throw 'Refusing redirection'}
$flag=Join-Path $target 'enabled.txt'
if(![IO.File]::Exists($flag)){
    Write-DeskAtomic -Path $flag -Bytes ([Text.Encoding]::ASCII.GetBytes([string][int]$On.IsPresent))
}
Write-DeskAtomic -Path (Join-Path $target 'name.txt') -Bytes ([Text.Encoding]::UTF8.GetBytes($Name)) -Replace
$tag=Publish-DeskModule -File "$PSScriptRoot\build\$Id.dll" -Directory $target
Write-Host "Published $Id $tag"
