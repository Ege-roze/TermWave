#pragma once
#include "termwave/artwork.hpp"
namespace tw {
enum class MediaAsset { TrackCover, AlbumCover, Lyrics };
struct LyricsDocument {
  std::vector<Lyric> timed;
  std::vector<std::string> plain;
  std::string source;
  bool available() const { return !timed.empty() || !plain.empty(); }
};
struct MediaBundle {
  Artwork artwork;
  LyricsDocument lyrics;
  std::string cover_source;
};
LyricsDocument decode_lyrics(std::span<const unsigned char> data);
std::string album_scope(const Track& track);
class MediaStore {
 public:
  MediaStore() : root_(settings_path().parent_path() / "media"), portable_(true) {}
  explicit MediaStore(fs::path root) : root_(std::move(root)) {}
  static MediaStore for_library(const fs::path& folder);
  MediaBundle load(const Track& track) const;
  LyricsDocument load_lyrics(const Track& track) const;
  bool import_file(const Track& track, MediaAsset kind, const fs::path& source, std::string& error) const;
  bool remove_override(const Track& track, MediaAsset kind, std::string& error) const;
  fs::path asset_path(const Track& track, MediaAsset kind) const;
  bool save_text(const Track& track, std::string_view text, std::string& error) const;
  bool save_cover(const Track& track, std::span<const unsigned char> bytes, std::string& error) const;
 private:
  fs::path root_;
  bool portable_ = false;
  fs::path central_;
  std::vector<fs::path> override_paths(const Track& track, MediaAsset kind) const;
  LyricsDocument sidecar_lyrics(const Track& track) const;
};
}
