$ErrorActionPreference='Stop'
Push-Location -LiteralPath $PSScriptRoot
try {
    $src = (Resolve-Path -LiteralPath '..\..').Path
    $compiler = "$env:windir\Microsoft.NET\Framework64\v4.0.30319\csc.exe"
    $shared = @('/nologo','/codepage:65001','/optimize+','..\AdbTools.cs','Host.cs','Device.cs','Display.cs',"$src\AppCatalog.cs")
    & $compiler /target:winexe /out:Host.exe /main:AppHost @shared
    if($LASTEXITCODE -ne 0){throw 'Host compile failed'}
    & $compiler /define:HOST_TEST /target:exe /out:HostTests.exe /main:HostTests @shared HostTests.cs
    if($LASTEXITCODE -ne 0){throw 'Host test compile failed'}
    & .\HostTests.exe
    if($LASTEXITCODE -ne 0){throw 'Host tests failed'}
} finally { Pop-Location }
