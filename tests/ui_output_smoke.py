"""Exercise D menu selection, apply, persistence and small-window controls."""
import pathlib
import sys
import tempfile
import wave
from ui_layout_smoke import Session


def main():
    with tempfile.TemporaryDirectory(prefix="termwave-output-") as temp:
        root = pathlib.Path(temp)
        music = root / "music"
        music.mkdir()
        with wave.open(str(music / "Output.wav"), "wb") as wav:
            wav.setparams((1, 2, 8000, 0, "NONE", "not compressed"))
            wav.writeframes(b"\0\0" * 8000 * 30)
        config = root / "config"
        session = Session(sys.argv[1], music, config, extra_args=("--null-device",))
        try:
            session.send("\r")
            session.wait_for("Caliyor:")
            session.send("d")
            session.wait_for("SES CIKISI")
            session.wait_for("NULL Playback Device")
            session.send("\x1b[B")
            session.click("Uygula / yeniden baglan")
            session.wait_for("parca ayni konumdan devam ediyor")
            saved = (config / "termwave/settings.txt").read_text()
            assert 'output "Null:' in saved, saved
            session.click("Yenile")
            session.wait_for("NULL Playback Device")
            # All controls remain reachable even in the minimum supported size.
            session.resize(64, 20)
            session.wait_for("Uygula / yeniden baglan")
            session.wait_for("Yenile")
            session.wait_for("Kapat / Esc")
            session.send("\x1b")
            session.resize(124, 32)
            session.send(" ")
            session.wait_for("Oynat")
            session.send("d")
            session.click("Uygula / yeniden baglan")
            session.wait_for("Ses cikisi hazir")
            session.send("\x1b")
            assert "Duraklat" not in session.text(), session.text()
        finally:
            session.send("\x1b")
            session.close()
        session = Session(sys.argv[1], music, config, extra_args=("--null-device",))
        try:
            session.send("d")
            session.wait_for("Etkin: NULL Playback Device")
            session.click("Uygula / yeniden baglan")
            session.wait_for("Ses cikisi hazir")
            assert (config / "termwave/settings.txt").read_text() == saved
        finally:
            session.send("\x1b")
            session.close()
    print("PASS: D menu, output selection, refresh, running/paused apply, 64x20 controls, saved device on restart.")


if __name__ == "__main__":
    main()
