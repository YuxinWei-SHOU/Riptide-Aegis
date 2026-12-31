@echo off
call "%~dp0..\tools\vcvars.cmd" >nul
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /O2 /EHsc /MT /utf-8 /Isdk\vicehook\inc /Isrc /Fobuild\impact62.obj /Febuild\impact62.exe build\impact62.cpp d3dcompiler.lib ole32.lib
if errorlevel 1 exit /b 1
build\impact62.exe
