param(
    [switch]$Validate
)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version 2

Add-Type -AssemblyName System.Windows.Forms
Add-Type -AssemblyName System.Drawing

$editedRoot = $PSScriptRoot
$root = Split-Path -Parent $editedRoot
$packageName = "Lost_Planet_for_SH_-_SH-03A_Version"
$profilesRoot = Join-Path $root "Build\Profiles"
$configProfilesRoot = Join-Path ([Environment]::GetFolderPath("ApplicationData")) "LostPlanetSH\profiles"
$applyScript = Join-Path $editedRoot "Apply-TestingOptions.ps1"
$repackScript = Join-Path $editedRoot "Repack.ps1"
$missionTotals = @(4, 3, 4, 4, 5, 4, 6, 6)
$rankNames = @("None", "C", "B", "A", "S")
$displayRotationNames = @("Portrait", "Rotate Left", "Rotate Right", "Upside Down")
$displayRotationValues = @("none", "left", "right", "upside-down")
$gameScreenModeNames = @("Portrait / Normal", "Rotate Left", "Rotate Right")
$script:syncingAvailability = $false

function Get-BigEndianInt16 {
    param([byte[]]$Buffer, [int]$Offset)
    return (([int]$Buffer[$Offset] -shl 8) -bor [int]$Buffer[$Offset + 1])
}

function Get-BigEndianInt32 {
    param([byte[]]$Buffer, [int]$Offset)
    return (([int]$Buffer[$Offset] -shl 24) -bor
        ([int]$Buffer[$Offset + 1] -shl 16) -bor
        ([int]$Buffer[$Offset + 2] -shl 8) -bor
        [int]$Buffer[$Offset + 3])
}

function New-PlayerId {
    $alphabet = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789"
    $random = [System.Security.Cryptography.RandomNumberGenerator]::Create()
    $bytes = New-Object byte[] 12
    try {
        $random.GetBytes($bytes)
    }
    finally {
        $random.Dispose()
    }
    return -join ($bytes | ForEach-Object { $alphabet[[int]$_ % $alphabet.Length] })
}

function Get-ProfilePaths {
    param([string]$Profile)
    return [pscustomobject]@{
        Config = Join-Path $configProfilesRoot "$Profile\config.json"
        Scratchpad = Join-Path $profilesRoot "$Profile\$packageName\sp\Lost_Planet.sp"
    }
}

function Read-ScratchpadOptions {
    param([string]$Path)

    $availability = New-Object bool[] 36
    $ranks = New-Object int[] 36
    $availability[0] = $true
    if (-not (Test-Path -LiteralPath $Path -PathType Leaf)) {
        return [pscustomobject]@{
            Availability = $availability
            Ranks = $ranks
            GameScreenMode = 0
        }
    }

    $bytes = [System.IO.File]::ReadAllBytes($Path)
    $payloadOffset = if ($bytes.Length -ge 92224 -and
        [System.BitConverter]::ToInt32($bytes, 0) -eq 92160) { 64 } else { 0 }
    if ($bytes.Length -lt ($payloadOffset + 4338)) {
        throw "Scratchpad is too small: $Path"
    }

    $areaCount = 1
    if ((Get-BigEndianInt32 $bytes ($payloadOffset + 4330)) -eq 12345) {
        $areaCount = [Math]::Max(1, [Math]::Min(8,
            (Get-BigEndianInt32 $bytes ($payloadOffset + 4334))))
    }
    $globalMission = 0
    for ($area = 0; $area -lt $missionTotals.Count; $area++) {
        $openCount = 1
        if ((Get-BigEndianInt32 $bytes ($payloadOffset + 4294)) -eq 12345) {
            $openCount = [Math]::Max(1, [Math]::Min(
                $missionTotals[$area],
                (Get-BigEndianInt32 $bytes ($payloadOffset + 4298 + ($area * 4)))
            ))
        }
        for ($mission = 0; $mission -lt $missionTotals[$area]; $mission++) {
            $availability[$globalMission] = $area -lt $areaCount -and $mission -lt $openCount
            $globalMission++
        }
    }
    $availability[0] = $true

    if ((Get-BigEndianInt32 $bytes ($payloadOffset + 4162)) -eq 12345) {
        for ($index = 0; $index -lt 36; $index++) {
            $ranks[$index] = [Math]::Max(0, [Math]::Min(4,
                (Get-BigEndianInt16 $bytes ($payloadOffset + 4166 + ($index * 2)))))
        }
    }
    $gameScreenMode = 0
    if ((Get-BigEndianInt32 $bytes ($payloadOffset + 56)) -eq 1592654) {
        $gameScreenMode = [Math]::Max(0, [Math]::Min(2, [int]$bytes[$payloadOffset + 62]))
    }
    return [pscustomobject]@{
        Availability = $availability
        Ranks = $ranks
        GameScreenMode = $gameScreenMode
    }
}

