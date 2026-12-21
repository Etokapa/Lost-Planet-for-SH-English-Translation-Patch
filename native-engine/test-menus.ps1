param([string]$Assets='')
$ErrorActionPreference='Stop'
$application=Join-Path $PSScriptRoot 'build\lost-planet-windows.exe'
if(!$Assets){$Assets=Join-Path (Split-Path -Parent $PSScriptRoot) 'Build\Windows\Lost Planet SH Windows\assets'}
$run=Join-Path $PSScriptRoot ('build\menu-tests\'+[Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $run | Out-Null
$hash=(Get-FileHash $application).Hash;$cases=@()
foreach($orientation in @('landscape-left','portrait','landscape-right')){
    $resolution=if($orientation -eq 'portrait'){'480x854'}else{'854x480'};$data=Join-Path $run $orientation
    $arguments=@('--menu-check','--silent','--no-vsync','--fps=60','--msaa=0',"--orientation=$orientation","--resolution=$resolution",('"--assets='+$assets+'"'),('"--data='+$data+'"'),('"--capture='+$data+'-menu.bmp"'))
    $process=Start-Process -FilePath $application -ArgumentList $arguments -PassThru -WindowStyle Hidden
    if(-not $process.WaitForExit(20000)){Stop-Process -Id $process.Id;throw "Owned menu test timed out: $orientation"}
    if($process.ExitCode -ne 0){throw "Native menus failed: $data"}
    $report=Get-Content (Join-Path $data 'Player1\menu-verification.json') -Raw | ConvertFrom-Json
    if(-not $report.passed -or $report.widgetNavigation -or $report.engineSha256 -ne $hash -or $report.menuMusicRoutes -notcontains 0 -or $report.menuMusicRoutes -notcontains 6 -or $report.menuSoundRoutes -notcontains 3 -or $report.menuSoundRoutes -notcontains 5){throw 'Menu navigation/audio-routing/identity acceptance failed'}
    if(-not $report.radioAcknowledged -or $report.menuSoundRoutes -notcontains 23){throw 'Radio close or alert did not reach the application'}
    $cases+=@{orientation=$orientation;pages=$report.pages;inputSteps=$report.inputSteps;startedMission=$report.startedMission;dialogueFrames=$report.dialogueFrames;dialogueStages=$report.dialogueStages;radioAcknowledged=$true;menuMusicRoutes=$report.menuMusicRoutes;menuSoundRoutes=$report.menuSoundRoutes;audioRoutingOnly=$true}
    Write-Output "Original-artwork menus: actual SDL navigation/options/Back and normal mission start passed: $orientation"
}
if((Get-FileHash $application).Hash -ne $hash){throw 'Application changed during menu acceptance'}
[ordered]@{executableSha256=$hash;assetManifestSha256=(Get-FileHash (Join-Path $assets 'manifest.json')).Hash;cases=$cases;windowedOnly=$true;widgetNavigation=$false;originalPixelParity=$false} |
    ConvertTo-Json -Depth 6 | Set-Content (Join-Path $run 'verification.json') -Encoding utf8
Copy-Item (Join-Path $run 'verification.json') (Join-Path $PSScriptRoot 'build\menu-tests\verification.json')
Write-Output "Native artwork/menu acceptance passed: $run"
