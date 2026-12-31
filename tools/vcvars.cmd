@echo off
where cl >nul 2>&1
if not errorlevel 1 exit /b 0
set "AEGIS_VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%AEGIS_VSWHERE%" goto missing
for /f "usebackq delims=" %%I in (`"%AEGIS_VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do call "%%I\VC\Auxiliary\Build\vcvars64.bat"
where cl >nul 2>&1
if not errorlevel 1 exit /b 0
:missing
echo Open an x64 Visual Studio developer command prompt or install Desktop development with C++.
exit /b 1
