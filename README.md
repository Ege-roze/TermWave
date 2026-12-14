# TermWave

TermWave, Windows Terminal içinde çalışan, C++23 ile geliştirilmiş açık kaynaklı bir müzik çalardır. Geleneksel müzik oynatıcılarının temel özelliklerini etkileşimli bir terminal arayüzünde bir araya getirir. Yerel müzik koleksiyonunu düzenlemene, çevrimdışı müzik dinlemene, internetten yeni parçalar eklemene ve şarkı sözlerini müzikle eş zamanlı takip etmene olanak tanır.

**Güncel kaynak kod sürümü:** v0.11.2

## İndir

- [Windows x64 — en son yayınlanan sürüm](https://github.com/Ege-roze/TermWave/releases/latest): Windows x64 ZIP paketini indir, tamamını çıkar ve `TermWave.cmd` dosyasını aç. Hazır paketi kullanmak için kaynak kodu derlemene gerek yoktur.
- [Tüm yayınlanan sürümler](https://github.com/Ege-roze/TermWave/releases)

## Temel özellikler

- **Müzik oynatma:** MP3, FLAC, WAV ve M4A (ALAC/AAC) desteği. Ses dosyalarını bütünüyle belleğe yüklemeden akışlı oynatma.
- **Müzik kütüphanesi:** Alt klasörleri tarama, şarkı arama, yerel dosyaları içe aktarma ve müzik koleksiyonunu düzenleme.
- **Çalma listeleri:** Özel playlist oluşturma, düzenleme ve kaydetme; karışık çalma ve tekrar seçenekleri.
- **İnternetten müzik ekleme:** Şarkı veya sanatçı adına göre arama, kapak önizlemesi ve MP3 indirme. Birincil kaynakta uygun eşleşme bulunamazsa alternatif kaynak otomatik olarak taranır.
- **Şarkı sözleri:** Otomatik söz arama, uygun kaydı seçip kaydetme, zaman damgalı sözleri müzikle eş zamanlı gösterme ve düz metin desteği.
- **Albüm kapakları:** Gömülü kapakları otomatik okuma, özel şarkı veya albüm kapağı ekleme ve kapaktan türetilen arayüz vurgu renkleri.
- **Mini oynatıcı:** Müzik kesilmeden küçük oynatıcı görünümüne geçiş; kapak, çalma kontrolleri, şarkı listesi ve tek satırlık söz görünümü.
- **Gerçek zamanlı ses görselleştirme:** Çalan ses verisinden hesaplanan 32 bantlı FFT spektrumu.
- **Gelişmiş ses çıkışı:** Ses aygıtı seçimi, WASAPI paylaşımlı ve exclusive modları, kaynak örnekleme hızı ve uyumlu kayıpsız dosya/aygıtlarda bit-perfect oynatma.
- **Kesintisiz parça geçişi (gapless):** Uyumlu ses biçimleri arasında otomatik kesintisiz geçiş.
- **Kişiselleştirme:** Terminal arka planına özel fotoğraf ekleme, fare ve klavye kontrolleri, pencere boyutuna uyarlanan arayüz ve tercihlerin saklanması.

Yerel müzik dinlemek için internet bağlantısı gerekmez. İnternetten parça ve söz arama özellikleri ise ilgili dış servislerin erişilebilirliğine bağlıdır.

## v0.11.2 yenilikleri

- Normal oynatıcıda **Şimdi Çalan** bölümünde albüm kapağının altına sığmayan şarkı adları otomatik olarak sağdan sola kayar. Kısa başlıklar, kapak, sanatçı ve albüm bilgileri sabit kalır.

Önceki sürümlerin yenilikleri ve hata düzeltmeleri için [sürüm notlarına](docs/CHANGELOG.md) göz atabilirsin.

## Belgeler

- [Türkçe kullanım ve derleme rehberi](README_TR.md)
- [Tek EXE terminal sürümü kılavuzu](docs/TEK_EXE_TERMINAL.md)
- [Sürüm notları](docs/CHANGELOG.md)
- [Test ve doğrulama bilgileri](docs/VERIFICATION.md)

## Lisans

TermWave kodu [MIT](LICENSE) lisanslıdır. Üçüncü taraf bağımlılıklar [kendi lisanslarına](THIRD_PARTY_NOTICES.txt) tabidir.
