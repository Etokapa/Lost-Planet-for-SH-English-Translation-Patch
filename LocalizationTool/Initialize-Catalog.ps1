param([ValidatePattern('^[A-Za-z]{2,3}(?:-[A-Za-z0-9]{2,8})*$')][string]$Locale='en-US')
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$original=Join-Path $root 'Original\Lost_Planet_for_SH_-_SH-03A_Version\bin\Lost_Planet.jar'
# SHA-256 of the bin/Lost_Planet.jar member of the verified Untouched.rar.
$expected='C5606C13C71BF70902D43F3071CD707DED0E21C961970FC8619C79A926B061C6'
if(!(Test-Path -LiteralPath $original -PathType Leaf) -or (Get-FileHash -LiteralPath $original).Hash -ne $expected){
    throw 'Extract the Japanese bin\Lost_Planet.jar from Original\Lost_Planet_for_SH_-_SH-03A_Version Untouched.rar first. The extracted JAR must match the untouched archive member.'
}
$catalog=Join-Path $root "Localization\$Locale.po"
if(Test-Path -LiteralPath $catalog){throw "Catalog already exists: $catalog"}
$java=Join-Path $root 'tools\jdk-26\bin\java.exe'
$tool=Join-Path $root 'tools\lpsh-localization-tool.jar'
& $java -jar $tool migrate --source $original --base (Join-Path $root 'The Patch\Lost_Planet.jar') --edited (Join-Path $root 'Edited') --locale $Locale --output $catalog
if($LASTEXITCODE -ne 0){throw 'Japanese-reference catalog initialization failed'}
