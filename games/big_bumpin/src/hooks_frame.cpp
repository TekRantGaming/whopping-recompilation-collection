// Frames (games/shared/src/frame_pacing.cpp does the work).
//
// sub_820CCA68 is the one function that calls VdSwap: the pacing waits before it and the frame is counted after it.
// sub_82451408 is the Blitz engine's frame timer update; the pointer to its object is at 0x826EB104.

#include <rex/ppc/hook.h>
#include <rex/ppc/recompiled_code.h>

#include "frame_pacing.h"

REX_EXTERN(__imp__sub_820CCA68);
REX_HOOK_RAW(sub_820CCA68) {
  bk::BeforeSwap();
  __imp__sub_820CCA68(ctx, base);
  bk::AfterSwap();
}

REX_EXTERN(__imp__sub_82451408);
REX_HOOK_RAW(sub_82451408) {
  bk::ClearEngineTimerCap(base, 0x826EB104);
  __imp__sub_82451408(ctx, base);
}
