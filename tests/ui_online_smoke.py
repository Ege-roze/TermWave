"""Real TUI + real file/process paths, deterministic service fixtures."""
import os
import pathlib
import shutil
import sys
import tempfile
import wave

from ui_layout_smoke import Session


def main():
    executable, fixtures = sys.argv[1:]
    fixtures = pathlib.Path(fixtures)
    os.environ["TERMWAVE_ONLINE_FIXTURES"] = str(fixtures / "online")
    with tempfile.TemporaryDirectory(prefix="termwave-online-ui-") as temp:
        root = pathlib.Path(temp)
        music = root / "music"
        music.mkdir()
        with wave.open(str(music / "Test.wav"), "wb") as wav:
            wav.setparams((1, 2, 8000, 0, "NONE", "not compressed"))
            wav.writeframes(b"\0\0" * 96000)
        tools = root / "tools"
        tools.mkdir()
        helper = tools / "yt-dlp"
        helper.write_text("#!" + sys.executable + "\n" +
            "import sys,time,pathlib,shutil\n"
            "assert '--ignore-config' in sys.argv and '--no-playlist' in sys.argv\n"
            "assert '--no-remote-components' in sys.argv\n"
            "url=sys.argv[-1]\n"
            "assert url.startswith('https://music.youtube.com/watch?v=')\n"
            "if url.endswith('1'):\n print('ERROR: Simulated download failure');sys.exit(1)\n"
            "if url.endswith('2'):\n print('Indiriliyor %1',flush=True);time.sleep(20)\n"
            "target=pathlib.Path(sys.argv[sys.argv.index('--output')+1].replace('%(ext)s','mp3'))\n"
            f"shutil.copyfile({str(fixtures / 'tone.mp3')!r},target)\n"
            "print('Indiriliyor %100',flush=True)\n")
        helper.chmod(0o755)
        os.environ["TERMWAVE_TOOLS_DIR"] = str(tools)
        session = Session(executable, music, root / "settings", extra_args=("--null-device",))
        try:
            assert (music / "TermWave" / "Music").is_dir(), "Owned music folder must exist at startup"
            assert (music / "TermWave" / "Media").is_dir(), "Owned asset folder must exist at startup"
            session.send("\r")
            session.send("m")
            session.click("Soz bul / kaydet")
            session.wait_for("Correct artist")
            assert not list(music.rglob("lyrics.*")), "Search must not save a guessed match"
            session.click("Wrong artist")
            session.wait_for("Sure farkli:")
            session.click("Correct artist")
            session.click("[ Soz kaydet ]")
            session.wait_for("Zamanli sozler kaydedildi")
            saved = list(music.rglob("lyrics.lrc"))
            assert len(saved) == 1 and "Correct first" in saved[0].read_text()
            session.click("Plain artist")
            session.click("[ Soz kaydet ]")
            session.wait_for("Duz metin sozler kaydedildi")
            assert not list(music.rglob("lyrics.lrc"))
            saved = list(music.rglob("lyrics.txt"))
            assert len(saved) == 1 and saved[0].read_text().startswith("Plain first")
            session.send("\x1b")
            session.send("l")
            session.wait_for("Plain second")
            session.send("\x1b")
            session.click("Sarki ekle")
            session.click("Internetten")
            session.wait_for("Bir sarki sec.")
            rows = session.screen.display
            title_row = next(i for i, row in enumerate(rows) if "Bir sarki sec." in row)
            left = rows[title_row].index("Bir sarki sec.")
            right = len(rows[title_row]) - left  # Centered panel, borders can merge with the library.
            assert all(not row[left:right].strip() for row in rows[title_row+1:title_row+4]), session.text()
            buttons = rows[title_row+4]
            assert "[ Indir ]" in buttons and "Iptal / Kapat" in buttons
            session.send("Kevin MacLeod\r")
            session.wait_for("Test Song 0")
            session.wait_for("▀")
            rows = session.screen.display
            assert "Test Song 0 /" in rows[title_row] and "Album:" in rows[title_row+1], session.text()
            assert "sonuc." in rows[title_row+2] and rows[title_row+4][left:right] == buttons[left:right]
            for width, height in [(64,20), (100,26), (124,32)]:
                session.resize(width,height)
                session.wait_for("[ Indir ]")
                session.wait_for("Iptal / Kapat")
            session.click("Test Song 1")
            assert not list(music.rglob("*.mp3")), "Selecting a row must not download"
            session.click("[ Indir ]")
            session.wait_for("Simulated download failure")
            assert not list(music.rglob("*.mp3"))
            session.click("Test Song 2")
            session.click("[ Indir ]")
            session.wait_for("Indiriliyor %1")
            session.click("Iptal / Kapat")
            session.wait_for("Islem iptal edildi")
            assert not list(music.rglob("*.mp3"))
            assert not list((music / "TermWave" / ".partial").iterdir())
            session.click("Test Song 0")
            session.click("[ Indir ]")
            session.wait_for("SOZ BUL / KAYDET - LRCLIB")
            session.wait_for("Correct artist")
            tracks = list((music / "TermWave" / "Music").glob("*.mp3"))
            assert len(tracks) == 1 and "Test Song 0" in tracks[0].name
            assert not list(music.rglob("lyrics.lrc")), "Download must wait for the lyric selection"
            session.click("Correct artist")
            session.click("[ Soz kaydet ]")
            session.wait_for("Zamanli sozler kaydedildi")
            assert len(list(music.rglob("lyrics.lrc"))) == 1
            assert len(list(music.rglob("cover.image"))) == 1
            session.send("\x1b")
            session.wait_for("2 parca")
            session.send("a")
            source = root / "Local import.flac"
            shutil.copyfile(fixtures / "tone.flac", source)
            session.click("Istege bagli:")
            session.send(str(source))
            session.click("Bilgisayarimdan")
            session.wait_for("SOZ BUL / KAYDET - LRCLIB")
            session.wait_for("Correct artist")
            session.send("\x1b")
            session.wait_for("3 parca")
            assert source.read_bytes() == (music / "TermWave" / "Music" / source.name).read_bytes()
            assert not (music / "TermWave" / "Music" / "TermWave").exists()
            print("UI online: explicit lyric choice, timed/plain replacement, thumbnail, resize, failure, cancellation, download -> lyrics, local import passed")
        finally:
            session.send("\x1b")
            session.close()


if __name__ == "__main__":
    main()
