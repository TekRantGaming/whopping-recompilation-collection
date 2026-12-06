# Makes one Windows version of the collection, laid out as its two GitHub releases serve it (src/project.cpp).
#
#   powershell -ExecutionPolicy Bypass -File tools\make_release.ps1 -Version 2.0.0 -Earlier 1.0.8 -EarlierDir <v1.0.8 packages>
#   powershell -ExecutionPolicy Bypass -File tools\make_release.ps1 -Version 2.0.1 -Earlier 2.0.0
#
# Build first: games\sneak_king\build.bat bk-release, games\big_bumpin\build.bat bb-release,
# games\pocketbike_racer\build.bat pr-release and build.bat (the launcher). Writes <Out>\v<Version>\ (Out defaults to
# dist):
#   WhoppingCollection-v<Version>-windows-x64.zip   the players' release (tag v<Version>): the portable launcher with
#                                the three games in its games folder and recomplauncher.json on top. Unzip anywhere;
#                                everything it writes stays in that folder.
#   SHA256SUMS.txt
#   packages\                    the packages release (tag packages-v<Version>, never latest), what the launcher downloads:
#     WhoppingCollection-v<Version>-windows-x64.zip                        the launcher's own update
#     SneakKing-, BigBumpin-, PocketBikeRacer-v<Version>-windows-x64.zip  the games
#     SHA256SUMS.txt
# No game files: each zip holds the program, the ReXGlue SDK's modules, the Visual C++ runtime and the notices, with
# a file list (update-files.txt, third_party\trg-launcher\tools\make_update_files.py), so an update replaces exactly
# the release's files and never the player's (disc files, settings, saves, logs, caches).
# -Earlier names the release before this one, so files it shipped and this one does not are retired; its packages are
# read from <Out>\v<Earlier>\packages unless -EarlierDir says where. The asset names are v1.0.8's, so v1.0.8's updater
# finds this release. The Linux AppImage and tarball come from tools/linux/build_appimage.sh and go in both releases.
param(
  [Parameter(Mandatory)][string]$Version,
  [string]$Earlier = '',
  [string]$EarlierDir = '',
  [string]$Out = ''
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
if (-not $Out) { $Out = Join-Path $root 'dist' }
$tool = Join-Path $root 'third_party\trg-launcher\tools\make_update_files.py'
$crt = 'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Redist\MSVC\14.44.35112\x64\Microsoft.VC143.CRT'
$crtFiles = 'msvcp140.dll', 'msvcp140_atomic_wait.dll', 'vcruntime140.dll', 'vcruntime140_1.dll'
$launcherBuild = Join-Path $root 'build'
# The SDK's modules: loaded by name from beside the game at run time (no import names most of them, so nothing else
# would notice one missing). Every one ships; TracyClient (the profiler) is not used by a release.
$sdkModules = 'SDL3.dll', 'rexapp.dll', 'rexapu.dll', 'rexapu-sdl3.dll', 'rexbase.dll', 'rexfilesystem.dll', 'rexgpu.dll',
  'rexgpu-xenos-d3d12.dll', 'rexgpu-xenos-vulkan.dll', 'rexgpu-xenos-null.dll', 'rexhid.dll', 'rexhid-sdl3.dll',
  'rexhid-xinput.dll', 'rexkernel.dll', 'rexppc.dll', 'rexui.dll', 'rexui-sdl3.dll', 'rexxam.dll', 'rexxbdm.dll'

# The launcher and the three games report the VERSION file's version: it must be this release's.
$fileVersion = (Get-Content (Join-Path $root 'VERSION') -TotalCount 1).Trim()
if ($fileVersion -ne $Version) { throw "VERSION says ${fileVersion}, set it to $Version and rebuild first" }

# Paths an update never writes or deletes (each covers itself and everything inside it).
$gameProtect = @('game', 'addons', 'addons.toml', 'user', 'cache', 'logs', 'fpe.log', 'shader-progress.txt', 'v1-import.txt')
$parts = @(
  @{ Folder = 'WhoppingCollection';
     Files = @((Join-Path $launcherBuild 'whopping_launcher.exe'), (Join-Path $root 'recomplauncher.json'));
     Dirs = @{ 'steam-art' = (Join-Path $root 'docs\steam') };
     Art = @{ 'art\logo.png' = (Join-Path $root 'tools\logo\whopping_logo.png') };
     Protect = @('games', 'save-backups', 'cache', 'whopping.txt', 'whopping.prepared', 'test-userdata', 'Documents') },
  @{ Folder = 'SneakKing'; Id = 'sneak_king'; Build = (Join-Path $root 'games\sneak_king\out\build\bk-release');
     Protect = $gameProtect + 'sneak_king.toml' },
  @{ Folder = 'BigBumpin'; Id = 'big_bumpin'; Build = (Join-Path $root 'games\big_bumpin\out\build\bb-release');
     Protect = $gameProtect + 'big_bumpin.toml' },
  @{ Folder = 'PocketBikeRacer'; Id = 'pocketbike_racer'; Build = (Join-Path $root 'games\pocketbike_racer\out\build\pr-release');
     Protect = $gameProtect + 'pocketbike_racer.toml' }
)
foreach ($p in $parts | Where-Object { $_.Id }) {
  $exe = Join-Path $p.Build "$($p.Id).exe"
  $p.Files = @($exe) + ($sdkModules | ForEach-Object { Join-Path $p.Build $_ })
  # Nothing the SDK put beside the game is left out (a module added in a later SDK must be listed above).
  $unlisted = Get-ChildItem $p.Build -Filter *.dll | Where-Object { $_.Name -notin $sdkModules -and $_.Name -notmatch '^TracyClient' }
  if ($unlisted) { throw "Not listed in `$sdkModules: $($unlisted.Name -join ', ')" }
  # No test aids in a release (the RelWithDebInfo builds have them, BK_DEV_AIDS; the release builds must not).
  if (Test-Path $exe) {
    $text = [Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes($exe))
    if ($text -match 'BK_DEV_PAD|BK_DUMP_SETTINGS') { throw "$($p.Id).exe still has the test aids: build the release preset" }
    if ($text -notmatch [regex]::Escape($Version)) { throw "$($p.Id).exe is not version ${Version}: rebuild it" }
  }
}
foreach ($p in $parts) {
  foreach ($f in $p.Files) { if (-not (Test-Path $f)) { throw "$f is missing: build it first" } }
  if ($p.Art) { foreach ($f in $p.Art.Values) { if (-not (Test-Path $f)) { throw "$f is missing" } } }
}
# The launcher built like ordinary release software: checksum, CFG, CET, a debug record, nothing that looks packed.
& py.exe -3 -I (Join-Path $PSScriptRoot 'check_exe.py') (Join-Path $launcherBuild 'whopping_launcher.exe')
if ($LASTEXITCODE -ne 0) { throw 'the launcher exe failed its release checks' }

$Out = [IO.Path]::GetFullPath($Out)
$top = Join-Path $Out "v$Version"
if (Test-Path $top) { throw "$top already exists" }
$tag = Join-Path $top 'packages'
New-Item -ItemType Directory -Force $tag | Out-Null
$stageRoot = Join-Path $Out "stage\v$Version"
if (Test-Path $stageRoot) { Remove-Item -Recurse -Force $stageRoot }
if ($Earlier -and -not $EarlierDir) { $EarlierDir = Join-Path $Out "v$Earlier\packages" }

foreach ($p in $parts) {
  $stage = Join-Path $stageRoot $p.Folder
  New-Item -ItemType Directory -Force $stage | Out-Null
  foreach ($f in $p.Files) { Copy-Item $f $stage }
  if ($p.Dirs) { foreach ($k in $p.Dirs.Keys) { Copy-Item $p.Dirs[$k] (Join-Path $stage $k) -Recurse } }
  if ($p.Art) {
    foreach ($k in $p.Art.Keys) {
      New-Item -ItemType Directory -Force (Split-Path (Join-Path $stage $k)) | Out-Null
      Copy-Item $p.Art[$k] (Join-Path $stage $k)
    }
  }
  foreach ($f in $crtFiles) { Copy-Item (Join-Path $crt $f) $stage }
  # The notices of what each program is built from.
  $lic = Join-Path $stage 'licenses'
  New-Item -ItemType Directory -Force $lic | Out-Null
  if ($p.Id) {
    Copy-Item (Join-Path $root 'tools\rexglue\win-amd64\licenses\*') $lic -Recurse
  } else {
    Copy-Item (Join-Path $root 'third_party\trg-launcher\LICENSE') (Join-Path $lic 'trg-launcher-LICENSE.txt')
    $deps = Join-Path $launcherBuild '_deps'
    Copy-Item (Join-Path $deps 'trg_imgui_src-src\LICENSE.txt') (Join-Path $lic 'imgui-LICENSE.txt')
    Copy-Item (Join-Path $deps 'trg_sdl2_src-src\LICENSE.txt') (Join-Path $lic 'SDL2-LICENSE.txt')
    Copy-Item (Join-Path $deps 'trg_stb-src\LICENSE') (Join-Path $lic 'stb-LICENSE.txt')
  }
  $zip = Join-Path $tag "$($p.Folder)-v$Version-windows-x64.zip"
  # Each part's own name pattern, as the launcher's updater picks it from the release.
  $pyArgs = @('-3', '-I', $tool, 'package', $stage, '--version', $Version, '--zip', $zip, '--asset', "$($p.Folder)-*-windows-x64.zip")
  foreach ($x in $p.Protect) { $pyArgs += @('--protect', $x) }
  if ($Earlier) {
    $old = Join-Path $EarlierDir "$($p.Folder)-v$Earlier-windows-x64.zip"
    if (-not (Test-Path $old)) { throw "$old is missing: -EarlierDir names the earlier release's packages" }
    $pyArgs += @('--earlier', $old)
  }
  $log = & py.exe @pyArgs 2>&1
  if ($LASTEXITCODE -ne 0) { $log | Select-Object -Last 10; throw "packaging $($p.Folder) failed" }
  "{0,-48} {1,6:N1} MB" -f (Split-Path -Leaf $zip), ((Get-Item $zip).Length / 1MB)
}

# The players' release: the launcher's zip with each game's zip unpacked into games\<id>, exactly as the launcher's
# own download would put it there (its update list included, so game updates work as usual).
$players = Join-Path $stageRoot 'players'
Expand-Archive (Join-Path $tag "WhoppingCollection-v$Version-windows-x64.zip") $players
foreach ($p in $parts | Where-Object { $_.Id }) {
  $unpack = Join-Path $stageRoot "unpack-$($p.Folder)"
  Expand-Archive (Join-Path $tag "$($p.Folder)-v$Version-windows-x64.zip") $unpack
  $dest = Join-Path $players "WhoppingCollection\games\$($p.Id)"
  New-Item -ItemType Directory -Force $dest | Out-Null
  Copy-Item (Join-Path $unpack "$($p.Folder)\*") $dest -Recurse
}
$playersZip = Join-Path $top "WhoppingCollection-v$Version-windows-x64.zip"
& py.exe -3 -I (Join-Path $PSScriptRoot 'zip_folder.py') (Join-Path $players 'WhoppingCollection') $playersZip
if ($LASTEXITCODE -ne 0) { throw 'zipping the players release failed' }
"{0,-48} {1,6:N1} MB  (players: the launcher and the three games)" -f (Split-Path -Leaf $playersZip), ((Get-Item $playersZip).Length / 1MB)

# One SHA256SUMS.txt per release: Windows line ends, two spaces between hash and name. tools/linux/build_appimage.sh,
# given this release folder, adds the Linux files and writes both again.
foreach ($dir in $tag, $top) {
  $sums = Get-ChildItem $dir -File | Where-Object { $_.Extension -in '.zip', '.AppImage', '.xz' } | Sort-Object Name | ForEach-Object {
    "$((Get-FileHash $_.FullName -Algorithm SHA256).Hash.ToLower())  $($_.Name)"
  }
  [IO.File]::WriteAllText((Join-Path $dir 'SHA256SUMS.txt'), (($sums -join "`r`n") + "`r`n"))
}
"Launcher exe SHA-256: $((Get-FileHash (Join-Path $launcherBuild 'whopping_launcher.exe')).Hash.ToLower())"
"Next: tools/linux/build_appimage.sh $Version <appimagetool> $Out, then every file through VirusTotal before anything is published."
