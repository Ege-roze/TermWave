# TermWave 0.11.2 kontrol kaydı

14 Aralık 2026

## 0.11.2 kapak altındaki şarkı adı

- Aynı sanal terminal testi 0.11.1 arayüzünde başlığın sonunu göremedi. 0.11.2 ile 41 hücre genişliğindeki Japonca ve Latin harfli başlık, kapağın altındaki 34 hücrede sonuna kadar kaydı. Kütüphanedeki satırın tamamı sığdığı için o satır hareket etmedi. Duraklatınca başlık ilk konumuna döndü. Kısa başlık sabit kaldı.
- 100 sütun ve 30 satırda daha uzun bir başlığın sonuna ulaşıp başa döndüğü görüldü. Kenarlıklar, sanatçı ve albüm satırları korundu. Kaydırma sırasında SIXEL kapağı silinmedi ve yeniden çizilmedi. Pencere 97 sütuna daraltılıp 124 sütuna genişletildiğinde başlık baştan göründü.
- Arayüz denemeleri Linux üzerinde sanal terminalde yapıldı. Windows x64 sürümü çapraz derlendi. Fiziksel Windows Terminal üzerinde denenmedi.

## 0.11.1 çevrimiçi arama ve seçim

- 0.11.0 ile aynı sanal terminal denemesinde imleç dördüncü satırdayken ilk satırın bilgisi ile dördüncü satırın vurgusu ayrıştı. 0.11.1 ile fare hareketi seçimi değiştirmedi. Tekerlekten sonra ikinci satır hem vurgulandı hem de ayrıntılarda gösterildi. Söz seçimi de aynı yöntemle denetlendi.
- Kontrollü yanıtlarla ek aramanın iptalinden sonra ilk sonuçların görünür ve seçilebilir kaldığı, Esc ile kapanış, hatadan sonra yeniden deneme ve tamamlanmış aramayı tekrarlarken ikinci bir yardımcı süreç açılmaması kontrol edildi. Önizleme sonrasında sunucudaki deneme kapağı kaldırıldı. İndirilen MP3 ile birlikte aynı kapak kaydedildi.
- Konuk sanatçı notundan sonraki sürüm adları, açık sanatçı adı, karışık tireler, kanal bazında tekrarlar ve farklı kanallardaki aynı başlıklar için otomatik testler eklendi.
- Linux sanal terminalinde canlı `Kevin MacLeod Carefree 1 hour` sorgusu beş video ve yirmi müzik sonucu verdi. İlk arama 28,65 saniye, aynı metnin 45 saniye içinde tekrar gönderilmesi 0,21 saniye sürdü. Bu tek ölçümde terminal testinin yaklaşık 0,2 saniyelik girdi beklemesi dahildir. Kullanılan yt-dlp sürümü 2026.12.06. Ağ gecikmesi değişebilir.
- Gerçek yt-dlp, FFmpeg ve LAME ile yerel HTTP kaynağından M4A ve WebM dönüştürüldü. Her iki MP3 ayrıca çözüldü. Aynı adla kaydetme ve geçici klasör temizliği geçti.
- İlk toplu koşuda 25 test geçti. Kapak testinde kapanıştaki son terminal çıktısının okunmadığı görüldü. Test aracı artık süreç kapanırken de çıktıyı okuyor. Aynı denetim korunarak kapak testi tekrar çalıştırıldı ve geçti.
- Windows x64 sürümü çapraz derlendi. Fiziksel Windows Terminal, WASAPI ve YouTube üzerinden canlı ses indirme denenmedi.

## 0.11.0 terminal sürümü

- Linux Release derlemesinde 26 testin tamamı iki ayrı koşuda geçti. Komut `ctest --test-dir build --timeout 65 -j2 --output-on-failure`. İlk paralel koşuda üç grafik testi zamanlama veya kapanış sırasında takıldı. Bu üç test ikişerli koşularda geçti. Eski çevrimiçi test, sonuçla aynı metni içeren arama kutusuna tıklıyordu. Sanatçı adı ile arama yaparak hedef satırı tekilleştirdik.
- `termwave_ui_youtube` gerçek terminal girdileri ve denetimli yanıtlarla eşleşme varsa ikinci aramanın yapılmadığını, başlıkların seçim almadığını, ok tuşlarının başlıkları atladığını, yalnız seçmenin indirme başlatmadığını, iptali ve hata sonrasında ilk sonuçların korunduğunu denetler. İndirilen parçanın otomatik söz araması ve seçilen LRC dosyası da kontrol edildi.
- Canlı YouTube Music aramasında 20 sonuç ve bir kapak alındı. Ayrı bir canlı LRCLIB sorgusu 20 sonuç verdi. Linux'ta yavaş TLS bağlantısı için bağlantı sınırı 15 saniyeye çıkarıldı. İstek başına toplam sınır 30 saniye.
- Terminal arayüzünde iki hizmet de canlıyken `Kevin MacLeod Carefree 1 hour` araması üstte beş video, altta yirmi müzik sonucu gösterdi. Bu denemede görülen köşeli parantez içi kısa çizgi için ayrıca başlık ayrıştırma testi eklendi.
- `tests/download_pipeline.py` yerel HTTP sunucusuyla iki indirme adresini ve gerçek yt-dlp, FFmpeg ve LAME dönüşümünü sınar. M4A ve WebM örneklerinden çıkan MP3 dosyaları ayrıca çözüldü. Aynı adlı kayıtlar, kapaklar ve geçici klasörün temizliği denetlendi.
- Windows x64 sürümü MinGW ile çapraz derlendi. Fiziksel Windows Terminal, WASAPI ve YouTube sunucusundan canlı ses indirme denenmedi. Linux'taki çevrimiçi kontrollerde yt-dlp 2026.12.12 kullanıldı. Windows paketinin yt-dlp sürümü 2026.12.06.

