@echo off
setlocal
pushd "%~dp0" || exit /b 1
where.exe zig >nul 2>nul
if errorlevel 1 (
  echo Zig not found in PATH. Add Zig 0.14.1 to PATH or use the Windows release.
  popd
  exit /b 2
)
if not exist build mkdir build
if not exist build goto failed
cd src || goto failed
zig version || goto failed
set "CC=zig cc -target x86_64-windows-gnu -O2 -Wall -Wextra -Werror -s"
%CC% core.c test_core.c -o ..\build\test_core.exe || goto failed
%CC% core.c gamepad.c test_gamepad.c -o ..\build\test_gamepad.exe || goto failed
..\build\test_core.exe || goto failed
..\build\test_gamepad.exe || goto failed
zig rc /fo ..\build\pm.res resource.rc || goto failed
zig rc /d PROBE /fo ..\build\probe.res resource.rc || goto failed
zig rc /d MOUSECHECK /fo ..\build\mouse.res resource.rc || goto failed
%CC% -municode -Wl,--subsystem,windows -isystem vendor main.c reader.c core.c gamepad.c keys.c quick.c battery_icon.c updates.c xbus.c -lxinput1_4 ..\build\pm.res -o ..\build\SteamControllerDesktop.exe -lhid -lsetupapi -lgdi32 -luser32 -lshell32 -ladvapi32 -ldwmapi -lwinhttp -lpowrprof || goto failed
cd .. || goto failed
%CC% tools\PuckProbe.c src\core.c build\probe.res -o build\PuckProbe.exe -lsetupapi -lhid -lxinput1_4 -luser32 || goto failed
%CC% tools\MouseCheck.c build\mouse.res -o build\MouseCheck.exe -luser32 -lgdi32 || goto failed
echo Built and tested the portable mapping code. Live Windows tests are separate.
popd
exit /b 0
:failed
echo Build or test failed. Do not use partial output in build.
popd
exit /b 1
