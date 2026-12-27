@echo off
rem usage: build_setup.bat   Builds the app fresh and packs it into dist\MouseDoctor-Setup.exe
chcp 65001 >nul
cd /d "%~dp0"
if not exist src\obj mkdir src\obj
if not exist dist mkdir dist
call "%~dp0build.bat" src\obj\payload.exe || exit /b 1
cd /d "%~dp0src"
rc /nologo /fo obj\setup.res setup\setup.rc || exit /b 1
cl /nologo /utf-8 /std:c++17 /O2 /MT /EHsc /W4 /DUNICODE /D_UNICODE setup\setup.cpp obj\setup.res /Fo:obj\ /Fe:..\dist\MouseDoctor-Setup.exe ^
  /link /SUBSYSTEM:WINDOWS /DEPENDENTLOADFLAG:0x800 user32.lib gdi32.lib shell32.lib advapi32.lib ole32.lib uuid.lib d2d1.lib dwrite.lib dwmapi.lib delayimp.lib /DELAYLOAD:d2d1.dll /DELAYLOAD:dwrite.dll /DELAYLOAD:dwmapi.dll || exit /b 1
echo SETUP OK
