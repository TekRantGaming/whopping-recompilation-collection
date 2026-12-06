// Keyboard and mouse: the mouse turns the camera directly (as King Kong Recompiled does), instead of the runtime
// turning mouse movement into a right stick push (v1.0.5, unchanged in what it does).
//
// The game's right stick goes through a 30% deadzone (sub_82462628), an action that builds its value up a little
// each frame (sub_82464C88) and a stick filter that smooths it (sub_8242CE20), so small mouse moves did nothing and
// the camera lagged. The camera itself is simple: its update (sub_8253AD80) asks for the right stick's actions 2
// and 3 (sub_824FEBF8, called from 0x8253B100 and 0x8253B124), and when either is pushed it calls sub_8253A090,
// which turns the camera's yaw (+304, radians, pi a second at a full push) and pitch (+308, degrees, 180 a
// second) by stick x frame time x speed; the update then uses those angles as they are.
//
// So the window's relative mouse movement is added up here (an input event listener on the SDK's UI, which sees
// every motion event while the pointer is locked), the runtime's own mouse to stick part is kept at its lowest
// (hid.mnk_sensitivity 0.01, game.cpp), and each camera update gets the angle the mouse moved: a fixed angle per
// count, at any speed and frame rate, with no deadzone, build up or smoothing. While the mouse moves, the camera's
// "is the stick pushed" check is nudged so it takes its stick path, and the turn is added after sub_8253A090's own (so
// a pushed controller stick still works too). Movement that piles up while the camera isn't reading (menus, cutscenes)
// is dropped, not turned all at once.

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <mutex>

#include <SDL3/SDL.h>

#include <rex/input_keys.h>
#include <rex/logging/logger.h>
#include <rex/memory/mapped_ptr.h>
#include <rex/ppc/hook.h>
#include <rex/ppc/recompiled_code.h>
#include <rex/settings_registry.h>
#include <rex/ui/ui_event.h>
#include <rex/ui/ui_system.h>
#include <rex/utility.h>

#include "game.h"
#include "settings.h"

