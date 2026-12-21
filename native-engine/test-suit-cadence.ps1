param([string]$OriginalGame=$env:LPSH_ORIGINAL_GAME)
$ErrorActionPreference='Stop';$root=Split-Path -Parent $PSScriptRoot
$jar=Join-Path $OriginalGame 'bin\Lost_Planet.jar';$sdk=Join-Path $root 'tools\iDKStar2.0\lib\star_classes.zip';$jdk=Join-Path $env:LOCALAPPDATA 'LostPlanetSH\build-tools\jdk-25\bin'
$exe=Join-Path $PSScriptRoot 'build\lost-planet-windows.exe';$test=Join-Path $PSScriptRoot 'build\vehicle_tests.exe'
$hash=(Get-FileHash $exe).Hash;$testHash=(Get-FileHash $test).Hash;$jarHash=(Get-FileHash $jar).Hash
$run=Join-Path $PSScriptRoot ('build\suit-cadence-tests\'+[Guid]::NewGuid().ToString('N'));New-Item -ItemType Directory -Path $run|Out-Null
$sources=@('OriginalSwapProbe.java','OriginalSuitCadenceProbe.java','reference-sdk\com\docomostar\ui\Graphics.java','reference-sdk\com\docomostar\StarApplication.java')|ForEach-Object {Join-Path $PSScriptRoot "tests\$_"}
& (Join-Path $jdk 'javac.exe') -cp "$jar;$sdk" -d $run @sources
if($LASTEXITCODE -ne 0){throw 'Original suit cadence probe compilation failed'}
$trace=Join-Path $run 'cadence.csv'
& (Join-Path $jdk 'java.exe') -cp "$run;$jar;$sdk" OriginalSuitCadenceProbe|Set-Content $trace -Encoding utf8
if($LASTEXITCODE -ne 0){throw 'Original suit cadence probe failed'}
& $test --cadence $trace
if($LASTEXITCODE -ne 0){throw 'Original/native suit cadence differs'}
if((Get-FileHash $exe).Hash -ne $hash -or (Get-FileHash $test).Hash -ne $testHash -or (Get-FileHash $jar).Hash -ne $jarHash){throw 'Binaries changed during suit cadence verification'}
[ordered]@{passed=$true;executableSha256=$hash;nativeTestSha256=$testHash;originalJarSha256=$jarHash;
 assetManifestSha256=(Get-FileHash (Join-Path $root 'Build\Windows\Lost Planet SH Windows\assets\manifest.json')).Hash;traceSha256=(Get-FileHash $trace).Hash;
 originalCallbacks=600;sequences=10;nativeActorContexts=2;partialCheckpoints=3600;
 scope='Untouched transfer/request/state dispatch and full original GameProc weapon tail: held right/both triggers, ammo exhaustion, early exit/remount, independently cooling arms, supplied front-hurt interruption and pause/resume. Both suit types and native actors; emitted shot side, ammunition, shared firing lock, per-arm readiness and every partial checkpoint.';
 exclusions='Original shot requests supply the inspected emission reset (ammo decrement, shot age zero, unready) rather than invoking original projectile integration. Supplied initial injury/pause schedules and stationary floor; no full original combat, GPU, aiming or off-grid original-input acceptance. Readiness rather than unbounded source shot-age counters is compared.';
 testedUtc=[DateTime]::UtcNow.ToString('O')}|ConvertTo-Json|Set-Content (Join-Path $run 'verification.json') -Encoding utf8
Copy-Item (Join-Path $run 'verification.json') (Join-Path $PSScriptRoot 'build\suit-cadence-tests\verification.json')
Write-Output "Original suit firing/arm cadence passed: $run"
