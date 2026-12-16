<#
.SYNOPSIS
    Builds and runs the xtd benchmarks (Windows).

.DESCRIPTION
    Usage:
      .\scripts\run_benchmarks.ps1                            run every benchmark
      .\scripts\run_benchmarks.ps1 --lib=channels             run one benchmark
      .\scripts\run_benchmarks.ps1 --lib=channels,pipelines   run several benchmarks

    PowerShell style works too:
      .\scripts\run_benchmarks.ps1 -Lib channels,pipelines

    Steps:
      1. builds benchmarks\benchmarks.vcxproj (Release)
      2. runs the selected benchmarks, one at a time
      3. writes the results to benchmarks\results\windows\<name>.md

    The script never commits or pushes; review and commit the results yourself.
    Works in Windows PowerShell 5.1 and PowerShell 7+.
#>

# No param() block on purpose: the arguments are parsed by hand so that the same
# "--lib=a,b" syntax as run_benchmarks.sh works.

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

$Root       = Split-Path $PSScriptRoot -Parent
$ResultsDir = Join-Path $Root 'benchmarks\results\windows'
$Usage      = 'Usage: run_benchmarks.ps1 [--lib=<name>[,<name>...]]'

function Stop-WithError([string] $Message, [int] $Code = 1) {
    Write-Host "[ERROR] $Message" -ForegroundColor Red
    exit $Code
}

function Show-Help {
    Write-Host 'run_benchmarks.ps1 - build and run the xtd benchmarks (Windows)'
    Write-Host ''
    Write-Host 'Usage:'
    Write-Host '  .\scripts\run_benchmarks.ps1                            run every benchmark'
    Write-Host '  .\scripts\run_benchmarks.ps1 --lib=channels             run one benchmark'
    Write-Host '  .\scripts\run_benchmarks.ps1 --lib=channels,pipelines   run several benchmarks'
    Write-Host ''
    Write-Host 'Options:'
    Write-Host '  --help       show this help'
}

# --- Arguments -----------------------------------------------------------------------
# PowerShell may hand "--lib=a,b" over as two items ("--lib=a" and "b") and
# "-Lib a,b" as "-Lib" plus an array; flatten everything into plain tokens.
$tokens = @(foreach ($arg in $args) { foreach ($item in @($arg)) { "$item" } })

# No arguments: every benchmark. --lib=a,b: only the listed benchmarks.
$libs     = New-Object System.Collections.Generic.List[string]
$inLib    = $false
$libGiven = $false

foreach ($token in $tokens) {
    switch -Regex ($token) {
        '^--?(h|help|\?)$'         { Show-Help; exit 0 }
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

# --- Validate benchmark names ----------------------------------------------------------
$available = @(Get-ChildItem -Path (Join-Path $Root 'benchmarks') -Filter '*.cpp' -File |
    ForEach-Object { $_.BaseName } | Where-Object { $_ -ne 'main' } | Sort-Object)

foreach ($lib in $libs) {
    if ($available -notcontains $lib) {
        Stop-WithError "unknown benchmark '$lib'. Available: $($available -join ' ')"
    }
}

$selected = if ($runAll) { $available } else { @($libs) }

Write-Host "Benchmarks : $($selected -join ',')"
Write-Host ''

# --- Build: compile in parallel first... ----------------------------------------------
& (Join-Path $PSScriptRoot 'build.ps1') benchmarks --release
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

# --- Run: ...then one benchmark at a time, so they never compete for the CPU. ----------
New-Item -ItemType Directory -Force $ResultsDir | Out-Null
$executable = Join-Path $Root 'build\windows\bin\Release\benchmarks.exe'

foreach ($name in $selected) {
    Write-Host ''
    Write-Host "Running benchmark $name"
    $output = Join-Path $ResultsDir "$name.md"
    # cmd redirects the raw UTF-8 bytes; PowerShell 5.1 would re-encode the output.
    & $env:ComSpec /d /s /c "`"`"$executable`" --lib=$name > `"$output`" 2>&1`""
    $status = $LASTEXITCODE
    Get-Content -LiteralPath $output -Encoding UTF8
    if ($status -ne 0) { Stop-WithError "benchmark $name failed (exit code $status)." }
}

Write-Host ''
Write-Host "Results: $ResultsDir" -ForegroundColor Green
exit 0
