param([string]$OriginalGame=$env:LPSH_ORIGINAL_GAME)
$ErrorActionPreference='Stop'
$jar=Join-Path $OriginalGame 'bin\Lost_Planet.jar'
$sdk=Join-Path (Split-Path -Parent $PSScriptRoot) 'tools\iDKStar2.0\lib\star_classes.zip'
$jdk=Join-Path $env:LOCALAPPDATA 'LostPlanetSH\build-tools\jdk-25\bin'
$directory=Join-Path $PSScriptRoot ('build\original-probe\'+[Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $directory | Out-Null
$originalHash=(Get-FileHash -LiteralPath $jar -Algorithm SHA256).Hash
$classpath="$jar;$sdk"
& (Join-Path $jdk 'javac.exe') -cp $classpath -d $directory (Join-Path $PSScriptRoot 'tests\OriginalLogicProbe.java') (Join-Path $PSScriptRoot 'tests\reference-sdk\com\docomostar\ui\Graphics.java')
if($LASTEXITCODE -ne 0){throw 'Original logic harness compilation failed'}
$trace=Join-Path $directory 'decisions.csv'
& (Join-Path $jdk 'java.exe') -cp "$directory;$classpath" OriginalLogicProbe | Set-Content -LiteralPath $trace -Encoding utf8
if($LASTEXITCODE -ne 0){throw 'Original JAR oracle failed'}
& (Join-Path $PSScriptRoot 'build\soldier_tests.exe') $trace
if($LASTEXITCODE -ne 0){throw 'Native soldier logic differs from original JAR'}
& (Join-Path $PSScriptRoot 'build\worm_tests.exe') $trace
if($LASTEXITCODE -ne 0){throw 'Native worm logic differs from original JAR'}
& (Join-Path $PSScriptRoot 'build\mantis_tests.exe') $trace
if($LASTEXITCODE -ne 0){throw 'Native mantis logic differs from original JAR'}
& (Join-Path $PSScriptRoot 'build\suit_ai_tests.exe') $trace
if($LASTEXITCODE -ne 0){throw 'Native old suit logic differs from original JAR'}
& (Join-Path $PSScriptRoot 'build\java_random_tests.exe') $trace
if($LASTEXITCODE -ne 0){throw 'Native RNG differs from original GRandom/Java'}
& (Join-Path $PSScriptRoot 'build\spider_tests.exe') $trace
if($LASTEXITCODE -ne 0){throw 'Native spider order differs from original JAR'}
& (Join-Path $PSScriptRoot 'build\player_turn_tests.exe') $trace
if($LASTEXITCODE -ne 0){throw 'Native player turning differs from original JAR'}
& (Join-Path $PSScriptRoot 'build\player_state_tests.exe') $trace
if($LASTEXITCODE -ne 0){throw 'Native player damage/death animations differ from original JAR'}
& (Join-Path $PSScriptRoot 'build\results_tests.exe') $trace
if($LASTEXITCODE -ne 0){throw 'Native mission progression differs from original JAR'}
& (Join-Path $PSScriptRoot 'build\chapter_tests.exe') --original-events $trace
if($LASTEXITCODE -ne 0){throw 'Native mission flag/branch dispatch differs from original JAR'}
& (Join-Path $PSScriptRoot 'build\cyclops_tests.exe') $trace
if($LASTEXITCODE -ne 0){throw 'Native Cyclops decisions differ from original JAR'}
if((Get-FileHash -LiteralPath $jar -Algorithm SHA256).Hash -ne $originalHash){throw 'Original reference package changed during probe'}
$verification=[ordered]@{originalJarSha256=$originalHash;nativeTestSha256=(Get-FileHash (Join-Path $PSScriptRoot 'build\soldier_tests.exe')).Hash;
    wormTestSha256=(Get-FileHash (Join-Path $PSScriptRoot 'build\worm_tests.exe')).Hash;mantisTestSha256=(Get-FileHash (Join-Path $PSScriptRoot 'build\mantis_tests.exe')).Hash;
    suitTestSha256=(Get-FileHash (Join-Path $PSScriptRoot 'build\suit_ai_tests.exe')).Hash;comparedOldSuitDecisions=5700;comparedNewSuitDecisions=1600;
    randomTestSha256=(Get-FileHash (Join-Path $PSScriptRoot 'build\java_random_tests.exe')).Hash;comparedRandomDraws=4900;
    spiderTestSha256=(Get-FileHash (Join-Path $PSScriptRoot 'build\spider_tests.exe')).Hash;comparedSpiderOrders=360;
    playerTurnTestSha256=(Get-FileHash (Join-Path $PSScriptRoot 'build\player_turn_tests.exe')).Hash;comparedPlayerTurnSteps=630;
    resultsTestSha256=(Get-FileHash (Join-Path $PSScriptRoot 'build\results_tests.exe')).Hash;comparedMissionAdvances=36;
    playerStateTestSha256=(Get-FileHash (Join-Path $PSScriptRoot 'build\player_state_tests.exe')).Hash;comparedPlayerReactionPoses=81;
    chapterTestSha256=(Get-FileHash (Join-Path $PSScriptRoot 'build\chapter_tests.exe')).Hash;comparedEventFlagBranches=2560;
    cyclopsTestSha256=(Get-FileHash (Join-Path $PSScriptRoot 'build\cyclops_tests.exe')).Hash;comparedCyclopsDecisions=33600;
    comparedDecisions=19200;comparedWormDecisions=11700;comparedMantisDecisions=900;traceSha256=(Get-FileHash $trace).Hash;testedUtc=[DateTime]::UtcNow.ToString('O');graphicsRenderingInvoked=$false;sdkColorConversionStub=$true} |
    ConvertTo-Json
$verification | Set-Content -LiteralPath (Join-Path $directory 'verification.json') -Encoding utf8
$verification | Set-Content -LiteralPath (Join-Path $PSScriptRoot 'build\original-probe\verification.json') -Encoding utf8
Write-Output "Original-JAR oracle comparison passed: $directory"
