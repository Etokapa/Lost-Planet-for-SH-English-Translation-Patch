param([string]$OriginalGame=$env:LPSH_ORIGINAL_GAME)
$ErrorActionPreference='Stop';$root=Split-Path -Parent $PSScriptRoot
$jar=Join-Path $OriginalGame 'bin\Lost_Planet.jar';$sdk=Join-Path $root 'tools\iDKStar2.0\lib\star_classes.zip'
$jdk=Join-Path $env:LOCALAPPDATA 'LostPlanetSH\build-tools\jdk-25\bin'
$exe=Join-Path $PSScriptRoot 'build\lost-planet-windows.exe';$test=Join-Path $PSScriptRoot 'build\traversal_tests.exe'
$hash=(Get-FileHash $exe).Hash;$testHash=(Get-FileHash $test).Hash;$jarHash=(Get-FileHash $jar).Hash
$run=Join-Path $PSScriptRoot ('build\player-pose-tests\'+[Guid]::NewGuid().ToString('N'));New-Item -ItemType Directory -Path $run|Out-Null
$sources=@('OriginalSwapProbe.java','OriginalPlayerPoseProbe.java','reference-sdk\com\docomostar\ui\Graphics.java')|ForEach-Object {Join-Path $PSScriptRoot "tests\$_"}
& (Join-Path $jdk 'javac.exe') -cp "$jar;$sdk" -d $run @sources
if($LASTEXITCODE -ne 0){throw 'Original human pose probe compilation failed'}
$trace=Join-Path $run 'poses.csv'
& (Join-Path $jdk 'java.exe') -cp "$run;$jar;$sdk" OriginalPlayerPoseProbe|Set-Content $trace -Encoding utf8
if($LASTEXITCODE -ne 0){throw 'Original human pose probe failed'}
& $test --player-pose $trace
if($LASTEXITCODE -ne 0){throw 'Original/native human pose comparison failed'}
if((Get-FileHash $exe).Hash -ne $hash -or (Get-FileHash $test).Hash -ne $testHash -or (Get-FileHash $jar).Hash -ne $jarHash){throw 'Binaries changed during human pose verification'}
[ordered]@{passed=$true;executableSha256=$hash;nativeTestSha256=$testHash;originalJarSha256=$jarHash;originalCases=1296;
 assetManifestSha256=(Get-FileHash (Join-Path $root 'Build\Windows\Lost Planet SH Windows\assets\manifest.json')).Hash;traceSha256=(Get-FileHash $trace).Hash;
 scope='Untouched human normal-state relative smoothing, direction bins, walking/firing/backwards loops and airborne selection. Native independent co-op camera poses, quarter-turn object offsets, normal-to-anchor history/checkpoint continuation, damage cancellation and reverse walking interpolation.';
 exclusions='Supplied original pose inputs, not complete original camera/control state or authored-terrain animation-chain/GPU parity. Native locomotion clocks remain on the existing 30-Hz interpolation path.';
 testedUtc=[DateTime]::UtcNow.ToString('O')}|ConvertTo-Json|Set-Content (Join-Path $run 'verification.json') -Encoding utf8
Copy-Item (Join-Path $run 'verification.json') (Join-Path $PSScriptRoot 'build\player-pose-tests\verification.json')
Write-Output "Original human pose verification passed: $run"
