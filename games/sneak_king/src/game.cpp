#include "game.h"

#include <rex/logging/logger.h>

#include "settings.h"

namespace game {

void ApplyGameDefaults(rex::SettingsRegistry& registry) {
  // The mouse turns the camera directly (mouse_look.cpp): the runtime's own mouse to stick part is kept at its lowest,
  // locked so the launcher's (or an old file's) mnk_sensitivity never adds a stick push on top.
  bk::SetDefault(registry, rex::SettingLayer::kLock, "hid.mnk_sensitivity", "0.01");
}

void OnInit(rex::ui::IUISystem& ui, rex::SettingsRegistry& registry) {
  InstallMouseLook(ui, registry);
  InstallFreeCamera(ui, registry);
}

}  // namespace game
