param([string]$Assets='', [string]$Routes='')
$ErrorActionPreference='Stop'
if(-not $Assets){$Assets=Join-Path (Split-Path -Parent $PSScriptRoot) 'Build\Windows\Lost Planet SH Windows\assets'}
$application=Join-Path $PSScriptRoot 'build\lost-planet-windows.exe'
$hash=(Get-FileHash -LiteralPath $application).Hash
if(-not $Routes){
    foreach($candidate in (Get-ChildItem -LiteralPath (Join-Path $PSScriptRoot 'build\coop-route-tests') -Directory | Sort-Object LastWriteTime -Descending)){
        $file=Join-Path $candidate.FullName 'verification.json';if(-not(Test-Path -LiteralPath $file)){continue}
        $report=Get-Content -LiteralPath $file -Raw | ConvertFrom-Json
        if($report.complete -and $report.coop -and $report.executableSha256 -eq $hash){$Routes=$candidate.FullName;break}
    }
}
if(-not $Routes){throw 'Run a complete current-build co-op route sweep first'}
$directory=Join-Path $PSScriptRoot ('build\campaign-sync-tests\'+[Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $directory | Out-Null
& (Join-Path $PSScriptRoot 'build\campaign_sync_tests.exe') $Assets $Routes $directory
if($LASTEXITCODE -ne 0){throw "Framed campaign synchronization failed; inspect $directory"}
$file=Join-Path $directory 'verification.json';$report=Get-Content -LiteralPath $file -Raw | ConvertFrom-Json
if($report.completedRoutes -ne 36 -or $report.executableSha256 -ne $hash -or (Get-FileHash -LiteralPath $application).Hash -ne $hash){throw 'Incomplete/mixed campaign synchronization evidence'}
Copy-Item -LiteralPath $file -Destination (Join-Path $PSScriptRoot 'build\campaign-sync-tests\verification.json') -Force
Write-Output "All 36 co-op binary-framing/prediction routes passed; not a socket/Internet test: $directory"
