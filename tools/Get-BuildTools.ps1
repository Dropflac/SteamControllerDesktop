#requires -Version 7.0
# Run in pwsh after checkout. The hosted runner discards these files after the job.
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
if (!$IsWindows -or $env:GITHUB_ACTIONS -ne 'true' -or
    $env:RUNNER_ENVIRONMENT -ne 'github-hosted' -or $env:RUNNER_ARCH -ne 'X64' -or
    !$env:RUNNER_TEMP -or !$env:GITHUB_ENV -or !$env:GITHUB_PATH) {
    throw 'This bootstrap is only for GitHub-hosted Windows x64 jobs. See src/BUILD.txt for local builds.'
}

function Assert-ToolHash([string]$Path, [string]$Expected) {
    $actual = (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash
    if ($actual -ne $Expected) {
        throw "SHA-256 mismatch for $Path. Expected $Expected, received $actual."
    }
}

$root = Join-Path $env:RUNNER_TEMP ('scd-tools-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $root | Out-Null
$zigZip = Join-Path $root 'zig.zip'
$innoExe = Join-Path $root 'innosetup-6.7.4.exe'
$zigDir = Join-Path $root 'zig-x86_64-windows-0.14.1'
$innoDir = Join-Path $root 'inno'

# The checksums come from ziglang.org/download/index.json and the asset digest
# at api.github.com/repos/jrsoftware/issrc/releases/tags/is-6_7_4.
$download = @{ MaximumRetryCount = 2; RetryIntervalSec = 5; TimeoutSec = 180 }
Invoke-WebRequest @download -OutFile $zigZip -Uri 'https://ziglang.org/download/0.14.1/zig-x86_64-windows-0.14.1.zip'
Assert-ToolHash $zigZip '554f5378228923ffd558eac35e21af020c73789d87afeabf4bfd16f2e6feed2c'
Invoke-WebRequest @download -OutFile $innoExe -Uri 'https://github.com/jrsoftware/issrc/releases/download/is-6_7_4/innosetup-6.7.4.exe'
Assert-ToolHash $innoExe 'a549929319f9120716677c685535ca4671e4b937b5fdc87e2585f32d8eb30e8c'

[IO.Compression.ZipFile]::ExtractToDirectory($zigZip, $root)
# Inno's own portable mode skips file associations, shortcuts and uninstall registration.
$arguments = @('/PORTABLE=1', '/CURRENTUSER', '/VERYSILENT', '/SUPPRESSMSGBOXES',
               '/NORESTART', '/SP-', '/NOICONS', ('/DIR="' + $innoDir + '"'))
$setup = Start-Process -FilePath $innoExe -WorkingDirectory $root -ArgumentList $arguments -WindowStyle Hidden -Wait -PassThru
if ($setup.ExitCode -ne 0) { throw "Inno Setup extraction failed with exit code $($setup.ExitCode)." }
$zig = Join-Path $zigDir 'zig.exe'
$iscc = Join-Path $innoDir 'ISCC.exe'
Assert-ToolHash $zig '1ddf230367e07738c4a769eae66c1db7469e37bd520e81c86356453d0db2b9fd'
Assert-ToolHash $iscc 'f02fa0e5f237b47d7ed1edae9b991866ec94fe02af61eb6a73e94f92fe8e0604'

# Expose only to this PowerShell process and subsequent steps of this job.
$env:PATH = "$zigDir;$innoDir;$env:PATH"
$env:ISCC = $iscc
Add-Content -LiteralPath $env:GITHUB_PATH -Value @($zigDir, $innoDir) -Encoding utf8
Add-Content -LiteralPath $env:GITHUB_ENV -Value "ISCC=$iscc" -Encoding utf8
Write-Host 'Verified Zig 0.14.1 and Inno Setup 6.7.4.'
