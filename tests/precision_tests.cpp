#include "termwave/audio.hpp"
#include <algorithm>
#include <cstring>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <thread>
#include <tuple>
#include <cmath>
namespace tw {
void fail_audio_initializations(AudioPlayer&, int);
void reject_audio_native_format(AudioPlayer&, bool);
void simulate_audio_disconnect(AudioPlayer&);
void render_integer_pcm_for_test(AudioPlayer&, unsigned, void*, std::uint64_t);
}
namespace {
int checks=0;
void require(bool value,const char* label) { ++checks; if (!value) throw std::runtime_error(label); }
std::vector<unsigned char> bytes(const tw::fs::path& path) { std::ifstream f(path,std::ios::binary); return {(std::istreambuf_iterator<char>(f)),{}}; }
void tick() { std::this_thread::sleep_for(std::chrono::milliseconds(30)); }
void run() {
  const auto root=tw::from_utf8(TERMWAVE_FIXTURES_DIR);
  for (auto [bits,rate,channels] : {std::tuple{16,44100,2}, {24,96000,2}, {32,48000,1}}) {
    const auto name="precision"+std::to_string(bits)+"_"+std::to_string(rate);
    auto reference=bytes(root/(name+".s32"));
    const auto frames=reference.size()/4/channels;
    for (const auto* extension : {".wav",".flac",".m4a"}) {
      if (bits==32 && std::string(extension)!=".wav") continue;
      tw::AudioPlayer audio(tw::AudioMode::Offline,{},tw::OutputPolicy::BitPerfect);
      audio.volume(0);
      const auto opened=audio.open(root/(name+extension));
      require(opened, audio.error().c_str());
      auto info=audio.stream_info();
      require(info.source_rate==unsigned(rate) && info.render_rate==unsigned(rate) && info.output_channels==unsigned(channels) && info.bit_perfect,"direct source format preserved");
      std::vector<std::int32_t> output(reference.size()/4+32,123456789);
      std::uint64_t done=0;
      while (done<frames) { auto count=std::min<std::uint64_t>(257,frames-done); audio.render_offline_pcm(output.data()+done*channels,count); done+=count; }
      require(std::memcmp(reference.data(),output.data(),reference.size())==0,"direct decoded PCM equals every reference bit, including 32-bit LSBs and full-scale samples");
      require(std::all_of(output.begin()+reference.size()/4,output.end(),[](auto x){return x==123456789;}),"native channel count does not overrun callback buffer");
      require(std::abs(audio.position()-double(frames)/rate)<1.0/rate,"direct position uses actual source frames");
      std::array<std::int32_t,64> tail; tail.fill(123);
      audio.render_offline_pcm(tail.data(),32);
      require(audio.ended() && std::all_of(tail.begin(),tail.begin()+32*channels,[](auto x){return x==0;}),"EOF silences output and reports completion");
      require(audio.toggle(),"restart direct EOF"); tick();
      audio.render_offline_pcm(output.data(),100);
      require(std::memcmp(reference.data(),output.data(),100*channels*4)==0,"direct restart returns to source sample zero");
      require(audio.seek(1000.0/rate),"direct seek accepted"); tick();
      audio.render_offline_pcm(output.data(),100);
      require(std::memcmp(reference.data()+1000*channels*4,output.data(),100*channels*4)==0,"direct seek retains exact samples");
      require(audio.toggle() && !audio.playing(),"direct pause");
      auto before=audio.position(); audio.render_offline_pcm(output.data(),100);
      require(audio.position()==before && output[0]==0,"paused direct path does not advance");
      // Exercise the same callback packing used for native exclusive s16/s24.
      for (unsigned container : {16u,24u,32u}) {
        if (container<unsigned(bits)) continue;
        tw::AudioPlayer packed(tw::AudioMode::Offline,{},tw::OutputPolicy::BitPerfect);
        require(packed.open(root/(name+extension)),"open packed direct path");
        std::vector<unsigned char> actual(frames*channels*container/8), expected;
        for (std::size_t i=0;i<reference.size();i+=4)
          expected.insert(expected.end(),reference.begin()+i+4-container/8,reference.begin()+i+4);
        tw::render_integer_pcm_for_test(packed,container,actual.data(),frames);
        require(actual==expected,"native PCM container only removes zero padding; no precision loss");
      }
    }
  }
  tw::AudioPlayer audio(tw::AudioMode::NullDevice);
  require(audio.open(root/"alac16.m4a"),"normal null playback");
  require(audio.stream_info().source_rate==44100 && audio.stream_info().render_rate==48000,"normal mode retains 48 kHz behavior");
  require(audio.configure_output("",false,tw::OutputPolicy::SourceRate),"change to source-rate mode while playing");
  require(audio.playing() && audio.stream_info().render_rate==44100 && !audio.stream_info().bit_perfect,"source-rate follows source without claiming bit-perfect");
  require(audio.toggle(),"pause source rate");
  auto before=audio.position();
  tw::reject_audio_native_format(audio,true);
  require(!audio.configure_output("",true,tw::OutputPolicy::BitPerfect),"reject negotiated native mismatch");
  require(audio.ready() && !audio.playing() && audio.output_policy()==tw::OutputPolicy::SourceRate && std::abs(audio.position()-before)<.001,"format rejection restores old mode and paused position");
  tw::reject_audio_native_format(audio,false);
  require(audio.configure_output("",false,tw::OutputPolicy::BitPerfect),"direct mode enforces exclusive");
  require(audio.exclusive() && audio.stream_info().bit_perfect && audio.stream_info().output_bits>=16 && audio.stream_info().output_rate==44100 && !audio.playing(),"exclusive exact format active; no paused auto-play");
  require(!audio.open(root/"aac.m4a") && !audio.open(root/"tone.mp3") && !audio.open(root/"float.wav"),"lossy and float files cannot get a bit-perfect claim");
  require(audio.stream_info().bit_perfect && audio.stream_info().source_rate==44100,"unsupported next track retains current file");
  require(audio.open(root/"alac24.m4a"),"next direct track changes output sample rate");
  require(audio.stream_info().render_rate==96000 && audio.stream_info().output_rate==96000 && audio.stream_info().output_bits>=24,"96 kHz 24-bit exact output requested");
  tw::fail_audio_initializations(audio,1);
  require(!audio.configure_output("",false,tw::OutputPolicy::Standard) && audio.output_policy()==tw::OutputPolicy::BitPerfect && audio.playing(),"failed mode switch rolls back direct playback");
  tw::simulate_audio_disconnect(audio);
  require(audio.poll_output().has_value() && !audio.playing(),"direct device loss pauses");
  before=audio.position();
  require(audio.configure_output("",true) && !audio.playing() && audio.position()==before,"direct reconnect preserves position and waits for play");
  require(audio.configure_output("",false,tw::OutputPolicy::Standard) && !audio.exclusive() && audio.stream_info().render_rate==48000 && !audio.playing(),"return to normal output while paused");
}
}
int main() {
  try { run(); std::cout<<"PASS: "<<checks<<" PCM precision, rate negotiation and lifecycle checks.\n"; }
  catch (const std::exception& e) { std::cerr<<"FAIL: "<<e.what()<<'\n'; return 1; }
}
