Lost Planet SH Patcher

Extract this patcher ZIP, then double-click Patcher.cmd. Drop the three
individual files from your unedited SH-03A 1.00.00 game: Lost_Planet.jam,
Lost_Planet.jar and Lost_Planet.sp. The patcher does not accept game ZIPs.
Select Preservation, Windows, or Both and choose a destination folder.
The original inputs and earlier outputs are never overwritten.

CLI:
  Patcher.cmd --jam FILE --jar FILE --sp FILE --output FOLDER --target both
  Add --unlock-phone to unlock all missions in only the Phone/Star SP copy.

Preservation creates independent Phone-Star and OpenDoJa packages. Online
menus are retained for preservation, but this output does not provide an
online service. Use the Windows game for multiplayer.

Use Preservation/OpenDoJa/Play.cmd for offline play. On first launch, select
the official OpenDoJa v0.2.6 release JAR, or place it beside Play.cmd under
the name OpenDoJa.jar. The launcher remembers the selected emulator. The
OpenDoJa output includes Java, but the emulator JAR is supplied separately:
https://github.com/GrenderG/openDoJa/releases/tag/v0.2.6

Use Windows/Play.cmd so the game uses its isolated, imported save. The
Windows game does not need Java; the patcher's Java runtime is only for
patching. Existing Windows Advanced settings remain available.

Do not share output folders or saves. Other players should patch their own
files. For support, supply the patch report and error text, not the game
files or your save.
