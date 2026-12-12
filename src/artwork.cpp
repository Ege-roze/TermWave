#include "termwave/artwork.hpp"
#define STBI_ONLY_JPEG
#define STBI_ONLY_PNG
#define STBI_ONLY_BMP
#define STBI_ONLY_GIF
#define STBI_MAX_DIMENSIONS 8192
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#include <algorithm>
#include <fstream>
namespace tw {
Artwork decode_artwork(std::span<const unsigned char> data) {
  Artwork result;
  if (data.empty() || data.size() > 20 * 1024 * 1024) return result;
    int width = 0, height = 0, components = 0;
    if (!stbi_info_from_memory(data.data(), static_cast<int>(data.size()), &width, &height, &components) || width < 1 || height < 1 || width > 8192 || height > 8192 || std::int64_t(width) * height > 40000000) return result;
    std::unique_ptr<unsigned char, decltype(&stbi_image_free)> decoded(
      stbi_load_from_memory(data.data(), static_cast<int>(data.size()), &width, &height, &components, 3), stbi_image_free);
    if (!decoded) return result;
    // Center-crop the artwork to a square, then sample small areas to avoid aliasing.
    int edge = std::min(width, height), x0 = (width - edge) / 2, y0 = (height - edge) / 2;
    auto sample = [&](int x, int y, int target) {
      unsigned r = 0, g = 0, b = 0, count = 0;
      int left = x0 + x * edge / target, right = x0 + std::max(x * edge / target + 1, (x+1) * edge / target);
      int top = y0 + y * edge / target, bottom = y0 + std::max(y * edge / target + 1, (y+1) * edge / target);
      for (int py = top; py < bottom; ++py) for (int px = left; px < right; ++px) {
        const auto i = (py * width + px) * 3; r += decoded.get()[i]; g += decoded.get()[i+1]; b += decoded.get()[i+2]; ++count;
      }
      return Pixel{static_cast<unsigned char>(r/count), static_cast<unsigned char>(g/count), static_cast<unsigned char>(b/count)};
    };
    auto image = std::make_shared<ArtworkImage>();
    image->edge = std::min(edge, 512);
    image->pixels.resize(image->edge * image->edge);
    for (int y = 0; y < image->edge; ++y) for (int x = 0; x < image->edge; ++x)
      image->pixels[y * image->edge + x] = sample(x, y, image->edge);
    result.image = std::move(image);
    double red = 0, green = 0, blue = 0, weight = 0;
    for (int y = 0; y < Artwork::height; ++y) for (int x = 0; x < Artwork::width; ++x) {
      const auto pixel = sample(x, y, Artwork::width);
      result.pixels[y * Artwork::width + x] = pixel;
      const auto maximum = std::max({pixel.r, pixel.g, pixel.b});
      const auto minimum = std::min({pixel.r, pixel.g, pixel.b});
      double w = (maximum - minimum) / 255.0;
      if (maximum > 60 && minimum < 220) { red += pixel.r*w; green += pixel.g*w; blue += pixel.b*w; weight += w; }
    }
    if (weight > 0.01) {
      double r = red/weight, g = green/weight, b = blue/weight;
      double gain = 230.0 / std::max({r, g, b, 1.0});
      result.accent = {static_cast<unsigned char>(std::clamp(r*gain, 45.0, 255.0)), static_cast<unsigned char>(std::clamp(g*gain, 45.0, 255.0)), static_cast<unsigned char>(std::clamp(b*gain, 45.0, 255.0))};
    }
    result.loaded = true; return result;
}
Artwork load_artwork_file(const fs::path& path) {
  std::error_code ec; auto bytes = fs::file_size(path, ec);
  if (ec || !bytes || bytes > 20 * 1024 * 1024) return {};
  std::ifstream file(path, std::ios::binary);
  std::vector<unsigned char> data(static_cast<std::size_t>(bytes));
  if (!file.read(reinterpret_cast<char*>(data.data()), static_cast<std::streamsize>(data.size()))) return {};
  return decode_artwork(data);
}
Artwork load_artwork(const fs::path& track) {
  std::vector<fs::path> candidates;
  for (const char* extension : {".png", ".jpg", ".jpeg"}) {
    auto path = track; path.replace_extension(extension); candidates.push_back(path);
  }
  for (const char* name : {"cover.png", "cover.jpg", "cover.jpeg", "folder.jpg", "folder.png", "front.jpg"}) candidates.push_back(track.parent_path() / name);
  for (const auto& path : candidates) {
    auto art = load_artwork_file(path);
    if (art.loaded) return art;
  }
  return {};
}
}
