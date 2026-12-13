#include "resources.hpp"
#include "storage.hpp"
#include "stb_image.h"
#include <windows.h>
#include <shlobj.h>
#include <bcrypt.h>
#include <array>
#include <fstream>
#include <mutex>
#include <stdexcept>

namespace tw::bundle {
namespace {
struct Asset {
  const char* name;
  int id, size;
  const char* digest;
};
#include "assets.inc"

fs::path base_dir() {
  PWSTR directory = nullptr;
  if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData, KF_FLAG_CREATE, nullptr, &directory)))
    throw std::runtime_error("Yerel uygulama klasoru acilamadi.");
  const fs::path root(directory);
  CoTaskMemFree(directory);
  return root / "TermWave" / "Runtime" / release;
}

struct Hash {
  BCRYPT_ALG_HANDLE provider = nullptr;
  BCRYPT_HASH_HANDLE hash = nullptr;
  ~Hash() {
    if (hash) BCryptDestroyHash(hash);
    if (provider) BCryptCloseAlgorithmProvider(provider, 0);
  }
  bool begin() {
    return BCryptOpenAlgorithmProvider(&provider, BCRYPT_SHA256_ALGORITHM, nullptr, 0) >= 0 &&
           BCryptCreateHash(provider, &hash, nullptr, 0, nullptr, 0, 0) >= 0;
  }
  bool add(unsigned char* bytes, ULONG count) { return BCryptHashData(hash, bytes, count, 0) >= 0; }
  bool matches(const char* digest) {
    std::array<unsigned char,32> value{};
    if (BCryptFinishHash(hash, value.data(), static_cast<ULONG>(value.size()), 0) < 0) return false;
    constexpr char hex[] = "0123456789abcdef";
    for (auto byte : value)
      if (*digest++ != hex[byte >> 4] || *digest++ != hex[byte & 15]) return false;
    return true;
  }
};
bool valid(const Asset& asset, const fs::path& file) {
  std::error_code ec;
  if (!fs::is_regular_file(file,ec) || fs::file_size(file,ec) != static_cast<std::uintmax_t>(asset.size)) return false;
  std::ifstream stream(file,std::ios::binary);
  Hash hash;
  if (!stream || !hash.begin()) return false;
  std::array<unsigned char,65536> buf;
  int left = asset.size;
  while (left > 0) {
    const auto want = std::min(left, static_cast<int>(buf.size()));
    if (!stream.read(reinterpret_cast<char*>(buf.data()),want) || !hash.add(buf.data(), want)) return false;
    left -= want;
  }
  return hash.matches(asset.digest);
}
fs::path extract(const Asset& asset) {
  static const fs::path root = base_dir();
  static std::mutex lock;
  const std::lock_guard guard(lock);
  const auto dest = root / from_utf8(asset.name);
  if (valid(asset, dest)) return dest;
  HMODULE module = GetModuleHandleW(nullptr);
  HRSRC entry = FindResourceW(module, MAKEINTRESOURCEW(asset.id), RT_RCDATA);
  auto handle = entry ? LoadResource(module, entry) : nullptr;
  auto data = handle ? static_cast<const char*>(LockResource(handle)) : nullptr;
  if (!data) throw std::runtime_error("Paket icerigi okunamadi.");
  std::vector<unsigned char> unpacked(asset.size);
  Hash hash;
  if (stbi_zlib_decode_buffer(reinterpret_cast<char*>(unpacked.data()),asset.size,data,
                              static_cast<int>(SizeofResource(module,entry))) != asset.size ||
      !hash.begin() || !hash.add(unpacked.data(), asset.size) || !hash.matches(asset.digest))
    throw std::runtime_error("Paket dosyasi dogrulanamadi.");
  std::string error;
  if (!atomic_bytes(dest,unpacked,error) && !valid(asset,dest)) throw std::runtime_error(error);
  return dest;
}
}
fs::path path(std::string_view name) {
  for (const auto& asset : assets) if (name == asset.name) return extract(asset);
  throw std::runtime_error("Paket dosyasi bulunamadi.");
}
fs::path unpack() {
  for (const auto& asset : assets) extract(asset);
  return base_dir();
}
}