## 0.10.1 terminal sürümü

- Linux Release sürümü `ctest --test-dir build --timeout 50 --output-on-failure -j4` ile 25 testin tamamını geçti. Çalma, sözler, kapak, mini mod, playlistler, arama, klavye, kaydırma ve tıklama testleri bu gruba dahil. Çevrimiçi servisler için kayıtlı test yanıtları kullanıldı.
- Eski sürümde Enter ile kaybolan arama sonucu yeni sürümde korunuyor. `ui_selection_smoke.py` aramadan ve klasör taramasından sonra aynı şarkıya geri dönüldüğünü test ediyor. `ui_gapless_smoke.py` açık söz penceresinde sıradaki parçanın sözlerinin yüklendiğini denetliyor. İki ayrı kayıp hücre ölçüsü yanıtından sonra SIXEL çizimi geri geldi.
- Microsoft terminal uyumluluk seçeneğiyle Linux üzerinde arayüze ve ilgili FTXUI kodlarına AddressSanitizer ve UndefinedBehaviorSanitizer uygulandı. Mini moddan gecikmeli dönüş, seçim ve kaydırma testleri geçti. LeakSanitizer bu ortamda başlatılamadığı için bellek sızıntısı denetimi tamamlanamadı.
- 80×18 hücrelik liste testinde 10.000 kayıtla kare başına hazırlanan satır sayısı 10.000’den 18’e düştü. `tests/ui_library_benchmark.py` 124×32 Linux sanal terminalinde aynı WAV dosyasına 10.000 ad vererek arayüz sürecinin işlemci süresini ölçer. İki saniyelik örnekte boşta tek çekirdeğin yaklaşık %60,3’ü yerine %1,5’i kullanıldı. Ölçüm gerçek ses aygıtını ve Windows Terminal’in kendi yükünü içermiyor. Sonuçlar sisteme göre değişir.
- Windows x64 uygulaması MinGW POSIX ile çapraz derlenir. `python3 scripts/verify-terminal.py` PE sürümünü ve gömülü dosyaları denetler. Fiziksel Windows 10, Windows Terminal ve WASAPI üzerinde doğrulama henüz yapılmadı.

## 0.10.0 playlistler

- Linux Release derlemesinde 23/23 test geçti (51,09 saniye). Komut `ctest --test-dir build --timeout 45 --output-on-failure -j4`. Önceki toplu koşuda `termwave_behaviour` bitmeyince koşu durduruldu. Aynı test bağımsız olarak art arda 30 koşuda ve son toplu koşuda geçti. İlk takılmanın nedeni belirlenemedi.
- `termwave_playlist_behaviour` Türkçe adlar, yinelenen ad ve parça, aynı adlı farklı dosyalar, harici kayıtların yeniden görünmesi, kitaplık ayrımı, bozuk veri, eski bir kopyayla yazma girişimi, tekrar, geçmiş ve karışık çalmayı kapsar.
- `termwave_ui_playlists` gerçek terminal girdileri ve sanal ses aygıtı ile fare ve klavye seçimi, arama, otomatik geçiş, liste değişimi, gizli düğmeler ve kısayollar, mini liste ve söz satırı, yeniden açılış ve onaylı silmeyi kapsar. Ayrıca 64×20 ve 28×12 yerleşimlerinde uzun playlist adları ve 40 şarkının kaydırılması denendi.
- Windows x64 Release uygulaması çapraz derlendi. Fiziksel Windows Terminal ve WASAPI aygıtı bu ortamda çalıştırılmadı.

## 0.9.5 tam söz ekranını L ile kapatma

- Normal modda zamanlı ve düz sözler için L ve l ile açma ve kapatma, fareyle açtıktan sonra L ile kapatma, Esc, Kapat düğmesi ve arama kutusuna L girme denendi.
- Linux terminal testlerinde beş grup geçti (`ui_lyrics`, `ui_mini`, `ui_restore`, `ui_online`, `ui_playback_art`). Windows x64 Release uygulaması çapraz derlendi. Fiziksel Windows Terminal üzerinde çalıştırılmadı.

## 0.9.4 internetten şarkı ekleme ekranı

- 0.9.3 ile 0.9.4 terminal görüntüleri 64×20, 100×26, 122×30 ve 124×32 boyutlarında karşılaştırıldı. İlk açılışta yalnızca istenen iki satır boşaldı. Şarkı seçiminden sonra paneldeki tüm karakterler, panel sınırları ve düğmeler aynı konumdaydı.
- `termwave_ui_online` ve `termwave_online_behaviour` geçti. Denemeler yerel test verileriyle yapıldı. Windows x64 Release paketi çapraz derlendi.

## 0.9.3 mini oynatıcıdan normale dönüş

