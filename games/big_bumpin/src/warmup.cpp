// The shader warm-up's walk (games/shared/src/shader_prepare.cpp): run once after setup, muted and hidden, so the
// shaders of the menus and of the first level are built on the player's PC before the first play. Counted from the
// first pad read.

#include "shader_prepare.h"

namespace bk {

const Warmup& GameWarmup() {
  static const Warmup warmup{
      // Start through the logos and the title. How far those presses get depends on how fast the menus load (the
      // main menu came up anywhere from 17 to 20 s in tests), so B backs out to the title, which ignores it, before the
      // walk goes on from there on known timings: Start to the main menu, A for Single Player, Rides (up, left, A), The
      // Broiler, a round driving (stick and right trigger), A past the scores back to Single Player, Rides again, right
      // to The Deep and the start of a second round (the first round's length depends on the other drivers). Up on the
      // main menu would pick Create Character, which starts a separate disc program the port does not have and so ends
      // the game.
      "6:start;9:start;12:start;15:start;18:start;22:b;25:b;28:b;31:start;40:a;44:up;45:left;47:a;"
      "51:a;56:lup/4;56:rt/4;61:lleft/2;61:rt/2;64:lright/2;64:rt/2;70:a;73:a;76:a;83:a;"
      "88:lup/4;88:rt/4;93:lleft/2;93:rt/2;96:lup/4;96:rt/4;104:a;107:right;109:a;116:lup/4;116:rt/4",
      125,
  };
  return warmup;
}

}  // namespace bk
