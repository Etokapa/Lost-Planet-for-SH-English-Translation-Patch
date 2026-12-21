param([switch]$DirectOnly)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$tool = Join-Path $env:LOCALAPPDATA 'LostPlanetSH\build-tools\go-1.26.0\bin\go.exe'
if (-not (Test-Path -LiteralPath $tool -PathType Leaf)) { throw 'Pinned Go 1.26 is missing. Install the server build tools first.' }
$priorCache = $env:GOCACHE
$priorModules = $env:GOMODCACHE
try {
    $env:GOCACHE = Join-Path $PSScriptRoot 'build\go-cache'
    $env:GOMODCACHE = Join-Path $env:LOCALAPPDATA 'LostPlanetSH\build-tools\gomodcache'
    Push-Location (Join-Path $root 'server')
    try {
        if($DirectOnly){& $tool test ./internal/direct}else{& $tool test ./...}
        if ($LASTEXITCODE -ne 0) { throw 'Direct-IP server regression tests failed.' }
        & $tool build -trimpath '-ldflags=-s -w' -o (Join-Path $PSScriptRoot 'build\lpsh-server.exe') ./cmd/lpsh-server
        if ($LASTEXITCODE -ne 0) { throw 'Native companion server build failed.' }
    } finally { Pop-Location }
} finally { $env:GOCACHE = $priorCache; $env:GOMODCACHE = $priorModules }
# Never stop or overwrite a running preservation server under tools\.
