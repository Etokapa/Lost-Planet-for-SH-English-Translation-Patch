param([Parameter(Mandatory=$true)][string]$Package,[switch]$Gameplay,[switch]$Network,[string]$OpenDoJa)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$package=(Resolve-Path -LiteralPath $Package).Path
$run=Join-Path $PSScriptRoot ('build/test-'+[guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Force -Path $run | Out-Null
if($package.EndsWith('.zip',[StringComparison]::OrdinalIgnoreCase)){
    Expand-Archive -LiteralPath $package -DestinationPath $run
    $package=Join-Path $run 'Lost Planet SH Patcher'
}
$fixture=Join-Path $root 'Lost_Planet_for_SH_-_SH-03A_Version.zip'
$input=Join-Path $run 'source files 日本語'
Expand-Archive -LiteralPath $fixture -DestinationPath $input
$game=Join-Path $input 'Lost_Planet_for_SH_-_SH-03A_Version'
$jam=Join-Path $game 'bin/Lost_Planet.jam';$jar=Join-Path $game 'bin/Lost_Planet.jar';$sp=Join-Path $game 'sp/Lost_Planet.sp'
$inputs=@('--jam',$jam,'--jar',$jar,'--sp',$sp)
$hashes=@($jam,$jar,$sp | ForEach-Object {(Get-FileHash -LiteralPath $_).Hash})
$output=Join-Path $run 'output with spaces'
function Invoke-Patcher([string[]]$options){
    & (Join-Path $package 'Patcher.ps1') @options
    return $LASTEXITCODE
}
$code=Invoke-Patcher ($inputs+@('--output',$output,'--target','both','--unlock-phone'))
if($code[-1] -ne 0){throw "Both-target build failed: $code"}
$code
$code=Invoke-Patcher ($inputs+@('--output',$output,'--target','preservation'))
if($code[-1] -ne 0){throw "Repeat build failed: $code"}
$code
$windows=Join-Path $output 'Windows'
$star=Join-Path $output 'Preservation/Phone-Star'
$doja=Join-Path $output 'Preservation/OpenDoJa'
foreach($file in 'Play.cmd','Play.ps1','emulator-runtime/bin/java.exe'){
    if(!(Test-Path -LiteralPath (Join-Path $doja $file) -PathType Leaf)){throw "Missing OpenDoJa launch file: $file"}
}
if(Test-Path -LiteralPath (Join-Path $star 'Play.cmd')){throw 'Windows launcher leaked into Phone/Star output'}
if(!(Test-Path -LiteralPath (Join-Path $output 'Preservation-2'))){throw 'Repeat build overwrote earlier output'}
$before=[IO.File]::ReadAllBytes($sp);$after=[IO.File]::ReadAllBytes((Join-Path $star 'sp/Lost_Planet.sp'))
if($before.Length -ne $after.Length){throw 'Unlock changed scratchpad length'}
$h=$before.Length-92160
for($i=0;$i -lt $before.Length;$i++){
    if($before[$i] -ne $after[$i] -and !(($i -ge ($h+4298) -and $i -lt ($h+4330)) -or ($i -ge ($h+4334) -and $i -lt ($h+4338)))){
        throw "Unlock changed unrelated SP byte $i"
    }
}
$counts=@(4,3,4,4,5,4,6,6)
for($i=0;$i -lt $counts.Count;$i++){
    if([BitConverter]::ToInt32($after,$h+4298+4*$i) -ne ($counts[$i] -shl 24)){throw 'Phone save did not unlock every mission'}
}
foreach($file in @((Join-Path $doja 'sp/Lost_Planet.sp'),(Join-Path $windows 'userdata/Player1/original-save.sp'),(Join-Path $output 'Preservation-2/Phone-Star/sp/Lost_Planet.sp'))){
    if((Get-FileHash -LiteralPath $file).Hash -ne $hashes[2]){throw "Unexpected scratchpad modification: $file"}
}
foreach($target in $star,$doja){
    $targetJam=[IO.File]::ReadAllText((Join-Path $target 'bin/Lost_Planet.jam'),[Text.Encoding]::GetEncoding(28591))
    $size=(Get-Item -LiteralPath (Join-Path $target 'bin/Lost_Planet.jar')).Length
    if(($targetJam -split '[\r\n]+') -notcontains "AppSize = $size"){throw 'Bad output JAM size'}
}
$profile=Join-Path $windows 'userdata/Player1'
$progress=Get-Content -LiteralPath (Join-Path $profile 'progress.json') -Raw | ConvertFrom-Json
if($progress.missionAvailability.Count -ne 36 -or $progress.sourceSaveSha256 -ne $hashes[2]){throw 'Windows import invalid'}
foreach($condition in @(
    @('--jam',$fixture,'--jar',$jar,'--sp',$sp),
    @('--jam',$jam,'--jar',(Join-Path $star 'bin/Lost_Planet.jar'),'--sp',$sp),
    @('--jam',$jam,'--jar',$jar,'--sp',(Join-Path $run 'missing.sp'))
)){
    if((Invoke-Patcher ($condition+@('--output',(Join-Path $run 'invalid'),'--target','windows')))[-1] -eq 0){throw 'Invalid input was accepted'}
}
if(Test-Path -LiteralPath (Join-Path $run 'invalid')){throw 'Invalid input created an output'}
for($i=0;$i -lt 3;$i++){
    if((Get-FileHash -LiteralPath @($jam,$jar,$sp)[$i]).Hash -ne $hashes[$i]){throw 'Input bytes changed'}
}
function Run-Windows([string[]]$arguments,[string]$data) {
    $exe=Join-Path $windows 'lost-planet-windows.exe'
    $p=Start-Process -FilePath $exe -WorkingDirectory $run -ArgumentList (@('--silent','--no-vsync',('"--data='+$data+'"'))+$arguments) -WindowStyle Hidden -PassThru -Wait
    if($p.ExitCode -ne 0){
        Get-Content -LiteralPath (Join-Path $data 'Player1/engine.log') -Tail 18 -ErrorAction SilentlyContinue
        throw "Windows verification failed: $arguments"
    }
}
Run-Windows @('--smoke','--smoke-duration=3','--startup-check') (Join-Path $windows 'userdata')
if($Gameplay){
    foreach($mode in 'coop','duel'){Run-Windows @("--split-check=$mode",'--msaa=0') (Join-Path $run $mode)}
}
if($Network){
    $other=Join-Path $run 'second.sp'
    $variant=[byte[]]$before.Clone()
    $variant[$h+4301]=4  # an independently supplied save with a different area-one unlock count
    [IO.File]::WriteAllBytes($other,$variant)
    $code=Invoke-Patcher @('--jam',$jam,'--jar',$jar,'--sp',$other,'--output',$output,'--target','windows')
    if($code[-1] -ne 0){throw "Standalone Windows build failed: $code"}
    $second=Join-Path $output 'Windows-2'
    $peerProfiles=@((Join-Path $windows 'userdata'),(Join-Path $second 'userdata'))
    $firstId=(Get-Content (Join-Path $peerProfiles[0] 'Player1/config.json') -Raw|ConvertFrom-Json).playerId
    $secondId=(Get-Content (Join-Path $peerProfiles[1] 'Player1/config.json') -Raw|ConvertFrom-Json).playerId
    if($firstId -eq $secondId){throw 'Independent patch runs reused a player identity'}
    $port=28740
    foreach($candidate in $port,($port+1)){
        $probe=[Net.Sockets.TcpListener]::new([Net.IPAddress]::Loopback,$candidate);$probe.ExclusiveAddressUse=$true
        try{$probe.Start()}finally{$probe.Stop()}
    }
    $common=@('--network-smoke','--persistence-check','--silent','--no-vsync','--fps=60','--msaa=0','--local-only','--game-mode=coop',"--address=127.0.0.1:$port")
    $hostProcess=$null;$guestProcess=$null
    try{
        $hostProcess=Start-Process -FilePath (Join-Path $windows 'lost-planet-windows.exe') -ArgumentList ($common+@('--online=host','--smoke-duration=32',('"--data='+$peerProfiles[0]+'"'))) -WindowStyle Hidden -PassThru
        $deadline=[DateTime]::UtcNow.AddSeconds(12);$status=$null
        do{
            if($hostProcess.HasExited){throw 'Patched host exited before connecting'}
            try{$status=Invoke-RestMethod -Uri "http://127.0.0.1:$($port+1)/v1/status" -TimeoutSec 1}catch{}
            if($status -and $status.peers -eq 1){break}
            Start-Sleep -Milliseconds 100
        }while([DateTime]::UtcNow -lt $deadline)
        if(!$status -or $status.peers -ne 1){throw 'Patched host did not start'}
        $guestProcess=Start-Process -FilePath (Join-Path $second 'lost-planet-windows.exe') -ArgumentList ($common+@('--online=join','--smoke-duration=28',('"--data='+$peerProfiles[1]+'"'))) -WindowStyle Hidden -PassThru
        if(!$hostProcess.WaitForExit(39000) -or !$guestProcess.WaitForExit(5000) -or $hostProcess.ExitCode -ne 0 -or $guestProcess.ExitCode -ne 0){
            throw 'Two independently patched Windows clients did not finish the loopback online-gameplay check'
        }
        $reports=@($peerProfiles | ForEach-Object {Get-Content -LiteralPath (Join-Path $_ 'Player1/network-verification.json') -Raw | ConvertFrom-Json})
        if(!$reports[0].complete -or !$reports[1].complete -or $reports[0].gameplaySha256 -ne $reports[1].gameplaySha256){throw 'Patched clients failed interoperability verification'}
        'Independent patch runs with different saves completed Windows online co-op over loopback.'
    }finally{
        foreach($process in @($guestProcess,$hostProcess)){if($process -and !$process.HasExited){$process.Kill();$process.WaitForExit()}}
    }
}
if($OpenDoJa){
    $emulator=(Resolve-Path -LiteralPath $OpenDoJa).Path
    if((Get-FileHash -LiteralPath $emulator).Hash -ne 'ACE0AE3C6AF32CF4FC6760FB7F3D409A6C1D48A94E40014C49A850D2950A210F'){throw 'Not upstream OpenDoJa v0.2.6 release JAR'}
    Copy-Item -LiteralPath $emulator -Destination (Join-Path $doja 'OpenDoJa.jar')
    $outLog=Join-Path $run 'opendoja.log';$errLog=Join-Path $run 'opendoja-error.log'
    $p=Start-Process -FilePath 'cmd.exe' -WorkingDirectory $run -ArgumentList ('/d /c ""'+(Join-Path $doja 'Play.cmd')+'""') -WindowStyle Hidden -PassThru -RedirectStandardOutput $outLog -RedirectStandardError $errLog
    try {
        if($p.WaitForExit(8000)){Get-Content $outLog,$errLog;throw 'OpenDoJa exited during offline boot'}
        Get-Content $outLog,$errLog -Tail 32
        $combined=(Get-Content $outLog,$errLog -Raw) -join [Environment]::NewLine
        if($combined -notmatch 'AppType = ' -or $combined -match 'Exception in thread|NoSuchMethodError|ClassNotFoundException'){throw 'OpenDoJa did not reach app startup cleanly'}
    }finally{if(!$p.HasExited){& taskkill.exe /PID $p.Id /T /F | Out-Null;$p.WaitForExit()}}
}
Write-Output "Patcher clean-extraction verification passed: $run"
