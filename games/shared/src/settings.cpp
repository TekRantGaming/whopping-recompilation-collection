#include "settings.h"

#include <string>
#include <utility>

#include <rex/logging/logger.h>
#include <rex/utility.h>

namespace bk {

BkSettings& Settings() {
  static BkSettings settings;
  return settings;
}

namespace {

// An old name the SDK does not already know (as a setting or as one of its own aliases).
void Alias(rex::SettingsRegistry& registry, const std::string& old_name, const std::string& new_name) {
  if (registry.IsAlias(old_name)) return;
  if (auto found = registry.Find(old_name); found && *found) return;
  registry.AddAlias(old_name, new_name);
}

}  // namespace

void RegisterAliases(rex::SettingsRegistry& registry) {
  // The collection's own keys, as the launcher writes them (setting_prefix "bk_").
  for (const auto* s : Settings().GetOwnedSettings()) {
    std::string name = s->GetName();  // "bk.frame_rate"
    const auto dot = name.find('.');
    const std::string member = dot == std::string::npos ? name : name.substr(dot + 1);
    Alias(registry, "bk_" + member, "bk." + member);
  }
  // SDK settings the launcher writes under their pre v0.11 names, and v1.0.8's settings that have gone.
  static const std::pair<const char*, const char*> kOld[] = {
      {"resolution_scale", "bk.resolution_scale"},
      {"swap_post_effect", "gpu.xenos.swap_post_effect"},
      {"anisotropic_override", "gpu.anisotropic_override"},
      {"present_letterbox", "gpu.xenos.present_letterbox"},
      {"d3d12_allow_variable_refresh_rate_and_tearing", "gpu.d3d12.allow_tearing"},
      {"vulkan_allow_present_mode_immediate", "gpu.vulkan.allow_present_mode_immediate"},
      {"vulkan_allow_present_mode_mailbox", "gpu.vulkan.allow_present_mode_mailbox"},
      {"vulkan_allow_present_mode_fifo_relaxed", "gpu.vulkan.allow_present_mode_fifo_relaxed"},
      {"license_mask", "kernel.license_mask"},
      {"user_language", "kernel.user_language"},
      {"video_mode_width", "ui.video_mode_width"},
      {"video_mode_height", "ui.video_mode_height"},
      {"video_mode_refresh_rate", "ui.video_mode_refresh_rate"},
      {"render_target_path_d3d12", "gpu.d3d12.render_target_path"},
      {"render_target_path_vulkan", "gpu.vulkan.render_target_path"},
      {"audio_mute", "apu.mute"},
      {"mnk_mode", "hid.mnk_mode"},
      {"mnk_mouse", "hid.mnk_mouse"},
      {"mnk_sensitivity", "hid.mnk_sensitivity"},
      // v1.0.8's guest vertical blank switch: the frame pacing owns it now (frame_pacing.cpp).
      {"vsync", ""},
      {"d3d12_submit_on_primary_buffer_end", ""},
      {"vulkan_submit_on_primary_buffer_end", ""},
      {"readback_resolve", ""},      // set per game by its own defaults
      {"present_effect", ""},        // removed in v0.12 (bilinear is the only scaler)
      {"bk_render_quality", ""},     // v1.0.8's upscaler modes, gone with the upscalers
      {"bk_achievement_toasts", ""},  // v1.0.8 drew its own pop up; v0.12's is the SDK's
      {"draw_resolution_scale_x", ""},  // v1.0.8's render quality wrote these as defaults only
      {"draw_resolution_scale_y", ""},
  };
  for (const auto& [old_name, new_name] : kOld) Alias(registry, old_name, new_name);
}

void SetDefault(rex::SettingsRegistry& registry, rex::SettingLayer layer, const char* name, const char* value) {
  if (auto r = registry.SetText(layer, name, value); !r) REXLOG_WARN(BK_TAG ": could not set {} = {}", name, value);
}

void LogGpuSettings(rex::SettingsRegistry& registry) {
  static const char* const kNames[] = {
      "gpu.vsync", "gpu.d3d12.submit_on_primary_buffer_end", "gpu.vulkan.submit_on_primary_buffer_end",
      "gpu.xenos.readback_resolve", "gpu.d3d12.render_target_path", "gpu.vulkan.render_target_path",
      "gpu.resolution_scale_x", "gpu.xenos.swap_post_effect"};
  std::string line;
  for (const char* name : kNames) {
    auto s = registry.Find(name);
    if (!s || !*s) continue;
    line += std::string(line.empty() ? "" : ", ") + name + " " + (*s)->GetText();
  }
  REXLOG_INFO(BK_TAG ": {}", line);
}

rex::Result<void> ApplyPortDefaults(rex::SettingsRegistry& registry, const char* title) {
  using rex::SettingLayer;
  static const std::pair<const char*, const char*> kDefaults[] = {
      // Prepared shaders are kept beside the game (portable), under cache/.
      {"app.cache_root", "{app.root}/cache"},
      // Wait for a shader the first time it is seen rather than skipping the draw: nothing goes missing, and the
      // prepared cache makes it a one time pause.
      {"gpu.xenos.async_shader_compilation", "false"},
      // The games are 720p: report that whatever the window size (v1.0.8's render_quality.cpp did the same: a
      // window under 720 lines made the game draw at 640 x 480).
      {"ui.video_mode_width", "1280"},
      {"ui.video_mode_height", "720"},
      // FXAA on by default, as in v1.0.8 (the launcher's Graphics page turns it off).
      {"gpu.xenos.swap_post_effect", "fxaa"},
      // F3 is the frame counter's (frame_counter.cpp). The SDK's debug overlay also wants it, and a key runs only the
      // first overlay bound to it, which is the SDK's: unbound here, it is left on no key.
      {"ui.bind.debug", ""},
  };
  for (const auto& [name, value] : kDefaults) {
    if (auto r = registry.SetText(SettingLayer::kTitle, name, value); !r)
      REXLOG_WARN(BK_TAG ": could not set the default {} = {}", name, value);
  }
#if defined(__linux__)
  // Linux (Vulkan): host render targets. The default, fragment shader interlock, ran Sneak King at about 19 frames a
  // second on a ROG Ally against 30 (v1.0.6, 26 Oct 2026).
  SetDefault(registry, SettingLayer::kTitle, "gpu.vulkan.render_target_path", "fbo");
#endif
  if (auto r = registry.SetText(SettingLayer::kTitle, "ui.title", title); !r)
    REXLOG_WARN(BK_TAG ": could not set the window title");
  return {};
}

void ApplyDerived(rex::SettingsRegistry& registry) {
  // One draw scale for both axes, as the launcher's Resolution row writes it.
  static rex::ScopeGuard watch = Settings().resolution_scale.Bind([&registry](const i32& scale) {
    if (scale <= 0) return;
    const std::string text = std::to_string(scale);
    (void)registry.SetText(rex::SettingLayer::kFile, "gpu.resolution_scale_x", text);
    (void)registry.SetText(rex::SettingLayer::kFile, "gpu.resolution_scale_y", text);
  });
}

}  // namespace bk

#include <cstdlib>
#include <fstream>

namespace bk {

void DumpSettings(rex::SettingsRegistry& registry) {
#if BK_DEV_AIDS
  const char* file = std::getenv("BK_DUMP_SETTINGS");
  if (!file || !*file) return;
  std::ofstream out(file, std::ios::binary | std::ios::trunc);
  for (const rex::SettingBase* s : registry.Enumerate())
    out << s->GetName() << " = " << s->GetText() << "    (default " << s->GetDefaultText() << ")\n";
#else
  (void)registry;
#endif
}

}  // namespace bk
