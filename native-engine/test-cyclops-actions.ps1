param([string]$OriginalGame=$env:LPSH_ORIGINAL_GAME)
$ErrorActionPreference='Stop';$root=Split-Path -Parent $PSScriptRoot
$jar=Join-Path $OriginalGame 'bin\Lost_Planet.jar';$sdk=Join-Path $root 'tools\iDKStar2.0\lib\star_classes.zip';$desktop=Join-Path $root 'tools\opendoja-lpsh-0.2.5.jar'
$jdk=Join-Path $env:LOCALAPPDATA 'LostPlanetSH\build-tools\jdk-25\bin';$exe=Join-Path $PSScriptRoot 'build\lost-planet-windows.exe';$test=Join-Path $PSScriptRoot 'build\cyclops_tests.exe'
$hash=(Get-FileHash $exe).Hash;$jarHash=(Get-FileHash $jar).Hash;$testHash=(Get-FileHash $test).Hash
$run=Join-Path $PSScriptRoot ('build\cyclops-action-tests\'+[Guid]::NewGuid().ToString('N'));New-Item -ItemType Directory -Path $run|Out-Null
$sources=@('OriginalSwapProbe.java','OriginalCyclopsActionProbe.java','reference-sdk\com\docomostar\ui\Graphics.java','reference-sdk\com\docomostar\ui\util3d\Transform.java','reference-sdk\com\docomostar\ui\util3d\FastMath.java','reference-sdk\com\docomostar\ui\util3d\Vector3D.java')|ForEach-Object {Join-Path $PSScriptRoot "tests\$_"}
& (Join-Path $jdk 'javac.exe') -cp "$jar;$sdk" -d $run @sources
if($LASTEXITCODE -ne 0){throw 'Cyclops action oracle compilation failed'}
$trace=Join-Path $run 'actions.jsonl'
& (Join-Path $jdk 'java.exe') '-Djava.awt.headless=true' -cp "$run;$jar;$sdk;$desktop" OriginalCyclopsActionProbe | Set-Content $trace -Encoding utf8
if($LASTEXITCODE -ne 0){throw 'Original Cyclops action probe failed'}
& $test --actions $trace
if($LASTEXITCODE -ne 0){throw 'Cyclops action reference differs'}
& $test
if($LASTEXITCODE -ne 0){throw 'Cyclops action/guard/recovery integration failed'}
if((Get-FileHash $jar).Hash -ne $jarHash -or (Get-FileHash $exe).Hash -ne $hash -or (Get-FileHash $test).Hash -ne $testHash){throw 'Original/native binary changed during comparison'}
[ordered]@{passed=$true;executableSha256=$hash;nativeTestSha256=$testHash;originalJarSha256=$jarHash;sdkSha256=(Get-FileHash $sdk).Hash;desktopMathSha256=(Get-FileHash $desktop).Hash;
    assetManifestSha256=(Get-FileHash (Join-Path $root 'Build\Windows\Lost Planet SH Windows\assets\manifest.json')).Hash;traceSha256=(Get-FileHash $trace).Hash;
    originalActionCases=336;nativeUpdates=1008;originalPerceptionCases=200;partialStepCheckpoints=$true;
    scope='Ten original Cyclops action callbacks at supplied frame/yaw/open/floor/target states; source-endpoint position, bearing, roll, active/vulnerability/recovery state, and native partial-step continuation. Original live order detection at cone, 3D range, found/hit and release-hysteresis boundaries.';
    exclusions='Supplied flat/missing-floor and no-wall adapters, pinned desktop matrix math, cooling shots, silent collision-pose setters. Not proprietary SDK math, authored-arena action chains, rendering/attachment or complete target/ownership parity.';
    testedUtc=[DateTime]::UtcNow.ToString('O')}|ConvertTo-Json -Depth 5|Set-Content (Join-Path $run 'verification.json') -Encoding utf8
Copy-Item (Join-Path $run 'verification.json') (Join-Path $PSScriptRoot 'build\cyclops-action-tests\verification.json')
Write-Output "Original Cyclops actions passed: $run"
