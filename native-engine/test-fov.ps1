param()
$ErrorActionPreference='Stop'
$application=Join-Path $PSScriptRoot 'build\lost-planet-windows.exe'
$assets=Join-Path (Split-Path -Parent $PSScriptRoot) 'Build\Windows\Lost Planet SH Windows\assets'
$root=Join-Path $PSScriptRoot 'build\fov-tests'
$run=Join-Path $root ([Guid]::NewGuid().ToString('N'));New-Item -ItemType Directory -Path $run | Out-Null
foreach($orientation in @('landscape-left','landscape-right','portrait')){
    $size=if($orientation -eq 'portrait'){'480x854'}else{'854x480'}
    $data=Join-Path $run $orientation
    $arguments=@('--fov-check','--silent','--no-vsync','--fps=60',"--orientation=$orientation","--resolution=$size",('"--assets='+$assets+'"'),('"--data='+$data+'"'))
    $process=Start-Process -FilePath $application -ArgumentList $arguments -WindowStyle Hidden -PassThru
    if(-not $process.WaitForExit(15000)){Stop-Process -Id $process.Id;throw 'Owned FOV fixture timed out'}
    if($process.ExitCode -ne 0){throw "FOV fixture failed: $orientation; inspect $data"}
    $log=Get-Content -LiteralPath (Join-Path $data 'Player1\engine.log') -Raw
    if($log -notmatch 'FOV keys: Page Up/Down, 30/120 limits, two-degree steps and persisted default 56 passed'){throw 'Missing FOV event-path evidence'}
    $report=Get-Content -LiteralPath (Join-Path $data 'Player1\diagnostics\shareable-report.json') -Raw | ConvertFrom-Json
    if($report.events.Count -lt 1 -or -not $report.gpu.renderer -or $report.display.fieldOfView -ne 56){throw 'Application diagnostics export incomplete'}
}
[ordered]@{executableSha256=(Get-FileHash $application).Hash;assetManifestSha256=(Get-FileHash (Join-Path $assets 'manifest.json')).Hash;
    orientations=@('landscape-left','landscape-right','portrait');keyboardEventPath=$true;minimum=30;maximum=120;default=56;persisted=$true;shareableDiagnosticsExport=$true;windowedOnly=$true} |
    ConvertTo-Json | Set-Content -LiteralPath (Join-Path $run 'verification.json') -Encoding utf8
Copy-Item -LiteralPath (Join-Path $run 'verification.json') -Destination (Join-Path $root 'verification.json')
Write-Output "FOV key limits, steps, persistence and rendering passed in all three windowed orientations: $run"
