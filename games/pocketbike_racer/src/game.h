// PocketBike Racer's own parts. Every guest address in these files is the disc's game's (default.xex 0.0.0.70, media ID
// 346E875D).

#pragma once

#include <rex/settings_registry.h>

namespace rex::ui {
class IUISystem;
}

namespace game {

// At 30 the game paces itself by the guest vertical blank (two a frame); the port paces the other rates.
inline constexpr bool kPacesAt30 = false;

void ApplyGameDefaults(rex::SettingsRegistry& registry);  // game.cpp
void OnInit(rex::ui::IUISystem& ui, rex::SettingsRegistry& registry);  // game.cpp

}  // namespace game
