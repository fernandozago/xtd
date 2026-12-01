<#
.SYNOPSIS
    Starts the Grafana LGTM container using WSL containers.

.DESCRIPTION
    Runs in the foreground. Stop it with Ctrl+C or wslc stop otel-lgtm.
    The container and any anonymous volumes are removed on exit.
    Container data is permanently deleted.
#>
param()

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

$wslc = (Get-Command wslc.exe -CommandType Application -ErrorAction Stop).Source
$containerId = $null
$cleanupErrors = @()

try {
    $containerId = & $wslc create --name otel-lgtm --restart no `
        --publish 3000:3000 --publish 4317:4317 --publish 4318:4318 `
        grafana/otel-lgtm:latest
    if ($LASTEXITCODE -ne 0 -or -not $containerId) {
        $containerId = $null
        throw "Failed to create otel-lgtm (exit code $LASTEXITCODE)."
    }

    Write-Host 'Starting Grafana at http://localhost:3000. Press Ctrl+C to stop.'
    & $wslc start --attach $containerId
    if ($LASTEXITCODE -ne 0) {
        throw "Grafana stopped with exit code $LASTEXITCODE."
    }
}
finally {
    if ($containerId) {
        & $wslc stop $containerId | Out-Host
        if ($LASTEXITCODE -ne 0) {
            $cleanupErrors += "Failed to stop container $containerId (exit code $LASTEXITCODE)."
        }
        & $wslc remove --force --volumes $containerId | Out-Host
        if ($LASTEXITCODE -ne 0) {
            $cleanupErrors += "Failed to remove container $containerId (exit code $LASTEXITCODE)."
        }
    }
    if ($cleanupErrors.Count -gt 0) {
        throw ($cleanupErrors -join [Environment]::NewLine)
    }
}
