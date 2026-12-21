param()
$ErrorActionPreference='Stop'
$application=Join-Path $PSScriptRoot 'build\lost-planet-windows.exe'
$assets=Join-Path (Split-Path -Parent $PSScriptRoot) 'Build\Windows\Lost Planet SH Windows\assets'
$run=Join-Path $PSScriptRoot ('build\effect-render-tests\'+[Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $run | Out-Null
$hash=(Get-FileHash $application).Hash
$arguments=@('--effects-check','--mission=7-4','--smoke-duration=3.5','--silent','--no-vsync','--fps=60','--msaa=0','--render-scale=1','--orientation=landscape-left','--resolution=854x480',('"--assets='+$assets+'"'),('"--data='+$run+'"'))
$process=Start-Process -FilePath $application -ArgumentList $arguments -WindowStyle Hidden -PassThru
if(-not $process.WaitForExit(20000)){Stop-Process -Id $process.Id;throw 'Owned world-effects render check timed out'}
if($process.ExitCode -ne 0){Get-Content (Join-Path $run 'Player1\engine.log') -Tail 12;throw "World-effects render check failed: $run"}
$report=Get-Content (Join-Path $run 'Player1\effects-verification.json') -Raw | ConvertFrom-Json
if(-not $report.passed -or $report.effectKinds -ne 16 -or $report.draws.Count -ne 16 -or @($report.draws | Where-Object {$_ -lt 1}).Count -or $report.soldierFreezeDraws -lt 1 -or $report.soldierTexturedDeathDraws -lt 1 -or $report.engineSha256 -ne $hash -or (Get-FileHash $application).Hash -ne $hash){throw 'World-effects evidence/identity mismatch'}
if($report.energyChargeDraws -lt 1 -or $report.energyChargeFrameMask -ne 15 -or $report.energyPulseDraws -lt 1 -or $report.energyReleaseDraws -lt 1 -or $report.totalShots -ne 2 -or $report.energyFlightDraws -lt 1 -or $report.plasmaFlightDraws -lt 2 -or ($report.plasmaFlightDraws % 2)){throw 'Weapon charge/release or flight evidence missing'}
if($report.weaponMarkerDraws -lt 1 -or $report.grenadeMarkerDraws -lt 1){throw 'Ground weapon or grenade marker not submitted'}
if($report.heatDropDraws -lt 1 -or $report.heatCollectionDraws -lt 1){throw 'T-ENG world glow or collection effect not submitted'}
if($report.hudLifeTrailDraws -lt 1 -or $report.hudHeatHighlightDraws -lt 1){throw 'LIFE trail or T-ENG HUD highlight not submitted'}
[ordered]@{executableSha256=$hash;assetManifestSha256=(Get-FileHash (Join-Path $assets 'manifest.json')).Hash;
    report=$report;windowedOnly=$true;desktopModeChanged=$false;scope='Explicit fixture submits all native effect kinds, soldier death and both ground pickup marker batches. Selected Energy and Plasma loadouts exercise actual fire/hold/release input through both projectile forms. Not a normal mission replay or original-device pixel comparison.';testedUtc=[DateTime]::UtcNow.ToString('O')} |
    ConvertTo-Json -Depth 8 | Set-Content (Join-Path $run 'verification.json') -Encoding utf8
Copy-Item (Join-Path $run 'verification.json') (Join-Path $PSScriptRoot 'build\effect-render-tests\verification.json')
Write-Output "World-effects GPU submissions passed: $run"
