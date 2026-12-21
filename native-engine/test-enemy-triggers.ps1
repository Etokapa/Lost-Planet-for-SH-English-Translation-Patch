param([string]$OriginalGame=$env:LPSH_ORIGINAL_GAME)
$ErrorActionPreference='Stop'
$jar=Join-Path $OriginalGame 'bin\Lost_Planet.jar'
$sdk=Join-Path (Split-Path -Parent $PSScriptRoot) 'tools\iDKStar2.0\lib\star_classes.zip'
$jdk=Join-Path $env:LOCALAPPDATA 'LostPlanetSH\build-tools\jdk-25\bin'
$run=Join-Path $PSScriptRoot ('build\enemy-trigger-tests\'+[Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $run | Out-Null
$originalHash=(Get-FileHash $jar).Hash;$classpath="$jar;$sdk"
& (Join-Path $jdk 'javac.exe') -cp $classpath -d $run (Join-Path $PSScriptRoot 'tests\OriginalTriggerProbe.java') (Join-Path $PSScriptRoot 'tests\reference-sdk\com\docomostar\ui\Graphics.java') (Join-Path $PSScriptRoot 'tests\reference-sdk\com\docomostar\StarApplication.java')
if($LASTEXITCODE -ne 0){throw 'Original enemy trigger probe compilation failed'}
$trace=Join-Path $run 'triggers.csv'
& (Join-Path $jdk 'java.exe') -cp "$run;$classpath" OriginalTriggerProbe | Set-Content $trace -Encoding utf8
if($LASTEXITCODE -ne 0){throw 'Original enemy trigger probe failed'}
& (Join-Path $PSScriptRoot 'build\chapter_tests.exe') --original-triggers $trace
if($LASTEXITCODE -ne 0){throw 'Native enemy trigger/source-cadence comparison failed'}
$assets=Join-Path (Split-Path -Parent $PSScriptRoot) 'Build\Windows\Lost Planet SH Windows\assets'
& (Join-Path $PSScriptRoot 'build\vehicle_tests.exe') --original-entry $trace $assets
if($LASTEXITCODE -ne 0){throw 'Native vehicle-entry signal comparison failed'}
& (Join-Path $PSScriptRoot 'build\player_state_tests.exe') --original-requests $trace $assets
if($LASTEXITCODE -ne 0){throw 'Native held-action request comparison failed'}
$anchorRoutes=Join-Path $run 'anchor-routes'
New-Item -ItemType Directory -Path $anchorRoutes | Out-Null
& (Join-Path $PSScriptRoot 'build\routes_tests.exe') $assets 5 7 $anchorRoutes --strategy=0
if($LASTEXITCODE -ne 0){throw 'Authored anchor-disabled mission route regression failed'}
if((Get-FileHash $jar).Hash -ne $originalHash){throw 'Original reference package changed'}
[ordered]@{executableSha256=(Get-FileHash (Join-Path $PSScriptRoot 'build\lost-planet-windows.exe')).Hash;
    assetManifestSha256=(Get-FileHash (Join-Path (Split-Path -Parent $PSScriptRoot) 'Build\Windows\Lost Planet SH Windows\assets\manifest.json')).Hash;
    nativeTestSha256=(Get-FileHash (Join-Path $PSScriptRoot 'build\chapter_tests.exe')).Hash;vehicleTestSha256=(Get-FileHash (Join-Path $PSScriptRoot 'build\vehicle_tests.exe')).Hash;playerStateTestSha256=(Get-FileHash (Join-Path $PSScriptRoot 'build\player_state_tests.exe')).Hash;originalJarSha256=$originalHash;sdkSha256=(Get-FileHash $sdk).Hash;
    traceSha256=(Get-FileHash $trace).Hash;originalCalls=1344;originalEnemyCalls=1024;originalObjectCalls=192;originalVehicleCases=128;originalStartupPredicates=256;originalVitalityCalls=540;nativeVitalityUpdates=1620;originalVehiclePoseCalls=462;oldPoseRendererBoundaryStops=231;authoredStartupMissions=@('3-1','7-2');nativeUpdates=3776;originalMethods=@('procEvent','procTrigger','OllEnemyDeadCheck','ListRideableVitals','ChangeRideVitalState','PosCheck2D','UseHeat','RecoverLife','DriveDummyVitalOldOldPause3','DriveDummyVitalNewPause3');
    nativeVehicleFallCases=16;nativeVehicleEdgeCases=3;originalBoardingExitCalls=16;nativeDestroyedSuitFallCases=4;
    nativeFootHeightCases=8;nativeHeightPredictionCases=2;nativeCommonNoFloorCases=2;
    footHeightScope='Native on-foot updates use the same source-derived integer/foot-offset/retained-no-floor height rule as suits, with three real substeps per source endpoint. Eight foot display-rate/offset/checkpoint cases, two guest/authority movement comparisons and two common no-floor cases. Not original whole DriveOnMain/on-foot wall, slope, initialization or device-visual acceptance.';
    nativePlayerLaunchAxisCases=24;nativePlayerMuzzleCases=8;nativePlayerCoverCases=2;originalPlayerLaunchRuntimeCompared=$false;originalCameraParity=$false;deviceVectorNumericParity=$false;
    originalHeldRequestCalls=144;authoredAnchorFlags=36;anchorDisabledMissions=@('2-1','2-2','2-3');heldRequestMethod='DriveReqForManByUser';heldRequestScope='Supplied stationary on-foot idle/grenade/anchor states, two original control modes, actual held-key bits and zero shot bits, ground/ammo/anchor-flag combinations. Native request selection and action locks match; not full original movement, animation or physics. Focus-loss/disconnection still use existing held-bit clearing. Pickup, reload, quick turn and native revival remain edge-only.';
    anchorRouteTestSha256=(Get-FileHash (Join-Path $PSScriptRoot 'build\routes_tests.exe')).Hash;
    anchorDisabledMissionRoutes=@(Get-Content (Join-Path $anchorRoutes 'report.json') -Raw | ConvertFrom-Json | ForEach-Object {$_ | Select-Object mission,completed,ticks,recordedInputReplay,checkpointReplayMatches,forcedStateEdits});
    scope='Enemy/object trigger dispatch and native partial snapshots; vehicle candidate, no-input entry-signal clearing and trigger with supplied mounted/ground/anchor states and range/height; 256 original initialization-selection predicates and two native authored mounted starts/checkpoint continuations; 540 living on-foot/suit UseHeat/RecoverLife calls with 1620 native substeps; 462 original suit pose outputs and authored skeletal interpolation checks; 16 native gravity/display-rate/offset cases and ledge/no-floor/boundary regressions; 16 original soft-key boarding/exit callbacks and four native destruction/downed falls with checkpoints; 24 static-source-derived native launch-axis, eight muzzle-offset and two live-simulation cover/checkpoint cases, not original launch/DriveOnMain/camera execution or device numeric parity';
    adapters='Explicit trigger/enemy/event inputs, SDK Graphics and application-state adapters. CanvMain key bits are zero for the 128 no-input entry cases; 16 separate boarding/exit callbacks use only the actual mapped right-soft-key shot bit and restore it afterward. These use unconstructed original Mgr3d/SMgr3dMember identities with life-subtraction UI gate false; no graphics methods run. Native mounted model position follows the pilot, whereas the original retains parked coordinates until exit and renders using playerPos. Startup oracle invokes ListRideableVitals and PosCheck2D, not full original initialization. Old suit pose computes all fields then stops at the identified first null Mgr3d.SetObjPos receiver; new suit pose returns with unconstructed Mgr3d identity for inlined-constant getClass checks. Native gravity/checkpoint and co-op downed-body behavior are separate regressions, not original damage/whole-mission/vehicle-physics or device-visual acceptance. Source hit latch is supplied directly. Native enabled+reserved normalization retains the same nonempty outcome';graphicsInvoked=$false;testedUtc=[DateTime]::UtcNow.ToString('O')} |
    ConvertTo-Json | Set-Content (Join-Path $run 'verification.json') -Encoding utf8
Copy-Item (Join-Path $run 'verification.json') (Join-Path $PSScriptRoot 'build\enemy-trigger-tests\verification.json')
Write-Output "Original enemy trigger/source-rate comparison passed: $run"
