@echo off
call "%~dp0..\tools\vcvars.cmd" >nul
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /O2 /EHsc /MT /utf-8 /Isdk\vicehook\inc /Isrc /Fobuild\carry68_test.obj /Febuild\carry68_test.exe build\carry68_test.cpp d3dcompiler.lib ole32.lib
if errorlevel 1 exit /b 1
build\carry68_test.exe
