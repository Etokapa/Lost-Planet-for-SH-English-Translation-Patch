param()
$ErrorActionPreference='Stop'
$application=Join-Path $PSScriptRoot 'build\lost-planet-windows.exe'
$assets=Join-Path (Split-Path -Parent $PSScriptRoot) 'Build\Windows\Lost Planet SH Windows\assets'
$run=Join-Path $PSScriptRoot ('build\vehicle-startup-tests\'+[Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $run | Out-Null
$hash=(Get-FileHash $application).Hash;$reports=@()
foreach($mission in @('3-1','7-2')){
    $data=Join-Path $run $mission
    $arguments=@('--startup-vehicle-check',('--mission='+$mission),'--silent','--no-vsync','--fps=60','--msaa=0','--render-scale=1','--orientation=landscape-left','--resolution=854x480',('"--assets='+$assets+'"'),('"--data='+$data+'"'))
    $process=Start-Process -FilePath $application -ArgumentList $arguments -WindowStyle Hidden -PassThru
    if(-not $process.WaitForExit(20000)){Stop-Process -Id $process.Id;throw "Owned startup check timed out: $mission"}
    if($process.ExitCode -ne 0){Get-Content (Join-Path $data 'Player1\engine.log') -Tail 12;throw "Startup check failed: $mission"}
    $report=Get-Content (Join-Path $data 'Player1\vehicle-startup-verification.json') -Raw | ConvertFrom-Json
    if(-not $report.passed -or $report.mission -ne $mission -or $report.vehicle -ne 0 -or $report.owner -ne 0 -or -not $report.bearingPreserved -or $report.vehicleDraws -lt 1 -or $report.forcedStateEdits -or $report.engineSha256 -ne $hash){throw "Startup evidence mismatch: $mission"}
    $reports+=,$report
}
if((Get-FileHash $application).Hash -ne $hash){throw 'Startup executable changed while testing'}
[ordered]@{executableSha256=$hash;assetManifestSha256=(Get-FileHash (Join-Path $assets 'manifest.json')).Hash;
    reports=$reports;windowedOnly=$true;desktopModeChanged=$false;scope='Two authored live mounted mission boots and production vehicle submissions, no input/state forcing; not full mission completion or original-device visual parity';testedUtc=[DateTime]::UtcNow.ToString('O')} |
    ConvertTo-Json -Depth 8 | Set-Content (Join-Path $run 'verification.json') -Encoding utf8
Copy-Item (Join-Path $run 'verification.json') (Join-Path $PSScriptRoot 'build\vehicle-startup-tests\verification.json')
Write-Output "Authored mounted starts/windowed vehicle submissions passed: $run"
