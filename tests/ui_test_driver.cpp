#include "termwave/ui.hpp"

// Exercise the real UI and media-loading path without requiring an audio device.
int main(int argc, char** argv) {
  if (argc < 2 || argc > 3) return 2;
  auto prefs = tw::load_preferences(tw::settings_path());
  prefs.music_folder = tw::from_utf8(argv[1]);
  return tw::run_ui(prefs, argc == 3 && std::string(argv[2]) == "--null-device" ? tw::AudioMode::NullDevice : tw::AudioMode::Offline);
}
