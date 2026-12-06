// Controller input, the same in all three games (each game's hooks_input.cpp names its own XInput wrappers).
//
// Each game's XInputGetState(user, state) forwards to XamInputGetState. Under ReXGlue a failed read leaves the 16
// bytes untouched where the console zeroes them, so a pad that is not there (or stops answering) would keep its last
// buttons held: the state is zeroed on any failed read (playbook: "A failed pad read must still clear the state").
//
// Presses added on user 0, as a connected pad:
//   * the shader warm-up's walk through the menus (prepare mode only, each game's warmup.cpp);
//   * BK_DEV_PAD="<seconds>:<input>[*<amount>][/<hold seconds>],..." in test builds, counted from the first pad read
//     and held 0.2 s unless given, e.g. BK_DEV_PAD=10:start,14:a/2,14.5:lleft/1. Inputs: a b x y start back up down
//     left right lb rb lt rt, and lleft lright lup ldown rleft rright rup rdown (the sticks, all the way or by
//     *<fraction>).
// Then Back and Start held returns to the launcher (launcher_link.cpp), and the game window's cursor follows the pad
// (game_window.cpp). Last, the launcher's controller options (v1.0.8's, unchanged):
//   bk_remap_<button>    the button (or trigger) a physical button acts as
//   bk_deadzone          percent of each stick's travel that is ignored
//   bk_invert_x / _y     right stick (camera) left/right and up/down turned round
//   bk_stick_sensitivity right stick (camera) speed in percent
//   bk_vibration         rumble strength in percent (the game's own values are put back after the call)
// With every option at its default the state is left exactly as the game read it.
//
// XINPUT_STATE (big endian): +0 packet number, +4 buttons, +6 left trigger, +7 right trigger, +8/+10 left stick x/y,
// +12/+14 right stick x/y. XINPUT_VIBRATION: +0 left motor, +2 right motor.

#include "pad.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include <rex/logging/logger.h>
#include <rex/memory/mapped_ptr.h>
#include <rex/ppc/context.h>

#include "game_window.h"
#include "launcher_link.h"
#include "settings.h"
#include "shader_prepare.h"

