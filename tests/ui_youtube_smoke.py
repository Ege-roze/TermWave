"""Exercise both search routes, the shared terminal menu and the lyric handoff."""
import os
from pathlib import Path
import shutil
import sys
import tempfile

from ui_layout_smoke import Session


def main():
    executable, fixtures = sys.argv[1:]
    fixtures = Path(fixtures).resolve()
    with tempfile.TemporaryDirectory(prefix="termwave-yt-") as temp:
        root = Path(temp)
        music, service = root / "music", root / "service"
        music.mkdir()
        shutil.copyfile(fixtures / "gap-a.wav", music / "Test.wav")
        shutil.copytree(fixtures / "online", service)
        os.environ.update(TERMWAVE_TOOLS_DIR=str(root), TERMWAVE_ONLINE_FIXTURES=str(service))
        calls = root / "calls"
        helper = root / "yt-dlp"
        helper.write_text("#!" + sys.executable + "\n" + r'''
import json, pathlib, sys, shutil, time
args = sys.argv[1:]
url = args[-1]
with pathlib.Path(__file__).with_name("calls").open("a") as log:
    print(url, file=log)
assert args[-2] == "--" and "--ignore-config" in args and "--no-remote-components" in args
if url.startswith("ytsearch8:"):
    assert "--skip-download" in args and "--flat-playlist" in args and "--dump-single-json" in args
    if url.endswith("broken"):
        sys.exit(1)
    if url.endswith("wait"):
        time.sleep(20)
    entries = [
        {"title":"Wrong artist - Duplicated ID", "id":"TestAudio01"},
        {"title":"Artist - New song [Official Video]", "id":"TestVideo01", "channel":"Music Channel", "duration":155},
        {"title":"Another title", "id":"TestVideo01"},
        {"title":"Singer - New song (Live)", "id":"TestVideo02", "channel":"Concert Hall", "duration":186}
    ]
    if url.endswith("nothing"):
        entries = []
    if url.endswith("only"):
        entries = entries[1:]
    print(json.dumps({"entries":entries}))
    sys.exit(0)
assert url == "https://www.youtube.com/watch?v=TestVideo01"
assert "--no-playlist" in args and "--extract-audio" in args and args[args.index("--audio-format")+1] == "mp3"
target = pathlib.Path(args[args.index("--output")+1].replace("%(ext)s","mp3"))
''' + f"shutil.copyfile({str(fixtures / 'tone.mp3')!r},target)\n")
        helper.chmod(0o755)
        session = Session(executable, music, root / "config", extra_args=("--null-device",))

        def search(query):
            session.send("a")
            session.click("Internetten")
            session.wait_for("Bir sarki sec.")
            session.send(query + "\r")

        def row_cell(label):
            for y,line in enumerate(session.screen.display):
                if label in line:
                    x = line.index(label)
                    return x+1, y+1, session.screen.buffer[y][x].reverse
            raise AssertionError(session.text())

        try:
            search("Kevin MacLeod - Test Song 0")
            session.wait_for("3 sonuc.")
            assert not calls.exists() and "Bunu mu" not in session.text(), session.text()
            session.send("\x1b")
            search("New song")
            session.wait_for("5 sonuc.")
            session.wait_for("▀")
            expected = ["Bunu mu arıyordunuz?", "New song - Artist", "New song (Live)", "Diğer sonuçlar", "Test Song 0"]
            positions = [session.text().index(label) for label in expected]
            assert positions == sorted(positions) and "Duplicated ID" not in session.text(), session.text()
            x,y,_ = row_cell("New song (Live)")
            session.send(f"\x1b[<35;{x};{y}M")
            assert row_cell("New song - Artist")[2] and not row_cell("New song (Live)")[2], session.text()
            session.send(f"\x1b[<65;{x};{y}M")
            session.wait_for("Kanal: Concert Hall")
            assert row_cell("New song (Live)")[2] and not row_cell("New song - Artist")[2]
            session.click("Diğer sonuçlar")
            session.click("Bunu mu arıyordunuz?")
            session.wait_for("Kanal: Concert Hall")
            session.send("\x1b[B")
            session.wait_for("Test Song 0 / Kevin MacLeod")
            session.send("\x1b[A")
            session.wait_for("Kanal: Concert Hall")
            session.resize(64, 20)
            session.send("\x1b[F")
            session.wait_for("Test Song 2 /")
            session.send("\x1b[H")
            session.wait_for("Bunu mu arıyordunuz?")
            session.resize(124, 32)
            session.click("Test Song 1")
            session.wait_for("Test Song 1 /")
            session.click("New song - Artist")
            session.wait_for("New song / Artist")
            session.send("\x1b")
            search("New song")
            session.wait_for("5 sonuc.")
            session.wait_for("▀")
            assert calls.read_text().splitlines() == ["ytsearch8:New song"]
            # The displayed image must survive a later unavailable thumbnail.
            (service / "cover.png").unlink()
            session.click("[ Indir ]")
            session.wait_for("SOZ BUL / KAYDET - LRCLIB")
            session.wait_for("New song Artist")
            session.wait_for("Correct artist")
            assert "Music Channel" not in session.text() and "Official Video" not in session.text()
            assert (music / "TermWave" / "Music" / "Artist - New song.mp3").exists()
            assert len(list(music.rglob("cover.image"))) == 1
            assert not list(music.rglob("lyrics.*"))
            session.click("Correct artist")
            x,y,_ = row_cell("Wrong artist")
            session.send(f"\x1b[<35;{x};{y}M")
            assert row_cell("Correct artist")[2] and not row_cell("Wrong artist")[2]
            session.click("[ Soz kaydet ]")
            session.wait_for("Zamanli sozler kaydedildi")
            assert len(list(music.rglob("lyrics.lrc"))) == 1
            session.send("\x1b")
            session.wait_for("2 parca")
            shutil.copyfile(fixtures / "online" / "cover.png", service / "cover.png")
            search("broken")
            session.wait_for("Ek arama tamamlanamadi")
            assert "Test Song 0" in session.text() and "Bunu mu" not in session.text()
            session.send("\x1b")
            search("broken")
            session.wait_for("Ek arama tamamlanamadi")
            assert calls.read_text().splitlines().count("ytsearch8:broken") == 2
            session.send("\x1b")
            search("wait")
            session.wait_for("Diger eslesmeler araniyor")
            session.click("Iptal / Kapat")
            session.wait_for("Islem iptal edildi")
            assert "Test Song 0" in session.text() and "Bunu mu" not in session.text()
            session.click("Test Song 2")
            session.wait_for("Test Song 2 / Kevin MacLeod")
            session.send("\x1b")
            search("wait")
            session.wait_for("Diger eslesmeler araniyor")
            session.send("\x1b")
            session.wait_for("Sarki ekle")
            assert "INTERNETTEN SARKI EKLE" not in session.text()
            (service / "music.json").write_text('{"contents":[]}')
            search("only")
            session.wait_for("2 sonuc.")
            assert "Bunu mu arıyordunuz?" in session.text() and "Diğer sonuçlar" not in session.text()
            session.send("\x1b")
            search("nothing")
            session.wait_for("Sarki bulunamadi")
            assert "Bunu mu" not in session.text()
            print("Search routing, single-list navigation, MP3 URL, automatic lyric search, cancellation and failures passed")
        finally:
            session.send("\x1b")
            session.close()


if __name__ == "__main__":
    main()
