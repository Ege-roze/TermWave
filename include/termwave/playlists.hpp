#pragma once
#include "termwave/core.hpp"
#include <unordered_map>

namespace tw {
struct Playlist {
  std::string name;
  std::vector<std::string> paths;
  std::vector<std::size_t> tracks;  // Resolved indexes in the current scan.
};

class Playlists {
 public:
  void load(const fs::path& folder, const std::vector<Track>& tracks);
  const std::vector<Playlist>& lists() const { return lists_; }
  const std::string& error() const { return error_; }
  // No id creates a new list. Edits keep references missing from this scan.
  bool save(std::optional<std::size_t> id, std::string name,
            const std::vector<std::size_t>& selection, std::string& error);
  bool remove(std::size_t id, std::string& error);
 private:
  bool commit(std::vector<Playlist> next, std::string& error);
  fs::path file_;
  std::string snapshot_, error_;
  std::vector<std::string> keys_;
  std::unordered_map<std::string, std::size_t> index_;
  std::vector<Playlist> lists_;
};

// Playback history uses positions within the chosen list. The player and
// media store always receive indexes in the full library, never row numbers.
class TrackSequence {
 public:
  void reset(std::size_t size, const Playlist* playlist, std::optional<std::size_t> current);
  void remember(std::size_t track);
  bool contains(std::size_t track) const { return position(track).has_value(); }
  std::optional<std::size_t> next(std::size_t current, Repeat repeat, bool shuffle, bool automatic);
  std::optional<std::size_t> previous(std::size_t current);
  std::vector<std::size_t> filter(const std::vector<Track>& tracks, const std::string& query) const;
 private:
  std::optional<std::size_t> position(std::size_t track) const;
  std::vector<std::size_t> tracks_;
  PlaybackOrder order_;
};
}
