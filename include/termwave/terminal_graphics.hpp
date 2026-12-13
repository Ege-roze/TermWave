#pragma once
#include "termwave/artwork.hpp"
#include <optional>
#include <string_view>
namespace tw {
struct GraphicsRect {
  int x, y, columns, rows;
  bool operator==(const GraphicsRect&) const = default;
};
struct GraphicsFrame {
  std::string before_text, after_text;
  std::optional<GraphicsRect> preserve;
};
// DA1 + XTWINOPS detection. No graphics are sent without affirmative support
// and actual character-cell dimensions; legacy terminals keep the block view.
class TerminalGraphics {
 public:
  using Clock = std::chrono::steady_clock;
  std::string queries(int columns, int rows, Clock::time_point now = Clock::now());
  bool consume(std::string_view response);
  bool available() const { return sixel_ && cell_width_ > 0 && cell_height_ > 0; }
  bool synchronized_output() const { return synchronized_output_; }
  // A null artwork hides and erases the previous image. Unchanged images stay
  // in the terminal; their blank text rectangle must not be overwritten.
  GraphicsFrame update(const Artwork* art, GraphicsRect box, bool reset = false);
  std::string paint(const Artwork& art, int x, int y, int columns, int rows);
 private:
  bool queried_ = false, sixel_ = false, synchronized_output_ = false;
  bool capabilities_received_ = false;
  int retries_ = 0;
  Clock::time_point retry_after_{};
  int columns_ = 0, rows_ = 0, cell_width_ = 0, cell_height_ = 0;
  std::optional<GraphicsRect> displayed_box_;
  std::shared_ptr<const ArtworkImage> displayed_image_;
  int displayed_cell_width_ = 0, displayed_cell_height_ = 0;
  int cached_edge_ = 0;
  std::shared_ptr<const ArtworkImage> cached_image_;
  std::string encoded_;
};
std::string encode_sixel(const ArtworkImage& image, int edge);
}
