#include "termwave/media.hpp"
#include "termwave/metadata.hpp"
#include "termwave/dialog.hpp"
#include <fileref.h>
#include <tpropertymap.h>
#include <mpegfile.h>
#include <flacfile.h>
#include <mp4file.h>
#include "termwave/terminal_graphics.hpp"
#include <attachedpictureframe.h>
#include <unsynchronizedlyricsframe.h>
#include <synchronizedlyricsframe.h>
#include <id3v2tag.h>
#include <fstream>
#include <iostream>
#include <stdexcept>
namespace {
int checks = 0;
void require(bool ok, const char* message) { ++checks; if (!ok) throw std::runtime_error(message); }
std::vector<unsigned char> bytes(const tw::fs::path& p) {
  std::ifstream f(p, std::ios::binary); return {(std::istreambuf_iterator<char>(f)), {}};
}
void write(const tw::fs::path& p, std::string_view s) { std::ofstream f(p,std::ios::binary); f.write(s.data(),s.size()); }
tw::LyricsDocument parse(std::string_view text) {
  return tw::decode_lyrics(std::span(reinterpret_cast<const unsigned char*>(text.data()),text.size()));
}
void run(const tw::fs::path& root) {
  const tw::fs::path fixture = tw::from_utf8(TERMWAVE_FIXTURES_DIR);
  auto song = root / tw::from_utf8("Şarkı 空.mp3");
  tw::fs::copy_file(fixture / "tone.mp3", song);
  const auto png = bytes(fixture / "teal.png");
  {
    TagLib::MPEG::File f(song.c_str());
    auto* tag = f.ID3v2Tag(true);
    tag->setTitle(TagLib::String("İlk Şarkı", TagLib::String::UTF8));
    tag->setArtist("Artist"); tag->setAlbum("Album");
    auto* cover = new TagLib::ID3v2::AttachedPictureFrame;
    cover->setType(TagLib::ID3v2::AttachedPictureFrame::FrontCover);
    cover->setMimeType("image/png");
    cover->setPicture(TagLib::ByteVector(reinterpret_cast<const char*>(png.data()),static_cast<unsigned>(png.size())));
    tag->addFrame(cover);
    auto* lyrics = new TagLib::ID3v2::UnsynchronizedLyricsFrame(TagLib::String::UTF8);
    lyrics->setText("[00:01.00]First line\n[00:02.25]Second line"); tag->addFrame(lyrics);
    require(f.save(), "save MP3 fixture tags");
  }
  const auto untouched = bytes(song);
  tw::Track track{song, "fallback", "fallback"}; tw::read_track_tags(track);
  require(track.title == "İlk Şarkı" && track.artist == "Artist" && track.album == "Album", "embedded UTF8 metadata");
  tw::MediaStore store(root / "user-data/media");
  auto media = store.load(track);
  require(media.artwork.loaded && media.artwork.pixels[0].g == 190, "MP3 embedded cover decoded");
  require(media.lyrics.timed.size() == 2 && media.lyrics.timed[1].ms == 2250, "embedded LRC");
  require(tw::scan_library(root).tracks.front().title == "İlk Şarkı", "scanner reads tags");
  require(tw::path_input("  \"" + tw::utf8(song) + "\" ") == song, "quoted paths");
  auto external = root / "external.png"; tw::fs::copy_file(fixture / "pink.png", external);
  std::string error;
  require(store.import_file(track, tw::MediaAsset::AlbumCover, external, error), "album cover import");
  tw::fs::remove(external);
  require(store.load(track).artwork.pixels[0].r == 220, "cached art survives source removal");
  auto other = track; other.path = root / "another-disc/other.mp3";
  require(store.load(other).artwork.pixels[0].r == 220, "one cover for same album across folders");
  other.artist = "Different artist";
  require(!store.load(other).artwork.loaded, "same album name different artist isolated");
  require(store.import_file(track, tw::MediaAsset::TrackCover, fixture / "teal.png", error), "track cover import");
  require(store.load(track).artwork.pixels[0].g == 190, "track override wins over album");
  write(root / "bad.png", "not a PNG");
  require(!store.import_file(track, tw::MediaAsset::TrackCover, root / "bad.png", error), "reject corrupt cover");
  require(store.load(track).artwork.pixels[0].g == 190, "invalid import preserves old cover");
  require(store.remove_override(track, tw::MediaAsset::TrackCover, error), "remove track override");
  require(store.load(track).artwork.pixels[0].r == 220, "album fallback after removal");
  require(store.remove_override(track, tw::MediaAsset::AlbumCover, error), "remove album override");
  require(store.load(track).artwork.pixels[0].g == 190, "embedded fallback after album removal");
  write(root / "my-lyrics.txt", "A plain line\nAnother line");
  require(store.import_file(track, tw::MediaAsset::Lyrics, root / "my-lyrics.txt", error), "plain lyric import");
  tw::fs::remove(root / "my-lyrics.txt");
  tw::MediaStore restarted(root / "user-data/media");
  media = restarted.load(track);
  require(media.lyrics.timed.empty() && media.lyrics.plain.size() == 2, "plain lyrics persist without fake synchronization");
  write(root / "empty.txt", "  \n\n");
  require(!store.import_file(track, tw::MediaAsset::Lyrics, root / "empty.txt", error), "empty lyrics rejected");
  require(store.load(track).lyrics.plain.size() == 2, "failed lyric import preserves existing");
  require(store.remove_override(track, tw::MediaAsset::Lyrics, error), "clear manual lyrics");
  require(store.load(track).lyrics.timed.size() == 2, "embedded lyrics restored");
  auto lrc = song; lrc.replace_extension(".lrc"); write(lrc, "[00:03.00]Sidecar");
  require(store.load(track).lyrics.timed[0].text == "Sidecar", "sidecar takes precedence over embedded lyrics");
  tw::fs::remove(lrc);
  require(bytes(song) == untouched, "reading/importing never changes source music");
  require(parse("\xef\xbb\xbf[00:01.00]BOM").timed.size() == 1, "UTF8 BOM");
  const unsigned char utf16[] = {0xff,0xfe,'[',0,'0',0,'0',0,':',0,'0',0,'1',0,']',0,'A',0};
  require(tw::decode_lyrics(utf16).timed.size() == 1, "UTF16 LE lyric file");
  require(!parse(std::string("abc\0bad",7)).available(), "binary lyrics rejected");
  require(!parse(std::string(2*1024*1024+1,'a')).available(), "oversized lyrics bounded");
  require(!parse("\xff\xfe\x41").available(), "truncated UTF16 rejected");
  {
    TagLib::MPEG::File f(song.c_str()); auto* tag = f.ID3v2Tag(true);
    auto* sync = new TagLib::ID3v2::SynchronizedLyricsFrame(TagLib::String::UTF8);
    sync->setTimestampFormat(TagLib::ID3v2::SynchronizedLyricsFrame::AbsoluteMilliseconds);
    sync->setType(TagLib::ID3v2::SynchronizedLyricsFrame::Lyrics);
    TagLib::ID3v2::SynchronizedLyricsFrame::SynchedTextList lines;
    lines.append({500,"Synced one"}); lines.append({900,"Synced two"});
    sync->setSynchedText(lines); tag->addFrame(sync); require(f.save(), "save SYLT fixture");
  }
  require(store.load(track).lyrics.timed.front().ms == 500, "millisecond SYLT preferred over unsynced tag");
  auto flac = root / "test.flac"; tw::fs::copy_file(fixture / "tone.flac", flac);
  {
    TagLib::FLAC::File f(flac.c_str()); f.tag()->setTitle("FLAC title"); f.tag()->setAlbum("FLAC album");
    TagLib::PropertyMap props = f.properties(); props["LYRICS"] = TagLib::StringList("Plain FLAC lyrics"); props["ALBUMARTIST"] = TagLib::StringList("Album artist"); f.setProperties(props);
    auto* cover = new TagLib::FLAC::Picture;
    cover->setType(TagLib::FLAC::Picture::FrontCover); cover->setMimeType("image/png");
    cover->setData(TagLib::ByteVector(reinterpret_cast<const char*>(png.data()),static_cast<unsigned>(png.size()))); f.addPicture(cover);
    require(f.save(), "save FLAC fixture");
  }
  tw::Track flac_track{flac,"fallback","fallback"}; tw::read_track_tags(flac_track);
  media = store.load(flac_track);
  require(flac_track.title == "FLAC title" && flac_track.album_artist == "Album artist", "FLAC metadata and album artist");
  require(media.artwork.loaded && media.lyrics.timed.empty() && media.lyrics.plain[0] == "Plain FLAC lyrics", "FLAC picture and plain lyrics");
  auto bare1 = tw::Track{root/"music/a.wav","A","Unknown"}, bare2 = tw::Track{root/"music/b.wav","B","Unknown"};
  require(store.asset_path(bare1,tw::MediaAsset::AlbumCover) == store.asset_path(bare2,tw::MediaAsset::AlbumCover), "untagged album uses folder scope");
  require(store.asset_path(bare1,tw::MediaAsset::TrackCover) != store.asset_path(bare2,tw::MediaAsset::TrackCover), "track associations isolated");
  const auto detail = tw::load_artwork_file(fixture / "detail.png");
  require(detail.image && detail.image->edge == 512, "retain 512 pixel artwork independently of block fallback");
  require(detail.image->pixels[0].r == 255 && detail.image->pixels[4].g == 255 && detail.pixels[0].r < 200, "high frequency detail is not enlarged 32px data");
  require(tw::load_artwork_file(fixture / "large-cover.jpg").loaded, "6000x6000 purchased-album-sized JPEG accepted");
  require(!tw::load_artwork_file(fixture / "too-many-pixels.png").loaded, "40 megapixel decode bound enforced before allocation");
  require(tw::load_artwork_file(fixture / "teal.bmp").loaded && tw::load_artwork_file(fixture / "teal.gif").loaded, "BMP and GIF artwork supported");
  auto mp4 = root / "Purchased.m4a";
  tw::fs::copy_file(fixture / "alac16.m4a", mp4);
  auto mp4covers = [&](const std::vector<std::pair<std::string,TagLib::MP4::CoverArt::Format>>& pictures) {
    TagLib::MP4::File f(mp4.c_str()); TagLib::MP4::CoverArtList list;
    for (const auto& [file,format] : pictures) {
      const auto data=bytes(fixture/file);
      list.append(TagLib::MP4::CoverArt(format,TagLib::ByteVector(reinterpret_cast<const char*>(data.data()),static_cast<unsigned>(data.size()))));
    }
    f.tag()->setItem("covr",TagLib::MP4::Item(list)); require(f.save(), "save iTunes-style covr fixture");
  };
  tw::Track purchased{mp4,"Purchased","Artist"};
  mp4covers({{"large-cover.jpg",TagLib::MP4::CoverArt::JPEG}});
  const auto mp4_before=bytes(mp4);
  require(store.load(purchased).artwork.loaded, "large embedded M4A JPEG covr decoded");
  require(bytes(mp4)==mp4_before, "M4A source remains byte-identical after reading artwork");
  // An audio file is deliberately invalid as the first picture.
  mp4covers({{"tone.mp3",TagLib::MP4::CoverArt::JPEG},{"teal.png",TagLib::MP4::CoverArt::PNG}});
  require(store.load(purchased).artwork.pixels[0].g==190, "bad first covr does not hide valid second image");
  mp4covers({{"teal.bmp",TagLib::MP4::CoverArt::BMP}});
  require(store.load(purchased).artwork.pixels[0].g==190, "embedded MP4 BMP covr decoded");
  mp4covers({{"teal.gif",TagLib::MP4::CoverArt::GIF}});
  require(store.load(purchased).artwork.pixels[0].g==190, "embedded MP4 GIF covr decoded");
  mp4covers({{"tone.mp3",TagLib::MP4::CoverArt::JPEG}});
  require(store.load(purchased).cover_source=="Gomulu kapak var, gorsel okunamadi", "distinguish missing and unreadable embedded art");
  tw::TerminalGraphics graphics;
  require(!graphics.available() && graphics.paint(detail,0,0,32,16).empty(), "legacy terminal gets no SIXEL");
  require(graphics.queries(124,32)=="\x1b[c\x1b[16t\x1b[?2026$p" && graphics.queries(124,32).empty(), "capability query emitted once per grid");
  graphics.consume("\x1b[?2026;0$y");
  require(!graphics.synchronized_output(), "unsupported synchronized mode remains disabled");
  graphics.consume("\x1b[?2026;2$y");
  require(graphics.synchronized_output(), "supported reset synchronized mode is available");
  require(graphics.consume("\x1b[?1;4c") && !graphics.available(), "VT100 option value 4 is not SIXEL capability");
  graphics.consume("\x1b[?61;4;22c");
  graphics.consume("\x1b[6;0;10t");
  require(!graphics.available(), "invalid zero cell size does not enable graphics");
  graphics.consume("\x1b[6;20;10t");
  require(graphics.available() && graphics.paint(detail,1,6,34,10).find("\"1;1;200;200")!=std::string::npos, "graphics fit actual pixel cell dimensions");
  const tw::GraphicsRect box{1,6,34,10};
  const auto first = graphics.update(&detail, box);
  require(first.preserve == box && !first.before_text.empty() && !first.after_text.empty(), "first image clears and reserves its text rectangle");
  const auto same = graphics.update(&detail, box);
  require(same.preserve == box && same.before_text.empty() && same.after_text.empty(), "stable cover neither clears nor repaints");
  const auto hidden = graphics.update(nullptr, box);
  require(!hidden.preserve && hidden.after_text.empty() && hidden.before_text.find("34X") != std::string::npos, "hiding clears image cells before modal text");
  require(graphics.update(nullptr, box).before_text.empty(), "hidden image cleared only once");
  require(!graphics.update(&detail, box).after_text.empty(), "cover restored after closing modal");
  require(!graphics.update(&detail, box, true).after_text.empty(), "terminal reset invalidates retained image");
  graphics.consume("\x1b[6;24;12t");
  const auto zoomed = graphics.update(&detail, box);
  require(!zoomed.before_text.empty() && zoomed.after_text.find("\"1;1;240;240") != std::string::npos, "changed cell dimensions repaint at new pixel size");
  require(!graphics.consume("ordinary text"), "terminal parser leaves keyboard input alone");
  graphics.queries(100,20);
  require(!graphics.available(), "resize waits for fresh font geometry");
  require(tw::encode_sixel(*detail.image,513).empty(), "encoder output allocation bounded");
  tw::TerminalGraphics delayed;
  const auto t0 = tw::TerminalGraphics::Clock::now();
  delayed.queries(100, 28, t0);
  delayed.consume("\x1b[6;20;10t");
  require(delayed.queries(100, 28, t0 + std::chrono::seconds(1)) == "\x1b[c", "retry missing DA1 only");
  delayed.consume("\x1b[?61;4;22c");
  require(delayed.available() && delayed.queries(100, 28, t0 + std::chrono::seconds(4)).empty(), "stop once ready");
  delayed.queries(130, 28, t0);
  for (int i : {1,2})
    require(delayed.queries(130, 28, t0 + std::chrono::seconds(i)) == "\x1b[16t", "retry missing cell dimensions");
  require(!delayed.available() && delayed.queries(130, 28, t0 + std::chrono::seconds(4)).empty(), "bounded retries");
  delayed.consume("\x1b[6;24;12t");
  require(delayed.available(), "accept late cell reply");
  tw::TerminalGraphics legacy;
  legacy.queries(100, 28, t0);
  legacy.consume("\x1b[?1;4c");
  require(legacy.queries(100, 28, t0 + std::chrono::seconds(2)).empty(), "do not keep probing a legacy terminal");
}
}
int main() {
  auto root = tw::fs::temp_directory_path() / ("termwave-media-test-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
  tw::fs::create_directories(root);
  try { run(root); tw::fs::remove_all(root); std::cout << "PASS: " << checks << " media behaviours.\n"; return 0; }
  catch (const std::exception& e) { std::cerr << "FAIL: " << e.what() << '\n'; std::error_code ec; tw::fs::remove_all(root,ec); return 1; }
}
