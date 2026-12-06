#pragma once

#include <cstdint>
#include <mutex>

#include <rex/ppc/recompiled_code.h>

namespace bk {

// Every Xam input call goes through this one lock (each game's hooks_input.cpp). v1.0.8 found two of the games
// reading the pad on two threads at once, which freed the runtime's device list twice; the lock keeps the calls apart.
std::mutex& XamInputMutex();

// After the title's XInputGetState(user, state) returned (ctx.r3 its result). Clears the state of a failed read,
// adds the shader warm-up's and the test pad's presses on user 0, ticks the way back to the launcher and the cursor,
// then applies the launcher's controller options: button remap, deadzone, right stick invert and speed.
void AfterGetState(PPCContext& ctx, uint8_t* base, uint32_t user, uint32_t state);

// Around the title's XInputSetState(user, vibration): scales the rumble by bk_vibration and puts the game's own
// values back after the call. `call` is the recompiled function.
void SetStateScaled(PPCContext& ctx, uint8_t* base, void (*call)(PPCContext&, uint8_t*));

// The test pad's or the warm-up's presses are being played (the scripted pad counts as connected).
bool ScriptedPadActive();

}  // namespace bk
