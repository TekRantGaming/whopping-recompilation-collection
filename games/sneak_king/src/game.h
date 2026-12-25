// Sneak King's own parts. Every guest address in these files is the disc's game's (default.xex 0.0.0.70, media ID
// 5D787B9D).

#pragma once

#include <rex/settings_registry.h>

namespace rex::ui {
class IUISystem;
}

namespace game {

// The Blitz frame timer's own cap falls apart on a PC, so the port paces 30 as well (frame_pacing.h).
inline constexpr bool kPacesAt30 = true;

void ApplyGameDefaults(rex::SettingsRegistry& registry);  // game.cpp
void OnInit(rex::ui::IUISystem& ui, rex::SettingsRegistry& registry);  // game.cpp

void InstallMouseLook(rex::ui::IUISystem& ui, rex::SettingsRegistry& registry);  // mouse_look.cpp
void InstallFreeCamera(rex::ui::IUISystem& ui, rex::SettingsRegistry& registry);  // free_camera.cpp

}  // namespace game
