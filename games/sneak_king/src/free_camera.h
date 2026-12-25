// The free camera for filming (free_camera.cpp has the controls).

#pragma once

#include <cstdint>

namespace game {

// After the game's controller read (r3 user, r4 XINPUT_STATE): takes the controller while the camera flies.
void FreeCameraPad(uint8_t* base, uint32_t user, uint32_t state, bool connected);

}  // namespace game
