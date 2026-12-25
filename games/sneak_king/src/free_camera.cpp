// A free camera for filming: the camera leaves the King and flies, while the world keeps running.
//
// The game's camera (0x825D5858 holds the follow camera, 0x8266E408 the one in use) moves a scene object, at camera+104:
//   +16 position, +32 rotation (a quaternion), +68 flags (0x00100000: moved).
// The view, the culling and the sound all come from that object, so writing it moves everything together. Its rotation
// becomes a matrix whose rows are the camera's axes (sub_8245CE80): row 2 is forward, y is up.
//
// The developers left a free camera of their own in the camera's update (sub_8253AD80): with camera+325 (allowed) and
// camera+324 (on) set, the update skips following the King, and the rest of the game knows the camera is away (it does
// not cut to the delivery camera, sub_82546220, and its HUD update makes the HUD see-through, sub_82540CD0; nothing there brings it back, so
// that is done here). It only turns, so this file sets
// those two flags while flying, lets the update run, then puts its own position and rotation on the object.
//
// Flying: press LB and RB together, or F8, to start and stop (the game uses neither bumper; a stick click is the mask
// view and the camera's distance). It starts from the normal view, not from the mask's.
//   left stick   move            right stick   look
//   RT / LT      up / down       RB / LB       faster / slower
//   D-pad left / right  roll     D-pad down    level again
//   Start still pauses.
// Keyboard and mouse: W A S D move, mouse or arrows look, E / Q up and down, 3 / 1 faster and slower. With the
// launcher's keyboard and mouse on, its keys act as the controller above instead (they take the first controller's
// place, so every controller is read here).
//
// The King gets a controller nobody touches while the camera flies. Whenever the camera is not running (the pause menu,
// the end of a level), the controller goes back to the game.

#include "free_camera.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstring>
#include <mutex>
#include <vector>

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
using rex::VirtualKey;

constexpr uint32_t kFollowCamera = 0x825D5858;  // pointers
constexpr uint32_t kActiveCamera = 0x8266E408;
constexpr uint32_t kGame = 0x8266E378;   // +7332 is 5 while a level is played
constexpr uint32_t kPause = 0x8266E3D4;  // +584 is set while paused

constexpr uint16_t kDpadDown = 0x0002, kDpadLeft = 0x0004, kDpadRight = 0x0008, kStart = 0x0010;
constexpr uint16_t kLb = 0x0100, kRb = 0x0200, kBumpers = kLb | kRb;

constexpr double kPi = 3.14159265358979;
constexpr double kBaseSpeed = 600.0;    // units a second at speed step 0
constexpr double kSpeedStep = 1.5;      // each bumper press
constexpr double kLookSpeed = 1.75;     // radians a second at a full push
constexpr double kRollSpeed = 0.8;
constexpr double kDeadzone = 0.15;
constexpr double kMouseDegrees = 0.066;  // a count, as mouse_look.cpp
constexpr double kSmooth = 0.10;         // seconds for a move or a turn to ease in and out

// --- Guest memory ---

uint32_t Load32(uint8_t* base, uint32_t addr) {
  const uint8_t* p = rex::memory::GuestPtr(base, addr);
  return uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3];
}
void Store32(uint8_t* base, uint32_t addr, uint32_t v) {
  uint8_t* p = rex::memory::GuestPtr(base, addr);
  p[0] = uint8_t(v >> 24);
  p[1] = uint8_t(v >> 16);
  p[2] = uint8_t(v >> 8);
  p[3] = uint8_t(v);
}
uint8_t& Byte(uint8_t* base, uint32_t addr) { return *rex::memory::GuestPtr(base, addr); }
double LoadF(uint8_t* base, uint32_t addr) {
  const uint32_t bits = Load32(base, addr);
  float v;
  std::memcpy(&v, &bits, 4);
  return v;
}
void StoreF(uint8_t* base, uint32_t addr, double d) {
  const float v = float(d);
  uint32_t bits;
  std::memcpy(&bits, &v, 4);
  Store32(base, addr, bits);
}

// --- What the player asks for (written by the controller poll and the window, read by the camera) ---

struct Input {
  double move_x = 0, move_y = 0, look_x = 0, look_y = 0, lift = 0, roll = 0;
  bool level = false;
};

