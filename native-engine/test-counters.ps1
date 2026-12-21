param([string]$Assets='')
$ErrorActionPreference='Stop'
if(-not $Assets){$Assets=Join-Path (Split-Path -Parent $PSScriptRoot) 'Build\Windows\Lost Planet SH Windows\assets'}
$exe=Join-Path $PSScriptRoot 'build\lost-planet-windows.exe'
$hash=(Get-FileHash -LiteralPath $exe).Hash
$run=Join-Path $PSScriptRoot ('build\counter-tests\'+[Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $run | Out-Null
$records=@()
if(-not ('LpshCounterWindow' -as [type])){
    Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class LpshCounterWindow {
    [DllImport("user32.dll", SetLastError=true)] public static extern bool PostMessage(IntPtr window,uint message,IntPtr key,IntPtr details);
}
'@
}
foreach($case in @(@{name='active-30';fps='30';mode='--scene-smoke';seconds=4;active=$true},
    @{name='active-60';fps='60';mode='--scene-smoke';seconds=4;active=$true},
    @{name='active-uncapped';fps='uncapped';mode='--scene-smoke';seconds=4;active=$true},
    @{name='menu';fps='60';mode='--smoke';seconds=3;active=$false},
    @{name='results';fps='60';mode='--combat-smoke';seconds=12;active=$false},
    @{name='pause-resume';fps='60';mode='--scene-smoke';seconds=9;active=$false})){
    $data=Join-Path $run $case.name
    $arguments=@($case.mode,'--silent','--no-vsync',"--smoke-duration=$($case.seconds)","--fps=$($case.fps)",'--resolution=854x480','--render-scale=1','--msaa=0',"--assets=$Assets","--data=$data")
    $start=[Diagnostics.ProcessStartInfo]::new($exe,(($arguments | ForEach-Object {'"'+$_+'"'}) -join ' '))
    $start.UseShellExecute=$false;$start.WindowStyle=[Diagnostics.ProcessWindowStyle]::Hidden
    if($case.name -eq 'pause-resume'){
        # A posted WM_KEYDOWN is not a hardware Raw Input event. Select SDL's
        # supported message backend only in this child; production defaults stay.
        $start.EnvironmentVariables['SDL_WINDOWS_RAW_KEYBOARD']='0'
        $start.EnvironmentVariables['SDL_WINDOWS_GAMEINPUT']='0'
    }
    $process=[Diagnostics.Process]::Start($start)
    $titles=@();$timer=[Diagnostics.Stopwatch]::StartNew();$paused=$false;$resumed=$false
    try{
        while(-not $process.HasExited -and $timer.Elapsed.TotalSeconds -lt $case.seconds+15){
            $process.Refresh();$title=$process.MainWindowTitle
            if($case.name -eq 'pause-resume' -and $process.MainWindowHandle -ne [IntPtr]::Zero){
                $toggle=(-not $paused -and $timer.Elapsed.TotalSeconds -ge 2.5) -or ($paused -and -not $resumed -and $timer.Elapsed.TotalSeconds -ge 6)
                if($toggle){
                    # Post F1 only to this exact owned child HWND. Never change
                    # foreground focus or address another running tester's game.
                    if(-not [LpshCounterWindow]::PostMessage($process.MainWindowHandle,0x100,[IntPtr]0x70,[IntPtr]0x003B0001) -or
                       -not [LpshCounterWindow]::PostMessage($process.MainWindowHandle,0x101,[IntPtr]0x70,[IntPtr]3225092097)){throw 'Cannot post fixture-local F1 press'}
                    if($paused){$resumed=$true}else{$paused=$true}
                }
            }
            if($timer.Elapsed.TotalSeconds -ge $(if($case.name -eq 'results'){9}else{2}) -and $title -match ' - (\d+) FPS - (\d+) Hz - Offline$'){
                $phase=if($case.name -ne 'pause-resume'){'ordinary'}elseif($timer.Elapsed.TotalSeconds -ge 7.5){'resumed'}elseif($timer.Elapsed.TotalSeconds -ge 4 -and $timer.Elapsed.TotalSeconds -lt 6){'paused'}else{'transition'}
                $titles+=@{title=$title;fps=[int]$Matches[1];hz=[int]$Matches[2];phase=$phase}
            }
            Start-Sleep -Milliseconds 100
        }
        if(-not $process.HasExited){throw "Counter fixture timeout: $($case.name)"}
        if($process.ExitCode -ne 0 -or -not $titles.Count){throw "No valid native title samples: $($case.name)"}
        $valid=@($titles | Where-Object {if($case.active){$_.hz -ge 29 -and $_.hz -le 31}else{$_.hz -eq 0}})
        if(-not $valid.Count){throw "Incorrect active/menu/result Hz title: $($case.name)"}
        if($case.name -eq 'pause-resume' -and
           (-not @($titles | Where-Object {$_.phase -eq 'paused' -and $_.hz -eq 0}).Count -or
            -not @($titles | Where-Object {$_.phase -eq 'resumed' -and $_.hz -ge 29 -and $_.hz -le 31}).Count)){throw 'Pause/resume did not stop/restart measured active updates'}
        if($case.active -and $case.fps -ne 'uncapped'){
            $cap=[int]$case.fps
            if(-not @($valid | Where-Object {$_.fps -ge $cap-3 -and $_.fps -le $cap+3}).Count){throw "Presentation cap/title mismatch: $($case.name)"}
        }
        $log=Get-Content -LiteralPath (Join-Path $data 'Player1\engine.log') -Raw
        if($log -notmatch 'SESSION END'){throw 'Counter fixture did not shut down cleanly'}
        $records+=@{name=$case.name;observedTitles=@($titles.title | Sort-Object -Unique);active=$case.active;pauseResumeVerified=($case.name -eq 'pause-resume');passed=$true}
        Write-Output "Presented FPS and active/menu/result title counters passed: $($case.name)"
    }finally{if(-not $process.HasExited){Stop-Process -Id $process.Id}}
}
if((Get-FileHash -LiteralPath $exe).Hash -ne $hash){throw 'Executable changed during counter verification'}
@{executableSha256=$hash;assetManifestSha256=(Get-FileHash (Join-Path $Assets 'manifest.json')).Hash;testedUtc=[DateTime]::UtcNow.ToString('O');cases=$records} |
    ConvertTo-Json -Depth 7 | Set-Content -LiteralPath (Join-Path $PSScriptRoot 'build\counter-tests\verification.json') -Encoding utf8
