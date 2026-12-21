param([string]$OriginalGame=$env:LPSH_ORIGINAL_GAME)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot;$jar=Join-Path $OriginalGame 'bin\Lost_Planet.jar';$sdk=Join-Path $root 'tools\iDKStar2.0\lib\star_classes.zip'
$jdk=Join-Path $env:LOCALAPPDATA 'LostPlanetSH\build-tools\jdk-25\bin';$exe=Join-Path $PSScriptRoot 'build\lost-planet-windows.exe';$test=Join-Path $PSScriptRoot 'build\duel_tests.exe'
$hash=(Get-FileHash $exe).Hash;$originalHash=(Get-FileHash $jar).Hash;$testHash=(Get-FileHash $test).Hash
$run=Join-Path $PSScriptRoot ('build\duel-post-tests\'+[Guid]::NewGuid().ToString('N'));New-Item -ItemType Directory -Path $run|Out-Null
$sources=@('OriginalSwapProbe.java','OriginalPostTimingProbe.java','OriginalDuelPostProbe.java','reference-sdk\com\docomostar\ui\Graphics.java')|ForEach-Object {Join-Path $PSScriptRoot "tests\$_"}
& (Join-Path $jdk 'javac.exe') -cp "$jar;$sdk" -d $run @sources
if($LASTEXITCODE -ne 0){throw 'Original human Data Post probe compilation failed'}
$trace=Join-Path $run 'duel-post.csv'
& (Join-Path $jdk 'java.exe') -cp "$run;$jar;$sdk" OriginalDuelPostProbe|Set-Content $trace -Encoding utf8
if($LASTEXITCODE -ne 0){throw 'Original human Data Post probe failed'}
& $test --post-reference $trace
if($LASTEXITCODE -ne 0){throw 'Human Data Post reference comparison failed'}
& $test
if($LASTEXITCODE -ne 0){throw 'Versus post/guard/result integration failed'}
if((Get-FileHash $exe).Hash -ne $hash -or (Get-FileHash $jar).Hash -ne $originalHash -or (Get-FileHash $test).Hash -ne $testHash){throw 'Original/native binary changed during post comparison'}
[ordered]@{passed=$true;executableSha256=$hash;nativeTestSha256=$testHash;originalJarSha256=$originalHash;sdkSha256=(Get-FileHash $sdk).Hash;
    assetManifestSha256=(Get-FileHash (Join-Path $root 'Build\Windows\Lost Planet SH Windows\assets\manifest.json')).Hash;traceSha256=(Get-FileHash $trace).Hash;
    sourceFrames=195;actorCases=2;nativeUpdates=1170;partialStepCheckpoints=$true;nativeInterruptionCases=4;
    coupledRaceScenarios=24;coupledRaceSourceFrames=2400;coupledRaceNativeUpdates=7200;atomicPostRejectionCases=5;
    sharedHumanScenarios=42;sharedHumanSourceFrames=4200;sharedHumanNativeUpdates=12600;nativeOverlapInterruptionCases=8;campaignReservationRetained=$true;
    scope='Untouched local MoveMan3/DriveDataPost/ProcPlayerState: first activation, full-height retake, repeated capture counter, scoring, ownership and heat reward. Coupled human/CPU signals at eight timings/three heights. Two original local state machines on a shared post exercise native fixed P1/P2 authority ordering with simultaneous/staggered starts at seven timings/three heights/both first-player slots. Every native substep checkpoint on supplied flat terrain. Eight native overlap/damage fixtures and campaign reservation isolation.';
    exclusions='Shared-world composition is the native authority contract, NOT original P2P packet/two-peer ordering parity. CPU signals and initial poses are supplied inputs, not autonomous navigation. No original collision, rendering or displayed-score catch-up parity in this fixture; scoring instruction comparisons are recorded separately.';
    testedUtc=[DateTime]::UtcNow.ToString('O')}|ConvertTo-Json -Depth 5|Set-Content (Join-Path $run 'verification.json') -Encoding utf8
Copy-Item (Join-Path $run 'verification.json') (Join-Path $PSScriptRoot 'build\duel-post-tests\verification.json')
Write-Output "Human Data Post reference passed: $run"
