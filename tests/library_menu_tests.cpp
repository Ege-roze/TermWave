#include "library_menu.hpp"
#include <chrono>
#include <iostream>
#include <stdexcept>

int main() {
  using namespace ftxui;
  constexpr int count = 10000, height = 18;
  std::vector<std::string> entries(count, "Artist - Track");
  tw::LibraryViewport view;
  int selected = 0, calls = 0, first = -1, last = -1;
  auto options = MenuOption::Vertical();
  options.entries_option.transform = [&](const EntryState& row) {
    if (!calls++) first = row.index;
    last = row.index;
    return text(row.label);
  };
  auto menu = Make<tw::LibraryMenu>(entries, selected, options, view);
  auto screen = Screen::Create(Dimension::Fixed(80), Dimension::Fixed(height));
  auto draw = [&] {
    calls = 0;
    screen.Clear();
    Render(screen, menu->Render());
  };
  draw();
  auto start = std::chrono::steady_clock::now();
  constexpr int frames = 20;
  for (int i = 0; i < frames; ++i) draw();
  auto us = std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-start).count();
  std::cout << count << " tracks, " << height << " visible, " << calls << " rows/frame, "
            << us/frames << " us/frame" << std::endl;
  if (calls != height || first != 0 || last != height-1) throw std::runtime_error("Rendered offscreen entries");
  menu->OnEvent(Event::End);
  draw();
  if (calls != height || selected != count-1 || first != count-height || last != selected)
    throw std::runtime_error("End did not reveal last row");
  entries.resize(1);
  draw();
  if (calls != 1 || first != 0 || selected != 0 || view.top != 0) throw std::runtime_error("Stale filtered selection");
  entries.clear();
  draw();
  if (calls != 0 || selected != 0) throw std::runtime_error("Invalid empty selection");
}