std::mutex g_mutex;
Input g_pads[4];                   // the controllers, as last polled
uint16_t g_last_buttons[4] = {};   // for presses
double g_mouse_x = 0, g_mouse_y = 0;
int g_speed = 0;                   // steps of kSpeedStep
bool g_keys[256] = {};             // held keys, used while the runtime's keyboard to controller part is off
bool g_toggle = false;             // a press the camera has not acted on yet
Clock::time_point g_toggle_at{};

std::atomic<bool> g_flying{false};
std::atomic<int64_t> g_flown_at{0};  // when the free camera last placed the camera

rex::SettingsRegistry* g_registry = nullptr;

int64_t NowMs() {
  return std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now().time_since_epoch()).count();
}

bool KeyboardIsController() {
  if (!g_registry) return false;
  auto s = g_registry->Find("hid.mnk_mode");
  return s && *s && (*s)->GetText() == "true";
}

void AskToggle() {  // with g_mutex held
  g_toggle = true;
  g_toggle_at = Clock::now();
}

double Stick(const uint8_t* p) {
  const double v = int16_t(p[0] << 8 | p[1]) / 32767.0;
  const double a = std::abs(v);
  if (a < kDeadzone) return 0;
  const double t = std::min(1.0, (a - kDeadzone) / (1.0 - kDeadzone));
  return std::copysign(t * t, v);  // gentle near the middle, for slow shots
}

// Keeps the mouse in the window while flying, so that it can turn the camera without end. The runtime does this itself
// when its keyboard and mouse are on. SDL lets the pointer go whenever another window is in front.
void HoldPointer(bool hold) {
  static bool held = false;
  if (hold == held) return;
  held = hold;
  SDL_RunOnMainThread(
      [](void* on) {
        int count = 0;
        SDL_Window** windows = SDL_GetWindows(&count);
        if (count) SDL_SetWindowRelativeMouseMode(windows[0], on != nullptr);
        SDL_free(windows);
      },
      hold ? &g_pads : nullptr, false);
}

void ChangeSpeed(int by) { g_speed = std::clamp(g_speed + by, -8, 8); }

class Listener final : public rex::ui::IUIEventListener {
 public:
  void OnUIEvent(const rex::ui::UIEvent&) override {}
  void OnInputEvent(rex::InputEvent& e) override {
    using Type = rex::InputEvent::Type;
    std::lock_guard lock(g_mutex);
    if (e.type == Type::kFocusLost) {
      std::memset(g_keys, 0, sizeof g_keys);
    } else if (e.type == Type::kMotion) {
      if (!g_flying.load(std::memory_order_relaxed)) return;
      g_mouse_x += e.dx;
      g_mouse_y += e.dy;
    } else if (e.type == Type::kKeyDown || e.type == Type::kKeyUp) {
      const auto key = size_t(e.key);
      if (key >= 256) return;
      const bool down = e.type == Type::kKeyDown;
      const bool pressed = down && !g_keys[key];
      g_keys[key] = down;
      if (!pressed) return;
      if (e.key == VirtualKey::kF8) AskToggle();
      if (g_flying.load(std::memory_order_relaxed) && !KeyboardIsController()) {
        if (e.key == VirtualKey::k3) ChangeSpeed(1);
        if (e.key == VirtualKey::k1) ChangeSpeed(-1);
      }
    }
  }
};
Listener g_listener;

// --- The camera ---

struct Pose {
  double x = 0, y = 0, z = 0, yaw = 0, pitch = 0, roll = 0;
};
Pose g_pose;
Input g_eased;                // the input after easing
uint32_t g_camera = 0;        // the camera being flown
uint8_t g_saved[32];          // camera+292..323: zoom step, angles and distance of the follow camera
uint8_t g_saved_allowed = 0;  // camera+325
double g_king[3];             // where the King stood when it left
uint8_t g_places[2][32];      // position and rotation of the camera's objects (camera+100 and +104) when it left
Clock::time_point g_last_frame{};

uint32_t KingObject(uint8_t* base, uint32_t camera) {
  return Load32(base, Load32(base, Load32(base, camera + 152) + 52) + 100);
}

