#requires -Version 7.0
[CmdletBinding()]
param()
$ErrorActionPreference='Stop'
$language=$env:AETHERDESK_LANG
Push-Location -LiteralPath "$PSScriptRoot\..\work\vr"
function Assert-Run([string]$file){
    Write-Host "Testing $file"
    & $file
    if($LASTEXITCODE){throw "$file failed ($LASTEXITCODE)"}
}
try {
    $env:AETHERDESK_LANG='zh'
    & "$PSScriptRoot\FeedTest.ps1"
    Assert-Run '.\hot\tests\PanelIO.cmd'
    Assert-Run '.\hot\tests\TestUpdatePanel.cmd'
    foreach($cmd in '.\hot\signcheck\check.ps1','.\hot\tests\check.ps1','.\scene\tests\build.cmd','.\scene\tests\run.ps1',
                     '.\rotatetest\build.cmd','.\kbtest\build.cmd','.\spatialtest\build.cmd','.\pinyin\test.cmd',
                     '.\powertest\build.cmd','.\check-desk.cmd','.\installer\job-test.cmd'){
        Assert-Run $cmd
    }
    if($env:AETHERDESK_TEST_FFMPEG -or (Test-Path -LiteralPath '..\..\outputs\Link工具\辅助屏\avcodec-61.dll')){
        Assert-Run '.\mobile\streamtest\build.cmd'
    } else { Write-Host 'Skipping synthetic phone video. Build with -Runtime for this test.' }
    foreach($mod in @(@('clock','本地时钟'),@('focus','专注计时'),@('fireflies','萤火虫'))){
        & .\mods\Publish.ps1 -Id $mod[0] -Name $mod[1] -On:($mod[0] -ne 'fireflies') -Stage
    }
    Assert-Run '.\mods\fulltest\build.cmd'
    foreach($lang in 'en','zh'){
        $env:AETHERDESK_LANG=$lang
        Assert-Run '.\scene\menutest\test.cmd'
        Assert-Run '.\mods\menutest\test.cmd'
    }
    Assert-Run '.\scene\citytest\build.cmd'
    Assert-Run '.\scene\citytest\overlap.cmd'
    foreach($seed in 14,42,86,104){
        & '.\scene\citytest\Overlap.exe' 0 $seed
        if($LASTEXITCODE){throw "Found overlapping scenery at seed $seed"}
    }
    & "$PSScriptRoot\BuildHub.ps1" -Destination "$PSScriptRoot\..\cache\tested-hub" -Test
    Write-Host 'Offline suite passed.'
} finally { $env:AETHERDESK_LANG=$language; Pop-Location }
