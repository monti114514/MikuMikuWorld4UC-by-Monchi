@echo off
setlocal
set "config=Release"
set "review=false"
set "output=x64\Release"
if not "%~2"=="" goto :usage
if "%~1"=="" goto :build
if /i "%~1"=="Release" goto :build
if /i "%~1"=="Debug" (
  set "config=Debug"
  set "output=x64\Debug"
  goto :build
)
if /i "%~1"=="Review" (
  set "review=true"
  set "output=x64\ui-review\Release"
  goto :build
)
:usage
echo Usage: Build.cmd [Release^|Debug^|Review]
exit /b 2

:build
call "%~dp0Setup-MSVC.cmd" || exit /b 1
pushd "%~dp0.." || exit /b 1
msbuild MikuMikuWorld.sln /nologo /m /v:minimal /p:Configuration=%config% /p:Platform=x64 /p:UIReview=%review%
set "result=%errorlevel%"
if "%result%"=="0" echo Built "%CD%\%output%\MikuMikuWorld.exe"
popd
exit /b %result%
