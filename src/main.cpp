#include "termwave/ui.hpp"
#include <cstdlib>
#include <iostream>
#ifdef _WIN32
#include <windows.h>
#include <io.h>
#else
#include <unistd.h>
#endif
namespace {
int run(const std::vector<std::string>& args) {
  auto prefs = tw::load_preferences(tw::settings_path());
  tw::AudioMode mode = prefs.exclusive ? tw::AudioMode::Exclusive : tw::AudioMode::System;
  bool list = false, explicit_folder = false;
  for (std::size_t i = 1; i < args.size(); ++i) {
    const auto& arg = args[i];
    if (arg == "--version") { std::cout << "TermWave 0.11.2\n"; return 0; }
    if (arg == "--help" || arg == "-h") {
      std::cout << "TermWave 0.11.2 - Yerel terminal muzik calar\n\n"
        "  termwave [muzik-klasoru] [--exclusive | --shared] [--list]\n"
        "  termwave --help | --version\n\n"
        "MP3 / FLAC / WAV / M4A (ALAC veya AAC). Windows'ta WASAPI; varsayilan paylasimli cikis.\n"
        "--exclusive: cihazi ozel kullanmayi dene; desteklenmezse hata gosterir.\n"
        "--shared: kayitli exclusive tercihini paylasimli cikisla degistir.\n"
        "--list: ses cihazi acmadan dosyalari listele.\n"
        "Klasor verilmezse kayitli muzik konumundaki TermWave klasoru acilir.\n"
        "--source-rate: uygulama cikisini parcanin hizina uyarlar.\n"
        "--bit-perfect: PCM WAV/FLAC/ALAC, exclusive, donusumsuz tam sayi PCM.\n"
        "Bit-perfect modda ses %100 sabit; sesi fiziksel aygittan ayarla.\n"
        "--standard: normal 48 kHz stereo yolu. D menusunden de secilebilir.\n"
        "Tuslar: Enter, Space, N/P, Sol/Sag, +/-, S/R, /, O, M, L, D, B, ?, Q.\n"
        "B: playlistler. Sarki secmek icin kutuya tikla veya Space tusuna bas.\n"
        "D: ses aygiti sec, exclusive ayarla veya yeniden baglan.\n"
        "M: secili parcaya kapak/soz ekle. L: tam sozleri ac/kapat. Esc de kapatir.\n"
        "V: mini / normal. Mini modda sadece L (tek satir soz), V ve Q calisir.\n"
        "M4A: FFmpeg 8.0.1 / LGPLv2.1+; kaynak ve lisans pakete dahildir.\n";
      return 0;
    }
    if (arg == "--exclusive") mode = tw::AudioMode::Exclusive;
    else if (arg == "--shared") { mode = tw::AudioMode::System; if (prefs.output_policy == tw::OutputPolicy::BitPerfect) prefs.output_policy = tw::OutputPolicy::Standard; }
    else if (arg == "--source-rate") prefs.output_policy = tw::OutputPolicy::SourceRate;
    else if (arg == "--bit-perfect") { prefs.output_policy = tw::OutputPolicy::BitPerfect; mode = tw::AudioMode::Exclusive; }
    else if (arg == "--standard") prefs.output_policy = tw::OutputPolicy::Standard;
    else if (arg == "--list") list = true;
    else if (!arg.empty() && arg[0] == '-') { std::cerr << "Bilinmeyen secenek: " << tw::clean_text(arg) << '\n'; return 2; }
    else { prefs.music_folder = tw::from_utf8(arg); explicit_folder = true; }
  }
  if (prefs.music_folder.empty()) {
#ifdef _WIN32
    if (const auto* profile = _wgetenv(L"USERPROFILE")) prefs.music_folder = tw::fs::path(profile) / L"Music";
#else
    if (const auto* profile = std::getenv("HOME")) prefs.music_folder = tw::fs::path(profile) / "Music";
#endif
  }
  // Normal launch opens our own library, including upgrades whose saved path
  // still points to Music. Explicit command-line folders remain intentional.
  if (!explicit_folder) prefs.music_folder = tw::termwave_folder(prefs.music_folder);
  if (list) {
    auto library = tw::scan_library(prefs.music_folder);
    if (!library.error.empty()) { std::cerr << library.error << '\n'; return 1; }
    for (const auto& track : library.tracks) std::cout << tw::clean_text(tw::utf8(track.path)) << '\n';
    std::cout << library.tracks.size() << " parca\n"; return 0;
  }
#ifdef _WIN32
  if (!_isatty(_fileno(stdin)) || !_isatty(_fileno(stdout))) {
#else
  if (!isatty(STDIN_FILENO) || !isatty(STDOUT_FILENO)) {
#endif
    std::cerr << "Arayuzu terminalde ac. Dosya listesi icin --list kullan.\n"; return 2;
  }
  if (!explicit_folder) {
    std::error_code ec;
    tw::fs::create_directories(prefs.music_folder, ec);
    // The UI scan reports an inaccessible/invalid path and lets the user
    // browse elsewhere. --list and explicit paths never create a new root.
  }
  return tw::run_ui(prefs, mode);
}
}
#ifdef _WIN32
int wmain(int argc, wchar_t** argv) {
  SetConsoleOutputCP(CP_UTF8); SetConsoleCP(CP_UTF8);
  std::vector<std::string> args;
  for (int i = 0; i < argc; ++i) args.push_back(tw::utf8(tw::fs::path(argv[i])));
#else
int main(int argc, char** argv) {
  std::vector<std::string> args(argv, argv + argc);
#endif
  try { return run(args); }
  catch (const std::exception& e) { std::cerr << "TermWave: " << e.what() << '\n'; return 1; }
}
