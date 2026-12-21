param([string]$WindowsRuntime, [switch]$NoZip, [ValidatePattern('^[0-9]+\.[0-9]+\.[0-9]+$')][string]$ReleaseVersion, [string]$JdkRoot)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
if(!$WindowsRuntime){$WindowsRuntime=Join-Path $root 'Build/Windows/Lost Planet SH Windows'}
$runtime=(Resolve-Path -LiteralPath $WindowsRuntime).Path
$jdk=if($JdkRoot){(Resolve-Path -LiteralPath $JdkRoot).Path}else{Join-Path $root 'tools/jdk-26'}
if($ReleaseVersion -and (Get-Content -LiteralPath (Join-Path $jdk 'release') -Raw) -notmatch 'IMPLEMENTOR="Eclipse Adoptium"'){throw 'Use Temurin JDK 25 or newer for the player release runtime.'}
$java=Join-Path $jdk 'bin/java.exe'
$jar=Join-Path $jdk 'bin/jar.exe'
$converter=Join-Path $root 'native-client/src/main/java/lpsh/nativeclient/assets/WindowsAssetCompiler.java'
$dependency=Join-Path $root 'tools/lost-planet-native.jar'
$localization=Join-Path $root 'tools/lpsh-localization-tool.jar'
$catalog=Join-Path $root 'Localization/en-US.po'
$baseline=Join-Path $root 'The Patch/Lost_Planet.jar'
$fixture=Join-Path $root 'Lost_Planet_for_SH_-_SH-03A_Version.zip'
$run=Join-Path $PSScriptRoot ('build/run-'+[guid]::NewGuid().ToString('N'))
$package=Join-Path $run 'Lost Planet SH Patcher'
$kit=Join-Path $package 'kit'
$classes=Join-Path $run 'classes'
$dependencies=Join-Path $run 'converter-dependencies'
New-Item -ItemType Directory -Force -Path $kit,$classes,$dependencies | Out-Null
function Assert-Native($label){
    if($LASTEXITCODE -ne 0){throw "$label failed; staging retained at $run"}
}
Add-Type -AssemblyName System.IO.Compression.FileSystem
$clean=Join-Path $run 'clean.jar'
$zip=[IO.Compression.ZipFile]::OpenRead($fixture)
try {
    $folder='Lost_Planet_for_SH_-_SH-03A_Version'
    [IO.Compression.ZipFileExtensions]::ExtractToFile($zip.GetEntry("$folder/bin/Lost_Planet.jar"),$clean)
    $entry=$zip.GetEntry("$folder/bin/Lost_Planet.jam")
    $in=[IO.StreamReader]::new($entry.Open(),[Text.Encoding]::GetEncoding(28591))
    try {$title=[regex]::Match($in.ReadToEnd(),'(?m)^AppName[ \t]*=[ \t]*([^\r\n]+)').Groups[1].Value.Trim()} finally {$in.Dispose()}
    if(!$title){throw 'Clean JAM has no title'}
    $sha=[Security.Cryptography.SHA256]::Create()
    try {$titleHash=[BitConverter]::ToString($sha.ComputeHash([Text.Encoding]::GetEncoding(28591).GetBytes($title))).Replace('-','').ToLowerInvariant()} finally {$sha.Dispose()}
    [IO.File]::WriteAllText((Join-Path $kit 'edition.properties'),"titleHash=$titleHash`n")
} finally {$zip.Dispose()}
if((Get-FileHash -LiteralPath $clean).Hash -ne 'C5606C13C71BF70902D43F3071CD707DED0E21C961970FC8619C79A926B061C6'){
    throw 'Clean SH-03A fixture hash mismatch.'
}