- 0.9.2'deki arayüz, Microsoft terminal seçeneği etkin `node.cpp` ve UBSan ile Unix üzerinde çalıştırıldı. 34×16 mini pencerede Büyüt, V ve liste açıkken Büyüt denemelerinin üçünde de boyut bildiriminden önce FTXUI çizimi boş odak işaretçisini okudu. Hata `node.cpp` dosyasının eski 152. satırında yakalandı.
- Düzeltmeden sonra aynı üç deneme hata vermeden 124×32 ana ekrana döndü. Oynatma devam etti. Gerçek Windows masaüstü ve WASAPI bu ortamda çalıştırılmadı. Windows x64 Release uygulaması çapraz derlendi.
- Yeni `termwave_ui_restore` testi beş kez normale döner. Terminal boyutu bildirimini geciktirerek dar ekranda birkaç kare çizilmesini sağlar. Düğme, küçük ve büyük V, liste, tek satır sözler, kapak, duraklatılmış ve çalan parça, normal modda daraltma ve tekrar büyütme kontrol edilir.
- Olağan Linux derlemesinde 14/14 arayüz ve kayan başlık testi geçti (53,39 saniye). Ayrı bir derlemede Microsoft terminal seçeneği etkinleştirildi. Bu ayarla dört test de geçti (23,64 saniye).

İkinci test grubunu Unix üzerinde çalıştırmak için hazır yerel codec, CMake ve pyte gerekir.

```sh
cmake -S . -B build-ms-ui -DFTXUI_MICROSOFT_TERMINAL_FALLBACK=ON -DBUILD_TESTING=ON
cmake --build build-ms-ui --target termwave_ui_test_driver
ctest --test-dir build-ms-ui --output-on-failure -R '^termwave_ui_(restore|mini|layout|marquee)$'
```

## 0.9.2 mini oynatıcıda tek satır söz ve klavye

- Linux ve Windows x64 Release derlemeleri tamamlandı. Windows sürümü çapraz derlendi. Fiziksel Windows Terminal, konsolun Ctrl+C davranışı ve WASAPI bu ortamda çalıştırılmadı.
- **6/6 arayüz testi geçti** (27,08 saniye). Komut `ctest --test-dir build --output-on-failure -R '^termwave_(ui_mini|ui_lyrics|ui_marquee|ui_click|ui_scroll|ui_playback_art)$' -j4`.
- Mini testinde gerçek terminal akışı ve sanal ses aygıtıyla L açma/kapatma, Q çıkışı, V ve fareyle dönüş sınandı. Esc, panel kısayolları, boşluk, ses, yön tuşları, Enter, Ctrl+C ve Ctrl+Z mini görünümde etkisiz kaldı. Fareyle çalma, duraklatma, ileri/geri, ses, liste ve çift tıklama çalıştı.
- Ses çubuğunun altındaki satır zamanlı sözleri izledi. Parça seçimi, çalan parçayı değiştirene kadar sözü etkilemedi. Uzun dizenin iki bölümü, düz metin, eksik söz, parça yokken açma, duraklatma ve parça değiştirme denendi. L kullanımı ve dize geçişi sırasında SIXEL kapağa yazı taşmadı ve kapak yeniden çizilmedi.
- 44×22, 78×22 ve 28×12 mini düzenleri ile 124×32 normal görünüme dönüş denendi. Normal modun üç satırı ve tam söz ekranı korundu.

## 0.9.1 yalnız çalan parçada kayan ad doğrulaması

- Native ve Windows x64 Release uygulamaları güncel kaynaklardan derlendi. Windows BUILD_TESTING=OFF.
- **4/4 hedefli CTest grubu geçti (16.89 saniye):** marquee, ui_marquee, ui_click ve ui_mini.
- Gerçek PTY/NullDevice testinde çalma öncesi tüm satırlar sabit kaldı. Normal ve mini listede yalnız current parçasının sığmayan adı hareket etti; seçili başka uzun satır sabit kaldı. Parça değişince eski satır başa döndü ve durdu, yeni current satırı aktı. Kısa current adı ve diğer satırlar sabit kaldı.
- Çalan işaretçi/rengi, SIXEL kapağın korunması, çift tıklama, mini kontrol/liste/ses ve normal görünüme dönüş mevcut kontrollerden geçti. Windows pencere yönetimi değiştirilmedi; fiziksel Windows testi bu ortamda yapılmadı.

Tekrar: `ctest --test-dir build --output-on-failure -R '^termwave_(marquee|ui_marquee|ui_click|ui_mini)$' -j4`.

## 0.9.0 mini oynatıcı ve kayan adlar

