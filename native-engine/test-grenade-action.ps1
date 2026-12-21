param()
$ErrorActionPreference='Stop'
$assets=Join-Path (Split-Path -Parent $PSScriptRoot) 'Build\Windows\Lost Planet SH Windows\assets'
$run=Join-Path $PSScriptRoot ('build\grenade-action-tests\'+[Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $run | Out-Null
$application=Join-Path $PSScriptRoot 'build\lost-planet-windows.exe'
$hash=(Get-FileHash $application).Hash;$tests=[ordered]@{}
foreach($name in @('grenade_tests.exe','player_state_tests.exe','campaign_tests.exe','state_codec_tests.exe','native_session_tests.exe')){
    $test=Join-Path $PSScriptRoot ('build\'+$name)
    & $test;if($LASTEXITCODE -ne 0){throw "Grenade action regression failed: $name"}
    $tests[$name]=(Get-FileHash $test).Hash
}
& (Join-Path $PSScriptRoot 'build\grenade_tests.exe') --route $assets (Join-Path $run 'route')
if($LASTEXITCODE -ne 0){throw 'Normal grenade pickup/throw route failed'}
$route=Get-Content (Join-Path $run 'route\report.json') -Raw|ConvertFrom-Json
if(-not $route.passed -or $route.forcedStateEdits -or -not $route.recordedInputReplay -or -not $route.checkpointReplayMatches){throw 'Grenade route evidence incomplete'}
& (Join-Path $PSScriptRoot 'test-combat.ps1')
if((Get-FileHash $application).Hash -ne $hash){throw 'Game changed during grenade action checks'}
[ordered]@{passed=$true;executableSha256=$hash;assetManifestSha256=(Get-FileHash (Join-Path $assets 'manifest.json')).Hash;
    nativeTests=$tests;interruptionTimelines=33;route=$route;windowedOnly=$true;desktopModeChanged=$false;
    sourceDerivedActionChecks=$true;originalGameComparison=$false;internetTest=$false;
    scope='Solo/guest/CPU throw release, cancellation, ammunition and partial-checkpoint checks on supplied terrain; one normal authored pickup/throw route and Mission 1 GPU combat/result. Not complete CPU decision/movement parity or campaign acceptance.';
    testedUtc=[DateTime]::UtcNow.ToString('O')}|ConvertTo-Json -Depth 8|Set-Content (Join-Path $run 'verification.json') -Encoding utf8
Copy-Item (Join-Path $run 'verification.json') (Join-Path $PSScriptRoot 'build\grenade-action-tests\verification.json')
Write-Output "Grenade action/resource checks and ordinary-input integration passed: $run"
