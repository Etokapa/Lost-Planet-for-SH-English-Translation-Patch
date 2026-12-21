param([ValidateRange(1024,65532)][int]$Port=27820,[ValidateSet('coop','versus')][string]$Mode='coop',[string]$Assets='',
    [ValidateRange(0,1000)][int]$LatencyMs=0,[ValidateRange(0,500)][int]$JitterMs=0,[switch]$Reconnect,[switch]$CoopFailure)
$ErrorActionPreference='Stop'
if($CoopFailure -and ($Mode -ne 'coop' -or $Reconnect)){throw 'CoopFailure requires campaign co-op without transport interruption'}
$application=Join-Path $PSScriptRoot 'build\lost-planet-windows.exe'
if(-not $Assets){$Assets=Join-Path (Split-Path -Parent $PSScriptRoot) 'Build\Windows\Lost Planet SH Windows\assets'}
$run=Join-Path $PSScriptRoot ('build\network-tests\'+[Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $run -Force | Out-Null
foreach($profile in @('Player1','Player2')){
    $profileDirectory=Join-Path $run $profile;New-Item -ItemType Directory -Path $profileDirectory | Out-Null
    @{schemaVersion=1;testSentinel=123;missions=@{'1-1'=@{bestScore=97;bestRank=4;completions=7}}} | ConvertTo-Json -Depth 5 |
        Set-Content -LiteralPath (Join-Path $profileDirectory 'campaign-v1.json') -Encoding utf8
}
$hostProcess=$null;$guestProcess=$null;$proxyProcess=$null
try {
    if($LatencyMs -or $JitterMs){
        $go=Join-Path $env:LOCALAPPDATA 'LostPlanetSH\build-tools\go-1.26.0\bin\go.exe'
        $proxy=Join-Path $run 'lag-proxy.exe';$proxyLog=Join-Path $run 'lag-proxy.log'
        & $go test (Join-Path $PSScriptRoot 'tests\lag_proxy.go') (Join-Path $PSScriptRoot 'tests\lag_proxy_test.go')
        if($LASTEXITCODE -ne 0){throw 'Impairment scheduling regression failed'}
        & $go build -trimpath -o $proxy (Join-Path $PSScriptRoot 'tests\lag_proxy.go')
        if($LASTEXITCODE -ne 0){throw 'Loopback impairment fixture build failed'}
    }
    $hostSeconds=if($Mode -eq 'versus'){98}else{30};$guestSeconds=if($Mode -eq 'versus'){96}else{28}
    $common=@('--network-smoke','--persistence-check','--silent','--no-vsync','--fps=60','--local-only',"--game-mode=$Mode",('"--assets='+$assets+'"'),('"--data='+$run+'"'))
    if($Reconnect){$common+='--reconnect-check';$hostSeconds+=8;$guestSeconds+=8}
    if($CoopFailure){$common+='--coop-failure-check';$hostSeconds=14;$guestSeconds=12}
    $hostProcess=Start-Process -FilePath $application -ArgumentList ($common+@("--address=127.0.0.1:$Port",'--online=host','--profile=Player1',"--smoke-duration=$hostSeconds")) -PassThru -WindowStyle Hidden
    $management="http://127.0.0.1:$($Port+1)/v1/status"
    $deadline=[DateTime]::UtcNow.AddSeconds(15)
    do {
        if($hostProcess.HasExited){throw "Host exited during startup: $($hostProcess.ExitCode)"}
        $status=$null;try{$status=Invoke-RestMethod -Uri $management -TimeoutSec 1}catch{}
        if($status -and $status.peers -eq 1){break}
        Start-Sleep -Milliseconds 100
    }while([DateTime]::UtcNow -lt $deadline)
    if(-not $status -or $status.peers -ne 1){throw 'Native host failed to register/connect'}
    $guestPort=$Port
    if($LatencyMs -or $JitterMs){
        $guestPort=$Port+2
        $proxyProcess=Start-Process -FilePath $proxy -ArgumentList @("--listen=127.0.0.1:$guestPort","--upstream=127.0.0.1:$Port","--latency=$LatencyMs","--jitter=$JitterMs") -PassThru -WindowStyle Hidden -RedirectStandardOutput $proxyLog -RedirectStandardError (Join-Path $run 'lag-proxy-error.log')
        $deadline=[DateTime]::UtcNow.AddSeconds(5)
        do {if($proxyProcess.HasExited){throw 'Loopback impairment fixture exited'};if((Test-Path $proxyLog) -and ((Get-Content $proxyLog -Raw) -match 'ready')){break};Start-Sleep -Milliseconds 50}while([DateTime]::UtcNow -lt $deadline)
        if(-not (Test-Path $proxyLog) -or (Get-Content $proxyLog -Raw) -notmatch 'ready'){throw 'Impairment listener did not start'}
    }
    $guestProcess=Start-Process -FilePath $application -ArgumentList ($common+@("--address=127.0.0.1:$guestPort",'--online=join','--profile=Player2',"--smoke-duration=$guestSeconds")) -PassThru -WindowStyle Hidden
    $deadline=[DateTime]::UtcNow.AddSeconds($hostSeconds+25)
    while((-not $hostProcess.HasExited -or -not $guestProcess.HasExited) -and [DateTime]::UtcNow -lt $deadline){Start-Sleep -Milliseconds 200}
    if(-not $hostProcess.HasExited -or -not $guestProcess.HasExited){throw 'Native two-client fixture timed out'}
    if($hostProcess.ExitCode -ne 0 -or $guestProcess.ExitCode -ne 0){throw "Native fixture failed: host=$($hostProcess.ExitCode), guest=$($guestProcess.ExitCode). Logs: $run"}
    $reports=foreach($profile in @('Player1','Player2')){
        $report=Get-Content -LiteralPath (Join-Path $run "$profile\network-verification.json") -Raw | ConvertFrom-Json
        if($CoopFailure){
            $fixture=$report.failureFixture
            if($report.complete -or -not $report.resultContinued -or -not $fixture.revivedFullHealth300Teng -or -not $fixture.recoveryFinished -or
                -not $fixture.oneDownContinued -or -not $fixture.bothDownFailed -or -not $fixture.windowed -or -not $fixture.controlledDamage -or
                ($profile -eq 'Player2' -and (-not $fixture.sentPickupKey -or -not $fixture.sentResultKey))){throw "$profile failed revival/failure acceptance"}
        }elseif(-not $report.complete -or -not $report.resultContinued -or ($Mode -eq 'coop' -and $report.kills -ne 4) -or $report.hostShots -ne 0 -or $report.guestShots -le 0 -or $report.peerRttMs -lt 0){throw "$profile failed network acceptance"}
        if($Reconnect -and (-not $report.reconnectVerified -or -not $report.disconnectedUiRequestsChecked -or $report.disconnectedReadOnlyFrames -lt 2)){throw "$profile failed read-only retention/reconnect acceptance"}
        if($LatencyMs -gt 0 -and $report.peerRttMs -lt [Math]::Max(0,$LatencyMs-2*$JitterMs-5)){throw "$profile did not measure the configured peer delay"}
        $history=Get-Content -LiteralPath (Join-Path $run "$profile\match-history-v1.json") -Raw | ConvertFrom-Json
        if($history.records.Count -ne 1 -or $history.records[0].mode -ne $Mode -or $history.records[0].players.Count -ne 2){throw "$profile failed integrated match-history persistence"}
        if($CoopFailure -and ($history.records[0].outcome -ne 'failed' -or @($history.records[0].players|Where-Object {$_.health -ne 0}).Count)){throw "$profile saved an incorrect defeat record"}
        $saved=Get-Content -LiteralPath (Join-Path $run "$profile\campaign-v1.json") -Raw | ConvertFrom-Json
        if($saved.testSentinel -ne 123 -or $saved.missions.'1-1'.bestScore -ne 97 -or $saved.missions.'1-1'.bestRank -ne 4 -or $saved.missions.'1-1'.completions -ne 7){throw "$profile multiplayer result overwrote single-player ranking/unknown fields"}
        if($Mode -eq 'coop' -and [bool]$saved.missions.'1-2'.unlocked -eq [bool]$CoopFailure){throw "$profile saved an incorrect campaign unlock"}
        $report
    }
    if($reports[0].engineSha256 -ne $reports[1].engineSha256 -or $reports[0].gameplaySha256 -ne $reports[1].gameplaySha256){throw 'Fixture identity mismatch'}
    if($Mode -eq 'versus' -and ($reports[0].winner -ne $reports[1].winner -or $reports[0].worldTicks -ne 2700 -or $reports[1].worldTicks -ne 2700)){throw 'Versus timer/authoritative result mismatch'}
    [ordered]@{passed=$true;mode=$Mode;reconnectTest=[bool]$Reconnect;coopFailureFixture=[bool]$CoopFailure;addedRttMs=$LatencyMs;oneWayJitterMs=$JitterMs;reports=$reports;historyPersistence=$true;singlePlayerRankingsPreserved=$true;internetTest=$false;
        executableSha256=$reports[0].engineSha256;assetManifestSha256=(Get-FileHash -LiteralPath (Join-Path $Assets 'manifest.json')).Hash} | ConvertTo-Json -Depth 12 | Set-Content (Join-Path $run 'verification.json') -Encoding utf8
    if($CoopFailure){Copy-Item -LiteralPath (Join-Path $run 'verification.json') -Destination (Join-Path $PSScriptRoot 'build\network-tests\coop-failure-verification.json')}
    Write-Output "Two real C++ clients / Go TCP relay / $Mode gameplay passed (added RTT=$LatencyMs ms, jitter=$JitterMs ms). Reports: $run"
} finally {
    # Only our exact child processes, never another tester's client/server.
    foreach($process in @($guestProcess,$hostProcess,$proxyProcess)){if($process -and -not $process.HasExited){Stop-Process -Id $process.Id -ErrorAction SilentlyContinue}}
}
