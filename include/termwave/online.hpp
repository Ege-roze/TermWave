#pragma once
#include "termwave/media.hpp"
#include <functional>
#include <stop_token>
namespace tw {
using Progress = std::function<void(std::string)>;
struct HttpResult { int status = 0; std::string body, retry_after; };
HttpResult http_get(const std::string& url, std::size_t limit, std::stop_token stop = {}, std::string_view post = {});
struct ProcessResult { int code = -1; std::string output; };
ProcessResult run_process(const fs::path& program, const std::vector<std::string>& args,
  std::stop_token stop, Progress progress = {}, int timeout_seconds = 90, std::size_t limit = 16 * 1024 * 1024);
fs::path online_tool(std::string name);
struct LyricMatch {
  std::int64_t id = 0;
  std::string title, artist, album, synced, plain;
  double duration = 0;
  bool instrumental = false;
  std::string preview;
  bool timed() const { return !synced.empty(); }
};
enum class MusicSource { YouTubeMusic, YouTube };
struct MusicMatch {
  std::string id, title, artist, album, thumbnail;
  double duration = 0;
  MusicSource source = MusicSource::YouTubeMusic;
  std::string channel;  // An uploader is not necessarily the performer.
};
struct MusicPreview {
  std::string id;
  Artwork art;
  std::string bytes;
};
using PreviewPtr = std::shared_ptr<const MusicPreview>;
std::string url_encode(std::string_view value);
std::vector<LyricMatch> parse_lyric_matches(std::string_view json);
std::vector<MusicMatch> parse_music_matches(std::string_view json);
bool has_song_match(std::string_view query, const std::vector<MusicMatch>& songs);
std::vector<MusicMatch> parse_video_matches(std::string_view json, const std::vector<MusicMatch>& songs);
std::vector<LyricMatch> search_lyrics(std::string query, double duration, std::stop_token stop);
std::vector<MusicMatch> search_music(std::string query, std::stop_token stop,
  Progress progress = {}, std::string* warning = nullptr);
PreviewPtr fetch_thumbnail(const MusicMatch& match, std::stop_token stop);
bool save_lyrics(const MediaStore& store, const Track& track, const LyricMatch& match, std::string& error);
Track download_music(const MusicMatch& match, const fs::path& folder, std::stop_token stop, Progress progress,
                     PreviewPtr preview = {});
std::vector<Track> import_music(const std::vector<fs::path>& sources, const fs::path& folder,
  std::stop_token stop, Progress progress);
}
