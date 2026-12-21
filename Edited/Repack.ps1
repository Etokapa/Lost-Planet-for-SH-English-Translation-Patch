param(
    [ValidateSet("opendoja", "opendoja-build", "star", "build", "native")]
    [string]$Mode = "opendoja",

    [ValidateRange(1, 8)]
    [int]$Scale = 1,

    [string]$Locale = "en-US",

    [ValidateSet("offline", "quick", "create", "join")]
    [string]$MatchMode = "offline",

    [string]$RoomCode = "",

    [string]$ServerBaseUrl = "",

    [string]$RelayUrl = "",

    [ValidatePattern("^[A-Za-z0-9][A-Za-z0-9_-]{0,31}$")]
    [string]$Profile = "Default",

    [bool]$UnlockAllMissions = $true
)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version 2

Add-Type -AssemblyName System.IO.Compression
Add-Type -AssemblyName System.IO.Compression.FileSystem

$editedRoot = $PSScriptRoot
$root = Split-Path -Parent $editedRoot
$profileName = $Profile.Trim()
$baseJar = Join-Path $root "The Patch\Lost_Planet.jar"
$archive = Join-Path $root "Original\Lost_Planet_for_SH_-_SH-03A_Version Untouched.rar"
$packageName = "Lost_Planet_for_SH_-_SH-03A_Version"
$buildRoot = Join-Path $root ("Build\Profiles\" + $profileName)
$gameRoot = Join-Path $buildRoot $packageName
$binDir = Join-Path $gameRoot "bin"
$spDir = Join-Path $gameRoot "sp"
$outputJar = Join-Path $binDir "Lost_Planet.jar"
$outputJam = Join-Path $binDir "Lost_Planet.jam"
$outputSp = Join-Path $spDir "Lost_Planet.sp"
$profileConfigPath = Join-Path ([Environment]::GetFolderPath("ApplicationData")) `
    ("LostPlanetSH\profiles\" + $profileName + "\config.json")

$java = Join-Path $root "tools\jdk-26\bin\java.exe"
$openDoJa = Join-Path $root "tools\opendoja-lpsh-0.2.5.jar"
$openDoJaBuild = Join-Path $root "OpenDoJa\build-pinned.ps1"
$localizationTool = Join-Path $root "tools\lpsh-localization-tool.jar"
$localizationBuild = Join-Path $root "LocalizationTool\build.ps1"
$localizationCatalog = Join-Path $root ("Localization\" + $Locale + ".po")
$nativeBuild = Join-Path $root "native-client\build.ps1"
$leProc = Join-Path $root "tools\locale_emulator\LEProc.exe"
$starHome = Join-Path $root "tools\iDKStar2.0"
$star = Join-Path $starHome "bin\star.exe"
$starClasses = Join-Path $starHome "lib\star_classes.zip"
$unlockAllMissionsScript = Join-Path $editedRoot "Unlock-AllMissions.ps1"
$applyTestingOptionsScript = Join-Path $editedRoot "Apply-TestingOptions.ps1"

function Assert-File {
    param([string]$Path, [string]$Description)
    if (-not (Test-Path -LiteralPath $Path -PathType Leaf)) {
        throw "$Description not found: $Path"
    }
}

function New-FlatJar {
    param(
        [string]$Destination,
        [System.IO.FileInfo[]]$Files
    )

    if (Test-Path -LiteralPath $Destination) {
        Remove-Item -LiteralPath $Destination -Force
    }

    $stream = [System.IO.File]::Open(
        $Destination,
        [System.IO.FileMode]::CreateNew,
        [System.IO.FileAccess]::ReadWrite,
        [System.IO.FileShare]::None
    )
    try {
        $zip = New-Object System.IO.Compression.ZipArchive(
            $stream,
            [System.IO.Compression.ZipArchiveMode]::Create,
            $false
        )
        try {
            foreach ($file in $Files) {
                $entry = $zip.CreateEntry(
                    $file.Name,
                    [System.IO.Compression.CompressionLevel]::Optimal
                )
                $entry.LastWriteTime = [DateTimeOffset]$file.LastWriteTime
                $input = $file.OpenRead()
                try {
                    $output = $entry.Open()
                    try {
                        $input.CopyTo($output)
                    }
                    finally {
                        $output.Dispose()
                    }
                }
                finally {
                    $input.Dispose()
                }
            }
        }
        finally {
            $zip.Dispose()
        }
    }
    finally {
        $stream.Dispose()
    }
}

function Set-ZipEntry {
    param(
        [System.IO.Compression.ZipArchive]$Zip,
        [string]$EntryName,
        [System.IO.FileInfo]$Source
    )

    $oldEntry = $Zip.GetEntry($EntryName)
    if ($null -ne $oldEntry) {
        $oldEntry.Delete()
    }

    $entry = $Zip.CreateEntry(
        $EntryName,
        [System.IO.Compression.CompressionLevel]::Optimal
    )
    $entry.LastWriteTime = [DateTimeOffset]$Source.LastWriteTime
    $input = $Source.OpenRead()
    try {
        $output = $entry.Open()
        try {
            $input.CopyTo($output)
        }
        finally {
            $output.Dispose()
        }
    }
    finally {
        $input.Dispose()
    }
}

function Set-ZipEntryBytes {
    param(
        [System.IO.Compression.ZipArchive]$Zip,
        [string]$EntryName,
        [byte[]]$Bytes,
        [DateTimeOffset]$LastWriteTime
    )

    $oldEntry = $Zip.GetEntry($EntryName)
    if ($null -ne $oldEntry) {
        $oldEntry.Delete()
    }

    $entry = $Zip.CreateEntry(
        $EntryName,
        [System.IO.Compression.CompressionLevel]::Optimal
    )
    $entry.LastWriteTime = $LastWriteTime
    $output = $entry.Open()
    try {
        $output.Write($Bytes, 0, $Bytes.Length)
    }
    finally {
        $output.Dispose()
    }
}

function Convert-ClassForOpenDoJa {
    param([byte[]]$Data)

    if ($Data.Length -lt 10 -or
        $Data[0] -ne 0xCA -or
        $Data[1] -ne 0xFE -or
        $Data[2] -ne 0xBA -or
        $Data[3] -ne 0xBE) {
        throw "Invalid Java class file."
    }

    $replacements = [ordered]@{
        "com/docomostar/io/ConnectionException" = "com/nttdocomo/io/ConnectionException"
        "com/docomostar/io/HttpConnection" = "com/nttdocomo/io/HttpConnection"
        "com/docomostar/lang/" = "com/nttdocomo/lang/"
        "com/docomostar/media/" = "com/nttdocomo/ui/"
        "com/docomostar/net/" = "com/nttdocomo/net/"
        "com/docomostar/system/InterruptedOperationException" = "com/nttdocomo/system/InterruptedOperationException"
        "com/docomostar/system/PhoneBook" = "com/nttdocomo/system/PhoneBook"
        "com/docomostar/ui/" = "com/nttdocomo/ui/"
        "com/docomostar/util/" = "com/nttdocomo/util/"
    }

    $constantPoolCount = (([int]$Data[8] -shl 8) -bor [int]$Data[9])
    $inputOffset = 10
    $output = New-Object System.IO.MemoryStream
    $writer = New-Object System.IO.BinaryWriter($output)
    try {
        $writer.Write($Data, 0, 10)
        $index = 1
        while ($index -lt $constantPoolCount) {
            $tag = $Data[$inputOffset]
            $writer.Write($tag)
            $inputOffset++

            switch ($tag) {
                1 {
                    $length = (
                        ([int]$Data[$inputOffset] -shl 8) -bor
                        [int]$Data[$inputOffset + 1]
                    )
                    $inputOffset += 2
                    $raw = New-Object byte[] $length
                    [Array]::Copy($Data, $inputOffset, $raw, 0, $length)
                    $inputOffset += $length

                    $latin1 = [System.Text.Encoding]::GetEncoding(28591)
                    $text = $latin1.GetString($raw)
                    foreach ($source in $replacements.Keys) {
                        $text = $text.Replace($source, $replacements[$source])
                    }
                    $raw = $latin1.GetBytes($text)
                    if ($raw.Length -gt 65535) {
                        throw "Converted class constant is too long."
                    }
                    $writer.Write([byte](($raw.Length -shr 8) -band 0xFF))
                    $writer.Write([byte]($raw.Length -band 0xFF))
                    $writer.Write($raw)
                }
                { $_ -in @(3, 4) } {
                    $writer.Write($Data, $inputOffset, 4)
                    $inputOffset += 4
                }
                { $_ -in @(5, 6) } {
                    $writer.Write($Data, $inputOffset, 8)
                    $inputOffset += 8
                    $index++
                }
                { $_ -in @(7, 8, 16, 19, 20) } {
                    $writer.Write($Data, $inputOffset, 2)
                    $inputOffset += 2
                }
                { $_ -in @(9, 10, 11, 12, 17, 18) } {
                    $writer.Write($Data, $inputOffset, 4)
                    $inputOffset += 4
                }
                15 {
                    $writer.Write($Data, $inputOffset, 3)
                    $inputOffset += 3
                }
                default {
                    throw "Unsupported Java constant-pool tag $tag."
                }
            }
            $index++
        }

        $writer.Write($Data, $inputOffset, $Data.Length - $inputOffset)
        $writer.Flush()
        return $output.ToArray()
    }
    finally {
        $writer.Dispose()
        $output.Dispose()
    }
}

function Convert-JarForOpenDoJa {
    param([string]$JarPath)

    $jarStream = [System.IO.File]::Open(
        $JarPath,
        [System.IO.FileMode]::Open,
        [System.IO.FileAccess]::ReadWrite,
        [System.IO.FileShare]::None
    )
    try {
        $jar = New-Object System.IO.Compression.ZipArchive(
            $jarStream,
            [System.IO.Compression.ZipArchiveMode]::Update,
            $false
        )
        try {
            $classNames = @(
                $jar.Entries |
                    Where-Object { $_.FullName.EndsWith(".class") } |
                    ForEach-Object { $_.FullName }
            )
            foreach ($className in $classNames) {
                $entry = $jar.GetEntry($className)
                $lastWriteTime = $entry.LastWriteTime
                $input = $entry.Open()
                try {
                    $memory = New-Object System.IO.MemoryStream
                    try {
                        $input.CopyTo($memory)
                        [byte[]]$converted = Convert-ClassForOpenDoJa $memory.ToArray()
                    }
                    finally {
                        $memory.Dispose()
                    }
                }
                finally {
                    $input.Dispose()
                }
                Set-ZipEntryBytes -Zip $jar -EntryName $className -Bytes $converted -LastWriteTime $lastWriteTime
            }
        }
        finally {
            $jar.Dispose()
        }
    }
    finally {
        $jarStream.Dispose()
    }
}

function New-LpshPlayerId {
    $alphabet = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789"
    $bytes = New-Object byte[] 12
    $rng = [System.Security.Cryptography.RandomNumberGenerator]::Create()
    try {
        $rng.GetBytes($bytes)
    }
    finally {
        $rng.Dispose()
    }
    $builder = New-Object System.Text.StringBuilder
    foreach ($value in $bytes) {
        [void]$builder.Append($alphabet[[int]$value % $alphabet.Length])
    }
    return $builder.ToString()
}

function Get-LpshConfig {
    $applicationData = [Environment]::GetFolderPath("ApplicationData")
    $configDirectory = Join-Path $applicationData ("LostPlanetSH\profiles\" + $profileName)
    $configPath = Join-Path $configDirectory "config.json"
    $readPath = $configPath
    $legacyConfigPath = Join-Path $applicationData "LostPlanetSH\config.json"
    if (-not (Test-Path -LiteralPath $readPath -PathType Leaf) -and
        $profileName -eq "Default" -and
        (Test-Path -LiteralPath $legacyConfigPath -PathType Leaf)) {
        $readPath = $legacyConfigPath
    }
    $config = $null
    if (Test-Path -LiteralPath $readPath -PathType Leaf) {
        try {
            $config = Get-Content -LiteralPath $readPath -Raw | ConvertFrom-Json
        }
        catch {
            $config = $null
        }
    }
    if ($null -eq $config) {
        $playerId = New-LpshPlayerId
        $config = [pscustomobject]@{
            playerId = $playerId
            displayName = "PLAYER" + $playerId.Substring(6)
            serverBaseUrl = "http://127.0.0.1:8080"
            relayUrl = "ws://127.0.0.1:8080/v1/relay"
            locale = "en-US"
        }
    }
    if ($null -eq $config.PSObject.Properties["profile"]) {
        $config | Add-Member -NotePropertyName "profile" -NotePropertyValue $profileName
    } else {
        $config.profile = $profileName
    }
    if ([string]::IsNullOrWhiteSpace([string]$config.playerId) -or
        [string]$config.playerId -notmatch "^[A-Za-z0-9]{12}$") {
        $config.playerId = New-LpshPlayerId
    }
    New-Item -ItemType Directory -Path $configDirectory -Force | Out-Null
    $config | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $configPath -Encoding UTF8
    return $config
}

function Get-LpshConfigValue {
    param(
        [object]$Config,
        [string]$Name,
        [string]$DefaultValue
    )
    $property = $Config.PSObject.Properties[$Name]
    if ($null -eq $property -or [string]::IsNullOrWhiteSpace([string]$property.Value)) {
        return $DefaultValue
    }
    return [string]$property.Value
}

function Get-LpshTestingBoolean {
    param(
        [object]$Config,
        [string]$Name
    )
    $testingProperty = $Config.PSObject.Properties["testing"]
    if ($null -eq $testingProperty -or $null -eq $testingProperty.Value) {
        return $false
    }
    $property = $testingProperty.Value.PSObject.Properties[$Name]
    if ($null -eq $property) {
        return $false
    }
    return [bool]$property.Value
}

function Get-LpshTestingValue {
    param(
        [object]$Config,
        [string]$Name,
        [object]$DefaultValue
    )
    $testingProperty = $Config.PSObject.Properties["testing"]
    if ($null -eq $testingProperty -or $null -eq $testingProperty.Value) {
        return $DefaultValue
    }
    $property = $testingProperty.Value.PSObject.Properties[$Name]
    if ($null -eq $property -or $null -eq $property.Value) {
        return $DefaultValue
    }
    return $property.Value
}

function New-LpshSession {
    param(
        [string]$BaseUrl,
        [string]$PlayerId,
        [string]$RequestedMode,
        [string]$RequestedRoomCode
    )

    $body = @{
        player_id = $PlayerId
        mode = $RequestedMode
        room_code = $RequestedRoomCode.ToUpperInvariant()
    } | ConvertTo-Json -Compress
    return Invoke-RestMethod `
        -Method Post `
        -Uri ($BaseUrl.TrimEnd("/") + "/v1/sessions") `
        -ContentType "application/json" `
        -Body $body `
        -TimeoutSec 10
}

