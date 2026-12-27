#requires -Version 7.0
param(
    [Parameter(Mandatory)][string]$Folder,
    [Parameter(Mandatory)][ValidateSet('Programs','Setup')][string]$Kind,
    [Parameter(Mandatory)][ValidateSet('Unsigned','Signed')][string]$Mode
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
if (!$IsWindows) { throw 'Authenticode checks require Windows.' }

$versions = @(Get-Content -LiteralPath (Join-Path $PSScriptRoot '../src/app.h') -Encoding utf8 |
    ForEach-Object {
        if ($_ -cmatch '^#define\s+VERSION\s+L"([0-9]+\.[0-9]+\.[0-9]+)"\s*$') { $Matches[1] }
    })
if ($versions.Count -ne 1) { throw 'Expected one X.Y.Z VERSION in src/app.h.' }
$version = $versions[0]
$allowed = @($version)
if ($Kind -eq 'Programs') {
    $names = @('SteamControllerDesktop.exe','PuckProbe.exe','MouseCheck.exe')
} else {
    $names = @("SteamControllerDesktop-$version-Setup.exe")
    # Inno Setup pads resource strings and may include the fourth version component.
    $allowed += "$version.0"
}

$dir = Get-Item -LiteralPath $Folder -Force
if ($dir -isnot [IO.DirectoryInfo] -or $dir.Attributes.HasFlag([IO.FileAttributes]::ReparsePoint)) {
    throw "Expected a regular directory at $Folder."
}
$pending = [Collections.Generic.HashSet[string]]::new([string[]]$names, [StringComparer]::Ordinal)
$files = @(Get-ChildItem -LiteralPath $dir.FullName -Force)
foreach ($file in $files) {
    if ($file -isnot [IO.FileInfo] -or $file.Attributes.HasFlag([IO.FileAttributes]::ReparsePoint) -or
        $file.LinkType -or !$pending.Remove($file.Name)) {
        throw "Unexpected entry in $Folder — $($file.Name)"
    }
}
if ($pending.Count) { throw "Missing binaries in $Folder — $($pending -join ', ')" }

foreach ($file in $files) {
    $name = $file.Name
    $info = $file.VersionInfo
    if (([string]$info.ProductName).Trim() -cne 'Steam Controller Desktop' -or
        ([string]$info.FileVersion).Trim() -cnotin $allowed -or
        ([string]$info.ProductVersion).Trim() -cnotin $allowed -or
        $info.FileVersionRaw -ne [version]"$version.0" -or
        $info.ProductVersionRaw -ne [version]"$version.0") {
        throw "$name has unexpected product or version metadata. Expected Steam Controller Desktop $version."
    }
    if ($Kind -eq 'Programs' -and $info.OriginalFilename -cne $name) {
        throw "$name does not match the original filename in its version resource."
    }

    $signature = Get-AuthenticodeSignature -LiteralPath $file.FullName
    if ($Mode -eq 'Unsigned') {
        if ($signature.Status -ne 'NotSigned') { throw "$name must be unsigned before submission." }
    } else {
        if ($signature.Status -ne 'Valid' -or $signature.SignatureType -ne 'Authenticode' -or
            !$signature.SignerCertificate -or !$signature.TimeStamperCertificate) {
            throw "$name requires a valid, timestamped Authenticode signature."
        }
        $publisher = $signature.SignerCertificate.GetNameInfo(
            [Security.Cryptography.X509Certificates.X509NameType]::SimpleName, $false)
        if ($publisher -cne 'SignPath Foundation') { throw "$name has an unexpected publisher." }
    }
    Write-Host "Verified $name ($version, $Mode)"
}
