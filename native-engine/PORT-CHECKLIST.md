# Windows port: remaining work

Only unfinished tasks are listed. Completed work and revision evidence remain in
SVN history and build verification reports; removing a completed item is not new
acceptance. Existing implementations may still need original-behavior validation.

Constraints: minimal focused tests; windowed only (no desktop resolution changes).
Internet/two-PC acceptance is deferred. Keep translations/preservation commands,
independent profiles, original saves and unknown configuration fields intact.
Every packaged release needs an identified internal-testing ZIP. No JVM/SDK runtime,
Vulkan, mipmaps or MSI. Do not mark helpers or forced routes as full-game acceptance.

Release order: solo campaign through the ending; two-profile local co-op through
results (including revive and failure); local Versus through results and rematch;
then grouped gameplay, presentation and usability polish. Fix blockers before
polish. Keep the full list below, package one ZIP per verified milestone, and
leave Internet testing until last. Solo packaging uses the Windows build script
with `-SkipAssets -Milestone solo` after fresh route evidence
and windowed 1-1, 1-4, 4-3 and 8-6 result replays.
Local co-op packaging uses `-SkipAssets -Milestone coop` after the two-profile
launcher success route and the loopback revival/failure fixture. The fixture
uses controlled damage and does not replace ordinary mission-play acceptance.
Local Versus packaging uses `-SkipAssets -Milestone versus` after
`test-local-launcher.ps1 -Mode versus -Gameplay -Rematch`. This exercises both
full matches, real result-menu inputs and independent profile histories.

## 1. Simulation, player and combat

- [ ] G01 Recover the remaining live player states: aim/control mode, quick-turn
  timing, knockback, hurt/invulnerability, authored-terrain death/get-up
  interruptions and state priorities beyond the supplied-source comparisons.
  Reference: `GameMain` player-state dispatch and `SetNewPlayerState`.
- [ ] G02 Finish anchor states: target/hit timing, wall-only hooking (the original
  does not hook actors), pull interruption, ceilings, ledge recovery, landing and animation events. Reference: `GameMain`
  anchor states; native `traversal.cpp` is currently a prototype.
- [ ] G03 Finish collision/slope/body orientation, steps, falls and ceilings for
  players and actors; eliminate through-wall attacks and stuck transitions.
- [ ] G04 Finish gun/energy/missile/grenade collision, blast obstruction, self
  damage, target selection and animation-event fidelity against original routines.
- [ ] G06 Finish Vital Suit state machines: mount/exit, damaged/destroyed models,
  aiming, arm cadence/resources, ground/air states, collisions and pilot ejection.
- [ ] G07 Finish spider/generator decisions, surface orientation, emergence,
  targeting, movement pauses, lunge/recovery and generator child reuse parity.
- [ ] G08 Finish mantis decisions/turning, emergence, damage records, slope and
  authored contact alignment, including the special Chapter 3-4 volumes.
- [ ] G10 Finish soldier live-chain comparisons on authored terrain with
  obstacles and grenades, including moving torso/weapon presentation and
  interruption behavior beyond the supplied flat-terrain reference fixtures.
  Native-only torso aiming is authorized (the original renderer stores but does
  not consume upper angles); validate its moving/weapon presentation separately
  from original AI parity. It must not change hit direction or simulation state.
- [ ] G11 Finish old/new enemy suit decisions, turning, jumps/retreat, firing poses,
  arm state and death behavior.
- [ ] G13 Preserve original elapsed-time pace at 30 Hz for all live systems,
  including RNG/Java arithmetic where relevant; recorded-input state comparisons.

## 2. Campaign and progression

- [ ] C01 Validate every used MDT event/trigger branch against original behavior,
  including repeated events, reused actors, timers and mutually exclusive outcomes.
- [ ] C02 Finish mission transitions, boss/cutscene sequencing, final campaign
  ending and restart/retry/quit behavior without softlocks.
- [ ] C04 Verify original score/rank calculations against recorded original results,
  including damage/time accounting, failure and best-result persistence.
## 3. Presentation, assets, audio and localization

- [ ] R01 Restore used fog, lighting/material, shadow and environmental rendering
  behavior; compare original captures without lowering internal geometry resolution.
- [ ] R02 Complete player/enemy/vehicle weapon attachments, independent upper/lower
  poses, interpolation and all visible animation events. No repeated-frame 60 FPS.
