@echo off
rem Finds Visual Studio 2022 (any edition, or Build Tools) and sets up its x64 C++ compiler. Called by the build scripts.
if defined VCToolsInstallDir if /i "%VSCMD_ARG_TGT_ARCH%"=="x64" exit /b 0
setlocal
set "PATH=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer;%PATH%"
set "VSDIR="
for /f "usebackq delims=" %%i in (`vswhere -latest -products * -version "[17.0,18.0)" -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSDIR=%%i"
if not defined VSDIR echo Visual Studio 2022 with C++ was not found.& exit /b 1
endlocal & call "%VSDIR%\VC\Auxiliary\Build\vcvars64.bat" >nul 2>nul
