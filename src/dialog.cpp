#include "termwave/dialog.hpp"
#include <future>
#include <sstream>
#ifdef _WIN32
#include <windows.h>
#include <shobjidl.h>
#endif
namespace tw {
fs::path path_input(std::string value) {
  const auto begin = value.find_first_not_of(" \r\n\t");
  if (begin == std::string::npos) return {};
  value = value.substr(begin, value.find_last_not_of(" \r\n\t") - begin + 1);
  if (value.size() >= 2 && value.front() == '"' && value.back() == '"') value = value.substr(1, value.size() - 2);
  return from_utf8(value);
}
PickResult choose_path(PickKind kind) {
#ifdef _WIN32
  // WASAPI may initialize COM as MTA. Each dialog gets its own STA thread.
  auto owner = GetForegroundWindow();
  return std::async(std::launch::async, [kind, owner]() -> PickResult {
    const auto initialized = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    if (FAILED(initialized)) return {{}, "Windows dosya secicisi baslatilamadi."};
    struct ComScope { ~ComScope() { CoUninitialize(); } } com;
    IFileOpenDialog* raw = nullptr;
    auto hr = CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_IFileOpenDialog, reinterpret_cast<void**>(&raw));
    if (FAILED(hr)) return {{}, "Windows dosya secicisi acilamadi."};
    struct DialogScope { IFileOpenDialog* p; ~DialogScope() { p->Release(); } } dialog{raw};
    FILEOPENDIALOGOPTIONS options = 0;
    hr = raw->GetOptions(&options);
    if (SUCCEEDED(hr)) hr = raw->SetOptions(options | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST | FOS_NOCHANGEDIR | FOS_DONTADDTORECENT | (kind == PickKind::Folder ? FOS_PICKFOLDERS : FOS_FILEMUSTEXIST) | (kind == PickKind::Music ? FOS_ALLOWMULTISELECT : 0));
    if (SUCCEEDED(hr)) hr = raw->SetTitle(kind == PickKind::Folder ? L"TermWave - Muzik klasorunu sec" : kind == PickKind::Cover ? L"TermWave - Album kapagini sec" : kind == PickKind::Music ? L"TermWave - Sarki ekle (birden fazla secebilirsin)" : L"TermWave - Soz dosyasini sec");
    const COMDLG_FILTERSPEC cover[] = {{L"Album kapagi (PNG, JPEG, BMP, GIF)", L"*.png;*.jpg;*.jpeg;*.bmp;*.gif"}};
    const COMDLG_FILTERSPEC lyrics[] = {{L"Sarki sozleri (LRC, TXT)", L"*.lrc;*.txt"}};
    const COMDLG_FILTERSPEC music[] = {{L"Muzik (MP3, FLAC, WAV, M4A)", L"*.mp3;*.flac;*.wav;*.m4a"}};
    if (SUCCEEDED(hr) && kind != PickKind::Folder) hr = raw->SetFileTypes(1, kind == PickKind::Cover ? cover : kind == PickKind::Music ? music : lyrics);
    if (SUCCEEDED(hr)) hr = raw->Show(owner);
    if (hr == HRESULT_FROM_WIN32(ERROR_CANCELLED)) return {};
    if (FAILED(hr)) { std::ostringstream text; text << "Dosya secici hatasi: 0x" << std::hex << static_cast<unsigned long>(hr); return {{}, text.str()}; }
    if (kind == PickKind::Music) {
      IShellItemArray* items = nullptr;
      if (FAILED(raw->GetResults(&items)) || !items) return {{}, "Secilen dosyalar alinamadi."};
      DWORD count=0; items->GetCount(&count); PickResult result;
      for (DWORD i=0;i<count && i<500;++i) {
        IShellItem* item=nullptr; PWSTR path=nullptr;
        if (SUCCEEDED(items->GetItemAt(i,&item)) && item) {
          if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH,&path)) && path) { result.paths.emplace_back(path); CoTaskMemFree(path); }
          item->Release();
        }
      }
      items->Release(); if (!result.paths.empty()) result.path = result.paths.front();
      return result;
    }
    IShellItem* item = nullptr; hr = raw->GetResult(&item);
    if (FAILED(hr) || !item) return {{}, "Secilen dosya alinamadi."};
    PWSTR path = nullptr; hr = item->GetDisplayName(SIGDN_FILESYSPATH, &path); item->Release();
    if (FAILED(hr) || !path) return {{}, "Secilen yol alinamadi."};
    auto result = fs::path(path); CoTaskMemFree(path);
    return {result, {}};
  }).get();
#else
  (void)kind;
  return {{}, "Bu ortamda dosya secici yok; dosyanin tam yolunu alana yaz."};
#endif
}
}
