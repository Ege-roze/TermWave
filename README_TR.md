# TermWave 0.11.2

Tek dosya kullanıyorsan [terminal sürümü kılavuzuna](docs/TEK_EXE_TERMINAL.md) bak. [Değişiklikler](docs/CHANGELOG.md) ve [testler](docs/VERIFICATION.md) ayrı dosyalarda.

Windows Terminal içinde çalışan C++23 müzik çalar. Yerel dosyalar çevrimdışı çalınır. İnternetten şarkı eklerken YouTube Music ve gerektiğinde YouTube üzerinde arama yapabilir, parçayı MP3 olarak indirebilir ve LRCLIB üzerinden söz seçebilirsin. Normal başlangıçta kayıtlı müzik konumunun `TermWave` klasörü açılır. Şarkılar `TermWave/Music`, kapaklar ve sözler `TermWave/Media` altında tutulur. Hazır Windows x64 uygulaması, yardımcı bileşenler ve kaynak kod bu pakettedir.

## Playlistler

1. Normal ekranda **Playlist** düğmesine tıkla veya **B** tuşuna bas. Kaydettiğin listeler burada görünür.
2. **Playlist oluştur** ile bir ad yaz. Şarkının solundaki boş kareye **□** veya satıra tıkla. Seçili kare **■** olur. Klavyeden ok tuşlarıyla gezip **Space** ile seçim yapabilirsin.
3. Arama yaptığında işaretlediğin şarkılar seçili kalır. Seçim sayısını sağ üstte görebilirsin. Şarkılar işaretlediğin sırayla çalar. **Kaydet** yeni playlisti açar.

Bir playlisti açmak çalan müziği kesmez. Farklı bir parça çalıyorsa **Sonraki** ile playlistin ilk parçasına geçebilirsin. Şarkıya çift tıklamak veya **Enter** da çalmayı başlatır. İleri, geri, otomatik geçiş, karışık çalma ve tekrar etkin listeyi kullanır. Arama, sırayı değiştirmeden görünen şarkıları filtreler.

Playlist adı normal ve mini görünümde yer alır. Mini moddaki **Liste** aynı parçaları gösterir. **Düzenle** ile listeye şarkı ekleyip çıkarabilir, adını değiştirebilir veya onay vererek silebilirsin. **Tüm şarkılar** ile kütüphaneye dönünce şarkı ekleme ve klasör değiştirme düğmeleri tekrar görünür.

Playlistler müzik klasöründeki `TermWave/Playlists/playlists.json` dosyasına kaydedilir. Bir playlisti silmek müzik dosyalarını etkilemez. Uygulama her açılışta tüm şarkıları gösterir. O an taranan klasörde bulunamayan kayıtlar atlanır ve eksik sayısı gösterilir. Örneğin dışarıdaki iTunes dosyalarını tekrar görmek için **Tüm şarkılar** üzerinden **Gözat** ile ilk seçtiğin üst klasörü aç.

## Mini oynatıcı ve kayan adlar

Üstteki **Mini V** düğmesi veya **V** tuşu aynı terminali küçük, kare oynatıcıya geçirir. Müzik çalmaya devam eder. Windows'ta pencereyi taşıyabilirsin. Mini modda kenardan boyutlandırma ve büyütme kilitlidir. Terminalin dışarıdaki × düğmesi uygulamayı kapatır.

Mini modda **yalnızca üç klavye kısayolu** çalışır. Liste açıkken de aynı tuşlar geçerlidir.

- **L** ses çubuğunun altında tek satır söz gösterir. Yeniden basınca satır kapanır. Pencere boyutu değişmez.
- **V** veya **Büyüt V** düğmesi önceki görünüme ve pencere boyutuna döner.
- **Q** uygulamayı kapatır.

Zamanlı sözler çalan parçayı takip eder. Uzun dizeler aynı satırda parça parça görünür. Duraklatınca söz de durur. Zaman bilgisi yoksa ilk dolu satırın önizlemesi görünür. Tam metni okumak için **V** ile normal görünüme dönüp **L**'ye bas. Mini mod her açılışta söz satırı kapalı başlar.

Önceki, oynat/duraklat, sonraki ve ses kontrollerini fareyle kullan. Ses çubuğunun solundaki **Liste**, pencereyi sola genişletir ve seçili parçayı gösterir. Tek tık seçer, çift tık çalar. Fare tekerleği yalnızca listeyi kaydırır. **Liste**'ye tekrar basınca panel kapanır.

Normal ve mini oynatıcıda **çalan parçanın** adı kapağın altına sığmıyorsa kısa bir beklemeden sonra sağdan sola akar. Metnin sonunda biraz bekleyip başa döner. Kapak, sanatçı ve albüm yerinde kalır.

