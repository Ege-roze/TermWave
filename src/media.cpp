#include "termwave/media.hpp"
#include "termwave/metadata.hpp"
#include "storage.hpp"
#include <utf8.h>
#include <algorithm>
#include <fstream>
#include <iomanip>
#include <sstream>
#ifdef _WIN32
#include <windows.h>
#endif
namespace tw {
namespace {
std::vector<unsigned char> read_bounded(const fs::path& path, std::uintmax_t limit) {
  std::error_code ec;
  const auto size = fs::file_size(path, ec);
  if (ec || !size || size > limit) return {};
  std::ifstream in(path, std::ios::binary);
  std::vector<unsigned char> bytes(static_cast<std::size_t>(size));
  if (!in.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()))) return {};
  return bytes;
}
std::string normalized_path(const fs::path& path) {
  std::error_code ec;
  auto canonical = fs::weakly_canonical(path, ec);
  if (ec) { ec.clear(); canonical = fs::absolute(path, ec); }
  if (ec) canonical = path;
  canonical = canonical.lexically_normal();
#ifdef _WIN32
  auto native = canonical.native();
  if (!native.empty()) CharLowerBuffW(native.data(), static_cast<DWORD>(native.size()));
  return utf8(fs::path(native));
#else
  return utf8(canonical);
#endif
}
std::string field(std::string_view text) { return std::to_string(text.size()) + ":" + std::string(text); }
// Stable 128-bit name derived from two FNV-1a accumulators. Not used for security.
std::string key(std::string_view identity) {
  std::uint64_t a = 14695981039346656037ull, b = 7809847782465536322ull;
  for (unsigned char c : identity) { a = (a ^ c) * 1099511628211ull; b = (b ^ c) * 14029467366897019727ull; }
  std::ostringstream out; out << std::hex << std::setfill('0') << std::setw(16) << a << std::setw(16) << b;
  return out.str();
}
}
bool atomic_bytes(const fs::path& path, std::span<const unsigned char> bytes, std::string& error) {
  std::error_code ec; fs::create_directories(path.parent_path(), ec);
  if (ec) { error = "Kayit klasoru acilamadi: " + ec.message(); return false; }
  auto temporary = path;
  temporary += ".tmp-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
  {
    std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
    out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    out.close();
    if (!out) { error = "Dosya kaydedilemedi."; fs::remove(temporary, ec); return false; }
  }
#ifdef _WIN32
  if (!MoveFileExW(temporary.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
    error = "Kayit tamamlanamadi: " + std::to_string(GetLastError()); fs::remove(temporary, ec); return false;
  }
#else
  fs::rename(temporary, path, ec);
  if (ec) { error = "Kayit tamamlanamadi: " + ec.message(); fs::remove(temporary, ec); return false; }
#endif
  return true;
}
namespace {
LyricsDocument lyrics_file(const fs::path& path) { return decode_lyrics(read_bounded(path, 2 * 1024 * 1024)); }
}
LyricsDocument decode_lyrics(std::span<const unsigned char> data) {
  LyricsDocument result;
  if (data.empty() || data.size() > 2 * 1024 * 1024) return result;
  std::string text;
  try {
    if (data.size() >= 2 && ((data[0] == 0xff && data[1] == 0xfe) || (data[0] == 0xfe && data[1] == 0xff))) {
      if (data.size() % 2) return result;
      const bool little = data[0] == 0xff;
      std::vector<std::uint16_t> wide;
      for (std::size_t i = 2; i + 1 < data.size(); i += 2)
        wide.push_back(static_cast<std::uint16_t>(little ? data[i] | (data[i+1] << 8) : (data[i] << 8) | data[i+1]));
      ::utf8::utf16to8(wide.begin(), wide.end(), std::back_inserter(text));
    } else {
      std::size_t begin = data.size() >= 3 && data[0] == 0xef && data[1] == 0xbb && data[2] == 0xbf ? 3 : 0;
      text.assign(reinterpret_cast<const char*>(data.data() + begin), data.size() - begin);
      if (!::utf8::is_valid(text.begin(), text.end())) return result;
    }
  } catch (...) { return result; }
  if (text.find('\0') != std::string::npos) return result;
  result.timed = parse_lrc(text);
  std::istringstream input(text);
  std::string line;
  bool has_content = false;
  while (std::getline(input, line) && result.plain.size() < 10000) {
    if (!line.empty() && line.back() == '\r') line.pop_back();
    line = clean_text(line.substr(0, 16384));
    if (line.find_first_not_of(" \t") != std::string::npos) has_content = true;
    result.plain.push_back(std::move(line));
  }
  if (!has_content) return {};
  return result;
}
std::string album_scope(const Track& track) {
  if (!track.album.empty()) return track.album + " / " + (track.album_artist.empty() ? track.artist : track.album_artist);
  return "Klasor: " + clean_text(utf8(track.path.parent_path().filename()));
}
fs::path MediaStore::asset_path(const Track& track, MediaAsset kind) const {
  if (!central_.empty()) {
    auto relative=from_utf8(normalized_path(track.path)).lexically_relative(from_utf8(normalized_path(central_.parent_path().parent_path())));
    std::string identity;
    if (relative.empty() || relative.is_absolute() || *relative.begin()=="..") identity="absolute:"+field(normalized_path(track.path));
    else identity="relative:"+field(utf8(relative));
    if (kind==MediaAsset::AlbumCover) {
      if (!track.album.empty()) identity="album:"+field(track.album)+field(track.album_artist.empty()?track.artist:track.album_artist);
      else {
        auto parent=from_utf8(normalized_path(track.path.parent_path())).lexically_relative(from_utf8(normalized_path(central_.parent_path().parent_path())));
        identity="folder:"+field(parent.empty()?normalized_path(track.path.parent_path()):utf8(parent));
      }
      return central_/"albums"/(key(identity)+".cover");
    }
    auto base=central_/"tracks"/key(identity);
    if(kind==MediaAsset::TrackCover) return base/"cover.image";
    std::error_code ec;
    if(fs::exists(base/"lyrics.lrc",ec)) return base/"lyrics.lrc";
    if(fs::exists(base/"lyrics.txt",ec)) return base/"lyrics.txt";
    return base/"lyrics.lrc";
  }
  if (portable_ && kind != MediaAsset::AlbumCover) {
    // Identity relative to the adjacent TermWave directory survives moving the
    // entire music folder; same stems with different extensions stay distinct.
    auto name = utf8(track.path.filename());
#ifdef _WIN32
    auto native = track.path.filename().native();
    if (!native.empty()) CharLowerBuffW(native.data(), static_cast<DWORD>(native.size()));
    name = utf8(fs::path(native));
#endif
    auto base = track.path.parent_path() / "TermWave" / "tracks" / key(name);
    if (kind == MediaAsset::TrackCover) return base / "cover.image";
    std::error_code ec;
    if (fs::exists(base / "lyrics.lrc", ec)) return base / "lyrics.lrc";
    if (fs::exists(base / "lyrics.txt", ec)) return base / "lyrics.txt";
    return base / "lyrics.lrc";
  }
  if (kind == MediaAsset::AlbumCover) {
    std::string identity;
    if (!track.album.empty()) identity = "album:" + field(track.album) + field(track.album_artist.empty() ? track.artist : track.album_artist);
    else identity = "folder:" + field(normalized_path(track.path.parent_path()));
    return root_ / "albums" / (key(identity) + ".cover");
  }
  return root_ / "tracks" / (key("track:" + field(normalized_path(track.path))) + (kind == MediaAsset::Lyrics ? ".lyrics" : ".cover"));
}
MediaStore MediaStore::for_library(const fs::path& folder) {
  MediaStore store;
  store.central_=termwave_folder(folder)/"Media";
  return store;
}
std::vector<fs::path> MediaStore::override_paths(const Track& track, MediaAsset kind) const {
  std::vector<fs::path> paths{asset_path(track,kind)};
  auto add=[&](const fs::path& path) { if(std::find(paths.begin(),paths.end(),path)==paths.end()) paths.push_back(path); };
  if(!central_.empty()) add(MediaStore{}.asset_path(track,kind));
  if(portable_) add(MediaStore(root_).asset_path(track,kind));
  return paths;
}
namespace {
LyricsDocument embedded_lyrics(EmbeddedMedia& embedded) {
  LyricsDocument lyrics;
  if (!embedded.synced.empty()) {
    lyrics.timed = std::move(embedded.synced);
    lyrics.source = "Dosyanin icindeki zamanli sozler";
  } else if (!embedded.lyrics_text.empty()) {
    lyrics = decode_lyrics(std::span(reinterpret_cast<const unsigned char*>(embedded.lyrics_text.data()), embedded.lyrics_text.size()));
    if (lyrics.available()) lyrics.source = "Dosyanin icindeki sozler";
  }
  return lyrics;
}
}
LyricsDocument MediaStore::sidecar_lyrics(const Track& track) const {
  for (const auto& path : override_paths(track, MediaAsset::Lyrics)) {
    auto doc = lyrics_file(path);
    if (doc.available()) { doc.source = "Ekledigin sozler"; return doc; }
  }
  for (const auto* extension : {".lrc", ".LRC", ".txt"}) {
    auto path = track.path; path.replace_extension(extension);
    auto doc = lyrics_file(path);
    if (doc.available()) { doc.source = "Muzik klasorundeki sozler"; return doc; }
  }
  return {};
}
LyricsDocument MediaStore::load_lyrics(const Track& track) const {
  auto doc = sidecar_lyrics(track);
  if (doc.available()) return doc;
  auto embedded = read_embedded_media(track.path, false);
  return embedded_lyrics(embedded);
}
MediaBundle MediaStore::load(const Track& track) const {
  MediaBundle bundle;
  for(const auto& path : override_paths(track,MediaAsset::TrackCover)) {
    bundle.artwork=load_artwork_file(path); if(bundle.artwork.loaded) break;
  }
  if (bundle.artwork.loaded) bundle.cover_source = "Ekledigin parca kapagi";
  if (!bundle.artwork.loaded) {
    for(const auto& path : override_paths(track,MediaAsset::AlbumCover)) {
      bundle.artwork=load_artwork_file(path); if(bundle.artwork.loaded) break;
    }
    if (bundle.artwork.loaded) bundle.cover_source = "Ekledigin album kapagi";
  }
  bundle.lyrics = sidecar_lyrics(track);
  EmbeddedMedia embedded;
  if (!bundle.artwork.loaded || !bundle.lyrics.available())
    embedded = read_embedded_media(track.path, !bundle.artwork.loaded);
  for (const auto& cover : embedded.covers) {
    if (bundle.artwork.loaded) break;
    bundle.artwork = decode_artwork(cover);
    if (bundle.artwork.loaded) bundle.cover_source = "Dosyanin icindeki kapak";
  }
  if (!bundle.artwork.loaded) {
    bundle.artwork = load_artwork(track.path);
    if (bundle.artwork.loaded) bundle.cover_source = "Muzik klasorundeki kapak";
  }
  if (!bundle.artwork.loaded) bundle.cover_source = embedded.has_cover ? "Gomulu kapak var, gorsel okunamadi" : "Dosyada veya klasorde kapak yok";
  if (!bundle.lyrics.available()) bundle.lyrics = embedded_lyrics(embedded);
  return bundle;
}
bool MediaStore::import_file(const Track& track, MediaAsset kind, const fs::path& source, std::string& error) const {
  error.clear();
  auto bytes = read_bounded(source, kind == MediaAsset::Lyrics ? 2 * 1024 * 1024 : 20 * 1024 * 1024);
  if (bytes.empty()) { error = "Dosya okunamadi, bos veya boyut sinirini asiyor."; return false; }
  if (kind == MediaAsset::Lyrics) {
    const auto doc = decode_lyrics(bytes);
    if (!doc.available()) { error = "Gecerli UTF-8 veya UTF-16 LRC/TXT soz dosyasi sec."; return false; }
    // Normalize UTF-16 imports to UTF-8 before choosing the managed extension.
    if (portable_) {
      std::ostringstream normalized;
      if (!doc.timed.empty()) {
        for (const auto& l : doc.timed) normalized << '[' << l.ms / 60000 << ':' << std::setw(2) << std::setfill('0') << l.ms / 1000 % 60 << '.' << std::setw(3) << l.ms % 1000 << ']' << l.text << '\n';
      } else for (const auto& l : doc.plain) normalized << l << '\n';
      return save_text(track, normalized.str(), error);
    }
  } else if (!decode_artwork(bytes).loaded) {
    error = "Gecerli PNG/JPEG/BMP/GIF sec (20 MiB, 40 milyon piksel; kenar en fazla 8192)."; return false;
  }
  return atomic_bytes(asset_path(track, kind), bytes, error);
}
bool MediaStore::remove_override(const Track& track, MediaAsset kind, std::string& error) const {
  for(const auto& path : override_paths(track,kind)) {
    std::error_code ec; fs::remove(path,ec);
    if(ec) { error="Eklenen kayit kaldirilamadi: "+ec.message(); return false; }
    if(kind==MediaAsset::Lyrics && (path.filename()=="lyrics.lrc" || path.filename()=="lyrics.txt")) {
      for(const char* name : {"lyrics.lrc","lyrics.txt"}) {
        fs::remove(path.parent_path()/name,ec); if(ec) {error=ec.message();return false;}
      }
    }
  }
  error.clear(); return true;
}
bool MediaStore::save_text(const Track& track, std::string_view text, std::string& error) const {
  auto bytes = std::span(reinterpret_cast<const unsigned char*>(text.data()), text.size());
  auto doc = decode_lyrics(bytes);
  if (!doc.available()) { error = "Gecerli soz metni bulunamadi."; return false; }
  auto path = asset_path(track, MediaAsset::Lyrics);
  if (portable_) path = path.parent_path() / (doc.timed.empty() ? "lyrics.txt" : "lyrics.lrc");
  if (!atomic_bytes(path, bytes, error)) return false;
  if (portable_) {
    std::error_code ec;
    fs::remove(path.parent_path() / (doc.timed.empty() ? "lyrics.lrc" : "lyrics.txt"), ec);
    if (ec) { error = "Yeni soz kaydedildi, eski soz dosyasi kaldirilamadi: " + ec.message(); return false; }
  }
  error.clear(); return true;
}
bool MediaStore::save_cover(const Track& track, std::span<const unsigned char> bytes, std::string& error) const {
  if (!decode_artwork(bytes).loaded) { error = "Kapak gorseli okunamadi."; return false; }
  return atomic_bytes(asset_path(track, MediaAsset::TrackCover), bytes, error);
}
}
