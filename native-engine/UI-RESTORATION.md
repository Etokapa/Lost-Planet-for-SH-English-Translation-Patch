# Native UI restoration

The title and mission messages use the original artwork and independent input
navigation. ImGui draw lists are a drawing backend, not desktop menu widgets.
Advanced settings remain a desktop panel accessible through F1 / Options.

- Audio routing: `SceneMG.selectMode` selects BGM 6 (`title`), whereas
  `Helpetc.DriveOnAreaSelect`, `DriveOnMissionSelect`, options and help select
  BGM 0 (`bgm1`). Native utility screens follow the latter convention. Valid
  confirmations use SE 5 (`lp_se007`) and Back uses SE 3 (`lp_se003_2`).
  Mission-selector arrows also use SE 5; area/title arrows remain silent.
  Consume these UI cues once, locally, outside simulation/network snapshots.
  Changing menu music stops only music, preserving the active confirmation tail.
  Silent windowed checks verify routing, not listening quality or original-device
  audio parity; the dummy mixer separately verifies effect-tail preservation.

- Title: restored `SceneMG.selectModeDraw` composition: logo at (0,12), subtitle
  at (121,100), selected label at y=123, arrows at (8,125)/(224,125), description
  at (11,155,219,70), copyright at (75,231). Center the 240-unit composition
  horizontally in landscape; retain its top origin in portrait.
  Game Start, Options and Help descriptions read their original RC resources and
  existing PO contexts. Online/Exit retain native-specific localized descriptions.
- Arrow artwork comes from `lp_01.gif`, not the logo. `Helpetc.BitBlt` adds one
  to its texture index and subtracts 18 from Y; those offsets matter.
- Messages: `GameMain.procEvent` type 1 uses parameter 0 == 2 to request a face;
  parameter 1 selects one of four cells in `avatar.jpg`. Previously the native
  queue discarded these parameters and always drew the first portrait.
- `Mgr3d.StartTutorialElem` / `DrawTutorial2` provide the source reference for
  line breaks, five-line facial messages, 14-unit line spacing and per-source-frame
  character reveal. Native text reveals ten Unicode codepoints per second,
  independent of simulation and display FPS. This is not pixel-perfect device
  typography or full window-opening/closing animation parity.
- Wrap complete messages using actual glyph widths, before revealing. Paginate
  long English text instead of shrinking it dynamically or clipping later lines.
  Confirm reveals, then advances a page; only the final page dismisses the event.
- Store face metadata in authoritative snapshots (schema 45); preserve normal
  progress, imported saves and all translation/build sources.
- Hide gameplay HUD while dialogue is displayed. Gate development labels,
  numeric target health, aim traces, resource dumps and pickup/post/suit diagnostic
  hints behind the explicit testing Debug option. Functional HUD, boss life,
  objectives and native co-op recovery cues are not debug instrumentation.

Focused verification: existing menu/reveal unit checks, checkpoint rejection and
speaker persistence, campaign dialogue/results, and the windowed menu check in
portrait / landscape-left / landscape-right. The latter captures partial/full
real introductory messages with an actual queued confirm key. No fullscreen or
desktop-mode changes, broad campaign sweep or Internet acceptance is implied.

Package using `native-engine/build.ps1 -Locale en-US -SkipAssets -Targeted
-TargetedArea menus`. Existing translation and preservation commands are unchanged.

Historical revision notes remain in INTERNAL-TEST.txt and SVN. Current unfinished
work is listed only in PORT-CHECKLIST.md.
