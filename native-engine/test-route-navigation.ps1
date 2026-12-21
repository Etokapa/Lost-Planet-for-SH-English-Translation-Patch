param([string]$Assets='')
$ErrorActionPreference='Stop'
if(-not $Assets){$Assets=Join-Path (Split-Path -Parent $PSScriptRoot) 'Build\Windows\Lost Planet SH Windows\assets'}
$directory=Join-Path $PSScriptRoot ('build\route-navigation-tests\'+[Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $directory|Out-Null
$exe=Join-Path $PSScriptRoot 'build\lost-planet-windows.exe';$test=Join-Path $PSScriptRoot 'build\routes_tests.exe'
$exeHash=(Get-FileHash $exe).Hash;$testHash=(Get-FileHash $test).Hash;$cases=@()
foreach($mode in @('solo','coop')){
    $output=Join-Path $directory $mode;New-Item -ItemType Directory -Path $output|Out-Null
    $arguments=@($Assets,21,21,$output,'--strategy=0');if($mode -eq 'coop'){$arguments+='--coop'}
    & $test @arguments
    if($LASTEXITCODE -ne 0){throw "6-1 ordinary-input navigation unresolved: $mode"}
    $resultFile=Join-Path $output '6-1-result.json';$inputFile=Join-Path $output '6-1-inputs.json'
    $result=Get-Content $resultFile -Raw|ConvertFrom-Json
    if(-not $result.completed -or $result.assisted -or $result.forcedStateEdits -or -not $result.recordedInputReplay -or -not $result.checkpointReplayMatches -or -not $result.resultContinuation -or $result.attempts -ne 1){throw 'Incomplete/untrusted normal-input route evidence'}
    $requests=0;$inputs=Get-Content $inputFile -Raw|ConvertFrom-Json
    foreach($row in $inputs){$commands=@();if($mode -eq 'coop'){$commands+=,($row[0]);$commands+=,($row[1])}else{$commands+=,$row}
        foreach($command in $commands){if($command.Count -ne 6 -or [Math]::Abs($command[0]) -gt 1 -or [Math]::Abs($command[1]) -gt 1 -or [Math]::Abs($command[2]) -gt 1 -or [Math]::Abs($command[5]) -gt 1){throw 'Route contains malformed control axes'}
            if(($command[4] -band 2048) -ne 0){++$requests}}
    }
    if($requests -eq 0){throw 'Expected ordinary hook requests were not exercised'}
    $cases+=@{mode=$mode;completed=$true;ticks=$result.ticks;kills=$result.kills;health=$result.health;anchorRequests=$requests;
        inputFile=$inputFile;inputFileSha256=(Get-FileHash $inputFile).Hash;resultFileSha256=(Get-FileHash $resultFile).Hash;
        nativeStateVersion=$result.nativeStateVersion;gameplaySha256=$result.gameplaySha256;forcedStateEdits=$false;resultContinuation=$true;networkTest=$false}
}
if((Get-FileHash $exe).Hash -ne $exeHash -or (Get-FileHash $test).Hash -ne $testHash){throw 'Build changed during route navigation checks'}
[ordered]@{passed=$true;executableSha256=$exeHash;nativeTestSha256=$testHash;assetManifestSha256=(Get-FileHash (Join-Path $Assets 'manifest.json')).Hash;cases=$cases;
    scope='Chapter 6-1 original authored mission, single strategy, ordinary solo/two-actor input, recorded replay, midpoint checkpoint and host/guest result continuation. Test-only hook aiming owns pitch instead of being overwritten by combat aiming.';
    exclusions='Native determinism and mission integration, not original gameplay comparison, real network or full-campaign acceptance.';
    testedUtc=[DateTime]::UtcNow.ToString('O')}|ConvertTo-Json -Depth 8|Set-Content (Join-Path $directory 'verification.json') -Encoding utf8
Copy-Item (Join-Path $directory 'verification.json') (Join-Path $PSScriptRoot 'build\route-navigation-tests\verification.json')
Write-Output "Ordinary route navigation verification: $directory"
