# Building the collection

One repo holds the launcher and the three games:

| Path | What |
|---|---|
| `src/`, `CMakeLists.txt`, `build.bat` | The launcher (TRG Launcher 2.0 in `third_party/trg-launcher`: Dear ImGui, SDL2, OpenGL) |
| `games/sneak_king`, `games/big_bumpin`, `games/pocketbike_racer` | The three ports (ReXGlue projects) |
| `games/shared/src` | What the three games share: settings, portable paths, the launcher link, shader warm-up, achievements and their chime, the frame counter, frame pacing, the game window, controller options |
| `tools/` | The release script, the Linux scripts, the SDK patch and the source of the collection's logo |
| `docs/steam/` | The Add to Steam artwork, shipped beside the launcher as `steam-art/` |
| `recomplauncher.json` | RecompLauncher's description of the collection (the launcher's `--prepare` and `--play`) |

`third_party/trg-launcher` is TRG Launcher 2.0 on the branch the Angry Birds collection added collections of several
games to (`whopping-collection-v2` merges it with the latest `portable-and-recomplauncher`).

## Requirements

* Windows: Visual Studio 2022 with the C++ tools and its LLVM clang, CMake 3.25+, Ninja, Python 3 with `pefile`.
* The [ReXGlue SDK v0.12.0](https://github.com/rexglue/rexglue-sdk/releases/tag/v0.12.0) release, unpacked to
  `tools/rexglue/win-amd64` (and `tools/rexglue/linux-amd64` for Linux), with the Direct3D 12 module rebuilt with the
  patch in `tools/sdk-patches` (below).
* Linux builds: WSL Ubuntu 24.04 (or any Linux with glibc 2.38 or older) with clang-20, CMake and Ninja, and
  [appimagetool](https://github.com/AppImage/appimagetool/releases) for the AppImage.

## The SDK patch

`tools/sdk-patches/0001-...patch` stops Direct3D 12 shaders giving a negative address from `maxas` and `maxasf`,
which hangs AMD graphics cards (Big Bumpin' and Sneak King use `maxas`; Xenia Canary made the same change). Only
`rexgpu-xenos-d3d12` changes. To rebuild it, apply the patch to the SDK's v0.12.0 source and, from a Visual Studio
x64 prompt with Clang 20 or newer:

```
cmake --preset win-amd64 -DREXGLUE_BUILD_TESTS=OFF
cmake --build out\build\win-amd64 --config Release --target rexgpu-xenos-d3d12
cmake --build out\build\win-amd64 --config RelWithDebInfo --target rexgpu-xenos-d3d12
```

Then copy `out\win-amd64\Release\rexgpu-xenos-d3d12.dll` and `out\win-amd64\RelWithDebInfo\rexgpu-xenos-d3d12rd.dll`
(and its `.pdb`) over the ones in `tools\rexglue\win-amd64\bin`. Its exports are the same as the release's, so the
rest of the SDK is used as released. Linux uses Vulkan, which does not need it.

## The launcher

```
build.bat
```

Output: `build/whopping_launcher.exe`, built for size (`/O1`) with Control Flow Guard and CET. Home's logo ships
beside it as `art/logo.png`, so nothing packed into the exe looks like compressed data to antivirus scores.
`tools/check_exe.py` checks it.

## A game

Each game needs code generated from your own disc (never committed: it is derived from the game):

1. Extract the disc image into `games/<game>/assets` (the folder that holds `default.xex`).
2. Run the codegen: `tools\rexglue\win-amd64\bin\rexglue.exe codegen <game>_manifest.toml` in `games/<game>`.
3. Build: `games/<game>/build.bat <short>-release`, where short is `bk` (Sneak King), `bb` (Big Bumpin') or `pr`
   (PocketBike Racer).

Output: `games/<game>/out/build/<short>-release/<game>.exe` and the SDK's modules beside it.

## The folder players get

```
whopping_launcher.exe          the launcher (portable: everything it writes stays in this folder)
recomplauncher.json
art/logo.png                   Home's logo
steam-art/                     cover.png, wide.png, hero.png, logo.png, icon.png (from docs/steam)
licenses/
games/sneak_king/              sneak_king.exe, SDL3.dll and the SDK's rex*.dll modules, licenses/
games/big_bumpin/              big_bumpin.exe, ...
games/pocketbike_racer/        pocketbike_racer.exe, ...
```

Each game folder also holds the Visual C++ runtime DLLs and its update list (`update-files.txt`). The launcher
installs each disc into `games/<game>/game`, and keeps each game's settings in `games/<game>/<game>.toml`, its saves
in `games/<game>/user`, its logs in `games/<game>/logs` and its shader cache in `games/<game>/cache`. No game files
are ever in a release.

## Releases

1. Set `VERSION`, then build the three games' release presets and the launcher.
2. `tools\make_release.ps1 -Version X -Earlier <previous>` writes `dist\vX`: the players' zip
   `WhoppingCollection-vX-windows-x64.zip` for the release tagged `vX`, and in `packages\` the launcher's downloads
   (its own update and `SneakKing-`, `BigBumpin-` and `PocketBikeRacer-vX-windows-x64.zip`) for the release tagged
   `packages-vX`, with `SHA256SUMS.txt` in each. `-Earlier` retires files the previous version shipped and this one
   does not (`-EarlierDir` when its packages are not in `dist`).
3. Linux, in WSL: `tools/linux/build_linux.sh`, then `tools/linux/build_appimage.sh X <appimagetool> <dist>`, which
   adds the AppImage and `.tar.xz` to both release folders and writes both `SHA256SUMS.txt` again.
4. Publish `packages-vX` first (never marked latest), then `vX` as latest.

## Developer aids

Release builds leave them out; the RelWithDebInfo presets (`bk-relwithdebinfo`, `bb-relwithdebinfo`,
`pr-relwithdebinfo`) build them (`BK_DEV_AIDS`). `BK_DEV_PAD` then plays a scripted controller
("seconds:button,..."), `BK_DUMP_SETTINGS` lists every SDK setting, and `BK_TEST_BACKGROUND=1` keeps a test run's
window from taking the screen. The launcher's `--screenshot`, `--view`, `--test-install` and
`WHOPPING_RELEASE_SERVER` are for tests too.
