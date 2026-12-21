$ErrorActionPreference = 'Stop'
# The Windows Java launcher can narrow argv using the system code page.
# Pass paths through an ASCII envelope; GUI paths already stay in Unicode.
$json = ConvertTo-Json -InputObject ([string[]]$args) -Compress
$encoded = [Convert]::ToBase64String([Text.Encoding]::UTF8.GetBytes($json))
Push-Location -LiteralPath $PSScriptRoot
try {
    & .\patch-runtime\bin\java.exe -jar .\kit\patcher.jar --utf8-args $encoded
    $code = $LASTEXITCODE
} finally { Pop-Location }
exit $code
