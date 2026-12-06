// Frames (games/shared/src/frame_pacing.cpp does the work).
//
// sub_82219080 is the one function that calls VdSwap: the pacing waits before it and the frame is counted after it.
// The game paces itself only by the guest vertical blank (two per frame, so 30); its race runs on real time
// (opponents covered the same ground at 30 and about 100 frames a second), so at the other rates the guest vertical
// blank is turned off and the port paces instead.

#include <rex/ppc/hook.h>
#include <rex/ppc/recompiled_code.h>

#include "frame_pacing.h"

REX_EXTERN(__imp__sub_82219080);
REX_HOOK_RAW(sub_82219080) {
  bk::BeforeSwap();
  __imp__sub_82219080(ctx, base);
  bk::AfterSwap();
}