void ReadPose(uint8_t* base, uint32_t object) {
  g_pose = {};
  g_pose.x = LoadF(base, object + 16);
  g_pose.y = LoadF(base, object + 20);
  g_pose.z = LoadF(base, object + 24);
  const double x = LoadF(base, object + 32), y = LoadF(base, object + 36), z = LoadF(base, object + 40),
               w = LoadF(base, object + 44);
  const double fx = 2 * (x * z - y * w), fy = 2 * (y * z + x * w), fz = 1 - 2 * (x * x + y * y);  // forward, row 2
  g_pose.yaw = std::atan2(fx, fz);
  g_pose.pitch = std::asin(std::clamp(fy, -1.0, 1.0));
}

void WritePose(uint8_t* base, uint32_t object) {
  StoreF(base, object + 16, g_pose.x);
  StoreF(base, object + 20, g_pose.y);
  StoreF(base, object + 24, g_pose.z);
  // Turn = yaw about y, then pitch about x (up is positive), then roll about z; the game keeps its inverse.
  const double cy = std::cos(g_pose.yaw / 2), sy = std::sin(g_pose.yaw / 2);
  const double cp = std::cos(-g_pose.pitch / 2), sp = std::sin(-g_pose.pitch / 2);
  const double cr = std::cos(g_pose.roll / 2), sr = std::sin(g_pose.roll / 2);
  const double x = cy * sp * cr + sy * cp * sr;
  const double y = sy * cp * cr - cy * sp * sr;
  const double z = cy * cp * sr - sy * sp * cr;
  const double w = cy * cp * cr + sy * sp * sr;
  StoreF(base, object + 32, -x);
  StoreF(base, object + 36, -y);
  StoreF(base, object + 40, -z);
  StoreF(base, object + 44, w);
  Store32(base, object + 68, Load32(base, object + 68) | 0x00100000);
}

void Fly(double dt) {
  Input in;
  double mouse_x, mouse_y, speed;
  {
    std::lock_guard lock(g_mutex);
    for (const Input& pad : g_pads) {
      in.move_x += pad.move_x;
      in.move_y += pad.move_y;
      in.look_x += pad.look_x;
      in.look_y += pad.look_y;
      in.lift += pad.lift;
      in.roll += pad.roll;
      in.level |= pad.level;
    }
    if (!KeyboardIsController()) {
      auto held = [](VirtualKey k) { return g_keys[size_t(k)] ? 1.0 : 0.0; };
      in.move_x += held(VirtualKey::kD) - held(VirtualKey::kA);
      in.move_y += held(VirtualKey::kW) - held(VirtualKey::kS);
      in.look_x += held(VirtualKey::kRight) - held(VirtualKey::kLeft);
      in.look_y += held(VirtualKey::kUp) - held(VirtualKey::kDown);
      in.lift += held(VirtualKey::kE) - held(VirtualKey::kQ);
    }
    mouse_x = g_mouse_x;
    mouse_y = g_mouse_y;
    g_mouse_x = g_mouse_y = 0;
    speed = kBaseSpeed * std::pow(kSpeedStep, g_speed);
  }
  const double k = 1.0 - std::exp(-dt / kSmooth);  // the same easing at any frame rate
  auto ease = [k](double& v, double to) { v += (std::clamp(to, -1.0, 1.0) - v) * k; };
  ease(g_eased.move_x, in.move_x);
  ease(g_eased.move_y, in.move_y);
  ease(g_eased.look_x, in.look_x);
  ease(g_eased.look_y, in.look_y);
  ease(g_eased.lift, in.lift);
  ease(g_eased.roll, in.roll);

  const double count =
      kMouseDegrees * kPi / 180.0 * std::clamp(bk::Settings().mouse_sensitivity.Get(), 0.05, 10.0);
  // The world is left handed: turning right raises the yaw, and right is +x when looking along +z.
  g_pose.yaw += g_eased.look_x * kLookSpeed * dt + mouse_x * count;
  g_pose.pitch += g_eased.look_y * kLookSpeed * dt -
                  mouse_y * count * (bk::Settings().mouse_invert_y.Get() ? -1.0 : 1.0);
  g_pose.yaw = std::remainder(g_pose.yaw, 2 * kPi);
  g_pose.pitch = std::clamp(g_pose.pitch, -89.0 * kPi / 180.0, 89.0 * kPi / 180.0);
  g_pose.roll = std::remainder(g_pose.roll - g_eased.roll * kRollSpeed * dt, 2 * kPi);
  if (in.level) g_pose.roll -= g_pose.roll * k;

  const double sy = std::sin(g_pose.yaw), cy = std::cos(g_pose.yaw);
  const double sp = std::sin(g_pose.pitch), cp = std::cos(g_pose.pitch);
  const double go = g_eased.move_y * speed * dt, side = g_eased.move_x * speed * dt;
  g_pose.x += sy * cp * go + cy * side;
  g_pose.y += sp * go + g_eased.lift * speed * dt;
  g_pose.z += cy * cp * go - sy * side;
}

