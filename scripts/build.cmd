@echo off
setlocal
if "%1"=="" (set PRESET=dev) else (set PRESET=%1)
set EXTRA=
if not "%2"=="" (set EXTRA=-DFUI_RENDER_BACKEND=%2)

rem Locate Visual Studio (any edition/version with MSVC) via vswhere, then fall back to common paths.
set "VCVARS="
for /f "usebackq tokens=*" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSDIR=%%i"
if defined VSDIR if exist "%VSDIR%\VC\Auxiliary\Build\vcvars64.bat" set "VCVARS=%VSDIR%\VC\Auxiliary\Build\vcvars64.bat"
if not defined VCVARS if exist "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" set "VCVARS=C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat"
if not defined VCVARS if exist "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" set "VCVARS=C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat"
if not defined VCVARS (
    echo [build.cmd] MSVC vcvars64.bat not found. Install Visual Studio with the C++ workload.
    exit /b 1
)
call "%VCVARS%" >nul 2>nul

cmake --preset %PRESET% %EXTRA%
if errorlevel 1 exit /b 1
cmake --build --preset %PRESET%
if errorlevel 1 exit /b 1
ctest --preset %PRESET% --output-on-failure
exit /b %errorlevel%
