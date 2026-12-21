param([string]$OriginalGame=$env:LPSH_ORIGINAL_GAME)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$jar=Join-Path $OriginalGame 'bin\Lost_Planet.jar';$sdk=Join-Path $root 'tools\iDKStar2.0\lib\star_classes.zip'
$jdk=Join-Path $env:LOCALAPPDATA 'LostPlanetSH\build-tools\jdk-25\bin'
$exe=Join-Path $PSScriptRoot 'build\lost-planet-windows.exe';$test=Join-Path $PSScriptRoot 'build\traversal_tests.exe'
$hash=(Get-FileHash $exe).Hash;$testHash=(Get-FileHash $test).Hash;$originalHash=(Get-FileHash $jar).Hash
$run=Join-Path $PSScriptRoot ('build\anchor-pose-tests\'+[Guid]::NewGuid().ToString('N'));New-Item -ItemType Directory -Path $run|Out-Null
$sources=@('OriginalSwapProbe.java','OriginalAnchorPoseProbe.java','reference-sdk\com\docomostar\ui\Graphics.java')|ForEach-Object {Join-Path $PSScriptRoot "tests\$_"}
& (Join-Path $jdk 'javac.exe') -cp "$jar;$sdk" -d $run @sources
if($LASTEXITCODE -ne 0){throw 'Original pose probe compilation failed'}
$trace=Join-Path $run 'pose.csv'
& (Join-Path $jdk 'java.exe') -cp "$run;$jar;$sdk" OriginalAnchorPoseProbe|Set-Content $trace -Encoding utf8
if($LASTEXITCODE -ne 0){throw 'Original pose probe failed'}
& $test --anchor-pose $trace
if($LASTEXITCODE -ne 0){throw 'Original/native anchor pose differs'}
if((Get-FileHash $exe).Hash -ne $hash -or (Get-FileHash $test).Hash -ne $testHash -or (Get-FileHash $jar).Hash -ne $originalHash){throw 'Binaries changed during pose verification'}
[ordered]@{passed=$true;executableSha256=$hash;nativeTestSha256=$testHash;originalJarSha256=$originalHash;originalCases=1296;traceSha256=(Get-FileHash $trace).Hash;
 scope='Untouched state-70 pose selection with supplied body, aim and prior relative angles; direction thresholds, integer smoothing and frame wrap.';
 exclusions='Not preceding normal-state angle history, full anchor physics/transition timing, original rendering or full-game acceptance.'}|ConvertTo-Json|Set-Content (Join-Path $run 'verification.json') -Encoding utf8
Copy-Item (Join-Path $run 'verification.json') (Join-Path $PSScriptRoot 'build\anchor-pose-tests\verification.json')
Write-Output "Original anchor pose verification passed: $run"
