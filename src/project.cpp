// The Whopping Recompilation Collection's launcher, a TRG Launcher 2.0 project (trg-launcher/launcher2): everything
// specific to the collection is in this one file. See trg-launcher/launcher2/README.md.
//
// Three games, three discs: Sneak King, Big Bumpin' and PocketBike Racer, each its own program in games/<id>.
//
// Portable: the launcher, the games and everything they write stay in the launcher's folder (Windows) or in a
// whopping_collection folder beside the AppImage (Linux). Under RecompLauncher everything goes in its data folder
// instead, and its --prepare and --play modes are used (recomplauncher.json).

#include <trg/hub.h>

#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shlobj.h>
#endif

namespace {

namespace fs = std::filesystem;

constexpr const char* kGameIds[] = {"sneak_king", "big_bumpin", "pocketbike_racer"};

// --- Players coming from v1.0.8 ---
//
// Windows: v1.0.8's updater installs this release over the v1.0.8 folder (it copies the program files beside
// whopping_launcher.exe in the new zip, this launcher, and restarts it); the launcher then brings each installed
// game's program up to this version from packages-v<version>. The installed discs and each game's settings file are
// already where v2 keeps them (games\<id>\game and games\<id>\<id>.toml). Once, before the launcher starts, for each
// installed game:
//  - v1.0.8's saves are COPIED in from Documents\<id> (left as they are) to games\<id>\user, when this copy has none;
//  - v1.0.8's runtime files (rexruntime.dll, rexgpu-xenos.dll) go.
//
// Linux: v1.0.8 kept its data in the home folder: the launcher's in $XDG_DATA_HOME/whopping_collection (its settings,
// the installed discs, save backups) and each game's settings and saves in $XDG_DATA_HOME/<id>. Its updater replaces
// the AppImage with this one, whose data is beside it (whopping_collection). Once, while that folder has no launcher
// settings yet:
//  - the installed discs are MOVED in (renamed: they are large; copied only across drives, then the old copy goes);
//  - the launcher's settings, the save backups, each game's settings file and its saves are COPIED in, the originals
//    left as they are.
//
// Never under RecompLauncher, whose data folder is its own. What happened is written to games/<id>/v1-import.txt.

// A profile folder (B13EBABEBABEBABE and the like): 16 hex digits.
bool IsProfileFolder(const fs::path& p) {
  const std::string n = p.filename().string();
  if (n.size() != 16 || n == "0000000000000000") return false;
  for (char c : n)
    if (!std::isxdigit(static_cast<unsigned char>(c))) return false;
  return true;
}

bool HasSaves(const fs::path& user) {
  std::error_code ec;
  for (auto it = fs::directory_iterator(user, ec); !ec && it != fs::directory_iterator(); it.increment(ec))
    if (IsProfileFolder(it->path())) return true;
  return false;
}

// Copies v1.0.8's profile folders from `from` into `user` when `user` has none; notes it in `done`.
void CopySaves(const fs::path& from, const fs::path& user, std::string& done) {
  std::error_code ec;
  if (from.empty() || !fs::is_directory(from, ec) || HasSaves(user)) return;
  for (auto it = fs::directory_iterator(from, ec); !ec && it != fs::directory_iterator(); it.increment(ec)) {
    if (!IsProfileFolder(it->path())) continue;  // the profile's saves; not v1.0.8's logs or shader cache
    std::error_code e;
    fs::create_directories(user / it->path().filename(), e);
    fs::copy(it->path(), user / it->path().filename(), fs::copy_options::recursive | fs::copy_options::skip_existing,
             e);
    done += (e ? "could not copy " : "saves copied from ") + it->path().u8string() + "\n";
  }
}

void WriteReport(const fs::path& game, const std::string& done) {
  std::ofstream(game / "v1-import.txt") << "The Whopping Recompilation Collection " PROJECT_VERSION
                                           ": moving in from v1.0.8\n"
                                        << (done.empty() ? std::string("nothing from v1.0.8 to move\n") : done);
}

bool UnderRecompLauncherEnv() {
  const char* rl = std::getenv("RECOMPLAUNCHER");
  return rl && *rl;
}

#if defined(_WIN32)
fs::path DocumentsFolder() {
  // Test aid: a stand-in for Documents, so the move can be tested without the real one.
  if (const char* test = std::getenv("BK_TEST_V1_DOCUMENTS"); test && *test) return fs::u8path(test);
  PWSTR docs = nullptr;
  fs::path out;
  if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Documents, 0, nullptr, &docs)) && docs) out = fs::path(docs);
  CoTaskMemFree(docs);
  return out;
}

