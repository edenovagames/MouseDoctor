@echo off
rem usage: build.bat [output.exe]   Builds MouseDoctor.exe (needs Visual Studio 2022 or its Build Tools, with C++). Exit MouseDoctor from the tray first.
chcp 65001 >nul
call "%~dp0vcenv.bat" || exit /b 1
cd /d "%~dp0src"
set OUT=%~1
if "%OUT%"=="" set OUT=MouseDoctor.exe
if not exist obj mkdir obj
fxc /nologo /O3 /T vs_4_0 /E vs /Vn g_vsCode /Fh obj\scene_vs.h ui\scene.hlsl >nul || exit /b 1
fxc /nologo /O3 /T ps_4_0 /E ps /Vn g_psCode /Fh obj\scene_ps.h ui\scene.hlsl >nul || exit /b 1
rc /nologo /fo obj\app.res app.rc || exit /b 1
cl /nologo /utf-8 /std:c++17 /O2 /MT /EHsc /W4 /DUNICODE /D_UNICODE main.cpp obj\app.res /Fo:obj\ /Fe:..\%OUT% ^
  /link /SUBSYSTEM:WINDOWS user32.lib gdi32.lib shell32.lib advapi32.lib wtsapi32.lib d2d1.lib dwrite.lib dwmapi.lib d3d11.lib dcomp.lib shcore.lib ole32.lib delayimp.lib ^
  /DELAYLOAD:d2d1.dll /DELAYLOAD:dwrite.dll /DELAYLOAD:d3d11.dll /DELAYLOAD:dcomp.dll || exit /b 1
echo OK
