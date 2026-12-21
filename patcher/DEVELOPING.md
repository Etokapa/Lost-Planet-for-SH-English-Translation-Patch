# Standalone patcher

Run `./patcher/build.ps1` from the workspace to make the standalone ZIP.
It reads the clean SH-03A ZIP, localization sources, preservation transforms,
and the current unpacked Windows release. The clean ZIP is an authoring
fixture only: the shipped patcher requires separate JAM, JAR and SP files.
Neither the patched baseline nor the developer Java client is shipped.

The release builder verifies every recursive JAR delta against its intended
payload before packaging. Unchanged archive entries are copied from the
player's verified input. Windows conversion uses the patched resource
baseline reconstructed in staging plus the current authored overrides.
The Windows launcher is copied from the pinned release, so its online
compatibility remains governed by its engine and gameplay asset hashes.

Run `./patcher/test.ps1 -Package <zip> -Gameplay -Network -OpenDoJa <v0.2.6-jar>`
for fresh extraction, input/scratchpad validation, split-screen play,
independent-save loopback online co-op, and stock OpenDoJa startup through
the generated Play.cmd and bundled Java runtime. The official emulator JAR
is a test input, not bundled with the patcher. Run
Star SDK save/load and handset installation separately on configured
equipment. The loopback check does not validate public internet routing.
