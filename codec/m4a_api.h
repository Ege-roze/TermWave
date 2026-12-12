#pragma once
#include <stdint.h>
#if defined(_WIN32) && defined(TW_CODEC_BUILD)
#define TW_CODEC_EXPORT __declspec(dllexport)
#elif defined(_WIN32)
#define TW_CODEC_EXPORT
#else
#define TW_CODEC_EXPORT __attribute__((visibility("default")))
#endif
#ifdef __cplusplus
extern "C" {
#endif
TW_CODEC_EXPORT int tw_m4a_version(void);
TW_CODEC_EXPORT void* tw_m4a_open(const char* utf8_path);
typedef int64_t (*tw_m4a_read_bytes)(void*, void*, uint64_t);
typedef int64_t (*tw_m4a_seek_bytes)(void*, int64_t, int);
TW_CODEC_EXPORT void* tw_m4a_open_io(void* user, tw_m4a_read_bytes read, tw_m4a_seek_bytes seek);
TW_CODEC_EXPORT void tw_m4a_close(void* decoder);
TW_CODEC_EXPORT int tw_m4a_info(void* decoder, uint32_t* channels, uint32_t* rate, uint64_t* length);
/* Interleaved float PCM; returns frames read, zero at EOF, negative on error. */
TW_CODEC_EXPORT int64_t tw_m4a_read(void* decoder, float* output, uint64_t frames);
/* ALAC only: signed 32-bit PCM, left-aligned, preserving every source bit. */
TW_CODEC_EXPORT int64_t tw_m4a_read_s32(void* decoder, int32_t* output, uint64_t frames);
TW_CODEC_EXPORT int tw_m4a_seek(void* decoder, uint64_t frame);
#ifdef __cplusplus
}
#endif
