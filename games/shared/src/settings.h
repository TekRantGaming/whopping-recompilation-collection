// The collection's own settings (scope "bk", shared by the three games) and its defaults for SDK settings.
//
// The collection launcher (TRG Launcher 2.0) writes each game's settings file as flat keys from before SDK v0.11
// (bk_frame_rate, bk_invert_x, resolution_scale, swap_post_effect, ...), as v1.0.8 did. RegisterAliases maps each of
// them to its v0.12 name, so the launcher, the settings files players already have and the game agree.

#pragma once

#include <initializer_list>
#include <string>

#include <rex/setting.h>
#include <rex/settings_registry.h>
#include <rex/types.h>

namespace bk {

class BkSettings : public rex::SettingOwner {
 public:
  BkSettings() : SettingOwner("bk") {}

  // The launcher contract (TRG Launcher 2.0, setting_prefix "bk_").
  REX_SETTING(bool, from_launcher, false, "Started by the launcher", rex::kNoSave);
  REX_SETTING(bool, prepare_shaders, false, "Build the shader cache, then exit", rex::kNoSave);
  REX_SETTING(std::string, shader_progress, "", "Where the shader screen reads progress from", rex::kNoSave);

  // Display.
  REX_SETTING(i32, frame_rate, 60, "Frame rate: 30, 60, 120, 144, 165, 240, or 0 for no limit", rex::Range{0, 1000});
  REX_SETTING(bool, show_fps, false, "Frame counter in the corner (F3 shows and hides it)");
  REX_SETTING(bool, log_fps, false, "Log the game's frame rate once a second");

  // Controller (v1.0.8's controller options, the same in all three games: hooks_input.cpp and pad_options.cpp).
  REX_SETTING(bool, invert_x, false, "Turn the right stick round left and right");
  REX_SETTING(bool, invert_y, false, "Turn the right stick round up and down");
  REX_SETTING(i32, stick_sensitivity, 100, "Right stick speed in percent", rex::Range{0, 400});
  REX_SETTING(i32, deadzone, 0, "Stick deadzone in percent", rex::Range{0, 90});
  REX_SETTING(i32, vibration, 100, "Vibration strength in percent", rex::Range{0, 100});
  REX_SETTING(std::string, remap_a, "a", "A button acts as");
  REX_SETTING(std::string, remap_b, "b", "B button acts as");
  REX_SETTING(std::string, remap_x, "x", "X button acts as");
  REX_SETTING(std::string, remap_y, "y", "Y button acts as");
  REX_SETTING(std::string, remap_lb, "lb", "Left bumper acts as");
  REX_SETTING(std::string, remap_rb, "rb", "Right bumper acts as");
  REX_SETTING(std::string, remap_lt, "lt", "Left trigger acts as");
  REX_SETTING(std::string, remap_rt, "rt", "Right trigger acts as");
  REX_SETTING(std::string, remap_start, "start", "Start acts as");
  REX_SETTING(std::string, remap_back, "back", "Back acts as");
  REX_SETTING(std::string, remap_ls, "ls", "Left stick click acts as");
  REX_SETTING(std::string, remap_rs, "rs", "Right stick click acts as");

  // Keyboard and mouse: Sneak King's own mouse look (sneak_king/src/mouse_look.cpp); the other two games use the
  // runtime's mouse to stick (hid.mnk_sensitivity).
  REX_SETTING(f64, mouse_sensitivity, 1.0, "Keyboard and mouse: how fast the mouse turns the camera",
              rex::Range{0.01, 20.0});
  REX_SETTING(bool, mouse_invert_y, false, "Keyboard and mouse: mouse up looks down");

  // Achievement pop ups: the SDK draws them; the chime is the collection's.
  REX_SETTING(bool, achievement_sound, true, "Play the achievement sound");
  REX_SETTING(i32, achievement_volume, 80, "Achievement sound volume in percent", rex::Range{0, 100});

  // The launcher writes a single draw scale; the SDK has one per axis.
  REX_SETTING(i32, resolution_scale, 0, "Draw scale from 720p for both axes (0 keeps the SDK's)", rex::Range{0, 8});
};

BkSettings& Settings();

// Old flat names (the launcher's and SDK v0.10's) for the v0.12 settings.
void RegisterAliases(rex::SettingsRegistry& registry);

// The collection's defaults, written at the title layer so the settings file and the command line still win.
// `title` is the window's title.
rex::Result<void> ApplyPortDefaults(rex::SettingsRegistry& registry, const char* title);

// Values derived from the settings file once it is read (the draw scale).
void ApplyDerived(rex::SettingsRegistry& registry);

// Sets an SDK setting at a layer; a GPU driver's setting (registered when the driver loads) waits for it. Logs a
// refusal.
void SetDefault(rex::SettingsRegistry& registry, rex::SettingLayer layer, const char* name, const char* value);

// Logs the GPU settings the collection sets, as the driver sees them (once the driver has loaded).
void LogGpuSettings(rex::SettingsRegistry& registry);

}  // namespace bk

namespace bk {
// Test builds (BK_DEV_AIDS) with BK_DUMP_SETTINGS=<file>: every registered setting, its value and default, once.
void DumpSettings(rex::SettingsRegistry& registry);
}  // namespace bk
