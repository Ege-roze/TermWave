#pragma once
#include "library_menu.hpp"
#include "termwave/playlists.hpp"
#include <functional>

namespace tw {
class PlaylistPanel {
  using Id = std::optional<std::size_t>;
  using Component = ftxui::Component;
  enum Page { Browser, Editor, Confirm };
 public:
  PlaylistPanel(Playlists& store, const std::vector<Track>& tracks, const ftxui::ButtonOption& style,
                std::function<ftxui::Color()> accent, std::function<void(Id)> activate, std::function<void()> close)
      : store_(store), tracks_(tracks), accent_(std::move(accent)), activate_(std::move(activate)), close_(std::move(close)) {
    using namespace ftxui;
    create_ = Button("Playlist olustur", [this] {
      if (tracks_.empty()) message_ = "Once kutuphaneye sarki ekle.";
      else edit({});
    }, style);
    auto all = Button("Tum sarkilar", [this] { activate_({}); }, style);
    auto close_button = Button("Kapat / Esc", close_, style);
    auto browser_menu = MenuOption::Vertical();
    browser_menu.entries_option.transform = [this](const EntryState& state) {
      const auto& list = store_.lists()[state.index];
      const bool active = active_ == static_cast<std::size_t>(state.index);
      auto count = std::to_string(list.tracks.size()) + " parca";
      if (list.paths.size() > list.tracks.size())
        count += "  (" + std::to_string(list.paths.size() - list.tracks.size()) + " eksik)";
      auto row = hbox({text(active ? " ▶ " : "   "), text(state.label) | flex, text("  " + count + " ")});
      if (active) row = row | color(accent_()) | bold;
      return state.active && browser_->Focused() ? row | inverted : row;
    };
    browser_ = clickable_menu(names_, list_row_, browser_menu, list_view_, [this] {
      if (list_row_ >= 0 && static_cast<std::size_t>(list_row_) < names_.size()) activate_(list_row_);
    });
    auto browse = Container::Vertical({Container::Horizontal({create_, all, close_button}),
                                      Maybe(browser_, [this] { return !names_.empty(); })});
    auto browser = Renderer(browse, [this, create = create_, all, close_button] {
      auto rows = names_.empty() ? vbox({filler(), text("Henuz playlist yok.") | dim | hcenter, filler()}) | flex
                                 : browser_->Render();
      return window(text(" PLAYLISTLER ") | bold | color(accent_()), vbox({
        hbox({create->Render(), all->Render(), filler(), close_button->Render()}), separator(), rows, separator(),
        message_.empty() ? text(" Bir playlisti acmak icin tikla veya Enter'a bas.") | dim
                         : text(" " + message_) | color(accent_())}));
    });

    auto song_menu = MenuOption::Vertical();
    song_menu.entries_option.transform = [this](const EntryState& state) {
      const bool checked = checked_[filtered_[state.index]];
      auto mark = checked ? text(" ■ ") | color(accent_()) | bold : text(" □ ") | dim;
      auto label = text(state.label) | flex;
      if (state.active && songs_->Focused()) label = label | inverted;
      return hbox({mark, label});
    };
    songs_ = clickable_menu(labels_, song_row_, song_menu, song_view_, [this] { toggle_song(); });
    auto options = InputOption::Default();
    options.multiline = false;
    options.on_enter = [this] { if (!labels_.empty()) songs_->TakeFocus(); };
    options.on_change = [this] { message_.clear(); };
    name_input_ = Input(&name_, "Playlist adi", options);
    options.on_change = [this] { filter(); };
    auto search = Input(&query_, "Sarki veya sanatci ara...", options);
    auto save = Button("Kaydet", [this] {
      const auto id = editing_.value_or(store_.lists().size());
      if (store_.save(editing_, name_, selection_, message_)) activate_(id);
    }, style);
    auto cancel = Button("Iptal / Esc", [this] { browse_lists(); }, style);
    auto remove = Button("Playlisti sil", [this] {
      page_ = Confirm;
      message_.clear();
      keep_->TakeFocus();
    }, style);
    auto edit_controls = Container::Vertical({name_input_, search, Maybe(songs_, [this] { return !labels_.empty(); }),
        Container::Horizontal({save, cancel, Maybe(remove, [this] { return editing_.has_value(); })})});
    auto editor = Renderer(edit_controls, [this, search, save, cancel, remove] {
      auto rows = labels_.empty() ? vbox({text("Parca bulunamadi.") | center, filler()}) | flex : songs_->Render();
      return window(text(editing_ ? " PLAYLIST DUZENLE " : " PLAYLIST OLUSTUR ") | color(accent_()) | bold, vbox({
        hbox({text(" Ad   ") | dim, name_input_->Render() | flex}),
        hbox({text(" Ara  ") | dim, search->Render() | flex,
              text(" " + std::to_string(selection_.size()) + " secili ") | bold | color(accent_())}),
        separator(), rows, separator(),
        message_.empty() ? text(" Tikla / Space ile sec. Sarkilar secim sirasiyla calar.") | dim
                         : text(" " + message_) | color(accent_()),
        hbox({save->Render(), cancel->Render(), filler(), editing_ ? remove->Render() : text("")})}));
    });

    keep_ = Button("Vazgec / Esc", [this] { return_to_edit(); }, style);
    auto erase = Button("Sil", [this] {
      if (editing_ && store_.remove(*editing_, message_)) activate_({});
    }, style);
    auto confirmation = Renderer(Container::Horizontal({keep_, erase}), [this, erase] {
      return window(text(" PLAYLISTI SIL ") | color(accent_()), vbox({filler(),
          text(" " + store_.lists()[*editing_].name) | bold,
          text(" Bu playlist silinsin mi? Muzik dosyalari korunur."),
          text(" " + message_) | color(accent_()), hbox({keep_->Render(), erase->Render()}), filler()}));
    });
    component = CatchEvent(Container::Tab({browser, editor, confirmation}, &page_), [this, save, search](Event event) {
      // The default FTXUI menu cycles through every row on Tab. Leave the
      // multi-select list in one keypress, even in a large music library.
      if (event == Event::Tab || event == Event::TabReverse) {
        if (page_ == Editor && songs_->Focused()) {
          (event == Event::Tab ? save : search)->TakeFocus();
          return true;
        }
        if (page_ == Browser && browser_->Focused()) {
          create_->TakeFocus();
          return true;
        }
      }
      if (event != Event::Escape) return false;
      if (page_ == Confirm) return_to_edit();
      else if (page_ == Editor) browse_lists();
      else close_();
      return true;
    });
  }

