#requires -Version 7.0
$ErrorActionPreference='Stop'
$project=Split-Path -Parent $PSScriptRoot
$dir=Join-Path $project 'cache\Update tests 更新'
[void][IO.Directory]::CreateDirectory($dir)
$manifest="$project\dist\AetherDesk-update.txt"
$ver=[IO.File]::ReadAllLines($manifest)[1]
. "$PSScriptRoot\UpdateAssets.ps1"
Assert-UpdateVersion $ver
$zip="$project\dist\AetherDesk-$ver-windows-x64.zip"
& "$env:windir\Microsoft.NET\Framework64\v4.0.30319\csc.exe" /nologo /optimize+ /platform:x64 /codepage:65001 /r:System.IO.Compression.dll /r:System.IO.Compression.FileSystem.dll /r:System.Web.Extensions.dll "/out:$dir\Test.exe" "$project\launcher\Feed.cs" "$project\launcher\UpdatePlan.cs" "$project\work\vr\hot\keys\ReleaseKey.cs" "$project\launcher\tests\UpdateTest.cs"
if($LASTEXITCODE){throw 'Update tests could not build.'}
& "$dir\Test.exe" $zip $manifest $dir
if($LASTEXITCODE){throw 'Update tests failed.'}
