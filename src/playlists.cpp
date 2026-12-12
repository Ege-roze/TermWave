#include "termwave/playlists.hpp"
#include "storage.hpp"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <fstream>
#include <numeric>
#include <unordered_set>
#ifdef _WIN32
#include <windows.h>
#endif

namespace tw {
namespace {
using Json = nlohmann::json;
constexpr std::size_t max_file_size = 16 * 1024 * 1024;

std::string track_key(const fs::path& path, const fs::path& root) {
  auto relative = path.lexically_normal().lexically_relative(root);
#ifdef _WIN32
  auto native = relative.native();
  if (!native.empty()) CharLowerBuffW(native.data(), static_cast<DWORD>(native.size()));
  relative = native;
#endif
  const auto u8 = relative.generic_u8string();
  return {reinterpret_cast<const char*>(u8.data()), u8.size()};
}

std::string trimmed(std::string name) {
  name = clean_text(std::move(name));
  name.erase(0, name.find_first_not_of(' '));
  name.erase(name.find_last_not_of(' ') + 1);
  return name;
}

bool read_catalog(const fs::path& path, std::string& data) {
  data.clear();
  std::error_code ec;
  if (!fs::exists(path, ec)) return !ec;
  const auto size = fs::file_size(path, ec);
  if (ec || !size || size > max_file_size) return false;
  std::ifstream input(path, std::ios::binary);
  data.resize(static_cast<std::size_t>(size));
  return static_cast<bool>(input.read(data.data(), static_cast<std::streamsize>(size)));
}
}

void Playlists::load(const fs::path& folder, const std::vector<Track>& tracks) {
  lists_.clear();
  keys_.clear();
  index_.clear();
  const auto root = termwave_folder(folder);
  file_ = root / "Playlists" / "playlists.json";
  for (const auto& track : tracks) {
    keys_.push_back(track_key(track.path, root));
    index_.emplace(keys_.back(), keys_.size() - 1);
  }

  error_ = "Playlist dosyasi okunamadi. Kayitlar korunuyor.";
  if (!read_catalog(file_, snapshot_)) return;
  if (snapshot_.empty()) { error_.clear(); return; }
  std::vector<Playlist> loaded;
  std::unordered_set<std::string> names;
  try {
    const auto data = Json::parse(snapshot_);
    if (data.at("version") != 1 || !data.at("playlists").is_array()) return;
    for (const auto& item : data.at("playlists")) {
      Playlist list;
      list.name = trimmed(item.at("name").get<std::string>());
      if (list.name.empty() || !names.insert(search_key(list.name)).second) return;
      list.paths = item.at("tracks").get<std::vector<std::string>>();
      std::unordered_set<std::string> seen;
      for (const auto& path : list.paths) {
        if (path.empty() || !seen.insert(path).second) return;
        // A saved path can only select an entry from the current scan.
        if (auto it = index_.find(path); it != index_.end()) list.tracks.push_back(it->second);
      }
      loaded.push_back(std::move(list));
    }
  } catch (const Json::exception&) { return; }
  lists_ = std::move(loaded);
  error_.clear();
}

bool Playlists::commit(std::vector<Playlist> next, std::string& error) {
  if (!error_.empty()) { error = error_; return false; }
  std::string data;
  try {
    Json rows = Json::array();
    for (const auto& list : next) rows.push_back({{"name",list.name},{"tracks",list.paths}});
    data = Json{{"version",1},{"playlists",std::move(rows)}}.dump(2) + "\n";
  } catch (const Json::exception&) { error = "Playlist verisi kaydedilemedi."; return false; }
  if (data.size() > max_file_size) { error = "Playlist dosyasi cok buyuk."; return false; }
  std::string disk;
  if (!read_catalog(file_, disk) || disk != snapshot_) {
    error = "Playlist dosyasi degisti. Klasoru yeniden ac."; return false;
  }
  if (!atomic_bytes(file_, {reinterpret_cast<const unsigned char*>(data.data()), data.size()}, error)) return false;
  snapshot_ = std::move(data);
  lists_ = std::move(next);
  error.clear();
  return true;
}

bool Playlists::save(std::optional<std::size_t> id, std::string name,
                     const std::vector<std::size_t>& selection, std::string& error) {
  if (id && *id >= lists_.size()) { error = "Playlist bulunamadi."; return false; }
  name = trimmed(std::move(name));
  if (name.empty()) { error = "Playlist adi yaz."; return false; }
  if (name.size() > 160) { error = "Daha kisa bir ad yaz."; return false; }
  const auto key = search_key(name);
  for (std::size_t i = 0; i < lists_.size(); ++i) {
    if (id != i && search_key(lists_[i].name) == key) {
      error = "Bu isimde bir playlist var."; return false;
    }
  }

  Playlist updated{std::move(name), {}, selection};
  std::unordered_set<std::string> seen;
  for (auto i : selection) {
    if (i >= keys_.size() || keys_[i].empty() || !seen.insert(keys_[i]).second) {
      error = "Gecersiz parca secimi."; return false;
    }
  }
  // Leave temporarily missing items in their slots on edits and renames.
  auto track = selection.begin();
  if (id) {
    for (const auto& old : lists_[*id].paths) {
      if (!index_.contains(old)) updated.paths.push_back(old);
      else if (track != selection.end()) updated.paths.push_back(keys_[*track++]);
    }
  }
  while (track != selection.end()) updated.paths.push_back(keys_[*track++]);
  if (updated.paths.empty()) { error = "En az bir sarki sec."; return false; }
  auto next = lists_;
  if (id) next[*id] = std::move(updated);
  else next.push_back(std::move(updated));
  return commit(std::move(next), error);
}

bool Playlists::remove(std::size_t id, std::string& error) {
  if (id >= lists_.size()) { error = "Playlist bulunamadi."; return false; }
  auto next = lists_;
  next.erase(next.begin() + id);
  return commit(std::move(next), error);
}

void TrackSequence::reset(std::size_t size, const Playlist* playlist, std::optional<std::size_t> current) {
  if (playlist) tracks_ = playlist->tracks;
  else {
    tracks_.resize(size);
    std::iota(tracks_.begin(), tracks_.end(), std::size_t{0});
  }
  order_ = PlaybackOrder{};
  if (current) remember(*current);
}

std::optional<std::size_t> TrackSequence::position(std::size_t track) const {
  const auto it = std::find(tracks_.begin(), tracks_.end(), track);
  if (it == tracks_.end()) return {};
  return it - tracks_.begin();
}

void TrackSequence::remember(std::size_t track) {
  if (auto pos = position(track)) order_.remember(*pos);
}

std::optional<std::size_t> TrackSequence::next(std::size_t current, Repeat repeat, bool shuffle, bool automatic) {
  if (tracks_.empty()) return {};
  const auto pos = position(current);
  if (!pos) return tracks_.front();
  if (auto next = order_.next(tracks_.size(), *pos, repeat, shuffle, automatic)) return tracks_[*next];
  return {};
}

std::optional<std::size_t> TrackSequence::previous(std::size_t current) {
  if (tracks_.empty()) return {};
  const auto pos = position(current);
  if (!pos) return tracks_.back();
  if (auto prev = order_.previous(tracks_.size(), *pos)) return tracks_[*prev];
  return {};
}

std::vector<std::size_t> TrackSequence::filter(const std::vector<Track>& tracks, const std::string& query) const {
  if (query.empty()) return tracks_;
  std::vector<bool> matches(tracks.size());
  for (auto i : filter_tracks(tracks, query)) matches[i] = true;
  std::vector<std::size_t> result;
  for (auto i : tracks_) if (matches[i]) result.push_back(i);
  return result;
}
}
