// Frame pacing (v1.0.8's frame_stats.cpp, on SDK v0.12): a high resolution waitable timer and a short spin before each
// swap, and the guest vertical blank off (gpu.vsync) so nothing else holds a frame back. Submitting at the end of
// every primary buffer stalls the frame (King Kong turned it off for high frame rates too), so that goes off as well.

#include "frame_pacing.h"

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <thread>
#endif

#include <algorithm>
#include <atomic>
#include <chrono>
#include <string>

#include <rex/logging/logger.h>
#include <rex/memory/mapped_ptr.h>
#include <rex/utility.h>

#include "settings.h"
#include "shader_prepare.h"

namespace bk {
namespace {

using Clock = std::chrono::steady_clock;

std::atomic<bool> g_paces_at_30{true};

bool PacedHere(int rate) { return rate != 30 || g_paces_at_30.load(); }

struct Window {
  Clock::time_point start = Clock::now(), last = start;
  uint32_t frames = 0;
  double slowest_ms = 0.0;
};
Window g_window;  // only the game's render thread presents

void LogFps() {
  const Clock::time_point now = Clock::now();
  Window& w = g_window;
  w.slowest_ms = std::max(w.slowest_ms, std::chrono::duration<double, std::milli>(now - w.last).count());
  w.last = now;
  ++w.frames;
  const double secs = std::chrono::duration<double>(now - w.start).count();
  if (secs < 1.0) return;
  if (Settings().log_fps.Get())
    REXLOG_INFO(BK_TAG " fps: {:.1f} ({} frames, {:.2f} ms average, slowest {:.2f} ms)", w.frames / secs, w.frames,
                secs * 1000.0 / w.frames, w.slowest_ms);
  w = Window();
  w.start = w.last = now;
}

void Pace() {
  const int cap = Settings().frame_rate.Get();
  if (cap <= 0 || !PacedHere(cap)) return;
#if defined(_WIN32)
  static HANDLE timer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
#endif
  static Clock::time_point next = Clock::now();
  const Clock::duration period = std::chrono::duration_cast<Clock::duration>(std::chrono::nanoseconds(1000000000LL / cap));
  next += period;
  const Clock::time_point now = Clock::now();
  if (next < now - period) next = now;  // fell behind (loading): start again from here
  const auto sleep = next - now - std::chrono::milliseconds(1);
#if defined(_WIN32)
  if (timer && sleep > Clock::duration::zero()) {
    LARGE_INTEGER due;
    due.QuadPart = -std::max<LONGLONG>(1, std::chrono::duration_cast<std::chrono::nanoseconds>(sleep).count() / 100);
    if (SetWaitableTimer(timer, &due, 0, nullptr, nullptr, FALSE)) WaitForSingleObject(timer, INFINITE);
  }
  while (Clock::now() < next) YieldProcessor();
#else
  if (sleep > Clock::duration::zero()) std::this_thread::sleep_for(sleep);  // Linux sleeps to the microsecond
  while (Clock::now() < next) __builtin_ia32_pause();
#endif
}

}  // namespace

void ApplyFrameRate(rex::SettingsRegistry& registry, bool paces_at_30) {
  g_paces_at_30 = paces_at_30;
  // Read when the GPU starts, after the settings file: follows the setting.
  static rex::ScopeGuard watch = Settings().frame_rate.Bind([&registry](const rex::i32& rate) {
    const bool here = PacedHere(rate);
    // Locked: a settings file from another build can never turn the guest vertical blank back on under the pacing.
    if (auto r = registry.SetText(rex::SettingLayer::kLock, "gpu.vsync", here ? "false" : "true"); !r)
      REXLOG_WARN(BK_TAG ": could not set gpu.vsync");
    if (here) {
      SetDefault(registry, rex::SettingLayer::kTitle, "gpu.d3d12.submit_on_primary_buffer_end", "false");
      SetDefault(registry, rex::SettingLayer::kTitle, "gpu.vulkan.submit_on_primary_buffer_end", "false");
    }
    REXLOG_INFO(BK_TAG ": frame rate {}{}", rate > 0 ? std::to_string(rate) : std::string("without a limit"),
                here ? ", paced by the port" : ", paced by the game");
  });
}

void BeforeSwap() { Pace(); }

void AfterSwap() {
  OnGuestFrame();  // the frame counter and the warm-up's clock (shader_prepare.cpp)
  LogFps();
}

void ClearEngineTimerCap(uint8_t* base, uint32_t timer_pointer) {
  if (!timer_pointer || !PacedHere(Settings().frame_rate.Get())) return;
  const uint8_t* p = rex::memory::GuestPtr(base, timer_pointer);
  const uint32_t obj = uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3];
  if (!obj) return;
  uint8_t* flag = rex::memory::GuestPtr(base, obj + 72);
  flag[0] = flag[1] = flag[2] = flag[3] = 0;
}

}  // namespace bk
