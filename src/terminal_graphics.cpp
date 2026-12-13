#include "termwave/terminal_graphics.hpp"
#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <numeric>
namespace tw {
namespace {
bool parameters(std::string_view input, std::vector<int>& out) {
  if (input.empty() || input.size() > 128) return false;
  while (!input.empty()) {
    auto end = input.find(';');
    auto part = input.substr(0, end);
    int value = 0;
    const auto parsed = std::from_chars(part.data(), part.data() + part.size(), value);
    if (part.empty() || parsed.ec != std::errc{} || parsed.ptr != part.data() + part.size() || value < 0 || value > 65535) return false;
    out.push_back(value);
    if (end == std::string_view::npos) return true;
    input.remove_prefix(end + 1);
  }
  return false;
}
struct Bin { unsigned count = 0, r = 0, g = 0, b = 0; };
int channel(int key, int c) { return (key >> (10 - c * 5)) & 31; }
struct Bucket { int begin, end, axis = 0; double score = 0; };
void measure(Bucket& bucket, const std::vector<int>& keys, const std::vector<Bin>& bins) {
  int low[3] = {31,31,31}, high[3] = {0,0,0}; unsigned count = 0;
  for (int i = bucket.begin; i < bucket.end; ++i) {
    int key = keys[i]; count += bins[key].count;
    for (int c = 0; c < 3; ++c) { low[c] = std::min(low[c], channel(key,c)); high[c] = std::max(high[c], channel(key,c)); }
  }
  bucket.axis = 0;
  for (int c = 1; c < 3; ++c) if (high[c]-low[c] > high[bucket.axis]-low[bucket.axis]) bucket.axis = c;
  bucket.score = double(count) * std::pow(high[bucket.axis]-low[bucket.axis], 2);
}
}
std::string TerminalGraphics::queries(int columns, int rows, Clock::time_point now) {
  if (!queried_ || columns != columns_ || rows != rows_) {
    const bool initial = !queried_;
    queried_ = true;
    retries_ = 2;
    retry_after_ = now + std::chrono::milliseconds(400);
    columns_ = columns; rows_ = rows;
    // Font zoom also changes the character grid. Await fresh cell dimensions
    // instead of drawing one oversized frame over the rest of the interface.
    cell_width_ = cell_height_ = 0;
    return initial ? "\x1b[c\x1b[16t\x1b[?2026$p" : "\x1b[16t";
  }
  // A busy terminal can drop one of the initial replies, particularly on
  // restore. Only repeat missing requests and stop on explicit legacy DA1.
  if (retries_ && now >= retry_after_ && !available() && (!capabilities_received_ || sixel_)) {
    --retries_;
    retry_after_ = now + std::chrono::seconds(1);
    std::string request;
    if (!capabilities_received_) request += "\x1b[c";
    if (!cell_width_ || !cell_height_) request += "\x1b[16t";
    return request;
  }
  return {};
}
bool TerminalGraphics::consume(std::string_view response) {
  std::vector<int> values;
  if (response.starts_with("\x1b[?2026;") && response.ends_with("$y")) {
    if (parameters(response.substr(3, response.size()-5), values) && values.size() == 2)
      synchronized_output_ = values[1] == 1 || values[1] == 2;
    return true;
  }
  if (response.starts_with("\x1b[?") && response.ends_with('c')) {
    if (parameters(response.substr(3, response.size()-4), values)) {
      capabilities_received_ = true;
      sixel_ = values.size() > 1 && values[0] >= 60 && std::find(values.begin()+1, values.end(), 4) != values.end();
    }
    return true;
  }
  if (response.starts_with("\x1b[6;") && response.ends_with('t')) {
    if (parameters(response.substr(2, response.size()-3), values) && values.size() == 3 && values[1] >= 1 && values[1] <= 128 && values[2] >= 1 && values[2] <= 128) {
      cell_height_ = values[1]; cell_width_ = values[2];
    }
    return true;
  }
  return false;
}
GraphicsFrame TerminalGraphics::update(const Artwork* art, GraphicsRect box, bool reset) {
  GraphicsFrame frame;
  const bool visible = art && art->loaded && art->image && available() &&
    box.x >= 0 && box.y >= 0 && box.columns > 0 && box.rows > 0 &&
    box.columns <= 4096 && box.rows <= 4096 &&
    box.x + box.columns < columns_ && box.y + box.rows <= rows_;
  if (visible) frame.preserve = box;
  if (!reset && visible && displayed_box_ == frame.preserve && displayed_image_ == art->image &&
      displayed_cell_width_ == cell_width_ && displayed_cell_height_ == cell_height_) return frame;

  const auto erase = [&](GraphicsRect area) {
    // ECH erases terminal image cells as well as text. Reset rendition first
    // so an inverted menu selection cannot color the cleared area.
    const int right = std::min(columns_, area.x + area.columns);
    const int bottom = std::min(rows_, area.y + area.rows);
    if (area.x >= right || area.y >= bottom) return;
    frame.before_text += "\x1b" "7\x1b[0m";
    for (int row = area.y; row < bottom; ++row)
      frame.before_text += "\x1b[" + std::to_string(row+1) + ";" + std::to_string(area.x+1) + "H\x1b[" + std::to_string(right-area.x) + "X";
    frame.before_text += "\x1b" "8";
  };
  if (displayed_box_) erase(*displayed_box_);
  if (visible) {
    if (displayed_box_ != frame.preserve) erase(box);
    frame.after_text = paint(*art, box.x, box.y, box.columns, box.rows);
  }
  displayed_box_ = frame.preserve;
  displayed_image_ = visible ? art->image : nullptr;
  displayed_cell_width_ = cell_width_; displayed_cell_height_ = cell_height_;
  return frame;
}
std::string TerminalGraphics::paint(const Artwork& art, int x, int y, int columns, int rows) {
  if (!available() || !art.loaded || !art.image || x < 0 || y < 0 || columns < 1 || rows < 1 || columns > 4096 || rows > 4096) return {};
  const int edge = std::min({512, columns * cell_width_, rows * cell_height_});
  if (cached_image_ != art.image || cached_edge_ != edge) {
    encoded_ = encode_sixel(*art.image, edge);
    cached_image_ = art.image; cached_edge_ = edge;
  }
  if (encoded_.empty()) return {};
  const int left = x + (columns - (edge + cell_width_ - 1) / cell_width_) / 2;
  const int top = y + (rows - (edge + cell_height_ - 1) / cell_height_) / 2;
  // FTXUI owns the text cursor. Restore it after painting at the reflected box.
  return "\x1b" "7\x1b[" + std::to_string(top+1) + ";" + std::to_string(left+1) + "H" + encoded_ + "\x1b" "8";
}
std::string encode_sixel(const ArtworkImage& image, int edge) {
  if (edge < 1 || edge > 512 || image.edge < 1 || image.edge > 512 || image.pixels.size() != std::size_t(image.edge * image.edge)) return {};
  std::vector<Bin> bins(32768);
  std::vector<int> indexed(edge * edge);
  // Bilinear sampling retains fine detail without repeatedly resizing the
  // 32-pixel fallback. A weighted median-cut palette keeps 256 useful colors.
  for (int y = 0; y < edge; ++y) for (int x = 0; x < edge; ++x) {
    const double sx = std::clamp((x+.5)*image.edge/edge-.5, 0.0, double(image.edge-1));
    const double sy = std::clamp((y+.5)*image.edge/edge-.5, 0.0, double(image.edge-1));
    const int ix = int(sx), iy = int(sy);
    const double fx = sx-ix, fy = sy-iy;
    double r=0, g=0, b=0;
    for (int dy=0; dy<2; ++dy) for (int dx=0; dx<2; ++dx) {
      const auto p = image.pixels[std::min(iy+dy,image.edge-1)*image.edge + std::min(ix+dx,image.edge-1)];
      const double w = (dx ? fx : 1-fx) * (dy ? fy : 1-fy);
      r += p.r*w; g += p.g*w; b += p.b*w;
    }
    const int ir=int(r+.5), ig=int(g+.5), ib=int(b+.5), key=((ir>>3)<<10)|((ig>>3)<<5)|(ib>>3);
    indexed[y*edge+x]=key;
    auto& bin=bins[key]; ++bin.count; bin.r+=ir; bin.g+=ig; bin.b+=ib;
  }
  std::vector<int> keys;
  for (int key=0; key<32768; ++key) if (bins[key].count) keys.push_back(key);
  std::vector<Bucket> buckets{{0,int(keys.size())}}; measure(buckets[0],keys,bins);
  while (buckets.size() < 256) {
    auto it=std::max_element(buckets.begin(),buckets.end(),[](const auto& a,const auto& b){return a.score<b.score;});
    if (it->score == 0) break;
    const int axis=it->axis;
    std::sort(keys.begin()+it->begin,keys.begin()+it->end,[axis](int a,int b){return channel(a,axis)<channel(b,axis);});
    unsigned total=0, sum=0;
    for (int i=it->begin; i<it->end; ++i) total+=bins[keys[i]].count;
    int split=it->begin;
    do {sum+=bins[keys[split++]].count;} while (split<it->end-1 && sum<total/2);
    Bucket right{split,it->end}; it->end=split;
    measure(*it,keys,bins); measure(right,keys,bins); buckets.push_back(right);
  }
  std::vector<Pixel> palette;
  std::vector<unsigned char> lookup(32768);
  for (const auto& bucket:buckets) {
    unsigned r=0,g=0,b=0,count=0;
    for (int i=bucket.begin; i<bucket.end; ++i) {
      const auto& bin=bins[keys[i]]; r+=bin.r; g+=bin.g; b+=bin.b; count+=bin.count;
      lookup[keys[i]]=static_cast<unsigned char>(palette.size());
    }
    palette.push_back({static_cast<unsigned char>(r/count),static_cast<unsigned char>(g/count),static_cast<unsigned char>(b/count)});
  }
  std::string out="\x1bP0;1q\"1;1;"+std::to_string(edge)+";"+std::to_string(edge);
  for (std::size_t c=0; c<palette.size(); ++c) {
    const auto p=palette[c];
    out+="#"+std::to_string(c)+";2;"+std::to_string((p.r*100+127)/255)+";"+std::to_string((p.g*100+127)/255)+";"+std::to_string((p.b*100+127)/255);
  }
  std::vector<unsigned char> masks(palette.size()*edge);
  for (int y=0; y<edge; y+=6) {
    std::fill(masks.begin(),masks.end(),0);
    std::vector<int> ends(palette.size(),0);
    for (int dy=0; dy<6 && y+dy<edge; ++dy) for (int x=0; x<edge; ++x) {
      const auto c=lookup[indexed[(y+dy)*edge+x]];
      masks[c*edge+x]|=1<<dy; ends[c]=std::max(ends[c],x+1);
    }
    bool first=true;
    for (std::size_t c=0; c<palette.size(); ++c) {
      if (!ends[c]) continue;
      if (!first) out+='$'; first=false;
      out+="#"+std::to_string(c);
      for (int x=0; x<ends[c];) {
        const auto value=masks[c*edge+x]; int end=x+1;
        while (end<ends[c] && masks[c*edge+end]==value) ++end;
        if (end-x>3) out+="!"+std::to_string(end-x)+char(63+value);
        else out.append(end-x,char(63+value));
        x=end;
      }
    }
    if (y+6<edge) out+='-';
  }
  out+="\x1b\\";
  return out;
}
}
