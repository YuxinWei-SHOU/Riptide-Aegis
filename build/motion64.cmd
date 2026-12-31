@echo off
call "%~dp0..\tools\vcvars.cmd" >nul
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /O2 /EHsc /MT /utf-8 /Isdk\vicehook\inc /Isrc /Fobuild\motion64.obj /Febuild\motion64.exe build\motion64.cpp d3dcompiler.lib ole32.lib
if errorlevel 1 exit /b 1
build\motion64.exe
