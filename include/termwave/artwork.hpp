#pragma once
#include "termwave/core.hpp"
#include <span>
#include <memory>
namespace tw {
struct Pixel { unsigned char r, g, b; };
struct ArtworkImage {
  int edge = 0;
  std::vector<Pixel> pixels;
};
struct Artwork {
  static constexpr int width = 32, height = 32;
  std::array<Pixel, width * height> pixels{};
  // Shared immutable pixels survive bundle copies and identify the render cache.
  std::shared_ptr<const ArtworkImage> image;
  Pixel accent{77, 219, 199};
  bool loaded = false;
};
Artwork load_artwork(const fs::path& track);
Artwork decode_artwork(std::span<const unsigned char> data);
Artwork load_artwork_file(const fs::path& path);
}
