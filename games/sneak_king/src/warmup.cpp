// The shader warm-up's walk (games/shared/src/shader_prepare.cpp): run once after setup, muted and hidden, so the
// shaders of the menus and of the first level are built on the player's PC before the first play. Counted from the
// first pad read.

#include "shader_prepare.h"

namespace bk {

const Warmup& GameWarmup() {
  static const Warmup warmup{
      // Start through the logos and the title (it comes up between 20 and 36 s), A for New Game and the tips, then
      // a walk round the first level's yard: forward, the camera both ways, A (the King's action).
      "4:start;7:start;10:start;13:start;16:start;19:start;22:start;25:start;28:start;31:start;34:start;37:start;"
      "40:a;43:a;46:a;49:a;52:a;55:a;58:a;61:a;"
      "66:lup/3;70:rright/2;73:lup/3;77:rleft/2;80:lup/2;83:a;86:ldown/2;89:lleft/2;92:lright/2;95:a",
      100,
  };
  return warmup;
}

}  // namespace bk
