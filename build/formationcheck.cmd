@echo off
call "%~dp0..\tools\vcvars.cmd" >nul
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /O2 /EHa /MT /utf-8 /Isdk\vicehook\inc /Isrc /Fobuild\formationcheck.obj /Febuild\formationcheck.exe build\formationcheck.cpp d3dcompiler.lib ole32.lib
if errorlevel 1 exit /b 1
build\formationcheck.exe

