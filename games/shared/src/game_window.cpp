// The game's window:
//  * started by the collection launcher, it comes to the front over anything open (the launcher allows it with
//    AllowSetForegroundWindow before it steps aside), as in v1.0.8;
//  * on Windows the mouse cursor hides while the controller is used and comes back when the mouse moves (v1.0.8's,
//    unchanged): the window is SDL's, and its window procedure is wrapped to answer WM_SETCURSOR while the cursor is
//    hidden. On Linux gamescope and the desktop look after the cursor.
// BK_TEST_BACKGROUND=1 (test runs) leaves the window where it opens, so a test never takes the screen.

#include "game_window.h"

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <windowsx.h>
#endif

#include <atomic>
#include <cstdlib>
#include <cstring>

#include <rex/logging/logger.h>
#include <rex/ui/ui_system.h>

#include "settings.h"
#include "shader_prepare.h"

namespace bk {

bool TestInBackground() {
  const char* v = std::getenv("BK_TEST_BACKGROUND");
  return v && *v && *v != '0';
}

#if defined(_WIN32)
namespace {
HHOOK g_behind_hook = nullptr;

LRESULT CALLBACK KeepBehind(int code, WPARAM wp, LPARAM lp) {
  if (code == HCBT_CREATEWND) {
    auto* create = reinterpret_cast<CBT_CREATEWNDW*>(lp);
    if (!(create->lpcs->style & WS_CHILD)) create->hwndInsertAfter = HWND_BOTTOM;
  } else if (code == HCBT_ACTIVATE) {
    return 1;  // never activated: the keyboard stays where it is
  }
  return CallNextHookEx(g_behind_hook, code, wp, lp);
}
}  // namespace
#endif

void KeepTestWindowsBehind() {
#if defined(_WIN32)
  if (!TestInBackground() || g_behind_hook) return;
  g_behind_hook = SetWindowsHookExW(WH_CBT, KeepBehind, nullptr, GetCurrentThreadId());
#endif
}

void BringWindowForward(rex::ui::IUISystem& ui) {
  if (!Settings().from_launcher.Get() || PreparingShaders() || TestInBackground() || ui.IsHeadless()) return;
  ui.PostTask([&ui] {
    ui.RaiseWindow();
    REXLOG_INFO(BK_TAG ": game window brought to the front");
  });
}

#if defined(_WIN32)
namespace {

std::atomic<HWND> g_window{nullptr};
WNDPROC g_old_proc = nullptr;
std::atomic<bool> g_hidden{false};
POINT g_last_mouse{-100000, -100000};

LRESULT CALLBACK WindowProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
  if (msg == WM_SETCURSOR && LOWORD(lp) == HTCLIENT && g_hidden) {
    SetCursor(nullptr);
    return TRUE;
  }
  if (msg == WM_MOUSEMOVE) {
    const POINT p{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
    if (std::abs(p.x - g_last_mouse.x) + std::abs(p.y - g_last_mouse.y) > 2 && g_last_mouse.x > -100000)
      g_hidden = false;  // the mouse is used again: Windows shows the cursor at the next WM_SETCURSOR
    g_last_mouse = p;
  }
  return CallWindowProcW(g_old_proc, hwnd, msg, wp, lp);
}

BOOL CALLBACK FindOwnWindow(HWND hwnd, LPARAM out) {
  DWORD pid = 0;
  GetWindowThreadProcessId(hwnd, &pid);
  if (pid != GetCurrentProcessId() || !IsWindowVisible(hwnd) || GetWindow(hwnd, GW_OWNER)) return TRUE;
  *reinterpret_cast<HWND*>(out) = hwnd;
  return FALSE;
}

void Attach() {
  HWND hwnd = nullptr;
  EnumWindows(&FindOwnWindow, LPARAM(&hwnd));
  if (!hwnd) return;
  g_old_proc = reinterpret_cast<WNDPROC>(SetWindowLongPtrW(hwnd, GWLP_WNDPROC, LONG_PTR(&WindowProc)));
  g_window = hwnd;
}

}  // namespace

void GameWindowTick(bool pad_used) {
  if (PreparingShaders()) return;  // the warm-up's window is never shown
  static uint32_t polls = 0;
  if (!g_window) {
    if (++polls % 16 == 0) Attach();  // the window appears a little after the game starts polling
    return;
  }
  if (pad_used && !g_hidden) {
    g_hidden = true;
    POINT p;
    HWND hwnd = g_window;
    if (GetCursorPos(&p) && WindowFromPoint(p) == hwnd)  // refresh the cursor now, if it is over the game
      PostMessageW(hwnd, WM_SETCURSOR, WPARAM(hwnd), MAKELPARAM(HTCLIENT, WM_MOUSEMOVE));
  }
}
#else
void GameWindowTick(bool) {}
#endif

bool PadChanged(uint32_t user, const uint8_t* state16) {
  static uint8_t last[4][12];
  static bool have[4];
  if (user >= 4) return false;
  // Buttons, triggers and both sticks (bytes 4..15 of XINPUT_STATE), ignoring small stick noise.
  bool changed = !have[user] || std::memcmp(last[user], state16 + 4, 4) != 0;
  for (int axis = 0; axis < 4 && !changed; ++axis) {
    const int16_t now = int16_t(state16[8 + axis * 2] << 8 | state16[9 + axis * 2]);
    const int16_t was = int16_t(last[user][4 + axis * 2] << 8 | last[user][5 + axis * 2]);
    changed = std::abs(int(now) - int(was)) > 6000;
  }
  std::memcpy(last[user], state16 + 4, 12);
  const bool first = !have[user];
  have[user] = true;
  return changed && !first;
}

}  // namespace bk