// The conditions under which the game's own camera update runs, with the follow camera in use.
bool CameraRuns(uint8_t* base, uint32_t camera) {
  const uint32_t game = Load32(base, kGame), pause = Load32(base, kPause);
  if (!game || !pause || Load32(base, game + 7332) != 5 || Byte(base, pause + 584)) return false;
  const uint32_t tuning = Load32(base, camera + 152);
  return tuning && Load32(base, tuning + 52) && Load32(base, camera + 104) &&
         Load32(base, kFollowCamera) == camera && Load32(base, kActiveCamera) == camera;
}

void Start(uint8_t* base, uint32_t camera) {
  const uint32_t object = Load32(base, camera + 104);
  std::memcpy(g_saved, rex::memory::GuestPtr(base, camera + 292), sizeof g_saved);
  g_saved_allowed = Byte(base, camera + 325);
  for (int i = 0; i < 3; ++i) g_king[i] = LoadF(base, KingObject(base, camera) + 16 + i * 4);
  for (int i = 0; i < 2; ++i)
    if (const uint32_t o = Load32(base, camera + 100 + i * 4))
      std::memcpy(g_places[i], rex::memory::GuestPtr(base, o + 16), 32);
  ReadPose(base, object);
  g_eased = {};
  g_camera = camera;
  g_last_frame = Clock::now();
  {
    std::lock_guard lock(g_mutex);
    g_mouse_x = g_mouse_y = 0;
  }
  g_flown_at = NowMs();
  g_flying = true;
  REXLOG_INFO(BK_TAG ": free camera on, at {:.0f} {:.0f} {:.0f}, yaw {:.3f} pitch {:.3f}, {:.0f} from the King", g_pose.x,
              g_pose.y, g_pose.z, g_pose.yaw, g_pose.pitch, LoadF(base, camera + 312));
}

void Stop(uint8_t* base, uint32_t camera) {
  std::memcpy(rex::memory::GuestPtr(base, camera + 292), g_saved, sizeof g_saved);
  // The follow camera works out its angle from its place last frame and its smoothed place for the King (+336, last
  // frame's +352), so its place goes back first, or the view would swing round. The King shifts about even when nobody
  // plays: all of them move along with him.
  for (int i = 0; i < 2; ++i)
    if (const uint32_t o = Load32(base, camera + 100 + i * 4))
      std::memcpy(rex::memory::GuestPtr(base, o + 16), g_places[i], 32);
  const uint32_t objects[2] = {Load32(base, camera + 100), Load32(base, camera + 104)};
  for (int i = 0; i < 3; ++i) {
    const double by = LoadF(base, KingObject(base, camera) + 16 + i * 4) - g_king[i];
    auto shift = [&](uint32_t at) { StoreF(base, at, LoadF(base, at) + by); };
    shift(camera + 336 + i * 4);
    shift(camera + 352 + i * 4);
    if (objects[0]) shift(objects[0] + 16 + i * 4);
    if (objects[1] != objects[0]) shift(objects[1] + 16 + i * 4);
  }
  Byte(base, camera + 324) = 0;
  Byte(base, camera + 325) = g_saved_allowed;
  g_camera = 0;
  g_flying = false;
  REXLOG_INFO(BK_TAG ": free camera off");
}

// --- The HUD ---
//
// Its pieces hang in a ring (+72 the next) off [hud+88]+248, and each piece's sprite (+628) has its colour as four
// fading values (+328, red to alpha, 8 bytes apart): the value, then at +4 the fade it is in (0xFFFF for none), an
// entry of 20 bytes in the table at 0x8266EBE8 with the value it is going to at +4.

struct Shade {
  uint32_t sprite;
  uint8_t rgba[4];
};
std::vector<Shade> g_hud;  // as it was before the flight
bool g_hud_hidden = false;