Kütüphane satırı kendi genişliğine göre kayar. Parçanın adı kapak altında kayarken listeye sığıyorsa orada sabit kalır. Listede yalnız çalan parçanın başlığı ve sanatçısı kayabilir. ▶ işareti ve satır rengi korunur. Başka bir satırı seçmek kaydırmayı etkilemez.

Windows pencere kontrolü aktif pencerenin gerçekten TermWave'e ait olduğunu doğrular. Profil uygulama başlığını bastırıyorsa doğrulama başarısız olabilir; bu durumda normal görünümde hata gösterilir. Aynı Windows Terminal penceresinde başka sekmeye geçmek mini modu bırakır ve ortak pencerenin boyut kilidini kaldırır. Windows boyutlandırma kodu çapraz derlendi; fiziksel Windows Terminal testi bu ortamda yapılamadı. Linux testleri mini yerleşimi, kontrolleri ve görsel akışı doğrular; Linux kaynak derlemesi pencere boyutunu kilitlemez.

## Açılış

1. TermWave açıksa kapat. ZIP içindeki `TermWave` klasörünün içeriğini mevcut proje klasörünün üzerine çıkar; `bin/termwave.exe` ve `bin/termwave_ffmpeg.dll` birlikte güncellenmeli. `TermWave.cmd` ile `bin` aynı klasörde bulunmalı.
2. **TermWave.cmd** dosyasını aç. Pakette hazır `bin/termwave.exe` var; ilk deneme için derleme gerekmiyor.
3. Sol kapak paneli için en az **100 sütun** genişlik kullan. Kapak pencere yüksekliğine otomatik uyar; **20 satırdan** itibaren görünür. Daha dar pencerede sade liste görünümü kullanılır.
4. Üstteki **Gözat** düğmesiyle müzik klasörünü seç. İstersen **Klasör** alanına yolu yazıp Enter'a bas; `O` bu alana odaklanır. Müzik konumu hatırlanır; sonraki normal başlangıçta onun `TermWave` klasörü açılır. Eski ayarda yalnız `Music` yazıyorsa otomatik olarak `Music/TermWave` kullanılır. Bu alanda yalnız TermWave içindeki şarkılar listelenir; dışarıdaki iTunes parçalarını görmek için Gözat ile o klasörü açabilir veya Şarkı ekle > Bilgisayarımdan ile içeri alabilirsin.
5. Listede tek tıklama parçayı seçer; aynı parçaya hızlıca çift tıklama çalmayı başlatır veya o parçaya geçer. Renkli kalın yazı ve ▶ çalan parçayı gösterir; beyaz seçim çubuğu tek tıklama veya klavyeyle taşınır. Fare tekerleği yalnız listeyi kaydırır; seçili parçayı ve Oynat/Duraklat düğmesinin hedefini değiştirmez. Klavyede oklar seçim yapar, Enter seçili parçayı çalar; Space çalan parçayı duraklatır/devam ettirir. Oynat düğmesi farklı bir parça seçiliyse o parçayı başlatır.

PowerShell'den belirli bir klasörü doğrudan açmak için (açıkça verilen yol korunur):

```powershell
.\bin\termwave.exe "$env:USERPROFILE\Music"
```

`termwave` komutunu o PowerShell oturumu boyunca herhangi bir klasörden kullanmak için:

```powershell
$env:Path += ";$((Resolve-Path '.\bin').Path)"
termwave "$env:USERPROFILE\Music"
```

## Kapak ve söz ekleme — dosyaları taşıman gerekmiyor

Önce dosyanın içindeki etiketler, kapak ve sözler otomatik okunur. Eksik bir şey varsa:

1. Listede ilgili parçayı seç; **M** tuşuna veya **Kapak / söz** düğmesine bas.
2. **Parçaya kapak seç**, **Albüme kapak seç** veya **Söz dosyası seç** düğmesini kullan.
3. Açılan Windows penceresinden dosyanı seç. TermWave bir kopyasını saklar; parçayla aynı klasöre taşıman gerekmez.

Aynı albüm adı ve albüm sanatçısı (yoksa sanatçı) etiketleri taşıyan parçalar tek albüm kapağını paylaşır. Albüm etiketi yoksa **Albüme kapak** aynı klasördeki etiketsiz parçalara uygulanır. Pencerede hangi albüm/klasöre uygulanacağı gösterilir.

