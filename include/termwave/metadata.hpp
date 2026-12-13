#pragma once
#include "termwave/core.hpp"
namespace tw {
struct AudioFileInfo {
  int rate = 0, channels = 0, bits = 0;
  double duration = 0;
  bool integer_lossless = false;
};
AudioFileInfo read_audio_info(const fs::path& path);
struct EmbeddedMedia {
  std::vector<std::vector<unsigned char>> covers;
  bool has_cover = false;
  std::string lyrics_text;
  std::vector<Lyric> synced;
};
// Source audio is always opened read-only. Missing or malformed tags retain filename fallbacks.
void read_track_tags(Track& track);
EmbeddedMedia read_embedded_media(const fs::path& path, bool include_covers = true);
}
