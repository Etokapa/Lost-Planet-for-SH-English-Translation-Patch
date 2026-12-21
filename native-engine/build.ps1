param(
    [ValidatePattern('^[A-Za-z]{2,3}(?:-[A-Za-z0-9]{2,8})*$')][string]$Locale = "en-US",
    [string]$OriginalGame = $env:LPSH_ORIGINAL_GAME,
    [switch]$SkipCompatibilityBuild,
    [switch]$SkipAssets,
    [switch]$Targeted,
    [ValidateSet('solo','coop','versus')][string]$Milestone,
    [ValidateSet('server','launcher','prediction','result-flow','result-controls','recovery-guard','settings','menus','menu-audio','help','history','combat','muzzle','grenade-action','cpu-rival','cpu-motion','cpu-pose','cpu-damage','player-damage','player-blast','suit-recovery','suit-input','suit-cadence','duel-post','duel-score','cyclops-actions','fog','anchor','effects','snow','triggers','soldiers','soldier-motion','soldier-chain','navigation','post-timing','campaign-routes','local-coop','suit-motion','suit-jump','hit-awareness','torso-aim','hud','targeting')][string]$TargetedArea='server'
)
$ErrorActionPreference = "Stop"
if($Milestone){
    if($Targeted -or -not $SkipAssets){throw 'Milestone packaging uses previously staged assets: specify -SkipAssets without -Targeted.'}
    $Targeted=$true
    # The existing launcher target label is shared; the milestone has its own
    # evidence gate and does not run unrelated launcher/coop checks.
    $TargetedArea=switch($Milestone){solo{'campaign-routes'} coop{'local-coop'} versus{'launcher'}}
}
if($Targeted -and -not $SkipAssets){throw 'Targeted packaging requires -SkipAssets; changed assets need normal validation.'}
if($TargetedArea -eq 'local-coop' -and $Milestone -ne 'coop'){throw 'Use -SkipAssets -Milestone coop for local co-op packaging.'}
$engineRoot = $PSScriptRoot
$root = Split-Path -Parent $engineRoot
$toolchain = Join-Path $env:LOCALAPPDATA "LostPlanetSH\build-tools\jdk-25"
$java = Join-Path $toolchain "bin\java.exe"
# Compatibility builds remain independent. The retained switch is accepted for
# existing scripts; a Windows build never repacks the phone client implicitly.
$vswhere = "C:\Program Files (x86)\Microsoft Visual Studio\Installer\vswhere.exe"
$vs = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $vs) { throw "MSVC x64 C++ Build Tools not installed." }
$output = Join-Path $root "Build\Windows\Lost Planet SH Windows"
New-Item -ItemType Directory -Force -Path $output | Out-Null
if (-not $SkipAssets) {
    & (Join-Path $engineRoot 'build-assets.ps1') -Locale $Locale -OriginalGame $OriginalGame -Output (Join-Path $output 'assets')
}
& (Join-Path $engineRoot "build-cpp.cmd") $vs $(if($Targeted){'skip-tests'}else{''})
if ($LASTEXITCODE -ne 0) { throw "Windows C++ build/tests failed." }
if(-not $Targeted){
& (Join-Path $engineRoot 'test-original-logic.ps1') -OriginalGame $OriginalGame
Copy-Item -LiteralPath (Join-Path $engineRoot 'build\original-probe\verification.json') -Destination (Join-Path $output 'original-logic-verification.json') -Force
& (Join-Path $engineRoot 'test-scores.ps1') -OriginalGame $OriginalGame
$referenceCheck=Get-Content -LiteralPath (Join-Path $output 'original-logic-verification.json') -Raw | ConvertFrom-Json
$assetReference=Get-Content -LiteralPath (Join-Path $output 'assets\manifest.json') -Raw | ConvertFrom-Json
if($referenceCheck.originalJarSha256 -ne $assetReference.originalSha256){throw 'Original logic probe and converted assets use different original packages'}
}else{
    @{matchingCurrentBuild=$false;reason="Not rerun: targeted $TargetedArea build; earlier full evidence remains with its original release"} | ConvertTo-Json | Set-Content (Join-Path $output 'original-logic-verification.json') -Encoding utf8
}
& (Join-Path $engineRoot "build\compile_ui.exe") $engineRoot $Locale (Join-Path $output "assets")
if ($LASTEXITCODE -ne 0) { throw "Native UI localization failed." }
if(-not $Targeted){
& (Join-Path $engineRoot 'build\sound_bank_tests.exe') (Join-Path $output 'assets')
if($LASTEXITCODE -ne 0){throw 'Native audio bank references missing converted assets'}
}
& (Join-Path $engineRoot 'build\font_tests.exe') (Join-Path $engineRoot 'vendor/fonts/NotoSansCJKjp-Regular.otf') (Join-Path $output 'assets')
if($LASTEXITCODE -ne 0){throw 'A used game character has no bundled font glyph'}
if(-not $Targeted){& (Join-Path $engineRoot 'test-projectile-reference.ps1') -OriginalGame $OriginalGame; & (Join-Path $engineRoot 'test-auto-aim.ps1') -OriginalGame $OriginalGame; & (Join-Path $engineRoot 'test-weapon-swap.ps1') -OriginalGame $OriginalGame; & (Join-Path $engineRoot 'test-cyclops-shot.ps1') -OriginalGame $OriginalGame; & (Join-Path $engineRoot 'test-enemy-shots.ps1') -OriginalGame $OriginalGame}
if(-not $Targeted -or $TargetedArea -eq 'server'){
& (Join-Path $engineRoot "build-server.ps1") -DirectOnly:$Targeted
& (Join-Path $engineRoot 'build\native_server_tests.exe') (Join-Path $engineRoot 'build\lpsh-server.exe') 27880
if($LASTEXITCODE -ne 0){throw 'Native server management regression failed'}
if($Targeted){& (Join-Path $engineRoot 'test-server-panel.ps1')}
& (Join-Path $engineRoot 'build\menu_navigation_tests.exe')
if($LASTEXITCODE -ne 0){throw 'Profile/menu navigation regression failed'}
& (Join-Path $engineRoot 'test-local-launcher.ps1') -Mode coop -Port 27940
& (Join-Path $engineRoot 'test-local-launcher.ps1') -Mode versus -Port 27942
}elseif($Milestone -eq 'versus'){
    $versusProofPath=Join-Path $engineRoot 'build\local-launcher-tests\versus-rematch-verification.json'
    $proof=Get-Content -LiteralPath $versusProofPath -Raw|ConvertFrom-Json
    if(-not $proof.passed -or $proof.mode -ne 'versus' -or -not $proof.gameplayAcceptance -or -not $proof.rematchAcceptance -or
        -not $proof.realButtonClick -or -not $proof.windowedOnly -or $proof.internetTest -or -not $proof.independentIdentities -or $proof.actualClients -ne 2 -or
        $proof.clients.Count -ne 2 -or -not $proof.clients[0].rematch.hostMenuRematch -or -not $proof.clients[1].rematch.guestMenuOk -or
        $proof.executableSha256 -ne (Get-FileHash (Join-Path $engineRoot 'build\lost-planet-windows.exe')).Hash -or
        $proof.assetManifestSha256 -ne (Get-FileHash (Join-Path $output 'assets\manifest.json')).Hash){
        throw 'Versus milestone requires current two-profile full match and rematch proof'
    }
}elseif($TargetedArea -eq 'launcher'){
    if(-not(Test-Path (Join-Path $engineRoot 'build\lpsh-server.exe'))){throw 'Launcher-only packaging requires the previously built server'}
    $recordedHistories=@()
    foreach($mode in @('coop','versus')){
        $proof=Get-Content (Join-Path $engineRoot "build\local-launcher-tests\$mode-gameplay-verification.json") -Raw | ConvertFrom-Json
        if(-not $proof.passed -or -not $proof.gameplayAcceptance -or $proof.executableSha256 -ne (Get-FileHash (Join-Path $engineRoot 'build\lost-planet-windows.exe')).Hash -or
            $proof.assetManifestSha256 -ne (Get-FileHash (Join-Path $output 'assets\manifest.json')).Hash){throw "Run the current test-local-launcher.ps1 -Mode $mode -Gameplay before launcher-only packaging"}
        $caseRoot=[IO.Path]::GetFullPath((Join-Path $engineRoot $proof.caseDirectory))
        $allowedRoot=[IO.Path]::GetFullPath((Join-Path $engineRoot 'build\local-launcher-tests'))+[IO.Path]::DirectorySeparatorChar
        if(-not $caseRoot.StartsWith($allowedRoot,[StringComparison]::OrdinalIgnoreCase)){throw 'Launcher evidence is outside its generated case directory'}
        foreach($profile in @('Player1','Player2')){$recordedHistories+=Join-Path $caseRoot "$profile\match-history-v1.json"}
    }
    foreach($test in @('menu_navigation_tests.exe','profile_tests.exe','native_session_tests.exe')){
        & (Join-Path $engineRoot ('build\'+$test));if($LASTEXITCODE -ne 0){throw "Launcher regression failed: $test"}
    }
    & (Join-Path $engineRoot 'test-server-panel.ps1')
    & (Join-Path $engineRoot 'test-profiles.ps1')
    $historyCurrent=$false;$historyProofPath=Join-Path $engineRoot 'build\history-tests\verification.json'
    if(Test-Path $historyProofPath){
        $historyProof=Get-Content $historyProofPath -Raw|ConvertFrom-Json
        $expectedHistoryHashes=@($recordedHistories|ForEach-Object {(Get-FileHash $_).Hash})
        $actualHistoryHashes=@($historyProof.recordedResults|ForEach-Object sha256)
        $historyCurrent=$historyProof.executableSha256 -eq (Get-FileHash (Join-Path $engineRoot 'build\lost-planet-windows.exe')).Hash -and
            $historyProof.assetManifestSha256 -eq (Get-FileHash (Join-Path $output 'assets\manifest.json')).Hash -and
            $historyProof.readerSha256 -eq (Get-FileHash (Join-Path $engineRoot 'build\records_tests.exe')).Hash -and
            $actualHistoryHashes.Count -eq 4 -and @(Compare-Object $expectedHistoryHashes $actualHistoryHashes).Count -eq 0
    }
    if(-not $historyCurrent){& (Join-Path $engineRoot 'test-history.ps1') -RecordedHistory $recordedHistories}
}elseif($TargetedArea -eq 'settings'){
    if(-not(Test-Path (Join-Path $engineRoot 'build\lpsh-server.exe'))){throw 'Settings-only packaging requires the previously built server'}
    foreach($item in @(@('profile-tab-tests','independentSettings'),@('server-panel-tests','gameAndManagementClosed'))){
        $proof=Get-Content (Join-Path $engineRoot ('build\'+$item[0]+'\verification.json')) -Raw|ConvertFrom-Json
        if(-not $proof.passed -or -not $proof.($item[1]) -or $proof.executableSha256 -ne (Get-FileHash (Join-Path $engineRoot 'build\lost-planet-windows.exe')).Hash -or
            $proof.assetManifestSha256 -ne (Get-FileHash (Join-Path $output 'assets\manifest.json')).Hash){throw 'Settings packaging requires current profile-tab and actual server-stop evidence'}
        if($item[0] -eq 'server-panel-tests' -and $proof.serverSha256 -ne (Get-FileHash (Join-Path $engineRoot 'build\lpsh-server.exe')).Hash){throw 'Server-stop evidence uses a different server'}
    }
    foreach($test in @('menu_navigation_tests.exe','profile_tests.exe','native_session_tests.exe')){
        & (Join-Path $engineRoot ('build\'+$test));if($LASTEXITCODE -ne 0){throw "Settings regression failed: $test"}
    }
    foreach($mode in @('coop','versus')){
        $path=Join-Path $engineRoot "build\local-launcher-tests\$mode-verification.json";$current=$false
        if(Test-Path $path){$proof=Get-Content $path -Raw|ConvertFrom-Json;$current=$proof.passed -and $proof.executableSha256 -eq (Get-FileHash (Join-Path $engineRoot 'build\lost-planet-windows.exe')).Hash -and $proof.assetManifestSha256 -eq (Get-FileHash (Join-Path $output 'assets\manifest.json')).Hash}
        if(-not $current){& (Join-Path $engineRoot 'test-local-launcher.ps1') -Mode $mode -Port $(if($mode -eq 'coop'){27940}else{27942})}
    }
}elseif($TargetedArea -in @('menus','menu-audio')){
    if(-not(Test-Path (Join-Path $engineRoot 'build\lpsh-server.exe'))){throw 'Menu-only packaging requires the previously built server'}
    $menuTests=if($TargetedArea -eq 'menu-audio'){@('menu_navigation_tests.exe','audio_tests.exe')}else{@('menu_navigation_tests.exe','state_codec_tests.exe','campaign_tests.exe','locale_tests.exe')}
    if($TargetedArea -eq 'menu-audio'){
        & (Join-Path $engineRoot 'build\sound_bank_tests.exe') (Join-Path $output 'assets');if($LASTEXITCODE -ne 0){throw 'Menu sound bank regression failed'}
    }
    foreach($test in $menuTests){
        & (Join-Path $engineRoot ('build\'+$test));if($LASTEXITCODE -ne 0){throw "Menu/dialogue regression failed: $test"}
    }
    $menuCurrent=$false;$menuProof=Join-Path $engineRoot 'build\menu-tests\verification.json'
    if(Test-Path $menuProof){$proof=Get-Content $menuProof -Raw|ConvertFrom-Json
        $menuCurrent=$proof.executableSha256 -eq (Get-FileHash (Join-Path $engineRoot 'build\lost-planet-windows.exe')).Hash -and
            $proof.assetManifestSha256 -eq (Get-FileHash (Join-Path $output 'assets\manifest.json')).Hash -and $proof.cases.Count -eq 3 -and
            @($proof.cases | Where-Object { $_.dialogueFrames -le 0 -or $_.dialogueStages -notcontains 'partial' -or $_.dialogueStages -notcontains 'full' -or $_.menuMusicRoutes -notcontains 0 -or $_.menuMusicRoutes -notcontains 6 -or $_.menuSoundRoutes -notcontains 3 -or $_.menuSoundRoutes -notcontains 5 }).Count -eq 0
    }
    if(-not $menuCurrent){& (Join-Path $engineRoot 'test-menus.ps1')}
}elseif($TargetedArea -eq 'help'){
    if(-not(Test-Path (Join-Path $engineRoot 'build\lpsh-server.exe'))){throw 'Help-only packaging requires the previously built server'}
    & (Join-Path $engineRoot 'build\menu_navigation_tests.exe')
    if($LASTEXITCODE -ne 0){throw 'Menu/reader navigation regression failed'}
    & (Join-Path $engineRoot 'test-help.ps1')
}elseif($TargetedArea -eq 'history'){
    if(-not(Test-Path (Join-Path $engineRoot 'build\lpsh-server.exe'))){throw 'History-only packaging requires the previously built server'}
    & (Join-Path $engineRoot 'build\records_tests.exe')
    if($LASTEXITCODE -ne 0){throw 'History storage/navigation regression failed'}
    & (Join-Path $engineRoot 'test-history.ps1')
}elseif($TargetedArea -eq 'triggers'){
    if(-not(Test-Path (Join-Path $engineRoot 'build\lpsh-server.exe'))){throw 'Trigger-only packaging requires the previously built server'}
    & (Join-Path $engineRoot 'test-enemy-triggers.ps1') -OriginalGame $OriginalGame
    & (Join-Path $engineRoot 'test-vehicle-startup.ps1')
    foreach($test in @('enemy_tests.exe','projectile_tests.exe','campaign_tests.exe','coop_tests.exe','native_session_tests.exe')){
        & (Join-Path $engineRoot ('build\'+$test));if($LASTEXITCODE -ne 0){throw "Enemy trigger regression failed: $test"}
    }
    & (Join-Path $engineRoot 'test-combat.ps1')
}elseif($Milestone -eq 'coop'){
    $executableHash=(Get-FileHash (Join-Path $engineRoot 'build\lost-planet-windows.exe')).Hash
    $assetHash=(Get-FileHash (Join-Path $output 'assets\manifest.json')).Hash
    $gameplay=Get-Content (Join-Path $engineRoot 'build\local-launcher-tests\coop-gameplay-verification.json') -Raw|ConvertFrom-Json
    $failure=Get-Content (Join-Path $engineRoot 'build\network-tests\coop-failure-verification.json') -Raw|ConvertFrom-Json
    foreach($proof in @($gameplay,$failure)){
        if(-not $proof.passed -or $proof.mode -ne 'coop' -or $proof.internetTest -or
            $proof.executableSha256 -ne $executableHash -or $proof.assetManifestSha256 -ne $assetHash){throw 'Co-op milestone requires current loopback evidence'}
    }
    if(-not $gameplay.gameplayAcceptance -or -not $gameplay.realButtonClick -or -not $gameplay.windowedOnly -or $gameplay.actualClients -ne 2 -or
        -not $failure.coopFailureFixture -or -not $failure.historyPersistence -or $failure.reports.Count -ne 2 -or
        @($failure.reports|Where-Object {$_.complete -or -not $_.resultContinued -or -not $_.failureFixture.revivedFullHealth300Teng -or
            -not $_.failureFixture.bothDownFailed -or -not $_.failureFixture.windowed}).Count){throw 'Co-op gameplay, revival or failure continuation proof missing'}
}elseif($TargetedArea -eq 'campaign-routes'){
    $categories=if($Milestone -eq 'solo'){@('route-tests')}else{@('route-tests','coop-route-tests')}
    foreach($category in $categories){
        $proof=Get-Content (Join-Path $engineRoot "build\$category\verification.json") -Raw|ConvertFrom-Json
        if(-not $proof.complete -or $proof.completedRoutes -ne 36 -or $proof.totalRoutes -ne 36 -or $proof.routes.Count -ne 36 -or @($proof.routes.mission|Sort-Object -Unique).Count -ne 36 -or $proof.forcedStateEdits -or
           $proof.coop -ne ($category -eq 'coop-route-tests') -or $proof.executableSha256 -ne (Get-FileHash (Join-Path $engineRoot 'build\lost-planet-windows.exe')).Hash -or
           $proof.testSha256 -ne (Get-FileHash (Join-Path $engineRoot 'build\routes_tests.exe')).Hash -or $proof.assetManifestSha256 -ne (Get-FileHash (Join-Path $output 'assets\manifest.json')).Hash -or
           @($proof.routes|Where-Object {-not $_.completed -or -not $_.recordedInputReplay -or -not $_.checkpointReplayMatches}).Count -ne 0){throw "Campaign route packaging requires current complete evidence for $category"}
    }
    foreach($test in @('state_codec_tests.exe','native_session_tests.exe')){& (Join-Path $engineRoot ('build\'+$test));if($LASTEXITCODE -ne 0){throw "Campaign route compatibility regression failed: $test"}}
    $replay=Get-Content (Join-Path $engineRoot 'build\replay-tests\verification.json') -Raw|ConvertFrom-Json
    if($replay.executableSha256 -ne (Get-FileHash (Join-Path $engineRoot 'build\lost-planet-windows.exe')).Hash -or
       $replay.assetManifestSha256 -ne (Get-FileHash (Join-Path $output 'assets\manifest.json')).Hash -or
       @($replay.reports|Where-Object {$_.mission -eq '4-3' -and $_.passed -and $_.fullSimulationStateMatches -and $_.resultContinued -and $_.capturedResults}).Count -lt 1){throw 'Campaign route packaging requires current windowed escape/result verification'}
    if($Milestone -eq 'solo'){
        foreach($case in @(@('1-1',0),@('1-4',1),@('8-6',2))){
            if(-not @($replay.reports|Where-Object {$_.mission -eq $case[0] -and $_.passed -and $_.fullSimulationStateMatches -and $_.resultContinued -and $_.keyboardResultInput -and $_.menuDestination -eq $case[1] -and -not $_.forcedStateEdits}).Count){
                throw "Missing windowed solo result continuation: $($case[0])"
            }
        }
    }
}elseif($TargetedArea -eq 'post-timing'){
    $proof=Get-Content (Join-Path $engineRoot 'build\post-timing-tests\verification.json') -Raw|ConvertFrom-Json
    if(-not $proof.passed -or $proof.executableSha256 -ne (Get-FileHash (Join-Path $engineRoot 'build\lost-planet-windows.exe')).Hash -or
       $proof.nativeTestSha256 -ne (Get-FileHash (Join-Path $engineRoot 'build\campaign_tests.exe')).Hash -or
       $proof.routeTestSha256 -ne (Get-FileHash (Join-Path $engineRoot 'build\routes_tests.exe')).Hash -or
       $proof.assetManifestSha256 -ne (Get-FileHash (Join-Path $output 'assets\manifest.json')).Hash -or
       $proof.sourceFrames -ne 45 -or $proof.nativeUpdates -ne 135 -or $proof.gameplayCases.Count -ne 2 -or
       @($proof.gameplayCases|Where-Object {-not $_.completed -or $_.posts -ne 3 -or $_.forcedStateEdits -or -not $_.resultContinuation}).Count -ne 0){throw 'Post packaging requires current original-clock and solo/co-op mission evidence'}
    foreach($test in @('state_codec_tests.exe','native_session_tests.exe')){& (Join-Path $engineRoot ('build\'+$test));if($LASTEXITCODE -ne 0){throw "Post clock compatibility regression failed: $test"}}
    $replay=Get-Content (Join-Path $engineRoot 'build\replay-tests\verification.json') -Raw|ConvertFrom-Json
    if($replay.executableSha256 -ne (Get-FileHash (Join-Path $engineRoot 'build\lost-planet-windows.exe')).Hash -or
       $replay.assetManifestSha256 -ne (Get-FileHash (Join-Path $output 'assets\manifest.json')).Hash -or
       @($replay.reports|Where-Object {$_.mission -eq '6-3' -and $_.passed -and $_.fullSimulationStateMatches -and $_.resultContinued -and $_.capturedResults}).Count -lt 1){throw 'Post clock packaging requires current windowed gameplay and captured result/menu continuation'}
}elseif($TargetedArea -eq 'navigation'){
    $proof=Get-Content (Join-Path $engineRoot 'build\route-navigation-tests\verification.json') -Raw|ConvertFrom-Json
    if(-not $proof.passed -or $proof.executableSha256 -ne (Get-FileHash (Join-Path $engineRoot 'build\lost-planet-windows.exe')).Hash -or
       $proof.assetManifestSha256 -ne (Get-FileHash (Join-Path $output 'assets\manifest.json')).Hash -or
       $proof.nativeTestSha256 -ne (Get-FileHash (Join-Path $engineRoot 'build\routes_tests.exe')).Hash -or $proof.cases.Count -ne 2 -or
       @($proof.cases|Where-Object {-not $_.completed -or $_.forcedStateEdits -or -not $_.resultContinuation -or $_.anchorRequests -le 0}).Count -ne 0 -or
       @($proof.cases|Where-Object mode -eq 'solo').Count -ne 1 -or @($proof.cases|Where-Object mode -eq 'coop').Count -ne 1){throw 'Navigation packaging requires current ordinary-input solo/co-op 6-1 evidence'}
    $replay=Get-Content (Join-Path $engineRoot 'build\replay-tests\verification.json') -Raw|ConvertFrom-Json
    if($replay.executableSha256 -ne (Get-FileHash (Join-Path $engineRoot 'build\lost-planet-windows.exe')).Hash -or
       $replay.assetManifestSha256 -ne (Get-FileHash (Join-Path $output 'assets\manifest.json')).Hash -or
       @($replay.reports|Where-Object {$_.mission -eq '6-1' -and $_.passed -and $_.fullSimulationStateMatches -and $_.resultContinued -and $_.capturedResults}).Count -lt 1){throw 'Navigation packaging requires current windowed 6-1 gameplay and captured result/menu continuation'}
}elseif($TargetedArea -eq 'soldier-chain'){
    $current=$false;$path=Join-Path $engineRoot 'build\soldier-chain-tests\verification.json'
    if(Test-Path $path){$proof=Get-Content $path -Raw|ConvertFrom-Json
        $current=$proof.passed -and $proof.executableSha256 -eq (Get-FileHash (Join-Path $engineRoot 'build\lost-planet-windows.exe')).Hash -and
            $proof.assetManifestSha256 -eq (Get-FileHash (Join-Path $output 'assets\manifest.json')).Hash -and
            $proof.nativeTestSha256 -eq (Get-FileHash (Join-Path $engineRoot 'build\soldier_tests.exe')).Hash -and $proof.sourceFrames -eq 720 -and $proof.soldierStates -eq 1920 -and $proof.hitDeathCases -eq 8 -and $proof.fireFrames -eq 640 -and $proof.orderActionFireFrames -eq 720}
    if(-not $current){& (Join-Path $engineRoot 'test-soldier-chains.ps1') -OriginalGame $OriginalGame}
    foreach($test in @('state_codec_tests.exe','native_session_tests.exe')){& (Join-Path $engineRoot ('build\'+$test));if($LASTEXITCODE -ne 0){throw "Soldier chain compatibility regression failed: $test"}}
    $replay=Get-Content (Join-Path $engineRoot 'build\replay-tests\verification.json') -Raw|ConvertFrom-Json
    if($replay.executableSha256 -ne (Get-FileHash (Join-Path $engineRoot 'build\lost-planet-windows.exe')).Hash -or
       $replay.assetManifestSha256 -ne (Get-FileHash (Join-Path $output 'assets\manifest.json')).Hash -or
       @($replay.reports|Where-Object {$_.mission -eq '6-3' -and $_.passed -and $_.fullSimulationStateMatches -and $_.resultContinued}).Count -lt 1){throw 'Soldier chain packaging requires current windowed 6-3 gameplay and result/menu continuation'}
}elseif($TargetedArea -eq 'torso-aim'){
    foreach($test in @('skeleton_tests.exe','profile_tests.exe')){& (Join-Path $engineRoot ('build\'+$test));if($LASTEXITCODE -ne 0){throw "Torso aiming regression failed: $test"}}
    $proof=Get-Content (Join-Path $engineRoot 'build\replay-tests\verification.json') -Raw|ConvertFrom-Json
    if($proof.executableSha256 -ne (Get-FileHash (Join-Path $engineRoot 'build\lost-planet-windows.exe')).Hash -or
       $proof.assetManifestSha256 -ne (Get-FileHash (Join-Path $output 'assets\manifest.json')).Hash -or
       @($proof.reports|Where-Object {$_.passed -and $_.fullSimulationStateMatches -and $_.resultContinued -and $_.npcTorsoAiming -and $_.torsoAimDraws -gt 0 -and $_.capturedTorsoAim}).Count -lt 1){throw 'Torso packaging requires a current windowed replay with actual aiming, unchanged simulation and result/menu continuation'}
}elseif($TargetedArea -eq 'hit-awareness'){
    if(-not(Test-Path (Join-Path $engineRoot 'build\lpsh-server.exe'))){throw 'Hit-awareness packaging requires the previously built server'}
    $current=$false;$path=Join-Path $engineRoot 'build\projectile-reference-tests\verification.json'
    if(Test-Path $path){$proof=Get-Content $path -Raw|ConvertFrom-Json
        $current=$proof.executableSha256 -eq (Get-FileHash (Join-Path $engineRoot 'build\lost-planet-windows.exe')).Hash -and
            $proof.assetManifestSha256 -eq (Get-FileHash (Join-Path $output 'assets\manifest.json')).Hash -and
            $proof.nativeTestSha256 -eq (Get-FileHash (Join-Path $engineRoot 'build\projectile_tests.exe')).Hash -and
            $proof.comparedDefendedHitRequests -eq 27 -and $proof.nativeHostGuestDefendedHitCases -eq 54 -and $proof.nativeDefendedHitAiDispatchCases -eq 36}
    if(-not $current){& (Join-Path $engineRoot 'test-projectile-reference.ps1') -OriginalGame $OriginalGame}
    foreach($test in @('state_codec_tests.exe','native_session_tests.exe')){& (Join-Path $engineRoot ('build\'+$test));if($LASTEXITCODE -ne 0){throw "Hit-awareness compatibility regression failed: $test"}}
}elseif($TargetedArea -in @('suit-motion','suit-jump')){
    if(-not(Test-Path (Join-Path $engineRoot 'build\lpsh-server.exe'))){throw 'Suit-motion packaging requires the previously built server'}
    $current=$false;$path=Join-Path $engineRoot 'build\enemy-shot-tests\verification.json'
    if(Test-Path $path){$proof=Get-Content $path -Raw|ConvertFrom-Json
        $current=$proof.executableSha256 -eq (Get-FileHash (Join-Path $engineRoot 'build\lost-planet-windows.exe')).Hash -and
            $proof.assetManifestSha256 -eq (Get-FileHash (Join-Path $output 'assets\manifest.json')).Hash -and
            $proof.nativeTestSha256 -eq (Get-FileHash (Join-Path $engineRoot 'build\suit_ai_tests.exe')).Hash -and $proof.originalNormalSuitMotionCases -eq 2976 -and $proof.originalSuitJumpCases -eq 2688}
    if(-not $current){& (Join-Path $engineRoot 'test-enemy-shots.ps1') -OriginalGame $OriginalGame}
    foreach($test in @('state_codec_tests.exe','native_session_tests.exe')){& (Join-Path $engineRoot ('build\'+$test));if($LASTEXITCODE -ne 0){throw "Suit compatibility regression failed: $test"}}
    $path=Join-Path $engineRoot 'build\replay-tests\verification.json'
    $mission=if($TargetedArea -eq 'suit-jump'){'8-3'}else{'6-3'}
    if(-not(Test-Path $path)){throw "Run a focused normal-input Mission $mission GPU replay before $TargetedArea packaging"}
    $proof=Get-Content $path -Raw|ConvertFrom-Json
    if($proof.executableSha256 -ne (Get-FileHash (Join-Path $engineRoot 'build\lost-planet-windows.exe')).Hash -or
        $proof.assetManifestSha256 -ne (Get-FileHash (Join-Path $output 'assets\manifest.json')).Hash -or
        @($proof.reports|Where-Object {$_.mission -eq $mission -and $_.passed -and $_.fullSimulationStateMatches -and $_.resultContinued -and
            ($TargetedArea -ne 'suit-jump' -or ($_.newSuitJumpDraws -gt 0 -and $_.capturedSuitJump))}).Count -eq 0){throw "Mission $mission GPU replay does not match the current build/required jump capture"}
}elseif($TargetedArea -eq 'soldier-motion'){
    if(-not(Test-Path (Join-Path $engineRoot 'build\lpsh-server.exe'))){throw 'Soldier-motion packaging requires the previously built server'}
    & (Join-Path $engineRoot 'test-targeting.ps1') -OriginalGame $OriginalGame
    $path=Join-Path $engineRoot 'build\replay-tests\verification.json'
    if(-not(Test-Path $path)){throw 'Run a focused normal-input Mission 1-3 GPU replay before soldier-motion packaging'}
    $proof=Get-Content $path -Raw|ConvertFrom-Json
    if($proof.executableSha256 -ne (Get-FileHash (Join-Path $engineRoot 'build\lost-planet-windows.exe')).Hash -or
        $proof.assetManifestSha256 -ne (Get-FileHash (Join-Path $output 'assets\manifest.json')).Hash -or
        @($proof.reports|Where-Object {$_.mission -eq '1-3' -and $_.passed -and $_.fullSimulationStateMatches -and $_.resultContinued}).Count -eq 0){throw 'Mission 1-3 GPU replay does not match the current build'}
}elseif($TargetedArea -eq 'soldiers'){
    if(-not(Test-Path (Join-Path $engineRoot 'build\lpsh-server.exe'))){throw 'Soldier-only packaging requires the previously built server'}
    & (Join-Path $engineRoot 'test-enemy-shots.ps1') -OriginalGame $OriginalGame
    foreach($test in @('campaign_tests.exe','coop_tests.exe','native_session_tests.exe')){
        & (Join-Path $engineRoot ('build\'+$test));if($LASTEXITCODE -ne 0){throw "Soldier gameplay regression failed: $test"}
    }
    & (Join-Path $engineRoot 'test-combat.ps1')
}elseif($TargetedArea -in @('duel-post','duel-score')){
    if(-not(Test-Path (Join-Path $engineRoot 'build\lpsh-server.exe'))){throw 'Post-only packaging requires the previously built server'}
    $postProof=Get-Content (Join-Path $engineRoot 'build\duel-post-tests\verification.json') -Raw|ConvertFrom-Json
    if(-not $postProof.passed -or $postProof.sourceFrames -ne 195 -or $postProof.actorCases -ne 2 -or $postProof.nativeUpdates -ne 1170 -or $postProof.nativeInterruptionCases -ne 4 -or
        $postProof.coupledRaceScenarios -ne 24 -or $postProof.coupledRaceSourceFrames -ne 2400 -or $postProof.coupledRaceNativeUpdates -ne 7200 -or $postProof.atomicPostRejectionCases -ne 5 -or
        $postProof.sharedHumanScenarios -ne 42 -or $postProof.sharedHumanSourceFrames -ne 4200 -or $postProof.sharedHumanNativeUpdates -ne 12600 -or $postProof.nativeOverlapInterruptionCases -ne 8 -or -not $postProof.campaignReservationRetained -or
        $postProof.executableSha256 -ne (Get-FileHash (Join-Path $engineRoot 'build\lost-planet-windows.exe')).Hash -or
        $postProof.nativeTestSha256 -ne (Get-FileHash (Join-Path $engineRoot 'build\duel_tests.exe')).Hash -or
        $postProof.assetManifestSha256 -ne (Get-FileHash (Join-Path $output 'assets\manifest.json')).Hash){throw 'Human post packaging requires current original comparison'}
    if($TargetedArea -eq 'duel-score'){
        $scoreProof=Get-Content (Join-Path $engineRoot 'build\duel-score-tests\verification.json') -Raw|ConvertFrom-Json
        if(-not $scoreProof.passed -or $scoreProof.originalInstructionFrames -ne 576 -or $scoreProof.actorCases -ne 2 -or $scoreProof.nativeUpdates -ne 3456 -or -not $scoreProof.nativeResultSettlement -or
            $scoreProof.originalRespawnFrames -ne 600 -or $scoreProof.nativeRespawnUpdates -ne 3600 -or -not $scoreProof.respawnResourcePreservation -or
            $scoreProof.nativeGetupInterruptionCases -ne 4 -or $scoreProof.respawnAtomicRejectionCases -ne 3 -or
            $scoreProof.originalScoreAuditClasses -ne 79 -or $scoreProof.originalScoreWrites -ne 15 -or $scoreProof.originalReflectiveFieldWrites -ne 0 -or $scoreProof.scoreWriteOrigins.Count -ne 7 -or
            $scoreProof.originalEnemyCreditCases -ne 24 -or $scoreProof.originalRivalProxyCases -ne 24 -or $scoreProof.nativePlayerDeathScoringCases -ne 8 -or -not $scoreProof.nativeMutualDeathDraw -or
            -not $scoreProof.originalScoreStageOrder -or $scoreProof.comboRaceScenarios -ne 72 -or $scoreProof.comboRaceSourceFrames -ne 432 -or $scoreProof.comboRaceNativeUpdates -ne 5184 -or $scoreProof.nativeCoupledProjectileCases -ne 16 -or $scoreProof.nativeComboInterruptionRejections -ne 2 -or $scoreProof.scoreFrameTransactionMs -ne 100 -or
            $scoreProof.executableSha256 -ne (Get-FileHash (Join-Path $engineRoot 'build\lost-planet-windows.exe')).Hash -or
            $scoreProof.nativeTestSha256 -ne (Get-FileHash (Join-Path $engineRoot 'build\duel_tests.exe')).Hash -or
            $scoreProof.assetManifestSha256 -ne (Get-FileHash (Join-Path $output 'assets\manifest.json')).Hash){throw 'Duel score packaging requires current original instruction comparison'}
    }
    foreach($test in @('duel_tests.exe','state_codec_tests.exe','native_session_tests.exe','effects_tests.exe')){
        & (Join-Path $engineRoot ('build\'+$test));if($LASTEXITCODE -ne 0){throw "Human post integration failed: $test"}
    }
    $localPath=Join-Path $engineRoot 'build\local-launcher-tests\versus-gameplay-verification.json';$current=$false
    if(Test-Path $localPath){$local=Get-Content $localPath -Raw|ConvertFrom-Json
        $current=$local.passed -and $local.gameplayAcceptance -and $local.executableSha256 -eq (Get-FileHash (Join-Path $engineRoot 'build\lost-planet-windows.exe')).Hash -and
            $local.assetManifestSha256 -eq (Get-FileHash (Join-Path $output 'assets\manifest.json')).Hash}
    if(-not $current){& (Join-Path $engineRoot 'test-local-launcher.ps1') -Mode versus -Gameplay -Port 27942}
}elseif($TargetedArea -eq 'cyclops-actions'){
    if(-not(Test-Path (Join-Path $engineRoot 'build\lpsh-server.exe'))){throw 'Cyclops-only packaging requires the previously built server'}
    $terrainProof=Get-Content (Join-Path $engineRoot 'build\cyclops-terrain-tests\verification.json') -Raw|ConvertFrom-Json
    if(-not $terrainProof.passed -or $terrainProof.counts.steps -ne 20 -or $terrainProof.counts.chains -ne 32 -or $terrainProof.counts.callbacks -ne 667 -or
        $terrainProof.counts.wallHits -le 0 -or $terrainProof.counts.floorSnaps -le 0 -or $terrainProof.counts.boundaryRejections -le 0 -or -not $terrainProof.counts.partialStepCheckpoints -or
        $terrainProof.counts.recoveryCycles -ne 6 -or $terrainProof.counts.recoveryCallbacks -ne 1450 -or $terrainProof.counts.recoveryNativeUpdates -ne 4350 -or -not $terrainProof.counts.atomicSharedPositionRejection -or
        $terrainProof.counts.autonomousCallbacks -ne 1760 -or $terrainProof.counts.autonomousNativeUpdates -ne 5280 -or $terrainProof.counts.ownershipChanges -ne 12 -or $terrainProof.counts.targetPolicyCases -ne 6 -or $terrainProof.counts.postEligibilityCases -ne 360 -or $terrainProof.counts.autonomousActions.Count -ne 9 -or $terrainProof.counts.autonomousActions -notcontains 1208 -or -not $terrainProof.counts.guardianArmyAudited -or
        $terrainProof.executableSha256 -ne (Get-FileHash (Join-Path $engineRoot 'build\lost-planet-windows.exe')).Hash -or
        $terrainProof.nativeTestSha256 -ne (Get-FileHash (Join-Path $engineRoot 'build\cyclops_tests.exe')).Hash -or
        $terrainProof.assetManifestSha256 -ne (Get-FileHash (Join-Path $output 'assets\manifest.json')).Hash){throw 'Cyclops packaging requires current original terrain, recovery and autonomous chooser/dispatch comparison'}
    $actionProof=Get-Content (Join-Path $engineRoot 'build\cyclops-action-tests\verification.json') -Raw|ConvertFrom-Json
    if(-not $actionProof.passed -or $actionProof.originalActionCases -ne 336 -or $actionProof.originalPerceptionCases -ne 200 -or
        $actionProof.executableSha256 -ne (Get-FileHash (Join-Path $engineRoot 'build\lost-planet-windows.exe')).Hash -or
        $actionProof.nativeTestSha256 -ne (Get-FileHash (Join-Path $engineRoot 'build\cyclops_tests.exe')).Hash -or
        $actionProof.assetManifestSha256 -ne (Get-FileHash (Join-Path $output 'assets\manifest.json')).Hash){throw 'Cyclops packaging requires current original action/perception comparison'}
    $shotProof=Get-Content (Join-Path $engineRoot 'build\cyclops-shot-tests\verification.json') -Raw|ConvertFrom-Json
    if($shotProof.originalAimCases -ne 36 -or $shotProof.originalDownEffectCases -ne 60 -or
        $shotProof.executableSha256 -ne (Get-FileHash (Join-Path $engineRoot 'build\lost-planet-windows.exe')).Hash -or
        $shotProof.nativeTestSha256 -ne (Get-FileHash (Join-Path $engineRoot 'build\cyclops_tests.exe')).Hash -or
        $shotProof.assetManifestSha256 -ne (Get-FileHash (Join-Path $output 'assets\manifest.json')).Hash){throw 'Cyclops packaging requires current shot/down-effect comparison'}
    foreach($test in @('cyclops_tests.exe','duel_tests.exe','state_codec_tests.exe','native_session_tests.exe','effects_tests.exe')){
        & (Join-Path $engineRoot ('build\'+$test));if($LASTEXITCODE -ne 0){throw "Cyclops integration failed: $test"}
    }
    $trainingPath=Join-Path $engineRoot 'build\training-tests\verification.json';$current=$false
    if(Test-Path $trainingPath){$training=Get-Content $trainingPath -Raw|ConvertFrom-Json
        $current=$training.executableSha256 -eq (Get-FileHash (Join-Path $engineRoot 'build\lost-planet-windows.exe')).Hash -and
            $training.assetManifestSha256 -eq (Get-FileHash (Join-Path $output 'assets\manifest.json')).Hash -and
            @($training.cases|Where-Object {$_.fps -eq '60' -and $_.resultContinued -and $_.cyclopsActions.Count -gt 0}).Count -gt 0}
    if(-not $current){& (Join-Path $engineRoot 'test-training.ps1') -Rates 60}
}elseif($TargetedArea -eq 'player-blast'){
    $proof=Get-Content (Join-Path $engineRoot 'build\player-blast-tests\verification.json') -Raw|ConvertFrom-Json
    if(-not $proof.passed -or $proof.originalPlayerBlastCases -ne 8064 -or $proof.nativeContexts -ne 32256 -or $proof.mountedOwnerWallImpactCases -ne 4 -or
        $proof.executableSha256 -ne (Get-FileHash (Join-Path $engineRoot 'build\lost-planet-windows.exe')).Hash -or
        $proof.nativeTestSha256 -ne (Get-FileHash (Join-Path $engineRoot 'build\projectile_tests.exe')).Hash -or
        $proof.grenadeTestSha256 -ne (Get-FileHash (Join-Path $engineRoot 'build\grenade_tests.exe')).Hash -or
        $proof.assetManifestSha256 -ne (Get-FileHash (Join-Path $output 'assets\manifest.json')).Hash -or
        -not $proof.grenadeRoute.passed -or $proof.grenadeRoute.forcedStateEdits -or -not $proof.grenadeRoute.recordedInputReplay -or -not $proof.grenadeRoute.checkpointReplayMatches){throw 'Player-blast packaging requires current original/source and ordinary grenade-route verification'}
    foreach($test in @('player_state_tests.exe','vehicle_tests.exe','coop_tests.exe','state_codec_tests.exe','native_session_tests.exe')){
        & (Join-Path $engineRoot ('build\'+$test));if($LASTEXITCODE -ne 0){throw "Player-blast integration failed: $test"}
    }
    $combat=Get-Content (Join-Path $engineRoot 'build\combat-tests\verification.json') -Raw|ConvertFrom-Json
    if($combat.executableSha256 -ne $proof.executableSha256 -or $combat.assetManifestSha256 -ne $proof.assetManifestSha256 -or
        -not $combat.report.passed -or $combat.report.forcedStateEdits -or $combat.report.muzzleDraws -le 0 -or $combat.report.muzzleAtlasErrors -ne 0 -or -not $combat.report.capturedMuzzle){throw 'Player-blast packaging requires current windowed combat/muzzle verification'}
}elseif($TargetedArea -eq 'recovery-guard'){
    foreach($test in @('native_session_tests.exe','coop_tests.exe','menu_navigation_tests.exe')){
        & (Join-Path $engineRoot ('build\'+$test));if($LASTEXITCODE -ne 0){throw "Retained-session integration failed: $test"}
    }
    $stateOutput=@(& (Join-Path $engineRoot 'build\state_codec_tests.exe') (Join-Path $output 'assets'))
    if($LASTEXITCODE -ne 0){throw 'Recovery state/fingerprint check failed'}
    $line=$stateOutput|Where-Object {$_ -match '^Gameplay fingerprint: ([0-9a-f]{64})$'}|Select-Object -First 1
    if(-not $line -or $line -notmatch '^Gameplay fingerprint: ([0-9a-f]{64})$'){throw 'Missing recovery gameplay fingerprint'}
    $recoveryGameplay=$Matches[1];$digest=(Get-FileHash (Join-Path $engineRoot 'build\lost-planet-windows.exe')).Hash;$selectedRecovery=$null
    foreach($case in (Get-ChildItem (Join-Path $engineRoot 'build\network-tests') -Directory|Sort-Object LastWriteTime -Descending)){
        $proofPath=Join-Path $case.FullName 'verification.json';if(-not(Test-Path $proofPath)){continue}
        $proof=Get-Content $proofPath -Raw|ConvertFrom-Json
        if($proof.mode -ne 'coop' -or -not $proof.reconnectTest -or $proof.reports.Count -ne 2 -or $proof.addedRttMs -ne 100 -or $proof.oneWayJitterMs -ne 20 -or -not $proof.historyPersistence -or -not $proof.singlePlayerRankingsPreserved){continue}
        if(@($proof.reports|Where-Object {$_.engineSha256 -ne $digest -or $_.gameplaySha256 -ne $recoveryGameplay -or -not $_.complete -or -not $_.resultContinued -or -not $_.reconnectVerified -or -not $_.disconnectedUiRequestsChecked -or $_.disconnectedReadOnlyFrames -lt 2}).Count){continue}
        $selectedRecovery=$proof;break
    }
    if(-not $selectedRecovery){throw 'Run the current 100-ms/20-ms two-client co-op reconnect check before packaging'}
    $guardDir=Join-Path $engineRoot 'build\recovery-guard-tests';New-Item -ItemType Directory -Force -Path $guardDir|Out-Null
    [ordered]@{passed=$true;executableSha256=$digest;assetManifestSha256=(Get-FileHash (Join-Path $output 'assets\manifest.json')).Hash;
        nativeTestSha256=(Get-FileHash (Join-Path $engineRoot 'build\native_session_tests.exe')).Hash;
        gameplaySha256=$recoveryGameplay;network=$selectedRecovery;windowedOnly=$true;internetTest=$false;
        scope='Offline/live/disconnected/loading authority gates; ten supplied campaign-phase/role frozen-state checks and explicit protocol abandonment. Actual two-client co-op TCP cut/reconnect at 100-ms added RTT/20-ms jitter, blocked restart/rehost UI requests and per-frame retained-world equality, followed by guest-only completion and result continuation.';
        exclusions='Not all mission/death/result-time disconnects, actual disconnected-button click, application restart recovery or Internet acceptance.';
        testedUtc=[DateTime]::UtcNow.ToString('O')}|ConvertTo-Json -Depth 16|Set-Content (Join-Path $guardDir 'verification.json') -Encoding utf8
}elseif($TargetedArea -eq 'result-controls'){
    $resultControls=@();$digest=(Get-FileHash (Join-Path $engineRoot 'build\lost-planet-windows.exe')).Hash
    foreach($action in @('confirm','retry','next')){
        $check=Get-Content (Join-Path $engineRoot "build\replay-tests\result-action-$action-verification.json") -Raw|ConvertFrom-Json
        if($check.executableSha256 -ne $digest -or $check.assetManifestSha256 -ne (Get-FileHash (Join-Path $output 'assets\manifest.json')).Hash -or
            @($check.reports|Where-Object {$_.passed -and $_.fullSimulationStateMatches -and $_.resultContinued -and $_.keyboardResultInput -and $_.resultAction -eq $action -and -not $_.forcedStateEdits}).Count -lt 1){throw "Missing current real result-key check: $action"}
        $resultControls+=$check
    }
    foreach($test in @('menu_navigation_tests.exe','virtual_input_tests.exe','coop_tests.exe','state_codec_tests.exe','native_session_tests.exe')){
        & (Join-Path $engineRoot ('build\'+$test));if($LASTEXITCODE -ne 0){throw "Result-input integration failed: $test"}
    }
    & (Join-Path $engineRoot 'test-local-launcher.ps1') -Mode coop -Gameplay -Port 27940
    $controlsDir=Join-Path $engineRoot 'build\result-controls-tests';New-Item -ItemType Directory -Force -Path $controlsDir|Out-Null
    [ordered]@{passed=$true;executableSha256=$digest;assetManifestSha256=$resultControls[0].assetManifestSha256;
        navigationTestSha256=(Get-FileHash (Join-Path $engineRoot 'build\menu_navigation_tests.exe')).Hash;
        sdlTestSha256=(Get-FileHash (Join-Path $engineRoot 'build\virtual_input_tests.exe')).Hash;renderedChecks=$resultControls;
        windowedOnly=$true;physicalControllerAcceptance=$false;internetTest=$false;
        scope='Pure navigation/guest-authority gates, mapped SDL virtual-device D-pad/Start/Select, actual rendered OK/Retry/Continue from recorded gameplay using SDL keyboard events, plus actual launcher two-client co-op result continuation. Not all mission/rematch/disconnect or physical BT/USB acceptance.';
        testedUtc=[DateTime]::UtcNow.ToString('O')}|ConvertTo-Json -Depth 16|Set-Content (Join-Path $controlsDir 'verification.json') -Encoding utf8
}elseif($TargetedArea -eq 'result-flow'){
    $advance=Get-Content (Join-Path $engineRoot 'build\original-probe\verification.json') -Raw|ConvertFrom-Json
    if($advance.comparedMissionAdvances -ne 36 -or $advance.resultsTestSha256 -ne (Get-FileHash (Join-Path $engineRoot 'build\results_tests.exe')).Hash -or
        $advance.originalJarSha256 -ne (Get-FileHash (Join-Path $OriginalGame 'bin\Lost_Planet.jar')).Hash){throw 'Result packaging requires current original mission-advance comparison'}
    $replay=Get-Content (Join-Path $engineRoot 'build\replay-tests\verification.json') -Raw|ConvertFrom-Json
    if($replay.executableSha256 -ne (Get-FileHash (Join-Path $engineRoot 'build\lost-planet-windows.exe')).Hash -or
        $replay.assetManifestSha256 -ne (Get-FileHash (Join-Path $output 'assets\manifest.json')).Hash){throw 'Result routing requires current recorded-input windowed replay'}
    foreach($case in @(@('1-1',0),@('1-4',1),@('8-6',2))){
        if(@($replay.reports|Where-Object {$_.mission -eq $case[0] -and $_.passed -and $_.fullSimulationStateMatches -and $_.resultContinued -and $_.menuDestination -eq $case[1] -and -not $_.forcedStateEdits}).Count -lt 1){throw "Missing actual briefing/area/title result route: $($case[0])"}
    }
    foreach($test in @('results_tests.exe','menu_navigation_tests.exe','coop_tests.exe','state_codec_tests.exe','native_session_tests.exe')){
        & (Join-Path $engineRoot ('build\'+$test));if($LASTEXITCODE -ne 0){throw "Result-flow integration failed: $test"}
    }
    $flowDir=Join-Path $engineRoot 'build\result-flow-tests';New-Item -ItemType Directory -Force -Path $flowDir|Out-Null
    [ordered]@{passed=$true;executableSha256=$replay.executableSha256;assetManifestSha256=$replay.assetManifestSha256;
        nativeTestSha256=$advance.resultsTestSha256;navigationTestSha256=(Get-FileHash (Join-Path $engineRoot 'build\menu_navigation_tests.exe')).Hash;
        originalJarSha256=$advance.originalJarSha256;originalTraceSha256=$advance.traceSha256;originalMissionAdvances=36;nativeSuccessFailureRoutes=72;
        renderedRoutes=$replay.reports;windowedOnly=$true;fullCampaignAcceptance=$false;
        scope='Original SetNextMission selection/destination, all native success/failure navigation routes and ordinary-input GPU replays of mission 1-1, chapter 1 end and campaign final mission through result confirmation. No original GPU/cutscene parity or all mission/online acceptance.';
        testedUtc=[DateTime]::UtcNow.ToString('O')}|ConvertTo-Json -Depth 12|Set-Content (Join-Path $flowDir 'verification.json') -Encoding utf8
}elseif($TargetedArea -eq 'prediction'){
    foreach($test in @('prediction_tests.exe','traversal_tests.exe','vehicle_tests.exe','coop_tests.exe','state_codec_tests.exe','native_session_tests.exe')){
        & (Join-Path $engineRoot ('build\'+$test));if($LASTEXITCODE -ne 0){throw "Prediction integration failed: $test"}
    }
    & (Join-Path $engineRoot 'test-anchor-boundary.ps1') -OriginalGame $OriginalGame
    & (Join-Path $engineRoot 'test-combat.ps1') -CheckMuzzle
    & (Join-Path $engineRoot 'test-local-launcher.ps1') -Mode coop -Gameplay -Port 27940
    $predictionDir=Join-Path $engineRoot 'build\prediction-tests';New-Item -ItemType Directory -Force -Path $predictionDir|Out-Null
    [ordered]@{passed=$true;executableSha256=(Get-FileHash (Join-Path $engineRoot 'build\lost-planet-windows.exe')).Hash;
        nativeTestSha256=(Get-FileHash (Join-Path $engineRoot 'build\prediction_tests.exe')).Hash;
        assetManifestSha256=(Get-FileHash (Join-Path $output 'assets\manifest.json')).Hash;
        movementUpdates=2160;actorContexts=2;boundaryLayouts=6;explorationModes=2;simulatedRttMs=@(50,100,200);
        windowedOnly=$true;internetTest=$false;
        scope='Shared host/guest view, idle/walk clocks and original last-record boundary contract. Native supplied flat-floor movement/turn/camera schedules, movement-only authority isolation, simulated latency/jitter guest kill and reconciliation, plus actual launcher two-profile co-op completion/result continuation and live gun-muzzle atlas.';
        exclusions='Not all terrain/action-state prediction, rematch, death/revival/failure chains, all mission acceptance or Internet play. Original boundary predicate is covered separately; native prediction is compared to native authority, not represented as original full-player parity.';
        testedUtc=[DateTime]::UtcNow.ToString('O')}|ConvertTo-Json -Depth 5|Set-Content (Join-Path $predictionDir 'verification.json') -Encoding utf8
}elseif($TargetedArea -in @('player-damage','suit-recovery','suit-input','suit-cadence')){
    if($TargetedArea -eq 'suit-cadence'){
        $cadence=Get-Content (Join-Path $engineRoot 'build\suit-cadence-tests\verification.json') -Raw|ConvertFrom-Json
        if(-not $cadence.passed -or $cadence.originalCallbacks -ne 600 -or $cadence.sequences -ne 10 -or $cadence.nativeActorContexts -ne 2 -or $cadence.partialCheckpoints -ne 3600 -or
            $cadence.executableSha256 -ne (Get-FileHash (Join-Path $engineRoot 'build\lost-planet-windows.exe')).Hash -or
            $cadence.nativeTestSha256 -ne (Get-FileHash (Join-Path $engineRoot 'build\vehicle_tests.exe')).Hash -or
            $cadence.assetManifestSha256 -ne (Get-FileHash (Join-Path $output 'assets\manifest.json')).Hash){throw 'Suit packaging requires current original action/arm cadence verification'}
    }
    if($TargetedArea -in @('suit-input','suit-cadence')){
        $inputProof=Get-Content (Join-Path $engineRoot 'build\suit-input-tests\verification.json') -Raw|ConvertFrom-Json
        if(-not $inputProof.passed -or $inputProof.originalCases -ne 416 -or $inputProof.nativeContexts -ne 1664 -or $inputProof.nativeEdgeCases -ne 12 -or
            $inputProof.executableSha256 -ne (Get-FileHash (Join-Path $engineRoot 'build\lost-planet-windows.exe')).Hash -or
            $inputProof.nativeTestSha256 -ne (Get-FileHash (Join-Path $engineRoot 'build\vehicle_tests.exe')).Hash -or
            $inputProof.assetManifestSha256 -ne (Get-FileHash (Join-Path $output 'assets\manifest.json')).Hash){throw 'Suit packaging requires current original transfer/input verification'}
    }
    if($TargetedArea -in @('suit-recovery','suit-input','suit-cadence')){
        $recovery=Get-Content (Join-Path $engineRoot 'build\suit-recovery-tests\verification.json') -Raw|ConvertFrom-Json
        if(-not $recovery.passed -or $recovery.originalCallbacks -ne 1344 -or $recovery.originalScenarios -ne 48 -or $recovery.nativeActorContexts -ne 2 -or
            $recovery.partialCheckpoints -ne 8064 -or $recovery.livingPilotFallCases -ne 4 -or
            $recovery.executableSha256 -ne (Get-FileHash (Join-Path $engineRoot 'build\lost-planet-windows.exe')).Hash -or
            $recovery.nativeTestSha256 -ne (Get-FileHash (Join-Path $engineRoot 'build\vehicle_tests.exe')).Hash -or
            $recovery.assetManifestSha256 -ne (Get-FileHash (Join-Path $output 'assets\manifest.json')).Hash){throw 'Suit packaging requires current original ejection/recovery verification'}
    }
    if(-not(Test-Path (Join-Path $engineRoot 'build\lpsh-server.exe'))){throw 'Player-damage packaging requires the previously built server'}
    $proof=Get-Content (Join-Path $engineRoot 'build\player-damage-tests\verification.json') -Raw|ConvertFrom-Json
    if(-not $proof.passed -or $proof.originalHurtCallbacks -ne 216 -or $proof.originalContactCases -ne 144 -or $proof.originalSuitContactCases -ne 720 -or
        $proof.immutableContactVectorClasses -ne 79 -or $proof.nativeActorContexts -ne 2 -or $proof.partialCheckpoints -ne 1296 -or $proof.getupDirectHitCases -ne 2 -or $proof.mantisLiveContactCases -ne 8 -or
        $proof.executableSha256 -ne (Get-FileHash (Join-Path $engineRoot 'build\lost-planet-windows.exe')).Hash -or
        $proof.nativeTestSha256 -ne (Get-FileHash (Join-Path $engineRoot 'build\player_state_tests.exe')).Hash -or
        $proof.assetManifestSha256 -ne (Get-FileHash (Join-Path $output 'assets\manifest.json')).Hash){throw 'Player-damage packaging requires current original hurt/contact verification'}
    foreach($test in @('spider_tests.exe','mantis_tests.exe','worm_tests.exe','enemy_tests.exe','vehicle_tests.exe','duel_tests.exe','effects_tests.exe','coop_tests.exe','state_codec_tests.exe','native_session_tests.exe')){
        & (Join-Path $engineRoot ('build\'+$test));if($LASTEXITCODE -ne 0){throw "Player-contact integration failed: $test"}
    }
    $combat=Get-Content (Join-Path $engineRoot 'build\combat-tests\verification.json') -Raw|ConvertFrom-Json
    if($combat.executableSha256 -ne (Get-FileHash (Join-Path $engineRoot 'build\lost-planet-windows.exe')).Hash -or
        $combat.assetManifestSha256 -ne (Get-FileHash (Join-Path $output 'assets\manifest.json')).Hash -or
        -not $combat.report.passed -or $combat.report.forcedStateEdits -or $combat.report.muzzleDraws -le 0 -or $combat.report.muzzleAtlasErrors -ne 0 -or -not $combat.report.capturedMuzzle){throw 'Player-damage packaging requires current combat and muzzle capture'}
}elseif($TargetedArea -eq 'cpu-damage'){
    if(-not(Test-Path (Join-Path $engineRoot 'build\lpsh-server.exe'))){throw 'CPU-only packaging requires the previously built server'}
    $proof=Get-Content (Join-Path $engineRoot 'build\cpu-damage-tests\verification.json') -Raw|ConvertFrom-Json
    if(-not $proof.passed -or $proof.originalCpuCases -ne 24 -or $proof.originalSpiderControls -ne 4 -or -not $proof.humanDamageIsolation -or
        $proof.executableSha256 -ne (Get-FileHash (Join-Path $engineRoot 'build\lost-planet-windows.exe')).Hash -or
        $proof.nativeTestSha256 -ne (Get-FileHash (Join-Path $engineRoot 'build\cpu_rival_tests.exe')).Hash -or
        $proof.assetManifestSha256 -ne (Get-FileHash (Join-Path $output 'assets\manifest.json')).Hash){throw 'CPU damage packaging requires current original boundary comparison'}
    foreach($test in @('grenade_tests.exe','duel_tests.exe','effects_tests.exe','state_codec_tests.exe','native_session_tests.exe')){
        & (Join-Path $engineRoot ('build\'+$test));if($LASTEXITCODE -ne 0){throw "CPU damage integration failed: $test"}
    }
    $training=Get-Content (Join-Path $engineRoot 'build\training-tests\verification.json') -Raw|ConvertFrom-Json
    if($training.executableSha256 -ne (Get-FileHash (Join-Path $engineRoot 'build\lost-planet-windows.exe')).Hash -or
        $training.assetManifestSha256 -ne (Get-FileHash (Join-Path $output 'assets\manifest.json')).Hash -or
        @($training.cases|Where-Object {$_.fps -eq '60' -and $_.cpuGrenades -gt 0 -and $_.resultContinued}).Count -eq 0){throw 'CPU damage packaging requires current full windowed Training result continuation'}
    $combat=Get-Content (Join-Path $engineRoot 'build\combat-tests\verification.json') -Raw|ConvertFrom-Json
    if($combat.executableSha256 -ne (Get-FileHash (Join-Path $engineRoot 'build\lost-planet-windows.exe')).Hash -or
        $combat.assetManifestSha256 -ne (Get-FileHash (Join-Path $output 'assets\manifest.json')).Hash -or
        -not $combat.report.passed -or $combat.report.forcedStateEdits -or $combat.report.muzzleDraws -le 0 -or
        $combat.report.muzzleAtlasErrors -ne 0 -or -not $combat.report.capturedMuzzle){throw 'CPU damage packaging requires current ordinary combat and muzzle capture'}
}elseif($TargetedArea -in @('cpu-rival','cpu-motion','cpu-pose')){
    if(-not(Test-Path (Join-Path $engineRoot 'build\lpsh-server.exe'))){throw 'CPU-only packaging requires the previously built server'}
    if($TargetedArea -in @('cpu-motion','cpu-pose')){
        $motionProof=Get-Content (Join-Path $engineRoot 'build\cpu-motion-tests\verification.json') -Raw|ConvertFrom-Json
        if(-not $motionProof.passed -or $motionProof.originalCollisionCases -ne 360 -or $motionProof.originalActionCases -ne 180 -or $motionProof.nativeUpdates -ne 540 -or $motionProof.persistentPostNativeTicks -ne 12 -or
            $motionProof.executableSha256 -ne (Get-FileHash (Join-Path $engineRoot 'build\lost-planet-windows.exe')).Hash -or
            $motionProof.nativeTestSha256 -ne (Get-FileHash (Join-Path $engineRoot 'build\cpu_rival_tests.exe')).Hash -or
            $motionProof.assetManifestSha256 -ne (Get-FileHash (Join-Path $output 'assets\manifest.json')).Hash){throw 'CPU motion packaging requires current original collision/action comparison'}
    }
    if($TargetedArea -eq 'cpu-pose'){
        $poseProof=Get-Content (Join-Path $engineRoot 'build\cpu-pose-tests\verification.json') -Raw|ConvertFrom-Json
        if(-not $poseProof.passed -or $poseProof.originalPoseCases -ne 1080 -or $poseProof.originalUpperCases -ne 135 -or -not $poseProof.nativeInterpolationAndSeparation -or $motionProof.livePoseStates -ne 180 -or
            $poseProof.executableSha256 -ne (Get-FileHash (Join-Path $engineRoot 'build\lost-planet-windows.exe')).Hash -or
            $poseProof.nativeTestSha256 -ne (Get-FileHash (Join-Path $engineRoot 'build\cpu_rival_tests.exe')).Hash -or
            $poseProof.assetManifestSha256 -ne (Get-FileHash (Join-Path $output 'assets\manifest.json')).Hash){throw 'CPU pose packaging requires current selector and live pose comparisons'}
    }
    $current=$false;$proofPath=Join-Path $engineRoot 'build\cpu-rival-tests\verification.json'
    if(Test-Path $proofPath){$proof=Get-Content $proofPath -Raw|ConvertFrom-Json
        $current=$proof.passed -and $proof.originalDecisionCases -eq 3200 -and $proof.nativeLiveTicks -eq 1800 -and $proof.postReturnFrames -eq 204 -and $proof.postReturnNativeUpdates -eq 612 -and $proof.pendingRiseNativeTicks -eq 183 -and
            $proof.executableSha256 -eq (Get-FileHash (Join-Path $engineRoot 'build\lost-planet-windows.exe')).Hash -and
            $proof.nativeTestSha256 -eq (Get-FileHash (Join-Path $engineRoot 'build\cpu_rival_tests.exe')).Hash -and
            $proof.assetManifestSha256 -eq (Get-FileHash (Join-Path $output 'assets\manifest.json')).Hash
    }
    if(-not $current){& (Join-Path $engineRoot 'test-cpu-rival.ps1') -OriginalGame $OriginalGame}
    foreach($test in @('grenade_tests.exe','duel_tests.exe','effects_tests.exe','state_codec_tests.exe','native_session_tests.exe')){
        & (Join-Path $engineRoot ('build\'+$test));if($LASTEXITCODE -ne 0){throw "CPU action integration failed: $test"}
    }
    $current=$false;$trainingPath=Join-Path $engineRoot 'build\training-tests\verification.json'
    if(Test-Path $trainingPath){$training=Get-Content $trainingPath -Raw|ConvertFrom-Json
        $current=$training.executableSha256 -eq (Get-FileHash (Join-Path $engineRoot 'build\lost-planet-windows.exe')).Hash -and
            $training.assetManifestSha256 -eq (Get-FileHash (Join-Path $output 'assets\manifest.json')).Hash -and
            @($training.cases|Where-Object {$_.fps -eq '60' -and $_.cpuGrenades -gt 0 -and $_.resultContinued -and ($TargetedArea -ne 'cpu-pose' -or ($_.cpuPoseDraws -gt 0 -and $_.cpuSplitYawDraws -gt 0))}).Count -gt 0
    }
    if(-not $current){& (Join-Path $engineRoot 'test-training.ps1') -Rates 60}
}elseif($TargetedArea -eq 'muzzle'){
    if(-not(Test-Path (Join-Path $engineRoot 'build\lpsh-server.exe'))){throw 'Muzzle-only packaging requires the previously built server'}
    & (Join-Path $engineRoot 'build\effects_tests.exe');if($LASTEXITCODE -ne 0){throw 'Muzzle atlas mapping regression failed'}
    $current=$false;$proofPath=Join-Path $engineRoot 'build\combat-tests\verification.json'
    if(Test-Path $proofPath){$proof=Get-Content $proofPath -Raw|ConvertFrom-Json
        $current=$proof.executableSha256 -eq (Get-FileHash (Join-Path $engineRoot 'build\lost-planet-windows.exe')).Hash -and
            $proof.assetManifestSha256 -eq (Get-FileHash (Join-Path $output 'assets\manifest.json')).Hash -and
            $proof.report.passed -and -not $proof.report.forcedStateEdits -and $proof.report.muzzleDraws -gt 0 -and
            $proof.report.muzzleAtlasErrors -eq 0 -and $proof.report.capturedMuzzle
    }
    if(-not $current){& (Join-Path $engineRoot 'test-combat.ps1') -CheckMuzzle}
}elseif($TargetedArea -eq 'grenade-action'){
    if(-not(Test-Path (Join-Path $engineRoot 'build\lpsh-server.exe'))){throw 'Grenade-only packaging requires the previously built server'}
    $current=$false;$proofPath=Join-Path $engineRoot 'build\grenade-action-tests\verification.json'
    if(Test-Path $proofPath){
        $proof=Get-Content $proofPath -Raw|ConvertFrom-Json
        $current=$proof.passed -and $proof.interruptionTimelines -eq 33 -and $proof.windowedOnly -and
            $proof.executableSha256 -eq (Get-FileHash (Join-Path $engineRoot 'build\lost-planet-windows.exe')).Hash -and
            $proof.assetManifestSha256 -eq (Get-FileHash (Join-Path $output 'assets\manifest.json')).Hash -and
            $proof.route.passed -and $proof.route.recordedInputReplay -and $proof.route.checkpointReplayMatches -and -not $proof.route.forcedStateEdits
        foreach($name in @('grenade_tests.exe','player_state_tests.exe','campaign_tests.exe','state_codec_tests.exe','native_session_tests.exe')){
            if($proof.nativeTests.PSObject.Properties[$name].Value -ne (Get-FileHash (Join-Path $engineRoot ('build\'+$name))).Hash){$current=$false}
        }
        $combatPath=Join-Path $engineRoot 'build\combat-tests\verification.json'
        if(Test-Path $combatPath){$combat=Get-Content $combatPath -Raw|ConvertFrom-Json
            if($combat.executableSha256 -ne $proof.executableSha256 -or $combat.assetManifestSha256 -ne $proof.assetManifestSha256 -or -not $combat.report.passed -or $combat.report.forcedStateEdits -or $combat.report.kills -ne 4){$current=$false}
        }else{$current=$false}
    }
    if(-not $current){& (Join-Path $engineRoot 'test-grenade-action.ps1')}
}elseif($TargetedArea -eq 'snow'){
    if(-not(Test-Path (Join-Path $engineRoot 'build\lpsh-server.exe'))){throw 'Snow-only packaging requires the previously built server'}
    foreach($test in @('effects_tests.exe','state_codec_tests.exe','native_session_tests.exe')){
        & (Join-Path $engineRoot ('build\'+$test));if($LASTEXITCODE -ne 0){throw "Snow timing/compatibility regression failed: $test"}
    }
    & (Join-Path $engineRoot 'test-world-effects.ps1')
}elseif($TargetedArea -eq 'effects'){
    if(-not(Test-Path (Join-Path $engineRoot 'build\lpsh-server.exe'))){throw 'Effects-only packaging requires the previously built server'}
    & (Join-Path $engineRoot 'test-cyclops-shot.ps1') -OriginalGame $OriginalGame
    & (Join-Path $engineRoot 'test-enemy-shots.ps1') -OriginalGame $OriginalGame
    foreach($test in @('effects_tests.exe','duel_tests.exe')){
        & (Join-Path $engineRoot ('build\'+$test));if($LASTEXITCODE -ne 0){throw "Guardian effect regression failed: $test"}
    }
    & (Join-Path $engineRoot 'test-world-effects.ps1')
}elseif($TargetedArea -eq 'anchor'){
    $human=Get-Content (Join-Path $engineRoot 'build\player-pose-tests\verification.json') -Raw|ConvertFrom-Json
    if(-not $human.passed -or $human.originalCases -ne 1296 -or
        $human.executableSha256 -ne (Get-FileHash (Join-Path $engineRoot 'build\lost-planet-windows.exe')).Hash -or
        $human.nativeTestSha256 -ne (Get-FileHash (Join-Path $engineRoot 'build\traversal_tests.exe')).Hash){throw 'Anchor packaging requires current original human-pose comparison'}
    $humanRender=Get-Content (Join-Path $engineRoot 'build\player-pose-render-tests\verification.json') -Raw|ConvertFrom-Json
    if($humanRender.executableSha256 -ne (Get-FileHash (Join-Path $engineRoot 'build\lost-planet-windows.exe')).Hash -or
        -not $humanRender.windowedOnly -or $humanRender.desktopModeChanged -or -not $humanRender.report.passed -or $humanRender.report.forcedStateEdits -or
        $humanRender.report.directionalDraws -le 0 -or $humanRender.report.backwardDraws -le 0 -or -not $humanRender.report.captured){throw 'Anchor packaging requires current human directional/backward render proof'}
    $pose=Get-Content (Join-Path $engineRoot 'build\anchor-pose-tests\verification.json') -Raw|ConvertFrom-Json
    if(-not $pose.passed -or $pose.originalCases -ne 1296 -or
        $pose.executableSha256 -ne (Get-FileHash (Join-Path $engineRoot 'build\lost-planet-windows.exe')).Hash -or
        $pose.nativeTestSha256 -ne (Get-FileHash (Join-Path $engineRoot 'build\traversal_tests.exe')).Hash){throw 'Anchor packaging requires current original directional-pose comparison'}
    $combat=Get-Content (Join-Path $engineRoot 'build\combat-tests\verification.json') -Raw|ConvertFrom-Json
    if($combat.executableSha256 -ne (Get-FileHash (Join-Path $engineRoot 'build\lost-planet-windows.exe')).Hash -or
        $combat.assetManifestSha256 -ne (Get-FileHash (Join-Path $output 'assets\manifest.json')).Hash -or
        -not $combat.report.passed -or $combat.report.forcedStateEdits -or $combat.report.muzzleDraws -le 0 -or
        $combat.report.muzzleAtlasErrors -ne 0 -or -not $combat.report.capturedMuzzle){throw 'Anchor packaging requires current combat/muzzle capture verification'}
    if(-not(Test-Path (Join-Path $engineRoot 'build\lpsh-server.exe'))){throw 'Anchor-only packaging requires the previously built server'}
    $path=Join-Path $engineRoot 'build\anchor-boundary-tests\verification.json';$proof=Get-Content $path -Raw|ConvertFrom-Json
    if(-not $proof.passed -or $proof.originalBoundaryCases -ne 182 -or $proof.sharedPredicatePaths -ne 5 -or $proof.nativePlayerActorCases -ne 10 -or -not $proof.playerTickCheckpoints -or
        $proof.packagedMissionBoundaryCases -ne 37 -or $proof.packagedPlayerSpawnCases -ne 38 -or
        $proof.executableSha256 -ne (Get-FileHash (Join-Path $engineRoot 'build\lost-planet-windows.exe')).Hash -or
        $proof.nativeTestSha256 -ne (Get-FileHash (Join-Path $engineRoot 'build\anchor_physics_tests.exe')).Hash -or
        $proof.actorTestSha256 -ne (Get-FileHash (Join-Path $engineRoot 'build\traversal_tests.exe')).Hash -or
        $proof.assetManifestSha256 -ne (Get-FileHash (Join-Path $output 'assets\manifest.json')).Hash){throw 'Anchor packaging requires current original/shared-boundary verification'}
    foreach($test in @('effects_tests.exe','traversal_tests.exe','coop_tests.exe','state_codec_tests.exe','native_session_tests.exe','source_collision_tests.exe')){
        & (Join-Path $engineRoot ('build\'+$test));if($LASTEXITCODE -ne 0){throw "Anchor regression failed: $test"}
    }
    $path=Join-Path $engineRoot 'build\anchor-render-tests\verification.json';$current=$false
    if(Test-Path $path){$render=Get-Content $path -Raw|ConvertFrom-Json
        $current=$render.executableSha256 -eq (Get-FileHash (Join-Path $engineRoot 'build\lost-planet-windows.exe')).Hash -and
            $render.assetManifestSha256 -eq (Get-FileHash (Join-Path $output 'assets\manifest.json')).Hash -and $render.windowedOnly -and -not $render.desktopModeChanged -and
            $render.report.passed -and $render.report.stages.Count -eq 4 -and -not $render.report.stages.Contains($false) -and $render.report.cableDraws -gt 0 -and $render.report.trianglesPerCable -eq 2}
    if(-not $current){& (Join-Path $engineRoot 'test-anchor-render.ps1')}
}elseif($TargetedArea -in @('hud','targeting')){
    if($TargetedArea -eq 'targeting'){& (Join-Path $engineRoot 'test-targeting.ps1') -OriginalGame $OriginalGame}
    & (Join-Path $engineRoot 'build\hud_tests.exe')
    if($LASTEXITCODE -ne 0){throw 'Original HUD/reticle atlas regression failed'}
    foreach($orientation in @('landscape-left','portrait')){
        $current=$false;$path=Join-Path $engineRoot "build\combat-tests\reticle-$orientation-verification.json"
        if(Test-Path $path){$proof=Get-Content $path -Raw|ConvertFrom-Json
            $current=$proof.executableSha256 -eq (Get-FileHash (Join-Path $engineRoot 'build\lost-planet-windows.exe')).Hash -and
                $proof.assetManifestSha256 -eq (Get-FileHash (Join-Path $output 'assets\manifest.json')).Hash -and
                $proof.report.passed -and $proof.report.orientation -eq $orientation -and $proof.report.neutralAimDraws -gt 0 -and $proof.report.redAimDraws -gt 0}
        if(-not $current){& (Join-Path $engineRoot 'test-combat.ps1') -CheckReticle -Orientation $orientation}
    }
}elseif($TargetedArea -eq 'fog'){
    if(-not(Test-Path (Join-Path $engineRoot 'build\lpsh-server.exe'))){throw 'Fog-only packaging requires the previously built server'}
    & (Join-Path $engineRoot 'test-fog.ps1')
}else{
    if(-not(Test-Path (Join-Path $engineRoot 'build\lpsh-server.exe'))){throw 'Combat-only packaging requires the previously built server'}
    & (Join-Path $engineRoot 'test-projectile-reference.ps1') -OriginalGame $OriginalGame
    & (Join-Path $engineRoot 'test-auto-aim.ps1') -OriginalGame $OriginalGame
    & (Join-Path $engineRoot 'test-weapon-swap.ps1') -OriginalGame $OriginalGame
    & (Join-Path $engineRoot 'test-cyclops-shot.ps1') -OriginalGame $OriginalGame
    & (Join-Path $engineRoot 'test-enemy-shots.ps1') -OriginalGame $OriginalGame
    & (Join-Path $engineRoot 'build\bone_tests.exe') (Join-Path $output 'assets')
    if($LASTEXITCODE -ne 0){throw 'Authored target/hit-track regression failed'}
    foreach($test in @('player_state_tests.exe','testing_tests.exe','vehicle_tests.exe','native_session_tests.exe')){
        & (Join-Path $engineRoot ('build\'+$test));if($LASTEXITCODE -ne 0){throw "Aim/state integration regression failed: $test"}
    }
    & (Join-Path $engineRoot 'build\coop_tests.exe')
    if($LASTEXITCODE -ne 0){throw 'Shared-player combat/revival regression failed'}
    & (Join-Path $engineRoot 'test-combat.ps1')
}
if(-not $Targeted){
& (Join-Path $engineRoot 'test-player-damage.ps1') -OriginalGame $OriginalGame
& (Join-Path $engineRoot 'test-player-blast.ps1') -OriginalGame $OriginalGame
& (Join-Path $engineRoot 'test-suit-recovery.ps1') -OriginalGame $OriginalGame
& (Join-Path $engineRoot 'test-suit-input.ps1') -OriginalGame $OriginalGame
& (Join-Path $engineRoot 'test-suit-cadence.ps1') -OriginalGame $OriginalGame
& (Join-Path $engineRoot 'test-enemy-triggers.ps1') -OriginalGame $OriginalGame
& (Join-Path $engineRoot 'test-vehicle-startup.ps1')
& (Join-Path $engineRoot 'test-fog.ps1')
& (Join-Path $engineRoot 'test-anchor-render.ps1')
& (Join-Path $engineRoot "build\mission_tests.exe") (Join-Path $output "assets") |
    Tee-Object -FilePath (Join-Path $output "asset-verification.txt")
if ($LASTEXITCODE -ne 0) { throw "Converted mission/collision/animation verification failed." }
& (Join-Path $engineRoot "build\campaign_tests.exe") (Join-Path $output "assets") |
    Tee-Object -FilePath (Join-Path $output "campaign-verification.txt")
if ($LASTEXITCODE -ne 0) { throw "Mission 1 combat replay verification failed." }
& (Join-Path $engineRoot "build\chapter_tests.exe") (Join-Path $output "assets") |
    Tee-Object -FilePath (Join-Path $output "chapter-verification.txt")
if ($LASTEXITCODE -ne 0) { throw "Chapter generator/boss/script verification failed." }
& (Join-Path $engineRoot "build\campaign_audit.exe") (Join-Path $output "assets") |
    Tee-Object -FilePath (Join-Path $output "campaign-audit.txt")
if ($LASTEXITCODE -ne 0) { throw "Campaign script probe failed. Do not package as a complete campaign." }
& (Join-Path $engineRoot "build\bone_tests.exe") (Join-Path $output "assets") |
    Tee-Object -FilePath (Join-Path $output "collision-verification.txt")
if ($LASTEXITCODE -ne 0) { throw "Original authored boss collision data validation failed." }
& (Join-Path $engineRoot 'build\source_collision_tests.exe') (Join-Path $output 'assets') |
    Tee-Object -FilePath (Join-Path $output 'source-collision-verification.txt')
if($LASTEXITCODE -ne 0){throw 'Original hook ground/wall query comparison failed'}
& (Join-Path $engineRoot "build\resources_tests.exe") (Join-Path $output "assets") |
    Tee-Object -FilePath (Join-Path $output "equipment-verification.txt")
if ($LASTEXITCODE -ne 0) { throw "Campaign weapon/suit interaction fixtures failed." }
$grenadeRoute=Join-Path $engineRoot ('build\grenade-route-tests\'+[Guid]::NewGuid().ToString('N'))
& (Join-Path $engineRoot 'build\grenade_tests.exe') --route (Join-Path $output 'assets') $grenadeRoute
if($LASTEXITCODE -ne 0){throw 'Ordinary-input grenade pickup/throw/replay route failed'}
}else{
    foreach($name in @('asset-verification.txt','campaign-verification.txt','chapter-verification.txt','campaign-audit.txt','collision-verification.txt','source-collision-verification.txt','equipment-verification.txt')){
        "Not rerun for this targeted $TargetedArea build." | Set-Content (Join-Path $output $name) -Encoding utf8
    }
    @{matchingCurrentBuild=$false;reason='Not rerun for targeted build'} | ConvertTo-Json | Set-Content (Join-Path $output 'grenade-route-verification.json') -Encoding utf8
}
Copy-Item -LiteralPath (Join-Path $engineRoot "build\lost-planet-windows.exe") -Destination $output -Force
Copy-Item -LiteralPath (Join-Path $engineRoot "build\lpsh-server.exe") -Destination $output -Force
Copy-Item -LiteralPath (Join-Path $engineRoot "INTERNAL-TEST.txt") -Destination $output -Force
New-Item -ItemType Directory -Force -Path (Join-Path $output 'fonts') | Out-Null
Copy-Item -LiteralPath (Join-Path $engineRoot 'vendor/fonts/NotoSansCJKjp-Regular.otf') -Destination (Join-Path $output 'fonts') -Force
Copy-Item -LiteralPath (Join-Path $engineRoot 'vendor/fonts/SOURCE.txt') -Destination (Join-Path $output 'fonts') -Force
$licenses = Join-Path $output "licenses"
New-Item -ItemType Directory -Force -Path $licenses | Out-Null
Copy-Item -LiteralPath (Join-Path $engineRoot 'vendor/fonts/OFL.txt') -Destination (Join-Path $licenses 'NotoSansCJK-OFL.txt') -Force
& (Join-Path $engineRoot 'collect-server-licenses.ps1') -Destination (Join-Path $licenses 'server')
$notices = @{
    "SDL3.txt" = "sdl-src\LICENSE.txt"
    "imgui.txt" = "imgui-src\LICENSE.txt"
    "json.txt" = "json-src\LICENSE.MIT"
    "FreeType.txt" = "freetype-src\docs\FTL.TXT"
    "HarfBuzz.txt" = "harfbuzz-src\COPYING"
}
foreach ($notice in $notices.GetEnumerator()) {
    Copy-Item -LiteralPath (Join-Path $engineRoot ("build\_deps\" + $notice.Value)) `
        -Destination (Join-Path $licenses $notice.Key) -Force
}
$revisionInfo = [xml]((& svn info --xml -R $engineRoot) -join "`n")
if ($LASTEXITCODE -ne 0) { throw "Cannot identify native source revision." }
$sourceRevision = (($revisionInfo.info.entry | ForEach-Object { [int]$_.commit.revision } | Measure-Object -Maximum).Maximum).ToString()
$sourceDirty = @(& svn status $engineRoot (Join-Path $root 'server')).Count -gt 0
$versionFile=Join-Path $engineRoot ('build\binary-versions-'+[Guid]::NewGuid().ToString('N')+'.json')
$versionProcess=Start-Process -FilePath (Join-Path $output 'lost-planet-windows.exe') -ArgumentList ('"--version-report='+$versionFile+'"') -WindowStyle Hidden -Wait -PassThru
if($versionProcess.ExitCode -ne 0 -or -not(Test-Path -LiteralPath $versionFile)){throw 'Compiled native version report failed'}
$binaryVersions=Get-Content -LiteralPath $versionFile -Raw | ConvertFrom-Json
foreach($name in @('nativeStateVersion','nativeProtocolVersion','windowsConfigVersion')){if($binaryVersions.$name -lt 1){throw "Invalid compiled native version: $name"}}
$fingerprintOutput=@(& (Join-Path $engineRoot 'build\state_codec_tests.exe') (Join-Path $output 'assets'))
if($LASTEXITCODE -ne 0){throw 'Current gameplay fingerprint/state validation failed'}
$fingerprintLine=$fingerprintOutput | Where-Object {$_ -match '^Gameplay fingerprint: ([0-9a-f]{64})$'} | Select-Object -First 1
if(-not $fingerprintLine -or $fingerprintLine -notmatch '^Gameplay fingerprint: ([0-9a-f]{64})$'){throw 'Missing current gameplay fingerprint'}
$gameplayHash=$Matches[1]
$identity = [ordered]@{ engine="C++20 / SDL3 / OpenGL 3.3"; milestone="all-worlds-campaign-development";
    campaignPlayable=$false; builtUtc=[DateTime]::UtcNow.ToString("O"); locale=$Locale;
    mission1Playable=$true; mission2Playable=$true; chapter1Prototype=$true; bossCollisionApproximate=$true; originalSnow=$true; audioVersion=2;
    sourceSoundBank=$true; soldierDecisionStates=$true;
    campaignMissionsLoaded=36; campaignScriptProbes=36; normalCampaignTraversalVerified=$false;
    inventoryImplemented=$true; vehiclePrototype=$true; traversalPrototype=$true;
    campaignSelector=$true; originalScoreFormula=$true; authoredBossHitTracks=$true; npcWeaponsRecovered=$true;
    sourceRevision=$sourceRevision; sourceDirty=$sourceDirty; simulationHz=30; onlineImplemented=$true;
    nativeOnlineAcceptance='local-automated-only'; fullCampaignAcceptance=$false; seamlessReconnect=$false;
    trainingImplemented=$true; versusImplemented=$true; binaryVersionReport=$true;
    nativeStateVersion=$binaryVersions.nativeStateVersion; nativeProtocolVersion=$binaryVersions.nativeProtocolVersion; windowsConfigVersion=$binaryVersions.windowsConfigVersion;
    gameplaySha256=$gameplayHash;
    assetManifestSha256=(Get-FileHash -Algorithm SHA256 -LiteralPath (Join-Path $output "assets\manifest.json")).Hash;
    executableSha256=(Get-FileHash -Algorithm SHA256 -LiteralPath (Join-Path $output "lost-planet-windows.exe")).Hash;
    serverSha256=(Get-FileHash -Algorithm SHA256 -LiteralPath (Join-Path $output "lpsh-server.exe")).Hash }
$identity.nativeUiSha256=(Get-FileHash -Algorithm SHA256 -LiteralPath (Join-Path $output 'assets/native-ui.json')).Hash
$identity.originalLogicSha256=(Get-FileHash -Algorithm SHA256 -LiteralPath (Join-Path $output 'original-logic-verification.json')).Hash
$identity.nativeTextSha256=(Get-FileHash -Algorithm SHA256 -LiteralPath (Join-Path $output 'assets/native-game-translations.json')).Hash
$identity.fontSha256=(Get-FileHash -Algorithm SHA256 -LiteralPath (Join-Path $output 'fonts/NotoSansCJKjp-Regular.otf')).Hash
$identity.verificationFiles=[ordered]@{}
# Staging is shared across releases. Do not ship another milestone's proof
# alongside a different executable; the original reports and ZIP stay intact.
$milestoneReports=@{
    'coop-milestone-launcher-verification.json'='coop'
    'coop-milestone-failure-verification.json'='coop'
    'versus-milestone-verification.json'='versus'
}
foreach($entry in $milestoneReports.GetEnumerator()){
    $staged=Join-Path $output $entry.Key
    if($Milestone -ne $entry.Value -and (Test-Path -LiteralPath $staged -PathType Leaf)){Remove-Item -LiteralPath $staged}
}
if($Targeted){$identity.verificationScope="targeted $TargetedArea; font coverage, checkpoint/fingerprint safety and clean extracted launch; no campaign/Training/Internet sweep"}else{$identity.verificationScope='default packaging validation; see individually hash-matched reports'}
if($Milestone -eq 'solo'){
    $identity['milestone']=$Milestone
    $identity.verificationScope='Solo: 36 ordinary-input routes with replay and checkpoint checks; windowed result continuation for 1-1, 1-4, 4-3 and 8-6. Not original-device parity, full manual acceptance, or multiplayer/Internet verification.'
}
if($Milestone -eq 'coop'){
    $identity['milestone']=$Milestone
    $identity.verificationScope='Local co-op: two launcher profiles, guest-only Mission 1-1 success/unlocks, controlled downing with real guest Pickup and result keys, saved failure and isolated rankings. Not all co-op missions, a live gameplay death route or Internet verification.'
    foreach($entry in @(@('local-launcher-tests\coop-gameplay-verification.json','coop-milestone-launcher-verification.json'),
        @('network-tests\coop-failure-verification.json','coop-milestone-failure-verification.json'))){
        $dest=Join-Path $output $entry[1]
        Copy-Item -LiteralPath (Join-Path $engineRoot ('build\'+$entry[0])) -Destination $dest -Force
        $identity.verificationFiles[$entry[1]]=(Get-FileHash -LiteralPath $dest).Hash
    }
}
if($Milestone -eq 'versus'){
    $identity['milestone']=$Milestone
    $identity.verificationScope='Local Versus: two full 90-second matches using two launcher profiles, host result-menu Rematch, guest result-menu OK, peer score agreement and two independent history records with untouched solo rankings. Windowed loopback only; not Internet or original-device parity.'
    $name='versus-milestone-verification.json'
    $dest=Join-Path $output $name
    Copy-Item -LiteralPath $versusProofPath -Destination $dest -Force
    $identity.verificationFiles[$name]=(Get-FileHash -LiteralPath $dest).Hash
}
if(-not $Targeted){
$grenadeRouteReport=Get-Content -LiteralPath (Join-Path $grenadeRoute 'report.json') -Raw | ConvertFrom-Json
$grenadeRouteReport | Add-Member -NotePropertyName executableSha256 -NotePropertyValue $identity.executableSha256
$grenadeRouteReport | Add-Member -NotePropertyName assetManifestSha256 -NotePropertyValue $identity.assetManifestSha256
$grenadeRouteReport | Add-Member -NotePropertyName nativeTestSha256 -NotePropertyValue (Get-FileHash -LiteralPath (Join-Path $engineRoot 'build\grenade_tests.exe')).Hash
$grenadeRouteReport | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath (Join-Path $grenadeRoute 'verification.json') -Encoding utf8
}
function Copy-CurrentVerification {
    param([string]$Source,[string]$Name)
    if(-not(Test-Path -LiteralPath $Source)){return $false}
    try{$candidate=Get-Content -LiteralPath $Source -Raw | ConvertFrom-Json}catch{return $false}
    if($candidate.executableSha256 -ne $identity.executableSha256 -or $candidate.assetManifestSha256 -ne $identity.assetManifestSha256){return $false}
    Copy-Item -LiteralPath $Source -Destination (Join-Path $output $Name) -Force
    $identity.verificationFiles[$Name]=(Get-FileHash -Algorithm SHA256 -LiteralPath (Join-Path $output $Name)).Hash
    return $true
}
$currentServerPanel=$false
if(-not(Copy-CurrentVerification (Join-Path $engineRoot 'build\post-timing-tests\verification.json') 'post-timing-verification.json')){
    @{matchingCurrentBuild=$false;reason='No matching original Data Post clock/mission verification'} | ConvertTo-Json | Set-Content (Join-Path $output 'post-timing-verification.json') -Encoding utf8
}
if(-not(Copy-CurrentVerification (Join-Path $engineRoot 'build\route-navigation-tests\verification.json') 'route-navigation-verification.json')){
    @{matchingCurrentBuild=$false;reason='No matching ordinary-input solo/co-op route navigation verification'} | ConvertTo-Json | Set-Content (Join-Path $output 'route-navigation-verification.json') -Encoding utf8
}
if(-not(Copy-CurrentVerification (Join-Path $engineRoot 'build\soldier-chain-tests\verification.json') 'soldier-chain-verification.json')){
    @{matchingCurrentBuild=$false;reason='No matching serial original soldier order/action and hit/death comparison'} | ConvertTo-Json | Set-Content (Join-Path $output 'soldier-chain-verification.json') -Encoding utf8
}
if(-not(Copy-CurrentVerification (Join-Path $engineRoot 'build\targeting-tests\verification.json') 'targeting-verification.json')){
    @{matchingCurrentBuild=$false;reason='No matching source-coordinate perception/shared aiming verification'} | ConvertTo-Json | Set-Content (Join-Path $output 'targeting-verification.json') -Encoding utf8
}
foreach($orientation in @('landscape-left','portrait')){
    $name="reticle-$orientation-verification.json"
    if(-not(Copy-CurrentVerification (Join-Path $engineRoot "build\combat-tests\$name") $name)){
        @{matchingCurrentBuild=$false;reason='No matching windowed original-reticle draw verification'} | ConvertTo-Json | Set-Content (Join-Path $output $name) -Encoding utf8
    }
}
if(Test-Path (Join-Path $engineRoot 'build\server-panel-tests\verification.json')){
    $panel=Get-Content (Join-Path $engineRoot 'build\server-panel-tests\verification.json') -Raw | ConvertFrom-Json
    if($panel.serverSha256 -eq $identity.serverSha256){$currentServerPanel=Copy-CurrentVerification (Join-Path $engineRoot 'build\server-panel-tests\verification.json') 'server-panel-verification.json'}
}
if(-not $currentServerPanel){@{matchingCurrentBuild=$false;reason='No matching launcher/server-panel verification'} | ConvertTo-Json | Set-Content (Join-Path $output 'server-panel-verification.json') -Encoding utf8}
if(-not(Copy-CurrentVerification (Join-Path $engineRoot 'build\profile-tab-tests\verification.json') 'profile-tabs-verification.json')){
    @{matchingCurrentBuild=$false;reason='No matching actual profile-tab/save/reload verification'} | ConvertTo-Json | Set-Content (Join-Path $output 'profile-tabs-verification.json') -Encoding utf8
}
if(-not(Copy-CurrentVerification (Join-Path $engineRoot 'build\help-tests\verification.json') 'help-verification.json')){
    @{matchingCurrentBuild=$false;reason='No matching native Help navigation verification'} | ConvertTo-Json | Set-Content (Join-Path $output 'help-verification.json') -Encoding utf8
}
if(-not(Copy-CurrentVerification (Join-Path $engineRoot 'build\history-tests\verification.json') 'history-verification.json')){
    @{matchingCurrentBuild=$false;reason='No matching native history navigation verification'} | ConvertTo-Json | Set-Content (Join-Path $output 'history-verification.json') -Encoding utf8
}
foreach($item in @(@('recovery-guard-tests','recovery-guard-verification.json'),@('result-controls-tests','result-controls-verification.json'),@('result-flow-tests','result-flow-verification.json'),@('prediction-tests','prediction-verification.json'),@('projectile-reference-tests','projectile-reference-verification.json'),@('auto-aim-tests','auto-aim-verification.json'),@('weapon-swap-tests','weapon-swap-verification.json'),@('cyclops-shot-tests','cyclops-shot-verification.json'),@('enemy-shot-tests','enemy-shot-verification.json'),@('combat-tests','combat-verification.json'),@('soldier-route-tests','soldier-route-verification.json'),@('soldier-scene-tests','soldier-scene-verification.json'))){
    if(-not(Copy-CurrentVerification (Join-Path $engineRoot ('build\'+$item[0]+'\verification.json')) $item[1])){
        @{matchingCurrentBuild=$false;reason='No matching projectile/combat verification'} | ConvertTo-Json | Set-Content (Join-Path $output $item[1]) -Encoding utf8
    }
}
foreach($mode in @('coop','versus')){
    if(-not(Copy-CurrentVerification (Join-Path $engineRoot "build\local-launcher-tests\$mode-verification.json") "local-launcher-$mode-verification.json")){
        @{matchingCurrentBuild=$false;reason='No matching actual local-launcher lobby check'} | ConvertTo-Json | Set-Content (Join-Path $output "local-launcher-$mode-verification.json") -Encoding utf8
    }
    if(-not(Copy-CurrentVerification (Join-Path $engineRoot "build\local-launcher-tests\$mode-gameplay-verification.json") "local-launcher-$mode-gameplay-verification.json")){
        @{matchingCurrentBuild=$false;reason='No matching launcher-to-gameplay/result/persistence check'} | ConvertTo-Json | Set-Content (Join-Path $output "local-launcher-$mode-gameplay-verification.json") -Encoding utf8
    }
}
if(-not(Copy-CurrentVerification (Join-Path $engineRoot 'build\fog-tests\verification.json') 'fog-verification.json')){
    @{matchingCurrentBuild=$false;reason='No matching geometry/effect fog GPU check'} | ConvertTo-Json | Set-Content (Join-Path $output 'fog-verification.json') -Encoding utf8
}
if(-not(Copy-CurrentVerification (Join-Path $engineRoot 'build\anchor-render-tests\verification.json') 'anchor-render-verification.json')){
    @{matchingCurrentBuild=$false;reason='No matching textured anchor render check'} | ConvertTo-Json | Set-Content (Join-Path $output 'anchor-render-verification.json') -Encoding utf8
}
if(-not(Copy-CurrentVerification (Join-Path $engineRoot 'build\anchor-boundary-tests\verification.json') 'anchor-boundary-verification.json')){
    @{matchingCurrentBuild=$false;reason='No matching original/shared actor boundary comparison'} | ConvertTo-Json | Set-Content (Join-Path $output 'anchor-boundary-verification.json') -Encoding utf8
}
if(-not(Copy-CurrentVerification (Join-Path $engineRoot 'build\anchor-pose-tests\verification.json') 'anchor-pose-verification.json')){
    @{matchingCurrentBuild=$false;reason='No matching original directional anchor pose comparison'} | ConvertTo-Json | Set-Content (Join-Path $output 'anchor-pose-verification.json') -Encoding utf8
}
foreach($item in @(@('player-blast-tests','player-blast-verification.json'),@('player-pose-tests','player-pose-verification.json'),@('player-pose-render-tests','player-pose-render-verification.json'),@('player-damage-tests','player-damage-verification.json'),@('suit-recovery-tests','suit-recovery-verification.json'),@('suit-input-tests','suit-input-verification.json'),@('suit-cadence-tests','suit-cadence-verification.json'))){
    if(-not(Copy-CurrentVerification (Join-Path $engineRoot ('build\'+$item[0]+'\verification.json')) $item[1])){
        @{matchingCurrentBuild=$false;reason='No matching player pose/damage check'} | ConvertTo-Json | Set-Content (Join-Path $output $item[1]) -Encoding utf8
    }
}
if(-not(Copy-CurrentVerification (Join-Path $engineRoot 'build\effect-render-tests\verification.json') 'effects-verification.json')){
    @{matchingCurrentBuild=$false;reason='No matching world-effects render check'} | ConvertTo-Json | Set-Content (Join-Path $output 'effects-verification.json') -Encoding utf8
}
[void](Copy-CurrentVerification (Join-Path $engineRoot 'build\post-beacon-tests\verification.json') 'post-beacon-verification.json')
if(-not(Copy-CurrentVerification (Join-Path $engineRoot 'build\grenade-action-tests\verification.json') 'grenade-action-verification.json')){
    @{matchingCurrentBuild=$false;reason='No matching grenade action/resource integration check'} | ConvertTo-Json | Set-Content (Join-Path $output 'grenade-action-verification.json') -Encoding utf8
}
if(-not(Copy-CurrentVerification (Join-Path $engineRoot 'build\cpu-rival-tests\verification.json') 'cpu-rival-verification.json')){
    @{matchingCurrentBuild=$false;reason='No matching original CPU decision/action reference'} | ConvertTo-Json | Set-Content (Join-Path $output 'cpu-rival-verification.json') -Encoding utf8
}
if(-not(Copy-CurrentVerification (Join-Path $engineRoot 'build\cpu-motion-tests\verification.json') 'cpu-motion-verification.json')){
    @{matchingCurrentBuild=$false;reason='No matching original CPU collision/movement comparison'} | ConvertTo-Json | Set-Content (Join-Path $output 'cpu-motion-verification.json') -Encoding utf8
}
if(-not(Copy-CurrentVerification (Join-Path $engineRoot 'build\cpu-pose-tests\verification.json') 'cpu-pose-verification.json')){
    @{matchingCurrentBuild=$false;reason='No matching original CPU pose/orientation comparison'} | ConvertTo-Json | Set-Content (Join-Path $output 'cpu-pose-verification.json') -Encoding utf8
}
if(-not(Copy-CurrentVerification (Join-Path $engineRoot 'build\cpu-damage-tests\verification.json') 'cpu-damage-verification.json')){
    @{matchingCurrentBuild=$false;reason='No matching original CPU damage-boundary comparison'} | ConvertTo-Json | Set-Content (Join-Path $output 'cpu-damage-verification.json') -Encoding utf8
}
if(-not(Copy-CurrentVerification (Join-Path $engineRoot 'build\duel-post-tests\verification.json') 'duel-post-verification.json')){
    @{matchingCurrentBuild=$false;reason='No matching original human Data Post comparison'} | ConvertTo-Json | Set-Content (Join-Path $output 'duel-post-verification.json') -Encoding utf8
}
if(-not(Copy-CurrentVerification (Join-Path $engineRoot 'build\duel-score-tests\verification.json') 'duel-score-verification.json')){
    @{matchingCurrentBuild=$false;reason='No matching original duel score instruction comparison'} | ConvertTo-Json | Set-Content (Join-Path $output 'duel-score-verification.json') -Encoding utf8
}
if(-not(Copy-CurrentVerification (Join-Path $engineRoot 'build\cyclops-action-tests\verification.json') 'cyclops-action-verification.json')){
    @{matchingCurrentBuild=$false;reason='No matching original Cyclops action/perception comparison'} | ConvertTo-Json | Set-Content (Join-Path $output 'cyclops-action-verification.json') -Encoding utf8
}
if(-not(Copy-CurrentVerification (Join-Path $engineRoot 'build\cyclops-terrain-tests\verification.json') 'cyclops-terrain-verification.json')){
    @{matchingCurrentBuild=$false;reason='No matching original Cyclops authored-terrain movement comparison'} | ConvertTo-Json | Set-Content (Join-Path $output 'cyclops-terrain-verification.json') -Encoding utf8
}
foreach($item in @(@('vehicle-startup-tests','vehicle-startup-verification.json'),@('startup-route-tests','startup-routes-verification.json'))){
    if(-not(Copy-CurrentVerification (Join-Path $engineRoot ('build\'+$item[0]+'\verification.json')) $item[1])){
        @{matchingCurrentBuild=$false;reason='No matching authored vehicle-start verification'} | ConvertTo-Json | Set-Content (Join-Path $output $item[1]) -Encoding utf8
    }
}
if(-not(Copy-CurrentVerification (Join-Path $engineRoot 'build\enemy-trigger-tests\verification.json') 'enemy-trigger-verification.json')){
    @{matchingCurrentBuild=$false;reason='No matching original enemy-trigger comparison'} | ConvertTo-Json | Set-Content (Join-Path $output 'enemy-trigger-verification.json') -Encoding utf8
}
foreach($item in @(@('render-tests','render-verification.json'),@('runtime-tests','runtime-summary-verification.json'),@('world-tests','world-verification.json'),@('route-tests','routes-verification.json'),@('coop-route-tests','coop-routes-verification.json'),@('campaign-sync-tests','campaign-sync-verification.json'),@('profile-tests','profile-verification.json'),@('replay-tests','replay-verification.json'),@('display-tests','display-verification.json'),@('reference-tests','reference-verification.json'),@('anchor-reference-tests','anchor-reference-verification.json'),@('hook-reference-tests','hook-reference-verification.json'),@('grenade-reference-tests','grenade-reference-verification.json'),@('counter-tests','counter-verification.json'))){
    $source=Join-Path $engineRoot ('build\'+$item[0]+'\verification.json')
    if(-not(Copy-CurrentVerification $source $item[1])){@{matchingCurrentBuild=$false;reason='No verification matching this executable and asset manifest'} | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $output $item[1]) -Encoding utf8}
}
if(-not $Targeted -and -not(Copy-CurrentVerification (Join-Path $grenadeRoute 'verification.json') 'grenade-route-verification.json')){throw 'Grenade route report does not match packaged game'}
$reconnectSource=Join-Path $engineRoot 'build\reconnect-tests\verification.json'
if(-not(Copy-CurrentVerification (Join-Path $engineRoot 'build\score-reference-tests\verification.json') 'score-reference-verification.json')){
    if(-not $Targeted){throw 'Score comparison does not match packaged application'}
    @{matchingCurrentBuild=$false;reason='Not rerun for targeted build'} | ConvertTo-Json | Set-Content (Join-Path $output 'score-reference-verification.json') -Encoding utf8
}
if(-not(Copy-CurrentVerification (Join-Path $engineRoot 'build\fov-tests\verification.json') 'fov-verification.json')){
    @{matchingCurrentBuild=$false;reason='No matching windowed FOV key/persistence verification'} | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $output 'fov-verification.json') -Encoding utf8
}
if(-not(Copy-CurrentVerification (Join-Path $engineRoot 'build\preservation-tests\verification.json') 'preservation-verification.json')){
    @{matchingCurrentBuild=$false;reason='No matching preservation/localization regression'} | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $output 'preservation-verification.json') -Encoding utf8
}
if(-not(Copy-CurrentVerification (Join-Path $engineRoot 'build\training-tests\verification.json') 'training-verification.json')){
    @{matchingCurrentBuild=$false;reason='No matching full windowed CPU Training acceptance'} | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $output 'training-verification.json') -Encoding utf8
}
if(-not(Copy-CurrentVerification (Join-Path $engineRoot 'build\menu-tests\verification.json') 'menu-verification.json')){
    @{matchingCurrentBuild=$false;reason='No matching original-artwork SDL menu acceptance'} | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $output 'menu-verification.json') -Encoding utf8
}
if(-not(Copy-CurrentVerification $reconnectSource 'reconnect-verification.json')){
    @{matchingCurrentBuild=$false;reason='No matching six-case TCP recovery verification'} | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $output 'reconnect-verification.json') -Encoding utf8
}
foreach($entry in @(@('routes-verification.json','normalCampaignRoutes'),@('coop-routes-verification.json','coopCampaignRoutes'))){
    $accepted=Get-Content -LiteralPath (Join-Path $output $entry[0]) -Raw | ConvertFrom-Json
    $identity[$entry[1]]=if($accepted.executableSha256 -eq $identity.executableSha256){[int]$accepted.completedRoutes}else{0}
}
$identity.normalCampaignTraversalVerified=$identity.normalCampaignRoutes -eq 36
$identity.coopCampaignTraversalVerified=$identity.coopCampaignRoutes -eq 36
foreach($mode in @('coop','versus')){
    $found=$false;$name='network-'+$mode+'-verification.json'
    foreach($directory in (Get-ChildItem -LiteralPath (Join-Path $engineRoot 'build\network-tests') -Directory -ErrorAction SilentlyContinue | Sort-Object LastWriteTime -Descending)){
        $source=Join-Path $directory.FullName 'verification.json';if(-not(Test-Path -LiteralPath $source)){continue}
        try{$candidate=Get-Content -LiteralPath $source -Raw | ConvertFrom-Json}catch{continue}
        if($candidate.mode -ne $mode -or $candidate.reports.Count -ne 2 -or -not $candidate.historyPersistence -or
            @($candidate.reports | Where-Object {$_.engineSha256 -ne $identity.executableSha256 -or $_.gameplaySha256 -ne $identity.gameplaySha256 -or -not $_.complete}).Count){continue}
        Copy-Item -LiteralPath $source -Destination (Join-Path $output $name) -Force
        $identity.verificationFiles[$name]=(Get-FileHash -Algorithm SHA256 -LiteralPath (Join-Path $output $name)).Hash;$found=$true;break
    }
    if(-not $found){@{matchingCurrentBuild=$false;reason='No matching two-client history/persistence verification'} | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $output $name) -Encoding utf8}
}
$localeFound=$false
foreach($directory in (Get-ChildItem -LiteralPath (Join-Path $engineRoot 'build\locale-tests') -Directory -ErrorAction SilentlyContinue | Sort-Object LastWriteTime -Descending)){
    if(Copy-CurrentVerification (Join-Path $directory.FullName 'verification.json') 'locale-verification.json'){$localeFound=$true;break}
}
if(-not $localeFound){@{matchingCurrentBuild=$false;reason='No matching rendered Japanese locale verification'} | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $output 'locale-verification.json') -Encoding utf8}
$identity | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $output "build.json") -Encoding UTF8
$worldVerification = Join-Path $engineRoot "build\world-tests\verification.json"
if(Test-Path -LiteralPath $worldVerification){
    $worldChecks=Get-Content -LiteralPath $worldVerification -Raw | ConvertFrom-Json
    if($worldChecks.executableSha256 -eq $identity.executableSha256 -and $worldChecks.assetManifestSha256 -eq $identity.assetManifestSha256){
        Copy-Item -LiteralPath $worldVerification -Destination (Join-Path $output "world-verification.json") -Force
    }elseif(Test-Path -LiteralPath (Join-Path $output "world-verification.json")){
        "No matching all-world runtime verification for this executable." | Set-Content -LiteralPath (Join-Path $output "world-verification.json") -Encoding UTF8
    }
}
$runtimeChecks = Join-Path $engineRoot "build\runtime-tests"
$runtimeIdentity = Join-Path $runtimeChecks "verification.json"
$verification = if (Test-Path -LiteralPath $runtimeIdentity) { Get-Content -LiteralPath $runtimeIdentity -Raw | ConvertFrom-Json } else { $null }
if ($verification -and $verification.executableSha256 -eq $identity.executableSha256 -and
    $verification.assetManifestSha256 -eq $identity.assetManifestSha256) {
    $report = foreach ($file in (Get-ChildItem -LiteralPath $runtimeChecks -Filter engine.log -Recurse | Sort-Object FullName)) {
        Split-Path -Leaf (Split-Path -Parent $file.DirectoryName)
        Get-Content -LiteralPath $file.FullName | Where-Object { $_ -notmatch '^Diagnostic frame exported' }
    }
    if ($verification.weatherPixels) { $report += "Snow additive pixel comparison: brighter=$($verification.weatherPixels.brighter), darker=$($verification.weatherPixels.darker)" }
    $report | Set-Content -LiteralPath (Join-Path $output "runtime-verification.txt") -Encoding UTF8
} else {
    "No current GPU runtime verification for this executable hash. Run native-engine\test-runtime.ps1." |
        Set-Content -LiteralPath (Join-Path $output "runtime-verification.txt") -Encoding UTF8
}
$workingSuffix = if ($sourceDirty) { '-working-' + $identity.executableSha256.Substring(0,12).ToLowerInvariant() } else { '' }
$revisionArchive = Join-Path $root ("Build\Windows\Lost-Planet-SH-Windows-r" + $sourceRevision + $workingSuffix + "-Internal-Test.zip")
if($Milestone){
    $milestoneName=switch($Milestone){solo{'Solo'} coop{'Local-Coop'} versus{'Local-Versus'}}
    $revisionArchive=Join-Path $root ("Build\Windows\Lost-Planet-SH-Windows-r" + $sourceRevision + $workingSuffix + "-$milestoneName-Milestone.zip")
}
$archive = if($Milestone){$revisionArchive}else{Join-Path $root "Build\Windows\Lost-Planet-SH-Windows-Internal-Test.zip"}
$temporary = Join-Path $root ("Build\Windows\test-" + [Guid]::NewGuid().ToString("N") + ".zip")
Push-Location (Split-Path -Parent $output)
try {
    & tar.exe -a -c -f $temporary "Lost Planet SH Windows"
    if ($LASTEXITCODE -ne 0) { throw "Windows ZIP creation failed." }
    if($Milestone){& (Join-Path $engineRoot 'test-package.ps1') -Archive $temporary}
    Move-Item -LiteralPath $temporary -Destination $archive -Force
} finally { Pop-Location }
if(-not $Milestone){
    Copy-Item -LiteralPath $archive -Destination $revisionArchive -Force
    & (Join-Path $engineRoot 'test-package.ps1') -Archive $revisionArchive
    Write-Host "Windows development package: $archive"
}
Write-Host "Revision package: $revisionArchive"
