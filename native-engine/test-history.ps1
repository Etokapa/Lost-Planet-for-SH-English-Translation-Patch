param([string[]]$RecordedHistory=@())
$ErrorActionPreference='Stop'
$application=Join-Path $PSScriptRoot 'build\lost-planet-windows.exe'
$assets=Join-Path (Split-Path -Parent $PSScriptRoot) 'Build\Windows\Lost Planet SH Windows\assets'
$run=Join-Path $PSScriptRoot ('build\history-tests\'+[Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $run | Out-Null
$hash=(Get-FileHash $application).Hash;$cases=@()
$recorded=@()
foreach($path in $RecordedHistory){
    $digest=(Get-FileHash $path).Hash
    & (Join-Path $PSScriptRoot 'build\records_tests.exe') --read-history $path $hash.ToLowerInvariant()
    if($LASTEXITCODE -ne 0 -or (Get-FileHash $path).Hash -ne $digest){throw 'Actual launcher history ingestion changed or rejected the recorded result'}
    $document=Get-Content $path -Raw|ConvertFrom-Json
    $recorded+=@{sha256=$digest;mode=$document.records[0].mode;records=$document.records.Count;sourceBytesPreserved=$true}
}
foreach($orientation in @('landscape-left','portrait')){
    $resolution=if($orientation -eq 'portrait'){'480x854'}else{'854x480'};$data=Join-Path $run $orientation
    $profile=Join-Path $data 'Player1';New-Item -ItemType Directory -Path $profile | Out-Null
    $records=@();for($i=0;$i -lt 30;$i++){
        $mode=@('coop','versus','training')[$i%3];$outcome=if($mode -eq 'coop'){'complete'}else{'win'}
        $records+=@{event="fixture-$i";utc=('2026-10-{0:00} 12:00:00 UTC' -f (27-($i%27)));mode=$mode;mission='1-1';outcome=$outcome;localActor=1;seconds=90;kills=4;posts=2;assisted=$false;
            players=@(@{health=1000;teng=300;shots=10;hits=8;damageTaken=50;points=120;deaths=0},@{health=0;teng=0;shots=20;hits=12;damageTaken=1000;points=80;deaths=1});
            peerRttMs=42;verification='local/client-authoritative';engine=('a'*64);assets=('b'*64)}
    }
    $history=Join-Path $profile 'match-history-v1.json'
    @{schema=1;records=$records} | ConvertTo-Json -Depth 8 | Set-Content $history -Encoding utf8
    $historyHash=(Get-FileHash $history).Hash
    $arguments=@('--history-check','--silent','--no-vsync','--fps=60','--msaa=0',"--orientation=$orientation","--resolution=$resolution",('"--assets='+$assets+'"'),('"--data='+$data+'"'))
    $process=Start-Process -FilePath $application -ArgumentList $arguments -PassThru -WindowStyle Hidden
    if(-not $process.WaitForExit(15000)){Stop-Process -Id $process.Id;throw "Owned history test timed out: $orientation"}
    if($process.ExitCode -ne 0){throw "Native history failed: $data"}
    $report=Get-Content (Join-Path $profile 'history-verification.json') -Raw | ConvertFrom-Json
    if(-not $report.passed -or $report.widgetNavigation -or $report.engineSha256 -ne $hash -or (Get-FileHash $history).Hash -ne $historyHash){throw 'History navigation/preservation/identity acceptance failed'}
    $cases+=@{orientation=$orientation;views=$report.views;inputSteps=$report.inputSteps;historyUnchanged=$report.historyUnchanged;keyboardRecoveryInControllerMode=$report.keyboardRecoveryInControllerMode}
}
if((Get-FileHash $application).Hash -ne $hash){throw 'Application changed during history acceptance'}
[ordered]@{executableSha256=$hash;assetManifestSha256=(Get-FileHash (Join-Path $assets 'manifest.json')).Hash;cases=$cases;recordedResults=$recorded;readerSha256=(Get-FileHash (Join-Path $PSScriptRoot 'build\records_tests.exe')).Hash;windowedOnly=$true;widgetNavigation=$false;originalPixelParity=$false} |
    ConvertTo-Json -Depth 6 | Set-Content (Join-Path $run 'verification.json') -Encoding utf8
Copy-Item (Join-Path $run 'verification.json') (Join-Path $PSScriptRoot 'build\history-tests\verification.json')
Write-Output "Native framed history: real menu route, list/details paging, modes/search/Back and unchanged records passed: $run"
