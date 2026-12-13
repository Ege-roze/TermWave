#pragma once
#include <array>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <random>
#include <stop_token>
#include <string>
#include <string_view>
#include <vector>

namespace tw {
namespace fs = std::filesystem;
std::string utf8(const fs::path& path);
fs::path from_utf8(std::string_view value);
std::string clean_text(std::string value);
std::string lower_ascii(std::string value);
std::string search_key(std::string value);
std::string clock_text(double seconds);

struct Track {
  fs::path path;
  std::string title, artist, album, album_artist;
  bool tagged = false;
  // Filled once by the scanner after reading the final display tags.
  std::string search_text;
  bool matches(std::string_view normalized_query) const;
};
struct Library { std::vector<Track> tracks; std::size_t skipped = 0; std::string error, storage_warning; };
Library scan_library(const fs::path& folder, std::stop_token stop = {});
fs::path termwave_folder(const fs::path& library_folder);
fs::path managed_music_folder(const fs::path& library_folder);
bool prepare_storage(const fs::path& library_folder, std::string& error);
std::vector<std::size_t> filter_tracks(const std::vector<Track>& tracks, std::string query);

struct Lyric { std::int64_t ms; std::string text; };
std::vector<Lyric> parse_lrc(std::string_view content);
std::vector<Lyric> load_lrc(const fs::path& track);
std::optional<std::size_t> active_lyric(const std::vector<Lyric>& lines, double seconds);

enum class Repeat { Off, All, One };
enum class OutputPolicy { Standard, SourceRate, BitPerfect };
struct Preferences {
  fs::path music_folder;
  int volume = 70;
  Repeat repeat = Repeat::Off;
  bool shuffle = false;
  std::string output_device;
  bool exclusive = false;
  OutputPolicy output_policy = OutputPolicy::Standard;
};
fs::path settings_path();
Preferences load_preferences(const fs::path& path);
bool save_preferences(const fs::path& path, const Preferences& prefs, std::string& error);

class PlaybackOrder {
 public:
  explicit PlaybackOrder(unsigned seed = std::random_device{}()) : rng_(seed) {}
  std::optional<std::size_t> next(std::size_t size, std::size_t current, Repeat repeat, bool shuffle, bool automatic);
  std::optional<std::size_t> previous(std::size_t size, std::size_t current);
  void remember(std::size_t index);
 private:
  std::mt19937 rng_;
  std::vector<std::size_t> history_;
};
constexpr std::size_t fft_size = 2048;
constexpr std::size_t band_count = 32;
std::array<float, band_count> spectrum(const std::array<float, fft_size>& pcm, float sample_rate = 48000);
}
