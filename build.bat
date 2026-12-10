@echo off
rem RealRTS build (MSVC + Ninja).
rem Usage: build.bat [Release^|Debug] [nogdext]
setlocal EnableDelayedExpansion
set CONFIG=%~1
if "%CONFIG%"=="" set CONFIG=Release
set GDEXT=ON
if /i "%~2"=="nogdext" set GDEXT=OFF
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
for /f "usebackq tokens=*" %%i in (`"!VSWHERE!" -latest -products * -property installationPath`) do set "VSROOT=%%i"
if not defined VSROOT (
    echo Visual Studio not found
    exit /b 1
)
call "!VSROOT!\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
set "PATH=!VSROOT!\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin;!VSROOT!\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja;!PATH!"
cmake -S "%~dp0." -B "%~dp0build" -G Ninja -DCMAKE_BUILD_TYPE=%CONFIG% -DREALRTS_BUILD_GDEXTENSION=%GDEXT%
if errorlevel 1 exit /b 1
cmake --build "%~dp0build"
if errorlevel 1 exit /b 1
endlocal
