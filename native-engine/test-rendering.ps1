param([string]$Assets="",[switch]$Capture)
$ErrorActionPreference="Stop"
if(-not $Assets){$Assets=Join-Path (Split-Path -Parent $PSScriptRoot) 'Build\Windows\Lost Planet SH Windows\assets'}
$exe=Join-Path $PSScriptRoot 'build\lost-planet-windows.exe'
$output=Join-Path $PSScriptRoot 'build\render-tests'
New-Item -ItemType Directory -Force -Path $output | Out-Null
$cases=@()
foreach($scale in 1..4){foreach($msaa in 0,2,4,8){$cases+=@{name="scale$scale-msaa$msaa";scale=$scale;msaa=$msaa;size='854x480';orientation='landscape-left';fov=56}}}
$cases+=@{name='portrait-fov120';scale=2;msaa=4;size='480x854';orientation='portrait';fov=120}
$cases+=@{name='1080p-fov120';scale=2;msaa=4;size='1920x1080';orientation='landscape-left';fov=120}
$cases+=@{name='live-reconfiguration';scale=2;msaa=4;size='854x480';orientation='landscape-left';fov=56;live=$true}
$cases+=@{name='1440p-budget-fallback';scale=4;msaa=8;size='2560x1440';orientation='landscape-left';fov=56}
$cases+=@{name='portrait-720';scale=1;msaa=0;size='720x1280';orientation='portrait';fov=56}
$cases+=@{name='portrait-1080';scale=1;msaa=0;size='1080x1920';orientation='portrait';fov=56}
$cases+=@{name='custom-aspect';scale=2;msaa=2;size='1000x700';orientation='landscape-right';fov=56}
$records=@()
foreach($case in $cases){
    $data=Join-Path $output $case.name
    $duration=if($case.live){6}else{2}
    $arguments=@('--geometry-check','--silent','--no-vsync',"--smoke-duration=$duration","--assets=$Assets","--data=$data",'--fps=60',"--resolution=$($case.size)","--orientation=$($case.orientation)","--render-scale=$($case.scale)","--msaa=$($case.msaa)","--fov=$($case.fov)")
    if($case.live){$arguments+='--resize-check'}
    if($Capture){$arguments+="--capture=$(Join-Path $output ($case.name+'.bmp'))"}
    $process=Start-Process -FilePath $exe -ArgumentList ($arguments|ForEach-Object{'"'+$_+'"'}) -WindowStyle Hidden -PassThru
    if(-not $process.WaitForExit(30000)){throw "Rendering test timeout: $($case.name); inspect PID $($process.Id)"}
    if($process.ExitCode -ne 0){throw "Rendering test failed: $($case.name)"}
    $log=Get-Content (Join-Path $data 'Player1\engine.log') -Raw
    if($log -notmatch 'SESSION END' -or $log -notmatch 'Render target: output=(\d+)x(\d+) requestedScale=(\d+) effectiveScale=(\d+) internal=(\d+)x(\d+) MSAA=(\d+)'){throw "Missing GPU allocation evidence: $($case.name)"}
    $allocation=@($Matches[1..7]|ForEach-Object{[int]$_})
    if($allocation[4] -ne $allocation[0]*$allocation[3] -or $allocation[5] -ne $allocation[1]*$allocation[3]){throw 'Internal target is not output-relative'}
    if($case.live -and $log -notmatch 'Live GPU reconfiguration:.*stages passed'){throw 'Live render target/filter/layout changes failed'}
    $records+=@{name=$case.name;requestedScale=$case.scale;effectiveScale=$allocation[3];msaa=$allocation[6];internalWidth=$allocation[4];internalHeight=$allocation[5]}
    Write-Host "$($case.name): $($allocation[4])x$($allocation[5]), effective $($allocation[3])x, MSAA $($allocation[6])"
}
@{executableSha256=(Get-FileHash $exe).Hash;assetManifestSha256=(Get-FileHash (Join-Path $Assets 'manifest.json')).Hash;cases=$records;testedUtc=[DateTime]::UtcNow.ToString('O')} |
    ConvertTo-Json -Depth 5|Set-Content (Join-Path $output 'verification.json') -Encoding UTF8
