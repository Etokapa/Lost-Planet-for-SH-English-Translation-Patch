param([ValidateSet('landscape-left','landscape-right','portrait')][string]$Orientation='landscape-left',[switch]$CheckReticle,[switch]$CheckMuzzle)
$ErrorActionPreference='Stop'
$application=Join-Path $PSScriptRoot 'build\lost-planet-windows.exe'
$assets=Join-Path (Split-Path -Parent $PSScriptRoot) 'Build\Windows\Lost Planet SH Windows\assets'
$run=Join-Path $PSScriptRoot ('build\combat-tests\'+[Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $run | Out-Null
$hash=(Get-FileHash $application).Hash
$resolution=if($Orientation -eq 'portrait'){'480x854'}else{'854x480'}
$arguments=@('--combat-smoke','--silent','--no-vsync','--fps=60','--msaa=0','--render-scale=1',"--orientation=$Orientation","--resolution=$resolution",'--capture-results',('"--capture='+$run+'\results.bmp"'),('"--assets='+$assets+'"'),('"--data='+$run+'"'))
if($CheckMuzzle){$arguments+='--capture-muzzle'}
$process=Start-Process -FilePath $application -ArgumentList $arguments -PassThru -WindowStyle Hidden
if(-not $process.WaitForExit(25000)){Stop-Process -Id $process.Id;throw 'Owned combat smoke check timed out'}
if($process.ExitCode -ne 0){Get-Content (Join-Path $run 'Player1\engine.log') -Tail 10;throw "Native combat failed: $run"}
$report=Get-Content (Join-Path $run 'Player1\combat-verification.json') -Raw | ConvertFrom-Json
if(-not $report.passed -or $report.forcedStateEdits -or $report.kills -ne 4 -or $report.enemyHitFlashDraws -lt 1 -or $report.engineSha256 -ne $hash -or (Get-FileHash $application).Hash -ne $hash){throw 'Combat completion/hit flash/identity acceptance failed'}
if($CheckReticle -and ($report.neutralAimDraws -le 0 -or $report.redAimDraws -le 0)){throw 'Original neutral/red reticle did not both render during normal combat'}
if($CheckMuzzle -and ($report.muzzleDraws -le 0 -or $report.muzzleAtlasErrors -ne 0 -or -not $report.capturedMuzzle -or -not(Test-Path (Join-Path $run 'Player1\muzzle.bmp')))){throw 'Live muzzle atlas/capture acceptance failed'}
[ordered]@{executableSha256=$hash;assetManifestSha256=(Get-FileHash (Join-Path $assets 'manifest.json')).Hash;report=$report;windowedOnly=$true;fullCampaignAcceptance=$false} |
    ConvertTo-Json -Depth 6 | Set-Content (Join-Path $run 'verification.json') -Encoding utf8
Copy-Item (Join-Path $run 'verification.json') (Join-Path $PSScriptRoot 'build\combat-tests\verification.json')
if($CheckReticle){Copy-Item (Join-Path $run 'verification.json') (Join-Path $PSScriptRoot "build\combat-tests\reticle-$Orientation-verification.json")}
Write-Output "Mission 1 windowed GPU combat and result, ordinary inputs only, passed: $run"