function Start-LocalProcess {
    param(
        [string]$FilePath,
        [string[]]$Arguments,
        [string]$WorkingDirectory
    )

    $quoted = foreach ($argument in $Arguments) {
        '"' + $argument.Replace('"', '\"') + '"'
    }

    $startInfo = New-Object System.Diagnostics.ProcessStartInfo
    $startInfo.FileName = $FilePath
    $startInfo.Arguments = $quoted -join " "
    $startInfo.WorkingDirectory = $WorkingDirectory
    $startInfo.UseShellExecute = $false
    [void][System.Diagnostics.Process]::Start($startInfo)
}

function Set-LocalStarPaths {
    $starRegFile = Join-Path $starHome "star.reg"
    $starRegRoot = "HKCU:\Software\NTTDoCoMo\Emulator\Star2.0"
    $starSystemReg = Join-Path $starRegRoot "system"

    if (-not (Test-Path -LiteralPath $starRegRoot)) {
        Assert-File $starRegFile "Star registry template"
        & reg.exe import $starRegFile | Out-Null
        if ($LASTEXITCODE -ne 0) {
            throw "Could not initialize the iDKStar registry settings."
        }
    }

    if (-not (Test-Path -LiteralPath $starSystemReg)) {
        New-Item -Path $starSystemReg -Force | Out-Null
    }

    Set-ItemProperty -LiteralPath $starSystemReg -Name "doja_home" -Value $starHome
    Set-ItemProperty -LiteralPath $starSystemReg -Name "project" -Value (Join-Path $starHome "apps")
    Set-ItemProperty -LiteralPath $starSystemReg -Name "docpath" -Value (Join-Path $starHome "doc")
}

