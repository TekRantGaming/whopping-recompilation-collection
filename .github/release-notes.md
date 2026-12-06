## Downloads

- **Windows:** WhoppingCollection-v2.0.0-windows-x64.zip
- **Linux and Steam Deck:** WhoppingCollection-v2.0.0-linux-x86_64.AppImage (or the `.tar.xz` of the same files)
- Already playing v1.0.8? Update from inside the launcher. Your installed games, settings and saves are kept.

No game files are included: you need your own Xbox 360 discs of Sneak King (title ID `4D538802`), Big Bumpin' (`4D538801`) and PocketBike Racer (`4D538803`). Getting started is in the [README](https://github.com/TekRantGaming/whopping-recompilation-collection#readme).

A rebuild of all three games on the ReXGlue SDK v0.12.0.

### New
- **No shader stutter**: each game's shaders are built on your PC, for your graphics card, straight after setup (up to two minutes, out of sight: the game window doesn't appear). They are checked before every start and built again if anything has damaged them.
- **Fully portable**: everything (game files, settings, saves, logs, caches) stays in the folder you unzip, or beside the AppImage on Linux. Nothing goes in AppData, Documents or your home folder.
- **Linux and Steam Deck**: the AppImage, and now a `.tar.xz` of the same files. Needs glibc 2.38 or newer (Ubuntu 24.04, Fedora 39, SteamOS 3.6, Bazzite).
- **RecompLauncher** support (`recomplauncher.json` is in the release), with a tile for each of the three games.
- **Frame counter**: shows the game's frame rate in the corner. Turn it on in Display, or press **F3** while you play.
- The licences of everything the collection is built from are in the `licenses` folders.

### Changed
- **Upscaler removed**: ReXGlue SDK v0.12 has no AMD FSR 1 or NVIDIA NIS, so the Upscaler setting is gone. One **Resolution** setting (720p, 1080p, 1440p, 4K or your screen) now sets the size the game is drawn at, and FXAA and texture filtering are still there.
- **Achievement pop-ups** are now the SDK's in-game pop-up with the TRG chime (sound and volume in the launcher's settings).
- Your saves now live in the collection's folder (`games\sneak_king\user`, `games\big_bumpin\user` and `games\pocketbike_racer\user`) instead of `Documents`.
- The AMD graphics card fix from v1 (no more "graphics lost" in Big Bumpin' and Sneak King) is carried over to the new SDK.

### Coming from v1.0.8
Update from the v1.0.8 launcher as usual: it installs v2.0 into the same folder and restarts into the new launcher. Your installed games and settings stay where they are, and your saves are copied in from `Documents\sneak_king`, `Documents\big_bumpin` and `Documents\pocketbike_racer` (the old copy is left as it was). On Linux, the AppImage moves your installed games from `~/.local/share` into the `whopping_collection` folder beside it the first time it starts, and copies your settings and saves there (the old copies are left as they were).

You can also download v2.0 fresh: unzip it to a new folder and press **Play** on each game.

### Antivirus false positives
Version 2.0 scans clean. Some antivirus programs that are not up to date may still flag whopping_launcher.exe as malware. This is a false positive: older machine learning detections can mistake parts of a program, such as its updater, for something harmful. The fix is to update your antivirus to its latest version.

If you use Kaspersky and cannot update it, Kaspersky's free online check (OpenTIP) shows the file is safe.

Clean scans for this release:
- whopping_launcher.exe: [VirusTotal](https://www.virustotal.com/gui/file/c688c6c3ba531af7f9e3c32919e56efbfd324f7b35ae5bb58a382d6514486561?nocache=1), [Kaspersky OpenTIP](https://opentip.kaspersky.com/C688C6C3BA531AF7F9E3C32919E56EFBFD324F7B35AE5BB58A382D6514486561/?tab=upload)
- WhoppingCollection-v2.0.0-windows-x64.zip, the launcher package in packages-v2.0.0: [VirusTotal](https://www.virustotal.com/gui/file/90f916278f7f177d216bcaef18e5349cd2f6f07c76df25762aa7b020dc4091b6?nocache=1)

### SHA-256
- `WhoppingCollection-v2.0.0-windows-x64.zip`: `90f12dd2013725c660ee8b7093935676c21c64d4d89c4f314b23e65b277b84bb`
- `WhoppingCollection-v2.0.0-linux-x86_64.AppImage`: `7fd1cc6a4b67941ff096214e99863256d05cf386f0194fa24e95215634e92521`
- `WhoppingCollection-v2.0.0-linux-x86_64.tar.xz`: `4c24b310d0fdbfd3cbe3f3400da9d31b14ad5528aa00dc77b976d79ec0a21bfa`

The same hashes are in `SHA256SUMS.txt` in the release.

Bug reports and news: [TekRantGaming Discord](https://discord.gg/8eakYSvBZS)
