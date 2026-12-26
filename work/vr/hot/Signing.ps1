#requires -Version 7.0
# Dot-source from the build process. No persistent CNG key or certificate store.
function Set-DeskKeyProtection {
    param([Parameter(Mandatory)][System.IO.FileSystemInfo]$Item)
    $ErrorActionPreference = 'Stop'
    $Item.Refresh()
    if ($Item.Attributes -band [IO.FileAttributes]::ReparsePoint) {
        throw 'Refusing a reparse point in the signing directory.'
    }
    $directory = $Item -is [IO.DirectoryInfo]
    if ($directory) {
        $acl = [Security.AccessControl.DirectorySecurity]::new()
        $inherit = [Security.AccessControl.InheritanceFlags]'ContainerInherit,ObjectInherit'
    } else {
        $acl = [Security.AccessControl.FileSecurity]::new()
        $inherit = [Security.AccessControl.InheritanceFlags]::None
    }
    $acl.SetAccessRuleProtection($true, $false)
    foreach ($id in ([Security.Principal.WindowsIdentity]::GetCurrent().User.Value), 'S-1-5-18') {
        $sid = [Security.Principal.SecurityIdentifier]::new($id)
        $rule = [Security.AccessControl.FileSystemAccessRule]::new($sid, 'FullControl', $inherit, 'None', 'Allow')
        $acl.AddAccessRule($rule)
    }
    [IO.FileSystemAclExtensions]::SetAccessControl($Item, $acl)
}

function Write-DeskAtomic {
    param([Parameter(Mandatory)][string]$Path, [Parameter(Mandatory)][byte[]]$Bytes,
          [switch]$ProtectedKey, [switch]$Replace)
    $ErrorActionPreference = 'Stop'
    $tmp = [IO.Path]::Combine([IO.Path]::GetDirectoryName($Path), [Guid]::NewGuid().ToString('N') + '.tmp')
    $stream = [IO.FileStream]::new($tmp, 'CreateNew', 'Write', 'None')
    try {
        try {
            $stream.Write($Bytes, 0, $Bytes.Length)
            $stream.Flush($true)
        } finally { $stream.Dispose() }
        if ($ProtectedKey) { Set-DeskKeyProtection ([IO.FileInfo]::new($tmp)) }
        if ($Replace) {
            for ($attempt=0; ; $attempt++) {
                try { [IO.File]::Move($tmp, $Path, $true); break }
                catch [IO.IOException] {
                    if ($attempt -ge 20) { throw }
                    Start-Sleep -Milliseconds 15
                }
            }
        } else {
            [IO.File]::Move($tmp, $Path, $false)
        }
    } finally {
        if ([IO.File]::Exists($tmp)) { [IO.File]::Delete($tmp) }
    }
}

function Invoke-DeskSigningKey {
    param([byte[]]$Digest)
    $ErrorActionPreference = 'Stop'
    $keys = [IO.Directory]::CreateDirectory([IO.Path]::Combine($PSScriptRoot, 'keys'))
    Set-DeskKeyProtection $keys
    $secret = [IO.Path]::Combine($keys.FullName, 'signer.dpapi')
    $header = [IO.Path]::Combine($keys.FullName, 'PublicKey.h')
    $entropy = [Text.Encoding]::UTF8.GetBytes('AetherDesk.HotModules.Signing.v1')
    $scope = [Security.Cryptography.DataProtectionScope]::CurrentUser
    $rsa = [Security.Cryptography.RSACng]::new(3072)
    $plain = $null
    try {
        if ([IO.File]::Exists($secret)) {
            $file = [IO.FileInfo]::new($secret)
            if ($file.Length -gt 32768) { throw 'Unexpected size of local signing key.' }
            Set-DeskKeyProtection $file
            $plain = [Security.Cryptography.ProtectedData]::Unprotect([IO.File]::ReadAllBytes($secret), $entropy, $scope)
            $consumed = 0
            $rsa.ImportPkcs8PrivateKey($plain, [ref]$consumed)
            if ($consumed -ne $plain.Length -or $rsa.KeySize -ne 3072) { throw 'Invalid local signing key.' }
        } else {
            if ([IO.File]::Exists($header)) { throw 'Existing public key has no private key. Refusing key rotation.' }
            $plain = $rsa.ExportPkcs8PrivateKey()
            $protected = [Security.Cryptography.ProtectedData]::Protect($plain, $entropy, $scope)
            Write-DeskAtomic -Path $secret -Bytes $protected -ProtectedKey
        }
        [Array]::Clear($plain, 0, $plain.Length)
        $plain = $null
        $blob = $rsa.Key.Export([Security.Cryptography.CngKeyBlobFormat]::GenericPublicBlob)
        if ($blob.Length -ne 411 -or [Text.Encoding]::ASCII.GetString($blob,0,4) -ne 'RSA1') {
            throw 'Unexpected CNG RSA public blob.'
        }
        $numbers = [string]::Join(',', [string[]]$blob)
        $source = "#pragma once" + [char]10 + "namespace deskhot::detail { inline constexpr unsigned char publicBlob[] = {$numbers}; }" + [char]10
        if ([IO.File]::Exists($header)) {
            $file = [IO.FileInfo]::new($header)
            if (($file.Attributes -band [IO.FileAttributes]::ReparsePoint) -or
                $file.Length -gt 8192 -or [IO.File]::ReadAllText($header) -cne $source) {
                throw 'Public key header does not match this project signing key.'
            }
        } else {
            Write-DeskAtomic -Path $header -Bytes ([Text.Encoding]::ASCII.GetBytes($source))
        }
        if ($null -ne $Digest) {
            if ($Digest.Length -ne 32) { throw 'Expected SHA-256.' }
            $sig = $rsa.SignHash($Digest, [Security.Cryptography.HashAlgorithmName]::SHA256,
                                  [Security.Cryptography.RSASignaturePadding]::Pkcs1)
            return ,$sig
        }
    } finally {
        if ($null -ne $plain) { [Array]::Clear($plain,0,$plain.Length) }
        $rsa.Dispose()
    }
}

