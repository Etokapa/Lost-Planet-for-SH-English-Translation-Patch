# Lost Planet repack / run

Double-click Repack.bat
    Rebuilds the translated game and launches it in OpenDoJA at 4x scale.

From Command Prompt:
    Repack.bat opendoja
    Repack.bat star
    Repack.bat build

The rebuilt package is written to:
    ..\Build\Lost_Planet_for_SH_-_SH-03A_Version\

The default and "opendoja" modes apply the Star-to-DoJa compatibility
rewrite needed by OpenDoJA. The "star" and "build" modes keep native Star
bytecode. Every run starts again from the clean patched base JAR.

The build is local and self-contained. It uses:
    ..\The Patch\Lost_Planet.jar as the clean patched base
    ..\Original\Lost_Planet_for_SH_-_SH-03A_Version Untouched.rar for JAM/SP metadata
    ..\tools\iDKStar2.0\bin\star.exe for the official Star emulator
    ..\tools\opendoja-nightly.jar with ..\tools\jdk-26\bin\java.exe for OpenDoJA
    ..\tools\locale_emulator\LEProc.exe for Japanese locale compatibility

No KeitaiWorldLauncher or external 7-Zip installation is used.
