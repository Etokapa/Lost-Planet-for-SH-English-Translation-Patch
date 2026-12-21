# Third-party components

- The original *Lost Planet for SH* game is not included. The patcher needs the original JAM, JAR, and SP to produce a playable output.
- The patcher uses Eclipse Temurin Java; the runtime includes its notices under `patch-runtime/legal`. The exact distribution is recorded in `Java-runtime-release.txt`. See [Eclipse Temurin releases and source archives](https://github.com/adoptium/temurin25-binaries/releases).
- The converter uses components from [OpenDoJa](https://github.com/GrenderG/openDoJa); see the included OpenDoJa license and the matching code under `OpenDoJa/` and `native-client/` in the source archive. The standalone OpenDoJa emulator is a separate download. The public patcher does not package the handset synth data; the software synthesis code retains attribution in its source headers.
- Gson is used by the patcher; see [Gson's Apache 2.0 license](https://github.com/google/gson/blob/main/LICENSE). The compiled dependency's license is included with the patcher.
- Windows runtime and server notices are under `kit/windows-runtime/licenses/` in the player release. The repo source bundle also includes these notices and the original Noto Sans CJK font notice.
