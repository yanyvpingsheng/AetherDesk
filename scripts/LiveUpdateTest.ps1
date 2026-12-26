#requires -Version 7.0
# Run after Build.ps1 and Package.ps1, with their original local signing key.
# Two disposable installations. No GitHub requests, headset or desktop capture.
[CmdletBinding()]
param()
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$hot=Join-Path $root 'work\vr\hot'
$work=Join-Path $root ('cache\live update '+[guid]::NewGuid().ToString('N'))
[void][IO.Directory]::CreateDirectory($work)
. "$PSScriptRoot\UpdateAssets.ps1"
function Assert-State([bool]$Ok,[string]$Why) { if(!$Ok){throw $Why} }
function Read-Marker([string]$File){
    if(![IO.File]::Exists($File)){return ''}
    # The C++ probe may still be closing its stream when a marker appears.
    for($i=0;;$i++){
        try{return [IO.File]::ReadAllText($File)}
        catch [IO.IOException]{if($i -ge 10){throw};Start-Sleep -Milliseconds 10}
    }
}
function Wait-Probe([Diagnostics.Process]$Probe,[string]$Folder,[string]$Name){
    $limit=[DateTime]::UtcNow.AddSeconds(18)
    while((Read-Marker "$Folder\$Name") -cne $Probe.Id.ToString()){
        if($Probe.HasExited -or [DateTime]::UtcNow -gt $limit){
            throw "Probe did not reach $Name. $(Read-Marker "$Folder\probe-error.log") $(Read-Marker "$Folder\hot-test.log")"
        }
        Start-Sleep -Milliseconds 30
    }
}

# Authenticate the locally built archive before launching anything from it.
$manifest=Join-Path $root 'dist\AetherDesk-update.txt'
$lines=[IO.File]::ReadAllText($manifest).Split([char]10)
Assert-State ($lines.Count -eq 7 -and $lines[0] -ceq 'AetherDesk-Update-1' -and !$lines[6]) 'Unexpected manifest.'
$public=[Security.Cryptography.RSA]::Create()
try {
    $public.FromXmlString((Get-UpdatePublicXml "$hot\keys\PublicKey.h"))
    $bytes=[Text.Encoding]::ASCII.GetBytes(($lines[0..4] -join [char]10)+[char]10)
    Assert-State ($public.VerifyData($bytes,[Convert]::FromBase64String($lines[5]),[Security.Cryptography.HashAlgorithmName]::SHA256,
        [Security.Cryptography.RSASignaturePadding]::Pkcs1)) 'Build key and signed manifest do not match.'
} finally { $public.Dispose() }
$version=$lines[1]
Assert-UpdateVersion $version
Assert-State ([version]$version -gt [version]'0.1.0') 'Need a newer release for this test.'
$zip=Join-Path $root "dist\AetherDesk-$version-windows-x64.zip"
$hash=(Get-FileHash -LiteralPath $zip -Algorithm SHA256).Hash.ToLowerInvariant()
Assert-State ($hash -ceq $lines[3] -and (Get-Item -LiteralPath $zip).Length.ToString() -ceq $lines[2]) 'Unexpected ZIP digest or length.'

$id=''
$variant="$hot\build\Variant.dll"
$fixture="$hot\build\fixture"
if(Test-Path -LiteralPath $variant){
    $id=(Get-FileHash -LiteralPath $variant -Algorithm SHA256).Hash.ToLowerInvariant()
}
if(!$id -or !(Test-Path -LiteralPath "$fixture\$id.sig") -or !(Test-Path -LiteralPath "$fixture\$id.dll")){
    # A fresh checkout can run this test without the separate Flow suite.
    & "$hot\tests\LiveUpdate.cmd" $work variant
    if($LASTEXITCODE){throw 'Could not compile the live update probe and variant.'}
    . "$hot\Signing.ps1"
    $fixture=Join-Path $work 'fixture'
    $id=Publish-DeskModule -File "$work\Variant.dll" -Directory $fixture
}else{
    & "$hot\tests\LiveUpdate.cmd" $work
    if($LASTEXITCODE){throw 'Could not compile the live update probe.'}
}
$probeHash=(Get-FileHash "$work\LiveUpdate.exe").Hash

