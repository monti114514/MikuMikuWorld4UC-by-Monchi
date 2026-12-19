@echo off
setlocal
rem Build the standalone CPU tests with assertions enabled, independently of the app.
if /i not "%VSCMD_ARG_TGT_ARCH%"=="x64" (
  call :setup_msvc || exit /b 1
)
pushd "%~dp0.." || exit /b 1
call :build_and_test
set "result=%errorlevel%"
popd
exit /b %result%

:setup_msvc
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

:build_and_test
if not exist x64\tests mkdir x64\tests || exit /b 1
pushd MikuMikuWorld || exit /b 1
rc /nologo /fo ..\x64\tests\language.res MikuMikuWorld.rc
set "result=%errorlevel%"
popd
if not "%result%"=="0" exit /b 1

cd x64\tests || exit /b 1
set "src=..\..\MikuMikuWorld"
set "dep=..\..\Depends"
set "score=%src%\Score\Serialization"
set "context=%src%\ScoreEditor\Context"
set "preview=%src%\ScorePreview"
cl /nologo /c /std:c++17 /utf-8 /permissive- /MD /O2 /Gy /EHsc /MP4 /UNDEBUG ^
  /D_CRT_SECURE_NO_WARNINGS /D_ENABLE_EXTENDED_ALIGNED_STORAGE ^
  /I%src% /I%src%\ScoreEditor /I%context% /I%src%\ScoreEditor\Timeline /I%src%\ScoreEditor\Windows ^
  /I%preview% /I%preview%\Effects /I%dep% /I%dep%\DirectXMath-master /I%dep%\glad\include ^
  /I%dep%\GLFW\include /I%dep%\stb_image /I%dep%\miniaudio /I%dep%\json /I%dep%\stb_vorbis ^
  /I%dep%\openssl\include /I%dep%\zlib\include ^
  %src%\BinaryReader.cpp %src%\BinaryWriter.cpp %src%\IO.cpp %src%\File.cpp ^
  %src%\Language.cpp %src%\Localization.cpp %src%\MathUtils.cpp %src%\Tempo.cpp ^
  %src%\Score.cpp %src%\Note.cpp %context%\HistoryManager.cpp %src%\Audio\AudioTrack\AudioTrackUtils.cpp ^
  %preview%\PreviewData.cpp %preview%\PreviewEngine.cpp %src%\Rendering\Sprite.cpp ^
  %src%\NoteSkin.cpp %src%\Rendering\Texture.cpp %src%\Rendering\Framebuffer.cpp ^
  %dep%\glad\src\glad.c ..\..\tests\ResourceTests.cpp ^
  %score%\ScoreSerializer.cpp %score%\NativeScoreSerializer.cpp %score%\SusSerializer.cpp %score%\SusExporter.cpp ^
  %score%\SusParser.cpp %score%\Sonolus.cpp %score%\SonolusSerializer.cpp %score%\UscSerializer.cpp ^
  %score%\PySekaiExport.cpp %score%\PySekaiImport.cpp ^
  %src%\ApplicationConfiguration.cpp %src%\InputBinding.cpp %src%\NotesPreset.cpp %src%\jsonIO.cpp ^
  %context%\PasteData.cpp ..\..\tests\StorageTests.cpp ^
  %src%\Audio\Sound.cpp %src%\Audio\AudioTrack\AudioTrackRender.cpp %dep%\stb_vorbis\stb_vorbis.c ^
  %src%\Audio\AudioTrack\AudioTrackExport.cpp ..\..\tests\AudioTests.cpp ^
  ..\..\tests\HistoryTests.cpp ..\..\tests\LocalizationTests.cpp ..\..\tests\LassoTests.cpp ^
  ..\..\tests\PreviewTimingTests.cpp ..\..\tests\ScoreRoundTripTests.cpp
if not "%errorlevel%"=="0" exit /b 1

set "model=Tempo.obj Score.obj Note.obj MathUtils.obj"
set "io=IO.obj File.obj Language.obj Localization.obj language.res %dep%\zlib\lib\zlibstatic.lib user32.lib ole32.lib comdlg32.lib"
call :run LassoTests || exit /b 1
call :run HistoryTests %model% HistoryManager.obj AudioTrackUtils.obj || exit /b 1
call :run AudioTests %model% %io% Sound.obj AudioTrackRender.obj AudioTrackExport.obj stb_vorbis.obj || exit /b 1
call :run LocalizationTests %io% || exit /b 1
call :run ResourceTests %io% NoteSkin.obj Texture.obj Framebuffer.obj Sprite.obj glad.obj || exit /b 1
call :run StorageTests %model% %io% ApplicationConfiguration.obj InputBinding.obj NotesPreset.obj jsonIO.obj PasteData.obj || exit /b 1
call :run PreviewTimingTests %model% PreviewData.obj PreviewEngine.obj Sprite.obj || exit /b 1
call :run ScoreRoundTripTests %model% %io% BinaryReader.obj BinaryWriter.obj ScoreSerializer.obj NativeScoreSerializer.obj SusSerializer.obj SusExporter.obj SusParser.obj Sonolus.obj SonolusSerializer.obj PySekaiExport.obj PySekaiImport.obj UscSerializer.obj || exit /b 1
exit /b 0

:run
link /nologo /opt:ref /out:%1.exe %*
if not "%errorlevel%"=="0" exit /b 1
.\%1.exe
if not "%errorlevel%"=="0" exit /b 1
echo PASS %1
exit /b 0
