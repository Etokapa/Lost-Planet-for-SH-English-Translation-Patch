param([ValidateSet('coop','versus')][string]$Mode='coop',[ValidateRange(1024,65532)][int]$Port=27940,[switch]$Gameplay,[switch]$Rematch,[string]$Assets)
$ErrorActionPreference='Stop'
if($Rematch -and ($Mode -ne 'versus' -or -not $Gameplay)){throw 'Rematch requires -Mode versus -Gameplay'}
$app=Join-Path $PSScriptRoot 'build\lost-planet-windows.exe'
$assets=if($Assets){(Resolve-Path -LiteralPath $Assets).Path}else{Join-Path (Split-Path -Parent $PSScriptRoot) 'Build\Windows\Lost Planet SH Windows\assets'}
$run=Join-Path $PSScriptRoot ('build\local-launcher-tests\'+[Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $run | Out-Null
foreach($number in @($Port,($Port+1))){
    $probe=[Net.Sockets.TcpListener]::new([Net.IPAddress]::Loopback,$number);$probe.ExclusiveAddressUse=$true
    try{$probe.Start()}finally{$probe.Stop()}
}
$digest=(Get-FileHash $app).Hash;$parent=$null
if($Gameplay){foreach($profile in @('Player1','Player2')){
    $directory=New-Item -ItemType Directory -Path (Join-Path $run $profile)
    @{schemaVersion=1;testSentinel=123;missions=@{'1-1'=@{bestScore=97;bestRank=4;completions=7}}}|ConvertTo-Json -Depth 5|
        Set-Content (Join-Path $directory.FullName 'campaign-v1.json') -Encoding utf8
}}
try{
    $check=if($Rematch){'--local-pair-rematch-check'}elseif($Gameplay){"--local-pair-gameplay-check=$Mode"}else{"--local-pair-check=$Mode"}
    $arguments=@($check,'--silent','--no-vsync','--fps=60','--msaa=0','--render-scale=1','--local-only',"--address=127.0.0.1:$Port",'--resolution=854x480',
        ('"--assets='+$assets+'"'),('"--data='+$run+'"'),('"--capture='+$run+'\launcher.bmp"'))
    $parent=Start-Process $app -ArgumentList $arguments -PassThru -WindowStyle Hidden
    $deadline=[DateTime]::UtcNow.AddSeconds($(if($Rematch){245}elseif($Gameplay){if($Mode -eq 'versus'){135}else{62}}else{25}))
    while(-not $parent.HasExited -and [DateTime]::UtcNow -lt $deadline){Start-Sleep -Milliseconds 100}
    if(-not $parent.HasExited){throw 'Owned local launcher check timed out'}
    if($parent.ExitCode -ne 0){
        Get-ChildItem -LiteralPath $run -Recurse -Filter '*.log' | Where-Object {$_.Name -notlike '*.events.log'} |
            ForEach-Object {Write-Output $_.FullName;Get-Content -LiteralPath $_.FullName -Tail 8}
        throw "Local launcher check failed; reports: $run"
    }
    $report=Get-Content (Join-Path $run 'Player1\local-pair-verification.json') -Raw | ConvertFrom-Json
    if(-not $report.passed -or -not $report.realButtonClick -or $report.mode -ne $Mode -or $report.engineSha256 -ne $digest){throw 'Launcher button evidence failed'}
    # The launcher may finish before a later-started join client writes its
    # report. Wait on the exact live children, not a file/intent-only timeout.
    $childName=if($Gameplay){'network-verification.json'}else{'local-lobby-verification.json'}
    $missing=@('Player1','Player2'|Where-Object {-not(Test-Path (Join-Path $run "$_\$childName"))})
    if($missing.Count){
        $owned=Get-CimInstance Win32_Process -Filter "Name='lost-planet-windows.exe'"|Where-Object {$_.ExecutablePath -eq $app -and $_.CommandLine -and $_.CommandLine.Contains($run)}
        $handles=@($owned|ForEach-Object {try{[Diagnostics.Process]::GetProcessById($_.ProcessId)}catch{}})
        $deadline=[DateTime]::UtcNow.AddSeconds(15)
        while($missing.Count -and [DateTime]::UtcNow -lt $deadline -and @($handles|Where-Object {-not $_.HasExited}).Count){
            Start-Sleep -Milliseconds 100
            $missing=@('Player1','Player2'|Where-Object {-not(Test-Path (Join-Path $run "$_\$childName"))})
        }
        foreach($handle in $handles){$handle.Dispose()}
        if($missing.Count){throw "Owned child exited or exceeded its report deadline: $($missing -join ', ')"}
    }
    $identities=@();$roles=@('host','join');$index=0
    foreach($profile in @('Player1','Player2')){
        $child=Get-Content (Join-Path $run "$profile\$childName") -Raw | ConvertFrom-Json
        $config=Get-Content (Join-Path $run "$profile\config.json") -Raw | ConvertFrom-Json
        $childPassed=if($Gameplay){$child.complete -and $child.resultContinued -and $child.hostShots -eq 0 -and $child.guestShots -gt 0 -and $child.partnerDraws -gt 0 -and $child.peerRttMs -ge 0}else{$child.passed}
        if(-not $childPassed -or $child.mode -ne $Mode -or $child.role -ne $roles[$index++] -or $child.engineSha256 -ne $digest -or $config.display.fullscreen){throw 'Actual child gameplay/lobby/profile evidence failed'}
        if($Gameplay){
            $saved=Get-Content (Join-Path $run "$profile\campaign-v1.json") -Raw|ConvertFrom-Json
            $history=Get-Content (Join-Path $run "$profile\match-history-v1.json") -Raw|ConvertFrom-Json
            if($saved.testSentinel -ne 123 -or $saved.missions.'1-1'.bestScore -ne 97 -or $saved.missions.'1-1'.bestRank -ne 4 -or $saved.missions.'1-1'.completions -ne 7){throw 'Launcher gameplay overwrote single-player ranking or unknown fields'}
            $expectedCount=if($Rematch){2}else{1}
            if($history.records.Count -ne $expectedCount -or @($history.records|Where-Object {$_.mode -ne $Mode -or $_.players.Count -ne 2}).Count){throw 'Launcher gameplay did not preserve independent match history'}
            if($Mode -eq 'coop' -and ($child.kills -ne 4 -or -not $saved.missions.'1-2'.unlocked)){throw 'Launcher co-op did not finish or unlock the next mission for both profiles'}
            if($Mode -eq 'versus' -and ($child.worldTicks -ne 2700 -or $child.winner -lt -1)){throw 'Launcher Versus did not reach its normal timer/result'}
            if($Rematch){
                $proof=$child.rematch
                if(-not $proof.windowed -or $proof.starts.Count -ne 2 -or $proof.matches.Count -ne 2 -or $proof.starts[1] -ne ($proof.starts[0]+1) -or
                    ($profile -eq 'Player1' -and -not $proof.hostMenuRematch) -or ($profile -eq 'Player2' -and -not $proof.guestMenuOk) -or
                    @($history.records.event|Sort-Object -Unique).Count -ne 2){throw "$profile did not complete the actual rematch menu flow"}
                for($i=0;$i -lt 2;$i++){
                    $match=$proof.matches[$i];$record=$history.records[1-$i]
                    $outcome=if($match.winner -lt 0){'draw'}elseif($match.winner -eq $index-1){'win'}else{'loss'}
                    if($match.serial -ne $proof.starts[$i] -or $match.ticks -ne 2700 -or $match.hostShots -ne 0 -or $match.guestShots -le 0 -or $match.partnerDraws -le 0 -or
                        $match.winner -notin @(-1,0,1) -or $record.event -ne $match.historyEvent -or $record.outcome -ne $outcome -or
                        $record.players[0].points -ne $match.points[0] -or $record.players[1].points -ne $match.points[1]){throw "$profile match $($i+1) results or history disagree"}
                }
            }
        }
        if($config.playerId.Length -ne 12){throw 'Local profile did not retain its own generated ID'}
        $identities+=$config.playerId
    }
    if($identities[0] -eq $identities[1]){throw 'Local profiles share an identity'}
    if($Gameplay -and ($report.clients.Count -ne 2 -or $report.clients[0].gameplaySha256 -ne $report.clients[1].gameplaySha256 -or
        ($Mode -eq 'versus' -and $report.clients[0].winner -ne $report.clients[1].winner))){throw 'Launcher children disagree about gameplay assets or authoritative outcome'}
    if($Rematch){for($i=0;$i -lt 2;$i++){
        $h=$report.clients[0].rematch.matches[$i];$g=$report.clients[1].rematch.matches[$i]
        if($h.serial -ne $g.serial -or $h.winner -ne $g.winner -or $h.points[0] -ne $g.points[0] -or $h.points[1] -ne $g.points[1]){throw "Peers disagreed on Versus match $($i+1)"}
    }}
    if((Get-FileHash $app).Hash -ne $digest){throw 'Executable changed during launcher verification'}
    [ordered]@{passed=$true;executableSha256=$digest;assetManifestSha256=(Get-FileHash (Join-Path $assets 'manifest.json')).Hash;
        mode=$Mode;caseDirectory=$run.Substring($PSScriptRoot.Length+1);realButtonClick=$true;actualClients=2;authenticatedLobbies=2;independentIdentities=$true;windowedOnly=$true;internetTest=$false;gameplayAcceptance=[bool]$Gameplay;clients=$report.clients;
        rematchAcceptance=[bool]$Rematch;
        scope=$(if($Rematch){'Two full 90-second Versus matches using the launcher, the host Rematch and guest OK result keys, matching scores and isolated history/rankings.'}elseif($Gameplay){'Actual launcher button, two profiles, ordinary guest-only controls, completion/result continuation, history, rankings and unlock isolation; not rematch, all deaths/revival/failure or Internet acceptance'}else{'Actual launcher button and two authenticated lobbies; not gameplay acceptance'})} |
        ConvertTo-Json -Depth 8 | Set-Content (Join-Path $run 'verification.json') -Encoding utf8
    $suffix=if($Rematch){'-rematch'}elseif($Gameplay){'-gameplay'}else{''}
    Copy-Item (Join-Path $run 'verification.json') (Join-Path $PSScriptRoot "build\local-launcher-tests\$Mode$suffix-verification.json")
    $scope=if($Gameplay){'gameplay, results and isolated persistence'}else{'authenticated lobbies'}
    Write-Output "Actual launcher button -> Player1/Player2 $Mode $scope passed: $run"
}finally{
    # Close only this UUID's application processes. The host's existing owned-
    # server job cleans up its companion if an error leaves a child running.
    $owned=Get-CimInstance Win32_Process -Filter "Name='lost-planet-windows.exe'" | Where-Object {
        $_.ExecutablePath -eq $app -and $_.CommandLine -and $_.CommandLine.Contains($run)
    }
    foreach($child in $owned){Stop-Process -Id $child.ProcessId -ErrorAction SilentlyContinue}
}