template <typename Visit>
void ForEachSprite(uint8_t* base, uint32_t hud, Visit visit) {
  const uint32_t root = Load32(base, hud + 88);
  const uint32_t first = root ? Load32(base, root + 248) : 0;
  uint32_t piece = first;
  for (int i = 0; piece && i < 256; ++i) {
    if (const uint32_t sprite = Load32(base, piece + 628)) visit(sprite);
    piece = Load32(base, piece + 72);
    if (piece == first) break;
  }
}

void KeepHud(uint8_t* base, uint32_t hud) {
  g_hud.clear();
  const uint32_t fades = Load32(base, 0x8266EBE8);
  ForEachSprite(base, hud, [&](uint32_t sprite) {
    Shade shade{sprite, {}};
    for (int i = 0; i < 4; ++i) {
      const uint32_t value = sprite + 328 + i * 8;
      const uint32_t fade = Load32(base, value + 4) >> 16;
      const double v = fade == 0xFFFF || !fades ? LoadF(base, value) : LoadF(base, fades + fade * 20 + 4);
      shade.rgba[i] = uint8_t(std::lround(std::clamp(v, 0.0, 1.0) * 255.0));
    }
    g_hud.push_back(shade);
  });
}

#if BK_DEV_AIDS
// Test builds: where the camera and the King are, once a second.
void LogPlaces(uint8_t* base, uint32_t camera) {
  static Clock::time_point last{};
  if (Clock::now() - last < std::chrono::seconds(1)) return;
  last = Clock::now();
  const uint32_t object = Load32(base, camera + 104);
  const uint32_t king = KingObject(base, camera);
  REXLOG_INFO(BK_TAG ": camera {:.0f} {:.0f} {:.0f}, the King {:.1f} {:.1f} {:.1f}, flying {}", LoadF(base, object + 16),
              LoadF(base, object + 20), LoadF(base, object + 24), LoadF(base, king + 16), LoadF(base, king + 20),
              LoadF(base, king + 24), g_flying.load());
  REXLOG_INFO(BK_TAG ": follow yaw {:.3f} wanted {:.3f}, blocked {:.2f} {:.2f}", LoadF(base, camera + 296),
              LoadF(base, camera + 304), LoadF(base, camera + 248), LoadF(base, camera + 256));
}
#endif

}  // namespace

void InstallFreeCamera(rex::ui::IUISystem& ui, rex::SettingsRegistry& registry) {
  if (g_registry) return;
  g_registry = &registry;
  // Never released, as mouse_look.cpp's.
  static rex::ScopeGuard* guard = new rex::ScopeGuard(ui.AddEventListener(g_listener));
  (void)guard;
}

void FreeCameraPad(uint8_t* base, uint32_t user, uint32_t state, bool connected) {
  if (!state || user >= 4) return;
  uint8_t* s = rex::memory::GuestPtr(base, state);
  std::lock_guard lock(g_mutex);
  const uint16_t buttons = connected ? uint16_t(s[4] << 8 | s[5]) : 0;
  const uint16_t was = g_last_buttons[user];
  g_last_buttons[user] = buttons;
  Input& pad = g_pads[user];
  pad = {};
  HoldPointer(g_flying && NowMs() - g_flown_at <= 400 && !KeyboardIsController());
  if (!connected) return;
  // Both bumpers: start or stop. One alone changes the speed when it is let go, so that the pair never does.
  static bool pair[4] = {};
  const bool both = (buttons & kBumpers) == kBumpers;
  if (both && !pair[user]) AskToggle();
  if (both) pair[user] = true;
  const uint16_t released = pair[user] ? 0 : uint16_t(was & ~buttons);
  if (!(buttons & kBumpers)) pair[user] = false;
  if (!g_flying) return;
  pad.move_x = Stick(s + 8);
  pad.move_y = Stick(s + 10);
  pad.look_x = Stick(s + 12);
  pad.look_y = Stick(s + 14);
  pad.lift = (s[7] - s[6]) / 255.0;
  pad.roll = ((buttons & kDpadRight) ? 1.0 : 0.0) - ((buttons & kDpadLeft) ? 1.0 : 0.0);
  pad.level = (buttons & kDpadDown) != 0;
  if (NowMs() - g_flown_at > 400) return;  // a menu or the end of the level: the game has the controller
  if (released & kRb) ChangeSpeed(1);
  if (released & kLb) ChangeSpeed(-1);
  // The King's controller is still, apart from Start.
  s[4] = 0;
  s[5] = uint8_t(buttons & kStart);
  std::memset(s + 6, 0, 10);
}

}  // namespace game

