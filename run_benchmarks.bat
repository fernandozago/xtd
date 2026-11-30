@echo off
rem ============================================================================
rem  run_benchmarks.bat - build, run and publish the xtd benchmarks (Windows)
rem
rem  Usage:
rem    run_benchmarks.bat --all                      run every benchmark
rem    run_benchmarks.bat --lib=channels             run one benchmark
rem    run_benchmarks.bat --lib=channels,pipelines   run several benchmarks
rem
rem  Options:
rem    --no-push    commit the results but do not push them
rem    --help       show this help
rem
rem  Steps:
rem    1. refuses to run when the working tree has changes outside
rem       benchmarks\results\windows\ (only benchmark results are committed)
rem    2. configures and builds the "windows-benchmark" preset (MSVC, Release)
rem       with the CMake bundled with Visual Studio 2026
rem    3. runs the selected benchmarks; results go to benchmarks\results\windows\
rem    4. commits the results and pushes them to the current branch's remote
rem ============================================================================
setlocal EnableExtensions EnableDelayedExpansion

set "ROOT=%~dp0"
set "PRESET=windows-benchmark"
set "PLATFORM=windows"
set "RESULTS_DIR=benchmarks/results/%PLATFORM%"

set "RUN_ALL=0"
set "IN_LIB=0"
set "LIBS="
set "PUSH=1"

if "%~1"=="" goto usage_error

rem --- Arguments --------------------------------------------------------------
rem cmd splits "--lib=a,b" into the tokens "--lib", "a" and "b".
:parse_args
if "%~1"=="" goto args_done
set "ARG=%~1"
if /I "!ARG!"=="--all"     ( set "RUN_ALL=1" & set "IN_LIB=0" & shift & goto parse_args )
if /I "!ARG!"=="--lib"     ( set "IN_LIB=1" & shift & goto parse_args )
if /I "!ARG!"=="--no-push" ( set "PUSH=0" & set "IN_LIB=0" & shift & goto parse_args )
if /I "!ARG!"=="--help"    goto usage
if /I "!ARG!"=="-h"        goto usage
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
        if defined SELECTION (set "SELECTION=!SELECTION!, %%l") else (set "SELECTION=%%l")
    )
)

rem --- Tools ----------------------------------------------------------------------
where git >nul 2>nul || (
    echo [ERROR] git not found in PATH. Install Git for Windows.
    goto fail
)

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

rem --- Repository state -----------------------------------------------------------------
set "BRANCH="
for /f "usebackq tokens=* delims=" %%b in (`git rev-parse --abbrev-ref HEAD`) do set "BRANCH=%%b"
if "%BRANCH%"=="HEAD" (
    echo [ERROR] detached HEAD: check out a branch first.
    goto fail
)

set "OTHER_CHANGES=0"
for /f "usebackq tokens=* delims=" %%s in (`git status --porcelain --untracked-files^=all`) do (
    set "LINE=%%s"
    if "!LINE:%RESULTS_DIR%/=!"=="!LINE!" (
        if "!OTHER_CHANGES!"=="0" echo [ERROR] the working tree has changes outside %RESULTS_DIR%/:
        echo         %%s
        set "OTHER_CHANGES=1"
    )
)
if "%OTHER_CHANGES%"=="1" (
    echo         Commit or stash them first, so that only benchmark results are committed.
    goto fail
)

echo Branch     : %BRANCH%
echo Preset     : %PRESET%
echo Benchmarks : %SELECTION%
echo CMake      : %CMAKE_EXE%
echo.

rem --- Build and run ------------------------------------------------------------------
"%CMAKE_EXE%" --preset %PRESET% || goto fail

rem Compile in parallel first...
if "%RUN_ALL%"=="1" (
    "%CMAKE_EXE%" --build --preset %PRESET% --parallel || goto fail
) else (
    "%CMAKE_EXE%" --build --preset %PRESET% --parallel --target !BUILD_TARGETS! || goto fail
)

rem ...then run, one benchmark at a time.
for %%t in (%RUN_TARGETS%) do (
    "%CMAKE_EXE%" --build --preset %PRESET% --target %%t || goto fail
)

rem --- Commit and push -------------------------------------------------------------------
git add -- "%RESULTS_DIR%" || goto fail

git diff --cached --quiet -- "%RESULTS_DIR%"
if not errorlevel 1 (
    echo.
    echo Benchmark results did not change; nothing to commit.
    goto done
)

set "CPU=unknown CPU"
for /f "usebackq tokens=* delims=" %%c in (`powershell -NoProfile -Command "(Get-CimInstance Win32_Processor | Select-Object -First 1).Name.Trim()"`) do set "CPU=%%c"
set "NOW="
for /f "usebackq tokens=* delims=" %%d in (`powershell -NoProfile -Command "(Get-Date).ToUniversalTime().ToString('yyyy-MM-dd HH:mm')"`) do set "NOW=%%d"

git commit -q -m "Benchmark results (%PLATFORM%): %SELECTION%" -m "Machine: %CPU%, %NUMBER_OF_PROCESSORS% logical CPUs" -m "Compiler: MSVC (Visual Studio 2026, %VS_PATH%)" -m "Generated by run_benchmarks.bat on %NOW% UTC." || goto fail

echo.
for /f "usebackq tokens=* delims=" %%h in (`git log --oneline -1`) do echo Committed: %%h

if "%PUSH%"=="0" (
    echo Not pushed ^(--no-push^). Run 'git push' when ready.
    goto done
)

git pull --rebase --quiet || goto fail
git push --quiet || goto fail
echo Pushed to the remote of branch %BRANCH%.

:done
echo.
echo Results: %ROOT%benchmarks\results\%PLATFORM%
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
echo Usage: %~nx0 --all ^| --lib=^<name^>[,^<name^>...] [--no-push]
endlocal & exit /b 2

:fail
echo.
if not defined XTD_NO_PAUSE pause
endlocal & exit /b 1
