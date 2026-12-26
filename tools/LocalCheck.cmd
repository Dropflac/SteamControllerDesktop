@echo off
setlocal
pushd "%~dp0.." || exit /b 1
set "probe=tools\PuckProbe.exe"
if exist "build\PuckProbe.exe" set "probe=build\PuckProbe.exe"
if not exist "%probe%" (
    echo PuckProbe.exe is missing. Run build.cmd or extract the complete ZIP first.
    pause
    popd
    exit /b 2
)
if not exist runs mkdir runs
if not exist runs goto fail
set "report=runs\local-%RANDOM%-%RANDOM%.txt"
if exist "%report%" goto fail
echo Reading controller data for 15 seconds. No keys or mouse clicks needed.
echo Move the sticks and touchpads. Keep the computer on the desktop.
"%probe%" 15 --xinput > "%report%" 2>&1
set "result=%ERRORLEVEL%"
type "%report%"
echo Result %result% saved in %report%
pause
popd
exit /b %result%
:fail
echo Could not prepare a new report.
pause
popd
exit /b 1
