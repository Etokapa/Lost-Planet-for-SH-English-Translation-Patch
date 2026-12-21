param(
    [switch]$SkipTests
)

$ErrorActionPreference = "Stop"
$serverRoot = $PSScriptRoot
$root = Split-Path -Parent $serverRoot
$cacheRoot = Join-Path ([Environment]::GetFolderPath("LocalApplicationData")) "LostPlanetSH\build-tools"
$goRoot = Join-Path $cacheRoot "go-1.26.0"
$go = Join-Path $goRoot "bin\go.exe"
$archive = Join-Path $cacheRoot "go1.26.0.windows-amd64.zip"

if (-not (Test-Path -LiteralPath $go -PathType Leaf)) {
    New-Item -ItemType Directory -Path $cacheRoot -Force | Out-Null
    if (-not (Test-Path -LiteralPath $archive -PathType Leaf)) {
        Write-Host "Downloading pinned Go 1.26.0 toolchain..."
        $download = $archive + ".download"
        try {
            & curl.exe --fail --location `
                --output $download `
                "https://go.dev/dl/go1.26.0.windows-amd64.zip"
            if ($LASTEXITCODE -ne 0) {
                throw "Go toolchain download failed."
            }
            Move-Item -LiteralPath $download -Destination $archive
        }
        finally {
            if (Test-Path -LiteralPath $download) {
                Remove-Item -LiteralPath $download -Force
            }
        }
    }
    $temporary = Join-Path $cacheRoot ("go-extract-" + [Guid]::NewGuid().ToString("N"))
    New-Item -ItemType Directory -Path $temporary -Force | Out-Null
    try {
        Expand-Archive -LiteralPath $archive -DestinationPath $temporary
        Move-Item -LiteralPath (Join-Path $temporary "go") -Destination $goRoot
    }
    finally {
        if (Test-Path -LiteralPath $temporary) {
            Remove-Item -LiteralPath $temporary -Recurse -Force
        }
    }
}

$env:GOCACHE = Join-Path $cacheRoot "gocache"
$env:GOMODCACHE = Join-Path $cacheRoot "gomodcache"
$output = Join-Path $root "tools\lpsh-server.exe"
$temporaryOutput = Join-Path $root ("tools\lpsh-server.build-" + [Guid]::NewGuid().ToString("N") + ".exe")
$legacyBackup = $output + "~"
$wasRunning = $false
Push-Location $serverRoot
try {
    & $go mod tidy
    if ($LASTEXITCODE -ne 0) { throw "Go dependency resolution failed." }
    & $go fmt ./...
    if ($LASTEXITCODE -ne 0) { throw "Go formatting failed." }
    if (-not $SkipTests) {
        & $go test ./...
        if ($LASTEXITCODE -ne 0) { throw "Server tests failed." }
    }
    & $go build -trimpath -ldflags="-s -w" -o $temporaryOutput ./cmd/lpsh-server
    if ($LASTEXITCODE -ne 0) { throw "Server build failed." }
}
finally {
    Pop-Location
}

try {
    $resolvedOutput = [IO.Path]::GetFullPath($output)
    $running = @(Get-Process -Name "lpsh-server" -ErrorAction SilentlyContinue |
        Where-Object {
            try {
                [string]::Equals([IO.Path]::GetFullPath($_.Path), $resolvedOutput,
                    [StringComparison]::OrdinalIgnoreCase)
            }
            catch {
                $false
            }
        })
    if ($running.Count -gt 0) {
        $wasRunning = $true
        Write-Host "Stopping the running local server before installing the new build..."
        $running | Stop-Process
        $running | ForEach-Object {
            try { $_.WaitForExit(5000) | Out-Null } catch {}
        }
        $stillRunning = @(Get-Process -Id $running.Id -ErrorAction SilentlyContinue)
        if ($stillRunning.Count -gt 0) {
            throw "Could not stop the existing local server. Stop PID $($stillRunning.Id -join ', ') and retry."
        }
    }

    Copy-Item -LiteralPath $temporaryOutput -Destination $output -Force
    if (Test-Path -LiteralPath $legacyBackup -PathType Leaf) {
        Remove-Item -LiteralPath $legacyBackup -Force
        Write-Host "Removed stale executable backup: $legacyBackup"
    }

    if ($wasRunning) {
        $process = Start-Process -FilePath $output -WorkingDirectory $root -WindowStyle Hidden -PassThru
        $healthy = $false
        for ($attempt = 0; $attempt -lt 20 -and -not $healthy; $attempt++) {
            Start-Sleep -Milliseconds 100
            try {
                $response = Invoke-WebRequest -UseBasicParsing -Uri "http://127.0.0.1:8080/healthz" -TimeoutSec 1
                $healthy = $response.StatusCode -eq 200
            }
            catch {}
        }
        if (-not $healthy) {
            throw "The rebuilt server started as PID $($process.Id), but its health check failed."
        }
        Write-Host "Restarted local server: PID $($process.Id)"
    }
}
finally {
    if (Test-Path -LiteralPath $temporaryOutput -PathType Leaf) {
        Remove-Item -LiteralPath $temporaryOutput -Force
    }
}
Write-Host "Server built: $output"
