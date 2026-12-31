@echo off
call "%~dp0..\tools\vcvars.cmd" >nul
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /EHsc /MT /utf-8 /Isdk\vicehook\inc /Isrc /Fobuild\cloud62.obj /Febuild\cloud62.exe build\cloud62.cpp d3dcompiler.lib d3d11.lib
if errorlevel 1 exit /b 1
build\cloud62.exe

