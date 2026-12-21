param([switch]$Coop,[string]$Baseline='')
$ErrorActionPreference='Stop'
$category=if($Coop){'coop-route-tests'}else{'route-tests'};$root=Join-Path $PSScriptRoot ('build\'+$category)
if(-not $Baseline){foreach($candidate in Get-ChildItem -LiteralPath $root -Directory | Sort-Object LastWriteTime -Descending){
    $file=Join-Path $candidate.FullName 'verification.json';if(-not(Test-Path -LiteralPath $file)){continue};$report=Get-Content $file -Raw | ConvertFrom-Json
    if($report.complete -and [bool]$report.coop -eq [bool]$Coop){$Baseline=$candidate.FullName;break}
}}
if(-not $Baseline){throw 'Supply a complete accepted campaign tape baseline'}
$run=Join-Path $root ([Guid]::NewGuid().ToString('N'));New-Item -ItemType Directory -Path $run | Out-Null
$assets=Join-Path (Split-Path -Parent $PSScriptRoot) 'Build\Windows\Lost Planet SH Windows\assets'
$test=Join-Path $PSScriptRoot 'build\golden_routes_tests.exe';$application=Join-Path $PSScriptRoot 'build\lost-planet-windows.exe';$hash=(Get-FileHash $application).Hash
& $test $assets $Baseline $run
if($LASTEXITCODE -ne 0){throw "Accepted campaign tape regression failed: $run"}
$records=@(Get-Content (Join-Path $run 'report.json') -Raw | ConvertFrom-Json)
if($records.Count -ne 36 -or @($records | Where-Object {-not $_.completed -or -not $_.acceptedTapeReplay -or -not $_.checkpointReplayMatches -or $_.forcedStateEdits}).Count){throw 'Incomplete accepted-tape regression'}
if((Get-FileHash $application).Hash -ne $hash){throw 'Application changed during route regression'}
[ordered]@{executableSha256=$hash;testSha256=(Get-FileHash $test).Hash;assetManifestSha256=(Get-FileHash (Join-Path $assets 'manifest.json')).Hash;
    gameplaySha256=$records[0].gameplaySha256;complete=$true;completedRoutes=36;totalRoutes=36;coop=[bool]$Coop;acceptedTapeReplay=$true;
    baselineReportSha256=(Get-FileHash (Join-Path $Baseline 'verification.json')).Hash;expectedStateUpgrade='Schema 15 to 16: schema number plus unused default Cyclops component only; no existing gameplay fields excluded';
    networkTest=$false;internetTest=$false;originalGameComparison=$false;forcedStateEdits=$false;routes=$records | Select-Object mission,completed,ticks,checkpointReplayMatches,resultContinuation} |
    ConvertTo-Json -Depth 6 | Set-Content -LiteralPath (Join-Path $run 'verification.json') -Encoding utf8
Copy-Item -LiteralPath (Join-Path $run 'verification.json') -Destination (Join-Path $root 'verification.json')
Write-Output "All 36 accepted ordinary-input routes/checkpoints/results replay identically: $run"
