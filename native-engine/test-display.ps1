param([string]$Assets='')
$ErrorActionPreference='Stop'
if(-not $Assets){$Assets=Join-Path (Split-Path -Parent $PSScriptRoot) 'Build\Windows\Lost Planet SH Windows\assets'}
$exe=Join-Path $PSScriptRoot 'build\lost-planet-windows.exe'
$directory=Join-Path $PSScriptRoot ('build\display-tests\'+[Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $directory | Out-Null
$arguments=@('--display-check','--silent','--no-vsync','--smoke-duration=45','--fps=60','--resolution=854x480','--render-scale=1','--msaa=0',"--assets=$Assets","--data=$directory")
$hash=(Get-FileHash -LiteralPath $exe).Hash
$process=Start-Process -FilePath $exe -ArgumentList ($arguments | ForEach-Object {'"'+$_+'"'}) -WindowStyle Hidden -PassThru
if(-not $process.WaitForExit(60000)){throw "Display rollback fixture timed out; inspect PID $($process.Id)"}
if($process.ExitCode -ne 0){throw "Display rollback fixture failed; inspect $directory"}
$log=Join-Path $directory 'Player1\engine.log'
$text=Get-Content -LiteralPath $log -Raw
if($text -notmatch 'Display trial: windowed-only, 15-second timeout, custom size, repeated preview and safe unrelated save passed' -or $text -notmatch 'SESSION END'){throw 'Missing complete windowed display rollback evidence'}
if($text -notmatch 'Display trial: minimized windowed rollback passed'){throw 'Missing minimized-window recovery evidence'}
if((Get-FileHash -LiteralPath $exe).Hash -ne $hash){throw 'Executable changed during display verification'}
@{executableSha256=$hash;assetManifestSha256=(Get-FileHash (Join-Path $Assets 'manifest.json')).Hash;testedUtc=[DateTime]::UtcNow.ToString('O');
    fullscreenTransition=$false;desktopResolutionChanged=$false;windowedOnly=$true;minimizedWindowedRollback=$true;automatic15SecondRollback=$true;repeatedPreviewRollback=$true;unrelatedSaveRetained=$true;logSha256=(Get-FileHash -LiteralPath $log).Hash} |
    ConvertTo-Json | Set-Content -LiteralPath (Join-Path $PSScriptRoot 'build\display-tests\verification.json') -Encoding utf8
Write-Output "Windowed custom-size transitions, both real 15-second rollbacks and safe unrelated saves passed (no fullscreen/desktop mode tests): $directory"
