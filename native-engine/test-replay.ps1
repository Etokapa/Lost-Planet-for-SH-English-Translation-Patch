param([string]$Assets='', [string]$Routes='', [string[]]$Missions=@('1-1','8-6'), [ValidateSet('30','60','uncapped')][string[]]$Rates=@('30','60','uncapped'), [switch]$Capture, [ValidateSet('confirm','retry','next')][string]$ResultAction='confirm')
$ErrorActionPreference='Stop'
if(-not $Assets){$Assets=Join-Path (Split-Path -Parent $PSScriptRoot) 'Build\Windows\Lost Planet SH Windows\assets'}
if(-not $Routes){
    $Routes=(Get-ChildItem -LiteralPath (Join-Path $PSScriptRoot 'build\route-tests') -Directory | Sort-Object LastWriteTime -Descending |
        Where-Object {Test-Path -LiteralPath (Join-Path $_.FullName '8-6-result.json')} | Select-Object -First 1).FullName
}
if(-not $Routes){throw 'Run test-routes.ps1 to generate normal-input tapes first'}
$exe=Join-Path $PSScriptRoot 'build\lost-planet-windows.exe'
$directory=Join-Path $PSScriptRoot ('build\replay-tests\'+[Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $directory | Out-Null
$exeHash=(Get-FileHash -LiteralPath $exe).Hash
$reports=@()
foreach($mission in $Missions){
    if($mission -notmatch '^[1-8]-[1-6]$'){throw 'Invalid replay mission'}
    $inputFile=Join-Path $Routes "$mission-inputs.json";$expectedFile=Join-Path $Routes "$mission-result.json"
    $expected=Get-Content -LiteralPath $expectedFile -Raw | ConvertFrom-Json
    if(-not $expected.completed -or $expected.forcedStateEdits){throw "$mission is not a complete normal-input route"}
    foreach($fps in $Rates){
        $name="$mission-$fps";if($ResultAction -ne 'confirm'){$name+="-$ResultAction"};$case=Join-Path $directory $name
        New-Item -ItemType Directory -Path $case | Out-Null
        $orientation=if($fps -eq '30'){'portrait'}elseif($fps -eq 'uncapped'){'landscape-right'}else{'landscape-left'}
        $resolution=if($orientation -eq 'portrait'){'480x854'}else{'854x480'}
        $reportFile=Join-Path $case 'report.json'
        $arguments=@("--replay-input=`"$inputFile`"","--replay-expected=`"$expectedFile`"","--replay-report=`"$reportFile`"",
            "--assets=`"$Assets`"","--data=`"$case`"","--mission=$mission","--fps=$fps","--orientation=$orientation","--resolution=$resolution",'--no-vsync','--msaa=0','--render-scale=1','--silent')
        if($Capture){$arguments+=@('--capture-results',"--capture=`"$(Join-Path $case 'result.bmp')`"")}
        $arguments+="--replay-result-action=$ResultAction"
        $child=Start-Process -FilePath $exe -ArgumentList $arguments -PassThru -WindowStyle Hidden
        try{
            if(-not $child.WaitForExit([int](($expected.ticks/30+60)*1000))){throw "Rendered replay timed out: $name"}
            if($child.ExitCode -ne 0){Get-Content -LiteralPath (Join-Path $case 'Player1\engine.log') -Tail 8;throw "Rendered replay failed: $name"}
        }finally{if(-not $child.HasExited){Stop-Process -Id $child.Id -Force}}
        $result=Get-Content -LiteralPath $reportFile -Raw | ConvertFrom-Json
        if(-not $result.passed -or -not $result.fullSimulationStateMatches -or -not $result.resultContinued -or $result.engineSha256 -ne $exeHash){throw "Incomplete replay evidence: $name"}
        if($result.resultAction -ne $ResultAction -or -not $result.keyboardResultInput){throw "Real result-key input missing: $name"}
        if($Capture -and (-not $result.capturedResults -or -not (Test-Path -LiteralPath (Join-Path $case 'result.bmp')))){throw "Requested result capture missing: $name"}
        $log=Get-Content -LiteralPath (Join-Path $case 'Player1\engine.log') -Raw
        $measure=[regex]::Match($log,'measuredFPS=([\d.]+) simulationHz=([\d.]+)')
        if(-not $measure.Success){throw 'Missing real presentation/simulation measurement'}
        $result | Add-Member -NotePropertyName measuredFPS -NotePropertyValue ([double]::Parse($measure.Groups[1].Value,[cultureinfo]::InvariantCulture))
        $result | Add-Member -NotePropertyName measuredHz -NotePropertyValue ([double]::Parse($measure.Groups[2].Value,[cultureinfo]::InvariantCulture))
        $result | Add-Member -NotePropertyName fpsSetting -NotePropertyValue $fps
        $result | Add-Member -NotePropertyName orientation -NotePropertyValue $orientation
        $result | Add-Member -NotePropertyName inputFileSha256 -NotePropertyValue (Get-FileHash -LiteralPath $inputFile).Hash
        $reports+=$result
        Write-Output "Rendered normal-input replay passed: $name ($($result.inputsConsumed) inputs, keyboard result $ResultAction, $($result.measuredFPS) FPS)"
    }
}
if((Get-FileHash -LiteralPath $exe).Hash -ne $exeHash){throw 'Executable changed during replay tests'}
$verification=[ordered]@{executableSha256=$exeHash;assetManifestSha256=(Get-FileHash -LiteralPath (Join-Path $Assets 'manifest.json')).Hash;
    reports=$reports;presentationOnlyExclusions=@('mission.music','mission.events[].text');originalGameComparison=$false;forcedStateEdits=$false;testedUtc=[DateTime]::UtcNow.ToString('O')}
$verification | ConvertTo-Json -Depth 20 | Set-Content -LiteralPath (Join-Path $directory 'verification.json') -Encoding utf8
$verification | ConvertTo-Json -Depth 20 | Set-Content -LiteralPath (Join-Path $PSScriptRoot 'build\replay-tests\verification.json') -Encoding utf8
$verification | ConvertTo-Json -Depth 20 | Set-Content -LiteralPath (Join-Path $PSScriptRoot "build\replay-tests\result-action-$ResultAction-verification.json") -Encoding utf8
Write-Output "Recorded-input GPU replay verification: $directory"
