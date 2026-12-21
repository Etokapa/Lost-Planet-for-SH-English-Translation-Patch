param([string]$Assets='', [switch]$RequireComplete, [ValidateRange(1,8)][int]$Workers=4, [switch]$ChapterBatches, [switch]$Coop)
$ErrorActionPreference='Stop'
if(-not $Assets){$Assets=Join-Path (Split-Path -Parent $PSScriptRoot) 'Build\Windows\Lost Planet SH Windows\assets'}
$category=if($Coop){'coop-route-tests'}else{'route-tests'}
$directory=Join-Path $PSScriptRoot ('build\'+$category+'\'+[Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $directory | Out-Null
$application=Join-Path $PSScriptRoot 'build\lost-planet-windows.exe'
$test=Join-Path $PSScriptRoot 'build\routes_tests.exe'
$engineHash=(Get-FileHash -LiteralPath $application).Hash
$testHash=(Get-FileHash -LiteralPath $test).Hash
$batches=@();$first=1;$chapter=1
foreach($count in @(4,3,4,4,5,4,6,6)){
    if($ChapterBatches){
        $batch=Join-Path $directory "chapter-$chapter";New-Item -ItemType Directory -Path $batch | Out-Null
        $batches+=@{first=$first;last=$first+$count-1;count=$count;directory=$batch;process=$null}
    }else{
        # Each route owns its simulation/RNG/records. Separate the slow terrain
        # routes so two unresolved stages do not serialize an entire chapter.
        for($stage=1;$stage -le $count;$stage++){
            $batch=Join-Path $directory "mission-$chapter-$stage";New-Item -ItemType Directory -Path $batch | Out-Null
            $batches+=@{first=$first+$stage-1;last=$first+$stage-1;count=1;directory=$batch;process=$null}
        }
    }
    $first+=$count;++$chapter
}
$active=@();$next=0;$done=0;$deadline=[DateTime]::UtcNow.AddMinutes(10)
try{
    while($done -lt $batches.Count){
        while($active.Count -lt $Workers -and $next -lt $batches.Count){
            $batch=$batches[$next++];$arguments=@(('"'+$Assets+'"'),$batch.first,$batch.last,('"'+$batch.directory+'"'))
            if($Coop){$arguments+='--coop'}
            $batch.process=Start-Process -FilePath $test -ArgumentList $arguments -PassThru -WindowStyle Hidden `
                -RedirectStandardOutput (Join-Path $batch.directory 'routes.log') -RedirectStandardError (Join-Path $batch.directory 'error.log')
            $active+=,$batch
        }
        if([DateTime]::UtcNow -gt $deadline){throw 'Route batch deadline exceeded'}
        $finished=@($active | Where-Object {$_.process.HasExited})
        foreach($batch in $finished){
            if($batch.process.ExitCode -notin @(0,1)){throw "Route process failed: $($batch.directory)"}
            $report=Join-Path $batch.directory 'report.json'
            if(-not(Test-Path -LiteralPath $report)){throw "Route batch did not finish its report: $($batch.directory)"}
            if(@(Get-Content -LiteralPath $report -Raw | ConvertFrom-Json).Count -ne $batch.count){throw 'Route batch report is incomplete'}
            Get-Content -LiteralPath (Join-Path $batch.directory 'routes.log') | Tee-Object -FilePath (Join-Path $directory 'routes.log') -Append
            # Move only this newly created batch's generated records, retaining
            # their exact bytes and the established top-level report paths.
            foreach($file in Get-ChildItem -LiteralPath $batch.directory -File){
                if($file.Name -match '^[1-8]-[1-6]-(inputs|result)\.json$'){Move-Item -LiteralPath $file.FullName -Destination (Join-Path $directory $file.Name)}
            }
            ++$done
        }
        $finishedIds=@($finished | ForEach-Object {$_.process.Id})
        $active=@($active | Where-Object {$_.process.Id -notin $finishedIds})
        if(-not $finished.Count){Start-Sleep -Milliseconds 100}
    }
}finally{
    # Exact owned children only; never stop a tester's game or another sweep.
    foreach($batch in $batches){if($batch.process -and -not $batch.process.HasExited){Stop-Process -Id $batch.process.Id -ErrorAction SilentlyContinue}}
}
# Preserve the C++ JSON payload rather than reformatting floating point states.
$parts=foreach($batch in $batches){$text=(Get-Content -LiteralPath (Join-Path $batch.directory 'report.json') -Raw).Trim();$text.Substring(1,$text.Length-2)}
('['+($parts -join ',')+']') | Set-Content -LiteralPath (Join-Path $directory 'report.json') -Encoding utf8
# Incomplete normal routes are known acceptance gaps, never forced passes.
# A crash, replay failure, missing record or mixed asset build is still fatal.
$records=@(Get-Content -LiteralPath (Join-Path $directory 'report.json') -Raw | ConvertFrom-Json)
if($records.Count -ne 36 -or @($records | Where-Object {-not $_.recordedInputReplay -or -not $_.checkpointReplayMatches -or $_.forcedStateEdits -or $_.assisted}).Count){throw 'Route recording/replay validation failed'}
if(@($records.gameplaySha256 | Sort-Object -Unique).Count -ne 1){throw 'Route gameplay assets changed during the sweep'}
if((Get-FileHash -LiteralPath $application).Hash -ne $engineHash -or (Get-FileHash -LiteralPath $test).Hash -ne $testHash){throw 'A route executable changed during the sweep'}
$summary=[ordered]@{executableSha256=$engineHash;testSha256=$testHash;assetManifestSha256=(Get-FileHash (Join-Path $Assets 'manifest.json')).Hash;
    gameplaySha256=$records[0].gameplaySha256;testedUtc=[DateTime]::UtcNow.ToString('O');complete=(@($records | Where-Object {$_.completed}).Count -eq 36);
    completedRoutes=@($records | Where-Object {$_.completed}).Count;totalRoutes=36;parallelWorkers=$Workers;coop=[bool]$Coop;networkTest=$false;forcedStateEdits=$false;originalGameComparison=$false;internetTest=$false;
    routes=@($records | Select-Object mission,completed,ticks,kills,posts,health,heat,routeStrategy,attempts,recordedInputReplay,checkpointReplayMatches,finalStateSha256,inputSha256)}
$json=$summary | ConvertTo-Json -Depth 8
$json | Set-Content -LiteralPath (Join-Path $directory 'verification.json') -Encoding utf8
$json | Set-Content -LiteralPath (Join-Path $PSScriptRoot ('build\'+$category+'\verification.json')) -Encoding utf8
Write-Output "Ordinary-input routes: $($summary.completedRoutes)/36; all recorded-input/checkpoint continuations match. $directory"
if($RequireComplete -and -not $summary.complete){throw 'Normal campaign-route acceptance remains incomplete'}
$global:LASTEXITCODE=0
