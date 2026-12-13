#pragma once
#include <ftxui/component/component.hpp>
#include <ftxui/component/component_options.hpp>
#include <ftxui/component/event.hpp>
#include <ftxui/dom/elements.hpp>
#include <ftxui/dom/node.hpp>
#include <ftxui/util/autoreset.hpp>
#include <algorithm>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace tw {
// The viewport belongs to the user, independently of the selected track.
struct LibraryViewport {
  int top = 0, max_top = 0;
  bool reveal_selection = true;
  ftxui::Box box{0, -1, 0, -1};
  int height() const { return std::max(1, box.y_max - box.y_min + 1); }
};

// Fixed-height entries let us lay out only the visible rows. The index passed
// to each transform stays relative to the full filtered list, even after a scroll.
class LibraryFrame final : public ftxui::Node {
 public:
  LibraryFrame(const std::vector<std::string>& entries, LibraryViewport& view,
               const ftxui::MenuOption& options, int selected, bool focused)
      : entries_(entries), view_(view), options_(options), selected_(selected), focused_(focused) {}

  void ComputeRequirement() override {
    requirement_.min_x = 2;
    requirement_.min_y = 1;
  }
  void SetBox(ftxui::Box box) override {
    Node::SetBox(box);
    view_.box = box;
    const int count = static_cast<int>(entries_.size());
    view_.max_top = std::max(0, count - view_.height());
    if (view_.reveal_selection)
      view_.top = std::clamp(view_.top, selected_ - view_.height() + 1, selected_);
    view_.top = std::clamp(view_.top, 0, view_.max_top);
    children_.clear();
    if (box.IsEmpty() || box.x_min == box.x_max) return;
    const int end = std::min(count, view_.top + view_.height());
    children_.reserve(end - view_.top);
    for (int i = view_.top; i < end; ++i) {
      auto row = options_.entries_option.transform(
          {entries_[i], false, i == selected_, focused_ && i == selected_, i});
      row->ComputeRequirement();
      const int y = box.y_min + i - view_.top;
      row->SetBox({box.x_min, box.x_max - 1, y, y});
      children_.push_back(std::move(row));
    }
  }
  void Render(ftxui::Screen& screen) override {
    const ftxui::AutoReset<ftxui::Box> stencil(&screen.stencil,
        ftxui::Box::Intersection(box_, screen.stencil));
    view_.reveal_selection = false;
    if (screen.stencil.IsEmpty()) return;
    Node::Render(screen);
    if (view_.max_top == 0) return;
    const int height = view_.height();
    const int size = std::max(1, int(2LL * height * height / entries_.size()));
    const int start = int(1LL * view_.top * (2 * height - size) / view_.max_top);
    for (int y = 0; y < height; ++y) {
      const bool up = start <= 2*y && 2*y < start + size;
      const bool down = start <= 2*y+1 && 2*y+1 < start + size;
      screen.PixelAt(box_.x_max, box_.y_min + y).character = up ? (down ? "┃" : "╹") : (down ? "╻" : " ");
    }
  }
 private:
  const std::vector<std::string>& entries_;
  LibraryViewport& view_;
  const ftxui::MenuOption& options_;
  int selected_;
  bool focused_;
};

class LibraryMenu final : public ftxui::ComponentBase {
 public:
  LibraryMenu(std::vector<std::string>& entries, int& selected,
              ftxui::MenuOption options, LibraryViewport& view)
      : selected_(selected), view_(view), entries_(entries), options_(std::move(options)) {}
  bool Focusable() const override { return true; }
  ftxui::Element OnRender() override {
    selected_ = std::clamp(selected_, 0, std::max(0, static_cast<int>(entries_.size()) - 1));
    return std::make_shared<LibraryFrame>(entries_, view_, options_, selected_, Focused()) | ftxui::flex;
  }
  bool OnEvent(ftxui::Event event) override {
    using namespace ftxui;
    const int count = static_cast<int>(entries_.size());
    if (!count) return false;
    if (event.is_mouse()) {
      const auto& mouse = event.mouse();
      if (!view_.box.Contain(mouse.x, mouse.y) || !CaptureMouse(event)) return false;
      if (mouse.button == Mouse::WheelDown || mouse.button == Mouse::WheelUp) {
        view_.top = std::clamp(view_.top + (mouse.button == Mouse::WheelDown ? 3 : -3), 0, view_.max_top);
        view_.reveal_selection = false;
        return true;
      }
      if (mouse.button != Mouse::Left || mouse.motion != Mouse::Pressed || mouse.x == view_.box.x_max)
        return false;
      const int index = view_.top + mouse.y - view_.box.y_min;
      if (index < 0 || index >= count) return false;
      TakeFocus();
      select(index);
      return true;
    }
    if (!Focused()) return false;
    if (event == Event::Return) {
      if (options_.on_enter) options_.on_enter();
      return true;
    }
    const int page = std::max(1, view_.height() - 1);
    int index = selected_;
    if (event == Event::PageUp) index -= page;
    else if (event == Event::PageDown) index += page;
    else if (event == Event::ArrowUp || event == Event::Character('k')) --index;
    else if (event == Event::ArrowDown || event == Event::Character('j')) ++index;
    else if (event == Event::Home) index = 0;
    else if (event == Event::End) index = count - 1;
    else return false;  // Tab changes focus instead of walking the whole library.
    view_.reveal_selection = true;
    select(std::clamp(index, 0, count - 1));
    return true;
  }
 private:
  void select(int index) {
    if (index == selected_) return;
    selected_ = index;
    if (options_.on_change) options_.on_change();
  }
  int& selected_;
  LibraryViewport& view_;
  const std::vector<std::string>& entries_;
  ftxui::MenuOption options_;
};
}  // namespace tw
