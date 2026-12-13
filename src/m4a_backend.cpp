#include "termwave/m4a_backend.hpp"
#include "termwave/core.hpp"
#ifdef TERMWAVE_SINGLE
#include "single/resources.hpp"
#endif
#include "../codec/m4a_api.h"
#include <new>
#include <memory>
#ifdef _WIN32
#include <windows.h>
#endif
namespace tw {
namespace {
struct Api {
  decltype(&tw_m4a_version) version = nullptr;
  decltype(&tw_m4a_open) open = nullptr;
  decltype(&tw_m4a_open_io) open_io = nullptr;
  decltype(&tw_m4a_close) close = nullptr;
  decltype(&tw_m4a_info) info = nullptr;
  decltype(&tw_m4a_read) read = nullptr;
  decltype(&tw_m4a_read_s32) read_s32 = nullptr;
  decltype(&tw_m4a_seek) seek = nullptr;
  Api() {
#ifdef _WIN32
#ifdef TERMWAVE_SINGLE
    fs::path library;
    try { library = bundle::path("termwave_ffmpeg.dll"); }
    catch (const std::exception&) { return; }
#else
    wchar_t path[32768];
    const auto count = GetModuleFileNameW(nullptr, path, 32768);
    if (!count || count >= 32768) return;
    auto library = fs::path(path).parent_path() / L"termwave_ffmpeg.dll";
#endif
    auto module = LoadLibraryExW(library.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
    if (!module) return;
#define TW_BIND(name) name = reinterpret_cast<decltype(name)>(GetProcAddress(module, "tw_m4a_" #name))
    TW_BIND(version); TW_BIND(open); TW_BIND(open_io); TW_BIND(close); TW_BIND(info); TW_BIND(read); TW_BIND(read_s32); TW_BIND(seek);
#undef TW_BIND
    // The module remains loaded until process exit: resource-manager jobs may use it.
#else
    version = tw_m4a_version; open = tw_m4a_open; open_io = tw_m4a_open_io; close = tw_m4a_close;
    info = tw_m4a_info; read = tw_m4a_read; read_s32 = tw_m4a_read_s32; seek = tw_m4a_seek;
#endif
  }
  bool ready() const { return version && open && open_io && close && info && read && read_s32 && seek && version() == 3; }
};
Api& api() { static Api instance; return instance; }
struct Source {
  ma_data_source_base base; // miniaudio requires this first.
  void* decoder = nullptr;
  ma_read_proc on_read = nullptr;
  ma_seek_proc on_seek = nullptr;
  ma_tell_proc on_tell = nullptr;
  void* io_user = nullptr;
  uint32_t channels = 0, rate = 0;
  uint64_t length = 0, cursor = 0;
  ma_format pcm_format = ma_format_f32;
};
ma_result read(ma_data_source* source, void* out, ma_uint64 count, ma_uint64* read_count) {
  auto& s = *static_cast<Source*>(source);
  *read_count = 0;
  if (!out) return MA_INVALID_ARGS;
  auto n = s.pcm_format == ma_format_s32 ? api().read_s32(s.decoder, static_cast<int32_t*>(out), count) : api().read(s.decoder, static_cast<float*>(out), count);
  if (n < 0) return MA_ERROR;
  s.cursor += uint64_t(n); *read_count = ma_uint64(n);
  return n > 0 ? MA_SUCCESS : MA_AT_END;
}
ma_result seek(ma_data_source* source, ma_uint64 frame) {
  auto& s = *static_cast<Source*>(source);
  if (api().seek(s.decoder, frame) != 0) return MA_BAD_SEEK;
  s.cursor = frame; return MA_SUCCESS;
}
ma_result format(ma_data_source* source, ma_format* fmt, ma_uint32* channels, ma_uint32* rate, ma_channel* map, size_t cap) {
  auto& s = *static_cast<Source*>(source);
  if (fmt) *fmt = s.pcm_format;
  if (channels) *channels = s.channels;
  if (rate) *rate = s.rate;
  if (map) ma_channel_map_init_standard(ma_standard_channel_map_microsoft, map, cap, s.channels);
  return MA_SUCCESS;
}
ma_result cursor(ma_data_source* source, ma_uint64* value) { *value = static_cast<Source*>(source)->cursor; return MA_SUCCESS; }
ma_result length(ma_data_source* source, ma_uint64* value) { *value = static_cast<Source*>(source)->length; return MA_SUCCESS; }
const ma_data_source_vtable source_vtable{read, seek, format, cursor, length, nullptr, 0};
ma_result init_file(void*, const char* path, const ma_decoding_backend_config* preference, const ma_allocation_callbacks*, ma_data_source** result) {
  *result = nullptr;
  try {
    if (lower_ascii(utf8(from_utf8(path).extension())) != ".m4a" || !api().ready()) return MA_FORMAT_NOT_SUPPORTED;
    auto s = std::make_unique<Source>();
    if (preference && preference->preferredFormat == ma_format_s32) s->pcm_format = ma_format_s32;
    s->decoder = api().open(path);
    if (!s->decoder) return MA_INVALID_FILE;
    if (api().info(s->decoder, &s->channels, &s->rate, &s->length)) { api().close(s->decoder); return MA_INVALID_FILE; }
    auto config = ma_data_source_config_init(); config.vtable = &source_vtable;
    auto status = ma_data_source_init(&config, &s->base);
    if (status != MA_SUCCESS) { api().close(s->decoder); return status; }
    *result = s.release(); return MA_SUCCESS;
  } catch (...) { return MA_OUT_OF_MEMORY; }
}
ma_result init_wide(void* user, const wchar_t* path, const ma_decoding_backend_config* config, const ma_allocation_callbacks* alloc, ma_data_source** result) {
  try { const auto name = utf8(fs::path(path)); return init_file(user, name.c_str(), config, alloc, result); }
  catch (...) { *result = nullptr; return MA_INVALID_FILE; }
}
void uninit(void*, ma_data_source* source, const ma_allocation_callbacks*) {
  auto* s = static_cast<Source*>(source);
  api().close(s->decoder); ma_data_source_uninit(&s->base); delete s;
}
int64_t read_bytes(void* user, void* out, uint64_t count) {
  auto& s = *static_cast<Source*>(user); size_t read = 0;
  auto result = s.on_read(s.io_user, out, size_t(count), &read);
  return result == MA_SUCCESS || result == MA_AT_END ? int64_t(read) : -1;
}
int64_t seek_bytes(void* user, int64_t offset, int whence) {
  auto& s = *static_cast<Source*>(user);
  auto origin = whence == SEEK_SET ? ma_seek_origin_start : whence == SEEK_CUR ? ma_seek_origin_current : ma_seek_origin_end;
  if (s.on_seek(s.io_user, offset, origin) != MA_SUCCESS) return -1;
  ma_int64 position = 0;
  return s.on_tell(s.io_user, &position) == MA_SUCCESS ? int64_t(position) : -1;
}
ma_result init_callbacks(void*, ma_read_proc on_read, ma_seek_proc on_seek, ma_tell_proc on_tell, void* user,
    const ma_decoding_backend_config* preference, const ma_allocation_callbacks*, ma_data_source** result) {
  *result = nullptr;
  if (!on_read || !on_seek || !on_tell || !api().ready()) return MA_FORMAT_NOT_SUPPORTED;
  try {
    auto s = std::make_unique<Source>();
    if (preference && preference->preferredFormat == ma_format_s32) s->pcm_format = ma_format_s32;
    s->on_read = on_read; s->on_seek = on_seek; s->on_tell = on_tell; s->io_user = user;
    s->decoder = api().open_io(s.get(), read_bytes, seek_bytes);
    if (!s->decoder) return MA_INVALID_FILE;
    if (api().info(s->decoder, &s->channels, &s->rate, &s->length)) { api().close(s->decoder); return MA_INVALID_FILE; }
    auto config = ma_data_source_config_init(); config.vtable = &source_vtable;
    auto status = ma_data_source_init(&config, &s->base);
    if (status != MA_SUCCESS) { api().close(s->decoder); return status; }
    *result = s.release(); return MA_SUCCESS;
  } catch (...) { return MA_OUT_OF_MEMORY; }
}
ma_decoding_backend_vtable backend{init_callbacks, init_file, init_wide, nullptr, uninit};
}
ma_decoding_backend_vtable* m4a_backend() { return &backend; }
bool m4a_available() { return api().ready(); }
}
