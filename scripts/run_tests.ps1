<#
.SYNOPSIS
    Builds and runs the xtd unit tests (Windows).

.DESCRIPTION
    Usage:
      .\scripts\run_tests.ps1                            run every test suite
      .\scripts\run_tests.ps1 --lib=channels             run one test suite
      .\scripts\run_tests.ps1 --lib=channels,pipelines   run several test suites
      .\scripts\run_tests.ps1 --release                  build and run in Release (default: Debug)

    PowerShell style works too:
      .\scripts\run_tests.ps1 -Lib channels,pipelines -Release

    Steps:
      1. builds tests\tests.vcxproj (Debug, or Release with --release)
      2. runs the selected suites, one at a time
      3. writes JUnit reports to build\windows\test-results\<name>.xml

    Exit code: 0 when every selected test passes, non-zero otherwise.
    Works in Windows PowerShell 5.1 and PowerShell 7+.
#>

# No param() block on purpose: the arguments are parsed by hand so that the same
# "--lib=a,b" syntax as run_tests.sh works.

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

$Root       = Split-Path $PSScriptRoot -Parent
$ResultsDir = Join-Path $Root 'build\windows\test-results'
$Usage      = 'Usage: run_tests.ps1 [--lib=<name>[,<name>...]] [--release]'

function Stop-WithError([string] $Message, [int] $Code = 1) {
    Write-Host "[ERROR] $Message" -ForegroundColor Red
    exit $Code
}

function Show-Help {
    Write-Host 'run_tests.ps1 - build and run the xtd unit tests (Windows)'
    Write-Host ''
    Write-Host 'Usage:'
    Write-Host '  .\scripts\run_tests.ps1                            run every test suite'
    Write-Host '  .\scripts\run_tests.ps1 --lib=channels             run one test suite'
    Write-Host '  .\scripts\run_tests.ps1 --lib=channels,pipelines   run several test suites'
    Write-Host '  .\scripts\run_tests.ps1 --release                  build and run in Release (default: Debug)'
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

# --- Validate suite names (one suite per tests\<name>.cpp) ---------------------------
$available = @(Get-ChildItem -Path (Join-Path $Root 'tests') -Filter '*.cpp' -File |
    ForEach-Object { $_.BaseName } | Where-Object { $_ -ne 'main' } | Sort-Object)

foreach ($lib in $libs) {
    if ($available -notcontains $lib) {
        Stop-WithError "unknown test suite '$lib'. Available: $($available -join ' ')"
    }
}

$selected      = if ($runAll) { $available } else { @($libs) }
$configuration = if ($release) { 'Release' } else { 'Debug' }

Write-Host "Config      : $configuration"
Write-Host "Test suites : $($selected -join ',')"
Write-Host ''

# --- Build ------------------------------------------------------------------------
# Single executable: every suite plus the header self-containment check.
$buildArgs = @('tests'); if ($release) { $buildArgs += '--release' }
& (Join-Path $PSScriptRoot 'build.ps1') @buildArgs
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

# --- Test -------------------------------------------------------------------------
New-Item -ItemType Directory -Force $ResultsDir | Out-Null
$executable = Join-Path $Root "build\windows\bin\$configuration\tests.exe"
$failed     = @()

foreach ($name in $selected) {
    Write-Host ''
    Write-Host "Running $name"
    & $executable "--lib=$name" --reporter 'console::out=-' --reporter "junit::out=$(Join-Path $ResultsDir "$name.xml")"
    if ($LASTEXITCODE -ne 0) { $failed += $name }
}

Write-Host ''
Write-Host "JUnit reports: $ResultsDir"

if ($failed) {
    Write-Host "[FAILED] test suites: $($failed -join ', ')" -ForegroundColor Red
    exit 1
}

Write-Host 'All selected test suites passed.' -ForegroundColor Green
exit 0
