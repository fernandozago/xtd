<#
.SYNOPSIS
    Starts the Grafana LGTM container using WSL containers.

.DESCRIPTION
    Uses the image, ports and data directory from grafana.yaml.
    WSL containers do not support the YAML's unless-stopped restart policy;
    this script uses always instead. To stop or restart the container, run:
    wslc stop otel-lgtm
    wslc start otel-lgtm
#>
param()

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

$dataDir = Join-Path $PSScriptRoot 'data\grafana'
New-Item -ItemType Directory -Path $dataDir -Force | Out-Null

& wslc run --detach --name otel-lgtm --restart always `
    --publish 3000:3000 --publish 4317:4317 --publish 4318:4318 `
    --mount "type=bind,source=$dataDir,target=/data" `
    grafana/otel-lgtm:latest
if ($LASTEXITCODE -ne 0) {
    throw "wslc failed to start otel-lgtm (exit code $LASTEXITCODE)."
}

Write-Host 'Grafana container started. Open http://localhost:3000'
