#pragma once

namespace rex {
class SettingsRegistry;
}
namespace rex::ui {
class IUISystem;
}

namespace bk {

// Counts one game frame (called from each game's swap hook, through OnGuestFrame).
void CountGuestFrame();

// The frame counter in the top right corner while bk_show_fps is on (the launcher's Display > Frame counter), and F3
// to show and hide it while playing, as v0.1.0's F3 overlay. F3's choice is kept in the game's settings file.
void AddFrameCounter(rex::ui::IUISystem& ui, rex::SettingsRegistry& registry);

}  // namespace bk
