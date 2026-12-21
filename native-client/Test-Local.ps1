param(
    [ValidateSet("versus", "coop")]
    [string]$GameMode = "versus"
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$server = Join-Path $root "tools\lpsh-server.exe"
$app = Join-Path $root "Build\Native\Lost Planet SH"
$client = Join-Path $app "Lost Planet SH.exe"

foreach ($required in @($server, $client)) {
    if (-not (Test-Path -LiteralPath $required -PathType Leaf)) {
        throw "Missing local-test build: $required. Run Build and Test Native Port first."
    }
}

$clientPaths = @([IO.Path]::GetFullPath($client))
$staleClients = @(Get-Process -ErrorAction SilentlyContinue |
    Where-Object {
        try {
            $clientPaths -contains [IO.Path]::GetFullPath($_.Path)
        }
        catch {
            $false
        }
    }
)
if ($staleClients.Count -gt 0) {
    $staleClients | Stop-Process
    $staleClients | ForEach-Object {
        try { $_.WaitForExit(5000) | Out-Null } catch {}
    }
}

$resolvedServer = [IO.Path]::GetFullPath($server)
$running = @(Get-Process -Name "lpsh-server" -ErrorAction SilentlyContinue |
    Where-Object {
        try {
            [string]::Equals([IO.Path]::GetFullPath($_.Path), $resolvedServer,
                [StringComparison]::OrdinalIgnoreCase)
        }
        catch {
            $false
        }
    }
)
if ($running.Count -gt 0) {
    $running | Stop-Process
    $running | ForEach-Object {
        try { $_.WaitForExit(5000) | Out-Null } catch {}
    }
}
$previousUpnp = $env:LPSH_UPNP
try {
    $env:LPSH_UPNP = "false"
    Start-Process -FilePath $server -WorkingDirectory $root `
        -WindowStyle Hidden | Out-Null
}
finally {
    $env:LPSH_UPNP = $previousUpnp
}

$healthy = $false
for ($attempt = 0; $attempt -lt 40 -and -not $healthy; $attempt++) {
    try {
        $response = Invoke-WebRequest -UseBasicParsing `
            -Uri "http://127.0.0.1:27021/healthz" -TimeoutSec 1
        $healthy = $response.StatusCode -eq 200
    }
    catch {
        Start-Sleep -Milliseconds 100
    }
}
if (-not $healthy) {
    throw "The direct game server did not open management port 27021."
}

$common = @("--game-mode=$GameMode", "--port=27020")
Start-Process -FilePath $client -WorkingDirectory $app `
    -ArgumentList (@("--run-game", "--profile=Player1", "--match=host") + $common) | Out-Null
$registered = $false
for ($attempt = 0; $attempt -lt 100 -and -not $registered; $attempt++) {
    try {
        $status = Invoke-RestMethod -Uri "http://127.0.0.1:27021/v1/status" `
            -TimeoutSec 1
        $registered = [bool]$status.registered -and $status.gameMode -eq $GameMode
    }
    catch {}
    if (-not $registered) {
        Start-Sleep -Milliseconds 100
    }
}
if (-not $registered) {
    throw "Player1 did not register the $GameMode host within 10 seconds. Check the newest native diagnostic log."
}
Start-Process -FilePath $client -WorkingDirectory $app `
    -ArgumentList (@("--run-game", "--profile=Player2", "--match=join",
        "--address=127.0.0.1") + $common) | Out-Null

Write-Host "Local $GameMode test launched."
if ($GameMode -eq "versus") {
    Write-Host "Player1 first, then Player2: Online Play > POINTS DUEL (originally FREE MATCHING)."
}
else {
    Write-Host "In both clients: Online Play > CO-OP CAMPAIGN, then select the same mission."
}
