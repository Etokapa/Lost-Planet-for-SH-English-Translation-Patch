param([string]$OriginalGame=$env:LPSH_ORIGINAL_GAME)
$ErrorActionPreference='Stop';$root=Split-Path -Parent $PSScriptRoot
$jar=Join-Path $OriginalGame 'bin\Lost_Planet.jar';$sdk=Join-Path $root 'tools\iDKStar2.0\lib\star_classes.zip';$jdk=Join-Path $env:LOCALAPPDATA 'LostPlanetSH\build-tools\jdk-25\bin'
$exe=Join-Path $PSScriptRoot 'build\lost-planet-windows.exe';$test=Join-Path $PSScriptRoot 'build\cpu_rival_tests.exe';$hash=(Get-FileHash $exe).Hash;$jarHash=(Get-FileHash $jar).Hash;$testHash=(Get-FileHash $test).Hash
$run=Join-Path $PSScriptRoot ('build\cpu-damage-tests\'+[Guid]::NewGuid().ToString('N'));New-Item -ItemType Directory -Path $run|Out-Null
$sources=@('OriginalSwapProbe.java','OriginalCpuDamageProbe.java','reference-sdk\com\docomostar\ui\Graphics.java')|ForEach-Object {Join-Path $PSScriptRoot "tests\$_"}
& (Join-Path $jdk 'javac.exe') -cp "$jar;$sdk" -d $run @sources
if($LASTEXITCODE -ne 0){throw 'CPU damage oracle compilation failed'}
$trace=Join-Path $run 'damage.csv'
& (Join-Path $jdk 'java.exe') -cp "$run;$jar;$sdk" OriginalCpuDamageProbe|Set-Content $trace -Encoding utf8
if($LASTEXITCODE -ne 0){throw 'Original CPU damage oracle failed'}
& $test --damage-reference $trace
if($LASTEXITCODE -ne 0){throw 'CPU damage comparison failed'}
if((Get-FileHash $jar).Hash -ne $jarHash -or (Get-FileHash $exe).Hash -ne $hash -or (Get-FileHash $test).Hash -ne $testHash){throw 'Original/native binary changed during damage comparison'}
[ordered]@{passed=$true;executableSha256=$hash;nativeTestSha256=$testHash;originalJarSha256=$jarHash;sdkSha256=(Get-FileHash $sdk).Hash;
    assetManifestSha256=(Get-FileHash (Join-Path $root 'Build\Windows\Lost Planet SH Windows\assets\manifest.json')).Hash;traceSha256=(Get-FileHash $trace).Hash;
    originalCpuCases=24;originalSpiderControls=4;humanDamageIsolation=$true;
    scope='Untouched DriveEnemyForCollisionCommon: type-30 damage bypass, with nonfatal spider positive controls. Native Training CPU ignores damage and interruptions; real Versus, co-op and offline humans remain damageable.';
    exclusions='Supplied damage-boundary inputs, not original rendered combat, full collision/contact or arena chain acceptance.';
    testedUtc=[DateTime]::UtcNow.ToString('O')}|ConvertTo-Json -Depth 5|Set-Content (Join-Path $run 'verification.json') -Encoding utf8
Copy-Item (Join-Path $run 'verification.json') (Join-Path $PSScriptRoot 'build\cpu-damage-tests\verification.json')
Write-Output "Original CPU damage boundary passed: $run"
