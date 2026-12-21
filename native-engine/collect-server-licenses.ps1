param([Parameter(Mandatory=$true)][string]$Destination)
$ErrorActionPreference='Stop'
$workspace=Split-Path -Parent $PSScriptRoot
$goRoot=Join-Path $env:LOCALAPPDATA 'LostPlanetSH\build-tools\go-1.26.0'
$go=Join-Path $goRoot 'bin\go.exe'
$priorModules=$env:GOMODCACHE
$priorCache=$env:GOCACHE
try{
    $env:GOMODCACHE=Join-Path $env:LOCALAPPDATA 'LostPlanetSH\build-tools\gomodcache'
    $env:GOCACHE=Join-Path $PSScriptRoot 'build\go-cache'
    Push-Location (Join-Path $workspace 'server')
    try{$modules=@(& $go list -deps -f '{{with .Module}}{{.Path}}|{{.Version}}|{{.Dir}}{{end}}' ./cmd/lpsh-server);if($LASTEXITCODE -ne 0){throw 'Cannot identify companion server dependency licenses'};$modules=@($modules | Sort-Object -Unique)}finally{Pop-Location}
    New-Item -ItemType Directory -Force -Path $Destination | Out-Null
    Copy-Item -LiteralPath (Join-Path $goRoot 'LICENSE') -Destination (Join-Path $Destination 'Go-runtime-LICENSE.txt') -Force
    $inventory=@('Companion server: Go 1.26.0; dependency versions and original license files below.')
    foreach($module in $modules){
        $parts=$module.Split('|');if($parts.Count -ne 3 -or -not $parts[1]){continue}
        $name=($parts[0]+'@'+$parts[1]) -replace '[^A-Za-z0-9_.@-]','_'
        $notices=@(Get-ChildItem -LiteralPath $parts[2] -File | Where-Object { $_.Name -match '^(LICENSE|LICENCE|COPYING|NOTICE|AUTHORS)(\..*)?$' })
        if(-not $notices.Count){throw "No license notice found for $($parts[0]) $($parts[1])"}
        foreach($notice in $notices){Copy-Item -LiteralPath $notice.FullName -Destination (Join-Path $Destination ($name+'-'+$notice.Name)) -Force}
        $inventory+=($parts[0]+' '+$parts[1])
    }
    $inventory | Set-Content -LiteralPath (Join-Path $Destination 'DEPENDENCIES.txt') -Encoding UTF8
}finally{$env:GOMODCACHE=$priorModules;$env:GOCACHE=$priorCache}
