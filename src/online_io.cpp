#include "termwave/online.hpp"
#ifdef TERMWAVE_SINGLE
#include "single/resources.hpp"
#endif
#include <algorithm>
#include <array>
#include <thread>
#include <stdexcept>
#ifdef TERMWAVE_ONLINE_TESTS
#include <fstream>
#endif
#ifdef _WIN32
#include <windows.h>
#include <winhttp.h>
#else
#include <curl/curl.h>
#include <spawn.h>
#include <poll.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>
extern char** environ;
#endif
namespace tw {
namespace {
void cancelled(std::stop_token stop) { if (stop.stop_requested()) throw std::runtime_error("Islem iptal edildi."); }
constexpr auto agent = "TermWave/0.11.1 (https://github.com/Ege-roze)";
#ifdef _WIN32
struct Handle {
  HANDLE h = nullptr;
  ~Handle() { if (h && h != INVALID_HANDLE_VALUE) CloseHandle(h); }
};
struct Internet { HINTERNET h = nullptr; ~Internet() { if (h) WinHttpCloseHandle(h); } };
std::wstring wide(std::string_view s) { return from_utf8(s).native(); }
std::wstring quote(std::wstring_view arg) {
  std::wstring out = L"\""; int slashes = 0;
  for (auto c : arg) {
    if (c == L'\\') { ++slashes; continue; }
    out.append(slashes * (c == L'"' ? 2 : 1), L'\\'); slashes = 0;
    if (c == L'"') out += L'\\';
    out += c;
  }
  out.append(slashes * 2, L'\\'); return out + L'"';
}
#endif
}
std::string url_encode(std::string_view value) {
  const char* hex = "0123456789ABCDEF"; std::string out;
  for (unsigned char c : value) {
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '~') out += c;
    else { out += '%'; out += hex[c >> 4]; out += hex[c & 15]; }
  }
  return out;
}
HttpResult http_get(const std::string& url, std::size_t limit, std::stop_token stop, std::string_view post) {
  cancelled(stop);
#ifdef TERMWAVE_ONLINE_TESTS
  // Deterministic transport fixtures exist only in native test builds.
  if (const char* fixtures = std::getenv("TERMWAVE_ONLINE_FIXTURES")) {
    if (url.find("Slow") != std::string::npos) for (int i=0;i<200;++i) { cancelled(stop); std::this_thread::sleep_for(std::chrono::milliseconds(20)); }
    if (url.find("Fail") != std::string::npos) return {503,"",{}};
    if (url.find("Retry") != std::string::npos) return {429,"","1"};
    if (url == "https://music.youtube.com/") return {200,R"({"INNERTUBE_CLIENT_VERSION":"1.20260707.12.00"})",{}};
    auto name = url.starts_with("https://lrclib.net/") ? "lyrics.json" : url.starts_with("https://music.youtube.com/youtubei/") ? "music.json" : "cover.png";
    std::ifstream in(fs::path(fixtures)/name,std::ios::binary);
    std::string bytes(std::istreambuf_iterator<char>(in),{});
    if(bytes.size()>limit) throw std::runtime_error("Fixture too large");
    return {200,std::move(bytes),{}};
  }
#endif
  if (!url.starts_with("https://")) throw std::runtime_error("Yalniz HTTPS baglantisi destekleniyor.");
  HttpResult result;
  const char* user_agent = url.starts_with("https://music.youtube.com/") ? "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/131.0.0.0 Safari/537.36" : agent;
#ifdef _WIN32
  auto address = wide(url);
  URL_COMPONENTS parts{}; parts.dwStructSize = sizeof(parts);
  parts.dwHostNameLength = parts.dwUrlPathLength = parts.dwExtraInfoLength = static_cast<DWORD>(-1);
  if (!WinHttpCrackUrl(address.c_str(), 0, 0, &parts) || parts.nScheme != INTERNET_SCHEME_HTTPS)
    throw std::runtime_error("Gecersiz HTTPS adresi.");
  Internet session{WinHttpOpen(wide(user_agent).c_str(), WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0)};
  if (!session.h) throw std::runtime_error("Internet oturumu acilamadi.");
  WinHttpSetTimeouts(session.h, 5000, 5000, 5000, 5000);
  Internet connection{WinHttpConnect(session.h, std::wstring(parts.lpszHostName, parts.dwHostNameLength).c_str(), parts.nPort, 0)};
  if (!connection.h) throw std::runtime_error("Sunucuya baglanilamadi.");
  auto path = std::wstring(parts.lpszUrlPath, parts.dwUrlPathLength);
  if (parts.dwExtraInfoLength) path += std::wstring(parts.lpszExtraInfo, parts.dwExtraInfoLength);
  Internet request{WinHttpOpenRequest(connection.h, post.empty() ? L"GET" : L"POST", path.c_str(), nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE)};
  if (!request.h) throw std::runtime_error("Internet istegi acilamadi.");
  DWORD redirects = WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
  WinHttpSetOption(request.h, WINHTTP_OPTION_REDIRECT_POLICY, &redirects, sizeof(redirects));
  if (!WinHttpSendRequest(request.h, L"Accept: */*\r\nContent-Type: application/json\r\n", static_cast<DWORD>(-1), post.empty() ? nullptr : const_cast<char*>(post.data()), DWORD(post.size()), DWORD(post.size()), 0) || !WinHttpReceiveResponse(request.h, nullptr))
    throw std::runtime_error("Sunucuya ulasilamadi. Internet baglantisini kontrol edip yeniden dene.");
  DWORD status = 0, size = sizeof(status);
  WinHttpQueryHeaders(request.h, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &status, &size, nullptr); result.status = int(status);
  wchar_t retry[128]{}; size = sizeof(retry);
  if (WinHttpQueryHeaders(request.h, WINHTTP_QUERY_CUSTOM, L"Retry-After", retry, &size, nullptr)) result.retry_after = utf8(fs::path(retry));
  auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
  for (;;) {
    cancelled(stop);
    if (std::chrono::steady_clock::now() > deadline) throw std::runtime_error("Sunucu yaniti zaman asimina ugradi.");
    char buffer[16384]; DWORD read = 0;
    if (!WinHttpReadData(request.h, buffer, sizeof(buffer), &read)) throw std::runtime_error("Sunucu yaniti okunamadi.");
    if (!read) break;
    if (result.body.size() + read > limit) throw std::runtime_error("Sunucu yaniti boyut sinirini asiyor.");
    result.body.append(buffer, read);
  }
#else
  static const auto initialized = curl_global_init(CURL_GLOBAL_DEFAULT); (void)initialized;
  struct Curl { CURL* p = curl_easy_init(); ~Curl() { if (p) curl_easy_cleanup(p); } } curl;
  if (!curl.p) throw std::runtime_error("Internet oturumu acilamadi.");
  struct State { HttpResult* result; std::size_t limit; std::stop_token stop; bool exceeded = false; } state{&result, limit, stop};
  curl_easy_setopt(curl.p, CURLOPT_URL, url.c_str());
  curl_easy_setopt(curl.p, CURLOPT_USERAGENT, user_agent);
  struct Headers { curl_slist* p = nullptr; ~Headers() { curl_slist_free_all(p); } } headers;
  if (!post.empty()) {
    headers.p = curl_slist_append(nullptr, "Content-Type: application/json");
    curl_easy_setopt(curl.p, CURLOPT_HTTPHEADER, headers.p);
    curl_easy_setopt(curl.p, CURLOPT_POSTFIELDS, post.data());
    curl_easy_setopt(curl.p, CURLOPT_POSTFIELDSIZE, long(post.size()));
  }
  // Allow time for the TLS handshake on a cold connection. The overall
  // request deadline and the cancellation callback still apply.
  curl_easy_setopt(curl.p, CURLOPT_CONNECTTIMEOUT, 15L);
  curl_easy_setopt(curl.p, CURLOPT_TIMEOUT, 30L);
  curl_easy_setopt(curl.p, CURLOPT_NOSIGNAL, 1L);
  curl_easy_setopt(curl.p, CURLOPT_FOLLOWLOCATION, 0L);
  curl_easy_setopt(curl.p, CURLOPT_NOPROGRESS, 0L);
  curl_easy_setopt(curl.p, CURLOPT_XFERINFODATA, &state);
  curl_easy_setopt(curl.p, CURLOPT_XFERINFOFUNCTION, +[](void* p, curl_off_t, curl_off_t, curl_off_t, curl_off_t) { return static_cast<State*>(p)->stop.stop_requested() ? 1 : 0; });
  curl_easy_setopt(curl.p, CURLOPT_WRITEDATA, &state);
  curl_easy_setopt(curl.p, CURLOPT_WRITEFUNCTION, +[](char* data, std::size_t n, std::size_t m, void* p) -> std::size_t {
    auto& s = *static_cast<State*>(p); auto count = n*m;
    if (count > s.limit - s.result->body.size()) { s.exceeded = true; return 0; }
    s.result->body.append(data, count); return count;
  });
  curl_easy_setopt(curl.p, CURLOPT_HEADERDATA, &result);
  curl_easy_setopt(curl.p, CURLOPT_HEADERFUNCTION, +[](char* data, std::size_t n, std::size_t m, void* p) -> std::size_t {
    std::string line(data, n*m);
    if (lower_ascii(line).starts_with("retry-after:")) static_cast<HttpResult*>(p)->retry_after = line.substr(12);
    return n*m;
  });
  auto code = curl_easy_perform(curl.p); cancelled(stop);
  if (state.exceeded) throw std::runtime_error("Sunucu yaniti boyut sinirini asiyor.");
  if (code != CURLE_OK) throw std::runtime_error(std::string("Internet istegi basarisiz: ") + curl_easy_strerror(code));
  long status = 0; curl_easy_getinfo(curl.p, CURLINFO_RESPONSE_CODE, &status); result.status = int(status);
#endif
  cancelled(stop); return result;
}
fs::path online_tool(std::string name) {
#if defined(TERMWAVE_SINGLE)
  if (name == "ffmpeg") bundle::path("online/ffprobe.exe");
  return bundle::path("online/" + name + ".exe");
#elif defined(_WIN32)
  std::wstring path(32768, L'\0'); auto count = GetModuleFileNameW(nullptr, path.data(), DWORD(path.size()));
  if (!count || count == path.size()) throw std::runtime_error("Uygulama yolu okunamadi.");
  path.resize(count); return fs::path(path).parent_path() / "online" / (name + ".exe");
#else
  if (const char* dir = std::getenv("TERMWAVE_TOOLS_DIR")) return fs::path(dir) / name;
  if (const char* path = std::getenv("PATH")) {
    std::string paths(path); std::size_t start=0;
    while (start<=paths.size()) {
      auto end=paths.find(':',start); auto candidate=fs::path(paths.substr(start,end-start))/name;
      if (access(candidate.c_str(),X_OK)==0) return candidate;
      if (end==std::string::npos) break; start=end+1;
    }
  }
  return name;
#endif
}
ProcessResult run_process(const fs::path& program, const std::vector<std::string>& args,
    std::stop_token stop, Progress progress, int timeout_seconds, std::size_t limit) {
  cancelled(stop); ProcessResult result; std::string line;
  const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(timeout_seconds);
  auto append = [&](const char* data, std::size_t count) {
    if (count > limit - result.output.size()) throw std::runtime_error("Islem ciktisi boyut sinirini asiyor.");
    result.output.append(data, count);
    if (!progress) return;
    for (std::size_t i = 0; i < count; ++i) {
      if (data[i] == '\n' || data[i] == '\r') { if (!line.empty()) progress(clean_text(line)); line.clear(); }
      else if (line.size() < 1024) line += data[i];
    }
  };
#ifdef _WIN32
  if (!fs::is_regular_file(program)) throw std::runtime_error("Internet bileseni eksik: " + utf8(program.filename()) + ". ZIP paketinin tamamini cikart.");
  SECURITY_ATTRIBUTES sa{sizeof(sa), nullptr, TRUE}; Handle read, write;
  if (!CreatePipe(&read.h, &write.h, &sa, 0)) throw std::runtime_error("Islem cikisi acilamadi.");
  SetHandleInformation(read.h, HANDLE_FLAG_INHERIT, 0);
  Handle input{CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr)};
  Handle job{CreateJobObjectW(nullptr, nullptr)};
  JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{}; limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
  if (!job.h || !SetInformationJobObject(job.h, JobObjectExtendedLimitInformation, &limits, sizeof(limits))) throw std::runtime_error("Indirme islemi hazirlanamadi.");
  std::wstring command = quote(program.native());
  for (const auto& arg : args) command += L" " + quote(wide(arg));
  STARTUPINFOW startup{}; startup.cb = sizeof(startup); startup.dwFlags = STARTF_USESTDHANDLES;
  startup.hStdInput = input.h; startup.hStdOutput = startup.hStdError = write.h;
  PROCESS_INFORMATION pi{};
  if (!CreateProcessW(program.c_str(), command.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW | CREATE_SUSPENDED, nullptr, nullptr, &startup, &pi))
    throw std::runtime_error("Internet bileseni baslatilamadi: " + utf8(program.filename()));
  Handle process{pi.hProcess}, thread{pi.hThread};
  if (!AssignProcessToJobObject(job.h, process.h)) { TerminateProcess(process.h, 1); throw std::runtime_error("Indirme alt islemi hazirlanamadi."); }
  struct JobRun {
    HANDLE job, process;
    ~JobRun() {
      TerminateJobObject(job, 1);
      WaitForSingleObject(process, 5000);
      for (int i=0;i<100;++i) {
        JOBOBJECT_BASIC_ACCOUNTING_INFORMATION info{};
        if (!QueryInformationJobObject(job,JobObjectBasicAccountingInformation,&info,sizeof(info),nullptr) || !info.ActiveProcesses) break;
        Sleep(10);
      }
    }
  } job_run{job.h,process.h};
  ResumeThread(thread.h); CloseHandle(write.h); write.h = nullptr;
  for (;;) {
    cancelled(stop);
    if (std::chrono::steady_clock::now() > deadline) throw std::runtime_error("Islem zaman asimina ugradi; yeniden deneyebilirsin.");
    DWORD count = 0;
    while (PeekNamedPipe(read.h, nullptr, 0, nullptr, &count, nullptr) && count) {
      char buffer[16384]; DWORD got = 0;
      if (!ReadFile(read.h, buffer, std::min<DWORD>(count, sizeof(buffer)), &got, nullptr) || !got) break;
      append(buffer, got);
    }
    if (WaitForSingleObject(process.h, 40) == WAIT_OBJECT_0) {
      if (PeekNamedPipe(read.h, nullptr, 0, nullptr, &count, nullptr) && count) continue;
      DWORD code = 0; GetExitCodeProcess(process.h, &code); result.code = int(code); break;
    }
  }
