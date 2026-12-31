@echo off
call "%~dp0..\tools\vcvars.cmd" >nul
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /EHa /O2 /MT /W3 /utf-8 /LD native\source\framework\CompanionParts.cpp /Fobuild\CompanionParts.obj /link /OUT:native\plugins\CompanionParts.asi /IMPLIB:build\CompanionParts.lib
