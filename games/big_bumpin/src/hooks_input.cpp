// Controller input (games/shared/src/pad.cpp does the work).
//
// sub_8212F2A0 is the title's XInputGetState (r3 user, r4 XINPUT_STATE) and sub_8212F2B0 its XInputSetState (r3 user,
// r4 XINPUT_VIBRATION); sub_8212F298 is XInputGetCapabilities. All three forward to the Xam imports, under one lock.

#include <mutex>

#include <rex/ppc/hook.h>
#include <rex/ppc/recompiled_code.h>

#include "pad.h"

REX_EXTERN(__imp__sub_8212F298);
REX_HOOK_RAW(sub_8212F298) {
  std::lock_guard lock(bk::XamInputMutex());
  __imp__sub_8212F298(ctx, base);
}

REX_EXTERN(__imp__sub_8212F2A0);
REX_HOOK_RAW(sub_8212F2A0) {
  const uint32_t user = ctx.r3.u32, state = ctx.r4.u32;
  {
    std::lock_guard lock(bk::XamInputMutex());
    __imp__sub_8212F2A0(ctx, base);
  }
  bk::AfterGetState(ctx, base, user, state);
}

REX_EXTERN(__imp__sub_8212F2B0);
REX_HOOK_RAW(sub_8212F2B0) { bk::SetStateScaled(ctx, base, &__imp__sub_8212F2B0); }
