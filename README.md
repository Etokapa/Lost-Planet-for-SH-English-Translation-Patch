# Lost Planet for SH Demastered 1.0.0

An unofficial English translation and preservation project for *Lost Planet for SH*, the SH-03A Japanese mobile game preserved by the amazing community at [Keitai Archive](https://keitaiarchive.org). This release includes a Windows patcher, not the original game. You supply your own unmodified SH-03A **1.00.00** game files.


## Quickstart:

1. Download, extract, and run the latest patcher from the [Releases](https://github.com/Etokapa/Lost-Planet-for-SH-English-Translation-Patch/releases) page.
2. The patcher requires three files, which are available via [Keitai World Launcher](https://keitaiarchive.org/downloads.html) or [Keitai Archive: i-appli (DoCoMo i-mode)](https://archive.org/details/keitai-archive-i-appli)
 - Keitai World Launcher: Download and install KWL, and download `Lost_Planet_for_SH_-_SH-03A_Version`.
3. Open the patcher and select the `.jar`, `.jam`, and `.sp` file.
4. Select to build the DoJa version (meant for keitai phones), Windows version (Recommended), or both.

## Use the patcher

1. Extract the **Lost-Planet-SH-Demastered-1.0.0.zip** release to a writable folder, then double-click `Patcher.cmd`.
2. Browse to or drop the three individual files from your unmodified game: `Lost_Planet.jam`, `Lost_Planet.jar`, and `Lost_Planet.sp`. Do not drop a ZIP or a previously patched JAR. The SP can be your own compatible save.
3. Choose **Windows**, **Preservation**, or **Both**, then choose an output folder. Optionally select **Unlock all 36 missions**; it changes only the exported **Phone-Star** save.
4. Click **Build selected targets**. The patcher does not overwrite the inputs or existing outputs. See each output's `PATCH-REPORT.txt` for its build identity.
5. **Windows:** Run `Windows\Play.cmd`. Keep the output folder together: the launcher uses its own `userdata` folder and imports supported unlocks and ranks into Player 1.
6. **Preservation:** Run `Preservation\OpenDoJa\Play.cmd` and select the [official OpenDoJa v0.2.6 JAR](https://github.com/GrenderG/openDoJa/releases/tag/v0.2.6) the first time. Java is included. Use the separate `Preservation\Phone-Star` output for a compatible Star SDK or handset workflow; keep its `bin` and `sp` folders together.

For local multiplayer, choose **Multiplayer → Local Play** and assign both seats. For online play, use **Multiplayer → Online Play**. The host starts the matching mode; the guest joins that mode using the host's IP address. If automatic mapping is unavailable, the host may need to allow the server through Windows Firewall and forward TCP **27020**.

Preservation keeps the original multiplayer menus but does not provide an online service. Real-handset launch and public Internet multiplayer were not verified for 1.0.0. Windows uses a software synth and substitutes cues for effects that depend on phone ROM samples, so audio differs from the original. The previous Java-based Native client is not a public output.

For contributor setup, see [BUILDING.md](BUILDING.md). See [THIRD-PARTY.md](THIRD-PARTY.md) for bundled components.

## What the Windows port includes

- A standalone 64-bit Windows C++ game with the full campaign, English text and artwork. The patched Windows game needs neither Java nor OpenDoJa.
- Two-player split-screen **Campaign Co-op** and **Points Duel** on one PC without a server. Use a keyboard and controller, or two controllers. Direct-IP online co-op and Points Duel are separate, with one player per PC.
- A 30 Hz gameplay simulation with separate presentation settings up to 144 FPS or Unlimited. The original-phone preset includes lower presentation rates, portrait and landscape layouts, and phone-style graphics. Advanced options include resolution, scaling, antialiasing, FOV, and texture packs.
- Keyboard and controller remapping, vibration, separate player profiles, supported mission unlock and rank import, and in-game testing and diagnostics. Controller defaults: Cross/A interacts or confirms, Circle/B goes back, Options/Menu pauses, and R2/RT fires.
