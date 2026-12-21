param([ValidateSet('30','60','uncapped')][string[]]$Rates=@('30','60','uncapped'))
$ErrorActionPreference='Stop'
$assets=Join-Path (Split-Path -Parent $PSScriptRoot) 'Build\Windows\Lost Planet SH Windows\assets'
$application=Join-Path $PSScriptRoot 'build\lost-planet-windows.exe'
$applicationHash=(Get-FileHash -LiteralPath $application).Hash
$manifestHash=(Get-FileHash -LiteralPath (Join-Path $assets 'manifest.json')).Hash
$root=Join-Path $PSScriptRoot 'build\training-tests';$run=Join-Path $root ([Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $run | Out-Null
$reference=$null;$cases=@()
foreach($fps in $Rates){
    $orientation=if($fps -eq '30'){'portrait'}elseif($fps -eq '60'){'landscape-left'}else{'landscape-right'}
    $resolution=if($orientation -eq 'portrait'){'480x854'}else{'854x480'};$data=Join-Path $run $fps
    $arguments=@('--training-check','--silent','--no-vsync','--msaa=0','--render-scale=1',"--fps=$fps","--orientation=$orientation","--resolution=$resolution",('"--assets='+$assets+'"'),('"--data='+$data+'"'))
    $process=Start-Process -FilePath $application -ArgumentList $arguments -PassThru -WindowStyle Hidden
    if(-not $process.WaitForExit(120000)){Stop-Process -Id $process.Id;throw "Owned Training fixture timed out: $fps"}
    if($process.ExitCode -ne 0){throw "Training fixture failed: $data"}
    $report=Get-Content -LiteralPath (Join-Path $data 'Player1\training-verification.json') -Raw | ConvertFrom-Json
    if($report.engineSha256 -ne $applicationHash -or (Get-FileHash -LiteralPath $application).Hash -ne $applicationHash -or
        (Get-FileHash -LiteralPath (Join-Path $assets 'manifest.json')).Hash -ne $manifestHash){throw 'Training application/assets changed during acceptance'}
    if(-not $report.passed -or -not $report.resultContinued -or $report.forcedStateEdits -or $report.ticks -ne $report.limitTicks){throw 'Incomplete normal Training acceptance'}
    # Compare the exact C++ result-world bytes, not PowerShell float conversions.
    $raw=Get-Content -LiteralPath (Join-Path $data 'Player1\training-verification.json') -Raw
    $world=$raw.Substring($raw.IndexOf('"world":'))
    if($null -eq $reference){$reference=$world}elseif($reference -cne $world){throw 'Training result state changed with display rate/layout'}
    $cases+=@{fps=$fps;orientation=$orientation;ticks=$report.ticks;cpuShots=$report.cpuShots;cpuGrenades=$report.cpuGrenades;cpuAction=$report.cpuAction;cpuPoseDraws=$report.cpuPoseDraws;cpuSplitYawDraws=$report.cpuSplitYawDraws;capturedCpuPose=$report.capturedCpuPose;winner=$report.winner;points=$report.points;deaths=$report.deaths;cyclopsActions=$report.cyclopsActions;resultContinued=$true}
    Write-Output "Ordinary CPU Training, full timed result state and confirmation passed: $fps / $orientation"
}
[ordered]@{executableSha256=$applicationHash;assetManifestSha256=$manifestHash;
    cases=$cases;exactResultStateAcrossDisplayRates=($cases.Count -gt 1);forcedStateEdits=$false;windowedOnly=$true;internetTest=$false;originalRuntimeComparison=$false} |
    ConvertTo-Json -Depth 8 | Set-Content -LiteralPath (Join-Path $run 'verification.json') -Encoding utf8
Copy-Item -LiteralPath (Join-Path $run 'verification.json') -Destination (Join-Path $root 'verification.json')
Write-Output "Windowed offline Training acceptance passed: $run"
