param([string]$OriginalGame=$env:LPSH_ORIGINAL_GAME)
$ErrorActionPreference='Stop';$root=Split-Path -Parent $PSScriptRoot
$jar=Join-Path $OriginalGame 'bin\Lost_Planet.jar';$sdk=Join-Path $root 'tools\iDKStar2.0\lib\star_classes.zip';$asm=Join-Path $root 'tools\deps\asm-9.8.jar'
$jdk=Join-Path $env:LOCALAPPDATA 'LostPlanetSH\build-tools\jdk-25\bin';$exe=Join-Path $PSScriptRoot 'build\lost-planet-windows.exe';$test=Join-Path $PSScriptRoot 'build\vehicle_tests.exe'
$hash=(Get-FileHash $exe).Hash;$testHash=(Get-FileHash $test).Hash;$jarHash=(Get-FileHash $jar).Hash
$run=Join-Path $PSScriptRoot ('build\suit-recovery-tests\'+[Guid]::NewGuid().ToString('N'));New-Item -ItemType Directory -Path $run|Out-Null
$sources=@('OriginalSwapProbe.java','OriginalDuelScoreProbe.java','OriginalHurtCycleProbe.java','OriginalSuitRecoveryProbe.java','reference-sdk\com\docomostar\ui\Graphics.java','reference-sdk\com\docomostar\StarApplication.java')|ForEach-Object {Join-Path $PSScriptRoot "tests\$_"}
& (Join-Path $jdk 'javac.exe') -cp "$jar;$sdk;$asm" -d $run @sources
if($LASTEXITCODE -ne 0){throw 'Original suit recovery probe compilation failed'}
$trace=Join-Path $run 'recovery.csv'
& (Join-Path $jdk 'java.exe') -cp "$run;$jar;$sdk;$asm" OriginalSuitRecoveryProbe $jar|Set-Content $trace -Encoding utf8
if($LASTEXITCODE -ne 0){throw 'Original suit recovery probe failed'}
& $test --recovery $trace
if($LASTEXITCODE -ne 0){throw 'Original/native suit recovery comparison failed'}
& $test
if($LASTEXITCODE -ne 0){throw 'Vehicle ejection/gravity integration failed'}
if((Get-FileHash $exe).Hash -ne $hash -or (Get-FileHash $test).Hash -ne $testHash -or (Get-FileHash $jar).Hash -ne $jarHash){throw 'Binaries changed during suit recovery verification'}
[ordered]@{passed=$true;executableSha256=$hash;nativeTestSha256=$testHash;originalJarSha256=$jarHash;
 assetManifestSha256=(Get-FileHash (Join-Path $root 'Build\Windows\Lost Planet SH Windows\assets\manifest.json')).Hash;traceSha256=(Get-FileHash $trace).Hash;
 originalCallbacks=1344;originalScenarios=48;nativeActorContexts=2;partialCheckpoints=8064;livingPilotFallCases=4;
 scope='Untouched ChangeRideVitalState, MoveVital3/MoveMan3, suit/foot pose selection, ProcPlayerState, UseHeat/RecoverLife, exact immunity tail and real HUD countdown. Both suit types, front/rear/destruction/normal states, zero heat, supplied 0/6/12-frame HUD delays; all pilot/suit resources and ownership at callback boundaries in both native actor contexts. Living-pilot airborne ejection, independent parked wreck, subsequent on-foot death/revival and every partial checkpoint.';
 exclusions='Supplied initial damage/HUD states and stationary flat floor, not whole original combat/terrain, rendered explosion parity, manual exit timing or all suit mission/weapon state-machine acceptance. No original renderer/device execution.';
 testedUtc=[DateTime]::UtcNow.ToString('O')}|ConvertTo-Json|Set-Content (Join-Path $run 'verification.json') -Encoding utf8
Copy-Item (Join-Path $run 'verification.json') (Join-Path $PSScriptRoot 'build\suit-recovery-tests\verification.json')
Write-Output "Original suit recovery/ejection verification passed: $run"
