#pragma once
#include "termwave/core.hpp"
#include <memory>
namespace tw {
enum class AudioMode { System, Exclusive, Offline, NullDevice };
struct AudioOutput { std::string id, name; bool is_default = false; };
struct AudioStreamInfo {
  unsigned source_rate = 0, source_channels = 0, source_bits = 0;
  unsigned render_rate = 48000, output_rate = 0, output_channels = 0, output_bits = 0;
  bool bit_perfect = false;
};
class AudioPlayer {
 public:
  explicit AudioPlayer(AudioMode mode = AudioMode::System, std::string output_id = {}, OutputPolicy policy = OutputPolicy::Standard);
  ~AudioPlayer();
  AudioPlayer(const AudioPlayer&) = delete;
  AudioPlayer& operator=(const AudioPlayer&) = delete;
  bool ready() const;
  bool open(const fs::path& path);
  // Predecode a compatible successor; audio joins it within the same callback.
  bool prepare_next(const fs::path& path);
  void cancel_next();
  std::optional<fs::path> poll_transition();
  bool toggle();
  bool seek(double seconds);
  void volume(int percent);
  bool playing() const;
  bool ended() const;
  double position() const;
  double duration() const;
  std::string error() const;
  std::string backend() const;
  std::vector<AudioOutput> outputs();
  bool configure_output(const std::string& id, bool exclusive);
  bool configure_output(const std::string& id, bool exclusive, OutputPolicy policy);
  OutputPolicy output_policy() const;
  AudioStreamInfo stream_info() const;
  std::string output_id() const;
  std::string output_name() const;
  bool exclusive() const;
  // Called on the UI thread. Device callbacks only signal; they never tear down devices.
  std::optional<std::string> poll_output();
  std::array<float, fft_size> samples() const;
  // Offline mode is for deterministic integration tests; it never opens a device.
  void render_offline(float* stereo, std::uint64_t frames);
  // Direct path tests: signed 32-bit, source channel count and sample rate.
  void render_offline_pcm(std::int32_t* output, std::uint64_t frames);
 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
  friend void simulate_audio_disconnect(AudioPlayer&);
  friend void fail_audio_initializations(AudioPlayer&, int);
  friend void reject_audio_native_format(AudioPlayer&, bool);
  friend void render_integer_pcm_for_test(AudioPlayer&, unsigned, void*, std::uint64_t);
};
}