- Native ve Windows x64 Release derlemeleri güncel kaynaklardan tamamlandı. Dağıtılan Windows BUILD_TESTING=OFF.
- **13/13 hedefli CTest grubu geçti (29.66 saniye):** marquee, ui_mini, ui_marquee ve mevcut ui_layout, ui_output, ui_playback_art, ui_precision, ui_gapless, ui_lyrics, ui_click, ui_scroll, ui_startup, ui_online. Ses/codec/servis birim testleri bu arayüz değişikliğinde tekrar çalıştırılmadı.
- `marquee_tests.cpp`: sabit işaretçi, başlangıç beklemesi, sola akış, sondaki metin, döngü, sığan metin, boyut değişimi, modal/dış görünüm sonrası yeniden başlama; Türkçe, birleşik aksan ve çift hücreli karakterlerin iki kenarda güvenli çizimi.
- `ui_marquee_smoke.py`: gerçek FTXUI/PTY/NullDevice ile normal ve mini listede iki uzun satırın hareketi; kısa satırın sabit kalması; çalan işaretçi/rengin ve SIXEL kapağın korunması.
- `ui_mini_smoke.py`: 40 WAV ile 44×22 küçük görünüm, 78×22 sol liste, 124×32 normale dönüş. Oynat/duraklat, önceki/sonraki, gerçek fareyle ses çubuğu, iki görünümde aynı ses değeri, liste açılışında seçili parçanın görünmesi, kaydırma, tek/çift tıklama, V/Esc dönüşü ve sabit kapakta yeniden çizim/titreme olmaması geçti.
- Test terminalinin SIXEL modeli, yeniden boyutlandırmada ekran dışında kalan görünmez hücreleri artık viewport'tan çıkarır. İlk mini testinin görüntü sınırı kontrolü bu model eksikliğini yakaladı; üretim SIXEL kodu değiştirilmedi.
- **Windows pencere yönetimi fiziksel Windows Terminal üzerinde çalıştırılmadı.** HWND doğrulama, DPI, SetWindowLongPtr/SetWindowPos ile boyut/stil kilidi, sola genişleme, sekme değişimi ve kapanışta geri yükleme Windows için derlendi; Linux PTY bu Win32 davranışlarının çalışma zamanı doğrulaması değildir.
- Windows'ta kullanıcı kontrolü: Mini V ile aynı pencerenin kareye dönmesi; kenardan boyutlandırma/büyütmenin kapalı kalması; Liste ile sola genişleme ve kapanınca eski küçük boyuta dönüş; V ile ilk konum/boyut ve büyütme ayarının geri gelmesi. Terminalin dış × düğmesi kapanış olarak kalır.

Tekrar: `ctest --test-dir build --output-on-failure -R 'termwave_(ui_|marquee)' -j4`.

## 0.8.3 başlangıç konumu doğrulaması

- Native ve Windows x64 Release uygulaması güncel kaynaklardan derlendi. Windows BUILD_TESTING=OFF.
- **4/4 hedefli CTest grubu geçti (7.87 saniye):** ui_startup, ui_online, ui_layout ve ui_scroll. Diğer test grupları bu başlangıç değişikliğinde yeniden çalıştırılmadı; önceki sonuçlar aşağıdadır.
- Yeni ui_startup üretim `termwave` girişini gerçek PTY'de argümansız açtı. Türkçe yoldaki eski Music ayarı Music/TermWave'e geçti; eksik kök ve Music/Media alt alanları hazırlandı. Üstte gerçekten taranan TermWave yolu gösterildi; dış şarkı yerine yalnız yönetilen şarkılar listelendi.
- Yeniden açılış, ayarların (ses/karışık) korunması, iç içe TermWave oluşmaması, açık komut satırı klasörü ve sonraki normal açılışın kendi köküne dönmesi doğrulandı. --list eksik klasörü oluşturmadı; açık yol ve varsayılan yol farklı doğru listeleri döndürdü. Dış müzik yerinde kaldı.
- Şarkı/söz ekleme, kapak/pencere düzeni ve son kaydırma düzeltmesi ilgili mevcut testlerle korundu. Windows Terminal/WASAPI fiziksel cihazda burada çalıştırılmadı.

Tekrar: `ctest --test-dir build --output-on-failure -R '^termwave_ui_(startup|online|layout|scroll)$' -j4`.

## 0.8.2 kaydırma ve seçim doğrulaması

- Native ve Windows x64 Release uygulaması güncel kaynaklardan derlendi. Windows dağıtımı BUILD_TESTING=OFF; çevrimiçi test fixture yolu EXE içinde bulunmuyor.
- **9/9 arayüz CTest grubu geçti (27.15 saniye):** ui_scroll, ui_click, ui_layout, ui_output, ui_playback_art, ui_precision, ui_gapless, ui_lyrics ve ui_online. Bu UI düzeltmesinde ses/codec/servis altyapısı testleri yeniden çalıştırılmadı; aşağıdaki önceki sürüm kayıtları korunur.
- Yeni ui_scroll: 70 sentetik gerçek WAV, NullDevice ve PTY. Kaydırma/hover seçimi ve Duraklat hedefini değiştirmedi; düğme aynı parçayı duraklatıp sürdürdü. Bilinçli farklı seçim ekran dışına kaydırıldıktan sonra Oynat doğru seçimi açtı. Kaydırılan satırlarda tek/çift tıklama ve Enter, Home/End/PageUp, alt/üst sınırlar, 100×20 ve 124×32 yeniden boyutlandırma, çok uzun başlıklar, tek/boş sonuç filtresi geçti.
- Eski 0.8.1 native uygulamasında, kısa adlarla kaydırınca Duraklat → Oynat değişimi yeniden üretildi. Uzun adlarla soldan kırpılma da eski sürümde yeniden üretildi; yeni viewport soldaki başlığı sabit tutar.
- Kapağın SIXEL korunması, üç satırlık ana sözler, L ekranındaki kaydırmasız vurgu, otomatik parça geçişi ve online modal etkileşimi mevcut testlerle doğrulandı.
- Fiziksel Windows Terminal/WASAPI bu ortamda çalıştırılmadı. Windows EXE çapraz derlendi; bu sonuç kullanıcının bilgisayarında test yapılmış anlamına gelmez.

