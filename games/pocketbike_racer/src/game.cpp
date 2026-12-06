#include "game.h"

#include "settings.h"

namespace game {

void ApplyGameDefaults(rex::SettingsRegistry& registry) {
  // The game measures the scene's brightness on the CPU from a resolved render target; without the resolve read back
  // to guest memory it reads nothing and turns the exposure all the way up (the fantasy track and others were washed
  // out white; pausing, which stops the measurement, looked right). "fast" reads the previous frame's resolve and kept
  // 60 frames a second; "full" stalls the GPU (11). v1.0.8's default; one setting for both drivers in v0.12.
  bk::SetDefault(registry, rex::SettingLayer::kTitle, "gpu.xenos.readback_resolve", "fast");
}

void OnInit(rex::ui::IUISystem&, rex::SettingsRegistry&) {}

}  // namespace game
