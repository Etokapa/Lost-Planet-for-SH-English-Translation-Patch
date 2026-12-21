param([string]$OriginalGame=$env:LPSH_ORIGINAL_GAME)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$jar=Join-Path $OriginalGame 'bin\Lost_Planet.jar';$sdk=Join-Path $root 'tools\iDKStar2.0\lib\star_classes.zip'
$jdk=Join-Path $env:LOCALAPPDATA 'LostPlanetSH\build-tools\jdk-25\bin'
$run=Join-Path $PSScriptRoot ('build\cpu-rival-tests\'+[Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $run|Out-Null
$exe=Join-Path $PSScriptRoot 'build\lost-planet-windows.exe';$test=Join-Path $PSScriptRoot 'build\cpu_rival_tests.exe'
$hash=(Get-FileHash $exe).Hash;$originalHash=(Get-FileHash $jar).Hash
$sources=@('OriginalCpuRivalProbe.java','OriginalSwapProbe.java','OriginalPostTimingProbe.java','OriginalPostReturnProbe.java','reference-sdk\com\docomostar\ui\Graphics.java')|ForEach-Object {Join-Path $PSScriptRoot "tests\$_"}
& (Join-Path $jdk 'javac.exe') -cp "$jar;$sdk" -d $run @sources
if($LASTEXITCODE -ne 0){throw 'Original CPU probe compilation failed'}
$trace=Join-Path $run 'orders.csv'
& (Join-Path $jdk 'java.exe') -cp "$run;$jar;$sdk" OriginalCpuRivalProbe|Set-Content $trace -Encoding utf8
if($LASTEXITCODE -ne 0){throw 'Original CPU order probe failed'}
& $test $trace
if($LASTEXITCODE -ne 0){throw 'CPU request/action/checkpoint comparison failed'}
$postTrace=Join-Path $run 'post-return.csv'
& (Join-Path $jdk 'java.exe') -cp "$run;$jar;$sdk" OriginalPostReturnProbe|Set-Content $postTrace -Encoding utf8
if($LASTEXITCODE -ne 0){throw 'Original CPU post return probe failed'}
& $test --post-return $postTrace
if($LASTEXITCODE -ne 0){throw 'CPU post return/ownership/checkpoint comparison failed'}
if((Get-FileHash $exe).Hash -ne $hash -or (Get-FileHash $jar).Hash -ne $originalHash){throw 'Original/native build changed during comparison'}
[ordered]@{passed=$true;executableSha256=$hash;nativeTestSha256=(Get-FileHash $test).Hash;originalJarSha256=$originalHash;sdkSha256=(Get-FileHash $sdk).Hash;
    assetManifestSha256=(Get-FileHash (Join-Path $root 'Build\Windows\Lost Planet SH Windows\assets\manifest.json')).Hash;
    originalDecisionCases=3200;nativeLiveTicks=1800;traceSha256=(Get-FileHash $trace).Hash;postReturnFrames=204;postReturnNativeUpdates=612;pendingRiseNativeTicks=183;postReturnTraceSha256=(Get-FileHash $postTrace).Hash;
    scope='Untouched original type-30 order selection, purpose-tag/RNG contract and strict delay/camera-distance gates. Native live action sequence/checkpoint continuation on supplied flat terrain. Untouched DriveDataPost CPU return/ownership/display penalty/UpCnt at four initial frame heights, plus every native substep checkpoint. Dedicated moving-CPU physics has separate reference evidence; composite poses, forced states, camera/offscreen policy, overlapping activations and mixed-arena parity remain incomplete.';
    testedUtc=[DateTime]::UtcNow.ToString('O')}|ConvertTo-Json -Depth 6|Set-Content (Join-Path $run 'verification.json') -Encoding utf8
Copy-Item (Join-Path $run 'verification.json') (Join-Path $PSScriptRoot 'build\cpu-rival-tests\verification.json')
Write-Output "CPU order/action reference passed: $run"