Tekrar: `ctest --test-dir build --output-on-failure -R termwave_ui_ -j4`.

## 0.8.1 merkezi klasör doğrulaması

- Native ve Windows x64 uygulaması son kaynaklardan derlendi. **15/15 CTest grubu geçti (31.91 saniye).**
- UI testinde uygulama açılır açılmaz TermWave/Music ve TermWave/Media klasörleri bulundu. Başarılı internet ve yerel ekleme TermWave/Music'e yazdı; 2 ve 3 parça yeniden taramada göründü. Söz/kapaklar merkezi Media altındaydı.
- Online/storage testinde farklı iTunes albümlerindeki aynı dosya adı ayrıldı; sözlerin tek merkezi klasöre yazılması, yeni albümlerde yan klasör oluşturulmaması, 0.8.0 kayıtlarını okuma, merkez kaydın önceliği, otomatiğe dönüşte eski kaydı da temizleme ve kök klasör taşıma geçti. TermWave veya Music alt klasörünü açmak iç içe TermWave üretmedi. Zaten yönetilen klasörde olan ses yeniden kopyalanmadı. Geçersiz klasörün hatası görünür.
- Gerçek yt-dlp + minimal native FFmpeg ile kontrollü HTTP AAC/M4A ve Opus/WebM indirme/dönüşüm zinciri tekrar geçti; çıktı yeni yönetilen Music hedefindeydi, bağımsız decode, aynı isim koruması ve staging temizliği geçti.
- Ses/SIXEL/lyrics/click/gapless regresyonları geçti. Dönüştürücü ve ağ protokolü değişmedi; 0.8.0'daki canlı YouTube bot doğrulaması sınırlaması devam eder. Fiziksel Windows üzerinde çalıştırılmadı.

## 0.8.0 son doğrulama

- Native C++ ve Windows x64 çapraz derlemeler başarılı. Dağıtılan Windows uygulaması BUILD_TESTING=OFF; test HTTP fixture desteği bulunmaz.
- **15/15 CTest grubu geçti (26.77 saniye).** Yeni `termwave_online_behaviour`: LRC/TXT tercih/değiştirme, enstrümantal durumda mevcut sözü koruma, aynı gövdeli farklı uzantıların ayrılması, taşınan klasörde kayıt bulma, kaynak sesin değişmemesi, kapak/söz taşıma, çakışan adlar, staging tarama dışı, iptal, shell kullanmadan argüman aktarımı ve süreç durdurma.
- Yeni `termwave_ui_online`: gerçek FTXUI + NullDevice ile açık sonuç seçimi, süre farkı, zamanlı/düz metin kaydı, L ekranında okuma, kapak önizlemesi, 64×20/100×26/124×32 düzen, hatalı indirme, uzun indirmeyi iptal, geçici dosya temizliği, başarılı ekleme → söz seçimi ve yerel dosya ekleme. Servis ve indirme verileri bu testte kontrollü sentetiktir.
- Mevcut ses çıkışı, PCM hassasiyeti, gapless, metadata/M4A, kapak/SIXEL, üç satır sözler, L satır vurgusu ve çift tıklama testleri de geçti.
- **Canlı YouTube Music Şarkılar araması:** 20 kayıt, sanatçı/albüm/süre bilgileri ve gerçek kapak indirme/çözme başarılı. LRCLIB canlı araması 20 sonuç döndürdü. Arama sonuçları ve sözler kullanıcı müzik klasörüne test amacıyla kaydedilmedi.
- **Gerçek canlı YouTube ses indirmesi tamamlanamadı:** bu veri merkezi bağlantısında YouTube “Sign in to confirm you’re not a bot” yanıtı verdi. Uygulama bu hatayı gösterir; doğrulama/erişim koruması aşılmadı. Bu deneme Windows'ta veya kullanıcının ağında indirme başarısı olarak sunulmamalıdır.
- **Kontrollü HTTP kaynakla gerçek dönüşüm zinciri geçti:** `tests/download_pipeline.py` gerçek yt-dlp 2026.12.06 ve Windows paketindekiyle aynı codec/filtre ayarlarıyla derlenen native FFmpeg 8.0.1 + LAME kullanır. Sentetik AAC/M4A ve Opus/WebM dosyalarını indirir, MP3'e çevirir, TagLib ile etiketler, kapağı saklar ve kütüphaneye yayımlar. Sonuçlar bağımsız sistem FFmpeg'iyle yeniden çözüldü; çakışan adlar ve geçici dosya temizliği doğrulandı. Bu test YouTube çıkarıcı/giriş akışını doğrulamaz.
- İlk gerçek dönüşüm testi `movflags` seçeneğinin eksikliğini yakaladı. yt-dlp bunu MP3 dönüşümünde de gönderdiğinden minimal FFmpeg'e MOV muxer desteği eklendi; hem native hem Windows CLI yeniden derlendi ve dönüşüm testi geçti.
- Windows programı ve FFmpeg/ffprobe PE dosyaları oluşturuldu. Windows WinHTTP, native çoklu dosya seçicisi, Job Object, gerçek WASAPI ve terminal görüntüsü fiziksel Windows üzerinde bu ortamda çalıştırılmadı.

