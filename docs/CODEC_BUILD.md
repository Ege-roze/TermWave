# M4A çözücüsünü yeniden derleme

`bin/termwave_ffmpeg.dll` ayrı ve değiştirilebilir bir kitaplıktır. TermWave onu yalnız kendi EXE klasöründen yükler. EXE, DLL ve bu paketteki kaynaklar birlikte dağıtılır. Uygulama FFmpeg komut satırı programını çalıştırmaz; ağ erişimi kullanmaz.

FFmpeg 8.0.1 kaynağının tamamı `third_party/ffmpeg-8.0.1.tar.xz` içindedir. Arşiv değiştirilmedi. SHA-256: `05ee0b03119b45c0bdb4df654b96802e909e0a752f72e4fe3794f487229e5a41`. Yapılandırma seçeneklerinin tamamı `scripts/build-codec.sh` dosyasındadır: yalnız MOV/M4A demuxer, ALAC/AAC decoder; programlar, ağ, dış codec bağımlılıkları, GPL ve nonfree kapalıdır. `codec/m4a_decoder.cpp` küçük C ABI bağlantısını sağlar; miniaudio adaptörü `src/m4a_backend.cpp` içindedir. ABI 3 normal yol için float PCM, ALAC doğrudan yolu için sol hizalı signed32 PCM sağlar (`tw_m4a_read_s32`). Doğrudan ALAC çözümünde float ara adım yoktur. Normal motor 48 kHz stereo; diğer çıkış modları README'de açıklanır. ABI 2 DLL yeni uygulamayla kabul edilmez.

## Linux

GCC/G++ 14, GNU make, Bash, tar/xz gereklidir. Codec kaynağı dahil olduğundan betik indirme yapmaz.

```bash
bash scripts/build-codec.sh native
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

## Windows DLL

MSYS2 MinGW64/UCRT64 kabuğunda GCC/G++, GNU make, Bash ve tar/xz ile:

```bash
bash scripts/build-codec.sh windows
cp build-codec-windows/out/termwave_ffmpeg.dll bin/termwave_ffmpeg.dll
```

Linux üzerinde MinGW-w64 çapraz araçları PATH'teyken aynı `windows` komutu kullanılabilir. Betik `-posix` sonekli GCC kurulumlarını da tanır. Dağıtılan DLL MinGW-w64 GCC 14 POSIX ile üretildi; GCC/C++/pthread runtime bileşenleri statik bağlanır. Windows sistem DLL'leri dışında codec runtime kurulumu gerekmez.

Ana EXE'yi mevcut `build.cmd` ile Visual Studio'da derleyebilirsin. CMake, `bin` içindeki codec DLL'sini testlerin/EXE'nin klasörüne kopyalar. C ABI sayesinde Visual Studio uygulaması MinGW DLL'sini kullanabilir. Codec kodunu değiştirdiğinde önce yukarıdaki betikle DLL'yi yeniden üret.

## Doğrulama

`tests/m4a_tests.cpp`: kaynak hızındaki PCM'i bağımsız FFmpeg komutuyla üretilmiş referansla karşılaştırır; ileri/geri/başa/sona sarma, Unicode yollar, MP4 metadata/kapak/söz, gerçek miniaudio akışı, duraklatma, EOF ve yeniden başlatma. 44.1/48/96 kHz, ALAC 16/24 bit, AAC mono/stereo örnekleri dahildir. Şifreli ve kesilmiş dosyalar reddedilir.

`tests/make_m4a_fixtures.py` yalnız geliştiricinin test verilerini yeniden üretmesi içindir ve FFmpeg komutunu gerektirir. Hazır test dosyaları paket içindedir; testleri çalıştırmak için FFmpeg programı gerekmez. Fiziksel Windows ses çıkışı burada test edilmedi.

0.6 integer PCM doğrulaması `tests/precision_tests.cpp` içindedir; 16/24 ALAC bilinen kaynak PCM ile bit düzeyinde karşılaştırılır.
