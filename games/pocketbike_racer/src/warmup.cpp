// The shader warm-up's walk (games/shared/src/shader_prepare.cpp): run once after setup, muted and hidden, so the
// shaders of the menus and of the first level are built on the player's PC before the first play. Counted from the
// first pad read.

#include "shader_prepare.h"

namespace bk {

const Warmup& GameWarmup() {
  static const Warmup warmup{
      // Start through the logos, the title, Tournament, Standard Race 50cc and The King; A resumes the race if a
      // late Start paused it; then a lap's start on the right trigger with some steering.
      "6:start;9:start;12:start;15:start;18:start;21:start;24:start;27:start;30:start;33:start;42:a;46:a;50:a;"
      "54:rt/8;54:lup/8;60:lleft*0.6/2;62:rt/10;66:lright*0.5/2;72:rt/10;74:lleft/2;82:ldown/2;82:rt/2;85:rt/10;"
      "88:lright/2",
      100,
  };
  return warmup;
}

}  // namespace bk
