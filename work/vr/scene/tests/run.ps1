$ErrorActionPreference='Stop'
Push-Location -LiteralPath "$PSScriptRoot\..\.."
try {
    $stage=Join-Path $PSScriptRoot 'stage'
    [void][IO.Directory]::CreateDirectory($stage)
    Copy-Item -LiteralPath '.\scene\sample.obj' -Destination (Join-Path $stage 'model.obj') -Force
    Copy-Item -LiteralPath '.\scene\assets\packs' -Destination $stage -Recurse -Force
    $extra=Join-Path $stage 'packs\new-look\look.ini'
    if(Test-Path -LiteralPath $extra){Remove-Item -LiteralPath $extra}
    [IO.File]::WriteAllText((Join-Path $stage 'scene.ini'),"sky=0")
    $a=(Get-FileHash '.\hot\build\Feature.dll').Hash.ToLowerInvariant()
    $b=(Get-FileHash '.\hot\build\Variant.dll').Hash.ToLowerInvariant()
    $fixture=Join-Path $PWD 'hot\build\fixture'
    [IO.File]::WriteAllText((Join-Path $fixture 'current.txt'),$a)
    & .\scene\tests\Integration.exe $stage $fixture $b
    if($LASTEXITCODE){throw 'Integrated scene test failed'}
} finally {Pop-Location}
