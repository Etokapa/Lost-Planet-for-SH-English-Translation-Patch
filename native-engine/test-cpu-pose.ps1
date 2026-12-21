param([string]$OriginalGame=$env:LPSH_ORIGINAL_GAME)
$ErrorActionPreference='Stop';$root=Split-Path -Parent $PSScriptRoot
$jar=Join-Path $OriginalGame 'bin\Lost_Planet.jar';$sdk=Join-Path $root 'tools\iDKStar2.0\lib\star_classes.zip';$jdk=Join-Path $env:LOCALAPPDATA 'LostPlanetSH\build-tools\jdk-25\bin'
$exe=Join-Path $PSScriptRoot 'build\lost-planet-windows.exe';$test=Join-Path $PSScriptRoot 'build\cpu_rival_tests.exe';$hash=(Get-FileHash $exe).Hash;$jarHash=(Get-FileHash $jar).Hash;$testHash=(Get-FileHash $test).Hash
$run=Join-Path $PSScriptRoot ('build\cpu-pose-tests\'+[Guid]::NewGuid().ToString('N'));New-Item -ItemType Directory -Path $run|Out-Null
$sources=@('OriginalSwapProbe.java','OriginalCpuPoseProbe.java','reference-sdk\com\docomostar\ui\Graphics.java')|ForEach-Object {Join-Path $PSScriptRoot "tests\$_"}
& (Join-Path $jdk 'javac.exe') -cp "$jar;$sdk" -d $run @sources
if($LASTEXITCODE -ne 0){throw 'CPU pose oracle compilation failed'}
$trace=Join-Path $run 'poses.csv'
& (Join-Path $jdk 'java.exe') -cp "$run;$jar;$sdk" OriginalCpuPoseProbe|Set-Content $trace -Encoding utf8
if($LASTEXITCODE -ne 0){throw 'Original CPU pose oracle failed'}
& $test --poses $trace
if($LASTEXITCODE -ne 0){throw 'CPU pose comparison failed'}
if((Get-FileHash $jar).Hash -ne $jarHash -or (Get-FileHash $exe).Hash -ne $hash -or (Get-FileHash $test).Hash -ne $testHash){throw 'Original/native binary changed during pose comparison'}
[ordered]@{passed=$true;executableSha256=$hash;nativeTestSha256=$testHash;originalJarSha256=$jarHash;sdkSha256=(Get-FileHash $sdk).Hash;
    assetManifestSha256=(Get-FileHash (Join-Path $root 'Build\Windows\Lost Planet SH Windows\assets\manifest.json')).Hash;traceSha256=(Get-FileHash $trace).Hash;
    originalPoseCases=1080;originalUpperCases=135;nativeInterpolationAndSeparation=$true;
    scope='Untouched _RivalMoveAnimComon and SetRivalAnim: 85% integer-truncated relative smoothing, direction bins, moving/firing/backwards frame loops, and whole-upper-object yaw. Live native sample interpolation/loop seam, human isolation and malformed checkpoint rejection.';
    exclusions='Supplied pose inputs and no-op object submission. No original GPU capture, forced hurt/death pose parity or complete authored-arena chain acceptance.';
    testedUtc=[DateTime]::UtcNow.ToString('O')}|ConvertTo-Json -Depth 5|Set-Content (Join-Path $run 'verification.json') -Encoding utf8
Copy-Item (Join-Path $run 'verification.json') (Join-Path $PSScriptRoot 'build\cpu-pose-tests\verification.json')
Write-Output "Original CPU poses passed: $run"
