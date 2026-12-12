#include "termwave/terminal_window.hpp"
#ifdef _WIN32
#include <windows.h>
#include <algorithm>
#include <mutex>
#include <string>

namespace {
constexpr LONG_PTR resize_bits = WS_THICKFRAME | WS_MAXIMIZEBOX;
constexpr wchar_t mini_title[] = L"TermWave Mini";
constexpr wchar_t owner_property[] = L"TermWave.MiniOwner";
struct DpiScope {
  DPI_AWARENESS_CONTEXT previous = SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
  ~DpiScope() { if (previous) SetThreadDpiAwarenessContext(previous); }
};
struct WindowState {
  std::recursive_mutex mutex;
  HWND window = nullptr;
  DWORD owner = 0;
  LONG_PTR style = 0;
  WINDOWPLACEMENT placement{sizeof(WINDOWPLACEMENT)};
  std::wstring title;
  bool restore_processed_input = false;
  int compact = 420, extra = 320, width = 420, height = 420;
  ULONGLONG title_deadline = 0;
};
WindowState& state() { static auto* value = new WindowState; return *value; }
bool same_window(WindowState& s) {
  DWORD owner = 0;
  return s.window && IsWindow(s.window) && GetWindowThreadProcessId(s.window, &owner) && owner == s.owner &&
      GetPropW(s.window, owner_property) == reinterpret_cast<HANDLE>(static_cast<ULONG_PTR>(GetCurrentProcessId()));
}
bool set_style(HWND window, LONG_PTR style) {
  SetLastError(0);
  const auto previous = SetWindowLongPtrW(window, GWL_STYLE, style);
  return previous != 0 || GetLastError() == 0;
}
void restore() {
  DpiScope dpi_scope;
  auto& s = state(); std::lock_guard lock(s.mutex);
  if (!s.window) return;
  if (s.restore_processed_input) {
    DWORD mode = 0;
    const auto input = GetStdHandle(STD_INPUT_HANDLE);
    if (GetConsoleMode(input, &mode)) SetConsoleMode(input, mode | ENABLE_PROCESSED_INPUT);
    s.restore_processed_input = false;
  }
  if (same_window(s)) {
    const auto current = GetWindowLongPtrW(s.window, GWL_STYLE);
    set_style(s.window, (current & ~resize_bits) | (s.style & resize_bits));
    SetWindowPos(s.window, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
    SetWindowPlacement(s.window, &s.placement);
    RemovePropW(s.window, owner_property);
  }
  SetConsoleTitleW(s.title.c_str());
  s.window = nullptr;
}
BOOL WINAPI close_handler(DWORD event) {
  if (event == CTRL_CLOSE_EVENT || event == CTRL_LOGOFF_EVENT || event == CTRL_SHUTDOWN_EVENT) restore();
  return FALSE;
}
bool position(WindowState& s, int width, int height) {
  RECT rect{}; if (!GetWindowRect(s.window, &rect)) return false;
  MONITORINFO monitor{sizeof(MONITORINFO)};
  if (!GetMonitorInfoW(MonitorFromWindow(s.window, MONITOR_DEFAULTTONEAREST), &monitor)) return false;
  const auto& work = monitor.rcWork;
  width = std::min(width, int(work.right - work.left));
  height = std::min(height, int(work.bottom - work.top));
  const int x = std::clamp(int(rect.right) - width, int(work.left), int(work.right) - width);
  const int y = std::clamp(int(rect.top), int(work.top), int(work.bottom) - height);
  if (!SetWindowPos(s.window, nullptr, x, y, width, height, SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED)) return false;
  // Terminal can round to a cell boundary or enforce its own minimum size.
  if (!GetWindowRect(s.window, &rect)) return false;
  s.width = rect.right - rect.left; s.height = rect.bottom - rect.top;
  return true;
}
}
#endif

namespace tw {
struct TerminalWindow::Impl { bool active = false; };
TerminalWindow::TerminalWindow() : impl_(std::make_unique<Impl>()) {
#ifdef _WIN32
  SetConsoleCtrlHandler(close_handler, TRUE);
#endif
}
TerminalWindow::~TerminalWindow() {
  leave();
#ifdef _WIN32
  SetConsoleCtrlHandler(close_handler, FALSE);
#endif
}
bool TerminalWindow::enter(std::string& error) {
  error.clear();
#ifdef _WIN32
  auto& s = state(); std::lock_guard lock(s.mutex);
  if (impl_->active) return true;
  DpiScope dpi_scope;
  HWND candidate = GetAncestor(GetForegroundWindow(), GA_ROOT);
  wchar_t class_name[128]{}, original[32768]{};
  GetClassNameW(candidate, class_name, 128);
  const std::wstring type = class_name;
  if (type != L"CASCADIA_HOSTING_WINDOW_CLASS" && type != L"ConsoleWindowClass") {
    error = "Mini icin TermWave terminalini one getirip yeniden dene."; return false;
  }
  GetConsoleTitleW(original, 32768);
  const auto token = L"TermWave-window-" + std::to_wstring(GetCurrentProcessId()) + L"-" + std::to_wstring(GetTickCount64());
  bool verified = false;
  if (SetConsoleTitleW(token.c_str())) {
    for (int i=0; i<30; ++i) {
      wchar_t title[32768]{}; GetWindowTextW(candidate, title, 32768);
      if (std::wstring(title).find(token) != std::wstring::npos) { verified = true; break; }
      Sleep(10);
    }
  }
  SetConsoleTitleW(original);
  if (!verified || candidate != GetAncestor(GetForegroundWindow(), GA_ROOT)) {
    error = "Terminal penceresi dogrulanamadi. Profilde uygulama basligina izin ver."; return false;
  }
  if (GetPropW(candidate, owner_property)) {
    error = "Bu terminalde baska bir mini oynatici acik. Once onu buyut."; return false;
  }
  s.placement = {sizeof(WINDOWPLACEMENT)};
  if (!GetWindowPlacement(candidate, &s.placement)) { error = "Pencere konumu okunamadi."; return false; }
  s.window = candidate; GetWindowThreadProcessId(candidate, &s.owner);
  s.style = GetWindowLongPtrW(candidate, GWL_STYLE); s.title = original;
  if (!SetPropW(candidate, owner_property, reinterpret_cast<HANDLE>(static_cast<ULONG_PTR>(GetCurrentProcessId())))) {
    s.window = nullptr; error = "Terminal penceresine erisilemedi."; return false;
  }
  const int dpi = static_cast<int>(GetDpiForWindow(candidate));
  s.compact = MulDiv(420, dpi > 0 ? dpi : 96, 96);
  s.extra = MulDiv(320, dpi > 0 ? dpi : 96, 96);
  if (IsZoomed(candidate)) ShowWindow(candidate, SW_RESTORE);
  if (!set_style(candidate, GetWindowLongPtrW(candidate, GWL_STYLE) & ~resize_bits) || !position(s, s.compact, s.compact)) {
    restore(); error = "Mini pencere boyutu ayarlanamadi."; return false;
  }
  s.compact = s.width;
  if (s.width != s.height) {
    if (!position(s, std::max(s.width, s.height), std::max(s.width, s.height))) {
      restore(); error = "Kare pencere boyutu ayarlanamadi."; return false;
    }
    s.compact = s.width;
  }
  SetConsoleTitleW(mini_title);
  s.title_deadline = GetTickCount64() + 1000;
  // Route Ctrl+C through the mini keyboard filter instead of a console signal.
  DWORD mode = 0;
  const auto input = GetStdHandle(STD_INPUT_HANDLE);
  s.restore_processed_input = GetConsoleMode(input, &mode) && (mode & ENABLE_PROCESSED_INPUT) &&
      SetConsoleMode(input, mode & ~ENABLE_PROCESSED_INPUT);
#endif
  impl_->active = true; return true;
}
bool TerminalWindow::drawer(bool open, std::string& error) {
  error.clear();
#ifdef _WIN32
  auto& s = state(); std::lock_guard lock(s.mutex);
  DpiScope dpi_scope;
  if (!impl_->active || !same_window(s) || !position(s, s.compact + (open ? s.extra : 0), s.height)) {
    error = "Liste icin pencere genisletilemedi."; return false;
  }
#else
  (void)open;
#endif
  return true;
}
void TerminalWindow::leave() {
#ifdef _WIN32
  restore();
#endif
  impl_->active = false;
}
bool TerminalWindow::maintain() {
  if (!impl_->active) return false;
#ifdef _WIN32
  auto& s = state(); std::lock_guard lock(s.mutex);
  DpiScope dpi_scope;
  if (!same_window(s)) { leave(); return false; }
  wchar_t title[32768]{}; GetWindowTextW(s.window, title, 32768);
  // Switching to another tab releases the shared host window immediately.
  if (std::wstring(title).find(mini_title) == std::wstring::npos && GetTickCount64() > s.title_deadline) { leave(); return false; }
  if (IsIconic(s.window)) return true;
  const auto style = GetWindowLongPtrW(s.window, GWL_STYLE);
  if (style & resize_bits) set_style(s.window, style & ~resize_bits);
  RECT rect{};
  if (GetWindowRect(s.window, &rect) &&
      (rect.right - rect.left != s.width || rect.bottom - rect.top != s.height)) {
    if (IsZoomed(s.window)) ShowWindow(s.window, SW_RESTORE);
    position(s, s.width, s.height);
  }
#endif
  return true;
}
}  // namespace tw