function Initialize-DeskSigner {
    [CmdletBinding()]
    param()
    Invoke-DeskSigningKey
}

function Publish-DeskModule {
    [CmdletBinding()]
    param([Parameter(Mandatory)][string]$File, [Parameter(Mandatory)][string]$Directory)
    $ErrorActionPreference = 'Stop'
    $paths = $ExecutionContext.SessionState.Path
    $source = $paths.GetUnresolvedProviderPathFromPSPath($File)
    $folder = $paths.GetUnresolvedProviderPathFromPSPath($Directory)
    $inputFile = [IO.File]::Open($source, 'Open', 'Read', 'Read')
    try {
        if (!$inputFile.Length) { throw 'Refusing an empty module.' }
        $digest = [Security.Cryptography.SHA256]::HashData($inputFile)
        $hash = [Convert]::ToHexString($digest).ToLowerInvariant()
        $signature = Invoke-DeskSigningKey -Digest $digest
        $dest = [IO.Directory]::CreateDirectory($folder)
        if ($dest.Attributes -band [IO.FileAttributes]::ReparsePoint) {
            throw 'The module directory must not be a reparse point.'
        }
        $module = [IO.Path]::Combine($folder, "$hash.dll")
        $sidecar = [IO.Path]::Combine($folder, "$hash.sig")
        $marker = [IO.Path]::Combine($folder, 'current.txt')
        # Never overwrite a content-addressed object, including on a collision.
        if (![IO.File]::Exists($module)) {
            $tmp = [IO.Path]::Combine($folder, [Guid]::NewGuid().ToString('N') + '.tmp')
            $outputFile = [IO.FileStream]::new($tmp, 'CreateNew', 'Write', 'None')
            try {
                try {
                    $inputFile.Position = 0
                    $inputFile.CopyTo($outputFile)
                    $outputFile.Flush($true)
                } finally { $outputFile.Dispose() }
                try { [IO.File]::Move($tmp, $module, $false) }
                catch [IO.IOException] { if (![IO.File]::Exists($module)) { throw } }
            } finally {
                if ([IO.File]::Exists($tmp)) { [IO.File]::Delete($tmp) }
            }
        }
        if (![IO.File]::Exists($sidecar)) {
            try { Write-DeskAtomic -Path $sidecar -Bytes $signature }
            catch [IO.IOException] { if (![IO.File]::Exists($sidecar)) { throw } }
        }
        foreach ($name in $module,$sidecar) {
            if ([IO.File]::GetAttributes($name) -band [IO.FileAttributes]::ReparsePoint) {
                throw 'Refusing a redirected module or signature.'
            }
        }
        # Lock both until the final marker rename. Signing the same bytes twice
        # with RSA PKCS#1 v1.5 produces the same binary signature.
        $published = [IO.File]::Open($module, 'Open', 'Read', 'Read')
        try {
            $proof = [IO.File]::Open($sidecar, 'Open', 'Read', 'Read')
            try {
                if ($published.Length -ne $inputFile.Length -or
                    [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($published)).ToLowerInvariant() -cne $hash) {
                    throw 'Immutable module conflict. Existing content was left untouched.'
                }
                if ($proof.Length -ne $signature.Length -or
                    ![Linq.Enumerable]::SequenceEqual([IO.File]::ReadAllBytes($sidecar), $signature)) {
                    throw 'Immutable signature conflict. Existing content was left untouched.'
                }
                Write-DeskAtomic -Path $marker -Bytes ([Text.Encoding]::ASCII.GetBytes($hash)) -Replace
            } finally { $proof.Dispose() }
        } finally { $published.Dispose() }
    } finally { $inputFile.Dispose() }
    return $hash
}