Normal görünümde **L** tuşu sözlerin tamamını açar. Kapatmak için yeniden **L** veya **Esc** tuşuna bas. Ana ekranda desteklenen tüm pencere boyutlarında (en az 20 satır) önceki, çalan ve sonraki söz için üç satır ayrılır. Kısa pencerelerde kapak ve şarkı listesi kalan alana küçülür. Bu düzen fotoğraflı Windows Terminal profilinde de geçerlidir. Zaman damgalı LRC/SYLT sözler ana ekranda müzikle birlikte ilerler. L ekranında beyaz kalın yazı ve `>` işareti çalan satırı takip eder; pencere kendiliğinden kaymaz. Ok tuşları/fareyle elle gezinilebilir. Açık söz ekranı açıldığı parçaya aittir; başka parça başladığında eski sözlerde çalma vurgusu kaldırılır. Düz sözler okunabilir ama zaman bilgisi olmadığı için otomatik kaydırılmaz. Söz bulunmazsa müzik normal çalar. İnternet araması yalnız ilgili düğmeleri kullandığında yapılır; sözler kendiliğinden seçilip değiştirilmez.

**Otomatik** düğmeleri yalnızca TermWave'e eklediğin kopyayı kaldırır; gömülü veya müziğin yanındaki dosyaya geri döner. Asıl fotoğraf, söz ve müzik dosyaların değiştirilmez.

Kapak önceliği: parçaya eklediğin kapak → albüme eklediğin kapak → gömülü kapak → müziğin yanındaki kapak.
Söz önceliği: eklediğin sözler → müziğin yanındaki LRC/TXT → gömülü zamanlı söz → gömülü diğer sözler.

**Tek uygulama klasörü:** Açık müzik klasöründe uygulama açılır açılmaz `TermWave` oluşturulur. Örneğin `C:\Users\Ege\Music\TermWave`. İndirilen veya içe aktarılan yeni şarkılar `TermWave/Music`, kapak ve sözler `TermWave/Media` içine kaydedilir. iTunes alt klasöründeki bir parçaya eklediğin söz de bu ortak Media klasörüne gider; her albümün yanında yeni TermWave klasörü oluşturulmaz. Aynı dosya adına sahip farklı albümlerin kayıtları karışmaz. Müzik klasörünü TermWave klasörüyle birlikte taşırsan eşleştirmeler korunur. Önceki 0.8.0 yan klasörleri ve `%APPDATA%\TermWave\media` kayıtları okunmaya devam eder; mevcut şarkılar veya eski kayıtlar topluca taşınmaz.

## ALAC ve AAC / M4A

`.m4a` dosyalarını normal müzik klasörüne koyup klasörü açman yeterli. ALAC (kayıpsız) ve AAC içeren **korumasız, mono/stereo** dosyalar desteklenir. İsim, sanatçı, albüm, gömülü kapak ve sözler otomatik okunur; M/L menüleri ve parça sarma aynı şekilde çalışır. Şifreli abonelik indirmeleri/DRM ve `.m4p` desteklenmez. Çok kanallı M4A bu ilk sürümde kabul edilmez.

Paketin **bin klasöründeki `termwave.exe` ve `termwave_ffmpeg.dll` birlikte kalmalı**. Ek codec kurulumu veya dosya dönüştürme gerekmez. Codec dosyanın tamamını PCM'e açıp bellekte saklamaz; miniaudio kaynak yöneticisi sayfalar halinde çözer. Normal mod 48 kHz float stereo kullanır. D menüsünde kaynak hızı veya uygun dosya/aygıt için bit-perfect seçilebilir. Bu sürüm codec ABI 3 kullanır; eski DLL ile yeni EXE birlikte çalışmaz.

