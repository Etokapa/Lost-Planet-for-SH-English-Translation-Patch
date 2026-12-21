param()
$ErrorActionPreference='Stop'
$application=Join-Path $PSScriptRoot 'build\lost-planet-windows.exe'
$assets=Join-Path (Split-Path -Parent $PSScriptRoot) 'Build\Windows\Lost Planet SH Windows\assets'
$run=Join-Path $PSScriptRoot ('build\fog-tests\'+[Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $run | Out-Null
$hash=(Get-FileHash $application).Hash
$arguments=@('--fog-check','--silent','--no-vsync','--fps=60','--msaa=0','--render-scale=1','--orientation=landscape-left','--resolution=854x480',('"--assets='+$assets+'"'),('"--data='+$run+'"'))
$process=Start-Process -FilePath $application -ArgumentList $arguments -WindowStyle Hidden -PassThru
if(-not $process.WaitForExit(20000)){Stop-Process -Id $process.Id;throw 'Owned fog GPU check timed out'}
if($process.ExitCode -ne 0){Get-Content (Join-Path $run 'Player1\engine.log') -Tail 12;throw "Fog GPU check failed: $run"}
$report=Get-Content (Join-Path $run 'Player1\fog-verification.json') -Raw | ConvertFrom-Json
if(-not $report.passed -or $report.cases.Count -ne 11 -or $report.geometryPasses -lt 1 -or $report.geometryPasses -ne $report.effectPasses -or $report.engineSha256 -ne $hash -or (Get-FileHash $application).Hash -ne $hash){throw 'Fog GPU evidence/identity mismatch'}
[ordered]@{executableSha256=$hash;assetManifestSha256=(Get-FileHash (Join-Path $assets 'manifest.json')).Hash;
    report=$report;windowedOnly=$true;desktopModeChanged=$false;scope='Native shader fog pass boundaries and linear/additive pixel colors; not original-runtime visual parity';testedUtc=[DateTime]::UtcNow.ToString('O')} |
    ConvertTo-Json -Depth 8 | Set-Content (Join-Path $run 'verification.json') -Encoding utf8
Copy-Item (Join-Path $run 'verification.json') (Join-Path $PSScriptRoot 'build\fog-tests\verification.json')
Write-Output "Geometry/effect fog GPU pixels passed: $run"