namespace bk {
namespace {

uint16_t Load16(const uint8_t* p) { return uint16_t(p[0] << 8 | p[1]); }
void Store16(uint8_t* p, uint16_t v) {
  p[0] = uint8_t(v >> 8);
  p[1] = uint8_t(v);
}

// --- Scripted presses (the warm-up, the test pad) ---

struct Press {
  double at, hold;
  uint16_t buttons;
  uint8_t lt, rt;
  float lx, ly, rx, ry;
};

uint16_t ButtonBits(const std::string& name) {
  static const struct {
    const char* name;
    uint16_t bits;
  } kButtons[] = {{"up", 0x0001},  {"down", 0x0002}, {"left", 0x0004}, {"right", 0x0008}, {"start", 0x0010},
                  {"back", 0x0020}, {"ls", 0x0040},  {"rs", 0x0080},   {"lb", 0x0100},    {"rb", 0x0200},
                  {"a", 0x1000},    {"b", 0x2000},   {"x", 0x4000},    {"y", 0x8000}};
  for (const auto& b : kButtons)
    if (name == b.name) return b.bits;
  return 0;
}

std::vector<Press> Parse(const char* text) {
  std::vector<Press> presses;
  if (!text) return presses;
  const std::string s = text;
  for (size_t pos = 0; pos < s.size();) {
    size_t end = s.find_first_of(",;", pos);
    if (end == std::string::npos) end = s.size();
    const std::string item = s.substr(pos, end - pos);
    pos = end + 1;
    const size_t colon = item.find(':');
    if (colon == std::string::npos) continue;
    std::string name = item.substr(colon + 1);
    double hold = 0.2;
    if (const size_t slash = name.find('/'); slash != std::string::npos) {
      hold = std::atof(name.substr(slash + 1).c_str());
      name = name.substr(0, slash);
    }
    float amount = 1.0f;
    if (const size_t star = name.find('*'); star != std::string::npos) {
      amount = float(std::atof(name.substr(star + 1).c_str()));
      name = name.substr(0, star);
    }
    Press p{std::atof(item.substr(0, colon).c_str()), hold, ButtonBits(name), 0, 0, 0, 0, 0, 0};
    if (name == "lt") p.lt = 255;
    if (name == "rt") p.rt = 255;
    if (name == "lleft") p.lx = -amount;
    if (name == "lright") p.lx = amount;
    if (name == "ldown") p.ly = -amount;
    if (name == "lup") p.ly = amount;
    if (name == "rleft") p.rx = -amount;
    if (name == "rright") p.rx = amount;
    if (name == "rdown") p.ry = -amount;
    if (name == "rup") p.ry = amount;
    presses.push_back(p);
  }
  return presses;
}

const std::vector<Press>& Script() {
  static const std::vector<Press> script = [] {
    const char* env = nullptr;
#if BK_DEV_AIDS  // test builds only (RelWithDebInfo)
    env = std::getenv("BK_DEV_PAD");
#endif
    if (!env) env = WarmupScript();  // building shaders: the warm-up's presses
    return Parse(env);
  }();
  return script;
}

// Adds the scripted presses to the state; true when a script is playing (a connected pad for the whole run).
bool AddScripted(uint8_t* s) {
  const auto& script = Script();
  if (script.empty()) return false;
  using Clock = std::chrono::steady_clock;
  static const Clock::time_point start = Clock::now();
  const double t = std::chrono::duration<double>(Clock::now() - start).count();
  uint16_t buttons = 0;
  for (const Press& p : script) {
    if (t < p.at || t >= p.at + p.hold) continue;
    buttons |= p.buttons;
    s[6] = std::max(s[6], p.lt);
    s[7] = std::max(s[7], p.rt);
    auto stick = [&](int offset, float v) {
      if (v != 0.0f) Store16(s + offset, uint16_t(int16_t(std::clamp(v, -1.0f, 1.0f) * 32767)));
    };
    stick(8, p.lx);
    stick(10, p.ly);
    stick(12, p.rx);
    stick(14, p.ry);
  }
  Store16(s + 4, Load16(s + 4) | buttons);
  static uint16_t last = 0;
  if (buttons != last) REXLOG_INFO(BK_TAG ": scripted input {:04X} at {:.2f}s", buttons, t);
  last = buttons;
  return true;
}

// --- The launcher's controller options ---

struct Button {
  const char* name;
  uint16_t mask;  // 0 for the triggers
  int trigger;    // -1, or 0 left / 1 right
};
const Button kButtons[] = {
    {"a", 0x1000, -1},     {"b", 0x2000, -1},    {"x", 0x4000, -1},  {"y", 0x8000, -1},
    {"lb", 0x0100, -1},    {"rb", 0x0200, -1},   {"lt", 0, 0},       {"rt", 0, 1},
    {"start", 0x0010, -1}, {"back", 0x0020, -1}, {"ls", 0x0040, -1}, {"rs", 0x0080, -1},
};

std::string Remap(int i) {
  BkSettings& s = Settings();
  switch (i) {
    case 0: return s.remap_a.Get();
    case 1: return s.remap_b.Get();
    case 2: return s.remap_x.Get();
    case 3: return s.remap_y.Get();
    case 4: return s.remap_lb.Get();
    case 5: return s.remap_rb.Get();
    case 6: return s.remap_lt.Get();
    case 7: return s.remap_rt.Get();
    case 8: return s.remap_start.Get();
    case 9: return s.remap_back.Get();
    case 10: return s.remap_ls.Get();
    default: return s.remap_rs.Get();
  }
}

void ApplyRemap(uint8_t* s) {
  std::string to[12];
  bool identity = true;
  for (int i = 0; i < 12; ++i) {
    to[i] = Remap(i);
    identity = identity && to[i] == kButtons[i].name;
  }
  if (identity) return;
  const uint16_t in_buttons = Load16(s + 4);
  const uint8_t in_trig[2] = {s[6], s[7]};
  uint16_t out_buttons = in_buttons & 0x000F;  // the D pad is not remapped
  uint8_t out_trig[2] = {0, 0};
  for (int i = 0; i < 12; ++i) {
    const Button& src = kButtons[i];
    const uint8_t amount = src.trigger >= 0 ? in_trig[src.trigger] : ((in_buttons & src.mask) ? 255 : 0);
    if (!amount) continue;
    for (const Button& dst : kButtons) {
      if (to[i] != dst.name) continue;
      if (dst.trigger >= 0) {
        out_trig[dst.trigger] = std::max(out_trig[dst.trigger], amount);
      } else if (amount > 30) {  // XINPUT_GAMEPAD_TRIGGER_THRESHOLD
        out_buttons |= dst.mask;
      }
    }
  }
  Store16(s + 4, out_buttons);
  s[6] = out_trig[0];
  s[7] = out_trig[1];
}

void ApplyDeadzone(uint8_t* xy, int percent) {
  if (percent <= 0) return;
  const float x = int16_t(Load16(xy)), y = int16_t(Load16(xy + 2));
  const float mag = std::sqrt(x * x + y * y) / 32767.0f, dz = std::min(percent, 90) / 100.0f;
  float scale = 0.0f;
  if (mag > dz) scale = std::min(1.0f, (mag - dz) / (1.0f - dz)) / mag;
  Store16(xy, uint16_t(int16_t(std::clamp(x * scale, -32768.0f, 32767.0f))));
  Store16(xy + 2, uint16_t(int16_t(std::clamp(y * scale, -32768.0f, 32767.0f))));
}

void ApplyRightStick(uint8_t* s) {
  const int sens = Settings().stick_sensitivity.Get();
  const bool ix = Settings().invert_x.Get(), iy = Settings().invert_y.Get();
  if (sens == 100 && !ix && !iy) return;
  for (int axis = 0; axis < 2; ++axis) {
    uint8_t* a = s + 12 + axis * 2;
    float v = int16_t(Load16(a)) * (sens / 100.0f);
    if ((axis == 0 && ix) || (axis == 1 && iy)) v = -v;
    Store16(a, uint16_t(int16_t(std::clamp(v, -32767.0f, 32767.0f))));
  }
}

}  // namespace

std::mutex& XamInputMutex() {
  static std::mutex m;
  return m;
}

bool ScriptedPadActive() { return !Script().empty(); }

void AfterGetState(PPCContext& ctx, uint8_t* base, uint32_t user, uint32_t state) {
  if (!state) return;
  uint8_t* s = rex::memory::GuestPtr(base, state);
  if (ctx.r3.u32 != 0) std::memset(s, 0, 16);  // not ERROR_SUCCESS: no buttons held
  if (user == 0 && AddScripted(s)) ctx.r3.u64 = 0;  // a connected pad
  const bool connected = ctx.r3.u32 == 0;
  ReturnToLauncherTick(user, connected, connected ? Load16(s + 4) : 0);  // physical buttons, before remapping
  GameWindowTick(connected && PadChanged(user, s));
  if (!connected) return;
  ApplyRemap(s);
  ApplyDeadzone(s + 8, Settings().deadzone.Get());
  ApplyDeadzone(s + 12, Settings().deadzone.Get());
  ApplyRightStick(s);
}

void SetStateScaled(PPCContext& ctx, uint8_t* base, void (*call)(PPCContext&, uint8_t*)) {
  const uint32_t vib = ctx.r4.u32;
  const int percent = Settings().vibration.Get();
  std::lock_guard lock(XamInputMutex());
  if (!vib || percent >= 100 || PreparingShaders()) {
    if (PreparingShaders() && vib) {  // the warm-up never rumbles the player's pad
      uint8_t* v = rex::memory::GuestPtr(base, vib);
      const uint16_t left = Load16(v), right = Load16(v + 2);
      Store16(v, 0);
      Store16(v + 2, 0);
      call(ctx, base);
      Store16(v, left);
      Store16(v + 2, right);
      return;
    }
    call(ctx, base);
    return;
  }
  uint8_t* v = rex::memory::GuestPtr(base, vib);
  const uint16_t left = Load16(v), right = Load16(v + 2);
  const float k = std::clamp(percent, 0, 100) / 100.0f;
  Store16(v, uint16_t(left * k));
  Store16(v + 2, uint16_t(right * k));
  call(ctx, base);
  Store16(v, left);  // the game's own values back
  Store16(v + 2, right);
}

}  // namespace bk
