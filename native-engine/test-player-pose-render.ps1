param()
$ErrorActionPreference='Stop'
$application=Join-Path $PSScriptRoot 'build\lost-planet-windows.exe'
$assets=Join-Path (Split-Path -Parent $PSScriptRoot) 'Build\Windows\Lost Planet SH Windows\assets'
$run=Join-Path $PSScriptRoot ('build\player-pose-render-tests\'+[Guid]::NewGuid().ToString('N'));New-Item -ItemType Directory -Path $run|Out-Null
$hash=(Get-FileHash $application).Hash
$arguments=@('--human-pose-check','--duration=5','--silent','--no-vsync','--fps=60','--msaa=0','--render-scale=1','--orientation=landscape-left','--resolution=854x480',('"--assets='+$assets+'"'),('"--data='+$run+'"'))
$process=Start-Process -FilePath $application -ArgumentList $arguments -WindowStyle Hidden -PassThru
if(-not $process.WaitForExit(20000)){Stop-Process -Id $process.Id;throw 'Owned human pose render check timed out'}
if($process.ExitCode -ne 0){Get-Content (Join-Path $run 'Player1\engine.log') -Tail 12;throw "Human pose render check failed: $run"}
$report=Get-Content (Join-Path $run 'Player1\human-pose-render-verification.json') -Raw|ConvertFrom-Json
if(-not $report.passed -or $report.forcedStateEdits -or $report.directionalDraws -le 0 -or $report.backwardDraws -le 0 -or -not $report.captured -or
 $report.engineSha256 -ne $hash -or (Get-FileHash $application).Hash -ne $hash -or -not(Test-Path (Join-Path $run 'Player1\human-pose.bmp'))){throw 'Human pose render proof/identity mismatch'}
[ordered]@{executableSha256=$hash;assetManifestSha256=(Get-FileHash (Join-Path $assets 'manifest.json')).Hash;report=$report;windowedOnly=$true;desktopModeChanged=$false;
 scope='Normal camera-look input followed by backward firing and Anchor; real human directional meshes and reverse walking submitted. Not original GPU parity.'}|
 ConvertTo-Json -Depth 6|Set-Content (Join-Path $run 'verification.json') -Encoding utf8
Copy-Item (Join-Path $run 'verification.json') (Join-Path $PSScriptRoot 'build\player-pose-render-tests\verification.json')
Write-Output "Human directional/backward windowed render passed: $run"
