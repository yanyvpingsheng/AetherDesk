#requires -Version 7.0
# Dot-source from Build.ps1 and Package.ps1. Only version.txt and abi.txt
# belong inside the archive. The public key is compiled into the updater.

function Assert-UpdateVersion([string]$Version) {
    if ($Version -cnotmatch '\A(?:0|[1-9][0-9]{0,4})(?:\.(?:0|[1-9][0-9]{0,4})){2}\z') {
        throw 'An update version must have three canonical numeric components.'
    }
    foreach ($component in $Version.Split('.')) {
        if ([int]$component -gt 65534) { throw 'Version component out of range.' }
    }
}

function Get-UpdatePublicXml([string]$Header) {
    # Parse the same CNG public blob as the host. Use CNG to import the blob
    # so that the key encoding and parameter sizes are checked by the provider.
    $source = [IO.File]::ReadAllText($Header)
    if ($source -cnotmatch 'publicBlob\[\] = \{([0-9,]+)\};') { throw 'Invalid host public key.' }
    [byte[]]$blob = $Matches[1].Split(',')
    if ($blob.Length -ne 411 -or [Text.Encoding]::ASCII.GetString($blob,0,4) -cne 'RSA1') {
        throw 'Expected the host public key in CNG RSA public format.'
    }
    $key = [Security.Cryptography.CngKey]::Import($blob,[Security.Cryptography.CngKeyBlobFormat]::GenericPublicBlob)
    try {
        $public = [Security.Cryptography.RSACng]::new($key)
        try {
            if ($public.KeySize -ne 3072) { throw 'Invalid RSA public key size.' }
            return $public.ToXmlString($false)
        } finally { $public.Dispose() }
    } finally { $key.Dispose() }
}

function New-UpdateInputs {
    [CmdletBinding()]
    param([Parameter(Mandatory)][string]$Destination, [Parameter(Mandatory)][string]$Version)
    $ErrorActionPreference = 'Stop'
    Assert-UpdateVersion $Version
    $hot = [IO.Path]::GetFullPath("$PSScriptRoot\..\work\vr\hot")
    . "$hot\Signing.ps1"
    $xml = Get-UpdatePublicXml "$hot\keys\PublicKey.h"
    $code = 'internal static class ReleaseKey { internal const string Xml = "' + $xml + '"; }'
    & "$hot\UpdateABI.cmd"
    if ($LASTEXITCODE) { throw 'Update contract probe failed.' }
    $abi = (Get-FileHash -LiteralPath "$hot\build\UpdateABI.bin" -Algorithm SHA256).Hash.ToLowerInvariant()
    $dir = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Destination)
    [void][IO.Directory]::CreateDirectory($dir)
    Write-DeskAtomic -Path "$hot\keys\ReleaseKey.cs" -Bytes ([Text.Encoding]::ASCII.GetBytes($code)) -Replace
    Write-DeskAtomic -Path "$dir\abi.txt" -Bytes ([Text.Encoding]::ASCII.GetBytes($abi)) -Replace
    Write-DeskAtomic -Path "$dir\version.txt" -Bytes ([Text.Encoding]::ASCII.GetBytes($Version)) -Replace
}

function Read-UpdateMarker([IO.Compression.ZipArchive]$Zip, [string]$Name) {
    $entries = @($Zip.Entries | Where-Object { $_.FullName -ieq $Name })
    if ($entries.Length -ne 1 -or $entries[0].FullName -cne $Name -or $entries[0].Length -notin (1..64)) {
        throw "Expected a single canonical $Name in the update ZIP."
    }
    $entry = $entries[0]
    $buffer = [byte[]]::new($entry.Length)
    $inputStream = $entry.Open()
    try {
        $count = 0
        while ($count -lt $buffer.Length) {
            $n = $inputStream.Read($buffer,$count,$buffer.Length-$count)
            if (!$n) { throw "Truncated $Name in update ZIP." }
            $count += $n
        }
        if ($inputStream.ReadByte() -ne -1) { throw "Oversized $Name in update ZIP." }
    } finally { $inputStream.Dispose() }
    return [Text.Encoding]::ASCII.GetString($buffer)
}

function New-UpdateManifest {
    [CmdletBinding()]
    param([Parameter(Mandatory)][string]$Archive, [Parameter(Mandatory)][string]$Destination)
    $ErrorActionPreference = 'Stop'
    $hot = [IO.Path]::GetFullPath("$PSScriptRoot\..\work\vr\hot")
    . "$hot\Signing.ps1"
    if (![IO.File]::Exists("$hot\keys\signer.dpapi")) { throw 'Release signing key missing.' }
    $xml = Get-UpdatePublicXml "$hot\keys\PublicKey.h"
    $paths = $ExecutionContext.SessionState.Path
    $path = $paths.GetUnresolvedProviderPathFromPSPath($Archive)
    $dir = $paths.GetUnresolvedProviderPathFromPSPath($Destination)
    $stream = [IO.File]::Open($path,'Open','Read','Read')
    try {
        if (!$stream.Length -or $stream.Length -gt 64MB) { throw 'Update ZIP exceeds the client size limit.' }
        $zip = [IO.Compression.ZipArchive]::new($stream,[IO.Compression.ZipArchiveMode]::Read,$true)
        try {
            $version = Read-UpdateMarker $zip 'version.txt'
            Assert-UpdateVersion $version
            $abi = Read-UpdateMarker $zip 'abi.txt'
            if ($abi -cnotmatch '\A[a-f0-9]{64}\z') { throw 'Invalid ABI marker.' }
            if ([IO.Path]::GetFileName($path) -cne "AetherDesk-$version-windows-x64.zip") {
                throw 'ZIP file name and embedded version do not match.'
            }
        } finally { $zip.Dispose() }
        $stream.Position = 0
        $hash = [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($stream)).ToLowerInvariant()
        $size = $stream.Length.ToString([Globalization.CultureInfo]::InvariantCulture)
        $body = @('AetherDesk-Update-1',$version,$size,$hash,$abi,'') -join [char]10
        $digest = [Security.Cryptography.SHA256]::HashData([Text.Encoding]::ASCII.GetBytes($body))
        $signature = Invoke-DeskSigningKey -Digest $digest
        $validator = [Security.Cryptography.RSA]::Create()
        try {
            $validator.FromXmlString($xml)
            if (!$validator.VerifyHash($digest,$signature,[Security.Cryptography.HashAlgorithmName]::SHA256,
                                      [Security.Cryptography.RSASignaturePadding]::Pkcs1)) {
                throw 'Manifest verification failed.'
            }
        } finally { $validator.Dispose() }
        $manifest = $body + [Convert]::ToBase64String($signature) + [char]10
        [void][IO.Directory]::CreateDirectory($dir)
        Write-DeskAtomic -Path "$dir\AetherDesk-update.txt" -Bytes ([Text.Encoding]::ASCII.GetBytes($manifest)) -Replace
    } finally { $stream.Dispose() }
}
