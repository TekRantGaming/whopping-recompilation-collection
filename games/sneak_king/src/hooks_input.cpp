// Controller input (games/shared/src/pad.cpp does the work).
//
// sub_820D3200 is the title's XInputGetState (r3 user, r4 XINPUT_STATE) and sub_820D3210 its XInputSetState (r3 user,
// r4 XINPUT_VIBRATION); sub_820D31F8 is XInputGetCapabilities. All three forward to the Xam imports, under one lock.

#include <mutex>

#include <rex/ppc/hook.h>
#include <rex/ppc/recompiled_code.h>

#include "free_camera.h"
#include "pad.h"

REX_EXTERN(__imp__sub_820D31F8);
REX_HOOK_RAW(sub_820D31F8) {
  std::lock_guard lock(bk::XamInputMutex());
  __imp__sub_820D31F8(ctx, base);
}

REX_EXTERN(__imp__sub_820D3200);
REX_HOOK_RAW(sub_820D3200) {
  const uint32_t user = ctx.r3.u32, state = ctx.r4.u32;
  {
    std::lock_guard lock(bk::XamInputMutex());
    __imp__sub_820D3200(ctx, base);
  }
  bk::AfterGetState(ctx, base, user, state);
  game::FreeCameraPad(base, user, state, ctx.r3.u32 == 0);
}

REX_EXTERN(__imp__sub_820D3210);
REX_HOOK_RAW(sub_820D3210) { bk::SetStateScaled(ctx, base, &__imp__sub_820D3210); }
