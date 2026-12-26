#requires -Version 7.0
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$dest=Join-Path $root 'cache\FeedTests'
[void][IO.Directory]::CreateDirectory($dest)
$program=Join-Path $dest 'FeedTest.exe'
& "$env:windir\Microsoft.NET\Framework64\v4.0.30319\csc.exe" /nologo /platform:x64 /optimize+ /codepage:65001 /define:FEED_TEST /r:System.Web.Extensions.dll "/out:$program" "$root\launcher\Feed.cs" "$root\launcher\tests\FeedTest.cs"
if($LASTEXITCODE){throw 'Feed test compilation failed'}
& $program
if($LASTEXITCODE){throw 'Feed checks failed'}
