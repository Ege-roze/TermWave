#include "termwave/audio.hpp"
#include "termwave/m4a_backend.hpp"
#include "miniaudio.h"
#include <algorithm>
#include <cstring>
#include <cmath>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <thread>
namespace {
int checks=0;
void require(bool ok, const char* label) { ++checks; if(!ok) throw std::runtime_error(label); }
std::vector<char> bytes(const tw::fs::path& p) { std::ifstream f(p,std::ios::binary); return {std::istreambuf_iterator<char>(f),{}}; }
void run() {
  const auto fixtures=tw::from_utf8(TERMWAVE_FIXTURES_DIR);
  for (auto policy : {tw::OutputPolicy::Standard,tw::OutputPolicy::SourceRate,tw::OutputPolicy::BitPerfect}) {
    const bool direct=policy==tw::OutputPolicy::BitPerfect;
    tw::AudioPlayer player(tw::AudioMode::Offline,{},policy), reference(tw::AudioMode::Offline,{},policy);
    require(player.open(fixtures/"gap-a.wav") && reference.open(fixtures/"gap-joined.wav"),"open independent concatenation reference");
    require(player.prepare_next(fixtures/"gap-b.flac"),"WAV to FLAC compatible stream prepared");
    constexpr size_t count=50000;
    std::vector<float> a(count*2),b(count*2);
    if(direct) {
      std::vector<int32_t> x(count*2),y(count*2);
      player.render_offline_pcm(x.data(),count); reference.render_offline_pcm(y.data(),count);
      require(x==y,"integer gapless output equals concatenated PCM exactly; no silence/drop/duplicate");
    } else {
      player.render_offline(a.data(),count); reference.render_offline(b.data(),count);
      require(a==b,"float gapless output including continuous resampling equals concatenated PCM");
    }
    auto transition=player.poll_transition();
    require(transition && transition->filename()=="gap-b.flac" && !player.poll_transition(),"transition published exactly once");
    if(direct) { int32_t tail[64]{}; player.render_offline_pcm(tail,32); }
    require(player.ended(),"EOF only after the final stream");
    require(std::abs(player.duration()-10007.0/44100)<.00001,"duration follows successor");
    require(player.toggle(),"restart final track"); std::this_thread::sleep_for(std::chrono::milliseconds(30));
    require(player.playing(),"restart plays successor");
    require(player.seek(.05),"seek within successor");
    require(player.configure_output("",false,policy==tw::OutputPolicy::Standard ? tw::OutputPolicy::SourceRate : tw::OutputPolicy::Standard),"mode change retains successor identity");
    require(std::abs(player.duration()-10007.0/44100)<.00001,"mode rebuild uses successor file");
  }
  tw::AudioPlayer p(tw::AudioMode::Offline,{},tw::OutputPolicy::BitPerfect);
  require(p.open(fixtures/"gap-a.wav"),"open direct cancellation");
  require(!p.prepare_next(fixtures/"precision24_96000.wav"),"different rate needs regular transition");
  require(!p.prepare_next(fixtures/"missing.wav") && p.playing(),"bad successor preserves playback");
  require(p.prepare_next(fixtures/"gap-b.flac"),"queue before cancellation"); p.cancel_next();
  std::vector<int32_t> out(24000*2); p.render_offline_pcm(out.data(),24000);
  require(p.ended() && !p.poll_transition(),"cancelled successor never starts");
  require(std::all_of(out.begin()+12001*2,out.end(),[](auto v){return v==0;}),"EOF silence after cancellation");
  require(p.open(fixtures/"gap-a.wav") && p.prepare_next(fixtures/"gap-a.wav"),"repeat-one can prepare independent same-file stream");
  require(p.toggle(),"pause with queued successor"); p.render_offline_pcm(out.data(),24000);
  require(p.position()==0 && !p.poll_transition(),"pause does not consume current or queued frames");
  require(p.toggle(),"resume prepared pair"); p.render_offline_pcm(out.data(),24000);
  require(p.poll_transition().has_value() && p.position()>0,"repeat-one transitions on audio thread");
  // Independent concatenation at the decoder boundary: keep the same engine
  // resampler running across both halves. Restarting two engines would add
  // filter startup latency and would be an incorrect gapless reference.
  const auto merged = tw::fs::temp_directory_path() / ("termwave-gap-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".wav");
  struct Cleanup { tw::fs::path path; ~Cleanup(){ std::error_code ec; tw::fs::remove(path,ec); } } cleanup{merged};
  for(auto name : {"alac16.m4a","aac.m4a","tone.mp3"}) {
    auto config=ma_decoder_config_init(ma_format_f32,0,0);
    ma_decoding_backend_vtable* backends[]{tw::m4a_backend()};
    config.ppCustomBackendVTables=backends; config.customBackendCount=1;
    ma_decoder decoder{};
    require(ma_decoder_init_file(tw::utf8(fixtures/name).c_str(),&config,&decoder)==MA_SUCCESS,"independent decoder opens");
    ma_format fmt; ma_uint32 channels,rate;
    ma_decoder_get_data_format(&decoder,&fmt,&channels,&rate,nullptr,0);
    std::vector<float> decoded; std::vector<float> block(1024*channels);
    for(;;) {
      ma_uint64 got=0; auto r=ma_decoder_read_pcm_frames(&decoder,block.data(),1024,&got);
      decoded.insert(decoded.end(),block.begin(),block.begin()+got*channels);
      if(r==MA_AT_END || !got) break;
    }
    ma_decoder_uninit(&decoder);
    auto enc_config=ma_encoder_config_init(ma_encoding_format_wav,ma_format_f32,channels,rate);
    ma_encoder encoder{};
    require(ma_encoder_init_file(tw::utf8(merged).c_str(),&enc_config,&encoder)==MA_SUCCESS,"joined PCM reference opens");
    const size_t n=decoded.size()/channels;
    for(int i=0;i<2;++i) ma_encoder_write_pcm_frames(&encoder,decoded.data(),n,nullptr);
    ma_encoder_uninit(&encoder);
    tw::AudioPlayer pair(tw::AudioMode::Offline,{},tw::OutputPolicy::SourceRate), ref(tw::AudioMode::Offline,{},tw::OutputPolicy::SourceRate);
    require(ref.open(merged)&&pair.open(fixtures/name)&&pair.prepare_next(fixtures/name),"compressed successor and concatenation reference queued");
    const auto total=n*2+128;
    std::vector<float> actual(total*2),expected(total*2);
    for(size_t f=0;f<total;f+=257) {
      auto chunk=std::min<size_t>(257,total-f);
      pair.render_offline(actual.data()+2*f,chunk); ref.render_offline(expected.data()+2*f,chunk);
      std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    require(actual==expected,"compressed pair equals joined PCM; no inserted silence or overlap");
    require(pair.poll_transition().has_value(),"compressed transition reported");
  }
}
}
int main(){try{run();std::cout<<"PASS: "<<checks<<" gapless streaming checks.\n";}catch(const std::exception& e){std::cerr<<"FAIL: "<<e.what()<<'\n';return 1;}}
