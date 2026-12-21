param([string]$OriginalGame=$env:LPSH_ORIGINAL_GAME)
$ErrorActionPreference='Stop';$root=Split-Path -Parent $PSScriptRoot
$jar=Join-Path $OriginalGame 'bin\Lost_Planet.jar';$sdk=Join-Path $root 'tools\iDKStar2.0\lib\star_classes.zip';$desktop=Join-Path $root 'tools\opendoja-lpsh-0.2.5.jar'
$asm=Join-Path $root 'tools\deps\asm-9.8.jar'
$jdk=Join-Path $env:LOCALAPPDATA 'LostPlanetSH\build-tools\jdk-25\bin';$exe=Join-Path $PSScriptRoot 'build\lost-planet-windows.exe';$test=Join-Path $PSScriptRoot 'build\cyclops_tests.exe'
$hash=(Get-FileHash $exe).Hash;$jarHash=(Get-FileHash $jar).Hash;$testHash=(Get-FileHash $test).Hash
$assets=Join-Path $root 'Build\Windows\Lost Planet SH Windows\assets';$manifest=Get-Content (Join-Path $assets 'manifest.json') -Raw|ConvertFrom-Json
$geometry=Join-Path $assets ($manifest.assets|Where-Object key -eq 'stage.jar!/stage8Area1.elv').file;$geometryHash=(Get-FileHash $geometry).Hash
$run=Join-Path $PSScriptRoot ('build\cyclops-terrain-tests\'+[Guid]::NewGuid().ToString('N'));New-Item -ItemType Directory -Path $run|Out-Null
$sources=@('OriginalSwapProbe.java','OriginalCyclopsTerrainProbe.java','reference-sdk\com\docomostar\ui\Graphics.java','reference-sdk\com\docomostar\ui\util3d\Transform.java','reference-sdk\com\docomostar\ui\util3d\FastMath.java','reference-sdk\com\docomostar\ui\util3d\Vector3D.java')|ForEach-Object {Join-Path $PSScriptRoot "tests\$_"}
& (Join-Path $jdk 'javac.exe') -cp "$jar;$sdk;$asm" -d $run @sources
if($LASTEXITCODE -ne 0){throw 'Cyclops terrain oracle compilation failed'}
$trace=Join-Path $run 'terrain.jsonl'
$inputs=Join-Path $run 'players.csv'
& $test --autonomy-inputs $assets $inputs
if($LASTEXITCODE -ne 0){throw 'Native player-pose recording failed'}
& (Join-Path $jdk 'java.exe') '-Djava.awt.headless=true' -cp "$run;$jar;$sdk;$desktop;$asm" OriginalCyclopsTerrainProbe $geometry $jar $inputs|Set-Content $trace -Encoding utf8
if($LASTEXITCODE -ne 0){throw 'Original Cyclops terrain oracle failed'}
& $test --terrain $trace $assets
if($LASTEXITCODE -ne 0){throw 'Cyclops authored-terrain comparison failed'}
if((Get-FileHash $jar).Hash -ne $jarHash -or (Get-FileHash $exe).Hash -ne $hash -or (Get-FileHash $test).Hash -ne $testHash -or (Get-FileHash $geometry).Hash -ne $geometryHash){throw 'Original/native/geometry changed during terrain comparison'}
$counts=Get-Content ($trace+'.native.json') -Raw|ConvertFrom-Json
[ordered]@{passed=$true;executableSha256=$hash;nativeTestSha256=$testHash;originalJarSha256=$jarHash;sdkSha256=(Get-FileHash $sdk).Hash;desktopMathSha256=(Get-FileHash $desktop).Hash;asmSha256=(Get-FileHash $asm).Hash;
    assetManifestSha256=(Get-FileHash (Join-Path $assets 'manifest.json')).Hash;geometrySha256=$geometryHash;traceSha256=(Get-FileHash $trace).Hash;playerInputSha256=(Get-FileHash $inputs).Hash;counts=$counts;
    scope='Original package/nested-JAR bytecode audit proves guardian Army is initialized to zero and never reassigned. Untouched geometry, floor/wall, moving/down/recovery routines, 360 ListActionDataPost eligibility cases, and continuous DriveEnemyOrderCommon + DriveEnemy dispatch match four player-pose trajectories, all nine normal actions, 12 post-color changes, six neutral-target cases, exact RNG and every partial checkpoint. No expected enemy outcomes are supplied by native input recording.';
    exclusions='AI-only scripted poses and injected post-color/hit stimuli; shots stay cooling. Original local view is projected onto the selected actor; neutral nearest-player policy is native, not original P2P synchronization. Supplied down-state seeds, silent pose submission and pinned desktop math; no full combat, capture race, original GPU, all trajectories or proprietary SDK acceptance. Whole-cycle particles are not compared here.';
    testedUtc=[DateTime]::UtcNow.ToString('O')}|ConvertTo-Json -Depth 6|Set-Content (Join-Path $run 'verification.json') -Encoding utf8
Copy-Item (Join-Path $run 'verification.json') (Join-Path $PSScriptRoot 'build\cyclops-terrain-tests\verification.json')
Write-Output "Original Cyclops authored terrain passed: $run"
