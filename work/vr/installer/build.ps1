$ErrorActionPreference='Stop'
Push-Location -LiteralPath $PSScriptRoot
try {
    $src=(Resolve-Path -LiteralPath '..\..').Path
    $compiler="$env:windir\Microsoft.NET\Framework64\v4.0.30319\csc.exe"
    $shared=@('/nologo','/codepage:65001','/optimize+','/reference:System.IO.Compression.dll','/reference:System.IO.Compression.FileSystem.dll','Apk.cs','ApkReader.cs','..\AdbTools.cs',"$src\Quest.cs")
    & $compiler /target:winexe /out:Apk.exe /main:Apk @shared
    if ($LASTEXITCODE -ne 0) {throw 'Apk.exe build failed'}
    if (Test-Path -LiteralPath .\Tests.cs) {
        & $compiler /target:exe /out:Tests.exe /main:Tests @shared Tests.cs
        if ($LASTEXITCODE -ne 0) {throw 'tests build failed'}
        & .\Tests.exe
        if($LASTEXITCODE -ne 0){throw 'tests failed'}
    }
} finally {Pop-Location}
