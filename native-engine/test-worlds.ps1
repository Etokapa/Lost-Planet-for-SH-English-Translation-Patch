param([string]$Assets="",[switch]$Capture)
$ErrorActionPreference="Stop"
if(-not $Assets){$Assets=Join-Path (Split-Path -Parent $PSScriptRoot) 'Build\Windows\Lost Planet SH Windows\assets'}
$exe=Join-Path $PSScriptRoot 'build\lost-planet-windows.exe'
$output=Join-Path $PSScriptRoot 'build\world-tests'
New-Item -ItemType Directory -Force -Path $output | Out-Null
$counts=4,3,4,4,5,4,6,6
$records=@()
for($chapter=1;$chapter -le 8;$chapter++){
    for($stage=1;$stage -le $counts[$chapter-1];$stage++){
        $id="$chapter-$stage";$data=Join-Path $output $id
        $arguments=@('--smoke','--silent','--no-vsync','--smoke-duration=2',"--mission=$id","--assets=$Assets","--data=$data",'--fps=60','--resolution=854x480')
        if($Capture){$arguments+="--capture=$(Join-Path $output ($id+'.bmp'))"}
        $process=Start-Process -FilePath $exe -ArgumentList ($arguments | ForEach-Object {'"'+$_+'"'}) -WindowStyle Hidden -PassThru
        if(-not $process.WaitForExit(30000)){throw "World test exceeded 30 s: $id (PID $($process.Id)); inspect its log"}
        if($process.ExitCode -ne 0){throw "World load/simulation/render failed: $id"}
        $log=Get-Content (Join-Path $data 'Player1\engine.log') -Raw
        if($log -notmatch 'SESSION END'){throw "World failed clean shutdown: $id"}
        $rate=[regex]::Match($log,'clockHz=([\d.]+)')
        if(-not $rate.Success -or [double]::Parse($rate.Groups[1].Value,[Globalization.CultureInfo]::InvariantCulture) -lt 29){throw "World simulation too slow: $id"}
        $records+=@{mission=$id;loadAndShortSimulation=$true;normalTraversalVerified=$false}
        Write-Host "World $id load/short simulation/render passed"
    }
}
@{executableSha256=(Get-FileHash $exe).Hash;assetManifestSha256=(Get-FileHash (Join-Path $Assets 'manifest.json')).Hash;cases=$records;testedUtc=[DateTime]::UtcNow.ToString('O')} |
    ConvertTo-Json -Depth 5 | Set-Content (Join-Path $output 'verification.json') -Encoding UTF8
