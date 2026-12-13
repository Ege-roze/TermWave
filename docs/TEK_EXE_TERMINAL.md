# TermWave 0.10.1 • Terminal

Windows x64 için tek dosyalı terminal sürümünü açmak için `TermWave-Terminal.exe` dosyasına çift tıkla. Uygulama yeni açılan klasik konsolda Windows Terminal’in başlatma takma adını arar. Kullanılabilir bir takma ad bulamazsa mevcut konsolu kullanır. Açık bir terminalden çalıştırırsan o oturumda kalır. `--here` parametresi de bu oturumu korur.

Yazı tipi, boyutlar ve renkler etkin terminal profiline bağlıdır. Bir şarkıyı seçip **M** tuşuna basarak Görüntü satırını kontrol edebilirsin. Yüksek çözünürlüklü kapak için terminalin SIXEL desteğini ve hücre ölçüsünü bildirmesi gerekir. Ölçü yanıtı kaybolursa uygulama iki kez daha dener. Destek yoksa kapak renkli bloklarla gösterilir.

Uygulama gerekli bileşenleri kullandıkça `%LOCALAPPDATA%\TermWave\Runtime` altında kendine ait bir klasöre çıkarır. `--paket` ile arka plan profili, lisanslar ve aynı sürümün taşınabilir uygulamasını içeren klasörü açabilirsin. Müzik ve playlistlerin müzik klasöründe kalır. Program Windows Terminal veya yazı tipi kurmaz.

## Tek EXE’yi yeniden derleme

Kaynak ZIP’ini açıp proje kökünde aşağıdaki komutları çalıştır. Linux üzerinde MinGW-w64 POSIX, Ninja, CMake, Python 3 ve Bash gerekir. Son doğrulama adımı Python için pefile paketini kullanır.

```sh
cmake -B build-mingw -G Ninja -DCMAKE_TOOLCHAIN_FILE=scripts/mingw-toolchain.cmake -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF -DCMAKE_EXE_LINKER_FLAGS=-s
bash scripts/build-terminal-single.sh
python3 scripts/verify-terminal.py
```

Çıktı `build-terminal/TermWave-Terminal.exe` yolundadır. Betik taşınabilir uygulamayı aynı kaynaklardan derler. Yardımcı dosyaları ve ses çözücüyü `bin` altındaki SHA-256 listesiyle doğrular. `--paket` içindeki iki kaynak arşivinden çalışıyorsan ikisini de aynı köke aç. Paketteki `online` klasörünü ve `termwave_ffmpeg.dll` dosyasını kaynak ağacındaki `bin` klasörüne kopyala.
