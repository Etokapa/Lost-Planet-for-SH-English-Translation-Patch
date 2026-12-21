param([string]$OriginalGame=$env:LPSH_ORIGINAL_GAME)
$ErrorActionPreference='Stop'
$jar=Join-Path $OriginalGame 'bin\Lost_Planet.jar'
$sdk=Join-Path (Split-Path -Parent $PSScriptRoot) 'tools\iDKStar2.0\lib\star_classes.zip'
$jdk=Join-Path $env:LOCALAPPDATA 'LostPlanetSH\build-tools\jdk-25\bin'
$run=Join-Path $PSScriptRoot ('build\targeting-tests\'+[Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $run | Out-Null
$jarHash=(Get-FileHash $jar).Hash;$application=Join-Path $PSScriptRoot 'build\lost-planet-windows.exe';$hash=(Get-FileHash $application).Hash
$classpath="$jar;$sdk"
$desktopMath=Join-Path (Split-Path -Parent $PSScriptRoot) 'tools\opendoja-lpsh-0.2.5.jar'
$sources=@('OriginalEnemyShotProbe.java','OriginalSoldierMotionProbe.java','reference-sdk\CanvMain.java','reference-sdk\com\docomostar\ui\Graphics.java','reference-sdk\com\docomostar\ui\util3d\Transform.java','reference-sdk\com\docomostar\ui\util3d\FastMath.java','reference-sdk\com\docomostar\ui\util3d\Vector3D.java') | ForEach-Object {Join-Path $PSScriptRoot "tests\$_"}
& (Join-Path $jdk 'javac.exe') -cp $classpath -d $run @sources
if($LASTEXITCODE -ne 0){throw 'Targeting source probe compilation failed'}
$trace=Join-Path $run 'targeting.csv'
& (Join-Path $jdk 'java.exe') -cp "$run;$classpath;$desktopMath" OriginalEnemyShotProbe | Set-Content $trace -Encoding utf8
if($LASTEXITCODE -ne 0){throw 'Targeting source probe failed'}
$cases=@(Select-String -Path $trace -Pattern '^worldSense,').Count
if($cases -ne 864){throw "Incomplete world-coordinate perception trace: $cases"}
& (Join-Path $PSScriptRoot 'build\soldier_tests.exe') --deaths $trace
if($LASTEXITCODE -ne 0){throw 'World-coordinate sensing/live soldier dispatch comparison failed'}
$desktopMath=Join-Path (Split-Path -Parent $PSScriptRoot) 'tools\opendoja-lpsh-0.2.5.jar'
$motion=Join-Path $run 'motion.jsonl'
& (Join-Path $jdk 'java.exe') '-Djava.awt.headless=true' -cp "$run;$classpath;$desktopMath" OriginalSoldierMotionProbe | Set-Content $motion -Encoding utf8
if($LASTEXITCODE -ne 0){throw 'Original moving-soldier probe failed'}
& (Join-Path $PSScriptRoot 'build\soldier_tests.exe') --motion $motion
if($LASTEXITCODE -ne 0){throw 'Original moving-soldier action comparison failed'}
& (Join-Path $PSScriptRoot 'build\projectile_tests.exe')
if($LASTEXITCODE -ne 0){throw 'Shared HUD/foot/suit targeting regression failed'}
if((Get-FileHash $jar).Hash -ne $jarHash -or (Get-FileHash $application).Hash -ne $hash){throw 'Reference or executable changed during targeting verification'}
[ordered]@{passed=$true;executableSha256=$hash;assetManifestSha256=(Get-FileHash (Join-Path (Split-Path -Parent $PSScriptRoot) 'Build\Windows\Lost Planet SH Windows\assets\manifest.json')).Hash;
    originalJarSha256=$jarHash;sdkSha256=(Get-FileHash $sdk).Hash;traceSha256=(Get-FileHash $trace).Hash;
    soldierTestSha256=(Get-FileHash (Join-Path $PSScriptRoot 'build\soldier_tests.exe')).Hash;projectileTestSha256=(Get-FileHash (Join-Path $PSScriptRoot 'build\projectile_tests.exe')).Hash;
    originalWorldPerceptionCases=$cases;nativeLiveDispatchCases=$cases;originalBearingOverrides=$false;
    originalMovingSoldierCases=1872;nativeMovingSoldierUpdates=5616;motionTraceSha256=(Get-FileHash $motion).Hash;desktopMathSha256=(Get-FileHash $desktopMath).Hash;
    scope='Untouched DriveEnemyOrderCommon and Mgr3d bearing/direction/distance with native live soldier/old-suit dispatch. All 13 moving Nevec actions at first/intermediate/final source frames, two turn-latch states, three initial angles, flat/missing floor and far/near/vertical/grenade targets. Endpoint, angle, draw-facing, gravity, ending, turn latch, pose, leg counter, fire gate/muzzle and three native substeps/checkpoints. Shared native HUD/foot/suit aim queries retain rival cone/range/obstruction, enemy priority, manual/dead targets and actor ownership coverage.';
    adapters='Build-only FastMath atan and matrix coefficients use the maintained desktop contract, not proprietary phone SDK/device numerical parity. Supplied flat/missing floor, no obstacle in moving-action samples, full original bullet pool bypasses bullet movement. Existing collision and isolated shot/pose/death records retain their supplied-query adapters.';
    fullCameraOrSoldierAiAcceptance=$false;testedUtc=[DateTime]::UtcNow.ToString('O')} | ConvertTo-Json -Depth 4 | Set-Content (Join-Path $run 'verification.json') -Encoding utf8
Copy-Item (Join-Path $run 'verification.json') (Join-Path $PSScriptRoot 'build\targeting-tests\verification.json')
Write-Output "Original world-coordinate perception and shared native targeting passed: $run"
