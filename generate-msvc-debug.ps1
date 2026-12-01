<#
.SYNOPSIS
    Configures the MSVC debug preset and generates the clangd compilation database.

.DESCRIPTION
    Uses the Visual Studio 2026 developer environment, CMake and Ninja.
    Existing build settings in build\windows-msvc-debug are preserved.
    Works in Windows PowerShell 5.1 and PowerShell 7+.

.EXAMPLE
    .\generate-msvc-debug.ps1
#>
param()

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

$preset = 'windows-msvc-debug'
$database = Join-Path $PSScriptRoot "build\$preset\compile_commands.json"
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'

if (-not (Test-Path -LiteralPath $vswhere)) {
    Write-Error "vswhere.exe not found: $vswhere"
    exit 1
}

$vsPath = & $vswhere -version '[18.0,19.0)' -products '*' `
    -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 `
    -latest -property installationPath | Select-Object -First 1
if (-not $vsPath) {
    Write-Error 'Visual Studio 2026 with the C++ workload was not found.'
    exit 1
}

$devCmd = Join-Path $vsPath 'Common7\Tools\VsDevCmd.bat'
$cmake = Join-Path $vsPath 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
foreach ($tool in @($devCmd, $cmake)) {
    if (-not (Test-Path -LiteralPath $tool)) {
        Write-Error "Required Visual Studio tool not found: $tool"
        exit 1
    }
}

Write-Host "Visual Studio : $vsPath"
Write-Host "Preset        : $preset"

Push-Location $PSScriptRoot
try {
    $command = 'call "{0}" -arch=x64 -host_arch=x64 && "{1}" --preset {2}' -f $devCmd, $cmake, $preset
    & $env:ComSpec /d /s /c $command
    $exitCode = $LASTEXITCODE
}
finally {
    Pop-Location
}

if ($exitCode -ne 0) {
    Write-Error "CMake configuration failed (exit code $exitCode)."
    exit $exitCode
}
if (-not (Test-Path -LiteralPath $database)) {
    Write-Error "Compilation database not generated: $database"
    exit 1
}

Write-Host "Compilation database: $database" -ForegroundColor Green
