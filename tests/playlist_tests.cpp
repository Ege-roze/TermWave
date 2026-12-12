#include "termwave/playlists.hpp"
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <utility>

namespace {
using namespace tw;
using Rows = std::vector<std::size_t>;
void check(bool ok, const char* reason) {
  if (!ok) throw std::runtime_error(reason);
}
void check_playlists(const fs::path& root) {
  const auto folder = root / "library";
  const auto managed = managed_music_folder(folder);
  const auto file = termwave_folder(folder) / "Playlists" / "playlists.json";
  const Track a{managed / "a.mp3", "A", "Bir"};
  const Track b{managed / from_utf8("Büşra.m4a"), "A", "Bir"};
  const Track c{folder / "external.flac", "B", "İki"};
  std::vector<Track> tracks{a, b, c};
  Playlists store;
  std::string error;
  store.load(folder, tracks);
  check(store.error().empty() && !fs::exists(file), "Unexpected write on open");
  check(!store.save({}, "  ", {0}, error), "Blank name");
  check(!store.save({}, "Test", {}, error), "Empty list");
  check(!store.save({}, "Test", {1,1}, error), "Duplicate track");
  check(!store.save({}, "Test", {3}, error), "Unknown track");
  check(store.save({}, "  KIŞ  ", {1,2,0}, error), "Save failed");
  check(!store.save({}, "kış", {1}, error), "Case-insensitive duplicate");
  check(store.save({}, "Jazz", {0}, error), "Second playlist");
  check(store.lists().at(0).name == "KIŞ" && fs::is_regular_file(file), "Storage location");
  // The default startup scan excludes external audio that was visible in the parent.
  store.load(termwave_folder(folder), {a,b});
  check(store.lists().at(0).tracks == Rows{1,0}, "Ambiguous title or missing files");
  check(store.save(0, "Sonbahar", {1,0}, error), "Rename");
  store.load(folder, {c,b,a});
  check(store.lists().at(0).tracks == Rows{1,0,2}, "Order lost when external track reappeared");
  check(store.lists().at(0).name == "Sonbahar", "Renamed list not saved");
  check(store.lists().at(1).tracks == Rows{2}, "Other list changed");
  Playlists other;
  other.load(folder, {c,b,a});
  check(store.remove(0, error), "Remove failed");
  check(!other.remove(0, error), "Stale write overwrote newer changes");
  check(other.lists().size() == 2, "Write failure changed lists");
  store.load(root / "elsewhere", tracks);
  check(store.lists().empty(), "Library isolation");
  store.load(folder, tracks);
  check(store.lists().size() == 1 && store.lists().front().name == "Jazz", "Wrong playlist removed");
  for (const auto* invalid : {"", "broken", R"({"version":2,"playlists":[]})", R"({"version":1,"playlists":[{}]})"}) {
    std::ofstream(file) << invalid;
    store.load(folder, tracks);
    check(!store.error().empty() && !store.save({}, "New", {1}, error), "Damaged data accepted");
    std::ifstream in(file);
    check(std::string(std::istreambuf_iterator<char>(in), {}) == invalid, "Damaged data overwritten");
  }
}
void check_order() {
  std::vector<Track> tracks{{{}, "Blue"}, {{}, "Missing"}, {{}, "Blue moon"}, {{}, "Green"}};
  Playlist list{"Order", {}, {2,0,3}};
  TrackSequence sequence;
  sequence.reset(4, &list, 1);
  check(sequence.filter(tracks, "BLUE") == Rows{2,0}, "Filter lost order");
  check(sequence.filter(tracks, "Missing").empty(), "Search escaped list");
  check(sequence.next(1, Repeat::Off, false, true) == 2, "Entry from outside");
  check(sequence.previous(1) == 3, "Reverse entry");
  check(sequence.next(2, Repeat::Off, false, true) == 0, "Next mismatch");
  check(!sequence.next(3, Repeat::Off, false, true), "Autoplay passed end");
  check(sequence.next(3, Repeat::Off, false, false) == 2, "Manual wrap");
  check(sequence.next(3, Repeat::All, false, true) == 2, "Repeat list");
  check(sequence.next(0, Repeat::One, true, true) == 0, "Repeat one");
  for (int i = 0; i < 100; ++i) {
    const auto next = sequence.next(2, Repeat::Off, true, true);
    check(next == 0 || next == 3, "Shuffle escaped playlist");
  }
  sequence.remember(2);
  sequence.remember(3);
  check(sequence.previous(3) == 2, "History not mapped");
  sequence.reset(4, nullptr, 0);
  check(sequence.previous(0) == 3 && sequence.next(0, Repeat::Off, false, true) == 1, "Reset");
  list.tracks.clear();
  sequence.reset(4, &list, 2);
  check(!sequence.previous(2) && !sequence.next(2, Repeat::All, true, false), "Empty list");
}
}

int main() {
  const auto temp = tw::fs::temp_directory_path() /
    ("termwave-playlists-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
  try {
    check_playlists(temp);
    check_order();
    tw::fs::remove_all(temp);
  } catch (const std::exception& e) {
    tw::fs::remove_all(temp);
    std::cerr << e.what() << '\n';
    return 1;
  }
}