# Compile against the developer dependency, but never distribute that JAR:
# it includes game/ with an entire game and save. Extract class packages only.
$zip=[IO.Compression.ZipFile]::OpenRead($dependency)
try {
    foreach($e in $zip.Entries){
        if($e.FullName -match '^opendoja/audio/mld/WindowsPcmCompiler(?:\$[^/]+)?\.class$'){continue}
        if($e.FullName -notmatch '^(com/google/gson|com/nttdocomo|com/docomostar|opendoja/(g3d|audio|host))/[A-Za-z0-9_/$-]+\.class$' -and
           ($ReleaseVersion -or $e.FullName -notmatch '^opendoja/audio/mld/fuetrek/[A-Za-z0-9_-]+\.bin$')){continue}
        $dest=Join-Path $dependencies $e.FullName
        New-Item -ItemType Directory -Force -Path (Split-Path $dest -Parent) | Out-Null
        [IO.Compression.ZipFileExtensions]::ExtractToFile($e,$dest)
    }
} finally {$zip.Dispose()}
$sources=@(Get-ChildItem -LiteralPath (Join-Path $PSScriptRoot 'src') -Filter '*.java' | ForEach-Object FullName)
$pcm=Join-Path $root 'native-client/src/main/java/opendoja/audio/mld/WindowsPcmCompiler.java'
& (Join-Path $jdk 'bin/javac.exe') --release 25 -encoding UTF-8 -cp $dependencies -d $classes $sources $converter $pcm
Assert-Native 'Patcher compilation'
$app=Join-Path $kit 'patcher.jar'
& $jar --create --file $app --main-class lpsh.patcher.Patcher -C $classes . -C $dependencies .
Assert-Native 'Patcher JAR packaging'

$localized=Join-Path $run 'localized.jar'
$star=Join-Path $run 'star.jar'
$doja=Join-Path $run 'opendoja.jar'
& $java -jar $localization build --base $baseline --catalog $catalog --output $localized
Assert-Native 'Preservation localization'
& $java -jar $localization preservation --input $localized --output $star
Assert-Native 'Preservation bytecode patch'
Copy-Item -LiteralPath $star -Destination $doja
# Reuse the exact existing OpenDoJa compatibility rewrite without invoking
# Repack.ps1's developer profile, online setup or launch steps.
$parseErrors=$null;$tokens=$null
$ast=[System.Management.Automation.Language.Parser]::ParseFile((Join-Path $root 'Edited/Repack.ps1'),[ref]$tokens,[ref]$parseErrors)
if($parseErrors.Count){throw 'Could not parse Preservation compatibility functions'}
foreach($name in 'Set-ZipEntryBytes','Convert-ClassForOpenDoJa','Convert-JarForOpenDoJa'){
    $f=$ast.Find({param($node) $node -is [System.Management.Automation.Language.FunctionDefinitionAst] -and $node.Name -eq $name},$false)
    if(!$f){throw "Missing compatibility function $name"}
    . ([scriptblock]::Create($f.Extent.Text))
}
Convert-JarForOpenDoJa $doja

