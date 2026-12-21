param([string]$OriginalGame=$env:LPSH_ORIGINAL_GAME)
$ErrorActionPreference='Stop'
$jar=Join-Path $OriginalGame 'bin\Lost_Planet.jar';$root=Split-Path -Parent $PSScriptRoot
$sdk=Join-Path $root 'tools\iDKStar2.0\lib\star_classes.zip';$jdk=Join-Path $env:LOCALAPPDATA 'LostPlanetSH\build-tools\jdk-25\bin'
$run=Join-Path $PSScriptRoot ('build\post-timing-tests\'+[Guid]::NewGuid().ToString('N'));New-Item -ItemType Directory -Path $run|Out-Null
$exe=Join-Path $PSScriptRoot 'build\lost-planet-windows.exe';$test=Join-Path $PSScriptRoot 'build\campaign_tests.exe'
$exeHash=(Get-FileHash $exe).Hash;$testHash=(Get-FileHash $test).Hash;$jarHash=(Get-FileHash $jar).Hash
$sources=@('OriginalSwapProbe.java','OriginalPostTimingProbe.java','reference-sdk\com\docomostar\ui\Graphics.java')|ForEach-Object {Join-Path $PSScriptRoot "tests\$_"}
& (Join-Path $jdk 'javac.exe') -cp "$jar;$sdk" -d $run @sources
if($LASTEXITCODE -ne 0){throw 'Post timing probe compilation failed'}
$trace=Join-Path $run 'post.csv'
& (Join-Path $jdk 'java.exe') -cp "$run;$jar;$sdk" OriginalPostTimingProbe|Set-Content $trace -Encoding utf8
if($LASTEXITCODE -ne 0){throw 'Original post timing probe failed'}
& $test --post-timing $trace
if($LASTEXITCODE -ne 0){throw 'Original Data Post clock differs from native'}
$routeTest=Join-Path $PSScriptRoot 'build\routes_tests.exe';$routeHash=(Get-FileHash $routeTest).Hash;$routes=@()
foreach($mode in @('solo','coop')){
    $output=Join-Path $run $mode;New-Item -ItemType Directory -Path $output|Out-Null
    $arguments=@((Join-Path $root 'Build\Windows\Lost Planet SH Windows\assets'),23,23,$output,'--strategy=1');if($mode -eq 'coop'){$arguments+='--coop'}
    & $routeTest @arguments
    if($LASTEXITCODE -ne 0){throw "Data Post mission 6-3 failed ordinary-input integration: $mode"}
    $report=Get-Content (Join-Path $output '6-3-result.json') -Raw|ConvertFrom-Json
    if(-not $report.completed -or $report.forcedStateEdits -or $report.assisted -or -not $report.recordedInputReplay -or -not $report.checkpointReplayMatches -or -not $report.resultContinuation){throw 'Incomplete Data Post mission evidence'}
    $routes+=@{mode=$mode;mission='6-3';completed=$true;ticks=$report.ticks;posts=$report.posts;kills=$report.kills;forcedStateEdits=$false;resultContinuation=$true;networkTest=$false;
        directory=$output;resultFileSha256=(Get-FileHash (Join-Path $output '6-3-result.json')).Hash;inputFileSha256=(Get-FileHash (Join-Path $output '6-3-inputs.json')).Hash}
}
if((Get-FileHash $routeTest).Hash -ne $routeHash){throw 'Route binary changed during post checks'}
if((Get-FileHash $jar).Hash -ne $jarHash -or (Get-FileHash $exe).Hash -ne $exeHash -or (Get-FileHash $test).Hash -ne $testHash){throw 'Original/build changed during Data Post check'}
[ordered]@{passed=$true;executableSha256=$exeHash;nativeTestSha256=$testHash;originalJarSha256=$jarHash;sdkSha256=(Get-FileHash $sdk).Hash;
    assetManifestSha256=(Get-FileHash (Join-Path $root 'Build\Windows\Lost Planet SH Windows\assets\manifest.json')).Hash;traceSha256=(Get-FileHash $trace).Hash;
    sourceFrames=45;nativeUpdates=135;routeTestSha256=$routeHash;gameplayCases=$routes;scope='Untouched MoveMan3, DriveDataPost and ProcPlayerState in original order: activation, stand/idle transition, 24-frame rise, exactly one 200 T-ENG reward. Native approach remains inside the source clock. Normal-input solo/two-actor 6-3 integration, deterministic replay/checkpoint and host/guest result continuation.';
    exclusions='Supplied positioning/HUD/sound; no collision, numerical or rendering parity. Native 30-Hz state sampled at source-frame endpoints, resource delta excludes ordinary baseline heat depletion. Original UpCnt maps to campaign active flag, not Versus capture counter.';
    testedUtc=[DateTime]::UtcNow.ToString('O')}|ConvertTo-Json -Depth 5|Set-Content (Join-Path $run 'verification.json') -Encoding utf8
Copy-Item (Join-Path $run 'verification.json') (Join-Path $PSScriptRoot 'build\post-timing-tests\verification.json')
Write-Output "Original Data Post timing verification: $run"
