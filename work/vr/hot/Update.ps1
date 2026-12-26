#requires -Version 7.0
# Publish only the UI, interaction and scene DLL. The EXE, runtime, layout, connection,
# companion app and running VR process are never modified by this command.
[CmdletBinding()]
param()
$ErrorActionPreference='Stop'
. "$PSScriptRoot\Signing.ps1"
$root=[IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\..\..\outputs'))
$exe=Join-Path $root 'AetherDesk.exe'
$live=Join-Path $root 'Link工具\VR\features'
$validator=Join-Path $PSScriptRoot 'pinned\Flow.exe'
$pinned=Join-Path $PSScriptRoot 'pinned\host.sha256'
$ready=Join-Path $PSScriptRoot 'build\ready'
$binary=Join-Path $PSScriptRoot 'build\Feature.dll'
if(!(Test-Path -LiteralPath $validator -PathType Leaf) -or
   (Get-FileHash -LiteralPath $exe -Algorithm SHA256).Hash -ne [IO.File]::ReadAllText($pinned).Trim()){
    throw 'The deployed host and offline validator do not match. No live files changed.'
}
if(!(Test-Path -LiteralPath "$PSScriptRoot\keys\signer.dpapi" -PathType Leaf)){
    throw 'The signing key for this host is unavailable. Do not rotate it during a hot update.'
}
Initialize-DeskSigner
& "$PSScriptRoot\compile-module.cmd"
if($LASTEXITCODE){throw 'Module build failed. Current session unaffected.'}
$tag=Publish-DeskModule -File $binary -Directory $ready
# Preflight with the ABI and public key frozen when this host was built.
& $validator $ready
if($LASTEXITCODE){throw 'Staged update is incompatible. Current session unaffected.'}
$staged=Join-Path $ready "$tag.dll"
$confirmed=Publish-DeskModule -File $staged -Directory $live
if($confirmed -cne $tag -or [IO.File]::ReadAllText((Join-Path $live 'current.txt')) -cne $tag){
    throw 'Publication could not be confirmed.'
}
Write-Host "Published local module $tag"
