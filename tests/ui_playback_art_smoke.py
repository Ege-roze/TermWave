"""Track-click regression and actual SIXEL byte-stream/geometry integration."""
import collections
import os
import pathlib
import re
import shutil
import sys
import tempfile
import wave
import pyte
from wcwidth import wcwidth

from ui_layout_smoke import Session


class ImageScreen(pyte.Screen):
    """Track image damage caused by terminal text/erase operations, not just DCS."""
    def __init__(self, *args, **kwargs):
        self.image_cells = set()
        self.text_damage = 0
        self.erased_cells = 0
        super().__init__(*args, **kwargs)

    def resize(self, lines=None, columns=None):
        super().resize(lines=lines, columns=columns)
        self.image_cells = {(x, y) for x, y in self.image_cells if x < self.columns and y < self.lines}

    def draw(self, data):
        if not self.image_cells:
            return super().draw(data)
        for char in data:
            width = max(0, wcwidth(char))
            x, y = self.cursor.x, self.cursor.y
            if x + width > self.columns:
                x, y = 0, min(y + 1, self.lines - 1)
            cells = {(x + dx, y) for dx in range(width)}
            self.text_damage += len(cells & self.image_cells)
            self.image_cells -= cells
            super().draw(char)

    def erase_characters(self, count=None):
        cells = {(x, self.cursor.y) for x in range(self.cursor.x, min(self.columns, self.cursor.x + (count or 1)))}
        self.erased_cells += len(cells & self.image_cells)
        self.image_cells -= cells
        super().erase_characters(count)

    def erase_in_line(self, how=0, private=False):
        x = self.cursor.x
        cells = {p for p in self.image_cells if p[1] == self.cursor.y and (how == 2 or (how == 0 and p[0] >= x) or (how == 1 and p[0] <= x))}
        self.erased_cells += len(cells)
        self.image_cells -= cells
        super().erase_in_line(how, private)

    def erase_in_display(self, how=0, private=False):
        pos = (self.cursor.y, self.cursor.x)
        cells = {p for p in self.image_cells if how in (2, 3) or (how == 0 and (p[1], p[0]) >= pos) or (how == 1 and (p[1], p[0]) <= pos)}
        self.erased_cells += len(cells)
        self.image_cells -= cells
        super().erase_in_display(how, private)


