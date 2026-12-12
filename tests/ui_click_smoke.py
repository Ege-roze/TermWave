"""Playback color is separate from selection; only a deliberate double-click plays."""
import pathlib
import shutil
import sys
import tempfile
import wave
from ui_layout_smoke import Session


def packet(s, label, column_min=36):
    for y, line in enumerate(s.screen.display):
        x = line.find(label, column_min)
        if x >= 0:
            return f'\x1b[<0;{x+2};{y+1}M\x1b[<0;{x+2};{y+1}m'
    raise AssertionError(f'Missing {label}\n{s.text()}')


def colors(s, playing, names=('Alpha', 'Bravo', 'Charlie')):
    for name in names:
        for y, line in enumerate(s.screen.display):
            x = line.find(name, 36)
            if x < 0:
                continue
            cell = s.screen.buffer[y][x]
            if name == playing:
                assert cell.bold and cell.fg not in ('default', 'black'), (name, cell)
                assert '▶ ' + name in line, line
            else:
                assert not cell.bold and cell.fg in ('default', 'black'), (name, cell)
            break
        else:
            raise AssertionError(f'Missing library row {name}\n{s.text()}')


def main():
    executable, fixtures = sys.argv[1:]
    with tempfile.TemporaryDirectory(prefix='termwave-click-') as tmp:
        root = pathlib.Path(tmp); music = root / 'music'; music.mkdir()
        for name in ('Alpha', 'Bravo', 'Charlie'):
            with wave.open(str(music / (name + '.wav')), 'wb') as w:
                w.setparams((1, 2, 8000, 0, 'NONE', ''))
                w.writeframes(b'\0\0' * 8000 * 60)
            shutil.copyfile(pathlib.Path(fixtures) / 'pink.png', music / (name + '.png'))
        s = Session(executable, music, root / 'settings', track_count=3, extra_args=('--null-device',))
        try:
            s.click('Alpha', 36)
            assert 'Caliyor:' not in s.text(), 'First click started playback'
            s.click('Bravo', 36)
            assert 'Caliyor:' not in s.text(), 'Two different rows counted as double-click'
            s.double_click('Alpha', 36)
            s.wait_for('Caliyor: Alpha'); s.wait_for('▀')
            colors(s, 'Alpha')
            s.click('Bravo', 36)
            assert 'Caliyor: Alpha' in s.text(), 'Single click switched song'
            colors(s, 'Alpha')
            # Hover must not recolor the playing row or move the selection.
            hit = packet(s, 'Charlie').split('M')[0].replace('[<0;', '[<35;') + 'M'
            s.send(hit)
            colors(s, 'Alpha')
            s.send('\x1b')
            s.send(packet(s, 'Bravo') + packet(s, 'Charlie'))
            assert 'Caliyor: Alpha' in s.text()
            s.send('\x1b'); s.click('Bravo', 36); s.pump(.65); s.click('Bravo', 36)
            assert 'Caliyor: Alpha' in s.text(), 'Slow clicks switched song'
            s.send('\x1b')
            press = packet(s, 'Bravo').split('M')[0] + 'M'
            s.send(press * 2)
            assert 'Caliyor: Alpha' in s.text(), 'Press without release counted twice'
            s.send('\x1b'); s.click('Bravo', 36); s.send('\x1b[B'); s.click('Bravo', 36)
            assert 'Caliyor: Alpha' in s.text(), 'Keyboard navigation did not break click pair'
            # A click on the folder field must break the pair even though the
            # library menu never receives that click. Coordinates are header row 3.
            s.send('\x1b')
            s.send(packet(s, 'Bravo') + '\x1b[<0;15;3M\x1b[<0;15;3m' + packet(s, 'Bravo'))
            assert 'Caliyor: Alpha' in s.text(), 'Outside click did not break click pair'
            s.send('\x1b'); s.double_click('Bravo', 36)
            s.wait_for('Caliyor: Bravo'); colors(s, 'Bravo')
            s.send(' '); s.click('Charlie', 36)
            colors(s, 'Bravo')
            assert 'Caliyor: Bravo' in s.text(), 'Single click changed paused song'
            s.send('\r'); s.wait_for('Caliyor: Charlie'); colors(s, 'Charlie')
            # Filtering changes row indices; color and double-click use identity.
            s.send('/Br'); s.wait_for('1 parca')
            colors(s, 'Charlie', ('Bravo',))
            s.double_click('Bravo', 36); s.wait_for('Caliyor: Bravo')
            colors(s, 'Bravo', ('Bravo',))
            s.send('\x1b'); s.wait_for('3 parca')
            s.click('Alpha', 36); s.click('Oynat')
            s.wait_for('Caliyor: Alpha'); colors(s, 'Alpha')
            s.send('n'); s.wait_for('Caliyor: Bravo'); colors(s, 'Bravo')
        finally:
            s.close()
    print('PASS: playback color, single/double/slow/mixed/held clicks, hover, pause, Enter, button, next and filtering.')


if __name__ == '__main__':
    main()
