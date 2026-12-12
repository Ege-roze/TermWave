#include <type_traits>
// TermWave's replaceable FFmpeg bridge. No external programs or network I/O.
#include "m4a_api.h"
extern "C" {
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libavutil/samplefmt.h>
#include <libavutil/mathematics.h>
}
#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <limits>
#include <memory>
#include <mutex>
namespace {
struct Decoder {
  std::ifstream file;
  void* callback_user = nullptr;
  tw_m4a_read_bytes callback_read = nullptr;
  tw_m4a_seek_bytes callback_seek = nullptr;
  int64_t bytes = 0;
  AVIOContext* io = nullptr;
  AVFormatContext* format = nullptr;
  AVCodecContext* codec = nullptr;
  AVPacket* packet = nullptr;
  AVFrame* frame = nullptr;
  int stream = -1, offset = 0;
  uint32_t channels = 0, rate = 0;
  uint64_t length = 0, cursor = 0;
  int64_t discard_before = 0, start_time = 0;
  bool draining = false;
  int64_t first_packet_time = AV_NOPTS_VALUE;
  ~Decoder() {
    av_frame_free(&frame); av_packet_free(&packet); avcodec_free_context(&codec);
    avformat_close_input(&format);
    if (io) { av_freep(&io->buffer); avio_context_free(&io); }
  }
  static int read_bytes(void* opaque, uint8_t* buffer, int count) {
    auto& d = *static_cast<Decoder*>(opaque);
    if (d.callback_read) {
      auto n = d.callback_read(d.callback_user, buffer, uint64_t(count));
      return n > 0 ? int(n) : n == 0 ? AVERROR_EOF : AVERROR(EIO);
    }
    d.file.read(reinterpret_cast<char*>(buffer), count);
    auto read = d.file.gcount();
    return read > 0 ? int(read) : d.file.bad() ? AVERROR(EIO) : AVERROR_EOF;
  }
  static int64_t seek_bytes(void* opaque, int64_t offset, int whence) {
    auto& d = *static_cast<Decoder*>(opaque);
    if (whence == AVSEEK_SIZE) return d.bytes;
    whence &= ~AVSEEK_FORCE;
    if (whence != SEEK_SET && whence != SEEK_CUR && whence != SEEK_END) return AVERROR(EINVAL);
    if (d.callback_seek) return d.callback_seek(d.callback_user, offset, whence);
    d.file.clear();
    d.file.seekg(offset, whence == SEEK_SET ? std::ios::beg : whence == SEEK_CUR ? std::ios::cur : std::ios::end);
    return d.file ? int64_t(d.file.tellg()) : AVERROR(EIO);
  }
  bool open(const char* path) {
    file.open(std::filesystem::u8path(path), std::ios::binary);
    if (!file) return false;
    file.seekg(0, std::ios::end); bytes = file.tellg(); file.seekg(0);
    return init();
  }
  bool init() {
    static std::once_flag log_once;
    std::call_once(log_once, [] { av_log_set_level(AV_LOG_QUIET); });
    if (bytes < 8) return false;
    auto* buffer = static_cast<uint8_t*>(av_malloc(32768));
    if (!buffer) return false;
    io = avio_alloc_context(buffer, 32768, 0, this, read_bytes, nullptr, seek_bytes);
    if (!io) { av_free(buffer); return false; }
    format = avformat_alloc_context();
    if (!format) return false;
    format->pb = io; format->flags |= AVFMT_FLAG_CUSTOM_IO;
    // Bound probing; only the local MOV/MP4 demuxer and ALAC/AAC decoders are built.
    format->probesize = 1024 * 1024; format->max_analyze_duration = 5 * AV_TIME_BASE;
    if (avformat_open_input(&format, nullptr, av_find_input_format("mov"), nullptr) < 0) return false;
    if (avformat_find_stream_info(format, nullptr) < 0) return false;
    for (unsigned i = 0; i < format->nb_streams; ++i) {
      const auto* p = format->streams[i]->codecpar;
      if (p->codec_type == AVMEDIA_TYPE_AUDIO && (p->codec_id == AV_CODEC_ID_ALAC || p->codec_id == AV_CODEC_ID_AAC)) { stream = int(i); break; }
    }
    if (stream < 0) return false;
    auto* st = format->streams[stream];
    codec = avcodec_alloc_context3(avcodec_find_decoder(st->codecpar->codec_id));
    if (!codec || avcodec_parameters_to_context(codec, st->codecpar) < 0) return false;
    codec->thread_count = 1;
    if (avcodec_open2(codec, nullptr, nullptr) < 0) return false;
    channels = codec->ch_layout.nb_channels; rate = codec->sample_rate;
    if (channels < 1 || channels > 2 || rate < 8000 || rate > 384000) return false;
    if (st->duration == AV_NOPTS_VALUE || st->duration <= 0) return false;
    length = av_rescale_q(st->duration, st->time_base, AVRational{1, int(rate)});
    start_time = st->start_time == AV_NOPTS_VALUE ? 0 : st->start_time;
    packet = av_packet_alloc(); frame = av_frame_alloc();
    return packet && frame && length > 0 && next_frame() == 0;
  }
  int next_frame() {
    for (int attempts = 0; attempts < 10000; ++attempts) {
      av_frame_unref(frame);
      int result = avcodec_receive_frame(codec, frame);
      if (result == 0) {
        if (frame->ch_layout.nb_channels != int(channels) || frame->sample_rate != int(rate)) return AVERROR_INVALIDDATA;
        auto sample = av_get_packed_sample_fmt(static_cast<AVSampleFormat>(frame->format));
        if (sample != AV_SAMPLE_FMT_S16 && sample != AV_SAMPLE_FMT_S32 && sample != AV_SAMPLE_FMT_FLT) return AVERROR_INVALIDDATA;
        int64_t begin = frame->best_effort_timestamp == AV_NOPTS_VALUE ? int64_t(cursor) :
          av_rescale_q(frame->best_effort_timestamp - start_time, format->streams[stream]->time_base, AVRational{1, int(rate)});
        offset = int(std::clamp(discard_before - begin, int64_t(0), int64_t(frame->nb_samples)));
        if (offset == frame->nb_samples) continue;
        discard_before = -1; return 0;
      }
      if (result != AVERROR(EAGAIN)) return result;
      if (draining) return AVERROR_EOF;
      do {
        av_packet_unref(packet);
        result = av_read_frame(format, packet);
      } while (result >= 0 && packet->stream_index != stream);
      if (result < 0) {
        if (result != AVERROR_EOF) return result;
        draining = true; result = avcodec_send_packet(codec, nullptr);
      } else {
        if (first_packet_time == AV_NOPTS_VALUE) first_packet_time = packet->pts;
        if (av_packet_get_side_data(packet, AV_PKT_DATA_ENCRYPTION_INFO, nullptr)) return AVERROR_INVALIDDATA;
        result = avcodec_send_packet(codec, packet);
      }
      av_packet_unref(packet);
      if (result < 0 && result != AVERROR_EOF) return result;
    }
    return AVERROR_INVALIDDATA;
  }
  template<class Sample> int64_t read(Sample* out, uint64_t requested) {
    if constexpr (std::is_same_v<Sample, int32_t>) if (codec->codec_id != AV_CODEC_ID_ALAC) return -1;
    uint64_t done = 0;
    requested = std::min(requested, length - std::min(cursor, length));
    while (done < requested) {
      if (offset >= frame->nb_samples) {
        int result = next_frame();
        if (result == AVERROR_EOF) break;
        if (result < 0) return -1;
      }
      auto count = std::min<uint64_t>(requested - done, frame->nb_samples - offset);
      bool planar = av_sample_fmt_is_planar(static_cast<AVSampleFormat>(frame->format));
      auto sample = av_get_packed_sample_fmt(static_cast<AVSampleFormat>(frame->format));
      for (uint64_t i = 0; i < count; ++i) for (uint32_t c = 0; c < channels; ++c) {
        const auto* source = frame->extended_data[planar ? c : 0];
        auto index = planar ? offset + i : (offset + i) * channels + c;
        if constexpr (std::is_same_v<Sample, int32_t>) {
          if (sample == AV_SAMPLE_FMT_S16) out[(done+i)*channels+c] = int32_t(reinterpret_cast<const int16_t*>(source)[index]) * 65536;
          else if (sample == AV_SAMPLE_FMT_S32) out[(done+i)*channels+c] = reinterpret_cast<const int32_t*>(source)[index];
          else return -1;
        } else {
          float value;
          if (sample == AV_SAMPLE_FMT_FLT) value = reinterpret_cast<const float*>(source)[index];
          else if (sample == AV_SAMPLE_FMT_S16) value = reinterpret_cast<const int16_t*>(source)[index] / 32768.f;
          else value = float(reinterpret_cast<const int32_t*>(source)[index] / 2147483648.0);
          out[(done + i) * channels + c] = std::isfinite(value) ? value : 0.f;
        }
      }
      done += count; offset += int(count); cursor += count;
    }
    return int64_t(done);
  }
  bool seek(uint64_t target) {
    if (target > length) return false;
    const int64_t preroll = codec->codec_id == AV_CODEC_ID_AAC ? rate / 4 : 0;
    auto stamp = av_rescale_q((int64_t(target) - preroll), AVRational{1, int(rate)}, format->streams[stream]->time_base) + start_time;
    if (first_packet_time != AV_NOPTS_VALUE) stamp = std::max(stamp, first_packet_time);
    if (avformat_seek_file(format, stream, INT64_MIN, stamp, stamp, AVSEEK_FLAG_BACKWARD) < 0) return false;
    // AAC keeps noise/overlap state beyond flush_buffers; reopening also resets it
    // so restart begins with the same priming as a fresh file open.
    if (codec->codec_id == AV_CODEC_ID_AAC) {
      auto* fresh = avcodec_alloc_context3(avcodec_find_decoder(AV_CODEC_ID_AAC));
      if (!fresh) return false;
      if (avcodec_parameters_to_context(fresh, format->streams[stream]->codecpar) < 0) { avcodec_free_context(&fresh); return false; }
      fresh->thread_count = 1;
      if (avcodec_open2(fresh, nullptr, nullptr) < 0) { avcodec_free_context(&fresh); return false; }
      avcodec_free_context(&codec); codec = fresh;
    } else avcodec_flush_buffers(codec);
    av_packet_unref(packet); av_frame_unref(frame);
    offset = 0; cursor = target; discard_before = int64_t(target); draining = false;
    return true;
  }
};
}
extern "C" {
int tw_m4a_version() { return 3; }
void* tw_m4a_open(const char* path) {
  try { auto d = std::make_unique<Decoder>(); if (!path || !d->open(path)) return nullptr; return d.release(); }
  catch (...) { return nullptr; }
}
void* tw_m4a_open_io(void* user, tw_m4a_read_bytes read, tw_m4a_seek_bytes seek) {
  try {
    if (!read || !seek) return nullptr;
    auto d = std::make_unique<Decoder>();
    d->callback_user = user; d->callback_read = read; d->callback_seek = seek;
    d->bytes = seek(user, 0, SEEK_END);
    if (d->bytes < 8 || seek(user, 0, SEEK_SET) != 0 || !d->init()) return nullptr;
    return d.release();
  } catch (...) { return nullptr; }
}
void tw_m4a_close(void* d) { delete static_cast<Decoder*>(d); }
int tw_m4a_info(void* data, uint32_t* channels, uint32_t* rate, uint64_t* length) {
  if (!data || !channels || !rate || !length) return -1;
  auto& d = *static_cast<Decoder*>(data); *channels = d.channels; *rate = d.rate; *length = d.length; return 0;
}
int64_t tw_m4a_read(void* d, float* out, uint64_t frames) {
  try { return d && out ? static_cast<Decoder*>(d)->read(out, frames) : -1; } catch (...) { return -1; }
}
int64_t tw_m4a_read_s32(void* d, int32_t* out, uint64_t frames) {
  try { return d && out ? static_cast<Decoder*>(d)->read(out, frames) : -1; } catch (...) { return -1; }
}
int tw_m4a_seek(void* d, uint64_t target) {
  try { return d && static_cast<Decoder*>(d)->seek(target) ? 0 : -1; } catch (...) { return -1; }
}
}