#else
  int pipefd[2]; if (pipe(pipefd)) throw std::runtime_error("Islem cikisi acilamadi.");
  struct Pipe { int a,b; ~Pipe() { if(a>=0)close(a); if(b>=0)close(b); } } pipe_scope{pipefd[0],pipefd[1]};
  fcntl(pipefd[0], F_SETFL, O_NONBLOCK); fcntl(pipefd[0], F_SETFD, FD_CLOEXEC); fcntl(pipefd[1], F_SETFD, FD_CLOEXEC);
  std::vector<std::string> strings{utf8(program)}; strings.insert(strings.end(), args.begin(), args.end());
  std::vector<char*> argv; for (auto& s : strings) argv.push_back(s.data()); argv.push_back(nullptr);
  posix_spawn_file_actions_t actions; posix_spawn_file_actions_init(&actions);
  posix_spawn_file_actions_addopen(&actions, 0, "/dev/null", O_RDONLY, 0);
  posix_spawn_file_actions_adddup2(&actions, pipefd[1], 1); posix_spawn_file_actions_adddup2(&actions, pipefd[1], 2);
  posix_spawn_file_actions_addclose(&actions, pipefd[0]);
  posix_spawnattr_t attributes; posix_spawnattr_init(&attributes);
  posix_spawnattr_setflags(&attributes, POSIX_SPAWN_SETPGROUP); posix_spawnattr_setpgroup(&attributes, 0);
  pid_t pid = -1; const auto code = posix_spawnp(&pid, strings[0].c_str(), &actions, &attributes, argv.data(), environ);
  posix_spawn_file_actions_destroy(&actions); posix_spawnattr_destroy(&attributes);
  if (code) throw std::runtime_error("Internet bileseni baslatilamadi: " + strings[0]);
  struct Child { pid_t pid; bool waited=false; ~Child() { kill(-pid, SIGKILL); if(!waited) { int s; while(waitpid(pid,&s,0)<0 && errno==EINTR) {} } } } child{pid};
  close(pipe_scope.b); pipe_scope.b = -1;
  int status = 0;
  for (;;) {
    cancelled(stop);
    if (std::chrono::steady_clock::now() > deadline) throw std::runtime_error("Islem zaman asimina ugradi; yeniden deneyebilirsin.");
    char buffer[16384]; ssize_t count;
    while ((count = read(pipefd[0], buffer, sizeof(buffer))) > 0) append(buffer, std::size_t(count));
    if (waitpid(pid, &status, WNOHANG) == pid) {
      child.waited = true;
      while ((count = read(pipefd[0], buffer, sizeof(buffer))) > 0) append(buffer, std::size_t(count));
      result.code = WIFEXITED(status) ? WEXITSTATUS(status) : -1; break;
    }
    pollfd fd{pipefd[0], POLLIN, 0}; poll(&fd, 1, 40);
  }
#endif
  cancelled(stop); return result;
}
}