try {
    Assert-File $baseJar "Patched base JAR"
    if ($Mode -eq "native") {
        Assert-File $nativeBuild "Native client build script"
        & powershell.exe -NoProfile -ExecutionPolicy Bypass -File $nativeBuild -Locale $Locale
        if ($LASTEXITCODE -ne 0) {
            throw "Native client build failed."
        }
        Write-Host "Native client build complete."
        return
    }
    Assert-File $archive "Untouched game archive"

    $lpshConfig = Get-LpshConfig
    $playerId = Get-LpshConfigValue $lpshConfig "playerId" (New-LpshPlayerId)
    $testingProperty = $lpshConfig.PSObject.Properties["testing"]
    $hasTestingOptions = $null -ne $testingProperty -and $null -ne $testingProperty.Value
    $invincibilityEnabled = Get-LpshTestingBoolean $lpshConfig "invincibility"
    $unlimitedTengEnabled = Get-LpshTestingBoolean $lpshConfig "unlimitedTeng"
    $unlimitedAmmoEnabled = Get-LpshTestingBoolean $lpshConfig "unlimitedAmmo"
    $debugMenuEnabled = Get-LpshTestingBoolean $lpshConfig "debugMenu"
    $displayRotation = [string](Get-LpshTestingValue $lpshConfig "displayRotation" "left")
    if ($displayRotation -notin @("none", "left", "right", "upside-down")) {
        throw "Testing displayRotation must be none, left, right, or upside-down."
    }
    $resolvedServerBaseUrl = if ([string]::IsNullOrWhiteSpace($ServerBaseUrl)) {
        Get-LpshConfigValue $lpshConfig "serverBaseUrl" "http://127.0.0.1:8080"
    } else {
        $ServerBaseUrl
    }
    $resolvedRelayUrl = if ([string]::IsNullOrWhiteSpace($RelayUrl)) {
        Get-LpshConfigValue $lpshConfig "relayUrl" (
            $resolvedServerBaseUrl.TrimEnd("/").Replace("https://", "wss://").Replace("http://", "ws://") + "/v1/relay"
        )
    } else {
        $RelayUrl
    }
    $sessionToken = ""
    $activeRoomCode = $RoomCode.Trim().ToUpperInvariant()
    if ($MatchMode -eq "join" -and $activeRoomCode -notmatch "^[A-Z2-9]{6}$") {
        throw "Join mode requires a six-character room code."
    }
    if ($MatchMode -ne "offline") {
        Write-Host "Creating $MatchMode online session..."
        $session = New-LpshSession `
            -BaseUrl $resolvedServerBaseUrl `
            -PlayerId $playerId `
            -RequestedMode $MatchMode `
            -RequestedRoomCode $activeRoomCode
        $sessionToken = [string]$session.token
        if ($session.PSObject.Properties["room_code"]) {
            $activeRoomCode = [string]$session.room_code
        }
        if ($MatchMode -eq "create") {
            Write-Host ""
            Write-Host "Room code: $activeRoomCode"
            Write-Host "Give this code to the second player before they launch in join mode."
            Write-Host ""
        }
    }

    New-Item -ItemType Directory -Path $buildRoot -Force | Out-Null

    Write-Host "Extracting the local JAM, SP, and Star package metadata..."
    $hasExistingScratchpad = Test-Path -LiteralPath $outputSp -PathType Leaf
    & tar.exe -xf $archive -C $buildRoot `
        "$packageName/bin/Lost_Planet.jam" `
        "$packageName/Lost_Planet" `
        "$packageName/Lost_Planet.fc"
    if ($LASTEXITCODE -ne 0) {
        throw "Could not extract the game metadata from the untouched archive."
    }
    if (-not $hasExistingScratchpad) {
        & tar.exe -xf $archive -C $buildRoot "$packageName/sp/Lost_Planet.sp"
        if ($LASTEXITCODE -ne 0) {
            throw "Could not extract the initial profile scratchpad from the untouched archive."
        }
    }
    if ($hasTestingOptions) {
        Assert-File $applyTestingOptionsScript "Testing-options scratchpad script"
        Assert-File $profileConfigPath "Profile testing configuration"
        & powershell.exe -NoProfile -ExecutionPolicy Bypass -File $applyTestingOptionsScript `
            -Path $outputSp -ConfigPath $profileConfigPath
        if ($LASTEXITCODE -ne 0) {
            throw "Could not apply the profile testing options."
        }
    }
    elseif ($UnlockAllMissions) {
        Assert-File $unlockAllMissionsScript "Single-player mission unlock script"
        & powershell.exe -NoProfile -ExecutionPolicy Bypass -File $unlockAllMissionsScript -Path $outputSp
        if ($LASTEXITCODE -ne 0) {
            throw "Could not unlock the single-player missions."
        }
    }

    New-Item -ItemType Directory -Path $binDir -Force | Out-Null
    Assert-File $java "Java runtime"
    Assert-File $localizationCatalog "Localization catalog (run Translate.bat $Locale first)"
    $localizationNeedsBuild = -not (Test-Path -LiteralPath $localizationTool -PathType Leaf)
    if (-not $localizationNeedsBuild) {
        $toolTimestamp = (Get-Item -LiteralPath $localizationTool).LastWriteTimeUtc
        $newerLocalizationSource = Get-ChildItem -LiteralPath (Join-Path $root "LocalizationTool") `
            -Recurse -File -Include "*.java", "*.ps1" |
            Where-Object { $_.LastWriteTimeUtc -gt $toolTimestamp } |
            Select-Object -First 1
        $localizationNeedsBuild = $null -ne $newerLocalizationSource
    }
    if ($localizationNeedsBuild) {
        Assert-File $localizationBuild "Localization build script"
        & powershell.exe -NoProfile -ExecutionPolicy Bypass -File $localizationBuild
        if ($LASTEXITCODE -ne 0) {
            throw "Localization tool build failed."
        }
    }
    Assert-File $localizationTool "Localization tool"

    $stagingRoot = Join-Path $buildRoot ("staging-" + [Guid]::NewGuid().ToString("N"))
    $stagedJar = Join-Path $stagingRoot "Lost_Planet.jar"
    $preservationJar = Join-Path $stagingRoot "Lost_Planet.preservation.jar"
    New-Item -ItemType Directory -Path $stagingRoot -Force | Out-Null
    try {
        Write-Host "Building $Locale resources in temporary staging..."
        & $java -jar $localizationTool build `
            --base $baseJar `
            --catalog $localizationCatalog `
            --output $stagedJar
        if ($LASTEXITCODE -ne 0) {
            throw "Localized staging build failed."
        }
        & $java -jar $localizationTool preservation `
            --input $stagedJar `
            --output $preservationJar
        if ($LASTEXITCODE -ne 0) {
            throw "Lost Planet preservation patch failed."
        }
        Copy-Item -LiteralPath $preservationJar -Destination $outputJar -Force
    }
    finally {
        $resolvedStaging = [System.IO.Path]::GetFullPath($stagingRoot)
        $resolvedBuild = [System.IO.Path]::GetFullPath($buildRoot).TrimEnd('\') + '\'
        if ($resolvedStaging.StartsWith($resolvedBuild, [System.StringComparison]::OrdinalIgnoreCase) -and
            (Test-Path -LiteralPath $resolvedStaging)) {
            Remove-Item -LiteralPath $resolvedStaging -Recurse -Force
        }
    }

    if ($Mode -in @("opendoja", "opendoja-build")) {
        Write-Host "Converting shared Star API references for OpenDoJA..."
        Convert-JarForOpenDoJa $outputJar
    }

    $jarSize = (Get-Item -LiteralPath $outputJar).Length
    $latin1 = [System.Text.Encoding]::GetEncoding(28591)
    $jamText = [System.IO.File]::ReadAllText($outputJam, $latin1)
    $jamText = [System.Text.RegularExpressions.Regex]::Replace(
        $jamText,
        "(?m)^PackageURL\s*=.*$",
        "PackageURL = Lost_Planet.jar"
    )
    $jamText = [System.Text.RegularExpressions.Regex]::Replace(
        $jamText,
        "(?m)^AppSize\s*=.*$",
        "AppSize = $jarSize"
    )
    [System.IO.File]::WriteAllText($outputJam, $jamText, $latin1)

    Write-Host ""
    Write-Host "Build complete:"
    Write-Host "  Profile: $profileName"
    Write-Host "  JAM: $outputJam"
    Write-Host "  JAR: $outputJar ($jarSize bytes)"
    Write-Host "  SP:  $outputSp"

    switch ($Mode) {
        "build" {
            Write-Host "Build-only mode; nothing launched."
        }
        "opendoja-build" {
            Write-Host "Converted OpenDoJa build complete; nothing launched."
        }
        "opendoja" {
            Assert-File $java "Java runtime"
            if (-not (Test-Path -LiteralPath $openDoJa -PathType Leaf)) {
                Assert-File $openDoJaBuild "Pinned OpenDoJa build script"
                & powershell.exe -NoProfile -ExecutionPolicy Bypass -File $openDoJaBuild -Destination $openDoJa
                if ($LASTEXITCODE -ne 0) {
                    throw "Pinned OpenDoJa build failed."
                }
            }
            Assert-File $openDoJa "OpenDoJA"
            $effectiveMatchMode = if ($MatchMode -eq "offline") { "quick" } else { $MatchMode }
            $launchArguments = @(
                "-Dfile.encoding=windows-31j",
                "-Dopendoja.hostScale=$Scale",
                "-Dopendoja.displayRotation=$displayRotation",
                "-Dopendoja.logLevel=INFO",
                "-Dopendoja.lpsh.invincibility=$($invincibilityEnabled.ToString().ToLowerInvariant())",
                "-Dopendoja.lpsh.unlimitedTeng=$($unlimitedTengEnabled.ToString().ToLowerInvariant())",
                "-Dopendoja.lpsh.unlimitedAmmo=$($unlimitedAmmoEnabled.ToString().ToLowerInvariant())",
                "-Dopendoja.lpsh.debugMenu=$($debugMenuEnabled.ToString().ToLowerInvariant())",
                "-Dopendoja.userId=$playerId",
                "-Dopendoja.lpshProfile=$($profileName)",
                "-Dopendoja.httpOverrideBaseUrl=$resolvedServerBaseUrl",
                "-Dopendoja.starSocketRelayUrl=$resolvedRelayUrl",
                "-Dopendoja.lpshMatchMode=$($effectiveMatchMode)",
                "-Dopendoja.lpshRoomCode=$activeRoomCode",
                "-Dopendoja.starSocketSessionToken=$sessionToken",
                "-jar",
                $openDoJa,
                "--run-jam",
                $outputJam
            )
            Start-LocalProcess -FilePath $java -Arguments $launchArguments -WorkingDirectory (Join-Path $root "tools")
            Write-Host "OpenDoJA launched at ${Scale}x scale with $displayRotation host rotation."
        }
        "star" {
            Assert-File $star "iDKStar"
            Assert-File $leProc "Locale Emulator"
            Set-LocalStarPaths
            Start-LocalProcess -FilePath $leProc -Arguments @(
                $star,
                "-i",
                $outputJam,
                "-t",
                "0",
                "-s",
                "FWVGA_Portrait"
            ) -WorkingDirectory $binDir
            Write-Host "iDKStar launched with the rebuilt JAM."
        }
    }
}
catch {
    Write-Error $_
    exit 1
}
