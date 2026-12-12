#pragma once
#include <ftxui/dom/node.hpp>
#include <ftxui/screen/string.hpp>
#include <algorithm>
#include <chrono>
#include <string>
#include <vector>

namespace tw {
struct MarqueeState {
  using Clock = std::chrono::steady_clock;
  std::string label;
  std::vector<std::string> cells;
  int viewport = 0;
  Clock::time_point start{}, last_seen{};
  int offset(const std::string& value, int width, Clock::time_point now, bool paused) {
    if (value != label || width != viewport || now - last_seen > std::chrono::milliseconds(300)) {
      label = value; cells = ftxui::Utf8ToGlyphs(label); viewport = width; start = now;
    }
    last_seen = now;
    if (paused) start = now;
    const int overflow = std::max(0, static_cast<int>(cells.size()) - width);
    if (!overflow) return 0;
    const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(now - start).count();
    constexpr long long wait = 1800, step = 180, end_wait = 1400;
    const auto cycle = wait + overflow * step + end_wait;
    const auto phase = elapsed % cycle;
    return static_cast<int>(std::clamp((phase - wait) / step, 0LL, static_cast<long long>(overflow)));
  }
};

class MarqueeText final : public ftxui::Node {
 public:
  MarqueeText(std::string label, MarqueeState& state, bool paused,
              MarqueeState::Clock::time_point now)
      : label_(std::move(label)), state_(state), paused_(paused), now_(now) {}
  void ComputeRequirement() override {
    requirement_.min_x = ftxui::string_width(label_);
    requirement_.min_y = 1;
  }
  void Render(ftxui::Screen& screen) override {
    const auto clip = ftxui::Box::Intersection(box_, screen.stencil);
    if (clip.IsEmpty() || box_.y_min < clip.y_min || box_.y_min > clip.y_max) return;
    const int width = std::max(0, box_.x_max - box_.x_min + 1);
    const int offset = state_.offset(label_, width, now_, paused_);
    for (int x = clip.x_min; x <= clip.x_max; ++x) {
      const int index = offset + x - box_.x_min;
      auto& pixel = screen.PixelAt(x, box_.y_min);
      pixel.character = " ";
      if (index < 0 || index >= static_cast<int>(state_.cells.size())) continue;
      // Never draw half a wide glyph at either edge. Combining marks stay
      // attached to their base glyph through FTXUI's UTF-8 cell splitter.
      const auto& cell = state_.cells[index];
      if (cell.empty() && x == clip.x_min) continue;
      if (index + 1 < static_cast<int>(state_.cells.size()) && state_.cells[index+1].empty() && x == clip.x_max) continue;
      pixel.character = cell;
    }
  }
 private:
  std::string label_;
  MarqueeState& state_;
  bool paused_;
  MarqueeState::Clock::time_point now_;
};
inline ftxui::Element marquee(std::string label, MarqueeState& state, bool paused = false,
    MarqueeState::Clock::time_point now = MarqueeState::Clock::now()) {
  return std::make_shared<MarqueeText>(std::move(label), state, paused, now);
}
}  // namespace tw
