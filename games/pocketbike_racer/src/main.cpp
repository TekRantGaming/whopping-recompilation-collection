// PocketBike Racer for PC: the disc's game (it has no title update), recompiled with the ReXGlue SDK v0.12.0.
//
// The collection launcher (TRG Launcher 2.0, ../../src) installs the player's disc into games/pocketbike_racer, prepares the
// shaders and starts this program with --bk_from_launcher=true.
// It also runs on its own: the settings file, saves, logs and shader cache stay in one folder either way (paths.cpp).

#include <filesystem>
#include <string>

#include <rex/app/title_app.h>
#include <rex/kernel/title_runtime.h>
#include <rex/logging/logger.h>
#include <rex/settings_registry.h>
#include <rex/ui/ui_system.h>

#include "achievement_chime.h"
#include "achievements_export.h"
#include "frame_counter.h"
#include "frame_pacing.h"
#include "game.h"
#include "game_window.h"
#include "generated/default/pocketbike_racer_init.h"
#include "paths.h"
#include "settings.h"
#include "shader_prepare.h"

namespace {

// Exit codes the launchers explain to the player (recomplauncher.json exit_codes).
constexpr rex::i32 kExitNoGameFiles = 4;

std::filesystem::path SettingPath(rex::SettingsRegistry& registry, std::string_view name) {
  auto s = registry.Find(name);
  return s && *s ? std::filesystem::path((*s)->GetText()) : std::filesystem::path();
}

}  // namespace

class PocketBikeRacerApp : public rex::app::TitleApp {
 public:
  PocketBikeRacerApp() : TitleApp("pocketbike_racer", kPPCImageConfig) {}

 protected:
  rex::Result<void> OnConfigure(rex::SettingsRegistry& settings) override {
    bk::KeepTestWindowsBehind();
    bk::HideWindowsFromStart();
    if (auto r = settings.Register(bk::Settings()); !r) return r;
    bk::RegisterAliases(settings);
    bk::ApplyPortableRoot(settings);
    if (auto r = bk::ApplyPortDefaults(settings, BK_TITLE); !r) return r;
    game::ApplyGameDefaults(settings);
    bk::ApplyDerived(settings);
    bk::ApplyFrameRate(settings, game::kPacesAt30);
    registry_ = &settings;
    return TitleApp::OnConfigure(settings);
  }

  rex::Result<void> OnInit() override {
    if (auto r = TitleApp::OnInit(); !r) return r;
    bk::DumpSettings(*registry_);
    bk::LogGpuSettings(*registry_);
    REXLOG_INFO(BK_TAG ": PocketBike Racer {} (ReXGlue {})", BK_VERSION, "0.12.0");
    const std::filesystem::path game = SettingPath(*registry_, "title.game_root");
    std::error_code ec;
    if (game.empty() || !std::filesystem::exists(game / "default.xex", ec)) {
      Refuse(kExitNoGameFiles, "Game files needed",
             "PocketBike Racer needs your own copy of the game. Start it from The Whopping Recompilation Collection's "
             "launcher and install your disc there.");
      return {};
    }
    if (!GetUI().IsHeadless()) bk::StyleAchievementPopUp(GetUI());
    bk::PrepareShaderCache();
    if (bk::PreparingShaders()) {
      (void)registry_->SetText("apu.mute", "true");  // the shader screen is silent
      bk::BeginShaderPreparation();
    } else {
      bk::BringWindowForward(GetUI());
      if (!GetUI().IsHeadless()) bk::AddFrameCounter(GetUI(), *registry_);
      game::OnInit(GetUI(), *registry_);
    }
    return {};
  }

  rex::Result<void> OnTitleLaunch(rex::kernel::TitleRuntime& title) override {
    // Never released: the achievement manager goes with the title and drops its callbacks then.
    if (!achievements_) achievements_ = new rex::ScopeGuard(bk::ListenForAchievements(title.GetAchievementManager()));
    bk::ExportAchievements(title, SettingPath(*registry_, "title.game_root"));  // for the launcher's list
    return TitleApp::OnTitleLaunch(title);
  }

  // After the renderer has closed its shader store: the manifest the launcher checks (shader_prepare.cpp).
  void OnRelease() override {
    TitleApp::OnRelease();
    bk::FinishShaderCache();
  }

 private:
  void Refuse(rex::i32 code, std::string_view heading, std::string_view body) {
    REXLOG_WARN(BK_TAG ": {}: {}", heading, body);
    if (!bk::Settings().from_launcher.Get() && !bk::PreparingShaders())
      GetUI().ShowMessage(rex::MessageType::kError, heading, body);
    rex::app::RequestShutdown(code);
  }

  rex::SettingsRegistry* registry_ = nullptr;
  rex::ScopeGuard* achievements_ = nullptr;
};

REX_TITLE_APP(PocketBikeRacerApp)