M4A çözümü için [FFmpeg](https://ffmpeg.org/) 8.0.1'in LGPLv2.1+ kitaplıkları kullanılır. Tam kaynak arşivi, lisans ve DLL'yi yeniden üretme talimatları pakettedir; `docs/CODEC_BUILD.md` dosyasına bak.

## Ses aygıtı seçimi ve bağlantı kesilmesi

**D** tuşu veya **Ses aygıtı** düğmesi çıkış menüsünü açar. Kulaklığını/hoparlörünü ya da **Sistem varsayılanı** seçeneğini seçip **Uygula / yeniden bağlan** düğmesine bas. **Yenile** bağlı aygıtları tekrar listeler. Seçim ve exclusive tercihi hatırlanır; listelerin sırası değişse de aygıtın kalıcı kimliği kullanılır.

Çalarken aygıt değiştirirsen parça konumu korunur. Duraklatılmış müzik kendiliğinden başlamaz. Yeni çıkış açılamazsa önceki aygıt ve mod geri açılmaya çalışılır; iki çıkış da açılamazsa parça duraklatılmış kalır.

Bağlantı kesilmesi algılandığında oynatma duraklatılır. Kulaklığı tekrar tak, **D → Yenile → Uygula / yeniden bağlan** adımlarını kullan; menüyü **Esc** ile kapatıp **Oynat** ile aynı konumdan devam et. WASAPI'nin otomatik başka çıkışa yönlendirmesi kapalıdır. Sistem varsayılanı değiştiğinde yeni varsayılana geçmek için de bu menüden tekrar uygula. Aygıtlar açılışta mevcut değilse uygulama açık kalır ve D menüsünden kurtarılabilir.

**Exclusive** kutusu aygıtı özel kullanmayı dener. Desteklenmiyorsa veya aygıt meşgulse hata gösterilir; çalışan önceki çıkışa geri dönülür. İlk açılışta çalışan eski çıkış yoksa D menüsünden kutuyu kapatıp yeniden uygula. Komut satırından `--shared` de kaydedilmiş exclusive tercihini geçersiz kılar.

## Kaynak hızı ve bit-perfect

**D → çıkış modu → Uygula** ile seç. Tercih kaydedilir; mevcut kapaklar, sözler ve müzik dosyaları değişmez.

| Mod | Davranış |
| --- | --- |
| Normal (varsayılan) | 48 kHz float stereo; uygulamanın ses ayarı açık. |
| Kaynak hızı | Uygulama motoru parçanın örnekleme hızında çalışır; ses ayarı açık, çıkış stereo. Paylaşımlı modda aygıt/Windows yine dönüştürebilir. |
| Bit-perfect | PCM WAV, FLAC ve ALAC için mono/stereo tamsayı PCM doğrudan çıkışa gider. Kaynak hızı ve kanalları korunur; mikser, yeniden örnekleme ve yazılım ses çarpanı atlanır. WASAPI exclusive zorunludur. |

**Bit-perfect modda uygulama sesi %100 sabittir. Etkinleştirmeden önce fiziksel kulaklık/DAC sesini uygun seviyeye ayarla.** Önceki normal ses ayarın saklanır; normal moda döndüğünde geri gelir. MP3, AAC, float WAV, şifreli dosyalar ve çok kanallı kayıtlar bu doğrudan yolda kabul edilmez; Normal/Kaynak hızı modunu kullan.

D paneli kaynak hızını, uygulama hızını ve aygıtın bildirdiği çıkış hızını/bit derinliğini gösterir. Tek başına Exclusive seçmek bit-perfect anlamına gelmez. Doğrudan modda aygıtın açılan gerçek hızı, kanal sayısı/sırası, örnek biçimi ve geçerli bit sayısı kontrol edilir. 16/24/32 bit tamsayı taşıyıcılar yalnız kayıpsız genişletme veya sıfır dolgusunu çıkarma ile kullanılır; 32 bit taşıyıcı içindeki 24 geçerli bit ayrıca değerlendirilir. Uygun biçim bulunamazsa otomatik olarak daha düşük kaliteli bir yola geçilmez; hata gösterilir ve mümkünse önceki çıkış korunur.

Mod/aygıt değişiminde konum ve duraklatma durumu korunur. Başarısız dosya hazırlama çalan parçayı değiştirmez. Cihaz kaybından sonra D ile yeniden bağlanıp açıkça Oynat'a basılır. Uyumlu parçalarda aşağıdaki kesintisiz geçiş kullanılır. Kaynak biçimi farklıysa normal geçiş yapılır ve kısa bir duraklama olabilir.

Buradaki bit-perfect doğrulaması, uygulamanın çözdüğü PCM ile çıkış tamponuna yazdığı PCM arasındadır. 16/24 bit WAV/FLAC/ALAC ve 32 bit WAV örnekleri birebir karşılaştırıldı; 32 bitin en düşük bitleri de test edildi. Fiziksel DAC çıkışı/dijital loopback ve gerçek Windows sürücüsü bu ortamda ölçülmedi. Normal/Kaynak hızı modları bit-perfect olarak etiketlenmez.

Teknik dayanak: [Microsoft WASAPI aygıt biçimleri](https://learn.microsoft.com/en-us/windows/win32/coreaudio/device-formats). Exclusive akış aygıtın açıkça desteklediği biçimi kullanmalıdır; uygulama Windows mikserini atlar.

## Kesintisiz parça geçişi (gapless)

Otomatik çalışır; ek ayar gerekmez. Şarkı çalarken sıradakinin ilk ses sayfaları hazırlanır. Parça bittiğinde ses akışı aynı çıkış tamponunda sonrakinden devam eder; arayüzün yenilenmesi veya aygıtın yeniden açılması beklenmez. Kapak, sözler, başlık ve süre yeni parçaya geçer.

- Bu sürümde iki parçanın **kaynak örnekleme hızı ve kanal sayısı aynı olmalı**. Normal/Kaynak hızı modlarında MP3, WAV, FLAC, ALAC ve AAC kullanılabilir; dosya uzantılarının aynı olması gerekmez.
- Bit-perfect modunda sonraki parça da mono/stereo kayıpsız tamsayı PCM olmalı ve açık aygıtın geçerli bit sayısına sığmalıdır. Örnekler dönüştürülmeden aynı akışta devam eder.
- Farklı hız/kanal düzeni, uyumsuz biçim veya hazırlanamayan dosyada normal parça geçişi kullanılır. Böyle bir geçiş için kesintisizlik garantisi yoktur.
- Tek parça/tüm liste tekrarı ve karışık çalma hazırlanmış sırayı kullanır. Ayar değişince eski hazırlık iptal edilir. Duraklatmak sıradaki parçayı başlatmaz; elle başka şarkı seçmek hazırlanan sırayı değiştirir.
- Şarkı dosyasının kendi başındaki/sonundaki sessizlik korunur. Eksik veya yanlış kodlayıcı gecikme bilgisi bulunan kayıtlara tahmini kırpma uygulanmaz. Crossfade yoktur; parçalar üst üste bindirilmez.

Yazılım çıktısı, iki parçanın PCM verilerinin tek WAV içinde art arda konduğu referansla karşılaştırıldı; normal moddaki sürekli yeniden örnekleme de bu karşılaştırmaya dahildir. Gerçek Windows ses aygıtı ve kullanıcının müzik dosyaları bu ortamda dinlenmedi.

## Şarkı ekleme ve otomatik söz arama

Arama çubuğunun sağındaki **Şarkı ekle** düğmesi veya **A**:

- **Bilgisayarımdan:** Windows penceresinde bir veya birden fazla MP3/FLAC/WAV/M4A seç. Dosyalar `TermWave/Music` içine kopyalanır; asılları korunur. Zaten bu yönetilen klasördeyse yeniden kopyalanmaz. Aynı adlı başka bir dosya varsa numaralı yeni ad kullanılır.
- **İnternetten** seçeneğiyle şarkı veya sanatçı adını yazıp **Ara** düğmesine bas. TermWave önce YouTube Music'te en fazla 20 şarkıyı kontrol eder. Eşleşme varsa yalnız bu liste görünür. Bulamazsa aynı listenin başına **Bunu mu arıyordunuz?** başlığıyla en fazla beş YouTube önerisi ekler. Varsa ilk aramanın kalan kayıtlarını **Diğer sonuçlar** altında görürsün.
- Sonuca tek tıklayarak kapağı, süreyi ve sanatçı ya da kanal bilgisini kontrol et. Başlıklar seçim almaz. Şarkıyı indirmek için **İndir** düğmesine veya sonuç odaktayken Enter'a bas.
- İkinci arama sürerken **İptal / Kapat** ile ek aramayı durdurup ilk sonuçlarla devam edebilirsin. **Esc** pencereyi kapatır. Son başarılı aramayı 45 saniye içinde aynı metinle tekrarlarsan liste bellekten gelir.
- Ses indirildikten sonra MP3 hazırlanır, başlık/sanatçı/albüm etiketleri yazılır ve kütüphaneye eklenir. Kaynağın zaten kayıplı sesini MP3'e çevirmek kaliteyi artırmaz. İlerleme ve **İptal** düğmesi vardır. Tamamlanmamış dosyalar çalma listesine girmez. Ses kaydı tamamlandıktan sonraki bir kapak/söz hatası şarkıyı silmez.
- İki kaynaktan da tek şarkı eklendiğinde söz araması otomatik açılır. Video başlığından şarkı ve sanatçı bilgisi tahmin edilir. Gerekirse aramayı düzeltebilirsin. Videodaki girişler sözlerin zamanlamasını kaydırabilir. Birden fazla yerel dosya eklediğinde her parça için aşağıdaki M yolunu kullanabilirsin.

**Var olan bir şarkıya söz:** Listeden parçayı seç → **M → Söz bul / kaydet**. Sonuçlarda sanatçı, albüm, süre ve zamanlı/düz metin bilgisi vardır. Arama metnini düzeltebilirsin. Doğru kaydı seç → **Söz kaydet**. Seçtiğin sonuçta geçerli zamanlı söz varsa LRC, yoksa düz metin varsa TXT kaydedilir. Enstrümantal veya sözsüz sonuç mevcut sözleri silmez. Süre farkı 2 saniyeyi geçiyorsa uyarılır; benzer süre tek başına eşleşme garantisi değildir. Kayıtlar sen seçmeden kaydedilmez. Sözler bulunamazsa müzik çalmaya devam eder.

YouTube Music'in resmî, sabit bir genel arama API'si kullanılmıyor; web istemcisinin yanıtları okunuyor. Servis değişikliği, bölge/hesap gereksinimi veya YouTube'un bot doğrulaması arama/indirmeyi engelleyebilir. Uygulama bu durumda hata gösterir, korumaları aşmaya çalışmaz. İlk arama bir bağlantı hatasıyla kesilirse ikinci arama başlatılmaz. İkinci aramada hata olursa ilk sonuçlar korunur. LRCLIB sunucusu erişilebilir olmalıdır; API anahtarı gerekmez. İstek sınırı ve Retry-After bekleme süresi uygulanır.

**Kurulum:** ZIP'in tamamını çıkar; `bin/online` klasöründeki yt-dlp, Deno, FFmpeg ve ffprobe uygulamayla birlikte gelir. Ayrı Python kurulumu gerekmez. Bu bileşenler internetten ekleme işlemlerinde çalışır; normal yerel çalma aynı ses motorunu kullanır. Bileşenler ve lisans/kaynak ayrıntıları `docs/ONLINE.md` içindedir.

## Arka plana fotoğraf koyma

**ArkaPlan.cmd** dosyasını açıp fotoğrafını seç. Windows Terminal'i kapatıp yeniden aç; açılır profil listesinden **TermWave** profilini seç. Fotoğraf bu profilde görünür. Normal PowerShell profilinde `TermWave.cmd` açmak bu arka planı etkinleştirmez.

Betik yalnızca TermWave'e ait ayrı bir profil dosyası yazar. Windows Terminal'in mevcut `settings.json` dosyasını değiştirmez. Fotoğraf yerinde kalmalıdır; program klasörünü sonradan taşırsan ArkaPlan.cmd dosyasını yeniden çalıştır.

Özel klasör / fotoğraf / opaklık:

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\terminal-profile.ps1 -MusicFolder 'D:\Muzikler' -BackgroundImage 'D:\Resimler\arka-plan.jpg' -BackgroundOpacity 0.18
```

Eklenen profili kaldırma:

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\terminal-profile.ps1 -Remove
```

## Bu sürümde var

- MP3, FLAC, WAV ve M4A (ALAC/AAC); dosyayı tümüyle belleğe yüklemeyen akışlı oynatma.
- Alt klasörler dahil tarama; arama; Türkçe dosya yolları ve Türkçe büyük/küçük harf araması.
- Çal/duraklat, önceki/sonraki, 5 saniye sarma, ses seviyesi, karışık çalma, tek parça / tüm liste tekrarı.
- Çalan PCM verisinden 32 bantlı FFT spektrumu. Dekoratif animasyon değildir.
- Gömülü veya dışarıdan eklenen PNG/JPEG/BMP/GIF kapak ve kapaktan türetilen vurgu rengi. Destekleyen terminallerde yüksek çözünürlüklü SIXEL; diğerlerinde renkli yarım blok görünümü.
- `.lrc` söz dosyaları, çoklu zaman damgaları, milisaniye hassasiyeti ve offset desteği.
- Son müzik klasörü, ses seviyesi, karışık / tekrar ayarlarını saklama.
- Windows'ta WASAPI paylaşımlı/exclusive çıkış, aygıt seçimi ve bağlantı kaybında konumu koruyarak duraklatma.
- Küçük pencerede sade görünüm; terminal çok küçülürse boyut uyarısı.
- Ağ bağlantısı, hesap, sunucu veya telemetri kullanmaz.

## Kapak ve söz dosyaları

Örnek:

```text
Muzikler/
  Sanatci - Parca.flac
  Sanatci - Parca.lrc
  cover.jpg
```

Önce parçayla aynı adlı `.png`, `.jpg`, `.jpeg`; ardından aynı klasörde `cover.png`, `cover.jpg`, `cover.jpeg`, `folder.jpg`, `folder.png`, `front.jpg` aranır. Görsel ortadan kare kırpılır; yüksek çözünürlüklü çizim için 512 × 512 piksele kadar ayrıntı korunur. SIXEL ve hücre ölçüsü desteği terminalden otomatik sorgulanır; görüntü panelin gerçek piksel alanına sığdırılır. Destek yoksa 32 × 32 yarım blok görünümü devam eder. GIF için ilk kare kullanılır. Görsel başına sınırlar: 20 MiB, kenar başına 8192 piksel ve toplam 40 milyon piksel; 6000 × 6000 JPEG kapaklar kabul edilir. Birden fazla gömülü görsel varsa ön kapaklar önceliklidir; bozuk ilk görsel yerine okunabilen sonraki görsel denenir (en fazla 8 aday ve toplam 40 MiB kodlanmış veri).

**Net kapak için:** SIXEL destekli Windows Terminal kullan. Microsoft bu desteği [Windows Terminal 1.22 kararlı sürümüne](https://github.com/microsoft/terminal/discussions/18516) ekledi. M menüsündeki “Görüntü” satırı hangi yöntemin kullanıldığını gösterir. Eski terminalde blok görünümü sürerse Windows Terminal'i güncelle ve uygulamayı yeniden aç. Kaynak fotoğraf düşük çözünürlüklüyse eksik ayrıntı üretilemez.

**iTunes M4A kapakları:** dosyanın `covr` etiketindeki JPEG/PNG/BMP/GIF görseller okunur. M menüsü kapak kaynağını ve gömülü görsel olup okunamadığını ayrı gösterir. Dosyada veya klasörde hiç kapak yoksa M ile bir kez ekleyebilirsin; otomatik internet indirmesi yapılmaz. Kullanıcının sorunlu dosyaları elde olmadığından her iTunes dosyası için sonuç henüz doğrulanmadı.

Parça adı, sanatçı ve albüm etiketlerden okunur. Etiket yoksa **Sanatçı - Parça** dosya adı ayrılır. LRC/TXT için UTF-8 ve BOM içeren UTF-16 desteklenir. Pozitif LRC offset sözleri daha erken gösterir. Sıkıştırılmış ID3 çerçeveleri ve MPEG-frame birimi kullanan SYLT bu sürümde desteklenmez.

## Normal görünümde kısayollar

| Tuş | İşlev |
| --- | --- |
| Enter | Seçili parçayı çal; klasör alanında klasörü aç |
| Space | Çal / duraklat |
| N / P | Sonraki / önceki; parça 3 saniyeyi geçtiyse P başa sarar |
| Sol / sağ | 5 saniye geri / ileri; ses çubuğu odaktaysa ses ayarı |
| + / - | Sesi 5 puan artır / azalt |
| S | Karışık çalma |
| R | Tekrar: kapalı → tüm liste → tek parça |
| / | Arama alanı |
| O | Klasör alanı |
| M | Listede seçili parçaya kapak / söz ekleme |
| V | Mini oynatıcıya geçme |
| L | Çalan parçanın (çalma yoksa seçili parçanın) sözlerini açma ve kapatma |
| D | Ses aygıtı / exclusive / yeniden bağlanma |
| Tab / Shift+Tab | Alanlar arasında geçiş |
| Esc | Aramayı temizle, listeye dön; yardım açıksa yardımı kapat |
| ? | Yardım |
| Q / Ctrl+C | Çıkış; metin yazılan alanlarda Q harf yazar |

Arama yalnızca görünen listeyi filtreler; çalma sırası bütün müzik klasöründeki parçalar üzerinden yürür. Karışık mod bir sonraki parçayı rastgele seçer ve birden fazla parça varsa mevcut parçayı hemen yinelemez. Karışık modda tüm parçaların bir kez çalınmasını sağlayan tükenen kuyruk henüz yoktur. Normal sırada tekrar kapalıysa son parçada durur.

## Ses çıkışı

İlk açılışta WASAPI paylaşımlı mod kullanılır; sonraki açılışlarda kaydedilmiş aygıt ve mod geri yüklenir:

```powershell
.\bin\termwave.exe 'D:\Muzikler'
.\bin\termwave.exe 'D:\Muzikler' --exclusive
```

Paylaşımlı moda dönmek için D menüsündeki exclusive kutusunu kapatıp uygula veya uygulamayı `--shared` ile aç.

Normal mod **48 kHz, float32, stereo** kullanır. Kaynak hızına uyum ve bit-perfect ayrıca D menüsünden seçilir; yukarıdaki tabloda kapsamları açıklanır.

Kullanıcı Windows'ta ses çalmayı ve 0.2.1'de kapağın görünmesini doğruladı. 0.6.0 Windows x64 `.exe` ve ABI 3 codec DLL derlendi; dokuz otomatik test grubu geçti. Fareyle parça değişimi, M4A kapak örnekleri ve SIXEL piksel çıktısı/ölçekleme test edildi. Gerçek Windows Terminal SIXEL görüntüsü bu ortamda çalıştırılamadı. Aygıt yaşam döngüsü gerçek miniaudio Null backend'iyle, bağlantı kaybı ve açılış hataları kontrollü hata üretimiyle sınandı. Bu ortamda Windows masaüstü ve fiziksel ses aygıtı olmadığından gerçek kulaklık takıp çıkarma, exclusive ve WASAPI aygıt değiştirme burada çalıştırılamadı.

## Henüz yok

ReplayGain, crossfade ve eşitleyici henüz desteklenmiyor.

## Kaynaktan derleme

Windows: Visual Studio Installer'da **C++ ile masaüstü geliştirme**, Windows SDK ve CMake araçları kurulu olsun. Sonra **build.cmd** dosyasını çalıştır. Betik derler, testleri çalıştırır ve başarılı sonucu `bin/termwave.exe` konumuna kopyalar. Yönetici izni gerekmez.

Bağımlılık kaynakları `third_party` içinde sabit sürümleriyle dahildir; CMake bağımlılık indirmez. Visual Studio / CMake kurulumu ayrı bir ön koşuldur.

Linux geliştirici kontrolü:

```bash
bash scripts/build-codec.sh native
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
cmake --build build --parallel
ctest --test-dir build --output-on-failure
./build/termwave --help
```

Unix üzerinde Python ve `pyte` kuruluysa CMake gerçek arayüz testleri ekler: `termwave_ui_layout`, `termwave_ui_output`, `termwave_ui_playback_art`, `termwave_ui_precision`, `termwave_ui_gapless`, `termwave_ui_lyrics`, `termwave_ui_click`. Kapak testi çok parçalı listede fareyle çalmayı, filtreyi, duraklatılmış parçadan geçişi, SIXEL veri akışının bağımsız çözümünü, renk/ince ayrıntı kaybını, pencere/font ölçüsü değişimini ve açılır panelleri kontrol eder. Ses modu arayüz testi ayrıca D panelini, ses kilidini, mod kalıcılığını ve desteklenmeyen parçada önceki çalmanın sürmesini denetler. `precision_tests.cpp` 133 PCM/format/aygıt kontrolünü içerir. Gerçek donanım gerekmez. Hazır görsel fixture dosyaları pakettedir; yalnız yeniden üretmek için `tests/make_artwork_fixtures.py` ve Pillow gerekir.

Windows x64 çapraz derleme, MinGW-w64 araçları PATH'teyken:

```bash
bash scripts/build-codec.sh windows
cp build-codec-windows/out/termwave_ffmpeg.dll bin/termwave_ffmpeg.dll
cmake -S . -B build-mingw -DCMAKE_TOOLCHAIN_FILE=scripts/mingw-toolchain.cmake -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF
cmake --build build-mingw --parallel
```

## Önceki sürümden güncelleme

TermWave'i kapat, bu paketi mevcut TermWave klasörünün üzerine çıkar. **`bin/termwave.exe` ve `bin/termwave_ffmpeg.dll` birlikte güncellenmeli**; kaynakları da çıkar; `%APPDATA%\TermWave` klasörünü silme. Ayarların korunur. Yeni sürümü **TermWave.cmd** ile başlat.

Daha önce fotoğraflı Windows Terminal profili oluşturduysan **ArkaPlan.cmd** dosyasını bir kez yeniden çalıştır: böylece profil yeni uygulama yolunu ve son müzik klasörünü kullanır. Arka plan ve albüm kapağı ayrı ayarlardır.

## Dosyalar ve devam

`DEVAM.md` tamamlanan işleri, mimariyi ve sıradaki kontrolleri kaydeder. Sonraki Codex oturumuna önce bu dosyayı okutabilirsin. Kaynaklar `src`, başlıklar `include/termwave`, davranış testleri `tests` klasöründe. Kontrol sonuçları `docs/VERIFICATION.md` içinde.

Windows ayar dosyası: `%APPDATA%\TermWave\settings.txt`. Eklenen terminal profili: `%LOCALAPPDATA%\Microsoft\Windows Terminal\Fragments\TermWave\termwave.json`.

## Bağımlılıklar ve kaynaklar

- [FTXUI](https://github.com/ArthurSonzogni/FTXUI): v6.0.0, MIT; lisansı `third_party/ftxui/LICENSE`.
- [miniaudio](https://github.com/mackron/miniaudio): 0.11.23, public domain veya MIT-0; lisans metni `third_party/miniaudio.h` içinde.
- [stb_image](https://github.com/nothings/stb): sabit commit; public domain veya MIT; lisans metni `third_party/stb_image.h` içinde.
- Tam kaynak adresleri ve upstream SHA-256 değerleri (yerel değişiklikler bildirilmiştir): `third_party/sources.json`.
- [Microsoft: terminal arka planları](https://learn.microsoft.com/windows/terminal/customize-settings/profile-appearance).
- [Microsoft: ayrı terminal profilleri](https://learn.microsoft.com/windows/terminal/json-fragment-extensions).

- [TagLib](https://github.com/taglib/taglib): 2.1.1, bu dağıtımda alternatif MPL 1.1 koşullarıyla; değiştirilmemiş kaynak kodu ve lisans metinleri `third_party/taglib` içinde.
- [utfcpp](https://github.com/nemtrif/utfcpp): 4.0.6, Boost Software License 1.0; kaynak ve lisans `third_party/taglib/3rdparty/utfcpp` içinde.

TermWave kaynak kodu MIT lisanslıdır; üçüncü taraf kodlar kendi lisanslarını korur.
