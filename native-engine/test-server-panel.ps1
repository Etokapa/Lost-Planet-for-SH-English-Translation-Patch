param([ValidateRange(1024,65532)][int]$Port=27980)
$ErrorActionPreference='Stop'
$run=Join-Path $PSScriptRoot ('build\server-panel-tests\'+[Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $run | Out-Null
$ready=Join-Path $run 'ready.json';$server=Join-Path $PSScriptRoot 'build\lpsh-server.exe'
$test=Join-Path $PSScriptRoot 'build\native_server_tests.exe';$app=Join-Path $PSScriptRoot 'build\lost-planet-windows.exe'
$assets=Join-Path (Split-Path -Parent $PSScriptRoot) 'Build\Windows\Lost Planet SH Windows\assets'
$owner=$null;$game=$null
try{
    $owner=Start-Process $test -ArgumentList @('--abrupt-owner',('"'+$server+'"'),"$Port",('"'+$ready+'"')) -PassThru -WindowStyle Hidden
    $deadline=[DateTime]::UtcNow.AddSeconds(10)
    while(-not(Test-Path $ready)){
        if($owner.HasExited -or [DateTime]::UtcNow -ge $deadline){throw 'Owned local status helper failed to start'}
        Start-Sleep -Milliseconds 50
    }
    $args=@('--server-panel-check','--silent','--no-vsync',"--address=127.0.0.1:$Port",('"--assets='+$assets+'"'),('"--data='+$run+'"'),('"--capture='+$run+'\status.bmp"'))
    $game=Start-Process $app -ArgumentList $args -PassThru -WindowStyle Hidden
    if(-not $game.WaitForExit(15000) -or $game.ExitCode -ne 0){throw 'Rendered local server panel failed'}
    $report=Get-Content (Join-Path $run 'Player1\server-panel-verification.json') -Raw | ConvertFrom-Json
    if(-not $report.passed -or -not $report.stopButtonClicked -or $report.engineSha256 -ne (Get-FileHash $app).Hash){throw 'Server panel report failed identity/status/Stop-button validation'}
    foreach($number in @($Port,($Port+1))){
        $client=[Net.Sockets.TcpClient]::new();$listening=$false
        try{$connection=$client.ConnectAsync('127.0.0.1',$number);$listening=$connection.Wait(300) -and $client.Connected}catch{}finally{$client.Dispose()}
        if($listening){throw "Actual Stop button left listener $number open"}
    }
    [ordered]@{executableSha256=$report.engineSha256;assetManifestSha256=(Get-FileHash (Join-Path $assets 'manifest.json')).Hash;serverSha256=(Get-FileHash $server).Hash;passed=$true;windowedOnly=$true;internetTest=$false;actualStopButton=$true;gameAndManagementClosed=$true;renderedStatusFrames=$report.renderedStatusFrames} |
        ConvertTo-Json | Set-Content (Join-Path $run 'verification.json') -Encoding utf8
    Copy-Item (Join-Path $run 'verification.json') (Join-Path $PSScriptRoot 'build\server-panel-tests\verification.json')
    Write-Output "Owned loopback server/async launcher status rendered successfully: $run"
}finally{
    foreach($process in @($game,$owner)){if($process -and -not $process.HasExited){Stop-Process -Id $process.Id}}
}
