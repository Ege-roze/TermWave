#pragma once
// Internal streaming adapter. The UI owns/destroys streams; the audio callback
// only reads them and atomically claims the already prepared successor.
struct TrackStream {
  ma_resource_manager_data_source source{};
  bool initialized = false;
  tw::fs::path path;
  tw::AudioFileInfo info;
  ma_format format{};
  ma_uint32 rate = 0, channels = 0;
  ma_uint64 length = 0;
  std::atomic<ma_uint64> cursor{0};
  ~TrackStream() { if (initialized) ma_resource_manager_data_source_uninit(&source); }
  bool init(const tw::fs::path& file, ma_resource_manager* manager, std::string& error,
            const tw::AudioFileInfo* known_info = nullptr) {
    path = file; info = known_info ? *known_info : tw::read_audio_info(file);
#ifdef _WIN32
    auto result = ma_resource_manager_data_source_init_w(manager, file.c_str(), MA_RESOURCE_MANAGER_DATA_SOURCE_FLAG_STREAM, nullptr, &source);
#else
    auto result = ma_resource_manager_data_source_init(manager, file.c_str(), MA_RESOURCE_MANAGER_DATA_SOURCE_FLAG_STREAM, nullptr, &source);
#endif
    if (result != MA_SUCCESS) { error = ma_result_description(result); return false; }
    initialized = true;
    result = ma_resource_manager_data_source_get_data_format(&source, &format, &channels, &rate, nullptr, 0);
    if (result != MA_SUCCESS || !rate || rate > 768000 || !channels || channels > 32) { error = "Gecersiz kaynak ses bicimi."; return false; }
    ma_resource_manager_data_source_get_length_in_pcm_frames(&source, &length);
    return true;
  }
};
struct GaplessSource {
  ma_data_source_base base{};
  std::unique_ptr<TrackStream> owned, next;
  std::atomic<TrackStream*> active{nullptr}, pending{nullptr};
  bool initialized = false;
  static ma_result read(ma_data_source* data, void* output, ma_uint64 count, ma_uint64* read) {
    auto& self = *static_cast<GaplessSource*>(data);
    *read = 0;
    while (*read < count) {
      auto* stream = self.active.load(std::memory_order_acquire);
      const auto bytes = ma_get_bytes_per_frame(stream->format, stream->channels);
      ma_uint64 n = 0;
      const auto result = ma_resource_manager_data_source_read_pcm_frames(&stream->source,
        output ? static_cast<unsigned char*>(output) + *read * bytes : nullptr, count - *read, &n);
      stream->cursor.fetch_add(n, std::memory_order_release);
      *read += n;
      if (result == MA_AT_END) {
        if (auto* successor = self.pending.exchange(nullptr, std::memory_order_acq_rel)) {
          // No access to the previous stream after publishing: the UI may now
          // retire it. The new stream remains owned by next until poll().
          self.active.store(successor, std::memory_order_release);
          continue;
        }
      }
      if (result != MA_SUCCESS || n == 0) return result;
    }
    return MA_SUCCESS;
  }
  static ma_result seek(ma_data_source* data, ma_uint64 frame) {
    auto* stream = static_cast<GaplessSource*>(data)->active.load(std::memory_order_acquire);
    auto result = ma_resource_manager_data_source_seek_to_pcm_frame(&stream->source, frame);
    if (result == MA_SUCCESS) stream->cursor.store(frame, std::memory_order_release);
    return result;
  }
  static ma_result format(ma_data_source* data, ma_format* f, ma_uint32* ch, ma_uint32* rate, ma_channel* map, size_t cap) {
    auto* s = static_cast<GaplessSource*>(data)->active.load(std::memory_order_acquire);
    return ma_resource_manager_data_source_get_data_format(&s->source, f, ch, rate, map, cap);
  }
  static ma_result cursor(ma_data_source* data, ma_uint64* value) {
    *value = static_cast<GaplessSource*>(data)->active.load(std::memory_order_acquire)->cursor.load(); return MA_SUCCESS;
  }
  static ma_result length(ma_data_source* data, ma_uint64* value) {
    *value = static_cast<GaplessSource*>(data)->active.load(std::memory_order_acquire)->length; return MA_SUCCESS;
  }
  bool init(std::unique_ptr<TrackStream> stream) {
    static const ma_data_source_vtable table{read, seek, format, cursor, length, nullptr, 0};
    auto config = ma_data_source_config_init(); config.vtable = &table;
    owned = std::move(stream); active.store(owned.get());
    initialized = ma_data_source_init(&config, this) == MA_SUCCESS;
    return initialized;
  }
  ~GaplessSource() { if (initialized) ma_data_source_uninit(this); }
  // Only the UI calls these ownership operations. A claimed successor cannot
  // be cancelled or freed until the callback publishes it via active.
  void cancel() { if (pending.exchange(nullptr, std::memory_order_acq_rel)) next.reset(); }
  std::optional<tw::fs::path> poll() {
    if (!next || active.load(std::memory_order_acquire) != next.get()) return {};
    auto path = next->path; owned = std::move(next); return path;
  }
  bool queue(std::unique_ptr<TrackStream> stream) {
    cancel();
    if (next) return false; // A transition is being published; poll on next UI tick.
    next = std::move(stream); pending.store(next.get(), std::memory_order_release); return true;
  }
};
