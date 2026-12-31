@echo off
call "%~dp0..\tools\vcvars.cmd" >nul
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /O2 /EHsc /MT /utf-8 /Isdk\vicehook\inc /Isrc /Fobuild\wave66.obj /Febuild\wave66.exe build\wave66.cpp d3dcompiler.lib ole32.lib
if errorlevel 1 exit /b 1
build\wave66.exe
