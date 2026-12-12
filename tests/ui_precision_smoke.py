"""Real D menu: modes, format display, volume lock and restart preferences."""
import pathlib
import shutil
import sys
import tempfile
import wave
from ui_layout_smoke import Session


def main():
    executable, fixtures = sys.argv[1:]
    with tempfile.TemporaryDirectory(prefix="termwave-precision-ui-") as temp:
        root = pathlib.Path(temp)
        music = root/"music"
        music.mkdir()
        with wave.open(str(music/"Source.wav"),"wb") as wav:
            wav.setparams((2,2,44100,0,"NONE","not compressed"))
            wav.writeframes(b"\0\0\0\0"*44100*30)
        shutil.copyfile(pathlib.Path(fixtures)/"aac.m4a", music/"Lossy.m4a")
        config = root/"config"
        s = Session(executable,music,config,track_count=2,extra_args=("--null-device",))
        try:
            s.double_click("Source", 36)
            s.wait_for("Caliyor: Source")
            s.send("d")
            s.click("Kaynak hizi (ses ayari acik)")
            s.click("Uygula / yeniden baglan")
            s.wait_for("Uygulama: 44100 Hz")
            s.wait_for("Kaynak: 44100 Hz / 2 kanal / 16 bit")
            s.send("\x1b")
            s.send(" ")
            s.wait_for("Oynat")
            s.send("d")
            s.click("Bit-perfect (ses sabit %100)")
            s.click("Uygula / yeniden baglan")
            s.wait_for("Ses cikisi hazir")
            s.send("\x1b")
            s.wait_for("Ses %100 sabit")
            assert "Duraklat" not in s.text(), s.text()
            s.send("+")
            s.wait_for("Fiziksel aygittan ayarla")
            saved=(config/"termwave/settings.txt").read_text()
            assert "output_policy 2" in saved and "exclusive 1" in saved and "volume 70" in saved, saved
        finally:
            s.close()
        s = Session(executable,music,config,track_count=2,extra_args=("--null-device",))
        try:
            s.double_click("Source", 36)
            s.wait_for("BIT-PERFECT")
            s.wait_for("Duraklat")
            s.double_click("M4A test aac", 36)
            s.wait_for("Bit-perfect: mono/stereo PCM WAV")
            assert "▶ Source" in s.text(), s.text()
            s.double_click("Source", 36)
            s.wait_for("Duraklat")
            s.send("d")
            s.resize(64,20)
            for label in ["Normal (48 kHz)","Bit-perfect", "Uygula / yeniden baglan", "Yenile", "Kapat / Esc"]:
                s.wait_for(label)
            s.click("Normal (48 kHz)")
            s.click("Exclusive (aygiti ozel kullan)")
            s.click("Uygula / yeniden baglan")
            s.wait_for("Uygulama: 48000 Hz")
            s.send("\x1b")
            s.resize(124,32)
            s.wait_for("70%")
            assert "Ses %100 sabit" not in s.text(), s.text()
            s.double_click("M4A test aac", 36)
            s.wait_for("Caliyor: M4A test aac")
        finally:
            s.close()
    print("PASS: source-rate and bit-perfect menu, source/output format, volume lock, paused mode switch, restart, lossy rejection, 64x20 controls and return to normal.")


if __name__ == "__main__":
    main()