foreach($pair in @(@('baseline',$baseline),@('star',$star),@('opendoja',$doja))){
    & $java -jar $app --make-delta $clean $pair[1] (Join-Path $kit ($pair[0]+'.delta'))
    Assert-Native ('Verified delta '+$pair[0])
}
& $java -jar $localization native --catalog $catalog --output (Join-Path $kit 'windows-text.properties')
Assert-Native 'Windows catalog generation'
$assetRoot=Join-Path $runtime 'assets'
$manifest=Get-Content -LiteralPath (Join-Path $assetRoot 'manifest.json') -Raw | ConvertFrom-Json
$overrides=@(@($manifest.assets)+@($manifest.textures) | Where-Object {$_.source -like 'Edited/*' -and $_.sha256 -ne $_.originalSha256} | ForEach-Object {$_.source.Substring(7)})
$overrides+=@('2P Life Bar BG.png','2P T-ENG BG.png','Green HP Bar.png','Red HP Bar.png','Multiplayer Deselected.png','Multiplayer Selected.png','Down.png') | ForEach-Object {'Windows 2P UI/'+$_}
$overrides+='Demastered/lp_00.png'
foreach($file in $overrides | Sort-Object -Unique){
    $source=Join-Path $root ('Edited/'+$file)
    if(!(Test-Path -LiteralPath $source -PathType Leaf)){continue}
    $dest=Join-Path $kit ('edited/'+$file)
    New-Item -ItemType Directory -Force -Path (Split-Path $dest -Parent) | Out-Null
    Copy-Item -LiteralPath $source -Destination $dest
}
foreach($file in 'native-ui.json','native-game-translations.json'){
    Copy-Item -LiteralPath (Join-Path $assetRoot $file) -Destination $kit
}
$windows=Join-Path $kit 'windows-runtime'
New-Item -ItemType Directory -Path $windows | Out-Null
foreach($file in 'lost-planet-windows.exe','lpsh-server.exe','fonts','licenses','INTERNAL-TEST.txt'){
    Copy-Item -LiteralPath (Join-Path $runtime $file) -Destination $windows -Recurse
}
$revision=(Get-Content -LiteralPath (Join-Path $runtime 'build.json') -Raw | ConvertFrom-Json).buildRevision
[IO.File]::WriteAllText((Join-Path $kit 'revision.txt'),"$(if($ReleaseVersion){$ReleaseVersion}else{'1'}) (Windows r$revision)`n")
& (Join-Path $jdk 'bin/jlink.exe') --add-modules java.desktop,java.logging,java.management,java.naming,java.prefs,java.sql,java.net.http,jdk.charsets,jdk.unsupported --strip-debug --no-header-files --no-man-pages --output (Join-Path $package 'patch-runtime')
Assert-Native 'Standalone patcher runtime'
Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'Patcher.cmd'),(Join-Path $PSScriptRoot 'Patcher.ps1'),(Join-Path $PSScriptRoot 'README.txt') -Destination $package
Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'opendoja') -Destination $kit -Recurse
Copy-Item -LiteralPath (Join-Path $root 'OpenDoJa/LICENSE') -Destination (Join-Path $package 'OpenDoJa-converter-LICENSE.txt')
if($ReleaseVersion){
    [IO.File]::WriteAllText((Join-Path $package 'VERSION'),"$ReleaseVersion`n")
    Copy-Item -LiteralPath (Join-Path $root 'README.md'),(Join-Path $root 'BUILDING.md'),(Join-Path $root 'THIRD-PARTY.md') -Destination $package
    # Temurin bundles a copy of the standard Apache 2.0 license with Apache BCEL.
    $license=Get-Content -LiteralPath (Join-Path $jdk 'legal/java.xml/bcel.md') -Raw
    $apache=[regex]::Match($license,'(?s)Apache License\s+Version 2\.0, January 2004.*?limitations under the License\.')
    if(!$apache.Success){throw 'Could not find the Apache 2.0 text for Gson.'}
    [IO.File]::WriteAllText((Join-Path $package 'Gson-LICENSE.txt'),"Gson 2.13.1 — Copyright Google LLC`r`n`r`n"+$apache.Value+"`r`n")
    Copy-Item -LiteralPath (Join-Path $jdk 'release') -Destination (Join-Path $package 'Java-runtime-release.txt')
}
& (Join-Path $package 'patch-runtime/bin/java.exe') -jar $app --help
Assert-Native 'Bundled patcher startup'
if(!$NoZip){
    $archive=Join-Path $run $(if($ReleaseVersion){"Lost-Planet-SH-Demastered-$ReleaseVersion.zip"}else{"Lost-Planet-SH-Patcher-v1-r$revision.zip"})
    & tar.exe -a -cf $archive -C $run 'Lost Planet SH Patcher'
    Assert-Native 'Patcher ZIP creation'
    Write-Output "Patcher ZIP: $archive"
}
Write-Output "Patcher folder: $package"
