param([string]$OriginalGame=$env:LPSH_ORIGINAL_GAME)
$ErrorActionPreference='Stop'
$jar=Join-Path $OriginalGame 'bin\Lost_Planet.jar'
$sdk=Join-Path (Split-Path -Parent $PSScriptRoot) 'tools\iDKStar2.0\lib\star_classes.zip'
$jdk=Join-Path $env:LOCALAPPDATA 'LostPlanetSH\build-tools\jdk-25\bin'
$directory=Join-Path $PSScriptRoot ('build\projectile-reference-tests\'+[Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $directory | Out-Null
$originalHash=(Get-FileHash $jar).Hash;$classpath="$jar;$sdk"
& (Join-Path $jdk 'javac.exe') -cp $classpath -d $directory (Join-Path $PSScriptRoot 'tests\OriginalBoxProbe.java') (Join-Path $PSScriptRoot 'tests\OriginalBulletProbe.java') (Join-Path $PSScriptRoot 'tests\OriginalBlastProbe.java') (Join-Path $PSScriptRoot 'tests\reference-sdk\com\docomostar\ui\Graphics.java') (Join-Path $PSScriptRoot 'tests\reference-sdk\com\docomostar\ui\util3d\Vector3D.java') (Join-Path $PSScriptRoot 'tests\reference-sdk\com\docomostar\ui\util3d\Transform.java') (Join-Path $PSScriptRoot 'tests\reference-sdk\com\docomostar\ui\util3d\FastMath.java')
if($LASTEXITCODE -ne 0){throw 'Original box oracle compilation failed'}
$trace=Join-Path $directory 'boxes.csv'
& (Join-Path $jdk 'java.exe') -cp "$directory;$classpath" OriginalBoxProbe | Set-Content $trace -Encoding utf8
if($LASTEXITCODE -ne 0){throw 'Original box oracle failed'}
& (Join-Path $PSScriptRoot 'build\projectile_tests.exe') $trace
if($LASTEXITCODE -ne 0){throw 'Projectile/reference comparison failed'}
$bulletTrace=Join-Path $directory 'bullets.jsonl'
& (Join-Path $jdk 'java.exe') -cp "$directory;$classpath" OriginalBulletProbe $jar | Set-Content $bulletTrace -Encoding utf8
if($LASTEXITCODE -ne 0){throw 'Original bullet selection oracle failed'}
$assets=Join-Path (Split-Path -Parent $PSScriptRoot) 'Build\Windows\Lost Planet SH Windows\assets'
& (Join-Path $PSScriptRoot 'build\projectile_tests.exe') --bullet $bulletTrace $assets
if($LASTEXITCODE -ne 0){throw 'Bullet selection/reference comparison failed'}
$blastTrace=Join-Path $directory 'blasts.jsonl'
& (Join-Path $jdk 'java.exe') -cp "$directory;$classpath" OriginalBlastProbe $jar | Set-Content $blastTrace -Encoding utf8
if($LASTEXITCODE -ne 0){throw 'Original blast oracle failed'}
& (Join-Path $PSScriptRoot 'build\projectile_tests.exe') --blast $blastTrace $assets
if($LASTEXITCODE -ne 0){throw 'Blast/reference comparison failed'}
if((Get-FileHash $jar).Hash -ne $originalHash){throw 'Original reference package changed'}
$verification=[ordered]@{originalJarSha256=$originalHash;sdkSha256=(Get-FileHash $sdk).Hash;nativeTestSha256=(Get-FileHash (Join-Path $PSScriptRoot 'build\projectile_tests.exe')).Hash;
    executableSha256=(Get-FileHash (Join-Path $PSScriptRoot 'build\lost-planet-windows.exe')).Hash;
    assetManifestSha256=(Get-FileHash (Join-Path (Split-Path -Parent $PSScriptRoot) 'Build\Windows\Lost Planet SH Windows\assets\manifest.json')).Hash;
    comparedBoxQueries=6324;traceSha256=(Get-FileHash $trace).Hash;originalMethod='Mgr3d.GetCollision';axisNormalSdkShim=$true;
    comparedBulletSelections=2592;bulletTraceSha256=(Get-FileHash $bulletTrace).Hash;bulletMethod='GameMain.DriveBullet';
    comparedDefendedHitRequests=27;nativeHostGuestDefendedHitCases=54;
    nativeDefendedHitAiDispatchCases=36;
    defendedHitScope='Untouched DriveBullet request/awareness flags for Nevec, old suits and Cyclops at power 0/1/123 and defence 0/999/1000. Actual native damage API, independent host/guest ownership, health/no-kill behavior and checkpoint retention; real next-boundary Nevec/old-suit AI dispatch outside normal detection range. No complete damage/death or multiplayer acceptance claim.';
    bulletScope='Enemy selection, impact position and ordinary damage request; empty stage; continuous sphere predicate adapter; quarter-turn matrix/fixed conversion adapters; original Queen default authored points';
    originalSphereNumericParity=$false;arbitraryDeviceMatrixParity=$false;originalShortSegmentFalsePositiveVerified=$true;
    comparedEnemyBlastDecisions=2448;blastTraceSha256=(Get-FileHash $blastTrace).Hash;blastMethods=@('BombCollisionCommon','BombCollisionCommon2');
    blastScope='Enemy-only grenade/charged damage; radius reset to 800 per case; original default authored Queen/spider banks; quarter-turn and zero-root translation adapters; no player/audio/graphics';
    graphicsInvoked=$false;testedUtc=[DateTime]::UtcNow.ToString('O')}
$verification | ConvertTo-Json | Set-Content (Join-Path $directory 'verification.json') -Encoding utf8
Copy-Item (Join-Path $directory 'verification.json') (Join-Path $PSScriptRoot 'build\projectile-reference-tests\verification.json')
Write-Output "Original box math, bullet selection and production projectile checks passed: $directory"
