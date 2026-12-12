#include "termwave/audio.hpp"
#include "termwave/media.hpp"
#include "termwave/m4a_backend.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <thread>
namespace {
int checks = 0;
void require(bool ok, const char* message) { ++checks; if (!ok) throw std::runtime_error(message); }
struct Backend {
  ma_data_source* value = nullptr;
  ~Backend() { if (value) tw::m4a_backend()->onUninit(nullptr, value, nullptr); }
};
std::vector<float> reference(const tw::fs::path& path) {
  std::ifstream in(path, std::ios::binary | std::ios::ate);
  auto bytes = in.tellg(); require(bytes > 0, "reference PCM available");
  std::vector<float> result(static_cast<std::size_t>(bytes) / sizeof(float));
  in.seekg(0); in.read(reinterpret_cast<char*>(result.data()), bytes); return result;
}
void compare(const std::vector<float>& decoded, const std::vector<float>& expected, size_t offset, size_t count) {
  require(offset + count <= expected.size(), "reference covers requested region");
  double peak = 0, error = 0;
  for (size_t i = 0; i < count; ++i) { require(std::isfinite(decoded[i]), "finite PCM"); peak = std::max(peak, double(std::abs(decoded[i]))); error = std::max(error, double(std::abs(decoded[i] - expected[offset+i]))); }
  if (error > .0001) std::cerr << "PCM error: " << error << " at sample " << offset << '\n';
  require(peak > .05 && error < .0001, "decoded/seeked PCM matches independently generated reference");
}
void test(const char* name, const tw::fs::path& temp) {
  const auto fixtures = tw::fs::path(TERMWAVE_FIXTURES_DIR);
  const auto path = temp / tw::from_utf8(std::string("Müzik 空 - ") + name + ".M4A");
  tw::fs::copy_file(fixtures / (std::string(name)+".m4a"), path);
  const auto expected = reference(fixtures / (std::string(name)+".f32"));
  auto config = ma_decoding_backend_config_init(ma_format_f32, 0);
  Backend decoder;
  auto utf8 = tw::utf8(path);
  require(tw::m4a_backend()->onInitFile(nullptr, utf8.c_str(), &config, nullptr, &decoder.value) == MA_SUCCESS, "Unicode M4A decoder opens");
  ma_uint32 channels = 0, rate = 0; ma_format fmt; ma_uint64 length = 0;
  require(ma_data_source_get_data_format(decoder.value, &fmt, &channels, &rate, nullptr, 0) == MA_SUCCESS, "source format available");
  require(ma_data_source_get_length_in_pcm_frames(decoder.value, &length) == MA_SUCCESS && std::abs(double(length)/rate - 3) < .001, "duration preserves source rate");
  std::vector<float> full(length * channels);
  ma_uint64 read = 0;
  require(ma_data_source_read_pcm_frames(decoder.value, full.data(), length, &read) == MA_SUCCESS && read == length, "decode whole fixture to end");
  compare(full, expected, 0, full.size());
  for (auto target : {ma_uint64(rate * 1.37), ma_uint64(rate * .21), ma_uint64(0), length - 256}) {
    require(ma_data_source_seek_to_pcm_frame(decoder.value, target) == MA_SUCCESS, "seek forward/backward/zero/end");
    std::vector<float> part(256 * channels);
    require(ma_data_source_read_pcm_frames(decoder.value, part.data(), 256, &read) == MA_SUCCESS && read == 256, "read after seek");
    compare(part, expected, target * channels, part.size());
  }
  tw::Track track{path}; tw::MediaStore store(temp / "media");
  auto library = tw::scan_library(temp);
  auto found = std::find_if(library.tracks.begin(), library.tracks.end(), [&](auto& t){return t.path == path;});
  require(found != library.tracks.end() && found->title == std::string("M4A test ") + name && found->artist == "TermWave", "scanner + MP4 title artist tags");
  auto media = store.load(*found);
  require(media.artwork.loaded && media.lyrics.timed.size() == 2, "MP4 embedded cover and LRC lyrics");
  tw::AudioPlayer audio(tw::AudioMode::Offline); audio.volume(100);
  require(audio.open(path), "M4A passes through real engine/resource-manager stream");
  std::vector<float> block(2048); double energy = 0;
  for (int i = 0; i < 20; ++i) { audio.render_offline(block.data(), 1024); for (float x : block) energy += x*x; std::this_thread::sleep_for(std::chrono::milliseconds(2)); }
  require(energy > 1 && audio.position() > .2, "engine produces real 48k stereo output");
  require(audio.toggle() && !audio.playing(), "M4A pauses");
  require(audio.seek(2.8) && audio.toggle(), "M4A seeks/resumes");
  for (int i=0; i<100 && !audio.ended(); ++i) { audio.render_offline(block.data(), 1024); std::this_thread::sleep_for(std::chrono::milliseconds(2)); }
  require(audio.ended(), "M4A reaches end");
  require(audio.toggle(), "M4A restarts from end");
  for (int i = 0; i < 5; ++i) { audio.render_offline(block.data(), 1024); std::this_thread::sleep_for(std::chrono::milliseconds(2)); }
  require(audio.playing() && audio.position() < .3, "M4A restart resets position");
  std::cout << "PASS: " << name << " PCM/reference, seek, tags/cover/lyrics, engine, pause, EOF, restart\n";
}
}
int main() {
  auto temp = tw::fs::temp_directory_path() / ("termwave-m4a-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
  tw::fs::create_directories(temp);
  int result = 0;
  try {
    require(tw::m4a_available(), "packaged codec loads");
    for (auto* name : {"alac16", "alac24", "aac", "mono"}) test(name, temp);
    auto bad = temp / "broken.m4a"; std::ofstream(bad) << "not an MP4";
    tw::AudioPlayer audio(tw::AudioMode::Offline);
    require(!audio.open(tw::fs::path(TERMWAVE_FIXTURES_DIR) / "encrypted.m4a"), "encrypted M4A is rejected");
    auto truncated = temp / "truncated.m4a";
    { std::ifstream source(tw::fs::path(TERMWAVE_FIXTURES_DIR) / "alac24.m4a", std::ios::binary); char header[1024]; source.read(header, sizeof(header)); std::ofstream cut(truncated, std::ios::binary); cut.write(header, source.gcount()); }
    require(!audio.open(truncated), "truncated M4A fails safely");
    require(!audio.open(bad) && !audio.playing() && !audio.error().empty(), "invalid M4A fails safely");
    require(audio.open(tw::fs::path(TERMWAVE_FIXTURES_DIR) / "alac16.m4a"), "recovers after invalid M4A");
    std::cout << "PASS: M4A behaviours (sample comparisons are not separate features).\n";
  } catch (const std::exception& e) { std::cerr << "FAIL: " << e.what() << '\n'; result = 1; }
  std::error_code ec; tw::fs::remove_all(temp, ec); return result;
}
