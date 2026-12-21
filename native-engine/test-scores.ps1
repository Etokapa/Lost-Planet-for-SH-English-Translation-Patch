param([string]$OriginalGame=$env:LPSH_ORIGINAL_GAME)
$ErrorActionPreference='Stop'
$workspace=Split-Path -Parent $PSScriptRoot
$jar=Join-Path $OriginalGame 'bin\Lost_Planet.jar'
$sdk=Join-Path $workspace 'tools\iDKStar2.0\lib\star_classes.zip'
$asm=Join-Path $workspace 'tools\deps\asm-9.8.jar'
$jdk=Join-Path $env:LOCALAPPDATA 'LostPlanetSH\build-tools\jdk-25\bin'
$assets=Join-Path $workspace 'Build\Windows\Lost Planet SH Windows\assets'
$root=Join-Path $PSScriptRoot 'build\score-reference-tests'
$run=Join-Path $root ([Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $run | Out-Null
$originalHash=(Get-FileHash -LiteralPath $jar).Hash
$classpath="$jar;$sdk;$asm"
& (Join-Path $jdk 'javac.exe') -cp $classpath -d $run (Join-Path $PSScriptRoot 'tests\OriginalScoreProbe.java') (Join-Path $PSScriptRoot 'tests\reference-sdk\com\docomostar\ui\Graphics.java')
if($LASTEXITCODE -ne 0){throw 'Original scoring oracle compilation failed'}
$cases=Join-Path $run 'native-cases.csv';$results=Join-Path $run 'original-results.csv'
& (Join-Path $PSScriptRoot 'build\results_tests.exe') --score-cases $assets $cases
if($LASTEXITCODE -ne 0){throw 'Native score cases failed'}
& (Join-Path $jdk 'java.exe') -cp "$run;$classpath" OriginalScoreProbe $jar $cases $results
if($LASTEXITCODE -ne 0){throw 'Original score/rank comparison failed'}
if((Get-FileHash -LiteralPath $jar).Hash -ne $originalHash){throw 'Original package changed during scoring comparison'}
$count=@(Import-Csv -LiteralPath $results).Count
if($count -ne 31680){throw 'Incomplete original score comparison'}
$report=[ordered]@{executableSha256=(Get-FileHash (Join-Path $PSScriptRoot 'build\lost-planet-windows.exe')).Hash;assetManifestSha256=(Get-FileHash (Join-Path $assets 'manifest.json')).Hash;
    originalJarSha256=$originalHash;nativeTestSha256=(Get-FileHash (Join-Path $PSScriptRoot 'build\results_tests.exe')).Hash;casesSha256=(Get-FileHash $cases).Hash;resultsSha256=(Get-FileHash $results).Hash;
    comparedCases=$count;authoredMissions=36;originalScoreBytecode=$true;originalRankMethod=$true;graphicsInvoked=$false;fullGameplayRecording=$false}
$report | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $run 'verification.json') -Encoding utf8
Copy-Item -LiteralPath (Join-Path $run 'verification.json') -Destination (Join-Path $root 'verification.json')
Write-Output "Original score/rank comparison passed: $run"