// The camera's update (r3 the camera).
REX_EXTERN(__imp__sub_8253AD80);
REX_HOOK_RAW(sub_8253AD80) {
  using namespace game;
  const uint32_t camera = ctx.r3.u32;
  const bool runs = CameraRuns(base, camera);
  bool toggle = false;
  if (runs) {
    std::lock_guard lock(g_mutex);
    toggle = g_toggle && Clock::now() - g_toggle_at < std::chrono::milliseconds(500);
    g_toggle = false;
  }
  if (g_flying && camera != g_camera && Load32(base, kFollowCamera) == camera) {
    g_flying = false;  // another level's camera: the one that flew is gone
    g_camera = 0;
  }
  if (toggle) g_flying ? Stop(base, camera) : Start(base, camera);
  if (g_flying && runs) Byte(base, camera + 324) = Byte(base, camera + 325) = 1;
  __imp__sub_8253AD80(ctx, base);
  if (g_flying && runs) {
    const auto now = Clock::now();
    Fly(std::clamp(std::chrono::duration<double>(now - g_last_frame).count(), 0.0, 0.1));
    g_last_frame = now;
    WritePose(base, Load32(base, camera + 104));
    g_flown_at = NowMs();
  }
#if BK_DEV_AIDS
  if (runs) LogPlaces(base, camera);
#endif
}

// The HUD's update (r3 the HUD). With the camera away it makes every piece see-through, every frame.
REX_EXTERN(sub_823F2EE0);  // sets a sprite's colour: r3 sprite, r4 to r7 red to alpha, r9 0, f1 seconds to fade
REX_EXTERN(__imp__sub_82540CD0);
REX_HOOK_RAW(sub_82540CD0) {
  using namespace game;
  const uint32_t hud = ctx.r3.u32;
  if (g_flying && !g_hud_hidden) {
    KeepHud(base, hud);
    g_hud_hidden = true;
  }
  __imp__sub_82540CD0(ctx, base);
  if (g_flying || !g_hud_hidden) return;
  g_hud_hidden = false;
  ForEachSprite(base, hud, [&](uint32_t sprite) {
    uint8_t rgba[4] = {255, 255, 255, 255};  // a piece that came during the flight
    for (const Shade& s : g_hud)
      if (s.sprite == sprite) std::memcpy(rgba, s.rgba, 4);
    PPCContext call = ctx;
    call.r3.u64 = sprite;
    call.r4.u64 = rgba[0];
    call.r5.u64 = rgba[1];
    call.r6.u64 = rgba[2];
    call.r7.u64 = rgba[3];
    call.r9.u64 = 0;
    call.f1.f64 = 0.0;
    sub_823F2EE0(call, base);
  });
}

// The drawing's walk over a part of the level (r3), which picks the objects to draw. The mission newspapers that hover
// and turn over the ground (the class with the table 0x82070338) are taken for hidden during it, while flying. Nothing
// else sees the change. The objects hang in 14 rings off r3+224 (+72 the next), and +60 has the flag that shows one.
REX_EXTERN(__imp__sub_82401C90);
REX_HOOK_RAW(sub_82401C90) {
  using namespace game;
  if (!g_flying) return __imp__sub_82401C90(ctx, base);
  constexpr uint32_t kNewspaper = 0x82070338, kShown = 0x00800000;
  static std::vector<uint32_t> hidden;
  hidden.clear();
  for (uint32_t i = 0; i < 14; ++i) {
    const uint32_t first = Load32(base, ctx.r3.u32 + 224 + i * 4);
    uint32_t object = first;
    for (int n = 0; object && n < 10000; ++n) {
      const uint32_t flags = Load32(base, object + 60);
      if (Load32(base, object) == kNewspaper && (flags & kShown)) {
        Store32(base, object + 60, flags & ~kShown);
        hidden.push_back(object);
      }
      object = Load32(base, object + 72);
      if (object == first) break;
    }
  }
  __imp__sub_82401C90(ctx, base);
  for (const uint32_t object : hidden) Store32(base, object + 60, Load32(base, object + 60) | kShown);
}
