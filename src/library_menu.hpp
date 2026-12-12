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
// The library viewport belongs to the user, independently of Menu's selection.
struct LibraryViewport {
  int top = 0, max_top = 0;
  bool reveal_selection = true;
  ftxui::Box box{0, -1, 0, -1};
  int height() const { return std::max(1, box.y_max - box.y_min + 1); }
};

class LibraryFrame final : public ftxui::Node {
 public:
  LibraryFrame(ftxui::Element child, LibraryViewport& view, const int& selected)
      : Node({std::move(child)}), view_(view), selected_(selected) {}

  void ComputeRequirement() override {
    Node::ComputeRequirement();
    requirement_ = children_[0]->requirement();
  }
  void SetBox(ftxui::Box box) override {
    Node::SetBox(box);
    view_.box = box;
    view_.max_top = std::max(0, requirement_.min_y - view_.height());
    if (view_.reveal_selection) {
      if (selected_ < view_.top) view_.top = selected_;
      if (selected_ >= view_.top + view_.height()) view_.top = selected_ - view_.height() + 1;
    }
    view_.top = std::clamp(view_.top, 0, view_.max_top);
    // Keep x fixed: long titles are clipped on the right, never centered.
    box.y_min -= view_.top;
    box.y_max = box.y_min + std::max(requirement_.min_y, view_.height()) - 1;
    children_[0]->SetBox(box);
  }
  void Render(ftxui::Screen& screen) override {
    const ftxui::AutoReset<ftxui::Box> stencil(&screen.stencil,
        ftxui::Box::Intersection(box_, screen.stencil));
    children_[0]->Render(screen);
    view_.reveal_selection = false;
  }

 private:
  LibraryViewport& view_;
  const int& selected_;
};

class LibraryMenu final : public ftxui::ComponentBase {
 public:
  LibraryMenu(std::vector<std::string>& entries, int& selected,
              ftxui::MenuOption options, LibraryViewport& view)
      : selected_(selected), view_(view), entries_(entries) {
    Add(ftxui::Menu(&entries, &selected, std::move(options)));
  }
  ftxui::Element OnRender() override {
    return std::make_shared<LibraryFrame>(children_[0]->Render() | ftxui::vscroll_indicator,
                                         view_, selected_) | ftxui::flex;
  }
  bool OnEvent(ftxui::Event event) override {
    using namespace ftxui;
    if (event.is_mouse()) {
      const auto& mouse = event.mouse();
      // Menu's full logical box includes offscreen rows. Only the viewport
      // may receive mouse events; hover/release must not move selection/focus.
      if (!view_.box.Contain(mouse.x, mouse.y)) return false;
      if (mouse.button == Mouse::WheelDown || mouse.button == Mouse::WheelUp) {
        view_.top = std::clamp(view_.top + (mouse.button == Mouse::WheelDown ? 3 : -3), 0, view_.max_top);
        view_.reveal_selection = false;
        return true;
      }
      if (mouse.button != Mouse::Left || mouse.motion != Mouse::Pressed) return false;
      return children_[0]->OnEvent(event);
    }
    if (!Focused()) return false;
    if (event == Event::PageUp || event == Event::PageDown) {
      const int step = std::max(1, view_.height() - 1);
      selected_ = std::clamp(selected_ + (event == Event::PageDown ? step : -step),
                             0, std::max(0, static_cast<int>(entries_.size()) - 1));
      view_.reveal_selection = true;
      return true;
    }
    const bool navigate = event == Event::ArrowUp || event == Event::ArrowDown ||
        event == Event::Home || event == Event::End || event == Event::Character('j') ||
        event == Event::Character('k') || event == Event::Tab || event == Event::TabReverse;
    const bool handled = children_[0]->OnEvent(event);
    if (navigate) view_.reveal_selection = true;
    return handled;
  }

 private:
  int& selected_;
  LibraryViewport& view_;
  std::vector<std::string>& entries_;
};
}  // namespace tw
