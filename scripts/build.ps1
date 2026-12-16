<#
.SYNOPSIS
    Builds xtd.slnx, or one of its projects, from any PowerShell terminal (Windows).

.DESCRIPTION
    Usage:
      .\scripts\build.ps1                       build the whole solution (Debug)
      .\scripts\build.ps1 --release             build the whole solution (Release)
      .\scripts\build.ps1 tests --release       build one project: tests, benchmarks
                                                or a sample (e.g. chat)

    Uses the MSBuild of the newest Visual Studio with the C++ workload.
    Executables are written to build\windows\bin\<Debug|Release>\.
    Works in Windows PowerShell 5.1 and PowerShell 7+.
#>

# No param() block on purpose: the arguments are parsed by hand so that the same
# "--release" syntax as the other scripts works.

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

$Root          = Split-Path $PSScriptRoot -Parent
$configuration = 'Debug'
$project       = $null

function Stop-WithError([string] $Message, [int] $Code = 1) {
    Write-Host "[ERROR] $Message" -ForegroundColor Red
    exit $Code
}

foreach ($arg in $args) {
    switch -Regex ("$arg") {
        '^--?(h|help|\?)$' { Write-Host 'Usage: build.ps1 [<project>] [--release]'; exit 0 }
        '^--?release$'     { $configuration = 'Release'; break }
        '^-'               { Stop-WithError "unknown option: $arg" 2 }
        default {
            if ($project) { Stop-WithError 'only one project can be given' 2 }
            $project = "$arg"
        }
    }
}

$target = Join-Path $Root 'xtd.slnx'
if ($project) {
    $target = @("$project\$project.vcxproj", "samples\$project\$project.vcxproj") |
        ForEach-Object { Join-Path $Root $_ } |
        Where-Object { Test-Path -LiteralPath $_ } | Select-Object -First 1
    if (-not $target) { Stop-WithError "unknown project '$project'" }
}

$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
if (-not (Test-Path -LiteralPath $vswhere)) {
    Stop-WithError 'vswhere.exe not found. Is Visual Studio installed?'
}

# 17.14 is the first version that opens .slnx solutions without a preview flag.
$msbuild = & $vswhere -version '[17.14,' -products '*' -latest `
    -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 `
    -find 'MSBuild\**\Bin\amd64\MSBuild.exe' | Select-Object -First 1
if (-not $msbuild) {
    Stop-WithError ('Visual Studio 2022 17.14+ or 2026 with the "Desktop development with C++" ' +
        'workload was not found.')
}

& $msbuild $target -m -nologo -verbosity:minimal "-p:Configuration=$configuration" -p:Platform=x64
if ($LASTEXITCODE -ne 0) { Stop-WithError "build failed (exit code $LASTEXITCODE)." }

Write-Host "Output: $(Join-Path $Root "build\windows\bin\$configuration")" -ForegroundColor Green
exit 0
