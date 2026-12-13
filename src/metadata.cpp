#include "termwave/metadata.hpp"
#include <fileref.h>
#include <tfilestream.h>
#include <tpropertymap.h>
#include <tvariant.h>
#include <mpegfile.h>
#include <wavfile.h>
#include <flacfile.h>
#include <mp4file.h>
#include <id3v2tag.h>
#include <synchronizedlyricsframe.h>
#include <algorithm>
namespace tw {
namespace {
std::string string_value(const TagLib::String& value) { return value.to8Bit(true); }
std::string property(const TagLib::PropertyMap& props, const char* key) {
  auto it = props.find(key);
  if (it == props.end() || it->second.isEmpty()) return {};
  return string_value(it->second.front());
}
}
AudioFileInfo read_audio_info(const fs::path& path) {
  AudioFileInfo result;
  try {
    TagLib::FileStream stream(path.c_str(), true);
    if (!stream.isOpen()) return result;
    TagLib::FileRef ref(&stream, true);
    if (ref.isNull() || !ref.audioProperties()) return result;
    const auto* props = ref.audioProperties();
    result.rate = props->sampleRate(); result.channels = props->channels();
    result.duration = props->lengthInMilliseconds() / 1000.0;
    if (auto* wav = dynamic_cast<const TagLib::RIFF::WAV::Properties*>(props)) {
      result.bits = wav->bitsPerSample(); result.integer_lossless = wav->format() == 1;
    } else if (auto* flac = dynamic_cast<const TagLib::FLAC::Properties*>(props)) {
      result.bits = flac->bitsPerSample(); result.integer_lossless = true;
    } else if (auto* mp4 = dynamic_cast<const TagLib::MP4::Properties*>(props)) {
      result.bits = mp4->bitsPerSample();
      result.integer_lossless = mp4->codec() == TagLib::MP4::Properties::ALAC && !mp4->isEncrypted();
    }
    result.integer_lossless = result.integer_lossless && result.bits >= 8 && result.bits <= 32;
  } catch (...) { return {}; }
  return result;
}
void read_track_tags(Track& track) {
  try {
    TagLib::FileStream stream(track.path.c_str(), true);
    if (!stream.isOpen()) return;
    TagLib::FileRef ref(&stream, false);
    if (ref.isNull() || !ref.tag()) return;
    auto* tag = ref.tag();
    if (!tag->title().isEmpty()) track.title = clean_text(string_value(tag->title()));
    if (!tag->artist().isEmpty()) track.artist = clean_text(string_value(tag->artist()));
    track.album = clean_text(string_value(tag->album()));
    track.album_artist = clean_text(property(ref.properties(), "ALBUMARTIST"));
    track.tagged = !tag->isEmpty();
  } catch (...) { /* Keep the track playable even if its metadata is malformed. */ }
}
EmbeddedMedia read_embedded_media(const fs::path& path, bool include_covers) {
  EmbeddedMedia result;
  try {
    TagLib::FileStream stream(path.c_str(), true);
    if (!stream.isOpen()) return result;
    TagLib::FileRef ref(&stream, false);
    if (ref.isNull()) return result;
    const auto pictures = include_covers ? ref.complexProperties("PICTURE") : TagLib::List<TagLib::VariantMap>{};
    result.has_cover = !pictures.isEmpty();
    std::size_t total = 0;
    // Prefer front covers, but retain alternatives: malformed first covr/APIC
    // entries must not hide later valid pictures. Bound retained encoded data.
    for (bool front_pass : {true, false}) for (const auto& image : pictures) {
      if ((image.value("pictureType").toString() == "Front Cover") != front_pass) continue;
      const auto data = image.value("data").toByteVector();
      if (data.isEmpty() || data.size() > 20 * 1024 * 1024 || total + data.size() > 40 * 1024 * 1024 || result.covers.size() >= 8) continue;
      result.covers.emplace_back(reinterpret_cast<const unsigned char*>(data.data()), reinterpret_cast<const unsigned char*>(data.data()) + data.size());
      total += data.size();
    }
    const auto props = ref.properties();
    for (const auto* key : {"LYRICS", "UNSYNCEDLYRICS", "UNSYNCED LYRICS", "SYNCEDLYRICS"}) {
      result.lyrics_text = property(props, key);
      if (!result.lyrics_text.empty() && result.lyrics_text.size() <= 2 * 1024 * 1024) break;
      result.lyrics_text.clear();
    }
    TagLib::ID3v2::Tag* id3 = nullptr;
    if (auto* mp3 = dynamic_cast<TagLib::MPEG::File*>(ref.file())) id3 = mp3->ID3v2Tag(false);
    if (auto* wav = dynamic_cast<TagLib::RIFF::WAV::File*>(ref.file())) id3 = wav->ID3v2Tag();
    if (id3) {
      for (auto* frame : id3->frameList("SYLT")) {
        auto* lyrics = dynamic_cast<TagLib::ID3v2::SynchronizedLyricsFrame*>(frame);
        if (!lyrics || lyrics->timestampFormat() != TagLib::ID3v2::SynchronizedLyricsFrame::AbsoluteMilliseconds || lyrics->type() != TagLib::ID3v2::SynchronizedLyricsFrame::Lyrics) continue;
        for (const auto& item : lyrics->synchedText()) {
          if (result.synced.size() >= 10000) break;
          result.synced.push_back({item.time, clean_text(string_value(item.text).substr(0, 16384))});
        }
        if (!result.synced.empty()) break;
      }
    }
    std::stable_sort(result.synced.begin(), result.synced.end(), [](const auto& a, const auto& b) { return a.ms < b.ms; });
  } catch (...) { /* Optional media never prevents playback. */ }
  return result;
}
}
