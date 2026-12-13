#include "termwave/core.hpp"
#include "termwave/metadata.hpp"
#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <limits>
#include <numbers>
#include <regex>
#include <sstream>
#ifdef _WIN32
#include <windows.h>
#endif

namespace tw {
std::string utf8(const fs::path& path) {
  const auto s = path.u8string();
  return {reinterpret_cast<const char*>(s.data()), s.size()};
}
fs::path from_utf8(std::string_view s) {
  return fs::path(std::u8string(reinterpret_cast<const char8_t*>(s.data()), s.size()));
}
std::string clean_text(std::string s) {
  // Never allow file names / lyrics to inject terminal control sequences.
  for (char& c : s) if (static_cast<unsigned char>(c) < 32 || c == 127) c = ' ';
  return s;
}
std::string lower_ascii(std::string s) {
  for (char& c : s) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
  return s;
}
std::string search_key(std::string s) {
  s = lower_ascii(std::move(s));
  for (const auto& [from, to] : std::array<std::pair<std::string_view, std::string_view>, 7>{{
      {"Ç", "ç"}, {"Ğ", "ğ"}, {"İ", "i"}, {"ı", "i"}, {"Ö", "ö"}, {"Ş", "ş"}, {"Ü", "ü"}}}) {
    std::size_t at = 0;
    while ((at = s.find(from, at)) != std::string::npos) { s.replace(at, from.size(), to); at += to.size(); }
  }
  return s;
}
std::string clock_text(double seconds) {
  if (!std::isfinite(seconds) || seconds < 0) seconds = 0;
  const auto value = static_cast<long long>(std::min(seconds, 359999.0));
  std::ostringstream out;
  if (value >= 3600) out << value / 3600 << ':' << std::setw(2) << std::setfill('0') << value / 60 % 60;
  else out << value / 60;
  out << ':' << std::setw(2) << std::setfill('0') << value % 60;
  return out.str();
}
fs::path termwave_folder(const fs::path& library_folder) {
  auto base = library_folder.lexically_normal();
  if (base.filename().empty()) base = base.parent_path();
  // Opening TermWave itself or its Music subtree must not create nested stores.
  for (auto p=base; !p.empty(); p=p.parent_path()) {
    if (lower_ascii(utf8(p.filename())) == "termwave") return p;
    if (p == p.parent_path()) break;
  }
  return base / "TermWave";
}
fs::path managed_music_folder(const fs::path& library_folder) { return termwave_folder(library_folder) / "Music"; }
bool prepare_storage(const fs::path& library_folder, std::string& error) {
  std::error_code ec;
  if (!fs::is_directory(library_folder, ec)) { error="Muzik klasoru bulunamadi."; return false; }
  auto root=termwave_folder(library_folder);
  for (const auto& path : {root, root/"Music", root/"Media"}) {
    fs::create_directories(path,ec);
    if (ec) { error="TermWave klasoru olusturulamadi: " + ec.message(); return false; }
  }
  error.clear(); return true;
}
namespace {
std::string indexed_text(const Track& t) {
  return search_key(t.title + " " + t.artist + " " + t.album + " " + utf8(t.path.filename()));
}
}
bool Track::matches(std::string_view normalized_query) const {
  if (normalized_query.empty()) return true;
  if (search_text.empty()) return indexed_text(*this).contains(normalized_query);
  return search_text.contains(normalized_query);
}
Library scan_library(const fs::path& folder, std::stop_token stop) {
  Library result;
  std::error_code ec;
  if (!fs::is_directory(folder, ec)) { result.error = "Muzik klasoru bulunamadi: " + clean_text(utf8(folder)); return result; }
  fs::recursive_directory_iterator it(folder, fs::directory_options::skip_permission_denied, ec), end;
  if (ec) { result.error = "Klasor okunamadi: " + ec.message(); return result; }
  for (; it != end; it.increment(ec)) {
    if (stop.stop_requested()) return {};
    if (ec) { ++result.skipped; ec.clear(); continue; }
    std::error_code entry_error;
    if (it->is_directory(entry_error) && lower_ascii(utf8(it->path().parent_path().filename())) == "termwave") {
      const auto name = lower_ascii(utf8(it->path().filename()));
      if (name == ".partial" || name == "media" || name == "playlists" || name == "albums" || name == "tracks")
        it.disable_recursion_pending();
      continue;
    }
    if (!it->is_regular_file(entry_error)) { if (entry_error) ++result.skipped; continue; }
    const auto extension = lower_ascii(utf8(it->path().extension()));
    if (extension != ".mp3" && extension != ".flac" && extension != ".wav" && extension != ".m4a") continue;
    Track track{it->path(), clean_text(utf8(it->path().stem())), "Bilinmeyen sanatci"};
    if (const auto split = track.title.find(" - "); split != std::string::npos && split > 0) {
      track.artist = track.title.substr(0, split); track.title.erase(0, split + 3);
    }
    read_track_tags(track);
    track.search_text = indexed_text(track);
    result.tracks.push_back(std::move(track));
  }
  if (ec) ++result.skipped;
  if (stop.stop_requested()) return {};
  std::sort(result.tracks.begin(), result.tracks.end(), [](const auto& a, const auto& b) { return a.path.native() < b.path.native(); });
  return result;
}
std::vector<std::size_t> filter_tracks(const std::vector<Track>& tracks, std::string query) {
  query = search_key(std::move(query));
  std::vector<std::size_t> result;
  result.reserve(tracks.size());
  for (std::size_t i = 0; i < tracks.size(); ++i)
    if (tracks[i].matches(query)) result.push_back(i);
  return result;
}
std::vector<Lyric> parse_lrc(std::string_view content) {
  std::vector<Lyric> result;
  if (content.size() > 2 * 1024 * 1024) return result;
  std::istringstream input{std::string(content)};
  std::string line;
  static const std::regex timestamp(R"(\[(\d{1,5}):(\d{2})(?:[.:](\d{1,3}))?\])");
  static const std::regex offset_re(R"(\[offset:([+-]?\d{1,9})\])", std::regex::icase);
  std::size_t text_budget = 4 * 1024 * 1024;
  std::int64_t offset = 0;
  while (std::getline(input, line)) {
    if (!line.empty() && line.back() == '\r') line.pop_back();
    if (line.size() > 16384 || !line.contains('[')) continue;
    std::smatch match;
    if (std::regex_search(line, match, offset_re)) { offset = std::stoll(match[1].str()); continue; }
    std::vector<std::int64_t> stamps;
    std::size_t text_start = 0;
    for (std::sregex_iterator it(line.begin(), line.end(), timestamp), end; it != end; ++it) {
      const auto& m = *it;
      auto seconds = std::stoll(m[2].str());
      if (seconds >= 60) continue;
      std::string fraction = m[3].str();
      while (fraction.size() < 3) fraction += '0';
      stamps.push_back((std::stoll(m[1].str()) * 60 + seconds) * 1000 + std::stoll(fraction));
      text_start = static_cast<std::size_t>(m.position() + m.length());
    }
    if (stamps.empty()) continue;
    // A single text can have many time tags. Bound the expanded result too.
    const auto phrase = clean_text(line.substr(text_start));
    if (stamps.size() + result.size() > 10000 || phrase.size() > text_budget / stamps.size()) return {};
    text_budget -= stamps.size() * phrase.size();
    for (auto ms : stamps) result.push_back({ms, phrase});
  }
  // LRC positive offset means lyrics should be displayed earlier.
  for (auto& item : result) item.ms = std::max<std::int64_t>(0, item.ms - offset);
  std::stable_sort(result.begin(), result.end(), [](const auto& a, const auto& b) { return a.ms < b.ms; });
  return result;
}
std::vector<Lyric> load_lrc(const fs::path& track) {
  auto path = track; path.replace_extension(".lrc");
  std::error_code ec; const auto size = fs::file_size(path, ec);
  if (ec || size > 2 * 1024 * 1024) return {};
  std::ifstream file(path, std::ios::binary);
  return parse_lrc(std::string(std::istreambuf_iterator<char>(file), {}));
}
std::optional<std::size_t> active_lyric(const std::vector<Lyric>& lines, double seconds) {
  if (!std::isfinite(seconds)) return {};
  const auto ms = static_cast<std::int64_t>(std::clamp(seconds * 1000, 0.0, 1e12));
  auto it = std::upper_bound(lines.begin(), lines.end(), ms, [](auto time, const auto& line) { return time < line.ms; });
  if (it == lines.begin()) return {};
  return static_cast<std::size_t>(it - lines.begin() - 1);
}
fs::path settings_path() {
#ifdef _WIN32
  if (const auto* value = _wgetenv(L"APPDATA")) return fs::path(value) / L"TermWave" / L"settings.txt";
#else
  if (const auto* value = std::getenv("XDG_CONFIG_HOME")) return fs::path(value) / "termwave/settings.txt";
  if (const auto* value = std::getenv("HOME")) return fs::path(value) / ".config/termwave/settings.txt";
#endif
  return fs::path("termwave-settings.txt");
}
Preferences load_preferences(const fs::path& path) {
  Preferences p;
  std::ifstream file(path);
  std::string line;
  while (std::getline(file, line)) {
    if (line.size() > 65536) continue;
    std::istringstream row(line); std::string key; row >> key;
    if (key == "folder") { std::string value; if (row >> std::quoted(value)) p.music_folder = from_utf8(value); }
    if (key == "volume") { int value; if (row >> value) p.volume = std::clamp(value, 0, 100); }
    if (key == "repeat") { int value; if (row >> value && value >= 0 && value <= 2) p.repeat = static_cast<Repeat>(value); }
    if (key == "shuffle") { int value; if (row >> value) p.shuffle = value != 0; }
    if (key == "output") { std::string value; if (row >> std::quoted(value) && value.size() <= 2048) p.output_device = value; }
    if (key == "exclusive") { int value; if (row >> value) p.exclusive = value == 1; }
    if (key == "output_policy") { int value; if (row >> value && value >= 0 && value <= 2) p.output_policy = static_cast<OutputPolicy>(value); }
  }
  return p;
}
bool save_preferences(const fs::path& path, const Preferences& p, std::string& error) {
  std::error_code ec;
  if (!path.parent_path().empty()) fs::create_directories(path.parent_path(), ec);
  if (ec) { error = ec.message(); return false; }
  auto temp = path;
  temp += ".tmp-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
  {
    std::ofstream file(temp, std::ios::binary | std::ios::trunc);
    file << "folder " << std::quoted(utf8(p.music_folder)) << '\n'
         << "volume " << std::clamp(p.volume, 0, 100) << '\n'
         << "repeat " << static_cast<int>(p.repeat) << '\n'
         << "shuffle " << p.shuffle << '\n'
         << "output " << std::quoted(p.output_device) << '\n'
         << "exclusive " << p.exclusive << '\n'
         << "output_policy " << static_cast<int>(p.output_policy) << '\n';
    file.close();
    if (!file) { error = "Ayar dosyasi yazilamadi"; fs::remove(temp, ec); return false; }
  }
#ifdef _WIN32
  if (!MoveFileExW(temp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
    error = "Ayar dosyasi degistirilemedi (" + std::to_string(GetLastError()) + ")";
    fs::remove(temp, ec); return false;
  }
#else
  fs::rename(temp, path, ec);
  if (ec) { error = ec.message(); fs::remove(temp, ec); return false; }
#endif
  return true;
}
void PlaybackOrder::remember(std::size_t index) {
  if (history_.empty() || history_.back() != index) history_.push_back(index);
  if (history_.size() > 1000) history_.erase(history_.begin());
}
std::optional<std::size_t> PlaybackOrder::next(std::size_t size, std::size_t current, Repeat repeat, bool shuffle, bool automatic) {
  if (size == 0 || current >= size) return {};
  if (automatic && repeat == Repeat::One) return current;
  if (shuffle && size > 1) {
    auto n = std::uniform_int_distribution<std::size_t>(0, size - 2)(rng_);
    return n >= current ? n + 1 : n;
  }
  if (current + 1 < size) return current + 1;
  if (repeat == Repeat::All || !automatic) return 0;
  return {};
}
std::optional<std::size_t> PlaybackOrder::previous(std::size_t size, std::size_t current) {
  if (!size || current >= size) return {};
  if (!history_.empty() && history_.back() == current) history_.pop_back();
  while (!history_.empty()) {
    auto result = history_.back(); history_.pop_back();
    if (result < size) return result;
  }
  return current == 0 ? size - 1 : current - 1;
}
std::array<float, band_count> spectrum(const std::array<float, fft_size>& pcm, float rate) {
  if (!std::isfinite(rate) || rate <= 80) return {};
  std::array<std::complex<float>, fft_size> values{};
  static const auto window = [] {
    std::array<float, fft_size> w{};
    for (std::size_t i = 0; i < fft_size; ++i)
      w[i] = 0.5f - 0.5f * std::cos(2.f * std::numbers::pi_v<float> * float(i) / float(fft_size - 1));
    return w;
  }();
  for (std::size_t i = 0; i < fft_size; ++i) values[i] = pcm[i] * window[i];
  for (std::size_t i = 1, j = 0; i < fft_size; ++i) {
    std::size_t bit = fft_size >> 1;
    for (; j & bit; bit >>= 1) j ^= bit;
    j ^= bit;
    if (i < j) std::swap(values[i], values[j]);
  }
  for (std::size_t length = 2; length <= fft_size; length *= 2) {
    const auto step = std::polar(1.f, -2.f * std::numbers::pi_v<float> / float(length));
    for (std::size_t i = 0; i < fft_size; i += length) {
      std::complex<float> w = 1;
      for (std::size_t j = 0; j < length / 2; ++j) {
        auto a = values[i + j], b = values[i + j + length / 2] * w;
        values[i + j] = a + b; values[i + j + length / 2] = a - b; w *= step;
      }
    }
  }
  std::array<float, band_count> result{};
  const float span = std::min(16000.f, rate*.5f) / 40.f;
  for (std::size_t band = 0; band < band_count; ++band) {
    auto low = std::clamp(std::size_t(40.f * std::pow(span, float(band) / band_count) * fft_size / rate), std::size_t(1), fft_size / 2 - 1);
    auto high = std::clamp(std::size_t(40.f * std::pow(span, float(band + 1) / band_count) * fft_size / rate), low + 1, fft_size / 2);
    float amplitude = 0;
    for (auto bin = low; bin < high; ++bin) amplitude = std::max(amplitude, std::abs(values[bin]) * 4.f / fft_size);
    result[band] = std::clamp((20.f * std::log10(std::max(amplitude, 1e-6f)) + 65.f) / 65.f, 0.f, 1.f);
  }
  return result;
}
}