function Get-BooleanProperty {
    param([object]$Object, [string]$Name, [bool]$Default = $false)
    if ($null -eq $Object) {
        return $Default
    }
    $property = $Object.PSObject.Properties[$Name]
    if ($null -eq $property) {
        return $Default
    }
    return [bool]$property.Value
}

function Get-PropertyValue {
    param([object]$Object, [string]$Name, [object]$Default)
    if ($null -eq $Object) {
        return $Default
    }
    $property = $Object.PSObject.Properties[$Name]
    if ($null -eq $property -or $null -eq $property.Value) {
        return $Default
    }
    return $property.Value
}

function Read-ProfileOptions {
    param([string]$Profile)

    $paths = Get-ProfilePaths $Profile
    $saved = Read-ScratchpadOptions $paths.Scratchpad
    $config = $null
    if (Test-Path -LiteralPath $paths.Config -PathType Leaf) {
        $config = Get-Content -LiteralPath $paths.Config -Raw | ConvertFrom-Json
    }
    $testing = if ($null -ne $config) {
        $property = $config.PSObject.Properties["testing"]
        if ($null -ne $property) { $property.Value } else { $null }
    } else {
        $null
    }
    if ($null -ne $testing -and
        @($testing.missionAvailability).Count -eq 36 -and
        @($testing.missionRanks).Count -eq 36) {
        $saved.Availability = @($testing.missionAvailability | ForEach-Object { [bool]$_ })
        $saved.Ranks = @($testing.missionRanks | ForEach-Object {
            [Math]::Max(0, [Math]::Min(4, [int]$_))
        })
    }
    $saved.Availability[0] = $true
    return [pscustomobject]@{
        Availability = $saved.Availability
        Ranks = $saved.Ranks
        Invincibility = Get-BooleanProperty $testing "invincibility"
        UnlimitedTeng = Get-BooleanProperty $testing "unlimitedTeng"
        UnlimitedAmmo = Get-BooleanProperty $testing "unlimitedAmmo"
        DebugMenu = Get-BooleanProperty $testing "debugMenu"
        DisplayRotation = [string](Get-PropertyValue $testing "displayRotation" "left")
        GameScreenMode = [Math]::Max(0, [Math]::Min(2,
            [int](Get-PropertyValue $testing "gameScreenMode" $saved.GameScreenMode)))
        Config = $config
        Paths = $paths
    }
}

