#include "termwave/audio.hpp"
#include <chrono>
#include <cmath>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <thread>
namespace tw {
void simulate_audio_disconnect(AudioPlayer&);
void fail_audio_initializations(AudioPlayer&, int);
}
namespace {
int checks = 0;
void require(bool value, const char* message) {
  ++checks; if (!value) throw std::runtime_error(message);
}
void tick() { std::this_thread::sleep_for(std::chrono::milliseconds(60)); }
struct Fixture {
  tw::fs::path path = tw::fs::temp_directory_path() / ("termwave-output-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".wav");
  Fixture() {
    std::ofstream file(path, std::ios::binary);
    auto word = [&](unsigned value, int bytes) { for (int i = 0; i < bytes; ++i) file.put(char((value >> (8*i)) & 255)); };
    constexpr unsigned frames = 8000 * 20;
    file << "RIFF"; word(36 + frames*2, 4); file << "WAVEfmt "; word(16, 4); word(1, 2); word(1, 2);
    word(8000, 4); word(16000, 4); word(2, 2); word(16, 2); file << "data"; word(frames*2, 4);
    for (unsigned i = 0; i < frames; ++i) word(i % 8 < 4 ? 8000 : unsigned(-8000), 2);
  }
  ~Fixture() { std::error_code error; tw::fs::remove(path, error); }
};
}
int main() {
  try {
    const Fixture fixture;
    tw::AudioPlayer audio(tw::AudioMode::NullDevice);
    require(audio.ready(), "null backend creates a real device without hardware");
    const auto outputs = audio.outputs();
    require(!outputs.empty() && !outputs[0].id.empty(), "device enumeration has stable IDs");
    require(audio.outputs()[0].id == outputs[0].id, "enumeration retains ID");
    require(audio.open(fixture.path), "real decoder starts on null device");
    tick();
    require(audio.position() > 0 && audio.playing(), "device callback advances playback");
    auto before = audio.position();
    require(audio.configure_output(outputs[0].id, false), "select explicit device during playback");
    require(audio.output_id() == outputs[0].id && audio.playing() && audio.position() >= before - .03, "switch retains position and playback state");
    require(audio.duration() > 0 && !audio.exclusive(), "switch retains track and mode");
    require(audio.toggle() && !audio.playing(), "pause before changing device");
    before = audio.position();
    require(audio.configure_output("", false), "switch to system default while paused");
    tick();
    require(!audio.playing() && std::abs(audio.position() - before) < .03, "paused switch never starts music");
    require(!audio.poll_output(), "intentional stop is not treated as a disconnect");
    require(audio.toggle(), "resume after switch");
    require(!audio.configure_output("missing-device-id", false), "reject absent device");
    require(audio.ready() && audio.playing() && audio.output_id().empty(), "missing device leaves current output working");
    tw::fail_audio_initializations(audio, 1);
    before = audio.position();
    require(!audio.configure_output(outputs[0].id, true), "new device initialization can fail");
    require(audio.ready() && audio.playing() && !audio.exclusive() && audio.output_id().empty(), "failed switch restores previous device and mode");
    require(audio.error().find("korundu") != std::string::npos && audio.position() >= before - .03, "rollback explains failure and preserves position");
    tw::fail_audio_initializations(audio, 2);
    require(!audio.configure_output(outputs[0].id, false), "new device and rollback can both fail");
    require(!audio.ready() && !audio.playing(), "total device loss pauses safely");
    before = audio.position(); tick();
    require(std::abs(audio.position() - before) < .03, "device loss stops time advancement");
    require(audio.configure_output("", false) && audio.ready() && !audio.playing(), "reconnect retains paused state");
    require(audio.toggle(), "explicit resume after reconnect");
    tick();
    tw::simulate_audio_disconnect(audio);
    require(audio.poll_output().has_value(), "unexpected stop callback reaches UI polling");
    require(!audio.ready() && !audio.playing(), "disconnect closes device and pauses sound");
    require(!audio.poll_output(), "disconnect reported once");
    before = audio.position(); tick();
    require(std::abs(audio.position() - before) < .03 && !audio.toggle(), "disconnected playback cannot resume silently");
    require(audio.configure_output(outputs[0].id, false), "reconnect explicit device");
    require(!audio.playing() && std::abs(audio.position() - before) < .03, "reconnected track stays at its paused position");
    require(audio.toggle(), "manual play resumes reconnected track");
    tick();
    require(audio.playing() && audio.position() > before, "resumed track advances");
    require(audio.toggle(), "pause for disconnected-paused case");
    tw::simulate_audio_disconnect(audio);
    require(audio.poll_output().has_value(), "detect loss even while sound is paused");
    require(audio.configure_output("", false) && !audio.playing(), "paused loss never triggers auto-play");
    tw::AudioPlayer missing(tw::AudioMode::NullDevice, "removed-device-id");
    require(!missing.ready() && !missing.error().empty(), "missing saved device reports startup error");
    require(!missing.outputs().empty() && missing.configure_output("", false) && missing.ready(), "recover startup with default output");
    std::cout << "PASS: " << checks << " output lifecycle checks, real null backend + failure injection.\n";
  } catch (const std::exception& error) {
    std::cerr << "FAIL: " << error.what() << '\n'; return 1;
  }
}