  Component component;
  void open(Id active, bool direct_edit) {
    active_ = active;
    if (direct_edit && active_) edit(active_);
    else browse_lists();
  }

 private:
  static Component clickable_menu(std::vector<std::string>& labels, int& row, ftxui::MenuOption options,
                                  LibraryViewport& viewport, std::function<void()> action) {
    using namespace ftxui;
    options.on_enter = action;
    auto menu = Make<LibraryMenu>(labels, row, options, viewport);
    return CatchEvent(menu, [menu, action](Event event) {
      if (event == Event::Character(' ') && menu->Focused()) { action(); return true; }
      if (!event.is_mouse() || event.mouse().button != Mouse::Left || event.mouse().motion != Mouse::Pressed)
        return false;
      if (!menu->OnEvent(event)) return false;
      action();
      return true;
    });
  }

  void browse_lists() {
    page_ = Browser;
    message_ = store_.error();
    names_.clear();
    for (const auto& list : store_.lists()) names_.push_back(list.name);
    list_view_ = {};
    list_row_ = static_cast<int>(active_.value_or(0));
    (names_.empty() ? create_ : browser_)->TakeFocus();
  }

  void edit(Id id) {
    if (!store_.error().empty()) { message_ = store_.error(); return; }
    editing_ = id;
    page_ = Editor;
    name_ = id ? store_.lists()[*id].name : "";
    selection_.clear();
    if (id) selection_ = store_.lists()[*id].tracks;
    checked_.assign(tracks_.size(), false);
    for (auto track : selection_) checked_[track] = true;
    query_.clear();
    message_.clear();
    filter();
    name_input_->TakeFocus();
  }

  void return_to_edit() {
    page_ = Editor;
    message_.clear();
    name_input_->TakeFocus();
  }

  void filter() {
    song_row_ = 0;
    song_view_ = {};
    filtered_ = filter_tracks(tracks_, query_);
    labels_.clear();
    for (auto index : filtered_) {
      const auto& t = tracks_[index];
      labels_.push_back(t.title + "  ·  " + t.artist);
    }
  }

  void toggle_song() {
    if (song_row_ < 0 || static_cast<std::size_t>(song_row_) >= filtered_.size()) return;
    const auto index = filtered_[song_row_];
    if (checked_[index]) std::erase(selection_, index);
    else selection_.push_back(index);
    checked_[index] = !checked_[index];
    message_.clear();
  }

  Playlists& store_;
  const std::vector<Track>& tracks_;
  std::function<ftxui::Color()> accent_;
  std::function<void(Id)> activate_;
  std::function<void()> close_;
  Component create_, browser_, name_input_, songs_, keep_;
  Id active_, editing_;
  int page_ = Browser, list_row_ = 0, song_row_ = 0;
  LibraryViewport list_view_, song_view_;
  std::vector<std::string> names_, labels_;
  std::string name_, query_, message_;
  std::vector<std::size_t> filtered_, selection_;
  std::vector<bool> checked_;
};
}
