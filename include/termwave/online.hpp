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
struct MusicMatch {
  std::string id, title, artist, album, thumbnail;
  double duration = 0;
};
std::string url_encode(std::string_view value);
std::vector<LyricMatch> parse_lyric_matches(std::string_view json);
std::vector<MusicMatch> parse_music_matches(std::string_view json);
std::vector<LyricMatch> search_lyrics(std::string query, double duration, std::stop_token stop);
std::vector<MusicMatch> search_music(std::string query, std::stop_token stop);
Artwork fetch_thumbnail(const MusicMatch& match, std::stop_token stop);
bool save_lyrics(const MediaStore& store, const Track& track, const LyricMatch& match, std::string& error);
Track download_music(const MusicMatch& match, const fs::path& folder, std::stop_token stop, Progress progress);
std::vector<Track> import_music(const std::vector<fs::path>& sources, const fs::path& folder,
  std::stop_token stop, Progress progress);
}
