// Controller input (games/shared/src/pad.cpp does the work).
//
// sub_8220C2C8 is the title's XInputGetState (r3 user, r4 XINPUT_STATE) and sub_8220C2D8 its XInputSetState (r3 user,
// r4 XINPUT_VIBRATION); sub_8220C2F0 is XInputGetKeystroke. All three forward to the Xam imports, under one lock.
// (This game never calls XInputGetCapabilities.)

#include <mutex>

#include <rex/ppc/hook.h>
#include <rex/ppc/recompiled_code.h>

#include "pad.h"

REX_EXTERN(__imp__sub_8220C2F0);
REX_HOOK_RAW(sub_8220C2F0) {
  std::lock_guard lock(bk::XamInputMutex());
  __imp__sub_8220C2F0(ctx, base);
}

REX_EXTERN(__imp__sub_8220C2C8);
REX_HOOK_RAW(sub_8220C2C8) {
  const uint32_t user = ctx.r3.u32, state = ctx.r4.u32;
  {
    std::lock_guard lock(bk::XamInputMutex());
    __imp__sub_8220C2C8(ctx, base);
  }
  bk::AfterGetState(ctx, base, user, state);
}

REX_EXTERN(__imp__sub_8220C2D8);
REX_HOOK_RAW(sub_8220C2D8) { bk::SetStateScaled(ctx, base, &__imp__sub_8220C2D8); }
