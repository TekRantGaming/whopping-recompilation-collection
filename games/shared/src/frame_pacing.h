#pragma once

#include <cstdint>

#include <rex/settings_registry.h>

namespace bk {

// The frame rate (bk_frame_rate: 30, 60, 120, 144, 165, 240, or 0 for no limit; 60 by default), as v1.0.8 did it: the
// game paces itself in its swap hook and the guest vertical blank no longer holds a frame back. `paces_at_30`: the
// game is paced here at 30 too (Sneak King, Big Bumpin': the Blitz frame timer's own cap falls apart on a PC); without
// it 30 is left to the game itself (PocketBike Racer: two guest vertical blanks a frame). Call in OnConfigure.
void ApplyFrameRate(rex::SettingsRegistry& registry, bool paces_at_30);

// In each game's hook on the one function that calls VdSwap: waits for this frame's turn, then counts the frame (the
// frame counter, the shader warm-up's clock, bk_log_fps).
void BeforeSwap();
void AfterSwap();

// The Blitz engine's frame timer caps the game by spinning until the frame rate drops to an entry of its rate table
// (30, 20, 15, 12: 60 / n) when the flag at +72 of its object is set, taking the first entry below the last frame's
// rate; on a PC a frame that runs a little late picks 20, the next 15 and so on (Big Bumpin's attract demo ran at 10
// to 11 frames a second). Its time step is the real frame time either way, so the game runs at the right speed at any
// rate. Called from the hook on the timer's update with the guest address of the pointer to its object: clears the
// flag while the pacing here is in charge.
void ClearEngineTimerCap(uint8_t* base, uint32_t timer_pointer);

}  // namespace bk
