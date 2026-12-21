param([string]$OriginalGame=$env:LPSH_ORIGINAL_GAME, [switch]$CompareTurns,
    [ValidateSet('turn','anchor','anchor-hook','grenade','grenade-wall')][string]$Scenario='turn', [switch]$CompareAnchor, [switch]$CompareGrenade, [switch]$CompareHook)
$ErrorActionPreference='Stop'
if($CompareTurns -and $Scenario -ne 'turn'){throw 'Turn comparison requires the turn reference scenario'}
if($CompareAnchor -and $Scenario -ne 'anchor'){throw 'Anchor comparison requires the anchor reference scenario'}
if($CompareGrenade -and $Scenario -notin @('grenade','grenade-wall')){throw 'Grenade comparison requires a grenade reference scenario'}
if($CompareHook -and $Scenario -ne 'anchor-hook'){throw 'Hook comparison requires the anchor-hook reference scenario'}
$root=Split-Path -Parent $PSScriptRoot
$jdk=Join-Path $root 'tools\jdk-26\bin'
$directory=Join-Path $PSScriptRoot ('build\reference-tests\'+[Guid]::NewGuid().ToString('N'))
$classes=Join-Path $directory 'classes';New-Item -ItemType Directory -Path $classes -Force | Out-Null
$originalHash=(Get-FileHash -LiteralPath (Join-Path $OriginalGame 'bin\Lost_Planet.jar')).Hash
$spHash=(Get-FileHash -LiteralPath (Join-Path $OriginalGame 'sp\Lost_Planet.sp')).Hash
& (Join-Path $jdk 'javac.exe') --add-modules jdk.jdi -d $classes (Join-Path $PSScriptRoot 'tools\ReferencePackage.java') (Join-Path $PSScriptRoot 'tools\ReferenceCapture.java')
if($LASTEXITCODE -ne 0){throw 'Reference recorder compilation failed'}
try{
    & (Join-Path $jdk 'java.exe') --add-modules jdk.jdi -cp $classes ReferenceCapture $OriginalGame (Join-Path $root 'tools\opendoja-lpsh-0.2.5.jar') $directory $Scenario
    if($LASTEXITCODE -ne 0){throw "Original-runtime capture failed; inspect $directory"}
    if($CompareTurns){
        $application=Join-Path $PSScriptRoot 'build\lost-planet-windows.exe';$test=Join-Path $PSScriptRoot 'build\player_turn_tests.exe'
        $library=Join-Path $PSScriptRoot 'build\engine_core.lib'
        if((Get-Item -LiteralPath $application).LastWriteTimeUtc -lt (Get-Item -LiteralPath $library).LastWriteTimeUtc){throw 'Rebuild the game before comparing its core to reference poses'}
        & $test --recorded (Join-Path $directory 'frames.jsonl')
        if($LASTEXITCODE -ne 0){throw 'Native gameplay yaw differs from recorded original-game poses'}
        $manifestPath=Join-Path $root 'Build\Windows\Lost Planet SH Windows\assets\manifest.json'
        $manifest=Get-Content -LiteralPath $manifestPath -Raw | ConvertFrom-Json
        if($manifest.originalSha256 -ne $originalHash){throw 'Reference capture and native assets use different original packages'}
        $report=@{executableSha256=(Get-FileHash -LiteralPath $application).Hash;nativeTestSha256=(Get-FileHash -LiteralPath $test).Hash;
            assetManifestSha256=(Get-FileHash -LiteralPath $manifestPath).Hash;originalJarSha256=$originalHash;originalSpSha256=$spHash;
            emulatorSha256=(Get-FileHash -LiteralPath (Join-Path $root 'tools\opendoja-lpsh-0.2.5.jar')).Hash;
            traceSha256=(Get-FileHash -LiteralPath (Join-Path $directory 'frames.jsonl')).Hash;testedUtc=[DateTime]::UtcNow.ToString('O');
            sourcePlayingFrames=90;comparedQuickTurnPoses=3;referenceRuntime='Original bytecode / OpenDoJa preservation runtime';gameplayHooks=$false;
            forcedMissionState=$false;fullGameplayParity=$false;internetTest=$false} | ConvertTo-Json
        $report | Set-Content -LiteralPath (Join-Path $directory 'native-comparison.json') -Encoding utf8
        $report | Set-Content -LiteralPath (Join-Path $PSScriptRoot 'build\reference-tests\verification.json') -Encoding utf8
    }
    if($CompareAnchor){
        $application=Join-Path $PSScriptRoot 'build\lost-planet-windows.exe';$test=Join-Path $PSScriptRoot 'build\traversal_tests.exe'
        $library=Join-Path $PSScriptRoot 'build\engine_core.lib'
        if((Get-Item -LiteralPath $application).LastWriteTimeUtc -lt (Get-Item -LiteralPath $library).LastWriteTimeUtc){throw 'Rebuild the game before comparing its anchor state'}
        & $test --recorded (Join-Path $directory 'frames.jsonl')
        if($LASTEXITCODE -ne 0){throw 'Native flight/recovery differs from actual original anchor poses'}
        $manifestPath=Join-Path $root 'Build\Windows\Lost Planet SH Windows\assets\manifest.json'
        if((Get-Content -LiteralPath $manifestPath -Raw | ConvertFrom-Json).originalSha256 -ne $originalHash){throw 'Anchor reference and native assets use different original packages'}
        $report=@{executableSha256=(Get-FileHash -LiteralPath $application).Hash;nativeTestSha256=(Get-FileHash -LiteralPath $test).Hash;
            assetManifestSha256=(Get-FileHash -LiteralPath $manifestPath).Hash;originalJarSha256=$originalHash;originalSpSha256=$spHash;
            emulatorSha256=(Get-FileHash -LiteralPath (Join-Path $root 'tools\opendoja-lpsh-0.2.5.jar')).Hash;
            traceSha256=(Get-FileHash -LiteralPath (Join-Path $directory 'frames.jsonl')).Hash;testedUtc=[DateTime]::UtcNow.ToString('O');
            sourcePlayingFrames=90;comparedAnchorPoses=6;missedShotRecoverySeconds=1.2;recordedLaunchOrientation=$true;partialStepCheckpointMatches=$true;
            hookedPullCompared=$false;fullGameplayParity=$false;gameplayHooks=$false;forcedMissionState=$false;internetTest=$false} | ConvertTo-Json
        $report | Set-Content -LiteralPath (Join-Path $directory 'native-anchor-comparison.json') -Encoding utf8
        $summary=Join-Path $PSScriptRoot 'build\anchor-reference-tests';New-Item -ItemType Directory -Path $summary -Force | Out-Null
        $report | Set-Content -LiteralPath (Join-Path $summary 'verification.json') -Encoding utf8
    }
    if($CompareHook){
        $application=Join-Path $PSScriptRoot 'build\lost-planet-windows.exe';$test=Join-Path $PSScriptRoot 'build\traversal_tests.exe'
        if((Get-Item -LiteralPath $application).LastWriteTimeUtc -lt (Get-Item -LiteralPath (Join-Path $PSScriptRoot 'build\engine_core.lib')).LastWriteTimeUtc){throw 'Rebuild the game before comparing its hooked pull'}
        $assets=Join-Path $root 'Build\Windows\Lost Planet SH Windows\assets';$manifestPath=Join-Path $assets 'manifest.json'
        if((Get-Content -LiteralPath $manifestPath -Raw | ConvertFrom-Json).originalSha256 -ne $originalHash){throw 'Hook reference and native assets use different original packages'}
        & $test --recorded-hook (Join-Path $directory 'frames.jsonl') $assets
        if($LASTEXITCODE -ne 0){throw 'Native hooked pull/recovery differs from the original recording'}
        $capture=Get-Content -LiteralPath (Join-Path $directory 'capture-verification.json') -Raw | ConvertFrom-Json
        if(-not $capture.anchorHookedObserved){throw 'Original recording did not observe an anchor wall hook'}
        $report=@{executableSha256=(Get-FileHash -LiteralPath $application).Hash;nativeTestSha256=(Get-FileHash -LiteralPath $test).Hash;
            assetManifestSha256=(Get-FileHash -LiteralPath $manifestPath).Hash;originalJarSha256=$originalHash;originalSpSha256=$spHash;
            emulatorSha256=(Get-FileHash -LiteralPath (Join-Path $root 'tools\opendoja-lpsh-0.2.5.jar')).Hash;traceSha256=$capture.traceSha256;
            testedUtc=[DateTime]::UtcNow.ToString('O');sourcePlayingFrames=$capture.samples;comparedBodyPoses=13;comparedHeadPoses=2;positionTolerance=.02;
            nativeSeededFromRecording=$true;partialStepCheckpointMatches=$true;hookedPullCompared=$true;recoveryJumpCompared=$true;
            groundedStateCompared=$true;verticalVelocityCompared=$true;
            originalCaptureForcedMissionState=$false;gameplayHooks=$false;fullGameplayParity=$false;internetTest=$false} | ConvertTo-Json -Depth 6
        $summary=Join-Path $PSScriptRoot 'build\hook-reference-tests';New-Item -ItemType Directory -Path $summary -Force | Out-Null
        $report | Set-Content -LiteralPath (Join-Path $summary 'verification.json') -Encoding utf8
        $report | Set-Content -LiteralPath (Join-Path $directory 'native-hook-comparison.json') -Encoding utf8
    }
    if($CompareGrenade){
        $application=Join-Path $PSScriptRoot 'build\lost-planet-windows.exe';$test=Join-Path $PSScriptRoot 'build\grenade_tests.exe'
        if((Get-Item -LiteralPath $application).LastWriteTimeUtc -lt (Get-Item -LiteralPath (Join-Path $PSScriptRoot 'build\engine_core.lib')).LastWriteTimeUtc){throw 'Rebuild the game before comparing its grenade flight'}
        $assets=Join-Path $root 'Build\Windows\Lost Planet SH Windows\assets';$manifestPath=Join-Path $assets 'manifest.json'
        if((Get-Content -LiteralPath $manifestPath -Raw | ConvertFrom-Json).originalSha256 -ne $originalHash){throw 'Grenade reference and native assets use different original packages'}
        & $test --recorded (Join-Path $directory 'frames.jsonl') $assets
        if($LASTEXITCODE -ne 0){throw 'Native grenade flight differs from the original recording'}
        $capture=Get-Content -LiteralPath (Join-Path $directory 'capture-verification.json') -Raw | ConvertFrom-Json
        $comparison=@{scenario=$Scenario;traceSha256=$capture.traceSha256;comparedPoses=21;wallRedirectionObserved=$capture.wallRedirectionObserved;
            sourcePlayingFrames=$capture.samples;positionTolerance=.015;recordedLaunchOrientation=$true;partialStepCheckpointMatches=$true;
            gameplayHooks=$false;forcedMissionState=$false;fullGameplayParity=$false;testedUtc=[DateTime]::UtcNow.ToString('O')}
        $hash=(Get-FileHash -LiteralPath $application).Hash;$summary=Join-Path $PSScriptRoot 'build\grenade-reference-tests'
        New-Item -ItemType Directory -Path $summary -Force | Out-Null;$summaryPath=Join-Path $summary 'verification.json';$comparisons=@()
        if(Test-Path -LiteralPath $summaryPath){$old=Get-Content -LiteralPath $summaryPath -Raw | ConvertFrom-Json
            if($old.executableSha256 -eq $hash){$comparisons+=@($old.comparisons | Where-Object {$_.scenario -ne $Scenario})}}
        $comparisons+=,$comparison
        $report=@{executableSha256=$hash;nativeTestSha256=(Get-FileHash -LiteralPath $test).Hash;assetManifestSha256=(Get-FileHash -LiteralPath $manifestPath).Hash;
            originalJarSha256=$originalHash;originalSpSha256=$spHash;emulatorSha256=(Get-FileHash -LiteralPath (Join-Path $root 'tools\opendoja-lpsh-0.2.5.jar')).Hash;
            testedUtc=[DateTime]::UtcNow.ToString('O');comparisons=$comparisons;fullGameplayParity=$false;internetTest=$false} | ConvertTo-Json -Depth 8
        $report | Set-Content -LiteralPath $summaryPath -Encoding utf8
        $report | Set-Content -LiteralPath (Join-Path $directory 'native-grenade-comparison.json') -Encoding utf8
    }
}finally{
    if((Get-FileHash -LiteralPath (Join-Path $OriginalGame 'bin\Lost_Planet.jar')).Hash -ne $originalHash -or (Get-FileHash -LiteralPath (Join-Path $OriginalGame 'sp\Lost_Planet.sp')).Hash -ne $spHash){throw 'Original reference JAR/SP changed'}
}
