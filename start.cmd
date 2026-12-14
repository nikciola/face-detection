@echo off
setlocal
cd /d "%~dp0" || exit /b 1
if not exist build mkdir build
if not exist build exit /b 1

set "model=face_detection_yunet_2023mar.onnx"
call :download "%model%" "https://huggingface.co/opencv/face_detection_yunet/resolve/main/%model%" 8f2383e4dd3cfbb4553ea8718107fc0423210dc964f9f4280604804ed2552fa4
if errorlevel 1 exit /b 1
set "opencv=build\opencv\build"
set "runtime=%opencv%\x64\vc16"
if exist "%runtime%\lib\opencv_world4100.lib" if exist "%runtime%\bin\opencv_world4100.dll" goto checkBuild
call :download "opencv.exe" "https://github.com/opencv/opencv/releases/download/4.10.0/opencv-4.10.0-windows.exe" bff38466091c313dac21a0b73eea8278316a89c1d434c6f0b10697e087670168
if errorlevel 1 exit /b 1
echo Rozpakowywanie OpenCV...
start "" /wait "build\opencv.exe" -o"%CD%\build" -y
if errorlevel 1 exit /b 1

:checkBuild
set "exe=build\face_detection.exe"
set "source=src\main.cpp"
if not exist "%source%" (
    echo Brak src\main.cpp. Umiesc start.cmd w glownym folderze projektu.
    exit /b 1
)
if not exist "%exe%" goto compile
powershell.exe -NoProfile -Command "$ErrorActionPreference='Stop'; if ((Get-Item -LiteralPath $env:source).LastWriteTimeUtc -gt (Get-Item -LiteralPath $env:exe).LastWriteTimeUtc) { exit 2 }; exit 0"
if errorlevel 2 goto compile
if errorlevel 1 exit /b 1
echo Uruchamiam istniejacy plik EXE.
goto run

:compile
echo Kompiluje program...
if /i "%VSCMD_ARG_TGT_ARCH%"=="x64" goto sdk
set "vswhere=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%vswhere%" goto missingTools
"%vswhere%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath > build\vs-path.txt
set "vsPath="
set /p vsPath=<build\vs-path.txt
if not defined vsPath goto missingTools
call "%vsPath%\VC\Auxiliary\Build\vcvars64.bat" || exit /b 1

:sdk
set "kits=%ProgramFiles(x86)%\Windows Kits\10"
set "headers=%kits%\Include\10.0.26100.0"
set "libraries=%kits%\Lib\10.0.26100.0"
if exist "%headers%\ucrt\float.h" set "INCLUDE=%headers%\ucrt;%headers%\um;%headers%\shared;%headers%\winrt;%INCLUDE%"
if exist "%libraries%\ucrt\x64\ucrt.lib" set "LIB=%libraries%\ucrt\x64;%libraries%\um\x64;%LIB%"

cl /nologo /EHsc /std:c++17 /O2 /MD /utf-8 /I"%opencv%\include" src\main.cpp /Fobuild\main.obj /Febuild\face_detection_next.exe /link /LIBPATH:"%runtime%\lib" opencv_world4100.lib
if errorlevel 1 exit /b 1
move /y "build\face_detection_next.exe" "%exe%" >nul || exit /b 1

:run
set "PATH=%CD%\%runtime%\bin;%PATH%"
set "OPENCV_LOG_LEVEL=ERROR"
build\face_detection.exe %*
exit /b %errorlevel%

:download
set "target=build\%~1"
if exist "%target%" goto verify
echo Pobieranie %~1...
curl.exe -fL --retry 2 -o "%target%.part" "%~2" || exit /b 1
move /y "%target%.part" "%target%" >nul || exit /b 1
:verify
powershell.exe -NoProfile -Command "if ((Get-FileHash -LiteralPath $env:target -Algorithm SHA256 -ErrorAction Stop).Hash -ne '%~3') { exit 1 }"
if not errorlevel 1 exit /b 0
echo Blad sprawdzania SHA256. Sprawdz plik %target% i pobierz go ponownie.
exit /b 1

:missingTools
echo Zainstaluj Visual Studio Build Tools z obsluga C++ i Windows SDK.
exit /b 1