- [ ] R03 Finish effect geometry, attachment and charge/event timing, including
  anchor, blast, death, damage/feedback and environmental effects. The
  on-foot flashes, charge cycle, energy/plasma flight and rotating pickup
  markers, T-ENG glows and the shared enemy-hit flash are restored; original-
  device presentation, blast flash bone origins and other emitters remain.
- [ ] R04 Finish original functional HUD: health/heat/ammo, grenades, suit resources,
  target/boss bars, radar, objective/timer and mode-specific ownership/points.
  LIFE subtraction trail and T-ENG pickup highlight use the original atlas
  and timing; remaining HUD layout and result feedback still need validation.
  Versus scoreboard, clock, score bars, post counts and combo/bonus feedback
  use original artwork. Arena alerts and live layout comparison are open.
  Data Post beacons now use the authored directional mesh; Star opponent
  environment-map color comparison still needs an original-device capture.
  Crosshair artwork is restored from conpane.jar!/conpane.gif (neutral/red
  16x17 sprites at 186,98 / 202,98). Still validate original camera/convergence
  behavior and original Versus rival acquisition, not merely the shared native aiming policy.
- [ ] R05 Finish native menu/dialogue/help/result flows using translated resources,
  including controller navigation, clipping, wrapping and portrait/landscape layout.
  The radio dialogue uses the original frame strips and orientation-specific
  panel, portrait and text placement, with UTF-8 wrapping. The original
  blinking alert and sound slot, opening and closing steps are restored.
  Original-device timing/capture comparisons remain open.
- [ ] R07 Finish fullscreen/monitor/custom-resolution handling and 15-second
  rollback; preserve aspect ratio and orientation independently of output size.
- [ ] R10 Verify all remaining material/texture color/transparency differences and
  differently sized HD replacements. Never generate/upload/sample mipmaps.
- [ ] R11 Bind every used music/effect/UI/actor audio event, volumes and pause/stop
  behavior; verify PCM conversion, original loops and listening/loop seams.
## 4. Input, profiles, testing and diagnostics

- [ ] I03 Restore gameplay vibration cues, enable/strength controls and Test
  Vibration; verify Bluetooth/USB DualSense and disconnected-device behavior.
  Native damage pulses follow source priorities and Test Vibration uses the
  current strength. SDL virtual-device acceptance is not physical DualSense
  verification.
## 5. Training and Versus

- [ ] V01 Finish authored-terrain CPU-rival action/pose chains, forced
  transitions, overlapping post activation and camera/offscreen
  behavior beyond the source-compared movement/pose and coupled post-signal
  fixtures. The original
  CPU is damage-immune; do not invent unused hurt/death states.
- [ ] V02 Finish guardian live combat, post/recovery overlaps, remaining
  combined edges and visual recovery/weapon attachments beyond the
  source-compared cooling-shot autonomous chooser/dispatch trajectories.
- [ ] V03 Finish live network post contention beyond shared-world routine fixtures,
  remaining enemy/environmental awards, full judge/result ordering, timer/respawn edges,
  result/draw/rematch/disconnect and no campaign-ranking contamination.
- [ ] V04 Provide complete offline CPU Training from the native menu.
## 6. Native networking and campaign co-op

- [ ] N12 Exercise local two-profile Versus and co-op through the shipped launcher,
  including rematch, mission success/failure, death/revive and result continuation.
- [ ] N14 Verify direct Internet play on two independent PCs/networks and document
  actual results; do not substitute loopback or claim unperformed UPnP/CGNAT tests.

## 7. Final integration and distribution

- [ ] Q01 Record/compare original and native state, movement, weapon/animation
  timing, mission duration, resources, screenshots, audio and network events.
- [ ] Q02 Finish remaining single-player/co-op mission edge-case validation:
  vehicle/boss/cutscene transitions, failure/retry, incapacitation/revival and
  result continuation while a player is down.
- [ ] Q03 Verify every resolution/layout/scale/MSAA/FPS/fullscreen/filter/FOV and
  texture-pack mode; sustain 30 Hz and >=30 presented FPS in representative combat.
- [ ] Q04 Verify rapid/held/simultaneous input, keyboard/controller navigation,
  focus loss, reconnects, profile switching and imported/current saves.
- [ ] Q06 Build identity and complete internal ZIP with licenses, instructions,
  diagnostics and local/Internet tests; verify clean extracted launch without JVM,
  OpenDoJa, SDK, external Java or MSI. Retain previous recoverable builds.
- [ ] Q07 Final audit: no placeholder/unconnected feature counted as complete;
  no forced-route fixture represented as campaign acceptance; all boxes have
  evidence and remaining external limitations are explicitly reported.
