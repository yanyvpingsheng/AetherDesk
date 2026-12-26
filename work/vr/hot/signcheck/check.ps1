#requires -Version 7.0
$ErrorActionPreference='Stop'
Set-StrictMode -Version Latest
Push-Location $PSScriptRoot
try {
    . ..\Signing.ps1
    Initialize-DeskSigner
    Initialize-DeskSigner
    foreach ($name in '..\keys','..\keys\signer.dpapi') {
        $acl = Get-Acl -LiteralPath $name
        $rules = $acl.GetAccessRules($true,$true,[Security.Principal.SecurityIdentifier])
        if (!$acl.AreAccessRulesProtected -or $rules.Count -ne 2 -or
            ($rules.IdentityReference.Value | Sort-Object) -join ',' -ne ((@('S-1-5-18',[Security.Principal.WindowsIdentity]::GetCurrent().User.Value) | Sort-Object) -join ',')) {
            throw 'Signing ACL mismatch.'
        }
        foreach ($rule in $rules) {
            if ($rule.IsInherited -or $rule.AccessControlType -ne 'Allow' -or $rule.FileSystemRights -ne 'FullControl') {
                throw 'Unexpected access rule.'
            }
        }
    }
    & .\build.cmd
    if ($LASTEXITCODE -ne 0) { throw 'Failed to compile C++ verifier.' }
    $dir = Join-Path $PSScriptRoot 'trial'
    $original = Join-Path $PSScriptRoot 'fixture.bin'
    $second = Join-Path $PSScriptRoot '第二个 样本.bin'
    $marker = Join-Path $dir 'current.txt'
    [IO.File]::WriteAllText($original, 'inert data only')
    [byte[]]$data = [Text.Encoding]::UTF8.GetBytes(('Long inert fixture - 纯数据 ' * 6001))
    [IO.File]::WriteAllBytes($second,$data)
    $first = Publish-DeskModule -File $original -Directory $dir
    $stamp = [IO.File]::GetLastWriteTimeUtc("$dir\$first.dll")
    $dup = Publish-DeskModule -File .\fixture.bin -Directory .\trial
    if ($dup -cne $first -or [IO.File]::GetLastWriteTimeUtc("$dir\$first.dll") -ne $stamp) {
        throw 'Repeated publish rewrote the module.'
    }
    $hash = Publish-DeskModule -File $second -Directory $dir
    if ($hash -cnotmatch '\A[0-9a-f]{64}\z' -or $hash -cne (Get-FileHash -LiteralPath $second).Hash.ToLowerInvariant() -or
        [IO.File]::ReadAllBytes($marker).Length -ne 64 -or [IO.File]::ReadAllText($marker) -cne $hash -or
        !(Test-Path -LiteralPath "$dir\$first.dll") -or !(Test-Path -LiteralPath "$dir\$first.sig")) {
        throw 'Marker or previous module retention mismatch.'
    }
    $sig=[IO.File]::ReadAllBytes("$dir\$hash.sig")
    if ($sig.Length -ne 384) { throw 'Unexpected signature size.' }
    [IO.File]::WriteAllBytes("$PSScriptRoot\trailing.sig",($sig+[byte]7))
    [IO.File]::WriteAllBytes("$PSScriptRoot\short.sig",$sig[0..382])
    $sig[7] = $sig[7] -bxor 128
    [IO.File]::WriteAllBytes("$PSScriptRoot\flipped.sig",$sig)
    $data[65537] = $data[65537] -bxor 1
    [IO.File]::WriteAllBytes("$PSScriptRoot\altered.bin",$data)
    $other = [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($data)).ToLowerInvariant()
    & .\check.exe $first $hash $other
    if ($LASTEXITCODE -ne 0) { throw 'C++ checks failed.' }
    foreach ($kind in 'dll','sig') {
        $isolated = Join-Path $PSScriptRoot "conflict-$kind"
        $old = Publish-DeskModule -File $original -Directory $isolated
        $wrong = Join-Path $isolated "$hash.$kind"
        [IO.File]::WriteAllText($wrong,'inert conflict fixture')
        $failed=$false
        try { [void](Publish-DeskModule -File $second -Directory $isolated) }
        catch { if ($_.Exception.Message -notmatch 'Immutable') { throw }; $failed=$true }
        if (!$failed -or [IO.File]::ReadAllText($wrong) -ne 'inert conflict fixture' -or
            [IO.File]::ReadAllText("$isolated\current.txt") -cne $old) { throw 'Immutable conflict handling failed.' }
    }
    'Signer ACL, reopening, duplicate publish, exact marker, rollback retention and conflict checks passed.'
} finally { Pop-Location }