function Write-ProfileOptions {
    param(
        [string]$Profile,
        [bool[]]$Availability,
        [int[]]$Ranks,
        [bool]$Invincibility,
        [bool]$UnlimitedTeng,
        [bool]$UnlimitedAmmo,
        [bool]$DebugMenu,
        [string]$DisplayRotation,
        [int]$GameScreenMode,
        [object]$ExistingConfig
    )

    $paths = Get-ProfilePaths $Profile
    $config = $ExistingConfig
    if ($null -eq $config) {
        $playerId = New-PlayerId
        $config = [pscustomobject]@{
            playerId = $playerId
            displayName = "PLAYER" + $playerId.Substring(6)
            serverBaseUrl = "http://127.0.0.1:8080"
            relayUrl = "ws://127.0.0.1:8080/v1/relay"
            locale = "en-US"
            profile = $Profile
        }
    }
    if ($null -eq $config.PSObject.Properties["profile"]) {
        $config | Add-Member -NotePropertyName "profile" -NotePropertyValue $Profile
    }
    else {
        $config.profile = $Profile
    }
    $testing = [pscustomobject]@{
        missionAvailability = @($Availability)
        missionRanks = @($Ranks)
        invincibility = $Invincibility
        unlimitedTeng = $UnlimitedTeng
        unlimitedAmmo = $UnlimitedAmmo
        debugMenu = $DebugMenu
        displayRotation = $DisplayRotation
        gameScreenMode = $GameScreenMode
    }
    if ($null -eq $config.PSObject.Properties["testing"]) {
        $config | Add-Member -NotePropertyName "testing" -NotePropertyValue $testing
    }
    else {
        $config.testing = $testing
    }

    $configDirectory = Split-Path -Parent $paths.Config
    New-Item -ItemType Directory -Path $configDirectory -Force | Out-Null
    $config | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $paths.Config -Encoding UTF8
    if (Test-Path -LiteralPath $paths.Scratchpad -PathType Leaf) {
        & powershell.exe -NoProfile -ExecutionPolicy Bypass -File $applyScript `
            -Path $paths.Scratchpad -ConfigPath $paths.Config
        if ($LASTEXITCODE -ne 0) {
            throw "Could not update the profile scratchpad."
        }
    }
    return $config
}

$form = New-Object System.Windows.Forms.Form
$form.Text = "Lost Planet SH - Testing Options"
$form.ClientSize = New-Object System.Drawing.Size(700, 825)
$form.MinimumSize = New-Object System.Drawing.Size(650, 650)
$form.StartPosition = "CenterScreen"

$profileLabel = New-Object System.Windows.Forms.Label
$profileLabel.Text = "Profile:"
$profileLabel.Location = New-Object System.Drawing.Point(12, 16)
$profileLabel.AutoSize = $true
$form.Controls.Add($profileLabel)

$profileBox = New-Object System.Windows.Forms.ComboBox
$profileBox.DropDownStyle = "DropDownList"
$profileBox.Location = New-Object System.Drawing.Point(70, 12)
$profileBox.Size = New-Object System.Drawing.Size(180, 24)
$form.Controls.Add($profileBox)

$reloadButton = New-Object System.Windows.Forms.Button
$reloadButton.Text = "Reload"
$reloadButton.Location = New-Object System.Drawing.Point(260, 11)
$reloadButton.Size = New-Object System.Drawing.Size(80, 26)
$form.Controls.Add($reloadButton)

$pathLabel = New-Object System.Windows.Forms.Label
$pathLabel.Location = New-Object System.Drawing.Point(350, 16)
$pathLabel.Size = New-Object System.Drawing.Size(335, 32)
$pathLabel.AutoEllipsis = $true
$form.Controls.Add($pathLabel)

$grid = New-Object System.Windows.Forms.DataGridView
$grid.Location = New-Object System.Drawing.Point(12, 50)
$grid.Size = New-Object System.Drawing.Size(676, 520)
$grid.Anchor = "Top,Bottom,Left,Right"
$grid.AllowUserToAddRows = $false
$grid.AllowUserToDeleteRows = $false
$grid.AllowUserToResizeRows = $false
$grid.RowHeadersVisible = $false
$grid.SelectionMode = "CellSelect"
$grid.MultiSelect = $false
$grid.AutoSizeColumnsMode = "Fill"

$missionColumn = New-Object System.Windows.Forms.DataGridViewTextBoxColumn
$missionColumn.HeaderText = "Mission"
$missionColumn.ReadOnly = $true
$missionColumn.FillWeight = 55
[void]$grid.Columns.Add($missionColumn)
$availabilityColumn = New-Object System.Windows.Forms.DataGridViewCheckBoxColumn
$availabilityColumn.HeaderText = "Available"
$availabilityColumn.FillWeight = 35
[void]$grid.Columns.Add($availabilityColumn)
$rankColumn = New-Object System.Windows.Forms.DataGridViewComboBoxColumn
$rankColumn.HeaderText = "Best Rank"
$rankColumn.FillWeight = 45
[void]$rankColumn.Items.AddRange($rankNames)
[void]$grid.Columns.Add($rankColumn)
$form.Controls.Add($grid)

$buttonY = 580
$unlockAllButton = New-Object System.Windows.Forms.Button
$unlockAllButton.Text = "Unlock All"
$unlockAllButton.Location = New-Object System.Drawing.Point(12, $buttonY)
$unlockAllButton.Size = New-Object System.Drawing.Size(90, 27)
$unlockAllButton.Anchor = "Bottom,Left"
$form.Controls.Add($unlockAllButton)

$minimumButton = New-Object System.Windows.Forms.Button
$minimumButton.Text = "Minimum"
$minimumButton.Location = New-Object System.Drawing.Point(108, $buttonY)
$minimumButton.Size = New-Object System.Drawing.Size(90, 27)
$minimumButton.Anchor = "Bottom,Left"
$form.Controls.Add($minimumButton)

$rankNoneButton = New-Object System.Windows.Forms.Button
$rankNoneButton.Text = "Ranks: None"
$rankNoneButton.Location = New-Object System.Drawing.Point(204, $buttonY)
$rankNoneButton.Size = New-Object System.Drawing.Size(100, 27)
$rankNoneButton.Anchor = "Bottom,Left"
$form.Controls.Add($rankNoneButton)

$rankSButton = New-Object System.Windows.Forms.Button
$rankSButton.Text = "Ranks: S"
$rankSButton.Location = New-Object System.Drawing.Point(310, $buttonY)
$rankSButton.Size = New-Object System.Drawing.Size(90, 27)
$rankSButton.Anchor = "Bottom,Left"
$form.Controls.Add($rankSButton)

$cheatGroup = New-Object System.Windows.Forms.GroupBox
$cheatGroup.Text = "Runtime cheats (applied at next launch)"
$cheatGroup.Location = New-Object System.Drawing.Point(12, 615)
$cheatGroup.Size = New-Object System.Drawing.Size(676, 62)
$cheatGroup.Anchor = "Bottom,Left,Right"
$form.Controls.Add($cheatGroup)

$invincibilityBox = New-Object System.Windows.Forms.CheckBox
$invincibilityBox.Text = "Invincibility"
$invincibilityBox.Location = New-Object System.Drawing.Point(12, 25)
$invincibilityBox.AutoSize = $true
$cheatGroup.Controls.Add($invincibilityBox)

$tengBox = New-Object System.Windows.Forms.CheckBox
$tengBox.Text = "Unlimited T-ENG"
$tengBox.Location = New-Object System.Drawing.Point(160, 25)
$tengBox.AutoSize = $true
$cheatGroup.Controls.Add($tengBox)

$ammoBox = New-Object System.Windows.Forms.CheckBox
$ammoBox.Text = "Unlimited ammo"
$ammoBox.Location = New-Object System.Drawing.Point(330, 25)
$ammoBox.AutoSize = $true
$cheatGroup.Controls.Add($ammoBox)

$debugMenuBox = New-Object System.Windows.Forms.CheckBox
$debugMenuBox.Text = "Start in Debug Menu"
$debugMenuBox.Location = New-Object System.Drawing.Point(485, 25)
$debugMenuBox.AutoSize = $true
$cheatGroup.Controls.Add($debugMenuBox)

$displayGroup = New-Object System.Windows.Forms.GroupBox
$displayGroup.Text = "Display (applied to emulator and saved game options)"
$displayGroup.Location = New-Object System.Drawing.Point(12, 685)
$displayGroup.Size = New-Object System.Drawing.Size(676, 62)
$displayGroup.Anchor = "Bottom,Left,Right"
$form.Controls.Add($displayGroup)

$emulatorViewLabel = New-Object System.Windows.Forms.Label
$emulatorViewLabel.Text = "Emulator view:"
$emulatorViewLabel.Location = New-Object System.Drawing.Point(12, 27)
$emulatorViewLabel.AutoSize = $true
$displayGroup.Controls.Add($emulatorViewLabel)

$displayRotationBox = New-Object System.Windows.Forms.ComboBox
$displayRotationBox.DropDownStyle = "DropDownList"
$displayRotationBox.Location = New-Object System.Drawing.Point(105, 23)
$displayRotationBox.Size = New-Object System.Drawing.Size(130, 24)
[void]$displayRotationBox.Items.AddRange($displayRotationNames)
$displayGroup.Controls.Add($displayRotationBox)

$gameViewLabel = New-Object System.Windows.Forms.Label
$gameViewLabel.Text = "Game layout:"
$gameViewLabel.Location = New-Object System.Drawing.Point(270, 27)
$gameViewLabel.AutoSize = $true
$displayGroup.Controls.Add($gameViewLabel)

$gameScreenModeBox = New-Object System.Windows.Forms.ComboBox
$gameScreenModeBox.DropDownStyle = "DropDownList"
$gameScreenModeBox.Location = New-Object System.Drawing.Point(355, 23)
$gameScreenModeBox.Size = New-Object System.Drawing.Size(145, 24)
[void]$gameScreenModeBox.Items.AddRange($gameScreenModeNames)
$displayGroup.Controls.Add($gameScreenModeBox)

$saveButton = New-Object System.Windows.Forms.Button
$saveButton.Text = "Save"
$saveButton.Location = New-Object System.Drawing.Point(12, 757)
$saveButton.Size = New-Object System.Drawing.Size(100, 30)
$saveButton.Anchor = "Bottom,Left"
$form.Controls.Add($saveButton)

$launchButton = New-Object System.Windows.Forms.Button
$launchButton.Text = "Save && Launch"
$launchButton.Location = New-Object System.Drawing.Point(118, 757)
$launchButton.Size = New-Object System.Drawing.Size(130, 30)
$launchButton.Anchor = "Bottom,Left"
$form.Controls.Add($launchButton)

$statusLabel = New-Object System.Windows.Forms.Label
$statusLabel.Location = New-Object System.Drawing.Point(260, 763)
$statusLabel.Size = New-Object System.Drawing.Size(425, 42)
$statusLabel.Anchor = "Bottom,Left,Right"
$statusLabel.AutoEllipsis = $true
$form.Controls.Add($statusLabel)

$profileNames = New-Object System.Collections.Generic.HashSet[string]([System.StringComparer]::OrdinalIgnoreCase)
[void]$profileNames.Add("Default")
foreach ($directory in @($profilesRoot, $configProfilesRoot)) {
    if (Test-Path -LiteralPath $directory -PathType Container) {
        Get-ChildItem -LiteralPath $directory -Directory | ForEach-Object {
            [void]$profileNames.Add($_.Name)
        }
    }
}
foreach ($name in @($profileNames | Sort-Object)) {
    [void]$profileBox.Items.Add($name)
}
$preferredProfile = if ($profileBox.Items.Contains("Player1")) { "Player1" } else { "Default" }
$profileBox.SelectedItem = $preferredProfile
$script:loadedOptions = $null

$loadProfile = {
    try {
        $profile = [string]$profileBox.SelectedItem
        if ([string]::IsNullOrWhiteSpace($profile)) {
            return
        }
        $options = Read-ProfileOptions $profile
        $script:loadedOptions = $options
        $script:syncingAvailability = $true
        try {
            $grid.Rows.Clear()
            $globalMission = 0
            for ($area = 0; $area -lt $missionTotals.Count; $area++) {
                for ($mission = 0; $mission -lt $missionTotals[$area]; $mission++) {
                    $label = "AREA-{0:00} / MISSION-{1:00}" -f ($area + 1), ($mission + 1)
                    [void]$grid.Rows.Add(
                        $label,
                        [bool]$options.Availability[$globalMission],
                        $rankNames[[int]$options.Ranks[$globalMission]]
                    )
                    $globalMission++
                }
            }
            $grid.Rows[0].Cells[1].ReadOnly = $true
            $grid.Rows[0].Cells[1].Style.BackColor = [System.Drawing.Color]::Gainsboro
            $invincibilityBox.Checked = $options.Invincibility
            $tengBox.Checked = $options.UnlimitedTeng
            $ammoBox.Checked = $options.UnlimitedAmmo
            $debugMenuBox.Checked = $options.DebugMenu
            $rotationIndex = [Array]::IndexOf($displayRotationValues, $options.DisplayRotation)
            $displayRotationBox.SelectedIndex = if ($rotationIndex -ge 0) { $rotationIndex } else { 1 }
            $gameScreenModeBox.SelectedIndex = $options.GameScreenMode
        }
        finally {
            $script:syncingAvailability = $false
        }
        $pathLabel.Text = $options.Paths.Scratchpad
        $statusLabel.Text = "Loaded $profile."
    }
    catch {
        [System.Windows.Forms.MessageBox]::Show($_.Exception.Message, "Load failed",
            "OK", "Error") | Out-Null
    }
}

$saveProfile = {
    $profile = [string]$profileBox.SelectedItem
    $availability = New-Object bool[] 36
    $ranks = New-Object int[] 36
    for ($index = 0; $index -lt 36; $index++) {
        $availability[$index] = [bool]$grid.Rows[$index].Cells[1].Value
        $rankName = [string]$grid.Rows[$index].Cells[2].Value
        $rankValue = [Array]::IndexOf($rankNames, $rankName)
        $ranks[$index] = [Math]::Max(0, $rankValue)
    }
    $availability[0] = $true
    $config = Write-ProfileOptions `
        -Profile $profile `
        -Availability $availability `
        -Ranks $ranks `
        -Invincibility $invincibilityBox.Checked `
        -UnlimitedTeng $tengBox.Checked `
        -UnlimitedAmmo $ammoBox.Checked `
        -DebugMenu $debugMenuBox.Checked `
        -DisplayRotation $displayRotationValues[$displayRotationBox.SelectedIndex] `
        -GameScreenMode $gameScreenModeBox.SelectedIndex `
        -ExistingConfig $script:loadedOptions.Config
    $script:loadedOptions.Config = $config
    $statusLabel.Text = "Saved and applied $profile."
}

$profileBox.Add_SelectedIndexChanged($loadProfile)
$reloadButton.Add_Click($loadProfile)
$grid.Add_CurrentCellDirtyStateChanged({
    if ($grid.IsCurrentCellDirty) {
        $grid.CommitEdit([System.Windows.Forms.DataGridViewDataErrorContexts]::Commit) | Out-Null
    }
})
$grid.Add_CellValueChanged({
    param($sender, $eventArgs)
    if ($script:syncingAvailability -or $eventArgs.ColumnIndex -ne 1 -or $eventArgs.RowIndex -lt 0) {
        return
    }
    $index = $eventArgs.RowIndex
    $checked = [bool]$grid.Rows[$index].Cells[1].Value
    $script:syncingAvailability = $true
    try {
        if ($checked) {
            for ($row = 0; $row -le $index; $row++) {
                $grid.Rows[$row].Cells[1].Value = $true
            }
        }
        else {
            for ($row = [Math]::Max(1, $index); $row -lt 36; $row++) {
                $grid.Rows[$row].Cells[1].Value = $false
            }
            $grid.Rows[0].Cells[1].Value = $true
        }
    }
    finally {
        $script:syncingAvailability = $false
    }
})
$unlockAllButton.Add_Click({
    $script:syncingAvailability = $true
    try {
        for ($row = 0; $row -lt 36; $row++) {
            $grid.Rows[$row].Cells[1].Value = $true
        }
    }
    finally {
        $script:syncingAvailability = $false
    }
})
$minimumButton.Add_Click({
    $script:syncingAvailability = $true
    try {
        for ($row = 0; $row -lt 36; $row++) {
            $grid.Rows[$row].Cells[1].Value = $row -eq 0
        }
    }
    finally {
        $script:syncingAvailability = $false
    }
})
$rankNoneButton.Add_Click({
    for ($row = 0; $row -lt 36; $row++) {
        $grid.Rows[$row].Cells[2].Value = "None"
    }
})
$rankSButton.Add_Click({
    for ($row = 0; $row -lt 36; $row++) {
        $grid.Rows[$row].Cells[2].Value = "S"
    }
})
$saveButton.Add_Click({
    try {
        & $saveProfile
    }
    catch {
        [System.Windows.Forms.MessageBox]::Show($_.Exception.Message, "Save failed",
            "OK", "Error") | Out-Null
    }
})
$launchButton.Add_Click({
    try {
        & $saveProfile
        $profile = [string]$profileBox.SelectedItem
        Start-Process powershell.exe -ArgumentList @(
            "-NoProfile",
            "-ExecutionPolicy", "Bypass",
            "-File", "`"$repackScript`"",
            "-Mode", "opendoja",
            "-Locale", "en-US",
            "-MatchMode", "offline",
            "-Profile", $profile
        )
        $statusLabel.Text = "Launching $profile at 1x with the selected display options."
    }
    catch {
        [System.Windows.Forms.MessageBox]::Show($_.Exception.Message, "Launch failed",
            "OK", "Error") | Out-Null
    }
})

& $loadProfile
if ($Validate) {
    if ($grid.Rows.Count -ne 36 -or $rankColumn.Items.Count -ne 5 -or
        $displayRotationBox.Items.Count -ne 4 -or $gameScreenModeBox.Items.Count -ne 3) {
        throw "Testing-options GUI validation failed."
    }
    Write-Host "Testing-options GUI validation passed."
    return
}
[void]$form.ShowDialog()
