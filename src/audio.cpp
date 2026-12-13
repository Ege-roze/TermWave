#include "termwave/audio.hpp"
#include "termwave/metadata.hpp"
#include "termwave/m4a_backend.hpp"
#include "miniaudio.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <stdexcept>
namespace tw {
namespace {
#include "gapless_source.hpp"
// Own the complete playback path so a replacement can be prepared before the
// active output is stopped. Device callbacks never observe a partially built path.
struct Playback {
  ma_engine engine{};
  ma_sound sound{};
  GaplessSource source;
  bool engine_ok = false, sound_ok = false, source_ok = false, direct = false;
  OutputPolicy requested_policy = OutputPolicy::Standard;
  fs::path path;
  AudioFileInfo info;
  ma_uint32 rate = 48000, channels = 2, source_rate = 0, source_channels = 0;
  ma_format format = ma_format_f32;
  ma_uint64 length = 0;
  std::atomic<bool> active{false}, eof{false}, read_error{false};
  std::array<ma_int32, 1024> scratch{}; // 512 stereo frames; never allocated in callback.
  ~Playback() {
    if (sound_ok) ma_sound_uninit(&sound);
    if (engine_ok) ma_engine_uninit(&engine);
  }
  bool init(const fs::path& file, OutputPolicy policy, ma_resource_manager* manager, int volume, std::string& error) {
    path = file; requested_policy = policy; direct = policy == OutputPolicy::BitPerfect && !file.empty();
    auto check = [&](ma_result result) {
      if (result == MA_SUCCESS) return true;
      error = std::string("Dosya/ses yolu acilamadi: ") + ma_result_description(result); return false;
    };
    if (!file.empty()) {
      if (lower_ascii(utf8(file.extension())) == ".m4a" && !m4a_available()) {
        error = "M4A cozucusu eksik/eski. Yeni ZIP'in bin klasorunu DLL ile birlikte kopyala."; return false;
      }
      info = read_audio_info(file);
      if (direct && (!info.integer_lossless || info.channels < 1 || info.channels > 2)) {
        error = "Bit-perfect: mono/stereo PCM WAV, FLAC veya ALAC gerekir. MP3/AAC/float WAV icin Normal veya Kaynak hizi sec."; return false;
      }
      auto stream = std::make_unique<TrackStream>();
      if (!stream->init(file, manager, error, &info)) return false;
      const auto decoded = stream->format;
      source_channels = stream->channels; source_rate = stream->rate; length = stream->length;
      if (!source.init(std::move(stream))) { error = "Ses akisi baslatilamadi."; return false; }
      source_ok = true;
      if (direct) {
        if (decoded != ma_format_s32 || source_channels != unsigned(info.channels) || source_rate != unsigned(info.rate)) {
          error = "Kaynak bicimi dogrulanamadi; bit-perfect acilmadi."; return false;
        }
        rate = source_rate; channels = source_channels; format = ma_format_s32;
        return true;
      }
      if (decoded != ma_format_f32) { error = "Beklenmeyen cozulmus ses bicimi."; return false; }
      if (policy == OutputPolicy::SourceRate) rate = source_rate;
    }
    auto config = ma_engine_config_init();
    config.noDevice = MA_TRUE; config.noAutoStart = MA_FALSE;
    config.channels = channels; config.sampleRate = rate;
    config.pResourceManager = manager;
    if (!check(ma_engine_init(&config, &engine))) return false;
    engine_ok = true;
    ma_engine_set_volume(&engine, float(volume)/100.f);
    if (source_ok) {
      if (!check(ma_sound_init_from_data_source(&engine, &source, MA_SOUND_FLAG_NO_SPATIALIZATION, nullptr, &sound))) return false;
      sound_ok = true;
    }
    return true;
  }
  const AudioFileInfo& current_info() const { return source_ok ? source.active.load()->info : info; }
  bool playing() const { return direct ? active.load() && !eof.load() : sound_ok && ma_sound_is_playing(&sound); }
  bool ended() const { return direct ? eof.load() : sound_ok && ma_sound_at_end(&sound); }
  ma_result pause() {
    if (direct) { active.store(false); return MA_SUCCESS; }
    return sound_ok ? ma_sound_stop(&sound) : MA_SUCCESS;
  }
  ma_result play() {
    if (direct) { active.store(true); return MA_SUCCESS; }
    return sound_ok ? ma_sound_start(&sound) : MA_INVALID_OPERATION;
  }
  ma_uint64 cursor() const {
    if (direct) return source.active.load()->cursor.load();
    ma_uint64 value = 0;
    if (sound_ok) ma_sound_get_cursor_in_pcm_frames(&sound, &value);
    return value;
  }
  ma_result seek(ma_uint64 frame) {
    if (direct) {
      auto result = ma_data_source_seek_to_pcm_frame(&source, frame);
      if (result == MA_SUCCESS) { eof.store(false); read_error.store(false); }
      return result;
    }
    return sound_ok ? ma_sound_seek_to_pcm_frame(&sound, frame) : MA_INVALID_OPERATION;
  }
};
}
struct AudioPlayer::Impl {
  ma_context context{};
  ma_device device{};
  ma_resource_manager resources{}, integer_resources{};
  bool resources_ok = false, integer_resources_ok = false, context_ok = false, device_ok = false;
  ma_decoding_backend_vtable* decoders[1]{m4a_backend()};
  std::unique_ptr<Playback> playback;
  AudioMode mode;
  OutputPolicy policy;
  bool use_exclusive = false;
  int volume = 100;
  std::string selected_id, device_name, message;
  std::atomic<bool> expect_running{false}, interrupted{false};
  std::array<std::atomic<float>, fft_size> pcm{};
  std::atomic<std::uint64_t> cursor{0};
#ifdef TERMWAVE_AUDIO_TESTS
  int fail_initializations = 0;
  bool reject_native = false;
#endif
  Impl(AudioMode m, std::string id, OutputPolicy p) : mode(m), policy(p),
    use_exclusive(m == AudioMode::Exclusive || p == OutputPolicy::BitPerfect), selected_id(std::move(id)) {}
  ~Impl() {
    close_device(); playback.reset();
    if (integer_resources_ok) ma_resource_manager_uninit(&integer_resources);
    if (resources_ok) ma_resource_manager_uninit(&resources);
    if (context_ok) ma_context_uninit(&context);
  }
  bool check(ma_result result, const char* operation) {
    if (result == MA_SUCCESS) return true;
    message = std::string(operation) + ": " + ma_result_description(result); return false;
  }
  std::unique_ptr<Playback> prepare(const fs::path& path, OutputPolicy target) {
    if (!resources_ok || !integer_resources_ok) return {};
    auto candidate = std::make_unique<Playback>();
    auto* manager = target == OutputPolicy::BitPerfect && !path.empty() ? &integer_resources : &resources;
    if (!candidate->init(path, target, manager, volume, message)) return {};
    return candidate;
  }
  void clear_spectrum() {
    for (auto& item : pcm) item.store(0, std::memory_order_relaxed);
    cursor.store(0, std::memory_order_release);
  }
  void capture(float value, ma_uint64 index) { pcm[index % fft_size].store(value, std::memory_order_relaxed); }
  void process(void* output, ma_uint64 frames) {
    auto& p = *playback;
    const auto bytes = ma_get_bytes_per_frame(p.format, p.channels);
    std::memset(output, 0, static_cast<std::size_t>(frames)*bytes);
    if (interrupted.load(std::memory_order_acquire)) return;
    auto start = cursor.load(std::memory_order_relaxed);
    if (!p.direct) {
      auto* out = static_cast<float*>(output); ma_uint64 read = 0;
      ma_engine_read_pcm_frames(&p.engine, out, frames, &read);
      std::fill(out+read*2, out+frames*2, 0.f);
      for (ma_uint64 i=0; i<frames; ++i) capture((out[2*i]+out[2*i+1])*.5f, start+i);
    } else if (p.active.load(std::memory_order_acquire) && !p.eof.load()) {
      // Resource-manager streaming decodes on its worker. This path only copies
      // integer PCM, removes guaranteed zero padding, and taps a separate FFT.
      ma_uint64 done = 0;
      while (done < frames) {
        const auto count = std::min<ma_uint64>(512, frames-done);
        ma_uint64 read = 0;
        const auto result = ma_data_source_read_pcm_frames(&p.source, p.scratch.data(), count, &read);
        auto* out = static_cast<unsigned char*>(output) + done*bytes;
        const auto sample_bytes = ma_get_bytes_per_sample(p.format);
        for (ma_uint64 i=0; i<read; ++i) {
          float sum=0;
          for (unsigned c=0; c<p.channels; ++c) {
            const auto sample=p.scratch[i*p.channels+c];
            const auto bits=static_cast<std::uint32_t>(sample) >> (32-sample_bytes*8);
            for (unsigned b=0; b<sample_bytes; ++b) out[(i*p.channels+c)*sample_bytes+b]=static_cast<unsigned char>(bits>>(8*b));
            sum += float(sample/2147483648.0);
          }
          capture(sum/p.channels, start+done+i);
        }
        done += read;
        if (result == MA_AT_END) { p.eof.store(true); break; }
        if (result != MA_SUCCESS && result != MA_BUSY) { p.read_error.store(true); p.active.store(false); break; }
        if (!read || result == MA_BUSY) break; // Underrun/seek: silence without advancing position.
      }
      for (auto i=done; i<frames; ++i) capture(0, start+i);
    } else {
      for (ma_uint64 i=0; i<frames; ++i) capture(0, start+i);
    }
    cursor.store(start+frames, std::memory_order_release);
  }
  static void callback(ma_device* d, void* output, const void*, ma_uint32 frames) {
    static_cast<Impl*>(d->pUserData)->process(output, frames);
  }
  static void notification(const ma_device_notification* event) {
    auto& self = *static_cast<Impl*>(event->pDevice->pUserData);
    if (self.expect_running.load(std::memory_order_acquire) &&
        (event->type == ma_device_notification_type_stopped || event->type == ma_device_notification_type_interruption_began || event->type == ma_device_notification_type_rerouted))
      self.interrupted.store(true, std::memory_order_release);
  }
  bool ensure_context() {
    if (context_ok) return true;
    if (mode == AudioMode::Offline) return false;
    const ma_backend null_backend = ma_backend_null;
#ifdef _WIN32
    const ma_backend backends[] = {ma_backend_wasapi};
#else
    const ma_backend backends[] = {ma_backend_pulseaudio, ma_backend_alsa, ma_backend_coreaudio};
#endif
    auto result = mode == AudioMode::NullDevice ? ma_context_init(&null_backend, 1, nullptr, &context) :
      ma_context_init(backends, sizeof(backends)/sizeof(backends[0]), nullptr, &context);
    return context_ok = check(result, "Ses aygitlari acilamadi");
  }
  std::string key(const ma_device_id& id) const {
    std::string value;
    switch (context.backend) {
#ifdef _WIN32
      case ma_backend_wasapi: value = utf8(fs::path(id.wasapi)); break;
#endif
      case ma_backend_alsa: value = id.alsa; break;
      case ma_backend_pulseaudio: value = id.pulse; break;
      case ma_backend_coreaudio: value = id.coreaudio; break;
      case ma_backend_null: value = std::to_string(id.nullbackend); break;
      default: return {};
    }
    return std::string(ma_get_backend_name(context.backend)) + ":" + value;
  }
  bool enumerate(ma_device_info*& info, ma_uint32& count) {
    return ensure_context() && check(ma_context_get_devices(&context, &info, &count, nullptr, nullptr), "Ses aygitlari listelenemedi");
  }
  bool resolve(const std::string& id, ma_device_id& result) {
    if (id.empty()) return ensure_context();
    ma_device_info* info = nullptr; ma_uint32 count = 0;
    if (!enumerate(info, count)) return false;
    for (ma_uint32 i=0; i<count; ++i) if (key(info[i].id) == id) { result=info[i].id; return true; }
    message = "Kayitli/secili ses aygiti bulunamadi. D ile aygit sec veya yeniden baglan."; return false;
  }
  void close_device() {
    expect_running.store(false, std::memory_order_release);
    if (device_ok) { ma_device_uninit(&device); device_ok=false; }
    interrupted.store(false, std::memory_order_release);
  }
  bool create_device(const std::string& id, bool exclusive) {
    if (mode == AudioMode::Offline) return true;
    if (!playback) return false;
    ma_device_id device_id{};
    if (!resolve(id, device_id)) return false;
#ifdef TERMWAVE_AUDIO_TESTS
    if (fail_initializations > 0) { --fail_initializations; return check(MA_UNAVAILABLE, "Test: ses cikisi acilamadi"); }
#endif
    auto& p = *playback;
    if (p.direct && context.backend != ma_backend_wasapi && mode != AudioMode::NullDevice) {
      message="Bit-perfect bu surumde yalniz WASAPI exclusive ile kullanilir."; return false;
    }
    std::vector<ma_format> formats{ma_format_f32};
    if (p.direct) {
      // Prefer a native container matching source precision, then lossless widening.
      formats.clear();
      if (p.current_info().bits <= 16) formats.push_back(ma_format_s16);
      if (p.current_info().bits <= 24) formats.push_back(ma_format_s24);
      formats.push_back(ma_format_s32);
    }
    for (auto format : formats) {
      auto config=ma_device_config_init(ma_device_type_playback);
      config.playback.pDeviceID=id.empty() ? nullptr : &device_id;
      config.playback.format=format; config.playback.channels=p.channels;
      config.playback.shareMode=exclusive ? ma_share_mode_exclusive : ma_share_mode_shared;
      config.sampleRate=p.rate;
      config.dataCallback=callback; config.notificationCallback=notification; config.pUserData=this;
      config.wasapi.noAutoStreamRouting=MA_TRUE;
      config.wasapi.noAutoConvertSRC=p.requested_policy == OutputPolicy::Standard ? MA_FALSE : MA_TRUE;
      config.noClip=p.direct ? MA_TRUE : MA_FALSE;
      if (!check(ma_device_init(&context, &config, &device), "Ses cikisi acilamadi")) continue;
      device_ok=true;
      bool exact=device.playback.shareMode==ma_share_mode_exclusive && device.sampleRate==p.rate &&
        device.playback.internalSampleRate==p.rate && device.playback.internalChannels==p.channels &&
        device.playback.internalFormat==format && (p.channels==1 ||
        std::equal(device.playback.channelMap,device.playback.channelMap+p.channels,device.playback.internalChannelMap));
#ifdef _WIN32
      if (context.backend==ma_backend_wasapi) exact=exact && device.wasapi.validBitsPerSamplePlayback>=unsigned(p.current_info().bits);
#endif
#ifdef TERMWAVE_AUDIO_TESTS
      if (reject_native) exact=false;
#endif
      if (p.direct && !exact) { close_device(); continue; }
      p.format=format;
      device_name=clean_text(device.playback.name);
      interrupted.store(false, std::memory_order_release);
      return true;
    }
    if (p.direct) message="Aygit kaynak hizi/kanal/bit derinligini birebir desteklemiyor. Bit-perfect acilmadi; D'den baska mod sec.";
    return false;
  }
  bool start_device() {
    if (mode == AudioMode::Offline) return true;
    if (!device_ok) { message="Ses cikisi hazir degil. D ile yeniden baglan."; return false; }
    if (ma_device_is_started(&device)) return true;
    expect_running.store(true, std::memory_order_release);
    if (check(ma_device_start(&device), "Ses cihazi baslatilamadi")) return true;
    expect_running.store(false, std::memory_order_release); return false;
  }
  bool activate(const std::string& id, bool exclusive, bool resume) {
    if (!create_device(id, exclusive)) return false;
    if (!resume) return true;
    // Start paused, so a failed device start cannot advance the source.
    return start_device() && check(playback->play(), "Devam edilemedi");
  }
  bool replace(std::unique_ptr<Playback> candidate, const std::string& id, bool exclusive, OutputPolicy target, bool resume, bool retain_position) {
    const bool had_device=device_ok || mode==AudioMode::Offline;
    const bool was_playing=playback && playback->playing();
    if (playback && !check(playback->pause(), "Duraklatilamadi")) return false;
    close_device(); // Joins callback before mutating the active playback object.
    if (candidate && retain_position && playback->source_ok) {
      if (!check(candidate->seek(playback->cursor()), "Konum korunamadi")) {
        const auto failure=message;
        if (had_device) activate(selected_id,use_exclusive,was_playing);
        message=failure; return false;
      }
    }
    std::unique_ptr<Playback> old;
    if (candidate) { old=std::move(playback); playback=std::move(candidate); }
    if (activate(id,exclusive,resume)) {
      selected_id=id; use_exclusive=exclusive; policy=target; message.clear(); clear_spectrum(); return true;
    }
    const auto failure=message;
    close_device();
    if (old) playback=std::move(old);
    if (had_device && activate(selected_id,use_exclusive,was_playing)) message=failure+" Onceki ses cikisi korundu.";
    else { close_device(); message=failure+" Oynatma duraklatildi; D ile yeniden baglan."; }
    return false;
  }
};
AudioPlayer::AudioPlayer(AudioMode mode, std::string output_id, OutputPolicy policy) : impl_(std::make_unique<Impl>(mode,std::move(output_id),policy)) {
  auto& p=*impl_;
  auto config=ma_resource_manager_config_init();
  config.ppCustomDecodingBackendVTables=p.decoders; config.customDecodingBackendCount=1;
  config.decodedFormat=ma_format_f32;
  if (!p.check(ma_resource_manager_init(&config,&p.resources),"Ses dosyasi yoneticisi acilamadi")) return;
  p.resources_ok=true;
  config.decodedFormat=ma_format_s32;
  if (!p.check(ma_resource_manager_init(&config,&p.integer_resources),"Tam sayi ses yolu acilamadi")) return;
  p.integer_resources_ok=true;
  p.playback=p.prepare({},policy);
  if (p.playback) p.create_device(p.selected_id,p.use_exclusive);
}
AudioPlayer::~AudioPlayer() = default;
bool AudioPlayer::ready() const {
  return impl_->playback && !impl_->interrupted.load(std::memory_order_acquire) && (impl_->mode==AudioMode::Offline || impl_->device_ok);
}
bool AudioPlayer::open(const fs::path& path) {
  poll_output(); auto& p=*impl_;
  auto candidate=p.prepare(path,p.policy);
  if (!candidate) return false;
  return p.replace(std::move(candidate),p.selected_id,p.use_exclusive,p.policy,true,false);
}
bool AudioPlayer::prepare_next(const fs::path& path) {
  auto& p = *impl_;
  if (!p.playback || !p.playback->source_ok) return false;
  auto stream = std::make_unique<TrackStream>();
  std::string ignored;
  if (!stream->init(path, p.playback->direct ? &p.integer_resources : &p.resources, ignored)) return false;
  const auto& current = *p.playback->source.active.load();
  if (stream->format != current.format || stream->rate != current.rate || stream->channels != current.channels || !stream->length) return false;
  if (p.playback->direct && (!stream->info.integer_lossless || stream->info.rate != int(stream->rate) || stream->info.channels != int(stream->channels) || stream->info.bits > int(stream_info().output_bits))) return false;
  return p.playback->source.queue(std::move(stream));
}
void AudioPlayer::cancel_next() { if (impl_->playback) impl_->playback->source.cancel(); }
std::optional<fs::path> AudioPlayer::poll_transition() {
  return impl_->playback ? impl_->playback->source.poll() : std::nullopt;
}
bool AudioPlayer::toggle() {
  poll_output(); auto& p=*impl_;
  if (!ready() || !p.playback->source_ok) return false;
  if (playing()) return p.check(p.playback->pause(),"Duraklatilamadi");
  if (ended() && !seek(0)) return false;
  if (!p.start_device() || !p.check(p.playback->play(),"Devam edilemedi")) return false;
  p.message.clear(); return true;
}
bool AudioPlayer::seek(double seconds) {
  auto& p=*impl_;
  if (!p.playback || !p.playback->source_ok || !std::isfinite(seconds)) return false;
  seconds=std::max(0.0,seconds);
  if (duration()>0) seconds=std::min(seconds,std::max(0.0,duration()-.01));
  const bool resume=playing(), started=p.device_ok && ma_device_is_started(&p.device);
  p.playback->pause();
  if (p.playback->direct && started) {
    p.expect_running.store(false);
    if (!p.check(ma_device_stop(&p.device),"Ses cihazi durdurulamadi")) return false;
  }
  const bool ok=p.check(p.playback->seek(static_cast<ma_uint64>(seconds*p.playback->source_rate)),"Konum degistirilemedi");
  if (p.playback->direct && started && !p.start_device()) return false;
  if (resume) p.playback->play();
  return ok;
}
void AudioPlayer::volume(int percent) {
  auto& p=*impl_; p.volume=std::clamp(percent,0,100);
  if (p.playback && p.playback->engine_ok) ma_engine_set_volume(&p.playback->engine,float(p.volume)/100.f);
}
bool AudioPlayer::playing() const { return ready() && impl_->playback->playing(); }
bool AudioPlayer::ended() const { return impl_->playback && impl_->playback->ended(); }
double AudioPlayer::position() const { const auto* p=impl_->playback.get(); return p && p->source_rate ? double(p->cursor())/p->source_rate : 0; }
double AudioPlayer::duration() const { const auto* p=impl_->playback.get(); return p && p->source_ok && p->source_rate ? double(p->source.active.load()->length)/p->source_rate : 0; }
std::string AudioPlayer::error() const { return impl_->message; }
std::string AudioPlayer::backend() const {
  if (impl_->mode==AudioMode::Offline) return "OFFLINE TEST";
  if (!ready()) return "SES CIKISI YOK / D";
  auto label=std::string(ma_get_backend_name(impl_->context.backend))+(impl_->use_exclusive ? " / exclusive" : " / shared");
  if (impl_->playback->direct) label += " / BIT-PERFECT";
  else if (impl_->policy==OutputPolicy::SourceRate) label += " / kaynak hizi";
  return label;
}
std::vector<AudioOutput> AudioPlayer::outputs() {
  auto& p=*impl_; ma_device_info* info=nullptr; ma_uint32 count=0;
  if (!p.enumerate(info,count)) return {};
  std::vector<AudioOutput> result;
  for (ma_uint32 i=0; i<count; ++i) { auto key=p.key(info[i].id); if (!key.empty()) result.push_back({std::move(key),clean_text(info[i].name),bool(info[i].isDefault)}); }
  return result;
}
bool AudioPlayer::configure_output(const std::string& id, bool exclusive) { return configure_output(id,exclusive,impl_->policy); }
bool AudioPlayer::configure_output(const std::string& id, bool exclusive, OutputPolicy policy) {
  poll_output(); cancel_next(); auto& p=*impl_;
  if (policy<OutputPolicy::Standard || policy>OutputPolicy::BitPerfect) return false;
  ma_device_id unused{};
  if (p.mode!=AudioMode::Offline && !p.resolve(id,unused)) return false;
  if (!p.playback) { p.message="Ses yolu hazir degil."; return false; }
  std::unique_ptr<Playback> candidate;
  if (policy!=p.policy) { candidate=p.prepare(p.playback->source_ok ? p.playback->source.active.load()->path : fs::path{},policy); if (!candidate) return false; }
  return p.replace(std::move(candidate),id,exclusive || policy==OutputPolicy::BitPerfect,policy,playing(),true);
}
OutputPolicy AudioPlayer::output_policy() const { return impl_->policy; }
AudioStreamInfo AudioPlayer::stream_info() const {
  AudioStreamInfo info; const auto& p=*impl_;
  if (!p.playback) return info;
  info.source_rate=p.playback->source_rate; info.source_channels=p.playback->source_channels; info.source_bits=p.playback->source_ok ? std::max(0,p.playback->source.active.load()->info.bits) : 0;
  info.render_rate=p.playback->rate; info.bit_perfect=p.playback->direct && ready();
  if (p.device_ok) {
    info.output_rate=p.device.playback.internalSampleRate; info.output_channels=p.device.playback.internalChannels;
    info.output_bits=ma_get_bytes_per_sample(p.device.playback.internalFormat)*8;
#ifdef _WIN32
    if (p.context.backend==ma_backend_wasapi) info.output_bits=p.device.wasapi.validBitsPerSamplePlayback;
#endif
  } else if (p.mode==AudioMode::Offline) {
    info.output_rate=p.playback->rate; info.output_channels=p.playback->channels; info.output_bits=ma_get_bytes_per_sample(p.playback->format)*8;
  }
  return info;
}
std::string AudioPlayer::output_id() const { return impl_->selected_id; }
std::string AudioPlayer::output_name() const { return ready() ? impl_->device_name : "Bagli ses aygiti yok"; }
bool AudioPlayer::exclusive() const { return impl_->use_exclusive; }
std::optional<std::string> AudioPlayer::poll_output() {
  auto& p=*impl_;
  if (p.playback && p.playback->read_error.exchange(false)) {
    p.playback->pause(); p.message="Ses verisi okunamadi; oynatma duraklatildi."; return p.message;
  }
  if (!p.device_ok || (!p.interrupted.load(std::memory_order_acquire) && (!p.expect_running.load(std::memory_order_acquire) || ma_device_is_started(&p.device)))) return {};
  if (p.playback) p.playback->pause();
  p.close_device(); p.message="Ses aygiti baglantisi kesildi; duraklatildi. D ile yeniden baglan, sonra Oynat."; return p.message;
}
std::array<float,fft_size> AudioPlayer::samples() const {
  std::array<float,fft_size> result{}; auto end=impl_->cursor.load(std::memory_order_acquire);
  for (std::size_t i=0; i<fft_size; ++i) result[i]=impl_->pcm[(end+i)%fft_size].load(std::memory_order_relaxed);
  return result;
}
void AudioPlayer::render_offline(float* output, std::uint64_t frames) {
  if (impl_->mode!=AudioMode::Offline || !ready() || impl_->playback->direct) throw std::logic_error("float render requires offline mixer mode");
  impl_->process(output,frames);
}
void AudioPlayer::render_offline_pcm(std::int32_t* output, std::uint64_t frames) {
  if (impl_->mode!=AudioMode::Offline || !ready() || !impl_->playback->direct) throw std::logic_error("PCM render requires offline direct mode");
  impl_->process(output,frames);
}
#ifdef TERMWAVE_AUDIO_TESTS
void simulate_audio_disconnect(AudioPlayer& player) {
  auto& p=*player.impl_;
  if (p.mode!=AudioMode::NullDevice) throw std::logic_error("NullDevice required");
  if (p.device_ok) ma_device_stop(&p.device);
}
void fail_audio_initializations(AudioPlayer& player, int count) {
  if (player.impl_->mode!=AudioMode::NullDevice) throw std::logic_error("NullDevice required");
  player.impl_->fail_initializations=count;
}
void reject_audio_native_format(AudioPlayer& player, bool reject) {
  if (player.impl_->mode!=AudioMode::NullDevice) throw std::logic_error("NullDevice required");
  player.impl_->reject_native=reject;
}
void render_integer_pcm_for_test(AudioPlayer& player, unsigned bits, void* output, std::uint64_t frames) {
  auto& p=*player.impl_;
  if (p.mode!=AudioMode::Offline || !p.playback || !p.playback->direct || bits<unsigned(p.playback->current_info().bits) || (bits!=16 && bits!=24 && bits!=32)) throw std::logic_error("invalid direct PCM test format");
  p.playback->format=bits==16 ? ma_format_s16 : bits==24 ? ma_format_s24 : ma_format_s32;
  p.process(output,frames);
  p.playback->format=ma_format_s32;
}
#endif
}
