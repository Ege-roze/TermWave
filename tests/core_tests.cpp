#include "termwave/core.hpp"
#include "termwave/audio.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <numbers>
#include <stdexcept>
#include <thread>
namespace {
int assertions = 0;
void require(bool condition, const char* message) {
  ++assertions;
  if (!condition) throw std::runtime_error(message);
}
void word(std::ofstream& f, unsigned value, int bytes) { for (int i=0; i<bytes; ++i) f.put(static_cast<char>((value >> (i*8)) & 255)); }
void make_wav(const tw::fs::path& path) {
  constexpr unsigned rate = 48000, frames = rate * 2;
  std::ofstream f(path, std::ios::binary);
  f << "RIFF"; word(f, 36 + frames*4, 4); f << "WAVEfmt "; word(f, 16, 4); word(f, 1, 2); word(f, 2, 2);
  word(f, rate, 4); word(f, rate*4, 4); word(f, 4, 2); word(f, 16, 2); f << "data"; word(f, frames*4, 4);
  for (unsigned i=0; i<frames; ++i) {
    auto sample = static_cast<std::int16_t>(std::sin(2 * std::numbers::pi * 1000 * i / rate) * 10000);
    word(f, static_cast<std::uint16_t>(sample), 2); word(f, static_cast<std::uint16_t>(sample), 2);
  }
}
void core_tests(const tw::fs::path& root) {
  require(tw::clock_text(65.9) == "1:05", "clock mm:ss");
  require(tw::clock_text(3661) == "1:01:01", "clock hours");
  require(tw::clock_text(-10) == "0:00", "negative clock");
  require(tw::clean_text("x\x1b[31m\ny").find('\x1b') == std::string::npos, "escape injection removed");
  auto lines = tw::parse_lrc("\xef\xbb\xbf[ar:Artist]\n[00:02.50][00:04.500]hello\n[00:01.1]first\n[offset:500]\n[00:99.0]bad\n");
  require(lines.size() == 3, "multiple stamps and invalid seconds");
  require(lines[0].ms == 600 && lines[1].ms == 2000 && lines[2].ms == 4000, "LRC precision and offset");
  require(!tw::active_lyric(lines, .1), "no line before first stamp");
  require(tw::active_lyric(lines, 2) == 1, "exact lyric boundary");
  require(tw::active_lyric(lines, 100) == 2, "last lyric remains");
  require(tw::parse_lrc("[offset:-250]\n[00:00]a")[0].ms == 250, "negative offset delays lyrics");
  require(tw::parse_lrc("not a lyric\n[bad]\n").empty(), "malformed lyrics ignored");
  require(tw::parse_lrc("[00:01]First\r\n[00:02]Second\r\n").at(0).text == "First", "strip Windows line endings");
  std::string many;
  for (int i = 0; i < 800; ++i) many += "[00:01]";
  require(tw::parse_lrc(many + std::string(8000, 'a')).empty(), "bound repeated timestamp expansion");
  auto folder = root / tw::from_utf8("Müzik 空");
  tw::fs::create_directories(folder / "nested");
  std::ofstream(folder / tw::from_utf8("Şarkıcı - Şarkı.MP3")) << "not real audio";
  std::ofstream(folder / "nested/song.flac") << "x";
  std::ofstream(folder / "ignore.txt") << "x";
  auto library = tw::scan_library(folder);
  require(library.error.empty() && library.tracks.size() == 2, "recursive extension case scanning");
  require(tw::filter_tracks(library.tracks, "SONG").size() == 1, "search case folding");
  require(tw::filter_tracks(library.tracks, "Şarkı").size() == 1, "UTF8 exact search");
  require(tw::filter_tracks(library.tracks, "şARKI").size() == 1, "Turkish case-insensitive search");
  require(tw::filter_tracks(library.tracks, "nothing").empty(), "empty filter");
  for (const auto& sub : {"Rock", ".partial", "Music", "Media", "Playlists", "albums", "tracks"}) {
    auto subdir = root / "TermWave" / sub;
    tw::fs::create_directories(subdir);
    std::ofstream(subdir / "Track.mp3") << "test";
  }
  auto managed = tw::scan_library(root / "TermWave");
  require(managed.tracks.size() == 2 && managed.tracks[1].path.parent_path().filename() == "Rock",
          "user album folders scanned, internal folders skipped");
  std::stop_source stopped;
  stopped.request_stop();
  require(tw::scan_library(root / "TermWave", stopped.get_token()).tracks.empty(), "cancel pending folder scan");
  require(!tw::scan_library(root / "missing").error.empty(), "missing folder reports error");
  tw::Preferences prefs{folder, 42, tw::Repeat::All, true};
  prefs.output_device = "WASAPI:Kulaklık \\\"test\\\" 空"; prefs.exclusive = true;
  prefs.output_policy = tw::OutputPolicy::SourceRate;
  std::string error;
  auto settings = root / "config/settings.txt";
  require(tw::save_preferences(settings, prefs, error), "save initial prefs");
  prefs.volume = 87;
  require(tw::save_preferences(settings, prefs, error), "replace existing prefs");
  auto restored = tw::load_preferences(settings);
  require(restored.music_folder == folder && restored.volume == 87 && restored.shuffle && restored.repeat == tw::Repeat::All, "UTF8 settings roundtrip");
  require(restored.output_device == prefs.output_device && restored.exclusive, "stable audio device ID and exclusive settings roundtrip");
  require(restored.output_policy == tw::OutputPolicy::SourceRate, "output policy roundtrip");
  std::ofstream(settings) << "volume 999\nrepeat 99\nshuffle 0\n";
  require(tw::load_preferences(settings).volume == 100 && tw::load_preferences(settings).repeat == tw::Repeat::Off, "bad preferences bounded");
  require(tw::load_preferences(settings).output_device.empty() && !tw::load_preferences(settings).exclusive, "old settings default to shared system output");
  require(tw::load_preferences(settings).output_policy == tw::OutputPolicy::Standard, "old settings retain original normal output");
  tw::PlaybackOrder order(123);
  require(!order.next(0, 0, tw::Repeat::Off, true, true), "empty queue safe");
  require(!order.next(1, 0, tw::Repeat::Off, true, true), "single track ends without repeat");
  require(order.next(3, 1, tw::Repeat::One, false, true) == 1, "automatic repeat one");
  require(order.next(3, 1, tw::Repeat::One, false, false) == 2, "manual next bypasses repeat one");
  require(order.next(3, 2, tw::Repeat::All, false, true) == 0, "repeat all wraps");
  require(!order.next(3, 2, tw::Repeat::Off, false, true), "end of queue stops");
  for (int i=0; i<50; ++i) { auto next = order.next(5, 2, tw::Repeat::Off, true, true); require(next && *next < 5 && *next != 2, "shuffle avoids current"); }
  order.remember(0); order.remember(3); order.remember(2);
  require(order.previous(5, 2) == 3, "shuffle history previous");
  std::array<float, tw::fft_size> pcm{};
  auto silence = tw::spectrum(pcm);
  require(*std::max_element(silence.begin(), silence.end()) == 0, "silence has no spectrum");
  for (std::size_t i=0; i<pcm.size(); ++i) pcm[i] = .5f * std::sin(2.f * std::numbers::pi_v<float> * 1000 * float(i) / 48000.f);
  auto bands = tw::spectrum(pcm);
  auto peak = std::max_element(bands.begin(), bands.end()) - bands.begin();
  require(peak >= 16 && peak <= 18 && bands[peak] > .7f, "1 kHz tone in correct FFT band");
  for (float rate : {44100.f,96000.f}) {
    for (std::size_t i=0; i<pcm.size(); ++i) pcm[i]=.5f*std::sin(2.f*std::numbers::pi_v<float>*1000*float(i)/rate);
    const auto adapted=tw::spectrum(pcm,rate);
    const auto index=std::max_element(adapted.begin(),adapted.end())-adapted.begin();
    require(index>=16 && index<=18 && adapted[index]>.7f,"FFT tracks changing source sample rate");
  }
}
void audio_tests(const tw::fs::path& root) {
  auto path = root / tw::from_utf8("Ses örneği.wav"); make_wav(path);
  tw::AudioPlayer audio(tw::AudioMode::Offline);
  require(audio.ready(), "offline engine initializes without hardware");
  audio.volume(100);
  require(audio.open(path), "Unicode WAV path opens");
  require(std::abs(audio.duration() - 2.0) < .01, "decoded duration");
  std::array<float, 1024> buffer{};
  double power = 0;
  for (int block=0; block<30; ++block) {
    audio.render_offline(buffer.data(), 512);
    for (float x : buffer) { require(std::isfinite(x), "finite decoded PCM"); power += x*x; }
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }
  require(power > 100, "decoder produces actual audio");
  require(audio.position() > .2 && audio.playing(), "cursor advances");
  require(audio.toggle() && !audio.playing(), "pause stops sound");
  // Fade buffers may take one block to settle.
  audio.render_offline(buffer.data(), 512); audio.render_offline(buffer.data(), 512);
  require(std::all_of(buffer.begin(), buffer.end(), [](float f){return std::abs(f) < .0001f;}), "paused PCM is silent");
  require(audio.seek(1.5) && audio.toggle(), "seek and resume");
  for (int i=0; i<80 && !audio.ended(); ++i) { audio.render_offline(buffer.data(), 512); std::this_thread::sleep_for(std::chrono::milliseconds(2)); }
  require(audio.ended(), "decoder reports end of track");
  require(audio.toggle(), "ended track can restart");
  for (int i=0; i<6; ++i) { audio.render_offline(buffer.data(), 512); std::this_thread::sleep_for(std::chrono::milliseconds(2)); }
  require(audio.playing() && !audio.ended() && audio.position() < .3, "restart resets cursor");
  require(!audio.open(root / "missing.wav") && audio.playing() && !audio.error().empty(), "failed track preparation preserves working playback and reports error");
  require(audio.open(path), "player recovers after bad track");
}
}
int main(int argc, char** argv) {
  auto root = tw::fs::temp_directory_path() / ("termwave-test-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
  tw::fs::create_directories(root);
  try {
    core_tests(root); audio_tests(root);
    for (int arg = 1; arg < argc; ++arg) {
      tw::AudioPlayer audio(tw::AudioMode::Offline);
      require(audio.open(tw::from_utf8(argv[arg])), "external codec fixture opens");
      std::array<float, 4096> decoded{};
      double power = 0;
      for (int block = 0; block < 8; ++block) {
        audio.render_offline(decoded.data(), 2048);
        for (float sample : decoded) power += sample * sample;
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
      }
      require(power > 1 && audio.position() > .1, "external codec decodes real PCM");
      std::cout << "Codec PASS: " << argv[arg] << '\n';
    }
    tw::fs::remove_all(root);
    std::cout << "PASS: " << assertions << " checks (scanner, LRC, settings, queue, FFT, real WAV decoding).\n";
    return 0;
  } catch (const std::exception& e) {
    std::cerr << "FAIL: " << e.what() << "\n";
    std::error_code ec; tw::fs::remove_all(root, ec); return 1;
  }
}
