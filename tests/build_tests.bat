@echo off
rem usage: build_tests.bat unit replay simulate
call "%~dp0..\vcenv.bat" || exit /b 1
cd /d "%~dp0"
if not exist obj mkdir obj
for %%f in (%*) do cl /nologo /utf-8 /std:c++17 /O2 /EHsc /W3 /D_CRT_SECURE_NO_WARNINGS %%f.cpp /Fo:obj\ /Fe:obj\%%f.exe || exit /b 1
