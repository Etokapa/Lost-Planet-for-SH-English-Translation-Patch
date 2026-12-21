param([string]$OriginalGame=$env:LPSH_ORIGINAL_GAME)
$ErrorActionPreference='Stop'
$jar=Join-Path $OriginalGame 'bin\Lost_Planet.jar'
$sdk=Join-Path (Split-Path -Parent $PSScriptRoot) 'tools\iDKStar2.0\lib\star_classes.zip'
$jdk=Join-Path $env:LOCALAPPDATA 'LostPlanetSH\build-tools\jdk-25\bin'
$run=Join-Path $PSScriptRoot ('build\cyclops-shot-tests\'+[Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $run | Out-Null
$originalHash=(Get-FileHash $jar).Hash;$classpath="$jar;$sdk"
& (Join-Path $jdk 'javac.exe') -cp $classpath -d $run (Join-Path $PSScriptRoot 'tests\OriginalCyclopsShotProbe.java') (Join-Path $PSScriptRoot 'tests\reference-sdk\com\docomostar\ui\Graphics.java') (Join-Path $PSScriptRoot 'tests\reference-sdk\com\docomostar\ui\util3d\Vector3D.java') (Join-Path $PSScriptRoot 'tests\reference-sdk\com\docomostar\ui\util3d\Transform.java') (Join-Path $PSScriptRoot 'tests\reference-sdk\com\docomostar\ui\util3d\FastMath.java')
if($LASTEXITCODE -ne 0){throw 'Original Cyclops shot probe compilation failed'}
$trace=Join-Path $run 'aim.csv'
& (Join-Path $jdk 'java.exe') -cp "$run;$classpath" OriginalCyclopsShotProbe | Set-Content $trace -Encoding utf8
if($LASTEXITCODE -ne 0){throw 'Original Cyclops shot probe failed'}
& (Join-Path $PSScriptRoot 'build\cyclops_tests.exe') $trace
if($LASTEXITCODE -ne 0){throw 'Cyclops aiming/integration comparison failed'}
if((Get-FileHash $jar).Hash -ne $originalHash){throw 'Original reference package changed'}
[ordered]@{executableSha256=(Get-FileHash (Join-Path $PSScriptRoot 'build\lost-planet-windows.exe')).Hash;
    assetManifestSha256=(Get-FileHash (Join-Path (Split-Path -Parent $PSScriptRoot) 'Build\Windows\Lost Planet SH Windows\assets\manifest.json')).Hash;
    nativeTestSha256=(Get-FileHash (Join-Path $PSScriptRoot 'build\cyclops_tests.exe')).Hash;originalJarSha256=$originalHash;sdkSha256=(Get-FileHash $sdk).Hash;
    traceSha256=(Get-FileHash $trace).Hash;originalAimCases=36;nativeHostGuestAimCases=72;nativeCooldownCases=72;originalPlayerBoxCases=200;subdividedFlightCases=2;originalDownEffectCases=60;nativeSoloCoopDownEffectCases=120;originalMethods=@('DCyclopsShotCommon','DCyclopsDead2','Mgr3d.GetCollision','Mgr3d.transform');
    scope='Historical target/launch origin; cooling RNG and queries; actual native projectiles; guardian down-effect type, quarter-turn position, one RNG draw and native snapshot continuation';
    adapter='Shot vertical-vector/Atan2 adapter; axis-normal box shim; death cases use original transform with quarter-turn/fixed-conversion shim, no ground and no-op object pose setters';graphicsInvoked=$false;originalBulletCreationInvoked=$false;testedUtc=[DateTime]::UtcNow.ToString('O')} |
    ConvertTo-Json | Set-Content (Join-Path $run 'verification.json') -Encoding utf8
Copy-Item (Join-Path $run 'verification.json') (Join-Path $PSScriptRoot 'build\cyclops-shot-tests\verification.json')
Write-Output "Original Cyclops aim/projectile/down-effects comparison passed: $run"
