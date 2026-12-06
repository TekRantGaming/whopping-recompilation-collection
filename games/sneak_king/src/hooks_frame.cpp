// Frames (games/shared/src/frame_pacing.cpp does the work).
//
// sub_820B7C40 is the one function that calls VdSwap: the pacing waits before it and the frame is counted after it.
// sub_82421CA0 is the Blitz engine's frame timer update; the pointer to its object is at 0x82649D0C.

#include <rex/ppc/hook.h>
#include <rex/ppc/recompiled_code.h>

#include "frame_pacing.h"

REX_EXTERN(__imp__sub_820B7C40);
REX_HOOK_RAW(sub_820B7C40) {
  bk::BeforeSwap();
  __imp__sub_820B7C40(ctx, base);
  bk::AfterSwap();
}

REX_EXTERN(__imp__sub_82421CA0);
REX_HOOK_RAW(sub_82421CA0) {
  bk::ClearEngineTimerCap(base, 0x82649D0C);
  __imp__sub_82421CA0(ctx, base);
}
