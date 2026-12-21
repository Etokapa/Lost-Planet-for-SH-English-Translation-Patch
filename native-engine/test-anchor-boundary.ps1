param([string]$OriginalGame=$env:LPSH_ORIGINAL_GAME)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot;$jar=Join-Path $OriginalGame 'bin\Lost_Planet.jar';$sdk=Join-Path $root 'tools\iDKStar2.0\lib\star_classes.zip'
$jdk=Join-Path $env:LOCALAPPDATA 'LostPlanetSH\build-tools\jdk-25\bin';$exe=Join-Path $PSScriptRoot 'build\lost-planet-windows.exe'
$test=Join-Path $PSScriptRoot 'build\anchor_physics_tests.exe';$actors=Join-Path $PSScriptRoot 'build\traversal_tests.exe'
$hash=(Get-FileHash $exe).Hash;$originalHash=(Get-FileHash $jar).Hash;$testHash=(Get-FileHash $test).Hash;$actorHash=(Get-FileHash $actors).Hash
$run=Join-Path $PSScriptRoot ('build\anchor-boundary-tests\'+[Guid]::NewGuid().ToString('N'));New-Item -ItemType Directory -Path $run|Out-Null
$sources=@('OriginalSwapProbe.java','OriginalAnchorBoundaryProbe.java','reference-sdk\com\docomostar\ui\Graphics.java')|ForEach-Object {Join-Path $PSScriptRoot "tests\$_"}
& (Join-Path $jdk 'javac.exe') -cp "$jar;$sdk" -d $run @sources
if($LASTEXITCODE -ne 0){throw 'Original boundary probe compilation failed'}
$trace=Join-Path $run 'boundary.jsonl'
& (Join-Path $jdk 'java.exe') -cp "$run;$jar;$sdk" OriginalAnchorBoundaryProbe|Set-Content $trace -Encoding utf8
if($LASTEXITCODE -ne 0){throw 'Original boundary probe failed'}
& $test --boundary-reference $trace
if($LASTEXITCODE -ne 0){throw 'Original boundary/native actor predicates differ'}
& $actors
if($LASTEXITCODE -ne 0){throw 'Native player boundary/anchor regression failed'}
& $test --mission-boundaries (Join-Path $root 'Build\Windows\Lost Planet SH Windows\assets')
if($LASTEXITCODE -ne 0){throw 'Packaged campaign/arena spawn-boundary audit failed'}
if((Get-FileHash $exe).Hash -ne $hash -or (Get-FileHash $jar).Hash -ne $originalHash -or (Get-FileHash $test).Hash -ne $testHash -or (Get-FileHash $actors).Hash -ne $actorHash){throw 'Original/native binary changed during boundary verification'}
[ordered]@{passed=$true;executableSha256=$hash;nativeTestSha256=$testHash;actorTestSha256=$actorHash;originalJarSha256=$originalHash;sdkSha256=(Get-FileHash $sdk).Hash;
    assetManifestSha256=(Get-FileHash (Join-Path $root 'Build\Windows\Lost Planet SH Windows\assets\manifest.json')).Hash;traceSha256=(Get-FileHash $trace).Hash;
    originalBoundaryCases=182;sharedPredicatePaths=5;nativePlayerActorCases=10;playerTickCheckpoints=$true;
    packagedMissionBoundaryCases=37;packagedPlayerSpawnCases=38;
    scope='Untouched DHitWallObj/Mgr3d planar arithmetic on seven supplied record layouts, two centers and thirteen points. Last type-6 selection even disabled, exact-radius, vertical independence, zero/negative radius and large-coordinate Java conversion. Shared predicate, anchor pull, walking enemy, rival and guardian paths; native core single-player/co-op/Versus player movement/warning plus checkpoints. Packaged 36 campaign missions plus arena have positive boundaries containing all 38 player spawns.';
    exclusions='Boundary globals are supplied according to inspected LoadMissonData assignments, not full original MDT loader execution. No whole authored-terrain route, anchor ceiling/ledge/interruption or original GPU/P2P acceptance. Synthetic native missions without boundary records remain intentionally unbounded.';
    testedUtc=[DateTime]::UtcNow.ToString('O')}|ConvertTo-Json -Depth 5|Set-Content (Join-Path $run 'verification.json') -Encoding utf8
Copy-Item (Join-Path $run 'verification.json') (Join-Path $PSScriptRoot 'build\anchor-boundary-tests\verification.json')
Write-Output "Original/shared anchor boundary verification passed: $run"
