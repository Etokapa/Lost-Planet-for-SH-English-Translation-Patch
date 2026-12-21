param([switch]$ReuseExisting,[ValidateRange(1024,65480)][int]$BasePort=28550)
$ErrorActionPreference='Stop'
$application=Join-Path $PSScriptRoot 'build\lost-planet-windows.exe'
$engine=(Get-FileHash -LiteralPath $application -Algorithm SHA256).Hash
$assets=Join-Path (Split-Path -Parent $PSScriptRoot) 'Build\Windows\Lost Planet SH Windows\assets'
$manifest=(Get-FileHash -LiteralPath (Join-Path $assets 'manifest.json') -Algorithm SHA256).Hash
$output=Join-Path $PSScriptRoot 'build\reconnect-tests'
New-Item -ItemType Directory -Path $output -Force | Out-Null
$cases=@();$ordinal=0
foreach($mode in @('coop','versus')){foreach($latency in @(50,100,200)){
    $jitter=if($latency -eq 50){10}else{20}
    if(-not $ReuseExisting){
        & (Join-Path $PSScriptRoot 'test-network.ps1') -Mode $mode -Port ($BasePort+10*$ordinal) -LatencyMs $latency -JitterMs $jitter -Reconnect
    }
    $found=$null
    foreach($directory in (Get-ChildItem (Join-Path $PSScriptRoot 'build\network-tests') -Directory | Sort-Object LastWriteTime -Descending)){
        $path=Join-Path $directory.FullName 'verification.json'
        if(-not(Test-Path -LiteralPath $path)){continue}
        $report=Get-Content -LiteralPath $path -Raw | ConvertFrom-Json
        if($report.mode -ne $mode -or -not $report.reconnectTest -or $report.addedRttMs -ne $latency -or $report.oneWayJitterMs -ne $jitter -or $report.reports.Count -ne 2){continue}
        if(@($report.reports | Where-Object {$_.engineSha256 -ne $engine -or -not $_.reconnectVerified -or -not $_.complete -or -not $_.resultContinued}).Count){continue}
        if(-not $report.reports[0].controlledTcpInterruption -or -not $report.historyPersistence -or -not $report.singlePlayerRankingsPreserved){continue}
        $found=[ordered]@{mode=$mode;addedRttMs=$latency;oneWayJitterMs=$jitter;source=$path;sourceSha256=(Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash;report=$report}
        break
    }
    if(-not $found){throw "No matching completed reconnect case: $mode $latency ms"}
    $cases+=$found;$ordinal++
}}
[ordered]@{executableSha256=$engine;assetManifestSha256=$manifest;completedCases=$cases.Count;totalCases=6;cases=$cases;actualSockets=$true;windowedOnly=$true;internetTest=$false;recoveryRequiresRunningApplications=$true} |
    ConvertTo-Json -Depth 18 | Set-Content -LiteralPath (Join-Path $output 'verification.json') -Encoding utf8
Write-Output 'Six windowed TCP recovery cases passed: co-op and Versus at 50/100/200 ms with jitter.'
