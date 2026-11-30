@echo off
rem ============================================================================
rem  generate-vs2026.bat
rem
rem  Regenerates the Visual Studio 2026 solution from scratch:
rem    1. deletes build\windows-vs2026
rem    2. generates build\windows-vs2026\xtd.slnx with the CMake bundled
rem       with Visual Studio (no separate CMake installation is required)
rem
rem  Close the solution in Visual Studio before running this script.
rem ============================================================================
setlocal EnableExtensions

set "ROOT=%~dp0"
set "PRESET=windows-vs2026"
set "BUILD_DIR=%ROOT%build\%PRESET%"
set "SOLUTION=%BUILD_DIR%\xtd.slnx"

if /I "%~1"=="--help" goto usage
if /I "%~1"=="-h" goto usage
if not "%~1"=="" (
    echo Unknown option: %~1
    goto usage_error
)

rem --- Locate Visual Studio 2026 (major version 18) with vswhere --------------
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" (
    echo [ERROR] vswhere.exe not found. Is Visual Studio 2026 installed?
    echo         Expected: "%VSWHERE%"
    goto fail
)

set "VS_PATH="
for /f "usebackq tokens=* delims=" %%i in (`"%VSWHERE%" -version [18.0^,19.0^) -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -latest -property installationPath`) do set "VS_PATH=%%i"

if not defined VS_PATH (
    echo [ERROR] Visual Studio 2026 with the C++ workload was not found.
    echo         Install "Desktop development with C++" in the Visual Studio Installer.
    goto fail
)

rem --- Locate the CMake bundled with Visual Studio -----------------------------
set "CMAKE_EXE=%VS_PATH%\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
if not exist "%CMAKE_EXE%" (
    echo [ERROR] The CMake bundled with Visual Studio was not found:
    echo         "%CMAKE_EXE%"
    echo         Enable "C++ CMake tools for Windows" in the Visual Studio Installer.
    goto fail
)

echo Visual Studio : %VS_PATH%
echo CMake         : %CMAKE_EXE%
echo Preset        : %PRESET%
echo.

rem --- Clean ------------------------------------------------------------------
rem The folder is renamed first: the rename fails atomically when Visual Studio
rem still has files open in it, so the solution is never left half-deleted.
if exist "%BUILD_DIR%" (
    echo Removing "%BUILD_DIR%" ...
    set "TRASH_NAME=%PRESET%.delete-%RANDOM%%RANDOM%"
    call :remove_build_dir || goto fail
    echo.
)

rem --- Generate -----------------------------------------------------------------
pushd "%ROOT%" || goto fail
"%CMAKE_EXE%" --preset %PRESET%
set "RESULT=%ERRORLEVEL%"
popd

if not "%RESULT%"=="0" (
    echo.
    echo [ERROR] CMake configuration failed ^(exit code %RESULT%^).
    goto fail
)

if not exist "%SOLUTION%" (
    echo [ERROR] Solution not generated: "%SOLUTION%"
    goto fail
)

for %%f in ("%SOLUTION%") do set "SOLUTION_FULL=%%~ff"
echo.
echo ===============================================================================
echo  Solution generated successfully:
echo.
echo    %SOLUTION_FULL%
echo ===============================================================================
endlocal & exit /b 0

:remove_build_dir
ren "%BUILD_DIR%" "%TRASH_NAME%" 2>nul
if errorlevel 1 (
    echo [ERROR] "%BUILD_DIR%" is in use.
    echo         Close the solution in Visual Studio and run the script again.
    exit /b 1
)
rmdir /s /q "%ROOT%build\%TRASH_NAME%"
if exist "%ROOT%build\%TRASH_NAME%" (
    echo [WARNING] Could not fully delete "%ROOT%build\%TRASH_NAME%"; remove it manually.
)
exit /b 0

:usage
echo Usage: %~nx0
echo   Deletes build\%PRESET% and regenerates build\%PRESET%\xtd.slnx.
echo   Close the solution in Visual Studio first.
endlocal & exit /b 0

:usage_error
echo Usage: %~nx0
endlocal & exit /b 2

:fail
echo.
if not defined XTD_NO_PAUSE pause
endlocal & exit /b 1
