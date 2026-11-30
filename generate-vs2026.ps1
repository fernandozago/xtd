<#
.SYNOPSIS
    Regenerates the Visual Studio 2026 solution for xtd.

.DESCRIPTION
    1. Deletes build\windows-vs2026.
    2. Generates build\windows-vs2026\xtd.slnx with the CMake bundled with
       Visual Studio 2026 (no separate CMake installation is required).

    Close the solution in Visual Studio before running this script.
    Works in Windows PowerShell 5.1 and PowerShell 7+.

.EXAMPLE
    .\generate-vs2026.ps1
#>
param()

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

$Preset   = 'windows-vs2026'
$Root     = $PSScriptRoot
$BuildDir = Join-Path $Root "build\$Preset"
$Solution = Join-Path $BuildDir 'xtd.slnx'

function Stop-WithError([string] $Message) {
    Write-Host "[ERROR] $Message" -ForegroundColor Red
    exit 1
}

# Locates Visual Studio 2026 (major version 18) and the CMake bundled with it.
function Find-VisualStudioCMake {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (-not (Test-Path -LiteralPath $vswhere)) {
        Stop-WithError "vswhere.exe not found. Is Visual Studio 2026 installed?`n        Expected: $vswhere"
    }

    $vsPath = & $vswhere -version '[18.0,19.0)' -products '*' `
        -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 `
        -latest -property installationPath | Select-Object -First 1

    if (-not $vsPath) {
        Stop-WithError ("Visual Studio 2026 with the C++ workload was not found.`n" +
            '        Install "Desktop development with C++" in the Visual Studio Installer.')
    }

    $cmake = Join-Path $vsPath 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
    if (-not (Test-Path -LiteralPath $cmake)) {
        Stop-WithError ("The CMake bundled with Visual Studio was not found:`n        $cmake`n" +
            '        Enable "C++ CMake tools for Windows" in the Visual Studio Installer.')
    }

    [pscustomobject]@{ VisualStudio = $vsPath; CMake = $cmake }
}

$vs = Find-VisualStudioCMake

Write-Host "Visual Studio : $($vs.VisualStudio)"
Write-Host "CMake         : $($vs.CMake)"
Write-Host "Preset        : $Preset"
Write-Host ''

# --- Clean ----------------------------------------------------------------------
# The folder is renamed first: the rename fails atomically when Visual Studio still
# has files open in it, so the solution is never left half-deleted.
if (Test-Path -LiteralPath $BuildDir) {
    Write-Host "Removing $BuildDir ..."
    $trashName = "$Preset.delete-$([guid]::NewGuid().ToString('N').Substring(0, 8))"

    try {
        Rename-Item -LiteralPath $BuildDir -NewName $trashName
    }
    catch {
        Stop-WithError "$BuildDir is in use.`n        Close the solution in Visual Studio and run the script again."
    }

    $trash = Join-Path (Split-Path $BuildDir -Parent) $trashName
    Remove-Item -LiteralPath $trash -Recurse -Force -ErrorAction SilentlyContinue
    if (Test-Path -LiteralPath $trash) {
        Write-Host "[WARNING] Could not fully delete $trash; remove it manually." -ForegroundColor Yellow
    }
    Write-Host ''
}

# --- Generate -----------------------------------------------------------------------
Push-Location $Root
try {
    & $vs.CMake --preset $Preset
    $exitCode = $LASTEXITCODE
}
finally {
    Pop-Location
}

if ($exitCode -ne 0) {
    Stop-WithError "CMake configuration failed (exit code $exitCode)."
}
if (-not (Test-Path -LiteralPath $Solution)) {
    Stop-WithError "Solution not generated: $Solution"
}

$line = '=' * 79
Write-Host ''
Write-Host $line
Write-Host ' Solution generated successfully:'
Write-Host ''
Write-Host "   $((Resolve-Path -LiteralPath $Solution).Path)" -ForegroundColor Green
Write-Host $line
exit 0
