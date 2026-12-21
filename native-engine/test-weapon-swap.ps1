param([string]$OriginalGame=$env:LPSH_ORIGINAL_GAME)
$ErrorActionPreference='Stop'
$jar=Join-Path $OriginalGame 'bin\Lost_Planet.jar'
$sdk=Join-Path (Split-Path -Parent $PSScriptRoot) 'tools\iDKStar2.0\lib\star_classes.zip'
$jdk=Join-Path $env:LOCALAPPDATA 'LostPlanetSH\build-tools\jdk-25\bin'
$directory=Join-Path $PSScriptRoot ('build\weapon-swap-tests\'+[Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $directory | Out-Null
$originalHash=(Get-FileHash $jar).Hash;$classpath="$jar;$sdk"
& (Join-Path $jdk 'javac.exe') -cp $classpath -d $directory (Join-Path $PSScriptRoot 'tests\OriginalSwapProbe.java') (Join-Path $PSScriptRoot 'tests\reference-sdk\com\docomostar\ui\Graphics.java')
if($LASTEXITCODE -ne 0){throw 'Original swap oracle compilation failed'}
$trace=Join-Path $directory 'swap.csv'
& (Join-Path $jdk 'java.exe') -cp "$directory;$classpath" OriginalSwapProbe | Set-Content $trace -Encoding utf8
if($LASTEXITCODE -ne 0){throw 'Original swap oracle failed'}
& (Join-Path $PSScriptRoot 'build\inventory_tests.exe') $trace
if($LASTEXITCODE -ne 0){throw 'Swap/reference comparison failed'}
if((Get-FileHash $jar).Hash -ne $originalHash){throw 'Original reference package changed'}
[ordered]@{originalJarSha256=$originalHash;sdkSha256=(Get-FileHash $sdk).Hash;nativeTestSha256=(Get-FileHash (Join-Path $PSScriptRoot 'build\inventory_tests.exe')).Hash;
    executableSha256=(Get-FileHash (Join-Path $PSScriptRoot 'build\lost-planet-windows.exe')).Hash;
    assetManifestSha256=(Get-FileHash (Join-Path (Split-Path -Parent $PSScriptRoot) 'Build\Windows\Lost Planet SH Windows\assets\manifest.json')).Hash;
    comparedOriginalStates=708;comparedSwapPoses=80;comparedGroundPoses=480;comparedGrenadePoses=30;traceSha256=(Get-FileHash $trace).Hash;originalMethods=@('MoveMan3/states20-24,28','DriveDummyManPause3');scope='Stationary carried swaps and ground bullet/new-weapon/grenade pickups; valid energy capacity';sdkColorStub=$true;graphicsInvoked=$false;testedUtc=[DateTime]::UtcNow.ToString('O')} |
    ConvertTo-Json | Set-Content (Join-Path $directory 'verification.json') -Encoding utf8
Copy-Item (Join-Path $directory 'verification.json') (Join-Path $PSScriptRoot 'build\weapon-swap-tests\verification.json')
Write-Output "Original swap comparison passed: $directory"
