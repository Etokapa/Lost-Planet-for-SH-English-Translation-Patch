param()
$ErrorActionPreference='Stop'
$application=Join-Path $PSScriptRoot 'build\lost-planet-windows.exe'
$assets=Join-Path (Split-Path -Parent $PSScriptRoot) 'Build\Windows\Lost Planet SH Windows\assets'
$run=Join-Path $PSScriptRoot ('build\help-tests\'+[Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $run | Out-Null
$hash=(Get-FileHash $application).Hash;$cases=@()
foreach($orientation in @('landscape-left','portrait')){
    $resolution=if($orientation -eq 'portrait'){'480x854'}else{'854x480'};$data=Join-Path $run $orientation
    $arguments=@('--help-reader-check','--silent','--no-vsync','--fps=60','--msaa=0',"--orientation=$orientation","--resolution=$resolution",('"--assets='+$assets+'"'),('"--data='+$data+'"'),('"--capture='+$data+'-help.bmp"'))
    $process=Start-Process -FilePath $application -ArgumentList $arguments -PassThru -WindowStyle Hidden
    if(-not $process.WaitForExit(12000)){Stop-Process -Id $process.Id;throw "Owned Help test timed out: $orientation"}
    if($process.ExitCode -ne 0){throw "Native Help failed: $data"}
    $report=Get-Content (Join-Path $data 'Player1\help-verification.json') -Raw | ConvertFrom-Json
    if(-not $report.passed -or $report.widgetNavigation -or $report.engineSha256 -ne $hash){throw 'Help navigation/identity acceptance failed'}
    $cases+=@{orientation=$orientation;pages=$report.pagesPerSection;inputSteps=$report.inputSteps;keyboardRecoveryInControllerMode=$report.keyboardRecoveryInControllerMode}
}
if((Get-FileHash $application).Hash -ne $hash){throw 'Application changed during Help acceptance'}
[ordered]@{executableSha256=$hash;assetManifestSha256=(Get-FileHash (Join-Path $assets 'manifest.json')).Hash;cases=$cases;windowedOnly=$true;widgetNavigation=$false;originalPixelParity=$false} |
    ConvertTo-Json -Depth 6 | Set-Content (Join-Path $run 'verification.json') -Encoding utf8
Copy-Item (Join-Path $run 'verification.json') (Join-Path $PSScriptRoot 'build\help-tests\verification.json')
Write-Output "Native framed Help: four topics, actual SDL paging/Back, keyboard recovery in controller mode passed: $run"