Tekrar: `ctest --test-dir build --output-on-failure`. İsteğe bağlı gerçek dönüşüm testi: `bash scripts/build-online-codec.sh native`, ardından `python3 tests/download_pipeline.py build/termwave_online_tests tests/fixtures build-online-codec-native/out` (native yt-dlp ve test girdisi için FFmpeg PATH üzerinde gerekir).

Aşağıda önceki sürümlerin kontrol geçmişi korunmuştur.

0.7.3: Kullanıcının tercihiyle tüm desteklenen yüksekliklerde üç satırlık ana ekran söz alanı ayrılır. Kapak küçük pencerede iki satıra kadar küçülür. Native ve Windows x64 derlemeleri tamamlandı. Fiziksel Windows testi yapılmadı.

0.7.2: Eski 0.7.1 binary ile 124x26 terminalde sözlerin kaybolması yeniden üretildi. Ana ekran artık 20–26 satırda tek söz satırı ayırıyor. Linux ve Windows x64 derlemeleri başarılı. Fiziksel Windows profilinde henüz denenmedi.

0.7.1: Linux ve Windows x64 derlemeleri tamamlandı. L ekranında zamanlı beyaz vurgu gezinme indeksinden ayrıldı; pencere otomatik kaymaz. Bu değişiklik fiziksel Windows cihazında henüz denenmedi. Önceki sürümün aşağıdaki kayıtları korunmuştur.

