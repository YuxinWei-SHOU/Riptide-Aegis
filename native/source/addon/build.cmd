@echo off
rem Needs Visual Studio 2022 with "Desktop development with C++". Run it from the x64 Native Tools prompt.
if not exist out mkdir out
cl /nologo /std:c++17 /EHa /O2 /MT /W3 /utf-8 /LD ModdedCharacters.cpp /Fo:out\ /Fe:out\ModdedCharacters.asi
