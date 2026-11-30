<#
.SYNOPSIS
    Builds and runs the xtd benchmarks (Windows).

.DESCRIPTION
    Usage:
      .\run_benchmarks.ps1 --all                      run every benchmark
      .\run_benchmarks.ps1 --lib=channels             run one benchmark
      .\run_benchmarks.ps1 --lib=channels,pipelines   run several benchmarks

    PowerShell-style switches work too:
      .\run_benchmarks.ps1 -All
      .\run_benchmarks.ps1 -Lib channels,pipelines

    Steps:
      1. configures and builds the "windows-benchmark" preset (MSVC, Release)
         with the CMake bundled with Visual Studio 2026
      2. runs the selected benchmarks, one at a time
      3. writes the results to benchmarks\results\windows\<name>.md

    The script never commits or pushes; review and commit the results yourself.
    Works in Windows PowerShell 5.1 and PowerShell 7+.
#>

# No param() block on purpose: the arguments are parsed by hand so that the same
# "--all" / "--lib=a,b" syntax as run_benchmarks.sh works.

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

$Preset     = 'windows-benchmark'
$Root       = $PSScriptRoot
$ResultsDir = Join-Path $Root 'benchmarks\results\windows'
$Usage      = 'Usage: run_benchmarks.ps1 --all | --lib=<name>[,<name>...]'

function Stop-WithError([string] $Message, [int] $Code = 1) {
    Write-Host "[ERROR] $Message" -ForegroundColor Red
    exit $Code
}

function Show-Help {
    Write-Host 'run_benchmarks.ps1 - build and run the xtd benchmarks (Windows)'
    Write-Host ''
    Write-Host 'Usage:'
    Write-Host '  .\run_benchmarks.ps1 --all                      run every benchmark'
    Write-Host '  .\run_benchmarks.ps1 --lib=channels             run one benchmark'
    Write-Host '  .\run_benchmarks.ps1 --lib=channels,pipelines   run several benchmarks'
    Write-Host ''
    Write-Host 'Options:'
    Write-Host '  --help       show this help'
}

# --- Arguments -----------------------------------------------------------------------
# PowerShell may hand "--lib=a,b" over as two items ("--lib=a" and "b") and
# "-Lib a,b" as "-Lib" plus an array; flatten everything into plain tokens.
$tokens = @(foreach ($arg in $args) { foreach ($item in @($arg)) { "$item" } })

if ($tokens.Count -eq 0) {
    Write-Host $Usage
    exit 2
}

$runAll = $false
$libs   = New-Object System.Collections.Generic.List[string]
$inLib  = $false

foreach ($token in $tokens) {
    switch -Regex ($token) {
        '^--?all$'                 { $runAll = $true; $inLib = $false; continue }
        '^--?(h|help|\?)$'         { Show-Help; exit 0 }
        '^--?lib$'                 { $inLib = $true; continue }
        '^--?lib=(.*)$'            { $inLib = $true
                                     $Matches[1].Split(',') | Where-Object { $_ } | ForEach-Object { $libs.Add($_) }
                                     continue }
        '^-'                       { Write-Host "Unknown option: $token"; Write-Host $Usage; exit 2 }
        default {
            if (-not $inLib) { Write-Host "Unknown argument: $token"; Write-Host $Usage; exit 2 }
            $token.Split(',') | Where-Object { $_ } | ForEach-Object { $libs.Add($_) }
        }
    }
}

if ($runAll -and $libs.Count -gt 0) { Stop-WithError 'use either --all or --lib=..., not both' }
if (-not $runAll -and $libs.Count -eq 0) { Stop-WithError 'nothing to run: pass --all or --lib=<name>[,<name>...]' }

# --- Validate benchmark names ----------------------------------------------------------
$available = @(Get-ChildItem -Path (Join-Path $Root 'benchmarks') -Filter '*.cpp' -File |
    ForEach-Object { $_.BaseName } | Sort-Object)

foreach ($lib in $libs) {
    if ($available -notcontains $lib) {
        Stop-WithError "unknown benchmark '$lib'. Available: $($available -join ' ')"
    }
}

if ($runAll) {
    $runTargets = @('run_benchmarks')
    $selection  = 'all'
}
else {
    $runTargets = @($libs | ForEach-Object { "run_benchmark_$_" })
    $selection  = $libs -join ','
}

# --- Locate the CMake bundled with Visual Studio 2026 ---------------------------------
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

$cmake = Join-Path $vsPath 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
if (-not (Test-Path -LiteralPath $cmake)) {
    Stop-WithError ("The CMake bundled with Visual Studio was not found.`n" +
        '        Enable "C++ CMake tools for Windows" in the Visual Studio Installer.')
}

Write-Host "Preset     : $Preset"
Write-Host "Benchmarks : $selection"
Write-Host "CMake      : $cmake"
Write-Host ''

function Invoke-CMake([string[]] $Arguments) {
    & $cmake @Arguments
    if ($LASTEXITCODE -ne 0) {
        Stop-WithError "cmake $($Arguments -join ' ') failed (exit code $LASTEXITCODE)."
    }
}

Push-Location $Root
try {
    # --- Build: compile in parallel first... ----------------------------------------
    Invoke-CMake @('--preset', $Preset)

    if ($runAll) {
        Invoke-CMake @('--build', '--preset', $Preset, '--parallel')
    }
    else {
        $buildTargets = @($libs | ForEach-Object { "xtd_bench_$_" })
        Invoke-CMake (@('--build', '--preset', $Preset, '--parallel', '--target') + $buildTargets)
    }

    # --- Run: ...then one benchmark at a time. ---------------------------------------
    foreach ($target in $runTargets) {
        Invoke-CMake @('--build', '--preset', $Preset, '--target', $target)
    }
}
finally {
    Pop-Location
}

Write-Host ''
Write-Host "Results: $ResultsDir" -ForegroundColor Green
exit 0
