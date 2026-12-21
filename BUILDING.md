# Building from source

The 1.0.0 source archive is the repo tree. It contains the Windows C++ port, Go server, patcher, localization editor and catalogs, conversion and preservation tools, and the source for the converter's OpenDoJa components. It does not contain original games, saves, full patched game archives, a phone SDK, or a private build cache.

## Build the engine and server

On Windows, install MSVC x64 with the Windows SDK, CMake 3.25 or newer, and Ninja. From an x64 Visual Studio developer shell:

```powershell
cmake -S native-engine -B native-engine/build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build native-engine/build --target lost-planet-windows compile_ui
./server/build.ps1
```

CMake fetches the pinned engine dependencies. The engine compiles without a game copy; to play, give it an asset directory produced by the release patcher. The Go server build fetches its pinned Go toolchain if missing.

For reference tests that use an extracted game, pass `-OriginalGame <directory>` or set `LPSH_ORIGINAL_GAME`.

## Rebuild the release kit

This maintainer workflow is **not** a one-command build from a fresh clone: the deltas depend on a private authoring baseline. Use the distributed patcher if you only need to make a playable copy from your three files.

- Supply your own clean SH-03A fixture at the root as `Lost_Planet_for_SH_-_SH-03A_Version.zip`, with the original internal directory layout. Supply the maintainer's resource baseline privately at `The Patch/Lost_Planet.jar`. It is not the same as the clean JAR and is not distributed in the source archive.
- Supply a local developer converter dependency at `tools/lost-planet-native.jar`. Its required Java packages are listed in `patcher/build.ps1`; only class files from those packages are copied into the release tool. Its project sources are under `native-client` and `OpenDoJa`. The public package excludes the handset audio tables.
- Build `tools/lpsh-localization-tool.jar` using `LocalizationTool/build.ps1` with a JDK under `tools/jdk-26`. This fetches ASM 9.8 if missing. The English catalog is `Localization/en-US.po`; Windows UI and gameplay catalogs are under `native-engine/locales`.
- Stage a Windows runtime and asset manifest using the existing `native-engine` build workflow, then run `./patcher/build.ps1 -ReleaseVersion 1.0.0 -JdkRoot <Temurin JDK path> -WindowsRuntime <staged Windows folder>`. Temurin JDK 25 or newer is required for a release runtime. Release builds use table-free software synthesis instead of native handset tables.
- Verify the ZIP with `./patcher/test.ps1 -Package <zip> -Gameplay -Network -OpenDoJa <v0.2.6-jar>`. Network checks are loopback; test Internet routing and real phones separately.

`release/prepare.ps1` assembles the versioned source and player archives, checks package contents, and writes checksums when run from the maintainer workspace.
