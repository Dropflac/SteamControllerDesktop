#requires -Version 7.0
param(
    [Parameter(Mandatory)][ValidateSet('Programs','Setup','Package')][string]$Stage,
    [Parameter(Mandatory)][ValidateSet('Unsigned','Signed')][string]$Mode
)
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
Push-Location (Join-Path $PSScriptRoot '..')
try {
    if ((Get-Content 'src/app.h' -Raw) -cnotmatch '(?m)^#define VERSION L"(\d+\.\d+\.\d+)"\s*$') {
        throw 'Missing app version'
    }
    $version = $Matches[1]
    $base = "SteamControllerDesktop-$version"
    $programs = if ($Mode -eq 'Signed') { 'build\signed-programs' } else { 'build\binaries' }
    $setup = if ($Mode -eq 'Signed') { 'build\signed-setup' } else { 'build\installer' }
    $check = Join-Path $PSScriptRoot 'Confirm-Binaries.ps1'
    if ($Stage -eq 'Programs') {
        if ($Mode -ne 'Unsigned') { throw 'Only unsigned compiler output can be staged here.' }
        New-Item 'build\binaries' -ItemType Directory -Force | Out-Null
        Copy-Item -LiteralPath 'build\SteamControllerDesktop.exe','build\PuckProbe.exe','build\MouseCheck.exe' -Destination 'build\binaries' -Force
        & $check -Kind Programs -Folder 'build\binaries' -Mode Unsigned
        return
    }

    & $check -Kind Programs -Folder $programs -Mode $Mode
    if ($Stage -eq 'Setup') {
        $compiler = if ($env:ISCC) { $env:ISCC } else { (Get-Command ISCC.exe).Source }
        New-Item 'build\installer' -ItemType Directory -Force | Out-Null
        & $compiler /Q "/DProgramDir=$programs" '/Obuild\installer' setup.iss
        if ($LASTEXITCODE) { throw 'Inno Setup compilation failed' }
        & $check -Kind Setup -Folder 'build\installer' -Mode Unsigned
        return
    }
    & $check -Kind Setup -Folder $setup -Mode $Mode
    # Explicit file list, with a new directory per run. Never archive the workspace.
    $files = [ordered]@{
        'SteamControllerDesktop.exe' = "$programs\SteamControllerDesktop.exe"
        'README_EN.txt' = 'README_EN.txt'
        'README_RU.txt' = 'README_RU.txt'
        'LICENSE.txt' = 'LICENSE'
        'docs/PRIVACY.md' = 'docs\PRIVACY.md'
        'docs/PRIVACY.ru.md' = 'docs\PRIVACY.ru.md'
        'licenses/SteamlessController-LICENSE.txt' = 'src\SteamlessController-LICENSE.txt'
        'licenses/ViGEm.txt' = 'src\vendor\ViGEm\LICENSE.txt'
        'tools/LocalCheck.cmd' = 'tools\LocalCheck.cmd'
        'tools/MouseCheck.exe' = "$programs\MouseCheck.exe"
        'tools/PuckProbe.exe' = "$programs\PuckProbe.exe"
    }
    $stageDir = Join-Path $PWD ('build\stage-' + [guid]::NewGuid().ToString('N'))
    $portable = Join-Path $stageDir 'portable'
    $out = Join-Path $PWD "build\dist\$Mode"
    New-Item -ItemType Directory -Force -Path $out,$portable | Out-Null
    $sums = foreach ($name in $files.Keys) {
        $path = Join-Path $portable $name
        New-Item -ItemType Directory -Force -Path (Split-Path $path) | Out-Null
        Copy-Item -LiteralPath $files[$name] -Destination $path
        (Get-FileHash $path).Hash.ToLowerInvariant() + '  ' + $name
    }
    Set-Content -LiteralPath "$portable\SHA256SUMS.txt" -Value $sums -Encoding ascii
    $archive = "$stageDir\$base-win64.zip"
    [IO.Compression.ZipFile]::CreateFromDirectory($portable,$archive)
    $expanded = Join-Path $stageDir 'verify'
    [IO.Compression.ZipFile]::ExtractToDirectory($archive,$expanded)
    foreach ($name in $files.Keys) {
        if ((Get-FileHash "$expanded\$name").Hash -ne (Get-FileHash $files[$name]).Hash) {
            throw "ZIP mismatch for $name"
        }
    }
    $outputs = @("$base-Setup.exe","$base-win64.zip")
    Copy-Item -LiteralPath "$setup\$base-Setup.exe",$archive -Destination $out -Force
    $checksums = foreach ($file in $outputs) {
        (Get-FileHash "$out\$file").Hash.ToLowerInvariant() + '  ' + $file
    }
    Set-Content -LiteralPath "$out\SHA256SUMS.txt" -Value $checksums -Encoding ascii
    $actual = @(Get-ChildItem -LiteralPath $out -Force -Name)
    if (Compare-Object ($outputs + 'SHA256SUMS.txt') $actual) { throw 'Unexpected distribution contents' }
    Write-Host "Verified $Mode distribution in build/dist/$Mode"
    $checksums
} finally {
    Pop-Location
}
