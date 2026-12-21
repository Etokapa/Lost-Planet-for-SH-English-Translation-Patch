param([Parameter(Mandatory=$true)][string]$PlayerArchive, [string]$WindowsRuntime)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$version=(Get-Content -LiteralPath (Join-Path $root 'VERSION') -Raw).Trim()
if($version -notmatch '^\d+\.\d+\.\d+$'){throw 'Invalid VERSION'}
$archive=(Resolve-Path -LiteralPath $PlayerArchive).Path
if(!$WindowsRuntime){$WindowsRuntime=Join-Path $root 'Build/Windows/Lost Planet SH Windows'}
$out=Join-Path $root "Build/Release/$version"
if(Test-Path -LiteralPath $out){throw "Release already exists: $out"}
$stage=Join-Path $root ('Build/Release/.stage-'+[Guid]::NewGuid().ToString('N'))
$source=Join-Path $stage "Lost-Planet-SH-Demastered-$version-source"
$artifacts=Join-Path $stage 'artifacts'
foreach($directory in $source,$artifacts){New-Item -ItemType Directory -Path $directory -Force | Out-Null}

$playerName="Lost-Planet-SH-Demastered-$version.zip"
$sourceName="Lost-Planet-SH-Demastered-$version-source.zip"
$entries=@(& tar.exe -tf $archive)
if($LASTEXITCODE -ne 0){throw 'Could not inspect the player ZIP'}
if(($entries -match '(?i)\.(sp|jam|jar|rom|msi|mld|mbac|psd)$' | Where-Object {$_ -notin 'Lost Planet SH Patcher/kit/patcher.jar','Lost Planet SH Patcher/patch-runtime/lib/jrt-fs.jar'}) -or
   ($entries -match '(?i)(^|/)(assets|userdata|Original|The Patch)/')){throw 'Game data or unexpected binaries in the player ZIP'}
$identity=(& tar.exe -xOf $archive 'Lost Planet SH Patcher/VERSION').Trim()
if($LASTEXITCODE -ne 0 -or $identity -ne $version){throw 'Player ZIP has the wrong public version'}
& tar.exe -xf $archive -C $stage 'Lost Planet SH Patcher/kit/patcher.jar'
if($LASTEXITCODE -ne 0){throw 'Could not inspect nested converter'}
$nested=@(& tar.exe -tf (Join-Path $stage 'Lost Planet SH Patcher/kit/patcher.jar'))
if($LASTEXITCODE -ne 0 -or ($nested -match '(?i)(\.(jar|jam|sp|mbac|mld|bin)$|^game/)')){throw 'Unexpected embedded resources in converter'}

function Add-SourceFile([string]$path,[string]$target=$path,[string]$base=$root){
    $inputFile=Join-Path $base $path
    $destination=Join-Path $source $target
    New-Item -ItemType Directory -Path (Split-Path $destination -Parent) -Force | Out-Null
    if([IO.Path]::GetExtension($path) -eq '.ps1'){
        $script=[IO.File]::ReadAllText($inputFile)
        $portable=[regex]::Replace($script,'(?i)(["''])C:\\Users\\[^\\]+\\Desktop\\KeitaiWorldLauncher\\data\\downloads\\Lost_Planet_star\\Lost_Planet_for_SH_-_SH-03A_Version\1',{param($match) '$env:LPSH_ORIGINAL_GAME'})
        if($path -ne 'release/prepare.ps1' -and $portable -ne $script){[IO.File]::WriteAllText($destination,$portable);return}
    }
    Copy-Item -LiteralPath $inputFile -Destination $destination
}
function Add-SourceTree([string]$path){
    $base=(Resolve-Path -LiteralPath (Join-Path $root $path)).Path
    foreach($file in Get-ChildItem -LiteralPath $base -File -Recurse){
        if($file.Extension -match '^\.(jar|jam|sp|class|exe|dll|pdb|zip|rar|bin|rom|lnk|psd|bak|log)$'){continue}
        $relative=$file.FullName.Substring($base.Length+1).Replace('\','/')
        Add-SourceFile "$path/$relative"
    }
}
foreach($file in 'VERSION','README.md','BUILDING.md','THIRD-PARTY.md','Repack.bat','Translate.bat','Start-LocalServer.bat',
    'Localization/en-US.po','LocalizationTool/Initialize-Catalog.ps1','LocalizationTool/Test-Localization.ps1','LocalizationTool/build.ps1',
    'server/build.ps1','server/go.mod','server/go.sum','server/.env.example','server/Caddyfile','server/compose.yaml','server/Dockerfile','server/Start-LocalServer.ps1',
    'OpenDoJa/pom.xml','OpenDoJa/LICENSE','OpenDoJa/README.md','OpenDoJa/PINNED_UPSTREAM.txt','OpenDoJa/build-pinned.ps1',
    'native-client/pom.xml','native-client/build.ps1','native-client/package.ps1','native-client/package-test-zip.ps1','native-client/Test-Local.ps1','native-client/INTERNAL-TEST.txt'){
    Add-SourceFile $file
}
Add-SourceFile 'release/repo.gitignore' '.gitignore'
foreach($directory in 'release','LocalizationTool/src','LocalizationTool/tests','server/cmd','server/internal','server/migrations',
    'OpenDoJa/scripts','OpenDoJa/src','native-client/src','native-engine/src','native-engine/tools','native-engine/tests','native-engine/locales','native-engine/vendor',
    'patcher/src','patcher/opendoja'){
    Add-SourceTree $directory
}
foreach($folder in 'patcher','native-engine','Edited'){
    foreach($file in Get-ChildItem -LiteralPath (Join-Path $root $folder) -File){
        if($file.Extension -in '.cmd','.bat','.ps1','.md','.txt','.json' -and $file.Name -notin 'Clean-Workspace.ps1','Create-Shortcuts.ps1'){
            Add-SourceFile "$folder/$($file.Name)"
        }
    }
}
# Copy exactly the authored texture/text overrides included in the release kit.
foreach($entry in $entries){
    if($entry -match '^Lost Planet SH Patcher/kit/edited/(.+\.(?:png|gif|jpe?g|bmp|txt|mdt|rc))$'){
        $relative=$Matches[1]
        if($relative -match '(?:^|/)\.\.(?:/|$)'){throw 'Unsafe asset override path'}
        Add-SourceFile "Edited/$relative"
    }
}
Copy-Item -LiteralPath (Join-Path $WindowsRuntime 'licenses') -Destination $source -Recurse
& tar.exe -a -cf (Join-Path $artifacts $sourceName) -C $source .
if($LASTEXITCODE -ne 0){throw 'Source ZIP creation failed'}
Copy-Item -LiteralPath $archive -Destination (Join-Path $artifacts $playerName)
Copy-Item -LiteralPath (Join-Path $root 'README.md') -Destination $artifacts
$hashes=foreach($file in $playerName,$sourceName){
    (Get-FileHash -Algorithm SHA256 -LiteralPath (Join-Path $artifacts $file)).Hash.ToLowerInvariant()+"  $file"
}
[IO.File]::WriteAllLines((Join-Path $artifacts 'SHA256SUMS.txt'),[string[]]$hashes)
Move-Item -LiteralPath $artifacts -Destination $out
Write-Output "Published player and source ZIPs: $out"
