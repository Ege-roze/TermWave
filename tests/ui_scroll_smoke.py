"""Scrolling changes the viewport, never the selected track or transport target."""
import pathlib
import re
import sys
import tempfile
import wave
from ui_layout_smoke import Session


def rows(s):
    # Library starts below its title and ends above the three-line lyric strip.
    title_y = next(y for y, line in enumerate(s.screen.display) if 'KUTUPHANE' in line)
    left = s.screen.display[title_y].index('KUTUPHANE') - 2
    result = []
    for y in range(title_y + 1, len(s.screen.display)):
        line = s.screen.display[y]
        if line[left] in '╰└':
            break
        match = re.search(r'Track (\d\d)', line[left:])
        if match:
            x = left + match.start()
            # Long names must stay aligned on the left when scrolling/focusing.
            assert x == left + 3, ('Left-clipped title', line)
            result.append((int(match[1]), x, y))
    return result


def scroll(s, count, down=True, x=None, y=None):
    if x is None:
        _, x, y = rows(s)[len(rows(s)) // 2]
    s.send(f'\x1b[<{65 if down else 64};{x+1};{y+1}M' * count)


def no_false_selection(s):
    assert 'Caliyor: Track 00' in s.text(), s.text()
    assert 'Duraklat' in s.screen.display[-3], s.text()
    for number, x, y in rows(s):
        cell = s.screen.buffer[y][x]
        if number != 0:
            assert cell.bg == 'default', ('Scrolled row became selected', number, cell)
            assert not cell.bold, ('Scrolled row became playing', number, cell)


def main():
    executable = sys.argv[1]
    with tempfile.TemporaryDirectory(prefix='termwave-scroll-') as tmp:
        root = pathlib.Path(tmp); music = root / 'music'; music.mkdir()
        for index in range(70):
            # Long-title animation has its own deterministic marquee tests.
            name = f'Track {index:02d}'
            with wave.open(str(music / (name + '.wav')), 'wb') as w:
                w.setparams((1, 2, 8000, 0, 'NONE', ''))
                w.writeframes(b'\0\0' * 8000 * 180)
        s = Session(executable, music, root / 'settings', track_count=70,
                    extra_args=('--null-device',))
        try:
            s.double_click('Track 00', 36); s.wait_for('Duraklat')
            start = rows(s)
            scroll(s, 8)
            assert rows(s)[0][0] > start[0][0], s.text()
            no_false_selection(s)
            # Hover over a newly exposed row must not move the white selection.
            _, x, y = rows(s)[2]
            s.send(f'\x1b[<35;{x+1};{y+1}M')
            no_false_selection(s)
            before = rows(s)
            s.click('Duraklat'); s.wait_for('Oynat')
            assert 'Caliyor: Track 00' in s.text() and rows(s) == before, s.text()
            s.click('Oynat'); s.wait_for('Duraklat')
            no_false_selection(s)
            # Wheel outside the library cannot hit its offscreen logical rows.
            scroll(s, 4, x=15, y=27)
            assert rows(s) == before, s.text()
            scroll(s, 100); assert rows(s)[-1][0] == 69, s.text()
            no_false_selection(s)
            s.resize(100, 20); no_false_selection(s)
            scroll(s, 100, down=False); assert rows(s)[0][0] == 0, s.text()
            s.resize(124, 32)
            # A deliberate selection stays selected when scrolled offscreen.
            s.click('Track 02', 36); s.wait_for('Oynat')
            scroll(s, 9)
            s.click('Oynat'); s.wait_for('Caliyor: Track 02')
            assert any(n == 2 for n, _, _ in rows(s)), s.text()
            # Hit-testing after scrolling uses the displayed track, then two clicks play.
            scroll(s, 10)
            target, _, _ = rows(s)[3]
            s.click(f'Track {target:02d}', 36)
            assert 'Caliyor: Track 02' in s.text(), s.text()
            s.send('\r'); s.wait_for(f'Caliyor: Track {target:02d}')
            scroll(s, 3)
            target, _, _ = rows(s)[4]
            s.double_click(f'Track {target:02d}', 36)
            s.wait_for(f'Caliyor: Track {target:02d}')
            # Keyboard navigation deliberately selects and reveals rows.
            s.send('\x1b[H'); s.send('\r'); s.wait_for('Caliyor: Track 00')
            s.send('\x1b[F'); assert rows(s)[-1][0] == 69, s.text()
            s.send('\r'); s.wait_for('Caliyor: Track 69')
            s.send('\x1b[5~')
            focused = [n for n, x, y in rows(s) if s.screen.buffer[y][x].bg != 'default']
            assert len(focused) == 1 and 40 < focused[0] < 69, (focused, s.text())
            # Filtering from the bottom clamps the viewport, including zero results.
            s.send('/Track 01'); s.wait_for('1 parca')
            assert [n for n, _, _ in rows(s)] == [1], s.text()
            s.send(' missing'); s.wait_for('Parca bulunamadi.')
            s.send('\x1b'); s.wait_for('70 parca')
            assert rows(s)[0][0] == 0, s.text()
        finally:
            s.close()
    print('PASS: scroll/hover preserve selection and transport, bounds, resize, long titles, click hit-testing, Enter, double-click, keyboard and filter reset.')


if __name__ == '__main__':
    main()
