"""Real FTXUI regression: import a cover, play, resize, and restart (Unix + pyte)."""
import codecs
import fcntl
import os
import pathlib
import pty
import select
import shutil
import signal
import struct
import subprocess
import sys
import tempfile
import termios
import time
import wave

import pyte


class Session:
    screen_class = pyte.Screen

    def __init__(self, executable, folder, config, width=124, height=32, extra_args=(), track_count=1):
        self.master, slave = pty.openpty()
        fcntl.ioctl(slave, termios.TIOCSWINSZ, struct.pack("HHHH", height, width, 0, 0))
        outer = self

        class Screen(self.screen_class):
            def write_process_input(self, data):
                os.write(outer.master, data.encode())

        self.screen = Screen(width, height)
        self.stream = pyte.Stream(self.screen)
        self.decoder = codecs.getincrementaldecoder("utf-8")(errors="replace")
        env = dict(os.environ, TERM="xterm-256color", COLORTERM="truecolor", XDG_CONFIG_HOME=str(config))
        args = [executable, *([str(folder)] if folder is not None else []), *extra_args]
        self.process = subprocess.Popen(args, stdin=slave, stdout=slave,
                                        stderr=subprocess.DEVNULL, env=env, start_new_session=True)
        os.close(slave)
        self.wait_for(f"{track_count} parca")

    def feed(self, data):
        self.stream.feed(self.decoder.decode(data))

    def pump(self, seconds=0.2):
        deadline = time.monotonic() + seconds
        while time.monotonic() < deadline:
            if select.select([self.master], [], [], 0.02)[0]:
                try:
                    data = os.read(self.master, 65536)
                except OSError:
                    break
                self.feed(data)

    def text(self):
        return "\n".join(self.screen.display)

    def wait_for(self, label):
        deadline = time.monotonic() + 5
        while label not in self.text() and time.monotonic() < deadline:
            self.pump()
        assert label in self.text(), f"Missing {label}\n{self.text()}"

    def send(self, text):
        os.write(self.master, text.encode())
        self.pump()

    def click(self, label, column_min=0):
        for y, line in enumerate(self.screen.display):
            x = line.find(label, column_min)
            if x >= 0:
                self.send(f"\x1b[<0;{x+2};{y+1}M\x1b[<0;{x+2};{y+1}m")
                return
        raise AssertionError(f"Cannot click {label}\n{self.text()}")

    def resize(self, width, height):
        self.screen.resize(lines=height, columns=width)
        fcntl.ioctl(self.master, termios.TIOCSWINSZ, struct.pack("HHHH", height, width, 0, 0))
        os.kill(self.process.pid, signal.SIGWINCH)
        self.pump(0.3)

    def double_click(self, label, column_min=0):
        for y, line in enumerate(self.screen.display):
            x = line.find(label, column_min)
            if x >= 0:
                click = f"\x1b[<0;{x+2};{y+1}M\x1b[<0;{x+2};{y+1}m"
                self.send(click * 2)
                return
        raise AssertionError(f"Cannot double-click {label}\n{self.text()}")

    def check_cover(self):
        self.wait_for("▀")
        display = self.screen.display
        cells = [(x, y) for y, line in enumerate(display) for x, char in enumerate(line) if char == "▀"]
        xs, ys = {x for x, _ in cells}, {y for _, y in cells}
        assert len(xs) == len(ys) * 2, ("Clipped/non-square cover", self.text())
        assert len(cells) == len(xs) * len(ys), ("Incomplete cover", self.text())
        assert 0 < min(xs) and max(xs) < 35 and min(ys) > 5, self.text()
        assert "SIMDI CALAN" in display[5] and "KUTUPHANE" in display[5][36:], self.text()
        for x, y in cells:
            pixel = self.screen.buffer[y][x]
            assert pixel.fg != "default" and pixel.bg != "default", "Missing image colors"
        assert "Q cikis" in display[-2] and "Caliyor:" in display[-1], self.text()
        assert "Duraklat" in display[-3], self.text()
        return len(ys)

    def close(self):
        try:
            self.send("q")
            # Continue reading while the player flushes its last SIXEL frame.
            # Waiting on a full PTY can block the child or miss the closing
            # synchronized-output sequence even on a successful exit.
            deadline = time.monotonic() + 3
            while self.process.poll() is None and time.monotonic() < deadline:
                self.pump(.05)
            self.process.wait(timeout=max(0, deadline-time.monotonic()))
            self.pump(.5)
            assert self.process.returncode == 0
        finally:
            if self.process.poll() is None:
                self.process.kill()
                self.process.wait()
            os.close(self.master)


def main():
    executable, fixture = sys.argv[1:]
    with tempfile.TemporaryDirectory(prefix="termwave-layout-") as temp:
        root = pathlib.Path(temp)
        music = root / "music"
        music.mkdir()
        with wave.open(str(music / "Layout.wav"), "wb") as wav:
            wav.setparams((1, 2, 8000, 0, "NONE", "not compressed"))
            wav.writeframes(b"\0\0" * 32000)
        # Include an album tag to exercise the optional album row in the panel.
        track = music / "Layout.wav"
        album = b"Layout album\0"
        info = b"INFOIPRD" + struct.pack("<I", len(album)) + album
        if len(album) % 2:
            info += b"\0"
        data = track.read_bytes() + b"LIST" + struct.pack("<I", len(info)) + info
        track.write_bytes(data[:4] + struct.pack("<I", len(data) - 8) + data[8:])
        photo = root / "chosen.png"
        shutil.copyfile(fixture, photo)
        config = root / "settings"
        session = Session(executable, music, config)
        try:
            session.wait_for("kapak gorseli yok")
            session.send("\r")
            session.wait_for("Caliyor:")
            session.send("m")
            session.wait_for("KAPAK VE SOZLER")
            session.click("Istege bagli:")
            session.send(str(photo))
            session.click("Parcaya kapak sec")
            session.wait_for("Kaydedildi.")
            session.send("\x1b")
            session.check_cover()
            photo.unlink()
            heights = {}
            for width, height in [(124, 30), (100, 27), (100, 26), (100, 20), (120, 38), (124, 42), (124, 32)]:
                session.resize(width, height)
                heights[height] = session.check_cover()
                if height >= 27:
                    assert "Layout album" in session.text(), session.text()
            assert heights[20] < heights[32] < heights[42] == 16, heights
            session.resize(99, 32)
            assert "SIMDI CALAN" not in session.text(), session.text()
            assert "KUTUPHANE" in session.text() and "Q cikis" in session.text(), session.text()
            session.resize(124, 32)
            session.check_cover()
        finally:
            session.close()
        session = Session(executable, music, config, 124, 30)
        try:
            session.send("\r")
            session.check_cover()
        finally:
            session.close()
    print("PASS: imported artwork stays visible at 20/26/27/30/32/38/42 rows, resizes square, preserves controls, returns after narrow mode and restart.")


if __name__ == "__main__":
    main()
