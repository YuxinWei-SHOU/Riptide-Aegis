@echo off
call "%~dp0..\tools\vcvars.cmd" >nul
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /O2 /EHsc /MT /utf-8 /Isdk\vicehook\inc /Isrc /Fobuild\motion62.obj /Febuild\motion62.exe build\motion62.cpp d3dcompiler.lib ole32.lib
if errorlevel 1 exit /b 1
build\motion62.exe
