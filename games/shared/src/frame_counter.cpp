// The frame counter (after Earthworm Jim HD's): the game's own frame rate, measured over each second at its swap, in a
// small box in the top right corner while bk_show_fps is on. F3 shows and hides it while playing (v1.0.8 had the
// SDK's frame stats overlay on F3, which SDK v0.12 no longer has); the key is an SDK overlay that never shows
// (ui.bind.bk_frame_counter), and its choice is written to the game's settings file so the launcher agrees.

#include "frame_counter.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>
#include <sstream>
#include <string>

#include <imgui.h>

#include <rex/input_keys.h>
#include <rex/logging/logger.h>
#include <rex/path_settings.h>
#include <rex/settings_registry.h>
#include <rex/ui/ui_system.h>

#include "settings.h"

namespace bk {
namespace {

namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;

std::mutex g_mutex;
Clock::time_point g_window_start = Clock::now();
uint64_t g_window_frames = 0;
std::atomic<float> g_fps{0.0f};
rex::SettingsRegistry* g_registry = nullptr;

// Writes "key = value" into the settings file (replacing the key's line, or adding one), as the launcher writes
// its flat keys.
void KeepInSettingsFile(const std::string& key, const std::string& value) {
  const fs::path file = REX_PATHS().config_file.Get();
  if (file.empty()) return;
  std::ifstream in(file, std::ios::binary);
  std::stringstream out;
  bool found = false;
  for (std::string line; std::getline(in, line);) {
    std::string name = line.substr(0, line.find('='));
    name.erase(name.find_last_not_of(" \t\r") + 1);
    name.erase(0, name.find_first_not_of(" \t"));
    if (!line.empty() && line[0] != '#' && line.find('=') != std::string::npos && name == key) {
      if (!found) out << key << " = " << value << "\n";
      found = true;
      continue;
    }
    out << line << "\n";
  }
  in.close();
  if (!found) out << key << " = " << value << "\n";
  std::error_code ec;
  fs::create_directories(file.parent_path(), ec);
  fs::path tmp = file;
  tmp += ".tmp";
  {
    std::ofstream o(tmp, std::ios::binary | std::ios::trunc);
    o << out.str();
  }
  fs::rename(tmp, file, ec);
}

void ToggleFrameCounter() {
  const bool on = !Settings().show_fps.Get();
  if (g_registry) (void)g_registry->SetText(rex::SettingLayer::kFile, "bk.show_fps", on ? "true" : "false");
  KeepInSettingsFile("bk_show_fps", on ? "true" : "false");
  REXLOG_INFO(BK_TAG ": frame counter {} (F3)", on ? "shown" : "hidden");
}

// An overlay that never shows: its key runs the toggle.
class KeyAction final : public rex::ui::DialogBase {
 public:
  bool Draw(ImGuiIO&) override { return false; }
  bool NeedsContinuousPaint() const override { return false; }
  bool OnToggle() override {
    ToggleFrameCounter();
    return true;  // handled, stays hidden
  }
};

class FrameCounter final : public rex::ui::DialogBase {
 public:
  bool Draw(ImGuiIO& io) override {
    if (!Settings().show_fps.Get()) return true;
    const float fps = g_fps.load();
    char text[32];
    std::snprintf(text, sizeof text, "%.0f FPS", fps);
    const float scale = std::max(1.0f, io.DisplaySize.y / 1080.0f);
    ImFont* font = ImGui::GetFont();
    const float size = 18.0f * scale;
    const ImVec2 ts = font->CalcTextSizeA(size, 1e9f, 0, text);
    const ImVec2 pad(10 * scale, 5 * scale);
    const ImVec2 p1(io.DisplaySize.x - 14 * scale, 14 * scale + ts.y + pad.y * 2);
    const ImVec2 p0(p1.x - ts.x - pad.x * 2, 14 * scale);
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    dl->AddRectFilled(p0, p1, IM_COL32(20, 8, 6, 190), 8 * scale);
    const ImU32 color = fps >= 55 ? IM_COL32(139, 213, 80, 255)
                        : fps >= 28 ? IM_COL32(255, 199, 44, 255)
                                    : IM_COL32(240, 110, 90, 255);
    dl->AddText(font, size, ImVec2(p0.x + pad.x, p0.y + pad.y), color, text);
    return true;
  }
};

}  // namespace

void CountGuestFrame() {
  std::lock_guard lock(g_mutex);
  ++g_window_frames;
  const auto now = Clock::now();
  const double elapsed = std::chrono::duration<double>(now - g_window_start).count();
  if (elapsed < 1.0) return;
  g_fps = float(double(g_window_frames) / elapsed);
  g_window_frames = 0;
  g_window_start = now;
}

void AddFrameCounter(rex::ui::IUISystem& ui, rex::SettingsRegistry& registry) {
  g_registry = &registry;
  static const std::array<rex::ui::OverlayConfig, 1> kKeys = {{
      {"bk_frame_counter", rex::KeyChord{rex::VirtualKey::kF3, rex::KeyModifiers::kNone},
       [](rex::ui::IUISystem&) -> std::unique_ptr<rex::ui::IDialog> { return std::make_unique<KeyAction>(); }},
  }};
  if (auto r = ui.AddOverlays(kKeys); !r) REXLOG_WARN(BK_TAG ": the F3 key is not available");
  ui.AddDialog(std::make_unique<FrameCounter>());
}

}  // namespace bk