| Kontrol | Sonuç |
| --- | --- |
| Linux, GCC 14.2, CMake Release derlemesi | Geçti |
| Windows x64, MinGW-w64 GCC 14 POSIX çapraz derlemesi | Geçti; `bin/termwave.exe` |
| PE import incelemesi | Yalnız Windows sistem DLL'leri; ayrı MinGW/TagLib runtime DLL gerekmedi |
| MP3 / FLAC / WAV / M4A uzantı taraması | Geçti |
| Alt klasör / Unicode dosya yolu / Türkçe arama | Geçti |
| LRC çoklu timestamp / offset / bozuk satır / sınır anları | Geçti |
| Ayar kaydı / var olan dosyayı değiştirme / Unicode roundtrip | Geçti |
| Tekrar kapalı / tek parça / tüm liste / manuel sonraki / karışık geçmişi | Geçti |
| Sessizlik FFT / 1 kHz tonun doğru frekans bandı | Geçti |
| Gerçek WAV dosyasını PCM'e çözme / duraklatma / seek / EOF / restart / hatalı dosyadan kurtarma | Geçti; donanımsız ses motoru |
| FFmpeg ile üretilmiş MP3 ve FLAC örneklerini gerçek PCM'e çözme | Geçti; CLI yalnız fixture üretimi; 0.4 M4A için ayrıca minimal FFmpeg DLL kullanır |
| Gerçek FTXUI uygulamasında PTY ile başlangıç / async tarama / arama / boş sonuç / Esc / yardım / çıkış / ayar yazımı | Geçti |
| Ses cihazı yokken arayüzde hata ve çalışmaya devam etme | Geçti |
| Windows'ta 0.1 ses çalma | Kullanıcı ses geldiğini bildirdi |
| Windows'ta 0.2 native dosya/klasör seçicileri / exclusive / aygıt değişimi | Henüz çalıştırılmadı |
| Windows PowerShell build ve fotoğraf seçici / Terminal fragment profili | Kod hazır; Windows üzerinde henüz çalıştırılmadı |
| Gömülü MP3/FLAC metadata, kapak, LRC, SYLT ve düz sözler | Geçti |
| Elle eklenen kapak/sözün kaynak dosya silinince ve yeniden açılınca kalması | Geçti |
| Parça/albüm önceliği, farklı sanatçı ayrımı, klasör fallback, otomatiğe dönme | Geçti |
| Geçersiz kapak/söz importunun eski kaydı koruması | Geçti |
| UTF-8 BOM, UTF-16 BOM, bozuk/çok büyük söz dosyası | Geçti |
| Kaynak müzik dosyasının hiçbir okuma/import işleminde değişmemesi | Geçti; bayt karşılaştırması |
| Gerçek TUI'da M menüsü, fareyle import, L söz paneli, restart kalıcılığı, reset | Geçti; PTY/terminal emülasyonu |
| Kapak importundan sonra 20/26/27/30/32/38/42 satırda renkli görsel ve tam oynatma kontrolleri | Geçti; gerçek FTXUI, PTY, donanımsız ses motoru |
| 99/100 sütun sınırı, yeniden büyütme ve kaynak fotoğraf silindikten sonra restart | Geçti; kapak yeniden görünür, kare oranı ve renkler korunur |
| 0.2.1 düzeltmesi kullanıcının Windows terminalinde | Kullanıcının 3 Aralık ekran görüntüsünde kapak görünüyor |
| Aygıt listeleme ve kalıcı kimlik, çalarken/duraklatılmışken çıkış değiştirme | Geçti; gerçek miniaudio Null backend'i, fiziksel ses çıkışı yok |
| Yeni çıkış açılışı başarısız: eski çıkışa dönüş, her iki çıkış başarısız: duraklatma | Geçti; kontrollü açılış hataları |
| Beklenmeyen aygıt durması, tek bildirim, konum koruma, yeniden bağlanma, açıkça Oynat | Geçti; null aygıt durdurulunca gerçek bildirim callback'i üzerinden |
| Kaydedilmiş aygıt yokken açılış ve varsayılan çıkışla kurtarma | Geçti; Null backend |
| D menüsü, fareyle uygula/yenile, 64×20 pencere, duraklatma ve yeniden açılış | Geçti; gerçek TUI, PTY |
| 0.3 gerçek Windows WASAPI aygıt seçimi, fiziksel kulaklık tak/çıkar, exclusive | Burada çalıştırılmadı; Null testleri bunların yerine geçmez |
| ALAC 16/24 bit, AAC mono/stereo kaynak PCM ve ileri/geri/başa/sona sarma | Geçti; bağımsız FFmpeg CLI referans PCM ile karşılaştırma |
| M4A gerçek miniaudio akışı, 48 kHz çıkış, duraklatma, EOF, restart | Geçti; donanımsız motor |
| M4A Unicode yol / etiket / gömülü kapak / LRC | Geçti |
| Şifreli, bozuk ve kesilmiş M4A; ardından sağlam dosyaya dönüş | Geçti |
| Windows x64 M4A codec DLL ve uygulama çapraz derlemesi | Geçti; fiziksel Windows oynatımı burada denenmedi |
| Fareyle ilk/ikinci parçayı çalma, gerçek decoder süresinin değişmesi | Geçti; FTXUI + miniaudio Null backend |
| Okla seçim, Oynat, filtrelenmiş satır, hızlı geçiş ve duraklatılmış parçadan geçiş | Geçti; PTY |
| SIXEL ince çizgi ayrıntısı, 256 renkli gradyan, tüm piksel düzlemleri ve RLE | Geçti; üretilen terminal çıktısı bağımsız Python decoder ile çözüldü |
| SIXEL pencere/font ölçüsü, kare oran, modal/yardım bastırma, dar pencere ve geri dönüş | Geçti; DA1 ve hücre ölçüsü cevabı veren PTY |
| Eski terminal, sıfır/geçersiz hücre boyutu, VT100 DA1 ayrımı | Geçti; karakter görünümüne dönüş, destek yokken SIXEL gönderilmez |
| 6000×6000 M4A JPEG, bozuk ilk covr ardından PNG, BMP/GIF covr | Geçti; sentetik iTunes yapılı etiketler, kaynak baytları değişmedi |
| 40 megapiksel sınırı ve 512 piksel ayrıntının 32px yoldan bağımsızlığı | Geçti |
| 0.6.0 üzerinde titreme ve modal kapak renk sızıntısı | Yeniden üretildi; byte akışında metnin görseli silmesi ve L panelindeki RGB arka plan kalıntıları |
| Sabit SIXEL kapak, oynatma/arayüz güncellemeleri boyunca | Geçti; aynı resimde 0 yeniden gönderim, 0 metin hasarı, 0 tekrar silme |
| L/M/D/yardım açma, söz kaydırma, kapatma ve geri dönüş | Geçti; eski image hücreleri açıkça silinir; SIXEL ve blok görünümde kapak renkleri modal altına sızmaz |
| DEC 2026 destek bildirimi / destek yok / senkronizasyonun kapanışı | Geçti; destek yokken de kalıcı kapak çalışır, destek varken dengeli başlangıç/bitiş |
| Gerçek Windows Terminal SIXEL ve kullanıcının sorunlu iTunes dosyaları | Bu ortamda çalıştırılmadı; PTY bunların yerine geçmez |
| Doğrudan 16/24 WAV, FLAC, ALAC ve 32 bit WAV PCM | Geçti; referansla her bit karşılaştırıldı, tam ölçek ve 32-bit LSB dahil |
| Native 16/24/32 taşıyıcı paketleme, mono/stereo buffer sınırları | Geçti; callback yolu ve bağımsız beklenen baytlar |
| Doğrudan seek, EOF, restart, pause, uygulama volume bypass | Geçti; Offline |
| 44.1/48/96 kHz geçişi, gerçek native biçimi reddetme, rollback, disconnect/reconnect | Geçti; Null backend + kontrollü hata |
| MP3/AAC/float WAV doğrudan yolda reddi ve önceki dosyanın korunması | Geçti |
| D mod seçimi, kaynak/çıkış göstergesi, ses kilidi, restart, 64×20 kontroller | Geçti; gerçek FTXUI / PTY |
| Eski ayar uyumu, mode persistence, 44.1/96 kHz FFT frekans doğruluğu | Geçti |
| Gerçek Windows native valid-bit seçimi ve fiziksel DAC bit-perfect | Çapraz derlendi; fiziksel ölçüm bu ortamda yapılmadı |

Unix üzerinde Python + `pyte` bulunduğunda `termwave_ui_layout`, `termwave_ui_output`, `termwave_ui_playback_art` , `termwave_ui_precision` ve `termwave_ui_gapless` CTest listesine eklenir; test sürücüsü gerçek `run_ui` fonksiyonunu Offline veya NullDevice modda çalıştırır. On bir CTest grubu geçti; beş arayüz testi için Python + `pyte` gerekir.