class GraphicsSession(Session):
    screen_class = ImageScreen

    def __init__(self, *args, **kwargs):
        self.pending = ""
        self.frames = collections.deque(maxlen=16)
        self.cell = (20, 10)
        self.sixel_count = 0
        self.drop_cell_reply = kwargs.pop("drop_cell_reply", False)
        self.dimension_requests = 0
        self.sync_depth = 0
        self.sync_frames = 0
        self.sync_supported = kwargs.pop("sync_supported", True)
        super().__init__(*args, **kwargs)

    def close(self):
        super().close()
        assert self.sync_depth == 0, "Synchronized output left open on exit"

    def feed(self, data):
        self.pending += self.decoder.decode(data)
        while self.pending:
            start = self.pending.find("\x1b")
            if start < 0:
                self.stream.feed(self.pending)
                self.pending = ""
                break
            if start:
                self.stream.feed(self.pending[:start])
                self.pending = self.pending[start:]
            if len(self.pending) < 2:
                break
            if self.pending.startswith("\x1bP"):
                end = self.pending.find("\x1b\\", 2)
                if end < 0:
                    break
                payload = self.pending[:end+2]
                if payload.startswith("\x1bP0;1q"):
                    self.frames.append((self.screen.cursor.x, self.screen.cursor.y, payload))
                    self.sixel_count += 1
                    match = re.match(r'\x1bP0;1q"1;1;(\d+);(\d+)', payload)
                    w, h = map(int, match.groups())
                    ch, cw = self.cell
                    self.screen.image_cells.update((self.screen.cursor.x+x, self.screen.cursor.y+y)
                        for y in range((h+ch-1)//ch) for x in range((w+cw-1)//cw))
                self.pending = self.pending[end+2:]
                continue
            if self.pending.startswith("\x1b["):
                match = re.match(r"\x1b\[[0-?]*[ -/]*[@-~]", self.pending)
                if not match:
                    break
                sequence = match.group()
                if sequence == "\x1b[c":
                    os.write(self.master, b"\x1b[?61;4;22c")
                elif sequence == "\x1b[16t":
                    self.dimension_requests += 1
                    if self.drop_cell_reply:
                        self.drop_cell_reply = False
                        self.pending = self.pending[len(sequence):]
                        continue
                    os.write(self.master, f"\x1b[6;{self.cell[0]};{self.cell[1]}t".encode())
                elif sequence == "\x1b[?2026$p":
                    os.write(self.master, b"\x1b[?2026;2$y" if self.sync_supported else b"\x1b[?2026;0$y")
                elif sequence == "\x1b[?2026h":
                    assert self.sync_supported and self.sync_depth == 0
                    self.sync_depth = 1
                elif sequence == "\x1b[?2026l":
                    assert self.sync_depth == 1
                    self.sync_depth = 0
                    self.sync_frames += 1
                else:
                    self.stream.feed(sequence)
                self.pending = self.pending[len(sequence):]
            else:
                self.stream.feed(self.pending[:2])
                self.pending = self.pending[2:]


def decode_sixel(payload):
    """Independent decoder: verify every emitted pixel, including RLE/color planes."""
    body = payload[len("\x1bP0;1q"):-2]
    raster = re.match(r'"1;1;(\d+);(\d+)', body)
    assert raster, payload[:80]
    width, height = map(int, raster.groups())
    pixels = [[None] * width for _ in range(height)]
    palette, color, x, y, i = {}, 0, 0, 0, raster.end()
    while i < len(body):
        c = body[i]
        if c == "#":
            match = re.match(r"#(\d+)(?:;2;(\d+);(\d+);(\d+))?", body[i:])
            color = int(match[1])
            if match[2] is not None:
                palette[color] = tuple(round(int(match[n]) * 255 / 100) for n in (2,3,4))
            i += match.end()
            continue
        if c in "$-":
            x = 0
            if c == "-":
                y += 6
            i += 1
            continue
        count = 1
        if c == "!":
            match = re.match(r"!(\d+)([?-~])", body[i:])
            count, c = int(match[1]), match[2]
            i += match.end()
        else:
            assert "?" <= c <= "~", c
            i += 1
        bits = ord(c) - 63
        assert x + count <= width
        for dx in range(count):
            for bit in range(6):
                if bits & (1 << bit):
                    assert y + bit < height
                    pixels[y + bit][x + dx] = palette[color]
        x += count
    assert all(p is not None for row in pixels for p in row), "Missing pixels/planes"
    return width, height, pixels


def check_frame(session, detailed=False):
    session.pump(.2)
    assert session.frames, session.text()
    assert session.screen.image_cells, "Image was erased by subsequent text output"
    x, y, payload = session.frames[-1]
    w, h, pixels = decode_sixel(payload)
    assert w == h and w > 32
    ch, cw = session.cell
    assert x >= 1 and x*cw+w <= 35*cw and y >= 6
    assert y*ch+h < (session.screen.lines-6)*ch
    assert "Q cikis" in session.screen.display[-2], session.text()
    if detailed:
        # The 4px source stripes survive; the old 32px path averaged them away.
        row = pixels[h//4]
        red = sum(r > 220 and g < 35 for r,g,b in row)
        green = sum(g > 220 and r < 35 for r,g,b in row)
        assert red > w//5 and green > w//5, (red, green, w)
    return pixels


def check_stable(session):
    session.pump(.2)
    before = (session.sixel_count, session.screen.text_damage, session.screen.erased_cells)
    cells = set(session.screen.image_cells)
    assert cells
    session.pump(.6)
    assert before == (session.sixel_count, session.screen.text_damage, session.screen.erased_cells), "Unchanged artwork is erased/repainted on UI ticks"
    assert session.screen.image_cells == cells
    # pump() may stop between chunks of a synchronized frame. The parser
    # checks begin/end pairing; close() requires completion after app exit.


def check_no_cover_background(session):
    assert "▀" not in session.text(), "Block fallback must not appear behind a modal"
    assert not any(pixel.bg != "default" for row in session.screen.buffer.values() for pixel in row.values()), "Cover colors leaked through the modal background"


def main():
    executable, fixtures = sys.argv[1:]
    fixtures = pathlib.Path(fixtures)
    with tempfile.TemporaryDirectory(prefix="termwave-switch-art-") as temp:
        root = pathlib.Path(temp)
        music = root / "music"
        music.mkdir()
        for title, seconds, art in [("Alpha",91,"detail.png"),("Bravo",122,"teal.png"),("Charlie",153,"pink.png"),("Delta",184,"gradient.png")]:
            with wave.open(str(music/f"{title}.wav"), "wb") as wav:
                wav.setparams((1,2,8000,0,"NONE","not compressed"))
                wav.writeframes(b"\0\0" * 8000 * seconds)
            shutil.copyfile(fixtures/art, music/f"{title}.png")
        (music/"Alpha.txt").write_text("\n".join(f"Lyric line {i:02d}" for i in range(60)))
        s = GraphicsSession(executable, music, root/"settings", track_count=4, extra_args=("--null-device",))
        try:
            s.double_click("Alpha", 36)
            s.wait_for("Caliyor: Alpha")
            s.wait_for("1:31")
            check_frame(s, detailed=True)
            check_stable(s)
            assert s.sync_frames > 0, "Supported synchronized output was not used"
            s.double_click("Bravo", 36)
            s.wait_for("Caliyor: Bravo")
            s.double_click("Delta", 36)
            s.wait_for("Caliyor: Delta")
            pixels = check_frame(s)
            n = len(pixels)
            errors = []
            for y,row in enumerate(pixels):
                for x,p in enumerate(row):
                    expected = (x*255/(n-1), y*255/(n-1), (x+y)*255/(2*n-2))
                    errors.extend(abs(a-b) for a,b in zip(p,expected))
            assert sum(errors)/len(errors) < 12 and max(errors) < 50, "Adaptive palette damaged smooth colors"
            s.double_click("Bravo", 36)
            s.wait_for("Caliyor: Bravo")
            s.wait_for("2:02")
            pixels = check_frame(s)
            assert abs(pixels[0][0][1]-190) < 5
            s.send("\x1b[B")
            assert "Caliyor: Bravo" in s.text(), "Arrow selection must not switch playback"
            s.click("Oynat")
            s.wait_for("Caliyor: Charlie")
            s.wait_for("2:33")
            # A keyboard filter changes visible indices; mouse must map them.
            s.send("\x1b")
            s.send("/Alp")
            s.wait_for("1 parca")
            s.double_click("Alpha", 36)
            s.wait_for("Caliyor: Alpha")
            check_frame(s, detailed=True)
            # Suppress graphics over help/editor/device dialogs, restore after.
            s.send("\x1b")
            for key, label in [("l","Lyric line 00"),("m","KAPAK VE SOZLER"),("?","KISAYOLLAR"),("d","SES CIKISI")]:
                erases = s.screen.erased_cells
                s.send(key)
                s.wait_for(label)
                assert s.screen.erased_cells > erases, "Previous SIXEL image must be explicitly erased"
                assert not s.screen.image_cells, "SIXEL left under the modal"
                check_no_cover_background(s)
                s.frames.clear()
                s.pump(.2)
                assert not s.frames, "SIXEL painted over modal"
                if key == "l":
                    for _ in range(18): s.send("\x1b[B")
                    check_no_cover_background(s)
                s.send("\x1b")
                check_frame(s, detailed=True)
                check_stable(s)
            for width,height,cell in [(100,20,(24,12)),(124,42,(18,9)),(124,32,(20,10))]:
                s.cell = cell
                s.resize(width,height)
                check_frame(s, detailed=height>20)
                check_stable(s)
            s.resize(99,32)
            s.frames.clear()
            s.pump(.2)
            assert not s.frames, "Graphics must disappear in narrow mode"
            assert not s.screen.image_cells
            s.resize(124,32)
            check_frame(s, detailed=True)
            # Rapid switches must not leave an older asynchronously loaded cover.
            s.double_click("Bravo", 36)
            s.double_click("Charlie", 36)
            s.wait_for("Caliyor: Charlie")
            pixels = check_frame(s)
            assert abs(pixels[0][0][0]-220) < 5
            s.send(" ")
            s.wait_for("Oynat")
            s.double_click("Bravo", 36)
            s.wait_for("Duraklat")
            s.wait_for("Caliyor: Bravo")
        finally:
            s.close()
        # A SIXEL terminal without synchronized output still retains an image
        # without repainting it. A legacy text-only terminal must have clean
        # dialogs too (the reported screenshot contains block backgrounds).
        s = GraphicsSession(executable, music, root/"no-sync", track_count=4, sync_supported=False, drop_cell_reply=True)
        try:
            s.double_click("Alpha", 36)
            s.wait_for("Caliyor: Alpha")
            check_frame(s, detailed=True)
            check_stable(s)
            assert s.sync_frames == 0
            assert s.dimension_requests == 2, "A dropped initial cell-size reply must recover once"
            s.drop_cell_reply = True
            s.resize(120, 30)
            s.pump(.6)
            assert s.dimension_requests == 4 and s.screen.image_cells, "Lost cell-size reply on resize"
            check_stable(s)
        finally:
            s.close()
        s = Session(executable, music, root/"text-only", track_count=4)
        try:
            s.double_click("Alpha", 36)
            s.wait_for("▀")
            for key,label in [("l","Lyric line 00"),("m","KAPAK VE SOZLER"),("?","KISAYOLLAR"),("d","SES CIKISI")]:
                s.send(key)
                s.wait_for(label)
                check_no_cover_background(s)
                s.send("\x1b")
                s.wait_for("▀")
        finally:
            s.close()
    print("PASS: playback switching; persistent SIXEL without text damage/repaint, synchronized/legacy output, explicit erasure, lyric scrolling and all modal backgrounds, detail/pixels, resize/zoom and narrow fallback.")


if __name__ == "__main__":
    main()
