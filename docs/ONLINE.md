# TermWave 0.10.1 internet bileşenleri

Yerel çalma C++ ses motorunda çalışır. Şarkı araması ve LRCLIB istekleri C++ iş parçacığında yapılır; Python, tarayıcı veya WebView gerekmez. Yeni internet işlemleri normal çalma sırasında da kullanılabilir.

## İşleyiş

- YouTube Music ana sayfasından `INNERTUBE_CLIENT_VERSION`; `WEB_REMIX`, `hl=en`, songs filtresi `EgWKAQIIAWoKEAoQAxAEEAkQBQ==` ile `/youtubei/v1/search`. İlk 20 benzersiz video kimliği, sanatçı/albüm/süre ve kapak. Başlık ve metinler terminal kontrol karakterlerinden temizlenir. Thumbnail HTTPS hostları sınırlıdır. Google kapakları 512px istenir; diğer kaynakların mevcut resmi korunur. Bu resmî API değildir.
- LRCLIB `/api/search?q=`; UTF-8 URL encoding, User-Agent `TermWave/0.10.1 (https://github.com/Ege-roze)`, tek arama, 400ms aralık. 429 yanıtında belirtilen süre kadar yeniden arama bekletilir. Sonuçlar süre farkına göre sıralanır, otomatik kaydedilmez. Zaman damgasız sözler için zaman üretilmez.
- Tüm HTTP yanıtları sınırlı boyutta, TLS doğrulaması açık, yönlendirme kapalı, ağ bekleme süreleri sınırlıdır. İstekler kapanışta/iptalde sonlandırılır. Hesap çerezi veya kullanıcı şifresi okunmaz.
- `yt-dlp.exe` shell/cmd kullanmadan argüman listesiyle çalıştırılır. Kullanıcı sorgusu işlem komutu olmaz; indirmede doğrulanmış 11 karakterli kimlikten Music URL'si kurulur. `--ignore-config`, `--no-playlist`, `--no-remote-components`, paketli Deno ve FFmpeg yolları kullanılır. Ayrı konsol açılmaz. Windows Job Object alt süreçleri iptal/kapanışta temizler.
- MP3 dönüşümü VBR kalite 0; başlık, sanatçı, albüm yalnız yeni dosyaya yazılır. Geçici iş klasörü açık müzik klasöründeki `TermWave/.partial` altındadır. Tarama TermWave/Music içindeki şarkıları görür; Media, eski tracks ve .partial veri klasörlerini atlar. Var olan dosya hiçbir zaman üzerine yazılmaz. Tamamlanmış ses TermWave/Music içine, kapağı/sözleri ortak TermWave/Media içine kaydedilir. Açılışta bu iki klasör hazırlanır. Kimlik, müzik ana klasörüne göre göreli dosya yolundan türetilir; farklı albümlerde aynı dosya adı karışmaz. Eski 0.8.0 yan klasörleri ve APPDATA kayıtları okumada yedektir.

## Paketli araçlar

| Araç | Sürüm | Konum |
| --- | --- | --- |
| yt-dlp | 2026.12.06 | bin/online/yt-dlp.exe |
| Deno | 2.9.9 | bin/online/deno.exe |
| FFmpeg / ffprobe | 8.0.1 + LAME 3.100 | bin/online/ffmpeg.exe, ffprobe.exe |
| JSON okuyucu | nlohmann/json 3.12.0 | third_party/nlohmann/json.hpp |

İndirme kaynakları ve SHA256: `third_party/online-tools.json`, `third_party/sources.json`. Paketli dosyaların SHA256 değerleri kökteki ve bin altındaki SHA256SUMS.txt dosyalarında bulunur. Programın her açılışında güncelleme veya otomatik bileşen indirmesi yapılmaz. Servis değişirse araçlar veya uygulama güncellenebilir.

Windows çevrimi: MinGW-w64 POSIX araçları PATH üzerindeyken `bash scripts/build-online-codec.sh windows`. Aynı codec/filtre kümesinin yerel doğrulaması için `bash scripts/build-online-codec.sh native`. FFmpeg ve LAME kaynak arşivleri paketlidir. MOV muxer, yt-dlp MP3 dönüşümünde de `-movflags` gönderdiği için etkindir. Deno ve yt-dlp'nin upstream kaynakları ilgili proje etiketlerinde bulunur; araçlar kendi lisansları altında ayrı yürütülebilirlerdir.

Derleme kaynakları: https://github.com/yt-dlp/yt-dlp/tree/2026.12.06 ; https://github.com/denoland/deno/tree/v2.9.9 ; https://ffmpeg.org/releases/ ; https://lame.sourceforge.io/ .

## Sınırlar

Genel YouTube/video araması eklenmedi. Bot doğrulaması, giriş/bölge gereksinimi veya servis değişikliği indirmeyi engelleyebilir; uygulama bypass yapmaz. Kapak veya söz bulunamazsa tamamlanmış müzik dosyası korunur. Birden fazla yerel dosya eklenince her parçanın söz eşleştirmesi M ekranından yapılır. Müzik dosyalarının içeriği yerine yalnız arama için başlık/sanatçı sorgusu LRCLIB ve YouTube Music'e gider.

Test HTTP fixture desteği yalnız native test derlemesindedir; dağıtılan Windows uygulamasında kapalıdır. Fiziksel Windows ve canlı indirme doğrulama durumuna `VERIFICATION.md` dosyasından bak.
