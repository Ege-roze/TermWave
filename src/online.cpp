#include "termwave/online.hpp"
#include "termwave/metadata.hpp"
#include <nlohmann/json.hpp>
#include <fileref.h>
#include <tfilestream.h>
#include <tag.h>
#include <algorithm>
#include <fstream>
#include <mutex>
#include <regex>
#include <set>
#include <sstream>
#include <thread>
#include <cmath>
#ifdef _WIN32
#include <windows.h>
#endif
namespace tw {
namespace {
using Json = nlohmann::json;
std::string str(const Json& j, const char* key, std::size_t max = 1024) {
  auto it = j.find(key); if (it == j.end() || !it->is_string()) return {};
  auto s = it->get<std::string>(); if (s.size() > max) return {}; return s;
}
double number(const Json& j, const char* key) {
  auto it = j.find(key); if (it == j.end() || !it->is_number()) return 0;
  auto d = it->get<double>(); return std::isfinite(d) && d >= 0 && d <= 86400 ? d : 0;
}
void check(std::stop_token stop) { if (stop.stop_requested()) throw std::runtime_error("Islem iptal edildi."); }
void ok(const HttpResult& r) {
  if (r.status == 429) throw std::runtime_error("Servis istek sinirina ulasildi. Biraz bekleyip yeniden dene.");
  if (r.status != 200) throw std::runtime_error("Servis yanit vermedi (HTTP " + std::to_string(r.status) + "). Yeniden deneyebilirsin.");
}
bool video_id(const std::string& s) { return s.size() == 11 && s.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-") == std::string::npos; }
bool image_url(const std::string& url) {
  if (!url.starts_with("https://")) return false;
  auto end = url.find('/', 8); auto host = lower_ascii(url.substr(8, end == std::string::npos ? end : end - 8));
  return host == "i.ytimg.com" || host == "yt3.ggpht.com" || host == "yt3.googleusercontent.com" || host == "lh3.googleusercontent.com" || host == "lh4.googleusercontent.com" || host == "music.youtube.com";
}
Json json(std::string_view s) {
  if (s.size() > 16 * 1024 * 1024) throw std::runtime_error("Arama yaniti cok buyuk.");
  int depth = 0;
  try {
    return Json::parse(s, [&](int d, Json::parse_event_t, Json&) { if (d > 64) throw std::runtime_error("Arama yaniti cok karmasik."); depth = std::max(depth, d); return true; });
  } catch (const Json::exception&) { throw std::runtime_error("Servisten gelen arama yaniti okunamadi."); }
}
const Json* get(const Json& j, std::initializer_list<const char*> keys) {
  const Json* at = &j;
  for (auto k : keys) { if (!at->is_object()) return nullptr; auto it = at->find(k); if (it == at->end()) return nullptr; at = &*it; }
  return at;
}
std::string runs_text(const Json* runs) {
  std::string s; if (!runs || !runs->is_array()) return s;
  for (const auto& run : *runs) s += str(run, "text"); return clean_text(s);
}
void walk_rows(const Json& j, std::vector<MusicMatch>& out, std::set<std::string>& seen, int depth = 0) {
  if (depth > 50 || out.size() >= 20) return;
  if (j.is_object()) {
    if (auto row = get(j, {"musicResponsiveListItemRenderer"})) {
      MusicMatch m;
      if (auto p = get(*row, {"playlistItemData"})) m.id = str(*p, "videoId");
      if (!video_id(m.id)) if (auto p = get(*row, {"navigationEndpoint", "watchEndpoint"})) m.id = str(*p, "videoId");
      if (!video_id(m.id) || seen.contains(m.id)) return;
      if (auto columns = get(*row, {"flexColumns"}); columns && columns->is_array()) {
        std::set<std::string> artists;
        for (std::size_t i = 0; i < columns->size(); ++i) {
          auto runs = get((*columns)[i], {"musicResponsiveListItemFlexColumnRenderer", "text", "runs"});
          if (i == 0) m.title = runs_text(runs);
          if (!runs || !runs->is_array()) continue;
          for (const auto& run : *runs) {
            auto text = clean_text(str(run, "text"));
            if (auto nav = get(run, {"navigationEndpoint", "browseEndpoint", "browseEndpointContextSupportedConfigs", "browseEndpointContextMusicConfig"})) {
              const auto type = str(*nav, "pageType");
              if (type == "MUSIC_PAGE_TYPE_ALBUM") m.album = text;
              if (type == "MUSIC_PAGE_TYPE_ARTIST" || type == "MUSIC_PAGE_TYPE_USER_CHANNEL") {
                if (artists.insert(text).second) { if (!m.artist.empty()) m.artist += ", "; m.artist += text; }
              }
            }
            static const std::regex time(R"(^([0-9]{1,3}):([0-5][0-9])(?::([0-5][0-9]))?$)");
            std::smatch match;
            if (i && std::regex_match(text, match, time)) m.duration = match[3].matched ? std::stoi(match[1]) * 3600 + std::stoi(match[2]) * 60 + std::stoi(match[3]) : std::stoi(match[1]) * 60 + std::stoi(match[2]);
          }
          // Some artists have no browse endpoint. Preserve the first name.
          if (i == 1 && m.artist.empty() && !runs->empty()) m.artist = clean_text(str(runs->front(), "text"));
        }
      }
      if (auto thumbs = get(*row, {"thumbnail", "musicThumbnailRenderer", "thumbnail", "thumbnails"}); thumbs && thumbs->is_array()) {
        for (const auto& t : *thumbs) { auto url = str(t, "url", 4096); if (image_url(url)) m.thumbnail = url; }
        if (m.thumbnail.find(".googleusercontent.com/") != std::string::npos || m.thumbnail.find(".ggpht.com/") != std::string::npos) {
          static const std::regex resize(R"(=w[0-9]+-h[0-9]+[^?]*$)");
          m.thumbnail=std::regex_replace(m.thumbnail,resize,"=w512-h512-l90-rj");
        }
      }
      if (!m.title.empty()) { seen.insert(m.id); out.push_back(std::move(m)); }
      return;
    }
    for (const auto& v : j.items()) walk_rows(v.value(), out, seen, depth + 1);
  } else if (j.is_array()) for (const auto& v : j) walk_rows(v, out, seen, depth + 1);
}
std::string trim(std::string s) {
  const auto begin = s.find_first_not_of(" \t\r\n");
  if (begin == std::string::npos) return {};
  return s.substr(begin, s.find_last_not_of(" \t\r\n") - begin + 1);
}
// Work backwards through trailing labels. Leave version names such as
// "Live", "Remix" or "Slowed" in the tag and the lyric query.
std::string song_title(std::string title) {
  title = trim(std::move(title));
  static const std::set<std::string> labels = {"audio","video","music video","lyric video",
    "lyrics video","lyrics","visualizer","klip","official","hd","4k"};
  while (!title.empty()) {
    if (title.back() == ')' || title.back() == ']') {
      const auto pos = title.rfind(title.back() == ')' ? '(' : '[');
      if (!pos || pos == std::string::npos) break;
      auto label = lower_ascii(trim(title.substr(pos+1, title.size()-pos-2)));
      if (label.starts_with("official ")) label = trim(label.substr(9));
      if (!labels.contains(label)) break;
      title = trim(title.substr(0,pos));
      continue;
    }
    const auto pos = lower_ascii(title).rfind(" official ");
    if (!pos || pos == std::string::npos || !labels.contains(lower_ascii(trim(title.substr(pos+10))))) break;
    auto prefix = trim(title.substr(0,pos));
    for (std::string_view dash : {" -"," –"," —"," |"})
      if (prefix.ends_with(dash)) { prefix.resize(prefix.size()-dash.size()); break; }
    title = trim(std::move(prefix));
  }
  return title;
}
std::string match_key(std::string s) {
  s = search_key(song_title(std::move(s)));
  for (const auto& [from, to] : {std::pair{"ç","c"}, {"ğ","g"}, {"ö","o"}, {"ş","s"}, {"ü","u"},
                                 {"–"," "}, {"—"," "}, {"’","'"}, {"•"," "}, {"・"," "}}) {
    std::size_t at = 0;
    while ((at = s.find(from, at)) != std::string::npos) s.replace(at, std::string_view(from).size(), to);
  }
  std::string key;
  for (unsigned char c : s) {
    if (c == '\'') continue;
    if (c >= 128 || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) key += char(c);
    else if (!key.empty() && key.back() != ' ') key += ' ';
  }
  if (!key.empty() && key.back() == ' ') key.pop_back();
  return key;
}
// Remove only a guest credit. Truncating at "feat." would also lose a
// version label following the closing bracket, such as "(feat. X) [Remix]".
std::string without_guests(std::string title, std::string& artist) {
  for (std::size_t pos = 0; (pos = title.find_first_of("([", pos)) != std::string::npos;) {
    const auto end = title.find(title[pos] == '(' ? ')' : ']', pos+1);
    if (end == std::string::npos) break;
    const auto note = match_key(title.substr(pos+1,end-pos-1));
    if (note.starts_with("feat ") || note.starts_with("ft ") || note.starts_with("featuring ")) {
      artist += " " + note.substr(note.find(' ')+1);
      title.replace(pos,end-pos+1," ");
    } else pos = end+1;
  }
  // For an unbracketed credit, keep any following mix or live label.
  static const std::regex credit(R"(\s+(?:ft|feat|featuring)\.?\s+)",std::regex::icase);
  std::smatch match;
  if (std::regex_search(title,match,credit)) {
    const auto start = std::size_t(match.position()+match.length());
    auto end = title.find_first_of("([",start);
    for (auto separator : {" - "," – "," — "}) end = std::min(end,title.find(separator,start));
    artist += " " + match_key(title.substr(start,end-start));
    title.erase(match.position(),end-match.position());
  }
  return match_key(std::move(title));
}
void video_metadata(MusicMatch& m) {
  m.title = song_title(m.title);
  const auto channel_artist = m.channel.ends_with(" - Topic")
    ? trim(m.channel.substr(0, m.channel.size() - 8)) : std::string{};
  // A separator inside a bracketed caption is not a reliable artist credit.
  const auto balanced = [](const std::string& part) {
    return std::count(part.begin(), part.end(), '[') == std::count(part.begin(), part.end(), ']') &&
           std::count(part.begin(), part.end(), '(') == std::count(part.begin(), part.end(), ')');
  };
  auto split = std::string::npos;
  std::size_t separator_size = 0;
  for (std::string_view separator : {" - ", " – ", " — ", " ~ ", ": "}) {
    const auto pos = m.title.find(separator);
    if (pos >= split || !balanced(m.title.substr(0,pos))) continue;
    split = pos;
    separator_size = separator.size();
  }
  if (split != std::string::npos) {
    auto artist = trim(m.title.substr(0, split));
    auto title = trim(m.title.substr(split + separator_size));
    if (!artist.empty() && !title.empty() && balanced(title)) {
      // A channel credit can disambiguate "Song - Artist".
      if (match_key(title) == match_key(channel_artist.empty() ? m.channel : channel_artist))
        std::swap(artist, title);
      m.artist = std::move(artist);
      m.title = std::move(title);
    }
  }
  if (m.artist.empty()) m.artist = channel_artist;
}
std::string safe_name(std::string s) {
  s = clean_text(std::move(s));
  for (auto& c : s) if (std::string_view("<>:\"/\\|?*").find(c) != std::string_view::npos) c = '_';
  if (s.size() > 140) { s.resize(140); while (!s.empty() && (static_cast<unsigned char>(s.back()) & 0xc0) == 0x80) s.pop_back(); if (!s.empty() && static_cast<unsigned char>(s.back()) >= 0xc0) s.pop_back(); }
  while (!s.empty() && (s.back() == '.' || s.back() == ' ')) s.pop_back();
  auto base = lower_ascii(s.substr(0, s.find('.')));
  if (base == "con" || base == "prn" || base == "aux" || base == "nul" || (base.size() == 4 && (base.starts_with("com") || base.starts_with("lpt")))) s = "_" + s;
  return s.empty() ? "Sarki" : s;
}
struct Staging {
  fs::path path;
  explicit Staging(const fs::path& folder) {
    std::error_code ec;
    if (!fs::is_directory(folder, ec)) throw std::runtime_error("Once gecerli bir muzik klasoru ac.");
    auto base = termwave_folder(folder) / ".partial"; fs::create_directories(base);
    for (int n=0;n<100;++n) {
      path = base / (std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + "-" + std::to_string(n));
      if (fs::create_directory(path)) return;
    }
    throw std::runtime_error("Gecici indirme klasoru acilamadi.");
  }
  ~Staging() { std::error_code ec; fs::remove_all(path, ec); }
};
fs::path publish(const fs::path& from, const fs::path& folder, std::string stem, std::string ext) {
  for (int n = 0; n < 10000; ++n) {
    auto target = folder / from_utf8(stem + (n ? " (" + std::to_string(n+1) + ")" : "") + ext);
    std::error_code ec;
    // A hard link is an atomic no-replace publish on the same volume.
    fs::create_hard_link(from, target, ec);
    if (!ec) { fs::remove(from, ec); return target; }
    if (fs::exists(target)) continue;
#ifdef _WIN32
    // FAT/exFAT do not support links. MoveFileW never replaces a destination.
    if (MoveFileW(from.c_str(), target.c_str())) return target;
    if (fs::exists(target)) continue;
#else
    // Portable fallback preserves no-overwrite semantics, and removes failures.
    if (fs::copy_file(from, target, fs::copy_options::none, ec)) { fs::remove(from, ec); return target; }
    if (fs::exists(target) && ec == std::errc::file_exists) continue;
#endif
    throw std::runtime_error("Muzik dosyasi kaydedilemedi: " + ec.message());
  }
  throw std::runtime_error("Ayni isimde cok fazla dosya var.");
}
void tag_download(const fs::path& path, const MusicMatch& match) {
  TagLib::FileStream stream(path.c_str(), false);
  TagLib::FileRef file(&stream, false);
  if (file.isNull() || !file.tag()) throw std::runtime_error("Indirilen MP3 dosyasi okunamadi.");
  file.tag()->setTitle(TagLib::String(match.title, TagLib::String::UTF8));
  file.tag()->setArtist(TagLib::String(match.artist, TagLib::String::UTF8));
  file.tag()->setAlbum(TagLib::String(match.album, TagLib::String::UTF8));
  if (!file.save()) throw std::runtime_error("Indirilen parcanin bilgileri kaydedilemedi.");
}
}
std::vector<LyricMatch> parse_lyric_matches(std::string_view text) {
  auto data = json(text); if (!data.is_array()) throw std::runtime_error("Soz arama yaniti liste icermiyor.");
  std::vector<LyricMatch> result; std::set<std::int64_t> ids;
  for (const auto& row : data) {
    if (result.size() >= 20) break;
    if (!row.is_object() || !row.contains("id") || !row["id"].is_number_integer()) continue;
    LyricMatch m; m.id = row["id"].get<std::int64_t>();
    if (m.id <= 0 || !ids.insert(m.id).second) continue;
    m.title = clean_text(str(row, "trackName")); m.artist = clean_text(str(row, "artistName")); m.album = clean_text(str(row, "albumName"));
    m.duration = number(row, "duration"); m.instrumental = row.contains("instrumental") && row["instrumental"] == true;
    m.synced = str(row, "syncedLyrics", 2*1024*1024); m.plain = str(row, "plainLyrics", 2*1024*1024);
    const auto lines = parse_lrc(m.synced);
    if (lines.empty()) m.synced.clear();
    else {
      m.preview = lines[0].text;
      if (lines.size() > 1) m.preview += " / " + lines[1].text;
    }
    if (!m.plain.empty() && !decode_lyrics(std::span(reinterpret_cast<const unsigned char*>(m.plain.data()),m.plain.size())).available()) m.plain.clear();
    if (!m.timed()) m.preview = clean_text(m.plain);
    if (m.preview.size() > 220) {
      std::size_t cut = 220;
      while (cut && (static_cast<unsigned char>(m.preview[cut]) & 0xc0) == 0x80) --cut;
      m.preview.resize(cut);
    }
    if (!m.title.empty()) result.push_back(std::move(m));
  }
  return result;
}
std::vector<MusicMatch> parse_music_matches(std::string_view text) {
  auto data = json(text); std::vector<MusicMatch> out; std::set<std::string> seen;
  walk_rows(data, out, seen); return out;
}
bool has_song_match(std::string_view query, const std::vector<MusicMatch>& songs) {
  const auto key = match_key(std::string(query));
  if (key.empty()) return false;
  // With an explicit "artist - title", one shared name fragment is not
  // enough to suppress video suggestions for a different performer.
  std::string left, right;
  for (std::string_view sep : {" - ", " – ", " — "}) {
    const auto pos = query.find(sep);
    if (pos == std::string_view::npos) continue;
    left = match_key(std::string(query.substr(0,pos)));
    right = match_key(std::string(query.substr(pos+sep.size())));
    break;
  }
  for (const auto& song : songs) {
    auto title = match_key(song.title);
    auto artist = match_key(song.artist);
    if (key == title || key == artist || key == artist + " " + title || key == title + " " + artist) return true;
    // Collaborators need not all be typed. An extra word in the search
    // (e.g. "remix") must still belong to this title or artist.
    const bool has_guest = title.find(" feat ") != std::string::npos || title.find(" ft ") != std::string::npos ||
                           title.find(" featuring ") != std::string::npos;
    if (has_guest) title = without_guests(song.title,artist);
    if (title.empty()) continue;
    if (!left.empty() && !right.empty() && (left == title || right == title)) {
      const auto& requested = left == title ? right : left;
      if (requested == artist) return true;
      std::istringstream names(song.artist);
      for (std::string name; std::getline(names,name,',');)
        if (requested == match_key(name)) return true;
      if (!has_guest) continue;
    }
    auto remaining = " " + key + " ";
    const auto pos = remaining.find(" " + title + " ");
    if (pos == std::string::npos) continue;
    remaining.erase(pos, title.size() + 1);
    std::istringstream parts(remaining);
    const auto credits = " " + artist + " ";
    bool matched = true, credit_marker = false;
    for (std::string word; parts >> word;) {
      if (word == "feat" || word == "ft" || word == "featuring") { credit_marker = true; continue; }
      if (credits.find(" " + word + " ") == std::string::npos) { matched = false; break; }
      credit_marker = false;
    }
    if (matched && !credit_marker) return true;
  }
  return false;
}
std::vector<MusicMatch> parse_video_matches(std::string_view text, const std::vector<MusicMatch>& songs) {
  auto data = json(text);
  const auto* entries = get(data, {"entries"});
  if (!entries || !entries->is_array()) throw std::runtime_error("Ek arama yaniti okunamadi.");
  std::set<std::string> ids;
  std::set<std::pair<std::string,std::string>> recordings;
  std::set<std::pair<std::string,std::string>> uploads;
  for (const auto& song : songs) {
    ids.insert(song.id);
    if (!song.artist.empty()) recordings.emplace(match_key(song.title), match_key(song.artist));
  }
  std::vector<MusicMatch> videos;
  for (const auto& row : *entries) {
    if (videos.size() == 5) break;
    if (!row.is_object()) continue;
    const auto extractor = str(row,"ie_key");
    if (!extractor.empty() && extractor != "Youtube") continue;
    const auto live = str(row, "live_status"), availability = str(row, "availability");
    if (live == "is_live" || live == "is_upcoming" || live == "post_live" ||
        (row.contains("is_live") && row["is_live"] == true) ||
        (!availability.empty() && availability != "public" && availability != "unlisted")) continue;
    MusicMatch m;
    m.source = MusicSource::YouTube;
    m.id = str(row, "id", 11);
    m.title = trim(clean_text(str(row, "title", 450)));
    if (!video_id(m.id) || m.title.empty() || m.title == "[Deleted video]" ||
        m.title == "[Private video]" || !ids.insert(m.id).second) continue;
    m.channel = trim(clean_text(str(row, "channel")));
    if (m.channel.empty()) m.channel = trim(clean_text(str(row, "uploader")));
    m.duration = number(row, "duration");
    m.thumbnail = "https://i.ytimg.com/vi/" + m.id + "/hqdefault.jpg";
    video_metadata(m);
    if (m.title.empty()) continue;
    const auto title = match_key(m.title);
    if (!m.artist.empty()) {
      if (!recordings.emplace(title, match_key(m.artist)).second) continue;
    } else if (!m.channel.empty()) {
      const auto channel = match_key(m.channel);
      if (recordings.contains({title,channel}) || !uploads.emplace(title,channel).second) continue;
    }
    videos.push_back(std::move(m));
  }
  return videos;
}
std::vector<LyricMatch> search_lyrics(std::string query, double duration, std::stop_token stop) {
  if (query.empty() || query.size() > 512) throw std::runtime_error("Soz aramasi icin 1-512 karakter yaz.");
  static std::mutex mutex;
  static auto next = std::chrono::steady_clock::time_point{};
  std::unique_lock lock(mutex);
  if (next > std::chrono::steady_clock::now() + std::chrono::seconds(2)) throw std::runtime_error("Soz servisi beklemeni istedi. Biraz sonra tekrar dene.");
  while (std::chrono::steady_clock::now() < next) { check(stop); std::this_thread::sleep_for(std::chrono::milliseconds(40)); }
  next = std::chrono::steady_clock::now() + std::chrono::milliseconds(400);
  auto response = http_get("https://lrclib.net/api/search?q=" + url_encode(query), 16*1024*1024, stop);
  if (response.status == 429) {
    int delay = 60; try { delay = std::clamp(std::stoi(response.retry_after),1,86400); } catch (...) {}
    next = std::chrono::steady_clock::now() + std::chrono::seconds(delay + 1);
  }
  ok(response);
  auto results = parse_lyric_matches(response.body);
  if (duration > 0) std::stable_sort(results.begin(), results.end(), [duration](const auto& a, const auto& b) {
    return (a.duration > 0 ? std::abs(a.duration-duration) : 1e9) < (b.duration > 0 ? std::abs(b.duration-duration) : 1e9);
  });
  return results;
}
// Release both response bodies before starting the optional subprocess.
static std::vector<MusicMatch> catalog_songs(const std::string& query, std::stop_token stop) {
  auto page = http_get("https://music.youtube.com/", 8*1024*1024, stop); ok(page);
  static const std::regex version(R"re("INNERTUBE_CLIENT_VERSION"\s*:\s*"([0-9.]+)")re");
  std::smatch match;
  if (!std::regex_search(page.body, match, version)) throw std::runtime_error("YouTube Music arama bilgisi alinamadi. Servis degismis olabilir.");
  Json payload{{"context", {{"client", {{"clientName", "WEB_REMIX"}, {"clientVersion", match[1].str()}, {"hl", "en"}}}}}, {"query",query},{"params","EgWKAQIIAWoKEAoQAxAEEAkQBQ=="}};
  auto response = http_get("https://music.youtube.com/youtubei/v1/search?prettyPrint=false", 8*1024*1024, stop, payload.dump()); ok(response);
  return parse_music_matches(response.body);
}
std::vector<MusicMatch> search_music(std::string query, std::stop_token stop, Progress progress, std::string* warning) {
  if (warning) warning->clear();
  query = trim(clean_text(std::move(query)));
  if (query.empty() || query.size() > 512) throw std::runtime_error("Sarki veya sanatci adini yaz (en fazla 512 karakter).");
  auto songs = catalog_songs(query,stop);
  check(stop);
  if (has_song_match(query, songs)) return songs;
  if (progress) progress("Diger eslesmeler araniyor...");
  std::vector<MusicMatch> videos;
  try {
    // Only a search expression goes to this process. Never use a returned URL
    // as a download argument. The download URL is rebuilt from the video ID.
    auto result = run_process(online_tool("yt-dlp"), {
      "--ignore-config", "--no-warnings", "--quiet", "--no-color", "--flat-playlist",
      "--dump-single-json", "--skip-download", "--encoding", "utf-8",
      "--no-remote-components", "--no-js-runtimes", "--socket-timeout", "10",
      "--retries", "1", "--extractor-retries", "1", "--", "ytsearch8:" + query
    }, stop, {}, 30, 4*1024*1024);
    if (result.code != 0) throw std::runtime_error("Ek arama tamamlanamadi.");
    videos = parse_video_matches(result.output, songs);
  } catch (const std::runtime_error&) {
    // The panel can still show completed catalogue results on Cancel.
    // Escape closes the panel and ignores the returned rows.
    if (stop.stop_requested() && !songs.empty()) return songs;
    check(stop);
    if (songs.empty()) throw std::runtime_error("Ek arama tamamlanamadi. Yeniden deneyebilirsin.");
    if (warning) *warning = "Ek arama tamamlanamadi. Mevcut sonuclar gosteriliyor.";
    return songs;
  }
  if (stop.stop_requested() && !songs.empty()) return songs;
  check(stop);
  if (videos.empty()) return songs;
  videos.insert(videos.end(), std::make_move_iterator(songs.begin()), std::make_move_iterator(songs.end()));
  return videos;
}
PreviewPtr fetch_thumbnail(const MusicMatch& match, std::stop_token stop) {
  if (!image_url(match.thumbnail)) return {};
  auto response = http_get(match.thumbnail, 8*1024*1024, stop); ok(response);
  check(stop);
  auto result = std::make_shared<MusicPreview>();
  result->id = match.id;
  result->art = decode_artwork(std::span(reinterpret_cast<const unsigned char*>(response.body.data()), response.body.size()));
  if (!result->art.loaded) return {};
  if (response.body.size() <= 512*1024) result->bytes = std::move(response.body);
  return result;
}
bool save_lyrics(const MediaStore& store, const Track& track, const LyricMatch& match, std::string& error) {
  if (match.synced.empty() && match.plain.empty()) { error = match.instrumental ? "Bu kayit enstrumantal; kaydedilecek soz yok." : "Bu sonucta kaydedilecek soz yok."; return false; }
  return store.save_text(track, match.timed() ? match.synced : match.plain, error);
}
Track download_music(const MusicMatch& match, const fs::path& folder, std::stop_token stop, Progress progress,
                     PreviewPtr preview) {
  if (!video_id(match.id)) throw std::runtime_error("Gecersiz sarki kimligi.");
  std::string storage_error;
  if(!prepare_storage(folder,storage_error)) throw std::runtime_error(storage_error);
  const auto destination_folder=managed_music_folder(folder);
  const auto store=MediaStore::for_library(folder);
  Staging stage(folder); check(stop);
  const auto ffmpeg = online_tool("ffmpeg"), deno = online_tool("deno");
  std::vector<std::string> args{"--ignore-config","--no-playlist","--no-color","--newline","--no-warnings","--socket-timeout","10","--retries","2","--fragment-retries","2","--max-filesize","200M","--no-remote-components","--no-js-runtimes"};
  const auto base = match.source == MusicSource::YouTube ? "https://www.youtube.com/watch?v=" : "https://music.youtube.com/watch?v=";
  args.insert(args.end(), {"--js-runtimes", "deno:" + utf8(deno), "--ffmpeg-location", utf8(ffmpeg), "-f", "bestaudio/best", "--extract-audio", "--audio-format", "mp3", "--audio-quality", "0", "--output", utf8(stage.path / "audio.%(ext)s"), "--progress-template", "download:Indiriliyor %(progress._percent_str)s", "--", base + match.id});
  if (progress) progress("Ses indiriliyor...");
  auto result = run_process(online_tool("yt-dlp"), args, stop, [progress](std::string line) {
    if (!progress) return;
    if (line.starts_with("Indiriliyor ")) progress(line);
    else if (line.starts_with("[ExtractAudio]")) progress("MP3 hazirlaniyor...");
  }, 1200);
  if (result.code != 0) {
    if (result.output.find("not a bot") != std::string::npos || result.output.find("Sign in to confirm") != std::string::npos)
      throw std::runtime_error("YouTube bu baglanti icin dogrulama istedi; indirme yapilamadi. Daha sonra yeniden deneyebilirsin.");
    if (result.output.find("not available in your country") != std::string::npos)
      throw std::runtime_error("Bu kayit bulundugun bolgede indirilemiyor. Baska bir surum secebilirsin.");
    auto where = result.output.rfind("ERROR:");
    auto detail = where == std::string::npos ? std::string{} : clean_text(result.output.substr(where, 500));
    throw std::runtime_error("Indirme tamamlanamadi. " + detail);
  }
  auto downloaded = stage.path / "audio.mp3";
  if (read_audio_info(downloaded).duration <= 0) throw std::runtime_error("Indirilen ses dogrulanamadi; kutuphaneye eklenmedi.");
  check(stop); tag_download(downloaded, match); check(stop);
  auto path = publish(downloaded, destination_folder, safe_name(match.artist.empty() ? match.title : match.artist + " - " + match.title), ".mp3");
  Track track{path, match.title, match.artist, match.album, match.artist, true};
  // A cover failure cannot undo a successful audio download.
  try {
    if (image_url(match.thumbnail) && !stop.stop_requested()) {
      if (progress) progress("Kapak kaydediliyor...");
      HttpResult response;
      if (!preview || preview->id != match.id || preview->bytes.empty()) {
        response = http_get(match.thumbnail, 8*1024*1024, stop);
        ok(response);
        preview.reset();
      }
      const auto& bytes = preview ? preview->bytes : response.body;
      std::string error;
      store.save_cover(track, std::span(reinterpret_cast<const unsigned char*>(bytes.data()), bytes.size()), error);
    }
  } catch (...) {}
  return track;
}
std::vector<Track> import_music(const std::vector<fs::path>& sources, const fs::path& folder, std::stop_token stop, Progress progress) {
  check(stop);
  std::string storage_error;
  if(!prepare_storage(folder,storage_error)) throw std::runtime_error(storage_error);
  const auto destination_folder=managed_music_folder(folder);
  const auto store=MediaStore::for_library(folder);
  std::vector<Track> imported;
  for (const auto& source : sources) {
    check(stop);
    auto ext = lower_ascii(utf8(source.extension()));
    if (ext != ".mp3" && ext != ".flac" && ext != ".wav" && ext != ".m4a") throw std::runtime_error("Desteklenmeyen dosya: " + clean_text(utf8(source.filename())));
    if (read_audio_info(source).duration <= 0) throw std::runtime_error("Ses dosyasi okunamadi: " + clean_text(utf8(source.filename())));
    fs::path destination = source;
    auto relative=fs::weakly_canonical(source).lexically_relative(fs::weakly_canonical(destination_folder));
    const bool already_inside=!relative.empty() && *relative.begin()!=".." && !relative.is_absolute();
    if (!already_inside) {
      Staging stage(folder); auto temporary = stage.path / ("audio" + ext);
      std::ifstream in(source, std::ios::binary); std::ofstream out(temporary, std::ios::binary);
      char block[65536]; std::uintmax_t copied=0; auto total = fs::file_size(source);
      if (total > 2ull*1024*1024*1024) throw std::runtime_error("Dosya 2 GiB sinirini asiyor.");
      while (in) {
        check(stop); in.read(block, sizeof(block)); auto n=in.gcount(); out.write(block,n); copied+=std::uintmax_t(n);
        if (!out) throw std::runtime_error("Muzik kopyalanamadi; bos disk alanini kontrol et.");
        if (progress) progress("Ekleniyor: " + clean_text(utf8(source.filename())) + " %" + std::to_string(total ? copied*100/total : 0));
      }
      out.close();
      if (!in.eof() || !out) throw std::runtime_error("Muzik dosyasi tam kopyalanamadi.");
      check(stop); destination = publish(temporary, destination_folder, safe_name(utf8(source.stem())), ext);
      // Carry existing sidecar/embedded media with the imported audio.
      try {
        Track original{source,utf8(source.stem()),"Bilinmeyen sanatci"}; read_track_tags(original);
        auto media = store.load(original); std::string error;
        Track copied_track = original; copied_track.path = destination;
        std::vector<fs::path> covers{store.asset_path(original,MediaAsset::TrackCover),MediaStore{}.asset_path(original,MediaAsset::TrackCover),MediaStore(settings_path().parent_path()/"media").asset_path(original,MediaAsset::TrackCover)};
        for (const char* ext : {".png",".jpg",".jpeg"}) { auto path=source;path.replace_extension(ext);covers.push_back(path); }
        for (const char* name : {"cover.png","cover.jpg","cover.jpeg","folder.jpg","folder.png","front.jpg"}) covers.push_back(source.parent_path()/name);
        for (const auto& cover : covers) {
          std::error_code ec; auto size=fs::file_size(cover,ec); if(ec || !size || size>20*1024*1024) continue;
          std::ifstream in(cover,std::ios::binary);std::vector<unsigned char> bytes(static_cast<std::size_t>(size));
          if(in.read(reinterpret_cast<char*>(bytes.data()),std::streamsize(bytes.size())) && store.save_cover(copied_track,bytes,error)) break;
        }
        if (media.lyrics.available()) {
          std::string text;
          if (!media.lyrics.timed.empty()) for (const auto& l : media.lyrics.timed) {
            char timestamp[40]; std::snprintf(timestamp,sizeof(timestamp),"[%02lld:%02lld.%03lld]",static_cast<long long>(l.ms/60000),static_cast<long long>(l.ms/1000%60),static_cast<long long>(l.ms%1000));
            text += std::string(timestamp) + l.text + "\n";
          } else for (const auto& l : media.lyrics.plain) text += l + "\n";
          store.save_text(copied_track, text, error);
        }
      } catch (...) {}
    }
    Track track{destination, clean_text(utf8(destination.stem())), "Bilinmeyen sanatci"}; read_track_tags(track); imported.push_back(std::move(track));
  }
  return imported;
}
}
