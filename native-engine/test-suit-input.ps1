param([string]$OriginalGame=$env:LPSH_ORIGINAL_GAME)
$ErrorActionPreference='Stop';$root=Split-Path -Parent $PSScriptRoot
$jar=Join-Path $OriginalGame 'bin\Lost_Planet.jar';$sdk=Join-Path $root 'tools\iDKStar2.0\lib\star_classes.zip';$jdk=Join-Path $env:LOCALAPPDATA 'LostPlanetSH\build-tools\jdk-25\bin'
$exe=Join-Path $PSScriptRoot 'build\lost-planet-windows.exe';$test=Join-Path $PSScriptRoot 'build\vehicle_tests.exe'
$hash=(Get-FileHash $exe).Hash;$testHash=(Get-FileHash $test).Hash;$jarHash=(Get-FileHash $jar).Hash
$run=Join-Path $PSScriptRoot ('build\suit-input-tests\'+[Guid]::NewGuid().ToString('N'));New-Item -ItemType Directory -Path $run|Out-Null
$sources=@('OriginalSwapProbe.java','OriginalSuitInputProbe.java','reference-sdk\com\docomostar\ui\Graphics.java','reference-sdk\com\docomostar\StarApplication.java')|ForEach-Object {Join-Path $PSScriptRoot "tests\$_"}
& (Join-Path $jdk 'javac.exe') -cp "$jar;$sdk" -d $run @sources
if($LASTEXITCODE -ne 0){throw 'Original suit input probe compilation failed'}
$trace=Join-Path $run 'inputs.csv'
& (Join-Path $jdk 'java.exe') -cp "$run;$jar;$sdk" OriginalSuitInputProbe|Set-Content $trace -Encoding utf8
if($LASTEXITCODE -ne 0){throw 'Original suit input probe failed'}
& $test --inputs $trace
if($LASTEXITCODE -ne 0){throw 'Original/native suit input ordering differs'}
if((Get-FileHash $exe).Hash -ne $hash -or (Get-FileHash $test).Hash -ne $testHash -or (Get-FileHash $jar).Hash -ne $jarHash){throw 'Binaries changed during suit input verification'}
[ordered]@{passed=$true;executableSha256=$hash;nativeTestSha256=$testHash;originalJarSha256=$jarHash;
 assetManifestSha256=(Get-FileHash (Join-Path $root 'Build\Windows\Lost Planet SH Windows\assets\manifest.json')).Hash;traceSha256=(Get-FileHash $trace).Hash;
 originalCases=416;nativeContexts=1664;nativeEdgeCases=12;
 scope='Untouched suit transfer followed by foot/suit request dispatch: thirteen supplied states, HUD busy/free, one/two weapons, nearby ground pickup and combined fire/left-arm inputs. Both native players and suit types, actual projectile role, interrupted on-foot state and checkpoint continuation. Actor post action/reservation clears while committed auto-rise continues. Native-only one-press revival retains priority; boarding cancels a release-frame grenade and cannot occur in a late post-movement pass. Last-substep hurt/HUD exit gates and no second transfer after automatic ejection.';
 exclusions='Supplied stationary source inputs; not original full movement/camera, parked arm cooldown, authored-terrain, complete suit state machine or GPU acceptance. Source shot requests are compared with native emitted shots, not original projectile integration.';
 testedUtc=[DateTime]::UtcNow.ToString('O')}|ConvertTo-Json|Set-Content (Join-Path $run 'verification.json') -Encoding utf8
Copy-Item (Join-Path $run 'verification.json') (Join-Path $PSScriptRoot 'build\suit-input-tests\verification.json')
Write-Output "Original suit input ordering passed: $run"
