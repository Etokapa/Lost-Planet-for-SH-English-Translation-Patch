param([string]$OriginalGame=$env:LPSH_ORIGINAL_GAME)
$ErrorActionPreference='Stop'
$jar=Join-Path $OriginalGame 'bin\Lost_Planet.jar'
$sdk=Join-Path (Split-Path -Parent $PSScriptRoot) 'tools\iDKStar2.0\lib\star_classes.zip'
$jdk=Join-Path $env:LOCALAPPDATA 'LostPlanetSH\build-tools\jdk-25\bin'
$directory=Join-Path $PSScriptRoot ('build\auto-aim-tests\'+[Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $directory | Out-Null
$originalHash=(Get-FileHash $jar).Hash;$classpath="$jar;$sdk"
& (Join-Path $jdk 'javac.exe') -cp $classpath -d $directory (Join-Path $PSScriptRoot 'tests\OriginalAimProbe.java') (Join-Path $PSScriptRoot 'tests\reference-sdk\com\docomostar\ui\Graphics.java')
if($LASTEXITCODE -ne 0){throw 'Original auto-aim oracle compilation failed'}
$trace=Join-Path $directory 'slots.jsonl'
& (Join-Path $jdk 'java.exe') -cp "$directory;$classpath" OriginalAimProbe | Set-Content $trace -Encoding utf8
if($LASTEXITCODE -ne 0){throw 'Original auto-aim oracle failed'}
& (Join-Path $PSScriptRoot 'build\projectile_tests.exe') --aim $trace
if($LASTEXITCODE -ne 0){throw 'Auto-aim/reference comparison failed'}
if((Get-FileHash $jar).Hash -ne $originalHash){throw 'Original reference package changed'}
[ordered]@{originalJarSha256=$originalHash;nativeTestSha256=(Get-FileHash (Join-Path $PSScriptRoot 'build\projectile_tests.exe')).Hash;
    executableSha256=(Get-FileHash (Join-Path $PSScriptRoot 'build\lost-planet-windows.exe')).Hash;
    assetManifestSha256=(Get-FileHash (Join-Path (Split-Path -Parent $PSScriptRoot) 'Build\Windows\Lost Planet SH Windows\assets\manifest.json')).Hash;
    comparedSlotRefreshes=1200;traceSha256=(Get-FileHash $trace).Hash;originalMethods=@('AddAutoAimReqElem','FixAutoAimOrder');sdkColorStub=$true;graphicsInvoked=$false;testedUtc=[DateTime]::UtcNow.ToString('O')} |
    ConvertTo-Json | Set-Content (Join-Path $directory 'verification.json') -Encoding utf8
Copy-Item (Join-Path $directory 'verification.json') (Join-Path $PSScriptRoot 'build\auto-aim-tests\verification.json')
Write-Output "Original target-slot comparison passed: $directory"
