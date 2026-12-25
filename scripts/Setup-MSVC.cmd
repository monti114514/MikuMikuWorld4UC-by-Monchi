@echo off
rem Called inside the caller's setlocal so the toolchain is available until it exits.
if /i "%VSCMD_ARG_TGT_ARCH%"=="x64" exit /b 0
set "vswhere=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%vswhere%" goto :missing_msvc
set "installation="
for /f "usebackq tokens=*" %%i in (`"%vswhere%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "installation=%%i"
if not defined installation goto :missing_msvc
call "%installation%\Common7\Tools\VsDevCmd.bat" -no_logo -arch=x64 -host_arch=x64
exit /b %errorlevel%

:missing_msvc
echo Install Visual Studio C++ x64 tools and a Windows SDK or run from an x64 Native Tools prompt.
exit /b 1