namespace game {
namespace {

using Clock = std::chrono::steady_clock;

// Degrees per count at sensitivity 1 (King Kong's: the Source engine's yaw at sensitivity 3, about 34 cm of a
// 1600 dpi mouse for a full turn).
constexpr double kDegreesPerCount = 0.066;
constexpr double kPi = 3.14159265358979;
constexpr uint32_t kStickCheckX = 0x8253B104;  // return addresses of the camera's "is the stick pushed" reads
constexpr uint32_t kStickCheckY = 0x8253B128;

rex::SettingsRegistry* g_registry = nullptr;
std::atomic<bool> g_on{false};  // mouse look, as of the last camera update

std::mutex g_mutex;
double g_dx = 0, g_dy = 0;  // counts since the camera last read them

// This camera update (game thread): the turn still to give, yaw in radians and pitch in degrees.
double g_yaw = 0, g_pitch = 0;
Clock::time_point g_last_read{};

// The window reports movement in physical pixels (counts times the display's pixel density); a sensitivity means
// counts, as in v1.0.8.
double g_density = 1.0;

bool Flag(const char* name) {
  if (!g_registry) return false;
  auto s = g_registry->Find(name);
  return s && *s && (*s)->GetText() == "true";
}

// The launcher's Keyboard and mouse section: keyboard and mouse on, and the mouse turns the camera.
bool MouseCamera() { return Flag("hid.mnk_mode") && Flag("hid.mnk_mouse"); }

class Listener final : public rex::ui::IUIEventListener {
 public:
  void OnUIEvent(const rex::ui::UIEvent&) override {}
  void OnInputEvent(rex::InputEvent& e) override {
    // Relative motion is reported while the pointer is locked (mouse look).
    if (e.type != rex::InputEvent::Type::kMotion || !g_on.load(std::memory_order_relaxed)) return;
    if (e.dx == 0.0f && e.dy == 0.0f) return;
    std::lock_guard lock(g_mutex);
    g_dx += e.dx;
    g_dy += e.dy;
  }
};
Listener g_listener;

}  // namespace

// Once a camera update: takes the movement since the last one and works out this update's turn.
void ReadMouse() {
  const bool on = MouseCamera();
  g_on.store(on, std::memory_order_relaxed);
  const auto now = Clock::now();
  const double since = std::chrono::duration<double>(now - g_last_read).count();
  g_last_read = now;
  double dx, dy;
  {
    std::lock_guard lock(g_mutex);
    dx = g_dx;
    dy = g_dy;
    g_dx = g_dy = 0;
  }
  g_yaw = g_pitch = 0;
  if (!on || since > 0.25) return;  // stale: the camera wasn't reading
  const double degrees = kDegreesPerCount * std::clamp(bk::Settings().mouse_sensitivity.Get(), 0.05, 10.0) / g_density;
  // Right turns like the stick pushed right (yaw down); up looks up (the camera lowers, pitch down).
  g_yaw = -dx * degrees * kPi / 180.0;
  g_pitch = dy * degrees * (bk::Settings().mouse_invert_y.Get() ? -1.0 : 1.0);
}

double& Yaw() { return g_yaw; }
double& Pitch() { return g_pitch; }

void InstallMouseLook(rex::ui::IUISystem& ui, rex::SettingsRegistry& registry) {
  if (g_registry) return;
  g_registry = &registry;
  const float scale = SDL_GetDisplayContentScale(SDL_GetPrimaryDisplay());
  g_density = scale > 0.25f ? double(scale) : 1.0;
  // Kept for the life of the process and never released: a static guard would remove the listener from a UI that
  // is already gone when the process exits (an access violation at every quit).
  static rex::ScopeGuard* guard = new rex::ScopeGuard(ui.AddEventListener(g_listener));
  (void)guard;
  REXLOG_INFO(BK_TAG ": keyboard and mouse {}, the mouse turns the camera {} (pixel density {:.2f})",
              Flag("hid.mnk_mode") ? "on" : "off", MouseCamera() ? "on" : "off", g_density);
}

}  // namespace game

namespace game {
void ReadMouse();
double& Yaw();
double& Pitch();
}  // namespace game

// The camera's right stick reads: while the mouse moves, a still stick reads as just pushed, so the camera takes
// its stick path this update.
REX_EXTERN(__imp__sub_824FEBF8);
REX_HOOK_RAW(sub_824FEBF8) {
  const uint32_t lr = uint32_t(ctx.lr);
  if (lr == game::kStickCheckX) game::ReadMouse();
  __imp__sub_824FEBF8(ctx, base);
  if ((lr == game::kStickCheckX || lr == game::kStickCheckY) && ctx.f1.f64 == 0.0 &&
      (game::Yaw() != 0 || game::Pitch() != 0))
    ctx.f1.f64 = 0.001;
}

// The camera's stick turn (r3 the camera), then the mouse's.
REX_EXTERN(__imp__sub_8253A090);
REX_HOOK_RAW(sub_8253A090) {
  const uint32_t cam = ctx.r3.u32;
  __imp__sub_8253A090(ctx, base);
  if (game::Yaw() == 0 && game::Pitch() == 0) return;
  auto turn = [&](uint32_t field, double by) {
    uint8_t* p = rex::memory::GuestPtr(base, cam + field);
    uint32_t bits = uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3];
    float v;
    std::memcpy(&v, &bits, 4);
    v = float(v + by);
    std::memcpy(&bits, &v, 4);
    p[0] = uint8_t(bits >> 24);
    p[1] = uint8_t(bits >> 16);
    p[2] = uint8_t(bits >> 8);
    p[3] = uint8_t(bits);
  };
  turn(304, game::Yaw());
  turn(308, game::Pitch());
  game::Yaw() = game::Pitch() = 0;
}