foreach($mode in 'hot','mixed'){
    $dir=Join-Path $work $mode
    [IO.Compression.ZipFile]::ExtractToDirectory($zip,$dir,[Text.Encoding]::UTF8)
    [IO.File]::WriteAllText("$dir\update-off.txt",'1')
    [IO.File]::WriteAllText("$dir\version.txt",'0.1.0')
    $features="$dir\Link工具\VR\features"
    $target=Read-Marker "$features\current.txt"
    Assert-State ($target -cmatch '\A[0-9a-f]{64}\z' -and $target -cne $id) 'Missing release feature.'
    foreach($suffix in 'dll','sig'){
        Copy-Item -LiteralPath "$fixture\$id.$suffix" -Destination $features
    }
    [IO.File]::WriteAllText("$features\current.txt",$id)
    [void][IO.Directory]::CreateDirectory("$dir\.updates")
    Copy-Item -LiteralPath $zip -Destination "$dir\.updates\$hash.zip"
    Copy-Item -LiteralPath $manifest -Destination "$dir\.updates\pending.txt"

    # A probe named AetherDesk.exe makes the real updater defer the EXE.
    # In hot-only mode the installed host matches the archive byte for byte.
    $releaseHash=(Get-FileHash "$dir\AetherDesk.exe").Hash
    $program=if($mode -eq 'mixed'){"$dir\AetherDesk.exe"}else{"$dir\LiveUpdate.exe"}
    Copy-Item -LiteralPath "$work\LiveUpdate.exe" -Destination $program -Force
    Assert-State ((Get-FileHash $program).Hash -ceq $probeHash) 'Refusing to launch anything except the synthetic probe.'
    $probe=Start-Process -FilePath $program -WorkingDirectory $dir -ArgumentList '--probe-only',$target -PassThru -WindowStyle Hidden -RedirectStandardError "$dir\probe-error.log"
    try {
        Wait-Probe $probe $dir 'held.ok'
        $worker=Start-Process -FilePath "$dir\AetherUpdate.exe" -WorkingDirectory $dir -ArgumentList '--watch' -PassThru -WindowStyle Hidden
        Wait-Probe $probe $dir 'received.ok'
        Assert-State ((Read-Marker "$features\current.txt") -ceq $target) 'Updater did not publish the live module.'
        $status="$dir\.updates\status.txt"
        $until=[DateTime]::UtcNow.AddSeconds(5)
        while((Read-Marker $status).Split([char]10)[0] -cne $mode -and [DateTime]::UtcNow -lt $until){Start-Sleep -Milliseconds 30}
        Assert-State ((Read-Marker $status).Split([char]10)[0] -ceq $mode) "Unexpected update status in $mode."
        [IO.File]::WriteAllText("$dir\release.go",'1')
        Wait-Probe $probe $dir 'applied.ok'
        Assert-State (!$probe.HasExited) 'Hot swap interrupted the process.'
        if($mode -eq 'mixed'){
            Assert-State (!$worker.HasExited -and (Read-Marker "$dir\version.txt") -ceq '0.1.0' -and
                          (Get-FileHash "$dir\AetherDesk.exe").Hash -ceq $probeHash) 'Core was replaced before exit.'
        }else{
            Assert-State ((Read-Marker "$dir\version.txt") -ceq $version) 'Hot-only update waited for an exit.'
        }
        [IO.File]::WriteAllText("$dir\exit.go",'1')
        Assert-State ($probe.WaitForExit(5000) -and $probe.ExitCode -eq 0) 'Probe failed on shutdown.'
        Assert-State ($worker.WaitForExit(12000) -and $worker.ExitCode -eq 0) 'Updater did not finish automatically.'
        Assert-State ((Read-Marker "$dir\version.txt") -ceq $version -and
                      (Get-FileHash "$dir\AetherDesk.exe").Hash -ceq $releaseHash -and
                      ![IO.File]::Exists("$dir\.updates\pending.txt") -and ![IO.File]::Exists("$dir\.updates\$hash.zip")) 'Incomplete update.'
        Write-Host "PASS $mode PID $($probe.Id) held trigger, received and activated signed module after release. Final host and version $version verified."
    } finally {
        if(!$probe.HasExited){[IO.File]::WriteAllText("$dir\abort.test",'1')}
    }
}
