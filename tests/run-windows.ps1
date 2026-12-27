# Offline reader and ViGEmBus tests with Zig 0.14.1. No HID or driver calls.
$ErrorActionPreference = 'Stop'
Push-Location (Join-Path $PSScriptRoot '..')
try {
    New-Item -ItemType Directory -Force build | Out-Null
    # Match the three blocks used by tests/run.sh.
    $copy = $false
    $starts = $ends = 0
    $source = foreach ($line in Get-Content src/reader.c -Encoding UTF8) {
        if ($line -match '^#define MAX_SLOTS |^static bool send_mouse\(|^static bool suppress\(') {
            $copy = $true
            $starts++
        }
        if ($line -match '^static SRWLOCK |^static void close_all\(|^static DWORD WINAPI run_reader\(') {
            $copy = $false
            $ends++
        }
        if ($copy) { $line }
    }
    if ($starts -ne 3 -or $ends -ne 3 -or $copy) { throw 'Check reader.c block boundaries' }
    $source | Set-Content build/reader.inc -Encoding UTF8

    # These suites rely on assert(), including calls inside the assertions.
    $flags = @('-target','x86_64-windows-gnu','-std=c11','-O2','-UNDEBUG','-Wall','-Wextra','-Werror','-Isrc')
    zig cc @flags tests/test_ui_language.c -o build/test_ui_language.exe
    if ($LASTEXITCODE) { throw 'UI language test build failed' }
    .\build\test_ui_language.exe
    if ($LASTEXITCODE) { throw 'UI language test failed' }

    zig cc @flags tests/test_status.c -o build/test_status.exe
    if ($LASTEXITCODE) { throw 'Status test build failed' }
    .\build\test_status.exe
    if ($LASTEXITCODE) { throw 'Status test failed' }
    zig cc @flags tests/test_quick.c src/quick.c -o build/test_quick.exe
    if ($LASTEXITCODE) { throw 'Quick menu test build failed' }
    .\build\test_quick.exe
    if ($LASTEXITCODE) { throw 'Quick menu test failed' }
    zig cc @flags tests/test_updates.c -o build/test_updates.exe -lwinhttp
    if ($LASTEXITCODE) { throw 'Update test build failed' }
    .\build\test_updates.exe
    if ($LASTEXITCODE) { throw 'Update test failed' }

    zig cc @flags -Itests/reader -Ibuild tests/reader/test.c src/core.c src/gamepad.c src/keys.c src/quick.c -o build/test_reader.exe
    if ($LASTEXITCODE) { throw 'Reader build failed' }
    .\build\test_reader.exe
    if ($LASTEXITCODE) { throw 'Reader test failed' }

    # Give the stubs distinct link names so kernel32 cannot supply them.
    $mockApi = foreach ($line in Get-Content tests/xcheck/windows.h) {
        if ($line -match '^\w+ (\w+)\(') { '-D' + $Matches[1] + '=mock_' + $Matches[1] }
    }
    zig cc @flags @mockApi -Wno-unknown-pragmas -Wno-pragma-pack -Itests/xcheck -Isrc/vendor tests/xcheck/test.c src/xbus.c -o build/test_xcheck.exe
    if ($LASTEXITCODE) { throw 'XBus build failed' }
    .\build\test_xcheck.exe
    if ($LASTEXITCODE) { throw 'XBus test failed' }

    zig cc @flags tests/test_probe.c src/core.c -o build/test_probe.exe -lsetupapi -lhid -lxinput1_4 -luser32
    if ($LASTEXITCODE) { throw 'Probe test build failed' }
    .\build\test_probe.exe
    if ($LASTEXITCODE -or !(Select-String -Path build/test_probe.txt -SimpleMatch 'HID[0] samples=1')) {
        throw 'Missing active HID sample'
    }
    .\tests\verify_probe.ps1 build/test_probe.txt
} finally {
    Pop-Location
}
