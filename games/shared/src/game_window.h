#pragma once

#include <cstdint>

namespace rex::ui {
class IUISystem;
}

namespace bk {

// BK_TEST_BACKGROUND is set: a test run, which never takes the screen or the keyboard focus.
bool TestInBackground();

// A test run (TestInBackground) on Windows: the game's windows open at the bottom of the window order and are never
// activated, so a test never covers or takes the keyboard from what is in use on the PC. Called first in OnConfigure,
// on the thread that makes the window.
void KeepTestWindowsBehind();

// Started by the launcher: the game's window comes to the front once it is open (OnInit).
void BringWindowForward(rex::ui::IUISystem& ui);

// From the pad read (pad.cpp): `pad_used` when a connected controller's buttons or sticks changed since the last
// read. The mouse cursor hides while the controller is used and comes back when the mouse moves (Windows).
void GameWindowTick(bool pad_used);

// Whether slot `user`'s state (16 bytes of XINPUT_STATE) changed since the last read, ignoring small stick noise.
bool PadChanged(uint32_t user, const uint8_t* state16);

}  // namespace bk
