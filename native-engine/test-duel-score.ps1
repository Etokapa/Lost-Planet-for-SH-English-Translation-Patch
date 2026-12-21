param([string]$OriginalGame=$env:LPSH_ORIGINAL_GAME)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot;$jar=Join-Path $OriginalGame 'bin\Lost_Planet.jar';$sdk=Join-Path $root 'tools\iDKStar2.0\lib\star_classes.zip';$asm=Join-Path $root 'tools\deps\asm-9.8.jar'
$jdk=Join-Path $env:LOCALAPPDATA 'LostPlanetSH\build-tools\jdk-25\bin';$exe=Join-Path $PSScriptRoot 'build\lost-planet-windows.exe';$test=Join-Path $PSScriptRoot 'build\duel_tests.exe'
$hash=(Get-FileHash $exe).Hash;$originalHash=(Get-FileHash $jar).Hash;$testHash=(Get-FileHash $test).Hash
$run=Join-Path $PSScriptRoot ('build\duel-score-tests\'+[Guid]::NewGuid().ToString('N'));New-Item -ItemType Directory -Path $run|Out-Null
$sources=@('OriginalSwapProbe.java','OriginalDuelScoreProbe.java','OriginalDuelRespawnProbe.java','reference-sdk\com\docomostar\ui\Graphics.java','reference-sdk\com\docomostar\ui\util3d\Transform.java','reference-sdk\com\docomostar\ui\util3d\FastMath.java','reference-sdk\com\docomostar\ui\util3d\Vector3D.java')|ForEach-Object {Join-Path $PSScriptRoot "tests\$_"}
& (Join-Path $jdk 'javac.exe') -cp "$jar;$sdk;$asm" -d $run @sources
if($LASTEXITCODE -ne 0){throw 'Original duel score probe compilation failed'}
$trace=Join-Path $run 'duel-score.csv'
& (Join-Path $jdk 'java.exe') -cp "$run;$jar;$sdk;$asm" OriginalDuelScoreProbe $jar|Set-Content $trace -Encoding utf8
if($LASTEXITCODE -ne 0){throw 'Original duel score instruction probe failed'}
& $test --score-reference $trace
if($LASTEXITCODE -ne 0){throw 'Original duel score comparison failed'}
$respawnTrace=Join-Path $run 'respawn.csv'
& (Join-Path $jdk 'java.exe') -cp "$run;$jar;$sdk" OriginalDuelRespawnProbe|Set-Content $respawnTrace -Encoding utf8
if($LASTEXITCODE -ne 0){throw 'Original duel respawn probe failed'}
& $test --respawn-reference $respawnTrace
if($LASTEXITCODE -ne 0){throw 'Original duel respawn comparison failed'}
& $test
if($LASTEXITCODE -ne 0){throw 'Duel score/post/guard/result integration failed'}
if((Get-FileHash $exe).Hash -ne $hash -or (Get-FileHash $jar).Hash -ne $originalHash -or (Get-FileHash $test).Hash -ne $testHash){throw 'Original/native binary changed during scoring comparison'}
[ordered]@{passed=$true;executableSha256=$hash;nativeTestSha256=$testHash;originalJarSha256=$originalHash;sdkSha256=(Get-FileHash $sdk).Hash;
    assetManifestSha256=(Get-FileHash (Join-Path $root 'Build\Windows\Lost Planet SH Windows\assets\manifest.json')).Hash;traceSha256=(Get-FileHash $trace).Hash;
    originalInstructionFrames=576;actorCases=2;nativeUpdates=3456;partialStepCheckpoints=$true;presentationClockRates=@(30,60,144,1000);nativeResultSettlement=$true;
    originalRespawnFrames=600;nativeRespawnUpdates=3600;respawnTraceSha256=(Get-FileHash $respawnTrace).Hash;respawnResourcePreservation=$true;
    nativeGetupInterruptionCases=4;respawnAtomicRejectionCases=3;
    originalScoreAuditClasses=79;originalScoreWrites=15;originalReflectiveFieldWrites=0;
    scoreWriteOrigins=@(Get-Content $trace|Where-Object {$_.StartsWith('scoreWrite,')});
    originalEnemyCreditCases=24;originalRivalProxyCases=24;nativePlayerDeathScoringCases=8;nativeMutualDeathDraw=$true;
    originalScoreStageOrder=$true;comboRaceScenarios=72;comboRaceSourceFrames=432;comboRaceNativeUpdates=5184;nativeCoupledProjectileCases=16;nativeComboInterruptionRejections=2;scoreFrameTransactionMs=100;
    scope='79-class/15-writer score audit; original enemy damage boundary and rival proxy controls. Original DriveOnMain stage order is audited. Copied original hit/combo/display/scene-303-settlement blocks compose 72 supplied-event races: both native actors and event orders, previous bank/expiry, kills, damage/death and final settlement. Sixteen actual native projectile-kill/player-hit simulations include final-frame cases and every substep checkpoint. Existing respawn, resource, player-death/draw and atomic-state checks remain required.';
    exclusions='Composed scoring instruction references with supplied events, not original full-world combat or the full judge/scene-transition path. Quarter-turn camera adapters; rival proxy HP does not model independent native player HP. No GPU, all enemy archetypes, neutral-enemy friendly fire or remote arrival-order acceptance. Original JAR unchanged; production stays maintained C++.';
    testedUtc=[DateTime]::UtcNow.ToString('O')}|ConvertTo-Json -Depth 5|Set-Content (Join-Path $run 'verification.json') -Encoding utf8
Copy-Item (Join-Path $run 'verification.json') (Join-Path $PSScriptRoot 'build\duel-score-tests\verification.json')
Write-Output "Original duel score instructions passed: $run"
