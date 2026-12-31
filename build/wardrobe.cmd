@echo off
call "%~dp0..\tools\vcvars.cmd" >nul
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /EHsc /MT /utf-8 /LD /O2 /Fobuild\AegisWardrobe.obj build\AegisWardrobe.cpp /link /OUT:build\AegisWardrobe.asi
