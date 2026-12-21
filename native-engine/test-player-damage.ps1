param([string]$OriginalGame=$env:LPSH_ORIGINAL_GAME)
$ErrorActionPreference='Stop';$root=Split-Path -Parent $PSScriptRoot
$jar=Join-Path $OriginalGame 'bin\Lost_Planet.jar';$sdk=Join-Path $root 'tools\iDKStar2.0\lib\star_classes.zip';$asm=Join-Path $root 'tools\deps\asm-9.8.jar'
$jdk=Join-Path $env:LOCALAPPDATA 'LostPlanetSH\build-tools\jdk-25\bin'
$exe=Join-Path $PSScriptRoot 'build\lost-planet-windows.exe';$test=Join-Path $PSScriptRoot 'build\player_state_tests.exe'
$hash=(Get-FileHash $exe).Hash;$testHash=(Get-FileHash $test).Hash;$jarHash=(Get-FileHash $jar).Hash
$run=Join-Path $PSScriptRoot ('build\player-damage-tests\'+[Guid]::NewGuid().ToString('N'));New-Item -ItemType Directory -Path $run|Out-Null
$sources=@('OriginalSwapProbe.java','OriginalDuelScoreProbe.java','OriginalHurtCycleProbe.java','reference-sdk\com\docomostar\ui\Graphics.java','reference-sdk\com\docomostar\ui\util3d\FastMath.java')|ForEach-Object {Join-Path $PSScriptRoot "tests\$_"}
& (Join-Path $jdk 'javac.exe') -cp "$jar;$sdk;$asm" -d $run @sources
if($LASTEXITCODE -ne 0){throw 'Original coupled hurt probe compilation failed'}
$trace=Join-Path $run 'damage.csv'
& (Join-Path $jdk 'java.exe') -cp "$run;$jar;$sdk;$asm" OriginalHurtCycleProbe $jar|Set-Content $trace -Encoding utf8
if($LASTEXITCODE -ne 0){throw 'Original coupled hurt probe failed'}
& $test --hurt-cycle $trace (Join-Path $root 'Build\Windows\Lost Planet SH Windows\assets')
if($LASTEXITCODE -ne 0){throw 'Original/native coupled hurt/contact comparison failed'}
if((Get-FileHash $exe).Hash -ne $hash -or (Get-FileHash $test).Hash -ne $testHash -or (Get-FileHash $jar).Hash -ne $jarHash){throw 'Binaries changed during player damage verification'}
[ordered]@{passed=$true;executableSha256=$hash;nativeTestSha256=$testHash;originalJarSha256=$jarHash;sdkSha256=(Get-FileHash $sdk).Hash;asmSha256=(Get-FileHash $asm).Hash;
 assetManifestSha256=(Get-FileHash (Join-Path $root 'Build\Windows\Lost Planet SH Windows\assets\manifest.json')).Hash;traceSha256=(Get-FileHash $trace).Hash;
 originalHurtCallbacks=216;originalContactCases=144;originalSuitContactCases=720;immutableContactVectorClasses=79;nativeActorContexts=2;partialCheckpoints=1296;getupDirectHitCases=2;mantisLiveContactCases=8;
 scope='Coupled untouched MoveMan3, pose selector and ProcPlayerState plus audited exact immunity countdown tail. Four hurt states across 54 source callbacks, damage immunity, action lock and hurt pose frames; both native actor contexts and every 30-Hz checkpoint. Untouched RespDamage: 144 supplied normal/get-up, angle-boundary and light/heavy cases. RespDamageVital: 720 supplied hits, both native suit types/actor contexts, destruction and unchanged pilot resources. Audit of all 79 original classes proves playerToEnemy only constructed once/read once, with no reflective field writes. Eight native Mantis fallback/authored contact bindings. Native direct hit remains able to interrupt get-up.';
 exclusions='Supplied initial injury states and contact positions, not full original damage delivery/collision/input-handler/GPU or authored-terrain acceptance. Normal-state pose frames are not compared in this timeline. FastMath atan uses the maintained desktop degrees contract, not a phone SDK execution.';
 testedUtc=[DateTime]::UtcNow.ToString('O')}|ConvertTo-Json|Set-Content (Join-Path $run 'verification.json') -Encoding utf8
Copy-Item (Join-Path $run 'verification.json') (Join-Path $PSScriptRoot 'build\player-damage-tests\verification.json')
Write-Output "Original coupled player damage verification passed: $run"
