$ErrorActionPreference='Stop'
$base=Join-Path $PSScriptRoot 'build\post-beacon-tests'
$run=Join-Path $base ([Guid]::NewGuid().ToString('N'))
$application=Join-Path $PSScriptRoot 'build\lost-planet-windows.exe'
$assets=Join-Path (Split-Path -Parent $PSScriptRoot) 'Build\Windows\Lost Planet SH Windows\assets'
$manifest=Join-Path $assets 'manifest.json'
$hash=(Get-FileHash $application).Hash
$assetHash=(Get-FileHash $manifest).Hash
New-Item -ItemType Directory -Path $run | Out-Null
$proof=[ordered]@{executableSha256=$hash;assetManifestSha256=$assetHash;windowedOnly=$true;desktopModeChanged=$false;forcedStateEdits=$true;
    scope='Mission 1-2 fixture uses post activation input from injected positions. Arena fixture renders local and opponent beacons, scoreboard, clock, ownership icons and a seeded combo that expires and awards points. Not a full match or original pixel comparison.'}
foreach($mode in @('campaign','arena')){
    $data=Join-Path $run $mode
    $option=if($mode -eq 'campaign'){'--mission2-smoke'}else{'--post-beacon-arena-check'}
    $orientation=if($mode -eq 'arena'){'portrait'}else{'landscape-left'}
    $resolution=if($mode -eq 'arena'){'480x854'}else{'854x480'}
    $arguments=@($option,'--silent','--no-vsync','--fps=60','--msaa=0','--render-scale=1',"--orientation=$orientation","--resolution=$resolution",('"--assets='+$assets+'"'),('"--data='+$data+'"'))
    $process=Start-Process -FilePath $application -ArgumentList $arguments -WindowStyle Hidden -PassThru
    if(-not $process.WaitForExit(25000)){Stop-Process -Id $process.Id;throw "Owned beacon check timed out: $mode"}
    if($process.ExitCode -ne 0){Get-Content (Join-Path $data 'Player1\engine.log') -Tail 12;throw "Beacon check failed: $mode"}
    $report=Get-Content (Join-Path $data 'Player1\post-beacon-verification.json') -Raw | ConvertFrom-Json
    if(-not $report.passed -or $report.engineSha256 -ne $hash -or $report.orientation -ne $orientation -or $report.arena -ne ($mode -eq 'arena') -or
        (Get-FileHash $application).Hash -ne $hash -or (Get-FileHash $manifest).Hash -ne $assetHash){throw "Incorrect beacon evidence: $mode"}
    if($mode -eq 'arena' -and ($report.comboDraws -le 0 -or $report.bonusDraws -le 0)){throw 'Arena did not render both combo stages'}
    $proof[$mode]=$report
}
$proof|ConvertTo-Json -Depth 6|Set-Content (Join-Path $run 'verification.json') -Encoding utf8
Copy-Item (Join-Path $run 'verification.json') (Join-Path $base 'verification.json')
Write-Output "Windowed Data Post beacons passed: $run"
