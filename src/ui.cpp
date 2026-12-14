#include "termwave/ui.hpp"
#include "termwave/artwork.hpp"
#include "termwave/media.hpp"
#include "termwave/dialog.hpp"
#include "termwave/terminal_graphics.hpp"
#include "termwave/online.hpp"
#include "termwave/metadata.hpp"
#include "library_menu.hpp"
#include "playlist_panel.hpp"
#include "marquee.hpp"
#include "termwave/terminal_window.hpp"
#include <ftxui/component/component.hpp>
#include <ftxui/component/component_options.hpp>
#include <ftxui/component/loop.hpp>
#include <ftxui/component/screen_interactive.hpp>
#include <ftxui/dom/elements.hpp>
#include <ftxui/screen/terminal.hpp>
#include <algorithm>
#include <chrono>
#include <future>
#include <iostream>
#include <utility>
#include <mutex>
#include <deque>
namespace tw {
namespace {
using namespace ftxui;
Color tint(Pixel p) { return Color::RGB(p.r, p.g, p.b); }
// One layout node per block cover. On older terminals building a text node
// plus two color decorators for every half-block dominated the layout.
class BlockCover final : public Node {
 public:
  BlockCover(const Artwork& art, int rows) : art_(art), rows_(rows) {}
  void ComputeRequirement() override {
    requirement_.min_x = 2 * rows_;
    requirement_.min_y = rows_;
  }
  void Render(Screen& screen) override {
    const auto clip = Box::Intersection(box_, screen.stencil);
    const int side = rows_ * 2;
    for (int y = clip.y_min; y <= clip.y_max && y < box_.y_min + rows_; ++y) {
      const int offset = 2 * (y - box_.y_min);
      const int top = offset * Artwork::height / side * Artwork::width;
      const int bottom = (offset + 1) * Artwork::height / side * Artwork::width;
      for (int x = clip.x_min; x <= clip.x_max && x < box_.x_min + side; ++x) {
        const int column = (x - box_.x_min) * Artwork::width / side;
        auto& cell = screen.PixelAt(x, y);
        cell.character = "▀";
        cell.foreground_color = tint(art_.pixels[top + column]);
        cell.background_color = tint(art_.pixels[bottom + column]);
      }
    }
  }
 private:
  const Artwork& art_;
  int rows_;
};
Element cover_view(const Artwork& art, int rows) {
  if (!art.loaded && rows < 3) return text("kapak gorseli yok") | dim | center | size(HEIGHT, EQUAL, rows);
  if (!art.loaded) return vbox({filler(), text("T E R M W A V E") | bold | center,
    text("~  ~~~  ~~~~~  ~~~  ~") | color(tint(art.accent)) | center,
    text("kapak gorseli yok") | dim | center, filler()}) | size(WIDTH, EQUAL, 32) | size(HEIGHT, EQUAL, rows);
  return std::make_shared<BlockCover>(art, rows);
}
Element spectrum_view(const std::array<float, band_count>& bands, Color accent, int height) {
  Elements rows;
  for (int y = height - 1; y >= 0; --y) {
    Elements cells;
    for (float band : bands) {
      float level = band * height - y;
      cells.push_back(text(level >= 1 ? "█" : level >= 0.5 ? "▄" : " ") | color(accent));
    }
    rows.push_back(hbox(std::move(cells)));
  }
  return vbox(std::move(rows));
}
std::string repeat_name(Repeat r) { return r == Repeat::Off ? "Kapali" : r == Repeat::All ? "Tum liste" : "Tek sarki"; }

std::string playlist_label(const std::string& name, int width) {
  const auto label = "Playlist · " + name;
  if (string_width(label) <= width) return label;
  const auto cells = Utf8ToGlyphs(label);
  auto end = std::min(cells.size(), static_cast<std::size_t>(std::max(1, width - 1)));
  if (end < cells.size() && cells[end].empty()) --end;
  std::string shortened;
  for (std::size_t i = 0; i < end; ++i) shortened += cells[i];
  return shortened + "…";
}

// Keep a long lyric on one row. Change phrases at word boundaries using the
// playback clock, so pausing also freezes the visible part of the line.
std::string mini_phrase(const std::string& line, int width, double progress) {
  if (string_width(line) <= width) return line;
  const auto cells = Utf8ToGlyphs(line);
  const auto span = static_cast<std::size_t>(std::max(2, width));
  std::vector<std::string> parts;
  for (std::size_t first = 0; first < cells.size();) {
    auto end = std::min(first + span, cells.size());
    if (end < cells.size()) {
      auto space = end;
      while (space > first && cells[space] != " ") --space;
      if (space > first) end = space;
      else if (cells[end].empty()) --end;  // Keep both cells of a wide glyph.
    }
    auto& part = parts.emplace_back();
    while (first < end) part += cells[first++];
    while (first < cells.size() && cells[first] == " ") ++first;
  }
  if (parts.empty()) return {};
  const auto page = static_cast<std::size_t>(std::clamp(progress, 0.0, 1.0) * parts.size());
  return parts[std::min(page, parts.size() - 1)];
}

Element mini_lyric(const LyricsDocument& doc, double position, int width, bool loading) {
  if (!doc.timed.empty()) {
    const auto active = active_lyric(doc.timed, position);
    if (!active) return text("♪") | dim;
    const auto& line = doc.timed[*active];
    const auto next = *active + 1;
    const double interval = next < doc.timed.size() ? double(doc.timed[next].ms - line.ms) : 6000.0;
    const double progress = (position * 1000 - line.ms) / std::clamp(interval, 1.0, 6000.0);
    return text(mini_phrase(line.text, width, progress)) | bold;
  }
  for (const auto& line : doc.plain) {
    if (line.find_first_not_of(" \t") != std::string::npos)
      return text(mini_phrase(line, width, 0)) | dim;
  }
  return text(loading ? "Sozler yukleniyor..." : "Soz bulunamadi.") | dim;
}
}
int run_ui(Preferences prefs, AudioMode mode) {
  using namespace ftxui;
  AudioPlayer audio(mode, prefs.output_device, prefs.output_policy);
  prefs.exclusive = audio.exclusive();
  audio.volume(prefs.volume);
  auto screen = ScreenInteractive::Fullscreen();
  Library library;
  TrackSequence order;
  Playlists playlists;
  std::optional<std::size_t> active_playlist;
  std::future<Library> scanning;
  std::stop_source scan_stop;
  fs::path pending_folder;
  std::optional<std::size_t> current;
  std::vector<std::size_t> visible;
  std::vector<std::string> entries;
  MediaStore store=MediaStore::for_library(prefs.music_folder);
  MediaBundle active_media;
  auto& lyrics = active_media.lyrics.timed;
  auto& art = active_media.artwork;
  struct MediaResult { std::uint64_t generation; MediaBundle bundle; };
  std::future<MediaResult> media_job;
  std::optional<std::pair<Track, std::uint64_t>> pending_media;
  std::uint64_t media_generation = 0;
  auto start_media_job = [&] {
    if (media_job.valid() || !pending_media) return;
    auto request = std::move(*pending_media); pending_media.reset();
    media_job = std::async(std::launch::async, [store, request] {
      return MediaResult{request.second, store.load(request.first)};
    });
  };
  auto refresh_media = [&] {
    ++media_generation;
    if (current) pending_media = std::pair{library.tracks[*current], media_generation};
    else pending_media.reset();
    start_media_job();
  };
  std::array<float, band_count> bands{};
  std::string query, folder_text = utf8(prefs.music_folder);
  std::string status = audio.ready() ? "Bir parca secip Enter'a bas." : audio.error();
  int selected = 0, last_volume = prefs.volume;
  LibraryViewport library_view;
  TerminalWindow terminal_window;
  bool mini_mode = false, mini_list = false, mini_lyrics = false;
  int mini_player_columns = 44;
  MarqueeState playing_marquee;
  MarqueeState cover_title_marquee;
  bool end_handled = false, show_help = false;
  int modal = 0;
  TerminalGraphics graphics;
  Box cover_box;
  bool paint_cover = false;
  const Artwork* frame_art = nullptr;
  std::string graphics_queries;
  screen.SetFrameOverlay([&](bool reset) {
    auto frame = graphics.update(frame_art, {cover_box.x_min, cover_box.y_min,
      cover_box.x_max-cover_box.x_min+1, cover_box.y_max-cover_box.y_min+1}, reset);
    ScreenInteractive::FrameOverlay output;
    output.before_text = std::move(frame.before_text);
    if (graphics_queries.empty()) output.after_text = std::move(frame.after_text);
    else output.after_text = std::exchange(graphics_queries, {}) + frame.after_text;
    if (frame.preserve) {
      const auto& b = *frame.preserve;
      output.preserve = Box{b.x, b.x+b.columns-1, b.y, b.y+b.rows-1};
    }
    return output;
  });
  std::optional<Track> edit_track;
  MediaBundle edit_media;
  std::string asset_input_text, edit_status;
  std::vector<std::string> all_lyrics;
  std::vector<Lyric> panel_timed_lyrics;
  fs::path lyrics_track_path;
  std::optional<std::size_t> panel_active_lyric;
  std::string lyrics_title, lyrics_source;
  int lyric_selected = 0;
  LibraryViewport lyric_view;
  struct LibraryClick {
    fs::path path;
    std::chrono::steady_clock::time_point time;
    std::uint64_t serial;
    int x, y;
    bool released = false;
  };
  std::optional<LibraryClick> last_library_click;
  std::uint64_t mouse_press_serial = 0;
  auto selected_track = [&]() -> std::optional<std::size_t> {
    if (selected < 0 || static_cast<std::size_t>(selected) >= visible.size()) return {};
    return visible[selected];
  };
  auto reveal_track = [&](std::optional<std::size_t> index) {
    if (!index) return;
    const auto it = std::find(visible.begin(), visible.end(), *index);
    if (it == visible.end()) return;
    selected = static_cast<int>(it - visible.begin());
    library_view.reveal_selection = true;
  };
  auto rebuild = [&] {
    last_library_click.reset();
    library_view.reveal_selection = true;
    visible = order.filter(library.tracks, query); entries.clear();
    entries.reserve(visible.size());
    for (auto index : visible) {
      const auto& t = library.tracks[index];
      entries.push_back(t.title + "  ·  " + t.artist);
    }
    selected = std::clamp(selected, 0, std::max(0, static_cast<int>(entries.size()) - 1));
  };
  std::optional<std::size_t> planned_next;
  bool plan_ready = false;
  auto reset_plan = [&] { audio.cancel_next(); planned_next.reset(); plan_ready = false; };
  auto prepare_plan = [&] {
    if (plan_ready || !current || !audio.ready() || scanning.valid()) return;
    planned_next = order.next(*current, prefs.repeat, prefs.shuffle, true);
    plan_ready = true;
    if (planned_next) audio.prepare_next(library.tracks[*planned_next].path);
  };
  auto load_folder = [&] {
    if (active_playlist) return;
    if (scanning.valid()) { status = "Klasor taramasi devam ediyor..."; return; }
    if (folder_text.empty()) { status = "Muzik klasorunun tam yolunu yaz."; return; }
    reset_plan();
    pending_folder = path_input(folder_text);
    scanning = std::async(std::launch::async, [path = pending_folder, stop = scan_stop.get_token()] {
      auto found=scan_library(path, stop);
      if(!stop.stop_requested() && found.error.empty()) prepare_storage(path,found.storage_warning);
      return found;
    });
    status = "Klasor taraniyor...";
  };
  auto adopt = [&](std::size_t index) {
    reset_plan();
    current = index; end_handled = false; order.remember(index);
    active_media = {}; refresh_media();
    status = "Caliyor: " + library.tracks[index].title;
    last_library_click.reset();
    playing_marquee = {};
    cover_title_marquee = {};
    reveal_track(index);
    if (modal == 2) {
      panel_timed_lyrics.clear();
      all_lyrics = {"Sozler yukleniyor..."};
      lyrics_track_path = library.tracks[index].path;
      lyrics_title = library.tracks[index].title;
      lyrics_source.clear();
      lyric_selected = 0;
      lyric_view = {};
    }
  };
  auto play = [&](std::size_t index) {
    if (index >= library.tracks.size()) return;
    if (!audio.open(library.tracks[index].path)) { status = audio.error(); end_handled = audio.ended(); return; }
    adopt(index); prepare_plan();
  };
  auto play_selected = [&] { if (!visible.empty() && selected >= 0 && static_cast<std::size_t>(selected) < visible.size()) play(visible[selected]); };
  auto next = [&](bool automatic) {
    if (!current) { play_selected(); return; }
    if (auto index = (plan_ready && (automatic || (planned_next && prefs.repeat != Repeat::One))) ? planned_next : order.next(*current, prefs.repeat, prefs.shuffle, automatic)) play(*index);
    else { end_handled = true; status = "Liste bitti. Enter ile yeniden baslat."; }
  };
  auto previous = [&] {
    if (!current) return;
    if (audio.position() > 3 && order.contains(*current)) { if (!audio.seek(0)) status = audio.error(); return; }
    if (auto index = order.previous(*current)) play(*index);
  };
  auto toggle = [&] { if (!current) play_selected(); else { if (!audio.toggle()) status = audio.error(); end_handled = false; } };
  auto cycle_repeat = [&] { reset_plan(); prefs.repeat = static_cast<Repeat>((static_cast<int>(prefs.repeat) + 1) % 3); };
  Component menu;
  ButtonOption button_style;
  button_style.transform = [&](const EntryState& state) {
    auto label = text(" [ " + state.label + " ] ") | color(tint(art.accent));
    return state.focused ? label | inverted : label;
  };
  auto folder_options = InputOption::Default();
  folder_options.multiline = false;
  folder_options.on_enter = load_folder;
  auto folder_input = Input(&folder_text, "C:\\Users\\...\\Music", folder_options);
  auto load_button = Button("Klasoru ac", load_folder, button_style);
  auto browse_button = Button("Gozat", [&] {
    auto chosen = choose_path(PickKind::Folder);
    if (!chosen.error.empty()) status = chosen.error;
    if (chosen.path) { folder_text = utf8(*chosen.path); load_folder(); }
  }, button_style);
  auto search_options = InputOption::Default();
  search_options.multiline = false;
  search_options.on_change = [&] { selected = 0; rebuild(); };
  search_options.on_enter = [&] { menu->TakeFocus(); };
  auto search = Input(&query, "Parca veya sanatci ara...", search_options);
  auto menu_options = MenuOption::Vertical();
  menu_options.on_enter = play_selected;
  menu_options.entries_option.transform = [&](const EntryState& state) {
    const bool playing = current && state.index >= 0 &&
      static_cast<std::size_t>(state.index) < visible.size() && *current == visible[state.index];
    const bool focused = state.active && menu->Focused() && !modal && !show_help;
    const std::string prefix = playing ? "▶ " : "  ";
    auto label = playing ? marquee(state.label, playing_marquee, modal || show_help || !audio.playing())
                         : text(state.label);
    auto e = hbox({text(prefix), label | flex});
    if (focused) e |= bgcolor(playing ? Color::GrayDark : Color::GrayLight);
    if (playing) e = e | bold | color(tint(art.accent));
    else if (focused) e |= color(Color::Black);
    return e;
  };
  auto library_menu = Make<LibraryMenu>(entries, selected, menu_options, library_view);
  menu = CatchEvent(library_menu, [&, library_menu](Event event) {
    if (!event.is_mouse() || event.mouse().button != Mouse::Left || event.mouse().motion != Mouse::Pressed) return false;
    // Hit-test after scrolling/filtering; a single press only selects the row.
    if (!library_menu->OnEvent(event)) { last_library_click.reset(); return false; }
    if (selected < 0 || static_cast<std::size_t>(selected) >= visible.size()) return true;
    const auto& path = library.tracks[visible[selected]].path;
    const auto now = std::chrono::steady_clock::now();
    const auto& mouse = event.mouse();
    const bool double_click = last_library_click && last_library_click->released &&
      last_library_click->path == path && last_library_click->serial + 1 == mouse_press_serial &&
      last_library_click->y == mouse.y && std::abs(last_library_click->x - mouse.x) <= 2 &&
      now - last_library_click->time <= std::chrono::milliseconds(500);
    if (double_click) {
      last_library_click.reset();
      play_selected();
    } else last_library_click = LibraryClick{path, now, mouse_press_serial, mouse.x, mouse.y};
    return true;
  });
  auto prev_button = Button("|<", previous, button_style);
  std::string toggle_label = "Oynat";
  auto selection_differs = [&] {
    return !visible.empty() && selected >= 0 && static_cast<std::size_t>(selected) < visible.size() &&
      (!current || *current != visible[selected]);
  };
  auto play_button = Button(&toggle_label, [&] { if (selection_differs()) play_selected(); else toggle(); }, button_style);
  auto next_button = Button(">|", [&] { next(false); }, button_style);
  auto shuffle_button = Button("Karisik S", [&] { reset_plan(); prefs.shuffle = !prefs.shuffle; }, button_style);
  auto repeat_button = Button("Tekrar R", cycle_repeat, button_style);
  SliderOption<int> volume_options;
  volume_options.value = &prefs.volume; volume_options.min = 0; volume_options.max = 100; volume_options.increment = 1;
  auto volume = Slider(volume_options);
  auto volume_control = Maybe(volume, [&] { return audio.output_policy() != OutputPolicy::BitPerfect; });
  std::function<void()> toggle_mini;
  auto leave_mini = [&] {
    terminal_window.leave(); mini_mode = false; mini_list = false; mini_lyrics = false;
    screen.ForceHandleCtrlC(true); screen.ForceHandleCtrlZ(true);
    last_library_click.reset(); library_view.reveal_selection = true; menu->TakeFocus();
  };
  auto mini_button = Button("Mini V", [&] { toggle_mini(); }, button_style);
  auto full_button = Button("Buyut V", [&] { toggle_mini(); }, button_style);
  auto list_button = Button("Liste", [&] {
    std::string error;
    if (!terminal_window.drawer(!mini_list, error)) { status = error; leave_mini(); return; }
    mini_list = !mini_list; last_library_click.reset(); library_view.reveal_selection = true;
    if (mini_list) menu->TakeFocus();
  }, button_style);
  auto mini_previous = Button("|<", previous, button_style);
  std::string mini_toggle_label = ">";
  auto mini_toggle = Button(&mini_toggle_label, toggle, button_style);
  auto mini_next = Button(">|", [&] { next(false); }, button_style);
  auto mini_volume = Slider(volume_options);
  auto mini_volume_control = Maybe(mini_volume, [&] { return audio.output_policy() != OutputPolicy::BitPerfect; });
  toggle_mini = [&] {
    if (mini_mode) { leave_mini(); return; }
    std::string error;
    if (!terminal_window.enter(error)) { status = error; return; }
    screen.ForceHandleCtrlC(false); screen.ForceHandleCtrlZ(false);
    mini_mode = true; mini_list = false; last_library_click.reset(); mini_toggle->TakeFocus();
  };
  auto single_line = InputOption::Default();
  single_line.multiline = false;
  auto asset_input = Input(&asset_input_text, "Istege bagli: dosya yolunu buraya yapistir", single_line);
  auto import_media = [&](MediaAsset kind) {
    if (!edit_track) return;
    auto path = path_input(asset_input_text);
    if (path.empty()) {
      auto chosen = choose_path(kind == MediaAsset::Lyrics ? PickKind::Lyrics : PickKind::Cover);
      if (!chosen.error.empty()) { edit_status = chosen.error; return; }
      if (!chosen.path) { edit_status = "Secim iptal edildi."; return; }
      path = *chosen.path;
    }
    std::string error;
    if (!store.import_file(*edit_track, kind, path, error)) { edit_status = error; return; }
    asset_input_text.clear(); edit_media = store.load(*edit_track); refresh_media();
    edit_status = kind == MediaAsset::AlbumCover ? "Album kapagi kaydedildi; bu albumdeki parcalara uygulanir." : "Kaydedildi. Sectigin dosyayi muzik klasorune tasiman gerekmiyor.";
  };
  auto remove_media = [&](MediaAsset kind) {
    if (!edit_track) return;
    std::string error;
    if (!store.remove_override(*edit_track, kind, error)) { edit_status = error; return; }
    edit_media = store.load(*edit_track); refresh_media();
    edit_status = "Ekledigin kayit kaldirildi. Varsa dosyadaki kapak/sozler kullanilir.";
  };
  struct OnlineResult {
    int kind = 0;
    std::vector<MusicMatch> music;
    std::vector<LyricMatch> lyrics;
    std::vector<Track> added;
    std::string error, warning;
  };
  struct OnlineProgress { std::mutex mutex; std::string text; };
  auto online_progress = std::make_shared<OnlineProgress>();
  std::future<OnlineResult> online_job;
  std::stop_source online_stop;
  bool close_when_done = false;
  std::string online_status, online_query, local_path;
  std::vector<MusicMatch> music_matches;
  std::vector<LyricMatch> lyric_matches;
  std::vector<std::string> music_entries, lyric_entries;
  int music_selected = 0, match_selected = 0;
  std::optional<Track> lyric_target;
  double lyric_duration = 0;
  PreviewPtr current_preview;
  const Artwork empty_preview;
  std::future<PreviewPtr> preview_job;
  std::stop_source preview_stop;
  std::string preview_id;
  std::optional<MusicMatch> pending_preview;
  std::deque<PreviewPtr> preview_cache;
  std::chrono::steady_clock::time_point preview_due{};
  auto release_previews = [&] {
    preview_stop.request_stop();
    pending_preview.reset();
    preview_id.clear();
    preview_cache.clear();
    current_preview.reset();
  };
  auto launch = [&](int kind, auto work) {
    if (online_job.valid()) return;
    online_stop = std::stop_source{}; close_when_done = false;
    auto token = online_stop.get_token();
    { std::lock_guard lock(online_progress->mutex); online_progress->text.clear(); }
    online_job = std::async(std::launch::async, [kind, work, token, p=online_progress] {
      OnlineResult result; result.kind = kind;
      try { work(result, token, [p](std::string text) { std::lock_guard lock(p->mutex); p->text = clean_text(std::move(text)); }); }
      catch (const std::exception& e) { result.error = clean_text(e.what()); }
      return result;
    });
  };
  auto close_modal = [&] {
    release_previews();
    if (online_job.valid()) { online_stop.request_stop(); close_when_done = true; online_status = "Islem iptal ediliyor..."; return; }
    modal = 0; menu->TakeFocus();
  };
  auto begin_lyrics = [&](const Track& track) {
    release_previews();
    lyric_target = track; lyric_duration = read_audio_info(track.path).duration;
    online_query = track.title;
    if (!track.artist.empty() && track.artist != "Bilinmeyen sanatci" &&
        online_query.size() + 1 + track.artist.size() <= 512) online_query += " " + track.artist;
    lyric_matches.clear(); lyric_entries.clear(); match_selected = 0;
    modal = 6; online_status = "Sozler araniyor...";
    launch(2, [q=online_query, length=lyric_duration](OnlineResult& result, std::stop_token token, Progress) { result.lyrics = search_lyrics(q,length,token); });
  };
  auto track_cover_button = Button("Parcaya kapak sec", [&] { import_media(MediaAsset::TrackCover); }, button_style);
  auto album_cover_button = Button("Albume kapak sec", [&] { import_media(MediaAsset::AlbumCover); }, button_style);
  auto add_lyrics_button = Button("Soz dosyasi sec", [&] { import_media(MediaAsset::Lyrics); }, button_style);
  auto find_lyrics_button = Button("Soz bul / kaydet", [&] { if (edit_track) begin_lyrics(*edit_track); }, button_style);
  auto clear_track_button = Button("Parca kapagi: otomatik", [&] { remove_media(MediaAsset::TrackCover); }, button_style);
  auto clear_album_button = Button("Album kapagi: otomatik", [&] { remove_media(MediaAsset::AlbumCover); }, button_style);
  auto clear_lyrics_button = Button("Sozler: otomatik", [&] { remove_media(MediaAsset::Lyrics); }, button_style);
  auto close_editor_button = Button("Kapat / Esc", close_modal, button_style);
  auto editor = Container::Vertical({Container::Horizontal({track_cover_button, album_cover_button, add_lyrics_button}), asset_input,
    Container::Horizontal({clear_track_button, clear_album_button, clear_lyrics_button}), find_lyrics_button, close_editor_button});
  auto open_editor = [&] {
    if (scanning.valid()) { status = "Klasor taramasi devam ediyor..."; return; }
    if (visible.empty() || selected < 0 || static_cast<std::size_t>(selected) >= visible.size()) { status = "Once listeden bir parca sec."; return; }
    edit_track = library.tracks[visible[selected]];
    edit_media = store.load(*edit_track); asset_input_text.clear();
    edit_status = "Bir dugmeye basip dosyani sec. Muzik dosyasi degistirilmez.";
    modal = 1; track_cover_button->TakeFocus();
  };
  auto lyrics_options = MenuOption::Vertical();
  lyrics_options.entries_option.transform = [&](const EntryState& state) {
    if (panel_timed_lyrics.empty()) {
      auto row = text((state.active ? "> " : "  ") + state.label);
      if (state.focused) row |= inverted;
      if (state.active) row |= bold;
      return row;
    }
    // Playback styling is independent of the menu's navigation/focus index.
    // Only deliberate user navigation can move the viewport.
    const bool playing = panel_active_lyric && *panel_active_lyric == static_cast<std::size_t>(state.index);
    auto row = text((playing ? "> " : "  ") + state.label);
    return playing ? row | color(Color::White) | bold : row | dim;
  };
  auto lyrics_menu = Make<LibraryMenu>(all_lyrics, lyric_selected, lyrics_options, lyric_view);
  auto close_lyrics_button = Button("Kapat / Esc / L", close_modal, button_style);
  auto lyrics_panel = Container::Vertical({lyrics_menu, close_lyrics_button});
  auto set_lyrics = [&](const Track& target, const LyricsDocument& doc) {
    all_lyrics.clear();
    panel_timed_lyrics = doc.timed;
    lyrics_track_path = target.path;
    for (const auto& line : doc.timed) all_lyrics.push_back(clock_text(double(line.ms) / 1000) + "  " + line.text);
    if (doc.timed.empty()) all_lyrics = doc.plain;
    lyrics_title = target.title;
    lyrics_source = doc.available() ? doc.source + (doc.timed.empty() ? " / zaman bilgisi yok" : " / zamanli") : "";
    if (all_lyrics.empty()) all_lyrics.emplace_back("Soz bulunamadi.");
    lyric_selected = static_cast<int>(active_lyric(doc.timed, current ? audio.position() : 0).value_or(0));
    lyric_view = {};
    lyric_view.top = std::max(0, lyric_selected - std::max(1, (screen.dimy() - 9) / 2));
  };
  auto open_lyrics = [&] {
    const auto index = current ? current : selected_track();
    if (!index) { status = "Once bir parca sec."; return; }
    const auto& target = library.tracks[*index];
    LyricsDocument other;
    const bool cached = current && !media_job.valid();
    if (!cached) other = store.load_lyrics(target);
    const auto& doc = cached ? active_media.lyrics : other;
    if (!doc.available()) { status = "Soz bulunamadi. Listeden parcayi secip M ile soz ekle."; return; }
    set_lyrics(target, doc);
    modal = 2; lyrics_menu->TakeFocus();
  };
  auto edit_button = Button("Kapak / soz M", open_editor, button_style);
  auto lyrics_button = Button("Sozleri oku L", open_lyrics, button_style);
  std::vector<AudioOutput> output_devices;
  std::vector<std::string> output_entries;
  int output_selected = 0;
  bool output_exclusive = audio.exclusive();
  int output_policy = static_cast<int>(audio.output_policy());
  const std::vector<std::string> policy_names{"Normal (48 kHz)", "Kaynak hizi (ses ayari acik)", "Bit-perfect (ses sabit %100)"};
  auto policy_selector = Radiobox(&policy_names, &output_policy);
  std::string output_status;
  auto output_menu = Menu(&output_entries, &output_selected);
  auto refresh_outputs = [&] {
    auto selected_id = audio.output_id();
    if (modal == 3 && output_selected >= 0 && static_cast<std::size_t>(output_selected) < output_devices.size())
      selected_id = output_devices[output_selected].id;
    output_devices = {{"", "Sistem varsayilani", true}};
    auto found = audio.outputs();
    output_devices.insert(output_devices.end(), found.begin(), found.end());
    output_entries.clear(); output_selected = 0;
    bool matched = selected_id.empty();
    for (std::size_t i = 0; i < output_devices.size(); ++i) {
      const auto& item = output_devices[i];
      output_entries.push_back(item.name + (i > 0 && item.is_default ? " (varsayilan)" : ""));
      if (item.id == selected_id) { output_selected = static_cast<int>(i); matched = true; }
    }
    if (!matched) {
      output_selected = static_cast<int>(output_devices.size());
      output_devices.push_back({selected_id, "Kayitli/secili aygit (bagli degil)", false});
      output_entries.push_back(output_devices.back().name);
    }
    output_status = found.empty() ? "Aygit listesi bos. Baglantiyi kontrol edip Yenile'ye bas. " + audio.error() :
      "Cikisi secip Uygula'ya bas. Yeniden baglaninca Oynat ile devam et.";
  };
  auto output_mode = Checkbox("Exclusive (aygiti ozel kullan)", &output_exclusive);
  auto apply_output = Button("Uygula / yeniden baglan", [&] {
    if (output_selected < 0 || static_cast<std::size_t>(output_selected) >= output_devices.size()) return;
    reset_plan();
    if (!audio.configure_output(output_devices[output_selected].id, output_exclusive, static_cast<OutputPolicy>(output_policy))) {
      output_status = audio.error(); status = output_status; return;
    }
    prefs.output_device = audio.output_id(); prefs.exclusive = audio.exclusive();
    prefs.output_policy = audio.output_policy(); output_exclusive = prefs.exclusive;
    output_status = audio.playing() ? "Ses cikisi degisti; parca ayni konumdan devam ediyor." : "Ses cikisi hazir. Oynat ile devam edebilirsin.";
    std::string error;
    if (!save_preferences(settings_path(), prefs, error)) output_status += " Ayar kaydedilemedi: " + error;
    status = output_status;
  }, button_style);
  auto refresh_output = Button("Yenile", refresh_outputs, button_style);
  auto close_output = Button("Kapat / Esc", close_modal, button_style);
  auto output_panel = Container::Vertical({output_menu, policy_selector, output_mode, Container::Horizontal({apply_output, refresh_output, close_output})});
  auto open_outputs = [&] {
    refresh_outputs(); output_exclusive = audio.exclusive(); output_policy = static_cast<int>(audio.output_policy()); modal = 3; output_menu->TakeFocus();
  };
  auto output_button = Button("Ses aygiti D", open_outputs, button_style);
  auto local_input = Input(&local_path, "Istege bagli: muzik dosyasinin tam yolu", single_line);
  auto local_add = Button("Bilgisayarimdan", [&] {
    if (online_job.valid()) return;
    std::vector<fs::path> files;
    if (!local_path.empty()) files.push_back(path_input(local_path));
    else {
      auto picked = choose_path(PickKind::Music);
      if (!picked.error.empty()) { online_status = picked.error; return; }
      files = std::move(picked.paths);
      if (files.empty() && picked.path) files.push_back(*picked.path);
    }
    if (files.empty()) return;
    online_status = "Muzik dosyalari ekleniyor...";
    launch(4, [files,folder=prefs.music_folder](OnlineResult& r, std::stop_token token, Progress p) { r.added = import_music(files,folder,token,p); });
  }, button_style);
  Component music_input, matches_input, online_music_menu, online_lyrics_menu;
  auto request_preview = [&] {
    preview_stop.request_stop(); pending_preview.reset(); current_preview.reset(); preview_id.clear();
    if (music_selected < 0 || static_cast<std::size_t>(music_selected) >= music_matches.size()) return;
    const auto& match = music_matches[music_selected]; preview_id = match.id;
    auto found = std::find_if(preview_cache.begin(),preview_cache.end(),[&](const auto& p) {return p->id == match.id;});
    if (found != preview_cache.end()) {
      current_preview = *found;
      preview_cache.erase(found);
      preview_cache.push_front(current_preview);
    } else if (!match.thumbnail.empty()) {
      pending_preview = match;
      preview_due = std::chrono::steady_clock::now() + std::chrono::milliseconds(120);
    }
  };
  // Only one search worker runs at a time. Keep one successful result set
  // in this UI session, without storing searches on disk.
  struct LastSearch {
    std::string query;
    std::vector<MusicMatch> rows;
    std::chrono::steady_clock::time_point expires{};
  };
  auto last_search = std::make_shared<LastSearch>();
  auto music_search = [&] {
    if (online_job.valid()) return;
    music_entries.clear(); music_matches.clear(); preview_cache.clear(); request_preview();
    music_selected = 0; online_status = "Sarkilar araniyor...";
    launch(1, [q=online_query,last_search](OnlineResult& r, std::stop_token token, Progress p) {
      if (last_search->query == q && std::chrono::steady_clock::now() < last_search->expires) {
        r.music = last_search->rows;
        return;
      }
      r.music = search_music(q,token,p,&r.warning);
      if (!token.stop_requested() && r.warning.empty() && !r.music.empty())
        *last_search = {q,r.music,std::chrono::steady_clock::now()+std::chrono::seconds(45)};
    });
  };
  auto music_options = single_line; music_options.on_enter = music_search;
  auto online_input_guard = [&](Event event) { return online_job.valid() && !event.is_mouse() && event != Event::Tab && event != Event::TabReverse && event != Event::Custom; };
  music_input = CatchEvent(Input(&online_query, "Sarki veya sanatci", music_options),online_input_guard);
  auto search_music_button = Button("Ara", music_search, button_style);
  auto internet_add = Button("Internetten", [&] {
    if (online_job.valid()) return;
    modal = 5; online_query.clear(); online_status.clear();
    music_entries.clear(); music_matches.clear(); music_selected = 0; request_preview(); music_input->TakeFocus();
  }, button_style);
  auto download_selected = [&] {
    if (online_job.valid() || music_selected < 0 || static_cast<std::size_t>(music_selected) >= music_matches.size()) return;
    online_status = "Indirme basliyor...";
    launch(3, [match=music_matches[music_selected],folder=prefs.music_folder,preview=current_preview](OnlineResult& r, std::stop_token token, Progress p) {
      r.added.push_back(download_music(match,folder,token,p,preview));
    });
  };
  auto music_menu_options = MenuOption::Vertical(); music_menu_options.on_change = request_preview;
  music_menu_options.on_enter = download_selected;
  // Headings belong to the layout only. All indices still point to tracks.
  Box suggestions_box{}, others_box{}, music_box{}, lyrics_box{};
  // FTXUI moves its hover focus independently from the active row. Show
  // the row Enter/Download/Save would actually use, including after a wheel event.
  auto result_row = [](const EntryState& entry, bool focused) {
    auto row = text((entry.active ? "> " : "  ") + entry.label);
    if (entry.active) row |= bold;
    if (entry.active && focused) row |= inverted;
    return row;
  };
  auto guard_results = [&](Event event, const Box& box) {
    if (!event.is_mouse()) return online_job.valid() && event != Event::Tab && event != Event::TabReverse;
    const auto& mouse = event.mouse();
    if (!box.Contain(mouse.x,mouse.y)) return false;
    return online_job.valid() || mouse.button == Mouse::None ||
      (mouse.button == Mouse::Left && mouse.motion != Mouse::Pressed);
  };
  auto suggested = [&] {
    return !music_matches.empty() && music_matches.front().source == MusicSource::YouTube;
  };
  music_menu_options.entries_option.transform = [&](const EntryState& entry) -> Element {
    auto row = result_row(entry,online_music_menu->Focused());
    if (!suggested()) return row;
    if (entry.index == 0)
      return vbox({text("Bunu mu arıyordunuz?") | bold | color(tint(art.accent)) | reflect(suggestions_box),row});
    if (music_matches[entry.index].source != music_matches[entry.index-1].source)
      return vbox({text("Diğer sonuçlar") | bold | reflect(others_box),row});
    return row;
  };
  online_music_menu = CatchEvent(Menu(&music_entries,&music_selected,music_menu_options),[&](Event event) {
    if (music_entries.empty()) return false;
    if (guard_results(event,music_box)) return true;
    if (!event.is_mouse() || !suggested()) return false;
    const auto& mouse = event.mouse();
    if (mouse.button != Mouse::Left && mouse.button != Mouse::None) return false;
    return suggestions_box.Contain(mouse.x,mouse.y) ||
      (music_matches.back().source == MusicSource::YouTubeMusic && others_box.Contain(mouse.x,mouse.y));
  });
  auto download_button = Button("Indir", download_selected, button_style);
  auto online_cancel = [&] {
    if (online_job.valid()) { online_stop.request_stop(); online_status = "Islem iptal ediliyor..."; }
    else close_modal();
  };
  auto close_add_button = Button("Kapat / Esc", close_modal, button_style);
  auto close_music_button = Button("Iptal / Kapat", online_cancel, button_style);
  auto add_panel = Container::Vertical({Container::Horizontal({local_add,internet_add}),local_input,close_add_button});
  auto music_panel = Container::Vertical({Container::Horizontal({music_input,search_music_button}),online_music_menu,Container::Horizontal({download_button,close_music_button})});
  auto match_search = [&] {
    if (online_job.valid() || !lyric_target) return;
    lyric_matches.clear(); lyric_entries.clear(); match_selected=0; online_status = "Sozler araniyor...";
    launch(2, [q=online_query,length=lyric_duration](OnlineResult& r,std::stop_token token,Progress) { r.lyrics=search_lyrics(q,length,token); });
  };
  auto match_options = single_line; match_options.on_enter = match_search;
  matches_input = CatchEvent(Input(&online_query,"Sarki / sanatci adini duzeltebilirsin",match_options),online_input_guard);
  auto search_matches_button = Button("Ara",match_search,button_style);
  auto save_selected_lyrics = [&] {
    if (online_job.valid() || !lyric_target || match_selected < 0 || static_cast<std::size_t>(match_selected) >= lyric_matches.size()) return;
    std::string error;
    if (!save_lyrics(store,*lyric_target,lyric_matches[match_selected],error)) { online_status=error; return; }
    refresh_media();
    online_status = lyric_matches[match_selected].timed() ? "Zamanli sozler kaydedildi (.lrc)." : "Duz metin sozler kaydedildi (.txt); zaman bilgisi yok.";
    status = online_status;
  };
  auto match_menu_options=MenuOption::Vertical(); match_menu_options.on_enter=save_selected_lyrics;
  match_menu_options.entries_option.transform = [&](const EntryState& entry) {
    return result_row(entry,online_lyrics_menu->Focused());
  };
  online_lyrics_menu=CatchEvent(Menu(&lyric_entries,&match_selected,match_menu_options),[&](Event event) {
    return !lyric_entries.empty() && guard_results(event,lyrics_box);
  });
  auto save_matches_button=Button("Soz kaydet",save_selected_lyrics,button_style);
  auto close_matches_button=Button("Iptal / Kapat",online_cancel,button_style);
  auto matches_panel=Container::Vertical({Container::Horizontal({matches_input,search_matches_button}),online_lyrics_menu,Container::Horizontal({save_matches_button,close_matches_button})});
  auto open_add = [&] {
    if (active_playlist) return;
    if (scanning.valid()) { status="Klasor taramasi bitince sarki ekleyebilirsin."; return; }
    modal=4; local_path.clear(); online_status="Dosyalar TermWave/Music klasorune kopyalanir. Asillari korunur."; local_add->TakeFocus();
  };
  auto add_button=Button("Sarki ekle",open_add,button_style);
  auto activate_playlist = [&](std::optional<std::size_t> id) {
    if (id && *id >= playlists.lists().size()) return;
    reset_plan();
    active_playlist = id;
    const auto* list = id ? &playlists.lists()[*id] : nullptr;
    order.reset(library.tracks.size(), list, current);
    query.clear();
    selected = 0;
    library_view.top = 0;
    rebuild();
    reveal_track(current);
    close_modal();
    prepare_plan();
    status = current ? "Caliyor: " + library.tracks[*current].title : "Bir parca secip Enter'a bas.";
    if (list && list->tracks.size() != list->paths.size())
      status = std::to_string(list->paths.size() - list->tracks.size()) + " parca bu klasorde bulunamadi.";
  };
  PlaylistPanel playlist_panel(playlists, library.tracks, button_style, [&] { return tint(art.accent); },
                               activate_playlist, close_modal);
  constexpr int playlist_modal = 7;
  auto open_playlists = [&](bool edit) {
    if (scanning.valid()) { status = "Klasor taramasi devam ediyor..."; return; }
    last_library_click.reset();
    modal = playlist_modal;
    playlist_panel.open(active_playlist, edit);
  };
  auto playlist_button = Button("Playlist", [&] { open_playlists(false); }, button_style);
  auto edit_playlist_button = Button("Duzenle", [&] { open_playlists(true); }, button_style);
  auto all_songs_button = Button("Tum sarkilar", [&] { activate_playlist({}); }, button_style);
  auto controls = Container::Horizontal({prev_button, play_button, next_button, shuffle_button, repeat_button, volume_control});
  auto normal_only = [&](Component component) { return Maybe(component, [&] { return !mini_mode; }); };
  auto mini_controls = Container::Vertical({full_button, Container::Horizontal({mini_previous, mini_toggle, mini_next}),
    Container::Horizontal({list_button, mini_volume_control})});
  auto player_root = Container::Vertical({
    Maybe(Container::Horizontal({folder_input, load_button, browse_button}), [&] { return !mini_mode && !active_playlist; }),
    Maybe(Container::Horizontal({edit_playlist_button, all_songs_button}), [&] { return !mini_mode && active_playlist.has_value(); }),
    normal_only(Container::Horizontal({search,Maybe(add_button, [&] { return !active_playlist; })})),
    Maybe(menu, [&] { return !mini_mode || mini_list; }),
    normal_only(Container::Horizontal({edit_button, lyrics_button, output_button, playlist_button, mini_button})), normal_only(controls),
    Maybe(mini_controls, [&] { return mini_mode; })});
  auto root = Container::Tab({player_root, editor, lyrics_panel, output_panel,add_panel,music_panel,matches_panel,playlist_panel.component}, &modal);
  auto renderer = Renderer(root, [&] {
    const auto accent = tint(art.accent);
    const auto dims = Terminal::Size();
    paint_cover = false;
    frame_art = nullptr;
    graphics_queries = graphics.queries(dims.dimx, dims.dimy);
    screen.SetSynchronizedOutput(graphics.synchronized_output());
    const auto* track = current ? &library.tracks[*current] : nullptr;
    const auto* playlist = active_playlist ? &playlists.lists()[*active_playlist] : nullptr;
    auto cover_title = [&](const char* placeholder) {
      return track ? marquee(track->title, cover_title_marquee, modal || show_help || !audio.playing())
                   : text(placeholder);
    };
    if (mini_mode) {
      if (dims.dimx < 28 || dims.dimy < 12) return vbox({text("TERMWAVE") | color(accent),
        text("Yazi boyutunu kucult."), full_button->Render()}) | border;
      if (!mini_list) mini_player_columns = dims.dimx;
      const int player_width = mini_list ? std::min(mini_player_columns, std::max(24, dims.dimx - 18)) : dims.dimx;
      const int cover_height = std::clamp(std::min(dims.dimy - 8, (player_width - 4) / 2), 1, 20);
      paint_cover = graphics.available() && art.loaded && art.image;
      if (paint_cover) frame_art = &art;
      auto cover = paint_cover ? text("") | size(WIDTH, EQUAL, player_width - 4) |
        size(HEIGHT, EQUAL, cover_height) | reflect(cover_box) : cover_view(art, cover_height);
      mini_toggle_label = audio.playing() ? "||" : ">";
      auto mini_sound = audio.output_policy() == OutputPolicy::BitPerfect ? text("%100 sabit") | dim :
        hbox({mini_volume_control->Render() | flex, text(" " + std::to_string(prefs.volume) + "%")});
      // Use one spacer row below the cover for lyrics. Its image rectangle
      // stays fixed when L toggles, even at the smallest supported height.
      const int top_padding = (dims.dimy - 6 - cover_height) / 2;
      auto hint = player_width >= 30 ? text("L soz") : text("");
      Elements rows{hbox({text(" TERMWAVE") | bold | color(accent), filler(),
          mini_lyrics ? hint | color(accent) : hint | dim, filler(), full_button->Render()}),
        (playlist ? vbox({text(playlist_label(playlist->name, player_width - 2)) | color(accent) | hcenter, filler()})
                  : filler()) | size(HEIGHT, EQUAL, top_padding), cover | hcenter, filler(),
        cover_title("Bir parca sec.") | color(accent),
        hbox({mini_previous->Render(), mini_toggle->Render(), mini_next->Render()}) | center,
        hbox({list_button->Render(), mini_sound | flex})};
      if (mini_lyrics) {
        auto line = track ? mini_lyric(active_media.lyrics, audio.position(), player_width - 2, media_job.valid())
                          : text("Parca calmiyor.") | dim;
        rows.push_back(line | hcenter | size(HEIGHT, EQUAL, 1));
      }
      auto compact = vbox(std::move(rows)) | border | size(WIDTH, EQUAL, player_width);
      if (!mini_list) return compact;
      auto small_list = window(text(" LISTE ") | color(accent),
        entries.empty() ? text("Parca yok") : menu->Render()) | flex;
      return hbox({small_list, compact});
    }
    if (dims.dimx < 64 || dims.dimy < 20) return vbox({text("TERMWAVE") | bold | color(accent),
      text("Pencereyi en az 64 sutun x 20 satir yap."), text("Sol kapak paneli: en az 100 sutun. Cikis: Ctrl+C veya Q.")}) | border;
    if (modal == playlist_modal) return playlist_panel.component->Render();
    toggle_label = audio.playing() && !selection_differs() ? "Duraklat" : "Oynat";
    auto header = hbox({text("  TERM") | bold | color(accent), text("WAVE  ") | bold,
      text("LOCAL MUSIC / 0.11.2") | dim, filler(), playlist_button->Render(), mini_button->Render(), dims.dimx >= 80 ? text(audio.backend()) | dim : text("")});
    auto folder_row = playlist
      ? hbox({text(" " + playlist_label(playlist->name, dims.dimx - 33)) | color(accent) | bold | flex,
              edit_playlist_button->Render(), all_songs_button->Render()})
      : hbox({text(" Klasor  ") | dim, folder_input->Render() | flex, load_button->Render(), browse_button->Render()});
    auto search_row = hbox({text(" /  ") | color(accent), search->Render() | flex, text(std::to_string(visible.size()) + " parca ") | dim,
                            playlist ? text("") : add_button->Render()});
    auto list = entries.empty() ? vbox({text(scanning.valid() ? "Taraniyor..." : "Parca bulunamadi.") | center,
      text(!query.empty() ? "Esc ile aramayi temizle." : playlist ? "Duzenle ile sarki sec." :
           "MP3, FLAC, WAV veya M4A iceren bir klasor ac.") | dim | center, filler()}) : menu->Render();
    auto library_panel = window(text(playlist ? " PLAYLIST " : " KUTUPHANE ") | color(accent), list) | flex;
    Element middle = library_panel;
    const bool show_cover_panel = dims.dimx >= 100;
    // Reserve previous/current/next lyrics in every supported window size.
    // The artwork and library use the remaining height, regardless of profile.
    constexpr int lyric_height = 3;
    if (show_cover_panel) {
      // Five header rows and four transport/status rows are always visible.
      // Fit the artwork and spectrum into the remaining height, even at 20 rows.
      const int panel_height = dims.dimy - 9 - lyric_height;
      const bool show_album = track && !track->album.empty() && panel_height >= 14;
      const bool show_frequencies = panel_height >= 18;
      const int spectrum_height = panel_height >= 24 ? 5 : panel_height >= 18 ? 3 : panel_height >= 14 ? 2 : 1;
      const int cover_height = std::clamp(panel_height - 5 - int(show_album) - int(show_frequencies) - spectrum_height, 2, 16);
      paint_cover = graphics.available() && art.loaded && art.image && !modal && !show_help;
      if (paint_cover) frame_art = &art;
      // Do not build the colored block fallback behind a modal: DBox blends
      // default backgrounds, allowing its pixels to leak through lyric text.
      auto cover = (paint_cover || modal || show_help) ? text("") | size(WIDTH, EQUAL, 34) | size(HEIGHT, EQUAL, cover_height) | reflect(cover_box) : cover_view(art, cover_height);
      Elements details{cover | center,
        separator(), cover_title("Muzigine yer ac.") | bold | color(accent),
        text(track ? track->artist : "Bir parca sec.") | dim};
      if (show_album) details.push_back(text(track->album) | dim);
      details.push_back(spectrum_view(bands, accent, spectrum_height) | center);
      if (show_frequencies) details.push_back(hbox({text("40 Hz"), filler(), text(std::to_string(std::min(16000u, audio.stream_info().render_rate/2)/1000) + " kHz")}) | dim);
      auto left = window(text(" SIMDI CALAN ") | color(accent), vbox(std::move(details))) | size(WIDTH, EQUAL, 36);
      middle = hbox({left, library_panel});
    }
    auto lyric_line = active_lyric(lyrics, audio.position());
    Elements lyric_rows;
    if (lyrics.empty()) {
      if (!active_media.lyrics.plain.empty()) {
        lyric_rows.push_back(text("Sozler var; zaman bilgisi yok. L ile tamamini oku.") | dim | center);
        lyric_rows.push_back(text(active_media.lyrics.plain.front()) | color(accent) | center);
      }
      else lyric_rows = {text(media_job.valid() && current ? "Kapak ve sozler okunuyor..." : "Kapak / soz eklemek icin listeden parca secip M'ye bas.") | dim | center};
    }
    else {
      const auto index = lyric_line.value_or(0);
      if (index > 0) lyric_rows.push_back(text(lyrics[index-1].text) | dim | center);
      else lyric_rows.push_back(text(" "));
      lyric_rows.push_back(text(lyrics[index].text) | color(lyric_line ? accent : Color::GrayLight) | bold | center);
      lyric_rows.push_back(text(index + 1 < lyrics.size() ? lyrics[index+1].text : " ") | dim | center);
    }
    const double length = audio.duration(), position = audio.position();
    auto progress = hbox({text(" " + clock_text(position) + " "), gauge(length > 0 ? static_cast<float>(position / length) : 0.f) | color(accent) | flex,
      text(" " + clock_text(length) + " ")});
    auto volume_view = audio.output_policy() == OutputPolicy::BitPerfect ? text(" Ses %100 sabit ") | dim :
      hbox({text("Ses ") | dim, volume_control->Render() | size(WIDTH, EQUAL, 16), text(" " + std::to_string(prefs.volume) + "% ")});
    auto transport = hbox({prev_button->Render(), play_button->Render(), next_button->Render(), filler(), volume_view});
    auto modes = hbox({shuffle_button->Render(), text(prefs.shuffle ? " Acik  " : " Kapali  ") | color(accent),
      repeat_button->Render(), text(" " + repeat_name(prefs.repeat)) | color(accent), filler(), text("? yardim   Q cikis") | dim});
    Elements content{header, separator(), folder_row, search_row, hbox({edit_button->Render(), lyrics_button->Render(), output_button->Render()}), middle | flex};
    if (track && !show_cover_panel) content.push_back(text(track->artist + " - " + track->title) | color(accent));
    content.push_back(vbox(std::move(lyric_rows)) | size(HEIGHT, EQUAL, lyric_height));
    content.push_back(progress); content.push_back(transport); content.push_back(modes);
    content.push_back(text(clean_text(status)) | dim);
    auto result = vbox(std::move(content));
    if (modal == 1 && edit_track) {
      auto panel = vbox({text(edit_track->title) | bold | color(accent),
        text(edit_track->artist + " / " + album_scope(*edit_track)) | dim,
        separator(), text("Kapak: " + edit_media.cover_source),
        text(graphics.available() ? "Goruntu: yuksek cozunurluk (SIXEL)" : "Goruntu: blok. Net kapak icin SIXEL destekli terminal gerekir.") | dim,
        text("Sozler: " + (edit_media.lyrics.available() ? edit_media.lyrics.source : "Yok")), separator(),
        hbox({track_cover_button->Render(), album_cover_button->Render(), add_lyrics_button->Render()}),
        text("Veya dosyanin yolunu yaz, sonra ustteki dugmelerden birine bas:") | dim,
        asset_input->Render() | border, separator(),
        text("Ekledigin kaydi kaldirip otomatik okumaya don:") | dim,
        hbox({clear_track_button->Render(), clear_album_button->Render(), clear_lyrics_button->Render()}),
        find_lyrics_button->Render(),paragraph(edit_status) | color(accent), close_editor_button->Render()});
      return dbox({result | dim, window(text(" KAPAK VE SOZLER "), panel) | size(WIDTH, LESS_THAN, std::min(102,dims.dimx-2)) | clear_under | center});
    }
    if (modal == 2) {
      panel_active_lyric = current && library.tracks[*current].path == lyrics_track_path
        ? active_lyric(panel_timed_lyrics, audio.position()) : std::nullopt;
      return dbox({result | dim, window(text(" " + lyrics_title + " "), vbox({text(lyrics_source) | dim,
      separator(), lyrics_menu->Render(), close_lyrics_button->Render()})) |
      size(WIDTH, EQUAL, std::max(40,dims.dimx-8)) | size(HEIGHT, EQUAL, dims.dimy-4) | clear_under | center});
    }
    if (modal == 3) {
      const auto info = audio.stream_info();
      const auto source_text = info.source_rate ? "Kaynak: " + std::to_string(info.source_rate) + " Hz / " + std::to_string(info.source_channels) + " kanal" + (info.source_bits ? " / " + std::to_string(info.source_bits) + " bit" : "") : "Kaynak: henuz parca acilmadi";
      const auto output_text = "Uygulama: " + std::to_string(info.render_rate) + " Hz | Aygit: " + (info.output_rate ? std::to_string(info.output_rate) + " Hz / " + std::to_string(info.output_bits) + " bit" : "bagli degil");
      return dbox({result | dim, window(text(" SES CIKISI "), vbox({
      text("Etkin: " + audio.output_name()) | color(accent), separator(),
      output_menu->Render() | vscroll_indicator | frame | size(HEIGHT, EQUAL, std::clamp(dims.dimy - 19, 2, 6)),
      separator(), policy_selector->Render(), output_mode->Render(),
      text(source_text) | dim, text(output_text) | dim,
      text(output_policy == 2 ? "Exclusive zorunlu; sesi fiziksel aygittan ayarla." : "Kaynak hizi paylasimli modda Windows tarafinda donusebilir.") | dim,
      hbox({apply_output->Render(), refresh_output->Render(), close_output->Render()}),
      paragraph(output_status) | size(HEIGHT, LESS_THAN, 2) | color(accent)})) |
      size(WIDTH, EQUAL, std::min(100, dims.dimx - 2)) | clear_under | center});
    }
    if (modal == 4) {
      return dbox({result | dim,window(text(" SARKI EKLE "),vbox({
        text("Hedef: " + clean_text(utf8(managed_music_folder(prefs.music_folder)))) | dim,
        separator(),hbox({local_add->Render(),internet_add->Render()}),
        text("MP3 / FLAC / WAV / M4A; birden fazla dosya secebilirsin.") | dim,
        local_input->Render() | border,
        paragraph(online_status) | size(HEIGHT,LESS_THAN,3) | color(accent),close_add_button->Render()})) |
        size(WIDTH,EQUAL,std::min(100,dims.dimx-2)) | clear_under | center});
    }
    if (modal == 5) {
      const MusicMatch* choice = music_selected>=0 && static_cast<std::size_t>(music_selected)<music_matches.size() ? &music_matches[music_selected] : nullptr;
      int rows = std::clamp(dims.dimy-16,3,10);
      const auto& preview_art = current_preview ? current_preview->art : empty_preview;
      const bool real_preview=graphics.available() && preview_art.loaded && preview_art.image;
      auto picture = real_preview ? text("") | size(WIDTH,EQUAL,rows*2) | size(HEIGHT,EQUAL,rows) | reflect(cover_box) : cover_view(preview_art,rows);
      if (real_preview) frame_art=&preview_art;
      auto choices=music_entries.empty() ? text(online_job.valid() ? "Araniyor..." : "Henuz sonuc yok.") | dim : online_music_menu->Render() | vscroll_indicator | yframe | flex | reflect(music_box);
      std::string detail;
      if (choice) {
        if (choice->source == MusicSource::YouTube)
          detail = choice->channel.empty() ? "" : "Kanal: " + choice->channel + " / ";
        else detail = "Album: " + (choice->album.empty()?"Belirtilmemis":choice->album) + " / ";
        detail += choice->duration>0 ? clock_text(choice->duration) : "Sure bilinmiyor";
      }
      auto panel=vbox({hbox({music_input->Render() | flex,search_music_button->Render()}),separator(),
        hbox({picture | center | size(WIDTH,EQUAL,rows*2+2),choices | flex}) | flex,
        separator(),text(choice ? choice->title + (choice->artist.empty() ? "" : " / " + choice->artist) : "Bir sarki sec." ) | bold,
        text(detail) | dim,
        paragraph(online_status) | size(HEIGHT,EQUAL,2) | color(accent),hbox({download_button->Render(),close_music_button->Render()})});
      return dbox({result | dim,window(text(" INTERNETTEN SARKI EKLE "),panel) | size(WIDTH,EQUAL,dims.dimx-4) | size(HEIGHT,EQUAL,dims.dimy-4) | clear_under | center});
    }
    if (modal == 6) {
      const LyricMatch* choice=match_selected>=0 && static_cast<std::size_t>(match_selected)<lyric_matches.size() ? &lyric_matches[match_selected] : nullptr;
      auto panel=vbox({text(lyric_target ? "Parca: " + lyric_target->title + " / " + clock_text(lyric_duration) : "") | bold,
        hbox({matches_input->Render() | flex,search_matches_button->Render()}),separator(),
        lyric_entries.empty() ? text(online_job.valid()?"Araniyor...":"Sonuc yok. Aramayi degistirebilirsin.") | dim | flex : online_lyrics_menu->Render() | vscroll_indicator | yframe | flex | reflect(lyrics_box),
        separator(),text(choice ? "Album: " + (choice->album.empty()?"Belirtilmemis":choice->album) : "Sanatciyi ve surumu kontrol ederek sec.") | dim,
        text(choice && lyric_duration>0 && choice->duration>0 && std::abs(choice->duration-lyric_duration)>2 ? "Sure farkli: bu kaydin sozleri sarkiyla uyusmayabilir." : "Zamanli soz varsa LRC; yoksa duz metin kaydedilir.") | color(choice && lyric_duration>0 && choice->duration>0 && std::abs(choice->duration-lyric_duration)>2 ? Color::Yellow : accent),
        text(choice ? choice->preview : "") | dim,paragraph(online_status) | size(HEIGHT,EQUAL,2) | color(accent),
        hbox({save_matches_button->Render(),close_matches_button->Render()})});
      return dbox({result | dim,window(text(" SOZ BUL / KAYDET - LRCLIB "),panel) | size(WIDTH,EQUAL,dims.dimx-4) | size(HEIGHT,EQUAL,dims.dimy-4) | clear_under | center});
    }
    if (show_help) return dbox({result | dim, window(text(" KISAYOLLAR "), vbox({
      text("Enter: secili parcayi cal      Space: duraklat/devam"),
      text("N / P: sonraki / onceki        Sol / Sag: 5 sn sar"),
      text("+ / -: ses                    S: karisik  R: tekrar"),
      text(playlist ? "/: ara   B: playlistler        Tab: alan degistir" : "/: ara   O: klasor yolu        Tab: alan degistir"),
      text("M: secili parcaya kapak / soz  L: sozleri ac / kapat"),
      text("D: ses aygiti / exclusive / yeniden baglan"),
      text("V: mini / normal    Mini: L tek satir soz, V don, Q cik"),
      text(playlist ? "M > Soz bul / kaydet: internetten soz" : "A: sarki ekle     M > Soz bul / kaydet: internetten soz"),
      text("Esc: aramayi temizle           ?: yardim  Q: cikis"),
      text(playlist ? "Tum sarkilar ile kutuphaneye don." : "B: playlistler    Klasor yolunu yazip Enter'a bas."),
      text("M4A: FFmpeg 8.0.1 / LGPLv2.1+") | dim,
      text("Kapatmak icin Esc veya ?.") | color(accent)})) | clear_under | center});
    return result;
  });
  auto app = CatchEvent(renderer, [&](Event event) {
    // During a delayed restore the controls still have their old hit boxes.
    // A click on the size warning must not activate a hidden button.
    if (event.is_mouse() && !mini_mode && (screen.dimx() < 64 || screen.dimy() < 20)) return true;
    if (event.is_mouse() && mini_mode && (screen.dimx() < 28 || screen.dimy() < 12)) {
      full_button->OnEvent(event);
      return true;
    }
    // Other interactions break a click pair. Count every left press, including
    // buttons outside the list, so they cannot complete an old library click.
    if (event.is_mouse()) {
      const auto& mouse = event.mouse();
      if (mouse.button == Mouse::Left && mouse.motion == Mouse::Pressed) ++mouse_press_serial;
      else if (mouse.button == Mouse::Left && mouse.motion == Mouse::Released) {
        if (last_library_click) last_library_click->released = true;
      } else if (mouse.motion == Mouse::Moved) {
        if (last_library_click && (mouse.y != last_library_click->y || std::abs(mouse.x - last_library_click->x) > 2)) last_library_click.reset();
      } else if (mouse.button != Mouse::None) last_library_click.reset();
    } else if (event != Event::Custom) last_library_click.reset();
    if (auto transitioned = audio.poll_transition()) {
      for (std::size_t i = 0; i < library.tracks.size(); ++i)
        if (library.tracks[i].path == *transitioned) { adopt(i); break; }
    }
    if (graphics.consume(event.input())) return true;
    if (event == Event::Custom) {
      if (mini_mode && !terminal_window.maintain()) leave_mini();
      if (auto event_message = audio.poll_output()) status = *event_message;
      if (online_job.valid()) {
        { std::lock_guard lock(online_progress->mutex); if (!online_progress->text.empty() && !online_stop.stop_requested()) online_status = online_progress->text; }
        if (online_job.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
          auto loaded = online_job.get();
          const bool cancelled = online_stop.stop_requested();
          if (!loaded.error.empty()) online_status = loaded.error;
          else if (loaded.kind == 1 && !close_when_done) {
            if (cancelled) std::erase_if(loaded.music,[](const MusicMatch& m) {return m.source == MusicSource::YouTube;});
            music_matches = std::move(loaded.music); music_selected=0; music_entries.clear();
            for (const auto& m : music_matches) {
              const auto& credit = m.artist.empty() ? m.channel : m.artist;
              music_entries.push_back(m.title + (credit.empty() ? "" : " - " + credit) + " / " + (m.duration>0?clock_text(m.duration):"?:??"));
            }
            online_status = music_entries.empty() ? "Sarki bulunamadi. Adi veya sanatciyi degistirerek ara." : std::to_string(music_entries.size()) + " sonuc. Kaydi kontrol edip Indir'e bas.";
            if (!loaded.warning.empty()) online_status = loaded.warning;
            if (cancelled) online_status = music_entries.empty() ? "Islem iptal edildi." : "Islem iptal edildi. Mevcut sonuclar gosteriliyor.";
            request_preview(); if (!music_entries.empty()) online_music_menu->TakeFocus();
          } else if (loaded.kind == 2 && !cancelled) {
            lyric_matches=std::move(loaded.lyrics); match_selected=0; lyric_entries.clear();
            for (const auto& m : lyric_matches) {
              auto type = m.timed() ? "Zamanli" : !m.plain.empty() ? "Duz metin" : m.instrumental ? "Enstrumantal" : "Soz yok";
              lyric_entries.push_back(m.title + " - " + m.artist + " / " + clock_text(m.duration) + " [" + type + "]");
            }
            online_status = lyric_entries.empty() ? "Soz bulunamadi. Aramayi duzeltebilir veya daha sonra deneyebilirsin." : "Dogru sanatciyi ve surumu sec, sonra Soz kaydet'e bas.";
            if (!lyric_entries.empty()) online_lyrics_menu->TakeFocus(); else matches_input->TakeFocus();
          }
          if ((loaded.kind == 3 && !loaded.added.empty()) || loaded.kind == 4) {
            // A failed download publishes no track. A cancelled multi-import
            // may have committed earlier files and still needs a rescan.
            folder_text=utf8(prefs.music_folder); load_folder();
            if (!loaded.added.empty()) {
              status = std::to_string(loaded.added.size()) + " sarki eklendi.";
              online_status = status;
              if (!cancelled && !close_when_done) {
                if (loaded.added.size() == 1) { begin_lyrics(loaded.added.front()); matches_input->TakeFocus(); }
                else online_status += " Soz icin listeden parca secip M > Soz bul / kaydet'i kullan.";
              }
            }
          }
          if (close_when_done) { close_when_done=false; modal=0; menu->TakeFocus(); }
        }
      }
      if (preview_job.valid() && preview_job.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        auto picture=preview_job.get();
        if (modal == 5 && picture && picture->id == preview_id && !preview_stop.stop_requested()) {
          current_preview=picture;
          preview_cache.push_front(std::move(picture));
          if (preview_cache.size() > 6) preview_cache.pop_back();
        }
      }
      if (!preview_job.valid() && pending_preview && modal == 5 && std::chrono::steady_clock::now() >= preview_due) {
        auto match=std::move(*pending_preview); pending_preview.reset(); preview_stop=std::stop_source{};
        preview_job=std::async(std::launch::async,[match,token=preview_stop.get_token()] {
          try { return fetch_thumbnail(match,token); } catch (...) { return PreviewPtr{}; }
        });
      }
      if (scanning.valid() && scanning.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        try {
          auto found = scanning.get();
          if (!found.error.empty()) status = found.error;
          else {
            // Keep current track identity across a rescan; never reuse an old numeric index.
            fs::path playing_path = current ? library.tracks[*current].path : fs::path{};
            const auto row = selected_track();
            const auto selected_path = row ? library.tracks[*row].path : playing_path;
            reset_plan(); library = std::move(found); current.reset();
            store=MediaStore::for_library(pending_folder);
            std::optional<std::size_t> restored;
            for (std::size_t i = 0; i < library.tracks.size(); ++i) {
              if (library.tracks[i].path == playing_path) current = i;
              if (library.tracks[i].path == selected_path) restored = i;
            }
            if (!current && audio.playing()) audio.toggle();
            if (!current) {
              active_media = {};
              if (modal == 2) close_modal();
            }
            refresh_media();
            playlists.load(pending_folder, library.tracks);
            active_playlist.reset();
            order.reset(library.tracks.size(), nullptr, current);
            prefs.music_folder = pending_folder; selected = 0; rebuild();
            reveal_track(restored ? restored : current);
            status = std::to_string(library.tracks.size()) + " parca hazir. Enter ile cal.";
            if (library.skipped) status += " Okunamayan oge: " + std::to_string(library.skipped);
            if (!library.storage_warning.empty()) status += " | " + library.storage_warning;
            if (!audio.ready()) status += " | " + audio.error();
          }
        } catch (const std::exception& e) { status = std::string("Tarama basarisiz: ") + e.what(); }
      }
      if (media_job.valid() && media_job.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        try {
          auto loaded = media_job.get();
          if (current && loaded.generation == media_generation) {
            active_media = std::move(loaded.bundle);
            if (modal == 2 && lyrics_source.empty()) set_lyrics(library.tracks[*current], active_media.lyrics);
          }
        } catch (const std::exception& e) {
          status = std::string("Kapak/soz okunamadi: ") + e.what();
          if (!pending_media && modal == 2 && lyrics_source.empty()) all_lyrics = {"Sozler okunamadi."};
        }
        start_media_job();
      }
      if (prefs.volume != last_volume) { audio.volume(prefs.volume); last_volume = prefs.volume; }
      if (audio.playing() && !mini_mode && modal != playlist_modal && screen.dimx() >= 100 && screen.dimy() >= 20) {
        const auto fresh = spectrum(audio.samples(), static_cast<float>(audio.stream_info().render_rate));
        for (std::size_t i = 0; i < bands.size(); ++i) bands[i] = std::max(fresh[i], bands[i] * .82f);
      } else bands.fill(0);
      prepare_plan();
      if (current && audio.ready() && audio.ended() && !end_handled) { end_handled = true; next(true); }
      return true;
    }
    // Filter before FTXUI dispatch, including the focused list and slider.
    // Mouse events still reach the mini controls and the library drawer.
    const bool lyrics_key = event == Event::Character('l') || event == Event::Character('L');
    if (mini_mode) {
      if (event.is_mouse()) return false;
      if (event == Event::Character('q') || event == Event::Character('Q')) screen.Exit();
      else if (event == Event::Character('v') || event == Event::Character('V')) leave_mini();
      else if (lyrics_key) mini_lyrics = !mini_lyrics;
      return true;
    }
    if (event == Event::CtrlC) { screen.Exit(); return true; }
    if (modal == playlist_modal) return false;
    if (modal) {
      if (event == Event::Escape || (modal == 2 && lyrics_key)) { close_modal(); return true; }
      return false;
    }
    if (show_help) { if (event == Event::Escape || event == Event::Character('?')) show_help = false; return true; }
    if (event == Event::Escape) {
      if (!query.empty()) {
        auto row = selected_track();
        query.clear();
        rebuild();
        reveal_track(row ? row : current);
        if (!row) { library_view.top = 0; library_view.reveal_selection = false; }
      }
      menu->TakeFocus();
      return true;
    }
    if ((!active_playlist && folder_input->Focused()) || search->Focused()) return false;
    if (event == Event::Character('b') || event == Event::Character('B')) { open_playlists(false); return true; }
    if (event == Event::Character('v') || event == Event::Character('V')) { toggle_mini(); return true; }
    if (event == Event::Character('q') || event == Event::Character('Q')) { screen.Exit(); return true; }
    if (event == Event::Character('?')) { show_help = true; return true; }
    if (event == Event::Character('/')) { search->TakeFocus(); return true; }
    if (event == Event::Character('o') || event == Event::Character('O')) { if (!active_playlist) folder_input->TakeFocus(); return true; }
    if (event == Event::Character('m') || event == Event::Character('M')) { open_editor(); return true; }
    if (lyrics_key) { open_lyrics(); return true; }
    if (event == Event::Character('d') || event == Event::Character('D')) { open_outputs(); return true; }
    if (event == Event::Character('a') || event == Event::Character('A')) { open_add(); return true; }
    if (event == Event::Character(' ')) { toggle(); return true; }
    if (event == Event::Character('n') || event == Event::Character('N')) { next(false); return true; }
    if (event == Event::Character('p') || event == Event::Character('P')) { previous(); return true; }
    if (event == Event::Character('s') || event == Event::Character('S')) { reset_plan(); prefs.shuffle = !prefs.shuffle; return true; }
    if (event == Event::Character('r') || event == Event::Character('R')) { cycle_repeat(); return true; }
    if (event == Event::Character('+') || event == Event::Character('=') || event == Event::Character('-')) {
      if (audio.output_policy() == OutputPolicy::BitPerfect) status = "Bit-perfect: ses %100 sabit. Fiziksel aygittan ayarla veya D'den modu degistir.";
      else prefs.volume = std::clamp(prefs.volume + (event == Event::Character('-') ? -5 : 5), 0, 100);
      return true;
    }
    if ((event == Event::ArrowLeft || event == Event::ArrowRight) && !volume->Focused()) {
      if (current && !audio.seek(audio.position() + (event == Event::ArrowRight ? 5 : -5))) status = audio.error();
      return true;
    }
    return false;
  });
  load_folder(); menu->TakeFocus();
  {
    // FTXUI's animation listener wakes this loop even without input. Post from
    // the UI thread, so closing a screen cannot race a background PostEvent.
    using namespace std::chrono;
    ftxui::Loop loop(&screen, app);
    auto last_tick = steady_clock::now() - seconds(1);
    while (!loop.HasQuitted()) {
      const bool busy = audio.playing() || scanning.valid() || media_job.valid() ||
          online_job.valid() || preview_job.valid() || pending_preview || prefs.volume != last_volume;
      const auto interval = milliseconds(busy ? 50 : 250);
      const auto now = steady_clock::now();
      if (now - last_tick >= interval) {
        last_tick = now - last_tick >= interval * 2 ? now : last_tick + interval;
        screen.PostEvent(Event::Custom);
      }
      loop.RunOnceBlocking();
    }
  }
  scan_stop.request_stop();
  online_stop.request_stop(); preview_stop.request_stop();
  if (online_job.valid()) online_job.wait();
  if (preview_job.valid()) preview_job.wait();
  std::string error;
  if (!save_preferences(settings_path(), prefs, error)) std::cerr << "Ayarlar kaydedilemedi: " << error << '\n';
  return 0;
}
}
