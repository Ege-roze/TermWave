// Console entry. The regular 0.11.2 player owns rendering, input and playback.
#include "resources.hpp"
#include <windows.h>
#include <shlobj.h>
#include <shellapi.h>
#include <iostream>
#include <string_view>

int termwave_console_main(int argc, wchar_t** argv);
namespace {
using namespace tw;
bool prefer_windows_terminal() {
  // Never replace a shell, PTY or redirected invocation. Only consider a
  // fresh classic console created by a double-click on the executable.
  DWORD processes[2]{}, mode=0;
  if (GetEnvironmentVariableW(L"WT_SESSION",nullptr,0) ||
      !GetConsoleMode(GetStdHandle(STD_OUTPUT_HANDLE),&mode) ||
      !GetConsoleMode(GetStdHandle(STD_INPUT_HANDLE),&mode) ||
      !IsWindowVisible(GetConsoleWindow()) || GetConsoleProcessList(processes,2)!=1 ||
      processes[0]!=GetCurrentProcessId()) return false;
  PWSTR appdata=nullptr;
  if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData,0,nullptr,&appdata))) return false;
  auto alias=fs::path(appdata)/L"Microsoft"/L"WindowsApps"/L"wt.exe";
  CoTaskMemFree(appdata);
  if(GetFileAttributesW(alias.c_str())==INVALID_FILE_ATTRIBUTES) return false;
  std::wstring own(32768,L'\0');
  DWORD length=GetModuleFileNameW(nullptr,own.data(),static_cast<DWORD>(own.size()));
  if(!length || length>=own.size()) return false;
  own.resize(length);
  if(own.find_first_of(L";\"")!=std::wstring::npos) return false;
  auto command=L"\""+alias.native()+L"\" -w new new-tab \""+own+L"\" --here";
  STARTUPINFOW info{sizeof(STARTUPINFOW)};
  PROCESS_INFORMATION child{};
  if(!CreateProcessW(alias.c_str(),command.data(),nullptr,nullptr,FALSE,0,nullptr,nullptr,&info,&child)) return false;
  CloseHandle(child.hThread);
  DWORD code=0;
  const auto wait=WaitForSingleObject(child.hProcess,1200);
  const bool started=wait==WAIT_TIMEOUT || (wait==WAIT_OBJECT_0 && GetExitCodeProcess(child.hProcess,&code) && code==0);
  CloseHandle(child.hProcess);
  return started;
}
}
int wmain(int argc,wchar_t** argv) {
  try {
    if(argc==2 && std::wstring_view(argv[1])==L"--paket") {
      const auto dir=tw::bundle::unpack();
      std::wcout<<dir.native()<<L'\n';
      return reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr,L"open",dir.c_str(),nullptr,nullptr,SW_SHOWNORMAL))>32 ? 0 : 1;
    }
    if(argc==1 && prefer_windows_terminal()) return 0;
    if(argc==2 && std::wstring_view(argv[1])==L"--here") { argc=1; argv[1]=nullptr; }
    return termwave_console_main(argc,argv);
  } catch(const std::exception& e) {
    std::cerr<<"TermWave: "<<e.what()<<'\n';
    return 1;
  }
}