Temel tekrar komutu: `ctest --test-dir build --output-on-failure`.

Testlerdeki çok sayıdaki örnek başına sonluluk kontrolü ayrı birer özellik testi değildir. Doğrulama kapsamı yukarıdaki davranışlarla sınırlıdır.

M4A çözücü kaynak/derleme ayrıntıları: `CODEC_BUILD.md`. Test fixture üretim betiği `tests/make_m4a_fixtures.py`; hazır dosyalar yeniden üretim gerektirmez.

Hassasiyet fixture üretimi: `tests/make_precision_fixtures.py`. Üretilen lossless dosyalar ayrıca bağımsız FFmpeg decode ile bilinen PCM referansına karşı doğrulanır. Test için FFmpeg CLI kurulması gerekmez; hazır fixture dosyaları pakettedir. `termwave_precision_tests` 133 kontrol raporlar.

0.6.1 görsel düzeltmesi: `ui_playback_art_smoke.py` yalnız yeni resim gönderimini izlemiyor; SIXEL hücrelerini metin yazısı, ECH, EL ve ED işlemleriyle birlikte takip ediyor. Böylece önceki testin kaçırdığı “resim gönderiliyor ama sonraki metin çerçevesi siliyor” durumu yakalanıyor. Varsayılan arka planın DBox içinde renk harmanlaması da bütün modal ekranlarda kontrol ediliyor.

Terminal kontrol kodları: [Microsoft sanal terminal dizileri](https://learn.microsoft.com/en-us/windows/console/console-virtual-terminal-sequences). Fiziksel Windows görüntüsü yerine geçen bir test değildir.

## 0.7.0 kesintisiz geçiş doğrulaması

- `termwave_gapless_behaviour`: WAV→FLAC sesini birleştirilmiş tek WAV referansıyla örnek örnek karşılaştırır. Normal 48 kHz, kaynak 44.1 kHz ve bit-perfect signed32 yolları geçti; boşluk/tekrar/eksik örnek yok.
- ALAC/AAC/MP3 aynı dosya tekrarları, decoder çıktısının iki kez art arda yazıldığı float WAV referansıyla karşılaştırıldı. Aynı sürekli motor çıktıları birebir eşit. Dosya biçiminin kendi gecikme/padding bilgisi dışında sessizlik tahmini/kırpma yapılmıyor.
- Sonraki parçaya ait süre/konum, tek bildirim, EOF, seek, son parçayı yeniden başlatma, mod değişiminde doğru dosyayı koruma, farklı hız ve bozuk kaynak reddi, hazırlığı iptal, duraklatma ve tek parça tekrarı geçti.
- `termwave_ui_gapless`: NullDevice ve gerçek FTXUI ile otomatik Alpha→Bravo→Charlie; başlık, liste işareti, kapak rengi, söz ve süre; hazırlık sırasında pause; tekrar değiştirince eski sıranın iptali; manuel sonraki ve listenin sonundan başa dönme geçti.
- Önceki dokuz test dahil 11/11 grup geçti. Windows x64 EXE çapraz derlemesi geçti. Fiziksel Windows aygıtında kesintisizlik bu ortamda ölçülmedi.

Fixture üretimi: `tests/make_gapless_fixtures.py`. Testler hazır fixture dosyalarını kullanır; FFmpeg CLI test sırasında gerekli değildir.

0.7.1 doğrulaması: termwave_behaviour, termwave_ui_playback_art, termwave_ui_gapless ve termwave_ui_lyrics testlerinin 4/4 tamamı geçti (47 saniye). Native ve Windows x64 derleme başarılı. Fiziksel Windows testi yapılmadı.

0.7.2 doğrulaması (7 Aralık 2026): Native ve Windows x64 derlemeleri başarılı. termwave_ui_layout, termwave_ui_playback_art, termwave_ui_lyrics testleri 3/3 geçti (48.78 sn). Eski sürümde 124x26 başarısızlığı doğrulandı; yeni sürümde zamanlı/zamansız/sözsüz parça, 20/26/27/32 satır, 64 sütun, seek, sabit L vurgusu, kapak ve kontroller geçti. Fiziksel Windows testi yapılmadı.

0.7.3 doğrulaması: termwave_ui_layout, termwave_ui_playback_art ve termwave_ui_lyrics testleri 3/3 geçti (49.10 sn). 20/26/27/32 satırda önceki/çalan/sonraki söz birlikte görünür; 64 sütun dar görünüm, kapak boyutlandırma, SIXEL, kontroller, seek ve sabit L vurgusu kontrol edildi. Native ve Windows x64 derleme başarılı; fiziksel Windows testi yapılmadı.

0.7.4 doğrulaması (8 Aralık 2026): Native ve Windows x64 derleme başarılı. ui_click hedef testi geçti. İlk regresyonda ui_layout/output/precision/gapless/lyrics geçti; ui_playback_art yardım arkasındaki yeni seçim zeminini yakaladı. Modal/yardım sırasında seçim zemini bastırıldı; ui_playback_art ve ui_click son kodda tekrar geçti (31.61 sn). Toplam yedi UI test grubunun başarılı sonuçları var. Fiziksel Windows testi yapılmadı.
