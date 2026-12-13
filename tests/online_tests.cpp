#include "termwave/online.hpp"
#include "termwave/metadata.hpp"
#include <iostream>
#include <fstream>
#include <future>
#include <thread>
using namespace tw;
void require(bool value,const char* message) { if (!value) throw std::runtime_error(message); }
std::string read(const fs::path& p) { std::ifstream in(p,std::ios::binary); return {std::istreambuf_iterator<char>(in),{}}; }
int main(int argc,char** argv) {
  try {
    if(argc>1 && std::string(argv[1])=="live") {
      auto music=search_music("Kevin MacLeod",{}); require(!music.empty(),"Live music empty");
      for(auto& m:music) std::cout<<m.id<<" | "<<m.title<<" | "<<m.artist<<" | "<<m.album<<" | "<<m.duration<<" | cover="<<!m.thumbnail.empty()<<'\n';
      require(fetch_thumbnail(music.front(),{}).loaded,"Live thumbnail");
      auto lyrics=search_lyrics("Still Alive Jonathan Coulton",0,{});
      std::cout<<"Live lyrics results: "<<lyrics.size()<<"\n";
      if(argc>2) {
        auto track=download_music(music.front(),from_utf8(argv[2]),{},[](std::string s){std::cout<<s<<'\n'<<std::flush;});
        std::cout<<"Downloaded: "<<utf8(track.path)<<'\n';
      }
      return 0;
    }
    const fs::path fixture=TERMWAVE_FIXTURES_DIR;
    auto temp=fs::temp_directory_path()/ ("termwave-online-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    struct Cleanup {fs::path p;~Cleanup(){std::error_code ec;fs::remove_all(p,ec);}} cleanup{temp};
    fs::create_directories(temp/"music");fs::create_directories(temp/"other");
    fs::copy_file(fixture/"tone.mp3",temp/"music"/"Same.mp3");
    fs::copy_file(fixture/"tone.flac",temp/"music"/"Same.flac");
    Track a{temp/"music"/"Same.mp3","Same","One"},b{temp/"music"/"Same.flac","Same","Two"};
    auto original=read(a.path); MediaStore store; std::string error;
    auto matches=parse_lyric_matches(R"([{"id":1,"trackName":"A","artistName":"Wrong","duration":80,"syncedLyrics":"[00:00.000]alpha\n[00:02.000]bravo","plainLyrics":"alpha"},{"id":2,"trackName":"A","artistName":"Correct","duration":4,"plainLyrics":"plain words"},{"id":3,"trackName":"A","syncedLyrics":"not timestamps","plainLyrics":"fallback"},{"id":4,"trackName":"A","instrumental":true},{"id":2,"trackName":"duplicate"}])");
    require(matches.size()==4 && matches[0].timed() && !matches[2].timed(),"lyric parsing");
    require(matches[0].preview == "alpha / bravo" && matches[2].preview == "fallback", "cached lyric preview");
    require(save_lyrics(store,a,matches[0],error),"save timed");
    require(store.asset_path(a,MediaAsset::Lyrics).extension()==".lrc","timed extension");
    require(store.load(a).lyrics.timed.size()==2,"read saved timed");
    require(!store.load(b).lyrics.available(),"same-name collision");
    require(save_lyrics(store,a,matches[1],error),"save plain");
    require(store.asset_path(a,MediaAsset::Lyrics).extension()==".txt","plain extension");
    require(store.load(a).lyrics.timed.empty() && store.load(a).lyrics.plain.front()=="plain words","replace timed with plain");
    require(!save_lyrics(store,a,matches[3],error),"instrumental no empty overwrite");
    require(store.load(a).lyrics.plain.front()=="plain words","old lyrics retained");
    fs::rename(temp/"music",temp/"moved");a.path=temp/"moved"/"Same.mp3";
    require(store.load(a).lyrics.plain.front()=="plain words","portable after folder move");
    require(read(a.path)==original,"audio unchanged");
    auto art=read(fixture/"pink.png");
    require(store.save_cover(a,std::span(reinterpret_cast<const unsigned char*>(art.data()),art.size()),error),"save cover");
    require(store.load(a).artwork.loaded,"managed cover loads");
    fs::create_directories(temp/"moved"/"TermWave"/".partial");
    fs::copy_file(fixture/"tone.mp3",temp/"moved"/"TermWave"/".partial"/"half.mp3");
    require(scan_library(temp/"moved").tracks.size()==2,"skip staging files");
    auto imported=import_music({a.path},temp/"other",{},{});
    auto second=import_music({a.path},temp/"other",{},{});
    require(imported.size()==1 && second.size()==1 && imported[0].path!=second[0].path,"no overwrite import");
    require(read(imported[0].path)==original && read(a.path)==original,"lossless file copy");
    auto imported_store=MediaStore::for_library(temp/"other");
    require(imported[0].path.parent_path()==temp/"other"/"TermWave"/"Music","imports use owned music directory");
    require(imported_store.load(imported[0]).lyrics.plain.front()=="plain words","carry sidecar lyrics");
    require(imported_store.load(imported[0]).artwork.loaded,"carry manual cover");
    auto existing=import_music({imported[0].path},temp/"other"/"TermWave"/"Music",{},{});
    require(existing.size()==1 && existing[0].path==imported[0].path,"managed track is not duplicated");
    require(!fs::exists(temp/"other"/"TermWave"/"Music"/"TermWave"),"no nested app directories");
    std::stop_source stop;stop.request_stop();
    bool cancelled=false;try {import_music({a.path},temp/"other",stop.get_token(),{});}catch(...){cancelled=true;}
    require(cancelled && scan_library(temp/"other").tracks.size()==2,"cancel imports");
    const auto central=temp/"central";
    fs::create_directories(central/"iTunes"/"Album A");fs::create_directories(central/"iTunes"/"Album B");
    require(prepare_storage(central,error),"startup prepares owned folder");
    require(fs::is_directory(central/"TermWave"/"Music") && fs::is_directory(central/"TermWave"/"Media"),"startup subfolders");
    require(prepare_storage(central/"TermWave",error) && prepare_storage(central/"TermWave"/"Music",error),"opening managed folders reuses root");
    require(!fs::exists(central/"TermWave"/"TermWave"),"managed root stays single");
    Track ca{central/"iTunes"/"Album A"/"Same.mp3","Same","Artist A"}, cb{central/"iTunes"/"Album B"/"Same.mp3","Same","Artist B"};
    fs::copy_file(fixture/"tone.mp3",ca.path);fs::copy_file(fixture/"tone.mp3",cb.path);
    require(store.save_text(ca,"legacy lyrics",error),"legacy adjacent store fixture");
    auto unified=MediaStore::for_library(central);
    require(unified.load(ca).lyrics.plain.front()=="legacy lyrics","old adjacent assets still read");
    require(unified.save_text(ca,"central A",error) && unified.save_text(cb,"central B",error),"central lyrics saved");
    require(unified.asset_path(ca,MediaAsset::Lyrics)!=unified.asset_path(cb,MediaAsset::Lyrics),"same filename across albums stays distinct");
    require(unified.asset_path(ca,MediaAsset::Lyrics).parent_path().parent_path().parent_path()==central/"TermWave"/"Media","iTunes lyric goes to central folder");
    require(!fs::exists(cb.path.parent_path()/"TermWave"),"new nested album gets no app folder");
    require(unified.load(ca).lyrics.plain.front()=="central A" && unified.load(cb).lyrics.plain.front()=="central B","central overrides legacy separately");
    const auto moved=temp/"central moved";
    fs::rename(central,moved);ca.path=moved/"iTunes"/"Album A"/"Same.mp3";cb.path=moved/"iTunes"/"Album B"/"Same.mp3";
    unified=MediaStore::for_library(moved);
    require(unified.load(ca).lyrics.plain.front()=="central A" && unified.load(cb).lyrics.plain.front()=="central B","central identities survive moving entire library");
    require(unified.remove_override(ca,MediaAsset::Lyrics,error) && !unified.load(ca).lyrics.available(),"automatic clears central and old adjacent overrides");
    require(unified.load(cb).lyrics.plain.front()=="central B","reset does not clear another album");
    std::ofstream(temp/"blocked")<<"file";
    require(!prepare_storage(temp/"blocked",error),"invalid library fails visibly");
    require(url_encode("ç &/\n")=="%C3%A7%20%26%2F%0A","URL escaping");
#ifndef _WIN32
    auto p=run_process("/usr/bin/printf",{"%s","a\";$(echo bad) \\"},{},{});
    require(p.code==0 && p.output=="a\";$(echo bad) \\","no shell interpolation");
    std::stop_source process_stop;
    auto job=std::async(std::launch::async,[&]{try{run_process("/bin/sleep",{"10"},process_stop.get_token());return false;}catch(...){return true;}});
    std::this_thread::sleep_for(std::chrono::milliseconds(100));process_stop.request_stop();
    require(job.wait_for(std::chrono::seconds(2))==std::future_status::ready && job.get(),"process cancellation");
#endif
    std::cout<<"Online parsing, storage, collisions, import and cancellation passed\n";
  } catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
}