void MigrateFromV1() {
  if (UnderRecompLauncherEnv()) return;
  wchar_t exe[MAX_PATH];
  if (!GetModuleFileNameW(nullptr, exe, MAX_PATH)) return;
  const fs::path root = fs::path(exe).parent_path(), docs = DocumentsFolder();
  for (const char* id : kGameIds) {
    std::error_code ec;
    const fs::path game = root / "games" / id;
    if (fs::exists(game / "v1-import.txt", ec) || !fs::exists(game, ec)) continue;  // done before, or not installed
    std::string done;
    CopySaves(docs.empty() ? fs::path() : docs / id, game / "user", done);
    for (const char* f : {"rexruntime.dll", "rexgpu-xenos.dll", "rexruntime.dll.old", "rexgpu-xenos.dll.old"})
      if (fs::remove(game / f, ec)) done += std::string("removed v1.0.8's ") + f + "\n";
    WriteReport(game, done);
  }
}
#else
std::string Env(const char* name) {
  const char* v = std::getenv(name);
  return v && *v ? std::string(v) : std::string();
}

// Moves a folder: a rename, or a copy and then the old one removed when the two are on different drives.
bool MoveFolder(const fs::path& from, const fs::path& to) {
  std::error_code ec;
  fs::create_directories(to.parent_path(), ec);
  fs::rename(from, to, ec);
  if (!ec) return true;
  ec.clear();
  fs::copy(from, to, fs::copy_options::recursive, ec);
  if (ec) {
    std::error_code e;
    fs::remove_all(to, e);
    return false;
  }
  fs::remove_all(from, ec);
  return true;
}

void MigrateFromV1() {
  if (UnderRecompLauncherEnv()) return;
  // This launcher's folder (games.cpp's LauncherDir, portable): beside the AppImage, or in the unpacked folder.
  fs::path here;
  if (const std::string appimage = Env("APPIMAGE"); !appimage.empty())
    here = fs::u8path(appimage).parent_path() / "whopping_collection";
  else if (const std::string appdir = Env("APPDIR"); !appdir.empty())
    here = fs::u8path(appdir) / "whopping_collection";
  else
    return;
  const std::string home = Env("HOME");
  const fs::path data = !Env("XDG_DATA_HOME").empty() ? fs::u8path(Env("XDG_DATA_HOME"))
                                                      : fs::u8path(home.empty() ? "." : home) / ".local/share";
  const fs::path old = data / "whopping_collection";
  std::error_code ec;
  if (fs::exists(here / "whopping.txt", ec) || !fs::is_directory(old, ec)) return;  // done, or nothing from v1.0.8
  fs::create_directories(here, ec);
  if (fs::exists(old / "whopping.txt", ec)) fs::copy_file(old / "whopping.txt", here / "whopping.txt", ec);
  if (fs::is_directory(old / "save-backups", ec) && !fs::exists(here / "save-backups", ec))
    fs::copy(old / "save-backups", here / "save-backups", fs::copy_options::recursive, ec);
  for (const char* id : kGameIds) {
    const fs::path game = here / "games" / id;
    if (fs::exists(game / "v1-import.txt", ec)) continue;
    std::string done;
    const fs::path disc = old / "games" / id / "game";
    if (fs::is_directory(disc, ec) && !fs::exists(game / "game", ec))
      done += (MoveFolder(disc, game / "game") ? "game files moved from " : "could not move the game files from ") +
              disc.u8string() + "\n";
    const fs::path user = data / id, settings = user / (std::string(id) + ".toml");
    if (fs::exists(settings, ec) && !fs::exists(game / settings.filename(), ec)) {
      fs::create_directories(game, ec);
      done += (fs::copy_file(settings, game / settings.filename(), ec) ? "settings copied from "
                                                                         : "could not copy the settings from ") +
              settings.u8string() + "\n";
    }
    CopySaves(user, game / "user", done);
    if (done.empty() && !fs::exists(game, ec)) continue;  // this game was never installed
    fs::create_directories(game, ec);
    WriteReport(game, done);
  }
}
#endif

