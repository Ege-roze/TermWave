#include "../src/marquee.hpp"
#include <ftxui/dom/elements.hpp>
#include <ftxui/screen/screen.hpp>
#include <iostream>
#include <stdexcept>

using namespace ftxui;
using namespace std::chrono_literals;
void require(bool ok, const char* message) { if (!ok) throw std::runtime_error(message); }
std::string row(Screen& screen) {
  std::string out;
  for (int x=0; x<screen.dimx(); ++x) out += screen.PixelAt(x,0).character;
  return out;
}
int main() {
  try {
    tw::MarqueeState s;
    const auto origin=tw::MarqueeState::Clock::time_point{};
    auto draw=[&](const std::string& label, int width, int ms, bool paused=false) {
      auto screen=Screen::Create(Dimension::Fixed(width),Dimension::Fixed(1));
      Render(screen,hbox({text("> "),tw::marquee(label,s,paused,origin+std::chrono::milliseconds(ms))|flex}));
      return row(screen);
    };
    require(draw("ABCDEFGHIJKLMNO",8,0)=="> ABCDEF","initial crop and fixed marker");
    for(int ms=100;ms<=2000;ms+=100) draw("ABCDEFGHIJKLMNO",8,ms);
    require(draw("ABCDEFGHIJKLMNO",8,2100)=="> BCDEFG","scrolls to the left after dwell");
    for(int ms=2200;ms<=3700;ms+=100) draw("ABCDEFGHIJKLMNO",8,ms);
    require(draw("ABCDEFGHIJKLMNO",8,3800)=="> JKLMNO","shows complete trailing end");
    for(int ms=3900;ms<=4900;ms+=100) draw("ABCDEFGHIJKLMNO",8,ms);
    require(draw("ABCDEFGHIJKLMNO",8,5000)=="> ABCDEF","loops back after end dwell");
    require(draw("ABCDEFGHIJKLMNO",18,5100)=="> ABCDEFGHIJKLMNO ","fitting title stays whole");
    require(draw("Short",10,5200)=="> Short   ","short text has no animation");
    draw("ABCDEFGHIJKLMNO",8,5300);
    for(int ms=5400;ms<=7400;ms+=100) draw("ABCDEFGHIJKLMNO",8,ms);
    require(draw("ABCDEFGHIJKLMNO",8,7500,true)=="> ABCDEF","modal pauses at readable start");
    require(draw("ABCDEFGHIJKLMNO",8,9000)=="> ABCDEF","offscreen rows restart when exposed");
    draw("AB界DEFG",7,9100);
    for(int ms=9200;ms<=11400;ms+=100) draw("AB界DEFG",7,ms);
    require(draw("AB界DEFG",7,11500)==">  DEFG","left half of wide glyph is blanked safely");
    require(draw("AB界D",5,11600)=="> AB ","right half of wide glyph is blanked safely");
    require(draw("e\xcc\x81 İstanbul",16,11700).find("e\xcc\x81")!=std::string::npos,"combining glyph is preserved");
    std::cout<<"PASS: marquee dwell/direction/end/loop, marker, fitting text, resize, pause, offscreen restart, Unicode cells.\n";
  } catch(const std::exception& e) { std::cerr<<e.what()<<'\n';return 1; }
}
