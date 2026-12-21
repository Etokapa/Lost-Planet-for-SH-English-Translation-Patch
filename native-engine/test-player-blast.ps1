param([string]$OriginalGame=$env:LPSH_ORIGINAL_GAME)
$ErrorActionPreference='Stop';$root=Split-Path -Parent $PSScriptRoot
$jar=Join-Path $OriginalGame 'bin\Lost_Planet.jar';$sdk=Join-Path $root 'tools\iDKStar2.0\lib\star_classes.zip';$jdk=Join-Path $env:LOCALAPPDATA 'LostPlanetSH\build-tools\jdk-25\bin'
$exe=Join-Path $PSScriptRoot 'build\lost-planet-windows.exe';$test=Join-Path $PSScriptRoot 'build\projectile_tests.exe'
$hash=(Get-FileHash $exe).Hash;$testHash=(Get-FileHash $test).Hash;$jarHash=(Get-FileHash $jar).Hash
$run=Join-Path $PSScriptRoot ('build\player-blast-tests\'+[Guid]::NewGuid().ToString('N'));New-Item -ItemType Directory -Path $run|Out-Null
$sources=@('OriginalSwapProbe.java','OriginalPlayerBlastProbe.java','reference-sdk\com\docomostar\ui\Graphics.java','reference-sdk\com\docomostar\ui\util3d\FastMath.java')|ForEach-Object {Join-Path $PSScriptRoot "tests\$_"}
& (Join-Path $jdk 'javac.exe') -cp "$jar;$sdk" -d $run @sources
if($LASTEXITCODE -ne 0){throw 'Original player blast probe compilation failed'}
$trace=Join-Path $run 'player-blast.csv'
& (Join-Path $jdk 'java.exe') -cp "$run;$jar;$sdk" OriginalPlayerBlastProbe|Set-Content $trace -Encoding utf8
if($LASTEXITCODE -ne 0){throw 'Original player blast probe failed'}
& $test --player-blast $trace
if($LASTEXITCODE -ne 0){throw 'Original/native player blast handling differs'}
& $test
if($LASTEXITCODE -ne 0){throw 'Projectile integration regression failed'}
$grenadeTest=Join-Path $PSScriptRoot 'build\grenade_tests.exe';$grenadeHash=(Get-FileHash $grenadeTest).Hash
& $grenadeTest --route (Join-Path $root 'Build\Windows\Lost Planet SH Windows\assets') (Join-Path $run 'route')
if($LASTEXITCODE -ne 0){throw 'Ordinary grenade route failed'}
$route=Get-Content (Join-Path $run 'route\report.json') -Raw|ConvertFrom-Json
if(-not $route.passed -or $route.forcedStateEdits -or -not $route.recordedInputReplay -or -not $route.checkpointReplayMatches -or (Get-FileHash $grenadeTest).Hash -ne $grenadeHash){throw 'Grenade route evidence/binary changed'}
if((Get-FileHash $exe).Hash -ne $hash -or (Get-FileHash $test).Hash -ne $testHash -or (Get-FileHash $jar).Hash -ne $jarHash){throw 'Binaries changed during player blast verification'}
[ordered]@{passed=$true;executableSha256=$hash;nativeTestSha256=$testHash;originalJarSha256=$jarHash;sdkSha256=(Get-FileHash $sdk).Hash;
 assetManifestSha256=(Get-FileHash (Join-Path $root 'Build\Windows\Lost Planet SH Windows\assets\manifest.json')).Hash;traceSha256=(Get-FileHash $trace).Hash;
 originalPlayerBlastCases=8064;nativeContexts=32256;mountedOwnerWallImpactCases=4;grenadeTestSha256=$grenadeHash;grenadeRoute=$route;
 scope='Untouched BombCollisionCommon/2 player branches with disabled enemy slots. Ordinary/missile/charged blasts, player/NPC ownership, normal/ignore/same-frame gates, foot/suit, lethal/nonlethal life, four headings and 28 supplied positions. HP, pilot/suit separation, damage counter and selected hurt/death state. Both native actors and suit types; four native charged wall-impact cases damage the mounted owner, not the pilot.';
 exclusions='Supplied blast origins rather than full original projectile delivery, no original GPU/terrain/time-chain acceptance. Desktop FastMath degree adapter; not an executing phone SDK. Enemy blast regions and Friendly Fire remain covered separately, not claimed by the player oracle.';
 testedUtc=[DateTime]::UtcNow.ToString('O')}|ConvertTo-Json|Set-Content (Join-Path $run 'verification.json') -Encoding utf8
Copy-Item (Join-Path $run 'verification.json') (Join-Path $PSScriptRoot 'build\player-blast-tests\verification.json')
Write-Output "Original player blast handling passed: $run"
