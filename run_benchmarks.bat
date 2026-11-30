@echo off
rem ============================================================================
rem  run_benchmarks.bat - build and run the xtd benchmarks (Windows)
rem
rem  Usage:
rem    run_benchmarks.bat --all                      run every benchmark
rem    run_benchmarks.bat --lib=channels             run one benchmark
rem    run_benchmarks.bat --lib=channels,pipelines   run several benchmarks
rem
rem  Options:
rem    --help       show this help
rem
rem  Steps:
rem    1. configures and builds the "windows-benchmark" preset (MSVC, Release)
rem       with the CMake bundled with Visual Studio 2026
rem    2. runs the selected benchmarks, one at a time
rem    3. writes the results to benchmarks\results\windows\<name>.md
rem
rem  The script never commits or pushes; review and commit the results yourself.
rem ============================================================================
setlocal EnableExtensions EnableDelayedExpansion

set "ROOT=%~dp0"
set "PRESET=windows-benchmark"
set "RESULTS_DIR=benchmarks\results\windows"

set "RUN_ALL=0"
set "IN_LIB=0"
set "LIBS="

if "%~1"=="" goto usage_error

rem --- Arguments --------------------------------------------------------------
rem cmd splits "--lib=a,b" into the tokens "--lib", "a" and "b".
:parse_args
if "%~1"=="" goto args_done
set "ARG=%~1"
if /I "!ARG!"=="--all"  ( set "RUN_ALL=1" & set "IN_LIB=0" & shift & goto parse_args )
if /I "!ARG!"=="--lib"  ( set "IN_LIB=1" & shift & goto parse_args )
if /I "!ARG!"=="--help" goto usage
if /I "!ARG!"=="-h"     goto usage
if "!ARG:~0,2!"=="--" (
    echo Unknown option: !ARG!
    goto usage_error
)
if "!IN_LIB!"=="1" (
    set "LIBS=!LIBS! !ARG!"
    shift
    goto parse_args
)
echo Unknown argument: !ARG!
goto usage_error
:args_done

if "%RUN_ALL%"=="1" if defined LIBS (
    echo [ERROR] use either --all or --lib=..., not both
    goto fail
)
if "%RUN_ALL%"=="0" if not defined LIBS (
    echo [ERROR] nothing to run: pass --all or --lib=^<name^>[,^<name^>...]
    goto fail
)

cd /d "%ROOT%" || goto fail

rem --- Validate benchmark names -------------------------------------------------
set "AVAILABLE="
for %%f in ("benchmarks\*.cpp") do set "AVAILABLE=!AVAILABLE! %%~nf"

set "BUILD_TARGETS="
set "RUN_TARGETS="
set "SELECTION="
if "%RUN_ALL%"=="1" (
    set "RUN_TARGETS=run_benchmarks"
    set "SELECTION=all"
) else (
    for %%l in (!LIBS!) do (
        if not exist "benchmarks\%%l.cpp" (
            echo [ERROR] unknown benchmark '%%l'. Available:!AVAILABLE!
            goto fail
        )
        set "BUILD_TARGETS=!BUILD_TARGETS! xtd_bench_%%l"
        set "RUN_TARGETS=!RUN_TARGETS! run_benchmark_%%l"
        if defined SELECTION (set "SELECTION=!SELECTION!,%%l") else (set "SELECTION=%%l")
    )
)

rem --- Locate the CMake bundled with Visual Studio 2026 ------------------------------
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" (
    echo [ERROR] vswhere.exe not found. Is Visual Studio 2026 installed?
    goto fail
)
set "VS_PATH="
for /f "usebackq tokens=* delims=" %%i in (`"%VSWHERE%" -version [18.0^,19.0^) -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -latest -property installationPath`) do set "VS_PATH=%%i"
if not defined VS_PATH (
    echo [ERROR] Visual Studio 2026 with the C++ workload was not found.
    goto fail
)
set "CMAKE_EXE=%VS_PATH%\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
if not exist "%CMAKE_EXE%" (
    echo [ERROR] The CMake bundled with Visual Studio was not found.
    echo         Enable "C++ CMake tools for Windows" in the Visual Studio Installer.
    goto fail
)

echo Preset     : %PRESET%
echo Benchmarks : %SELECTION%
echo CMake      : %CMAKE_EXE%
echo.

rem --- Build ------------------------------------------------------------------------------
"%CMAKE_EXE%" --preset %PRESET% || goto fail

rem Compile in parallel first...
if "%RUN_ALL%"=="1" (
    "%CMAKE_EXE%" --build --preset %PRESET% --parallel || goto fail
) else (
    "%CMAKE_EXE%" --build --preset %PRESET% --parallel --target !BUILD_TARGETS! || goto fail
)

rem --- Run --------------------------------------------------------------------------------
rem ...then run, one benchmark at a time.
for %%t in (%RUN_TARGETS%) do (
    "%CMAKE_EXE%" --build --preset %PRESET% --target %%t || goto fail
)

echo.
echo Results: %ROOT%%RESULTS_DIR%
endlocal & exit /b 0

:usage
for /f "usebackq tokens=* delims=" %%u in (`findstr /b /c:"rem  " "%~f0"`) do (
    set "U=%%u"
    if "!U:~5,6!"=="Steps:" goto usage_end
    echo(!U:~5!
)
:usage_end
endlocal & exit /b 0

:usage_error
echo Usage: %~nx0 --all ^| --lib=^<name^>[,^<name^>...]
endlocal & exit /b 2

:fail
echo.
if not defined XTD_NO_PAUSE pause
endlocal & exit /b 1
