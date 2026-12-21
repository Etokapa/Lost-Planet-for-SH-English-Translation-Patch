param([string]$OriginalGame=$env:LPSH_ORIGINAL_GAME)
$ErrorActionPreference='Stop';$root=Split-Path -Parent $PSScriptRoot
$jar=Join-Path $OriginalGame 'bin\Lost_Planet.jar';$sdk=Join-Path $root 'tools\iDKStar2.0\lib\star_classes.zip';$desktop=Join-Path $root 'tools\opendoja-lpsh-0.2.5.jar'
$jdk=Join-Path $env:LOCALAPPDATA 'LostPlanetSH\build-tools\jdk-25\bin';$exe=Join-Path $PSScriptRoot 'build\lost-planet-windows.exe';$test=Join-Path $PSScriptRoot 'build\cpu_rival_tests.exe'
$hash=(Get-FileHash $exe).Hash;$jarHash=(Get-FileHash $jar).Hash;$testHash=(Get-FileHash $test).Hash
$run=Join-Path $PSScriptRoot ('build\cpu-motion-tests\'+[Guid]::NewGuid().ToString('N'));New-Item -ItemType Directory -Path $run|Out-Null
$sources=@('OriginalSwapProbe.java','OriginalCpuMotionProbe.java','reference-sdk\com\docomostar\ui\Graphics.java','reference-sdk\com\docomostar\ui\util3d\Transform.java','reference-sdk\com\docomostar\ui\util3d\FastMath.java','reference-sdk\com\docomostar\ui\util3d\Vector3D.java')|ForEach-Object {Join-Path $PSScriptRoot "tests\$_"}
& (Join-Path $jdk 'javac.exe') -cp "$jar;$sdk" -d $run @sources
if($LASTEXITCODE -ne 0){throw 'CPU motion oracle compilation failed'}
$trace=Join-Path $run 'motion.jsonl'
& (Join-Path $jdk 'java.exe') '-Djava.awt.headless=true' -cp "$run;$jar;$sdk;$desktop" OriginalCpuMotionProbe|Set-Content $trace -Encoding utf8
if($LASTEXITCODE -ne 0){throw 'Original CPU motion oracle failed'}
& $test --motion $trace
if($LASTEXITCODE -ne 0){throw 'CPU motion differs from original'}
if((Get-FileHash $jar).Hash -ne $jarHash -or (Get-FileHash $exe).Hash -ne $hash -or (Get-FileHash $test).Hash -ne $testHash){throw 'Original/native binary changed during CPU comparison'}
[ordered]@{passed=$true;executableSha256=$hash;nativeTestSha256=$testHash;originalJarSha256=$jarHash;sdkSha256=(Get-FileHash $sdk).Hash;desktopMathSha256=(Get-FileHash $desktop).Hash;
    assetManifestSha256=(Get-FileHash (Join-Path $root 'Build\Windows\Lost Planet SH Windows\assets\manifest.json')).Hash;traceSha256=(Get-FileHash $trace).Hash;
    originalCollisionCases=360;originalActionCases=180;nativeUpdates=540;partialStepCheckpoints=$true;persistentPostNativeTicks=12;livePoseStates=180;
    scope='Untouched DCpuCollisionWall with both vertical accumulators, supplied axis-wall/floor/boundary states, plus live advance/strafe/retreat/post action callbacks. Native Campaign.tick actor-1 position, yaw, height/latches, action completion, pose/relative-angle/walk-counter submission and every substep checkpoint.';
    exclusions='Supplied planar queries and pinned desktop matrix/axis-normal adapters, not proprietary SDK math, full authored-terrain action chains, composite poses, hurt/death/respawn or offscreen accounting.';
    testedUtc=[DateTime]::UtcNow.ToString('O')}|ConvertTo-Json -Depth 5|Set-Content (Join-Path $run 'verification.json') -Encoding utf8
Copy-Item (Join-Path $run 'verification.json') (Join-Path $PSScriptRoot 'build\cpu-motion-tests\verification.json')
Write-Output "Original CPU movement passed: $run"
