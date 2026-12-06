// A menu torn down before it was fully set up no longer crashes the game.
//
// sub_825393F0 is a destructor of the front end's screens. Before anything else it unhooks the screen from two event
// sources, the objects at +248 and +252: it walks each one's listener list (the source's +56) for entries that point
// back at this screen and removes them (sub_8244C980). When A is pressed while the main menu is still coming up (the
// shader warm-up's hidden start ran at about 25 frames a second and pressed A on time, 6 Dec 2026), the menu is
// destroyed while +248 is still null, and the walk read guest address 0x38: an access violation on the main thread.
// A screen with no event source has nothing registered with it, so for the call a null source is pointed at a word
// that is always zero (in the image's read only header), which reads as an empty list; the rest of the destructor
// runs as it always does.

#include <cstdint>

#include <rex/logging/logger.h>
#include <rex/memory/mapped_ptr.h>
#include <rex/ppc/hook.h>
#include <rex/ppc/recompiled_code.h>

namespace {

uint32_t Load32(const uint8_t* p) { return uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3]; }
void Store32(uint8_t* p, uint32_t v) {
  p[0] = uint8_t(v >> 24);
  p[1] = uint8_t(v >> 16);
  p[2] = uint8_t(v >> 8);
  p[3] = uint8_t(v);
}

// The image's PE header (at the image base) is padded with zeros up to its first section and is never written:
// a word there that is zero stands in for an empty listener list (the walk reads the source's +56).
uint32_t EmptySource(uint8_t* base) {
  static uint32_t source = [base] {
    constexpr uint32_t kImage = 0x82000000;
    for (uint32_t at = kImage + 0x800; at < kImage + 0x1000; at += 4)
      if (Load32(rex::memory::GuestPtr(base, at)) == 0) return at - 56;
    return 0u;
  }();
  return source;
}

}  // namespace

REX_EXTERN(__imp__sub_825393F0);
REX_HOOK_RAW(sub_825393F0) {
  const uint32_t screen = ctx.r3.u32;
  if (screen) {
    for (uint32_t field : {248u, 252u}) {
      uint8_t* p = rex::memory::GuestPtr(base, screen + field);
      if (Load32(p) != 0) continue;
      const uint32_t empty = EmptySource(base);
      if (!empty) break;
      Store32(p, empty);
      REXLOG_INFO("BB: a front end screen without its event source +{} was torn down (screen {:08X})", field, screen);
    }
  }
  __imp__sub_825393F0(ctx, base);
}
