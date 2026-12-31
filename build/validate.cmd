@echo off
call "%~dp0..\tools\vcvars.cmd" >nul
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /EHsc /MT /utf-8 /Isdk\vicehook\inc /Isrc /Fobuild\validate.obj /Febuild\validate.exe build\validate.cpp d3dcompiler.lib ole32.lib
if errorlevel 1 exit /b 1
build\validate.exe
