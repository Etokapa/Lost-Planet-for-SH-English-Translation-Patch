param(
    [switch]$Restart
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$server = Join-Path $root "tools\lpsh-server.exe"

function Get-LocalServerProcess {
    if (-not (Test-Path -LiteralPath $server -PathType Leaf)) {
        return @()
    }
    $resolved = [IO.Path]::GetFullPath($server)
    return @(Get-Process -Name "lpsh-server" -ErrorAction SilentlyContinue |
        Where-Object {
            try {
                [string]::Equals([IO.Path]::GetFullPath($_.Path), $resolved,
                    [StringComparison]::OrdinalIgnoreCase)
            }
            catch {
                $false
            }
        })
}

function Test-LocalServerHealth {
    try {
        $response = Invoke-WebRequest -UseBasicParsing -Uri "http://127.0.0.1:8080/healthz" -TimeoutSec 1
        return $response.StatusCode -eq 200
    }
    catch {
        return $false
    }
}

if (-not (Test-Path -LiteralPath $server -PathType Leaf)) {
    Write-Host "The server has not been built. Building it now..."
    & (Join-Path $PSScriptRoot "build.ps1")
    if ($LASTEXITCODE -ne 0) {
        throw "Server build failed."
    }
}

$running = @(Get-LocalServerProcess)
if ($running.Count -gt 0 -and -not $Restart) {
    if (Test-LocalServerHealth) {
        Write-Host "Lost Planet SH server is already running."
        Write-Host "  PID:    $($running.Id -join ', ')"
        Write-Host "  Health: http://127.0.0.1:8080/healthz"
        Write-Host "  Game:   TCP 27020"
        Write-Host "  Manage: http://127.0.0.1:27021/v1/status"
        Write-Host "No second server instance is needed."
        return
    }
    throw "A Lost Planet server process exists but is not healthy. Run this command with -Restart."
}

if ($running.Count -gt 0) {
    Write-Host "Restarting existing local server..."
    $running | Stop-Process
    $running | ForEach-Object {
        try { $_.WaitForExit(5000) | Out-Null } catch {}
    }
}

foreach ($port in @(8080, 27020, 27021)) {
    $listener = Get-NetTCPConnection -State Listen -LocalPort $port -ErrorAction SilentlyContinue |
        Select-Object -First 1
    if ($null -ne $listener) {
        throw "Port $port is already used by PID $($listener.OwningProcess)."
    }
}

Write-Host "Starting Lost Planet SH local server..."
Write-Host "Health endpoint: http://127.0.0.1:8080/healthz"
Write-Host "Public game listener: TCP 27020"
Write-Host "Loopback management: http://127.0.0.1:27021/v1/status"
Write-Host "Press Ctrl+C to stop it."
Push-Location $root
try {
    & $server
    if ($LASTEXITCODE -ne 0) {
        throw "Local server exited with code $LASTEXITCODE."
    }
}
finally {
    Pop-Location
}
