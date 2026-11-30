<#
.SYNOPSIS
    Builds and runs the xtd unit tests (Windows).

.DESCRIPTION
    Usage:
      .\run_tests.ps1                            run every test suite
      .\run_tests.ps1 --lib=channels             run one test suite
      .\run_tests.ps1 --lib=channels,pipelines   run several test suites
      .\run_tests.ps1 --release                  build and run in Release (default: Debug)

    PowerShell style works too:
      .\run_tests.ps1 -Lib channels,pipelines -Release

    Steps:
      1. configures and builds the "windows-tests" preset (MSVC, Debug) or
         "windows-tests-release" (Release) with --release
         with the CMake bundled with Visual Studio 2026
      2. runs the selected suites with CTest
      3. JUnit reports go to build\windows-tests\test-results\<name>.xml

    Exit code: 0 when every selected test passes, non-zero otherwise.
    Works in Windows PowerShell 5.1 and PowerShell 7+.
#>

# No param() block on purpose: the arguments are parsed by hand so that the same
# "--lib=a,b" syntax as run_tests.sh works.

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

$Preset     = 'windows-tests'
$Root       = $PSScriptRoot
$ResultsDir = Join-Path $Root "build\$Preset\test-results"
$Usage      = 'Usage: run_tests.ps1 [--lib=<name>[,<name>...]] [--release]'

function Stop-WithError([string] $Message, [int] $Code = 1) {
    Write-Host "[ERROR] $Message" -ForegroundColor Red
    exit $Code
}

function Show-Help {
    Write-Host 'run_tests.ps1 - build and run the xtd unit tests (Windows)'
    Write-Host ''
    Write-Host 'Usage:'
    Write-Host '  .\run_tests.ps1                            run every test suite'
    Write-Host '  .\run_tests.ps1 --lib=channels             run one test suite'
    Write-Host '  .\run_tests.ps1 --lib=channels,pipelines   run several test suites'
    Write-Host '  .\run_tests.ps1 --release                  build and run in Release (default: Debug)'
    Write-Host ''
    Write-Host 'Options:'
    Write-Host '  --release    use the Release configuration (omit for Debug)'
    Write-Host '  --help       show this help'
}

# --- Arguments -----------------------------------------------------------------------
# PowerShell may hand "--lib=a,b" over as two items ("--lib=a" and "b") and
# "-Lib a,b" as "-Lib" plus an array; flatten everything into plain tokens.
$tokens = @(foreach ($arg in $args) { foreach ($item in @($arg)) { "$item" } })

# No arguments: every suite. --lib=a,b: only the listed suites.
$libs     = New-Object System.Collections.Generic.List[string]
$inLib    = $false
$libGiven = $false
$release  = $false

foreach ($token in $tokens) {
    switch -Regex ($token) {
        '^--?(h|help|\?)$'         { Show-Help; exit 0 }
        '^--?release$'             { $release = $true; $inLib = $false; continue }
        '^--?lib$'                 { $inLib = $true; $libGiven = $true; continue }
        '^--?lib=(.*)$'            { $inLib = $true; $libGiven = $true
                                     $Matches[1].Split(',') | Where-Object { $_ } | ForEach-Object { $libs.Add($_) }
                                     continue }
        '^-'                       { Write-Host "Unknown option: $token"; Write-Host $Usage; exit 2 }
        default {
            if (-not $inLib) { Write-Host "Unknown argument: $token"; Write-Host $Usage; exit 2 }
            $token.Split(',') | Where-Object { $_ } | ForEach-Object { $libs.Add($_) }
        }
    }
}

if ($libGiven -and $libs.Count -eq 0) { Stop-WithError '--lib needs at least one name: --lib=<name>[,<name>...]' }
$runAll = $libs.Count -eq 0

if ($release) {
    $Preset     = 'windows-tests-release'
    $ResultsDir = Join-Path $Root 'build\windows-tests\test-results'
}

# --- Validate suite names (one suite per tests\<name>.cpp) ---------------------------
$available = @(Get-ChildItem -Path (Join-Path $Root 'tests') -Filter '*.cpp' -File |
    ForEach-Object { $_.BaseName } | Sort-Object)

foreach ($lib in $libs) {
    if ($available -notcontains $lib) {
        Stop-WithError "unknown test suite '$lib'. Available: $($available -join ' ')"
    }
}

$selection = if ($runAll) { 'all' } else { $libs -join ',' }

# --- Locate the CMake / CTest bundled with Visual Studio 2026 -------------------------
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
if (-not (Test-Path -LiteralPath $vswhere)) {
    Stop-WithError 'vswhere.exe not found. Is Visual Studio 2026 installed?'
}

$vsPath = & $vswhere -version '[18.0,19.0)' -products '*' `
    -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 `
    -latest -property installationPath | Select-Object -First 1
if (-not $vsPath) {
    Stop-WithError 'Visual Studio 2026 with the C++ workload was not found.'
}

$cmakeBin = Join-Path $vsPath 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin'
$cmake    = Join-Path $cmakeBin 'cmake.exe'
$ctest    = Join-Path $cmakeBin 'ctest.exe'
if (-not (Test-Path -LiteralPath $cmake) -or -not (Test-Path -LiteralPath $ctest)) {
    Stop-WithError ("The CMake bundled with Visual Studio was not found.`n" +
        '        Enable "C++ CMake tools for Windows" in the Visual Studio Installer.')
}

Write-Host "Preset      : $Preset"
Write-Host "Config      : $(if ($release) { 'Release' } else { 'Debug' })"
Write-Host "Test suites : $selection"
Write-Host "CMake       : $cmake"
Write-Host ''

function Invoke-CMake([string[]] $Arguments) {
    & $cmake @Arguments
    if ($LASTEXITCODE -ne 0) {
        Stop-WithError "cmake $($Arguments -join ' ') failed (exit code $LASTEXITCODE)."
    }
}

Push-Location $Root
try {
    # --- Build ------------------------------------------------------------------------
    Invoke-CMake @('--preset', 'windows-tests')

    if ($runAll) {
        # Also builds xtd_header_check (every public header must compile on its own).
        Invoke-CMake @('--build', '--preset', $Preset, '--parallel')
    }
    else {
        $buildTargets = @($libs | ForEach-Object { "xtd_test_$_" })
        Invoke-CMake (@('--build', '--preset', $Preset, '--parallel', '--target') + $buildTargets)
    }

    # --- Test -------------------------------------------------------------------------
    # CTest test names match the suite names (tests\<name>.cpp -> test "<name>").
    $ctestArgs = @('--preset', $Preset)
    if (-not $runAll) {
        $ctestArgs += @('--tests-regex', "^($($libs -join '|'))$")
    }

    & $ctest @ctestArgs
    $status = $LASTEXITCODE
}
finally {
    Pop-Location
}

Write-Host ''
Write-Host "JUnit reports: $ResultsDir"

if ($status -ne 0) {
    Write-Host "[FAILED] one or more test suites failed (ctest exit code $status)." -ForegroundColor Red
    exit $status
}

Write-Host 'All selected test suites passed.' -ForegroundColor Green
exit 0
