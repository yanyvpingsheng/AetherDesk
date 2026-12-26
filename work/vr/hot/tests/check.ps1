#requires -Version 7.0
$ErrorActionPreference='Stop'
Push-Location -LiteralPath "$PSScriptRoot\.."
try {
. .\Signing.ps1
& .\compile-module.cmd
if($LASTEXITCODE){throw 'Feature build failed'}
& .\compile-module.cmd test
if($LASTEXITCODE){throw 'Test variant build failed'}
& .\tests\compile-check.cmd
if($LASTEXITCODE){throw 'Offline host build failed'}
$fixture=Join-Path $PWD 'build\fixture'
$b=Publish-DeskModule -File 'build\Variant.dll' -Directory $fixture
$a=Publish-DeskModule -File 'build\Feature.dll' -Directory $fixture
$wrong='b'*64
[IO.File]::Copy((Join-Path $fixture "$a.dll"),(Join-Path $fixture "$wrong.dll"),$true)
[IO.File]::Copy((Join-Path $fixture "$b.sig"),(Join-Path $fixture "$wrong.sig"),$true)
& .\build\Flow.exe $fixture $b
if($LASTEXITCODE){throw 'Offline update test failed'}
} finally { Pop-Location }