trg::hub::ProjectConfig Whopping() {
  using trg::hub::GameInfo;
  using trg::hub::InstallSource;

  trg::hub::ProjectConfig p;
  p.name = "The Whopping Recompilation Collection";
  p.id = "whopping";
  p.version = PROJECT_VERSION;  // from CMake (the VERSION file)
  p.home_line = "All 3 games in one collection";
  p.about = "One launcher for the three Burger King Xbox 360 games: Sneak King, Big Bumpin' and PocketBike Racer. "
            "Each game is a native PC recompilation and needs your own disc.";
  p.made_by = "Blitz Games for King Games, 2006";
  p.region = "USA (NTSC)";
  // Home's logo ships beside the launcher (tools/logo/whopping_logo.png, as art/logo.png): packed into the exe it
  // raised the antivirus scores of the other v2 launchers.
  p.logo_file = "art/logo.png";

  // Art: picked on each game's SteamGridDB page (https://www.steamgriddb.com/game/<id>). Open an image there and
  // copy the part of its address after https://cdn2.steamgriddb.com/. Other images on those pages, for swapping:
  //   Sneak King grids   b6b28486cb0a1675344ad86a6f7158ed.jpg, ac5e37a014b907541cc5964917631b0b.png,
  //                      c1a95432b61cbb80a437ae43e2851c68.jpg; hero 24648affebbc9bd26c25ca2204036b60.jpg
  //   Big Bumpin' grids  9614aed0f74fc5c205ab85c5819c0d88.png, f339455964a1d9e602cebb370b310783.png,
  //                      8569199a7cbd506df106d3bfda2e21e3.png; hero 5dd808ef0d37652165522bd8b73b795e.jpg
  //   PocketBike grids   9c530a4028d8196f9b88e305b978a50c.png, 628612ad1d84ed962e68713df78c81d7.jpg;
  //                      hero 6648cb0e60b6ebcb33f638831097eb8b.jpg
  // The disc facts come from the images v2 was made and tested with, and their default.xex.
  GameInfo sneak_king = {
      "sneak_king", "Sneak King", "sneak_king.exe", "SneakKing", 0x4D538802,
      ImVec4(0.93f, 0.62f, 0.10f, 1.0f), "Deliver the goods without being seen.", InstallSource::kDisc,
      5315547, "grid/1acc3f304807556a4aa25c38b681210b.png", "hero/77161957d9238f826b23a955f6a0b5ce.png",
      "logo/27c3025bb610524e6fc37870205dd0e7.png",
      "0.0.0.70", "Sneak King (USA).iso", "7,825,162,240 bytes", "FF275180AA89968F37C40658352161FF636C3957",
      "C30724EBCC2DB721B601B6BF79C9348E", "069B5905", "5D787B9D", "about 1.6 GB"};
  sneak_king.own_mouse_look = true;  // its mouse_look.cpp turns the camera itself
  GameInfo big_bumpin = {
      "big_bumpin", "Big Bumpin'", "big_bumpin.exe", "BigBumpin", 0x4D538801,
      ImVec4(0.90f, 0.22f, 0.20f, 1.0f), "Bumper car battles at the fair.", InstallSource::kDisc,
      5315548, "grid/2030310c6edc8298f0c3765834d0636e.png", "hero/ccfc2d538ddff519d893a6b966a1c4f1.png",
      "logo/1c555091db0a110c5f994d8f1866571e.png",
      "0.0.0.70", "Big Bumpin' (USA).iso", "7,825,162,240 bytes", "51FBF8E78A25D466295568FBE9752C7070961779",
      "9BA7CD5F4B589A80A6C5E876F4A2B26E", "0D2B2716", "56F9F46F", "about 2.0 GB"};
  GameInfo pocketbike = {
      "pocketbike_racer", "PocketBike Racer", "pocketbike_racer.exe", "PocketBikeRacer", 0x4D538803,
      ImVec4(0.18f, 0.48f, 0.90f, 1.0f), "Tiny bikes, big races.", InstallSource::kDisc,
      5315546, "grid/a738df772803bc3aa4c117a55b197b71.jpg", "hero/bed402ffececc1f61e200943dc38b89d.png",
      "logo/59ff15c69ad138635326c3f8267af16e.png",
      "0.0.0.70", "PocketBike Racer (USA).iso", "7,825,162,240 bytes", "6A801254B1691717445253A1F4E068115F16F7B9",
      "FA5A17171280CE21AFD58B7EB5F7035A", "A2F832A7", "346E875D", "about 1.2 GB"};

  // Shaders are built on the player's PC: each game plays a short walk through its menus and into play, hidden and
  // muted, with a throwaway save folder (games/shared/src/shader_prepare.cpp and each game's warmup.cpp), then writes
  // a manifest the launcher checks before every Play.
  // The frame counter (games/shared/src/frame_counter.cpp): F3 shows and hides it while playing, as in v1.0.8.
  const trg::hub::ExtraSection frame_counter{
      "Display", nullptr,
      {trg::hub::ExtraToggle{"Frame counter", "Shows the game's frame rate in the corner. F3 shows and hides it while "
                             "you play.", "show_fps", false}}};
  for (GameInfo* g : {&sneak_king, &big_bumpin, &pocketbike}) {
    g->console_frame_rate = 30;  // all three ran at 30 on the Xbox 360
    g->prepares_shaders = true;
    g->verifies_shaders = true;
    g->shader_args = {"--app.user_root={dir}/cache/shader-warmup", "--ui.fullscreen=false",
                      "--ui.window_width=640", "--ui.window_height=360"};
    g->extra_sections = {frame_counter};
  }
  p.games = {sneak_king, big_bumpin, pocketbike};

  // Releases: vX for players, packages-vX for the launcher's downloads (launcher2/README.md). The names are v1.0.8's,
  // so its updater finds this release.
  p.repo = "TekRantGaming/whopping-recompilation-collection";
  p.packages_tag_prefix = "packages-v";
  p.launcher_zip = "WhoppingCollection";
  p.launcher_exe = "whopping_launcher";
  p.linux_data_folder = "whopping_collection";

  // The game side (games/shared/src): settings start with bk_, --bk_from_launcher=true turns on return to launcher.
  p.setting_prefix = "bk_";
  p.from_launcher_flag = "--bk_from_launcher=true";
  p.test_background_env = "BK_TEST_BACKGROUND";
  p.release_server_env = "WHOPPING_RELEASE_SERVER";
  p.frame_rates = {"30", "60", "120", "144", "165", "240", "0"};  // v1.0.8's
  p.features.output_resolution = true;    // one Resolution row: what the game draws at and shows (owner, Dec 2026)
  p.features.render_quality = false;      // no upscaler modes: SDK v0.12 has no FSR or NIS (owner, Dec 2026)
  p.features.upscaler = false;
  p.features.controller_options = true;   // v1.0.8's: invert, sensitivity, deadzone, vibration, remapping (pad.cpp)
  p.features.keyboard_mouse = true;       // v1.0.8's, with Sneak King's own mouse look
  p.features.achievement_toasts = false;  // the SDK's own achievement pop up...
  p.features.achievement_chime = true;    // ...with the TRG chime (games/shared/src/achievement_chime.cpp)

  p.discord_url = "https://discord.gg/8eakYSvBZS";
  // Add to Steam: the collection's own artwork (docs/steam) ships beside the launcher in steam-art/.
  p.steam_art_base = "steam-art/";

  p.portable = true;
  p.recomplauncher = true;
  return p;
}

}  // namespace

int main(int argc, char** argv) {
  MigrateFromV1();
  return trg::hub::Run(Whopping(), argc, argv);
}
