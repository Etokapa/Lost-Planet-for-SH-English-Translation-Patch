param([string]$OriginalGame=$env:LPSH_ORIGINAL_GAME)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$jar=Join-Path $OriginalGame 'bin\Lost_Planet.jar';$sdk=Join-Path $root 'tools\iDKStar2.0\lib\star_classes.zip'
$desktop=Join-Path $root 'tools\opendoja-lpsh-0.2.5.jar'
$jdk=Join-Path $env:LOCALAPPDATA 'LostPlanetSH\build-tools\jdk-25\bin'
$run=Join-Path $PSScriptRoot ('build\soldier-chain-tests\'+[Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $run | Out-Null
$exe=Join-Path $PSScriptRoot 'build\lost-planet-windows.exe';$test=Join-Path $PSScriptRoot 'build\soldier_tests.exe'
$jarHash=(Get-FileHash $jar).Hash;$exeHash=(Get-FileHash $exe).Hash;$testHash=(Get-FileHash $test).Hash
$sources=@('OriginalEnemyShotProbe.java','OriginalSoldierChainProbe.java','OriginalNevecFireProbe.java','reference-sdk\CanvMain.java','reference-sdk\com\docomostar\ui\Graphics.java','reference-sdk\com\docomostar\ui\util3d\Transform.java','reference-sdk\com\docomostar\ui\util3d\FastMath.java','reference-sdk\com\docomostar\ui\util3d\Vector3D.java') | ForEach-Object {Join-Path $PSScriptRoot "tests\$_"}
& (Join-Path $jdk 'javac.exe') -cp "$jar;$sdk" -d $run @sources
if($LASTEXITCODE -ne 0){throw 'Original soldier chain probe did not compile'}
$trace=Join-Path $run 'chains.jsonl'
& (Join-Path $jdk 'java.exe') '-Djava.awt.headless=true' -cp "$run;$jar;$sdk;$desktop" OriginalSoldierChainProbe | Set-Content $trace -Encoding utf8
if($LASTEXITCODE -ne 0){throw 'Original soldier chain probe failed'}
& $test --chain $trace
if($LASTEXITCODE -ne 0){throw 'Serial soldier action comparison failed'}
$fireTrace=Join-Path $run 'fire.csv'
& (Join-Path $jdk 'java.exe') '-Djava.awt.headless=true' -cp "$run;$jar;$sdk;$desktop" OriginalNevecFireProbe|Set-Content $fireTrace -Encoding utf8
if($LASTEXITCODE -ne 0){throw 'Original sustained Nevec firing probe failed'}
& $test --fire-chain $fireTrace
if($LASTEXITCODE -ne 0){throw 'Original sustained Nevec firing differs'}
if((Get-FileHash $jar).Hash -ne $jarHash -or (Get-FileHash $exe).Hash -ne $exeHash -or (Get-FileHash $test).Hash -ne $testHash){throw 'Source/build changed during soldier comparison'}
[ordered]@{passed=$true;executableSha256=$exeHash;nativeTestSha256=$testHash;originalJarSha256=$jarHash;sdkSha256=(Get-FileHash $sdk).Hash;desktopMathSha256=(Get-FileHash $desktop).Hash;
    assetManifestSha256=(Get-FileHash (Join-Path $root 'Build\Windows\Lost Planet SH Windows\assets\manifest.json')).Hash;
    traceSha256=(Get-FileHash $trace).Hash;sourceFrames=720;soldierStates=1920;hitDeathCases=8;fireFrames=640;orderActionFireFrames=720;fireTraceSha256=(Get-FileHash $fireTrace).Hash;
    scope='Serial untouched order/request/action dispatch plus original GameProc weapon tail, seeded original java.util.Random: lone and two squad sizes, four weapons, stationary/mobile, out-of-range/hit awareness/target loss/reacquisition. Shot counts on all 720 live-chain frames, all three native substeps and checkpoint continuation. Eight zero/nonlethal/lethal hit cases, original score/drop requests and serial 19-frame death/removal; native repeated-hit rejection. 640 sustained DNevecShotCommon/GameProc-tail frames across four weapons, request gaps, cold/disabled actors and paused world clocks: fire decisions, historical-aim RNG-call count and native checkpoint state.';
    exclusions='Supplied flat terrain and full original bullet pool; damage requests supplied after collision, not full projectile/campaign or complete AI acceptance. Original post-death life=10 sentinel is normalized to native dead=true/health=0. Maintained desktop atan/matrices, not phone-SDK pixel/numerical parity.';
    testedUtc=[DateTime]::UtcNow.ToString('O')}|ConvertTo-Json -Depth 5|Set-Content (Join-Path $run 'verification.json') -Encoding utf8
Copy-Item (Join-Path $run 'verification.json') (Join-Path $PSScriptRoot 'build\soldier-chain-tests\verification.json')
Write-Output "Serial soldier reference: $run"
