"""Timed modal highlight follows playback without moving the viewport."""
import pathlib
import sys
import tempfile
import wave
from ui_layout_smoke import Session


def three_line_layout(executable):
    with tempfile.TemporaryDirectory(prefix='termwave-compact-') as tmp:
        root = pathlib.Path(tmp)
        music = root / 'music'
        music.mkdir()
        for name in ['Timed', 'Plain', 'Without']:
            with wave.open(str(music / (name + '.wav')), 'wb') as w:
                w.setparams((1, 2, 8000, 0, 'NONE', ''))
                w.writeframes(b'\0\0' * 8000 * 60)
        (music / 'Timed.lrc').write_text('[00:00.00]Previous timed lyric\n[00:03.00]Current timed lyric\n[00:09.00]Next timed lyric\n')
        (music / 'Plain.txt').write_text('Plain lyric visible\nSecond plain lyric\n')
        s = Session(executable, music, root / 'settings', track_count=3,
                    extra_args=('--null-device',))
        try:
            for title, expected in [('Timed', 'Previous timed lyric'),
                                    ('Plain', 'Plain lyric visible'),
                                    ('Without', 'Kapak / soz eklemek')]:
                s.resize(124, 32)
                s.double_click(title, 36)
                s.wait_for(expected)
                s.send(' ')
                if title == 'Timed':
                    s.send('\x1b[C')
                    expected = 'Current timed lyric'
                for width, height in [(124, 26), (100, 20), (64, 20), (100, 27), (124, 32)]:
                    s.resize(width, height)
                    assert expected in s.text(), f'Missing lyrics at {width}x{height}\n{s.text()}'
                    assert 'Q cikis' in s.screen.display[-2], 'Controls were pushed off screen'
                    assert 'Caliyor:' in s.screen.display[-1], 'Status was pushed off screen'
                    if title == 'Timed':
                        assert 'Previous timed lyric' in s.screen.display[-7], 'Previous lyric missing'
                        assert expected in s.screen.display[-6], 'Current lyric is not in the middle'
                        assert 'Next timed lyric' in s.screen.display[-5], 'Next lyric missing'
                    elif title == 'Plain':
                        assert 'zaman bilgisi yok' in s.screen.display[-7], 'Plain lyric hint missing'
                        assert expected in s.screen.display[-6], 'Plain lyric missing'
                    else:
                        assert expected in s.screen.display[-7], 'Missing-lyrics hint displaced'
                if title == 'Timed':
                    s.resize(124, 26)
                    s.send('\x1b[C')
                    s.wait_for('Next timed lyric')
                    assert 'Current timed lyric' in s.screen.display[-7], 'Previous line did not follow seek'
                    assert 'Next timed lyric' in s.screen.display[-6], 'Current line did not follow seek'
                    assert not s.screen.display[-5].strip(), 'Last lyric has no next line'
                    s.send('l')
                    s.wait_for('> 0:09  Next timed lyric')
                    s.wait_for('Kapat / Esc / L')
                    s.send('l')
                    assert 'Kapat / Esc / L' not in s.text() and 'Next timed lyric' in s.screen.display[-6], s.text()
                    s.send('L')
                    s.wait_for('> 0:09  Next timed lyric')
                    s.send('\x1b')
                    assert 'Kapat / Esc / L' not in s.text(), s.text()
                elif title == 'Plain':
                    s.click('Sozleri oku L')
                    s.wait_for('Second plain lyric')
                    s.send('L')
                    assert 'Second plain lyric' not in s.text() and 'Plain lyric visible' in s.screen.display[-6], s.text()
                    s.send('l')
                    s.wait_for('Second plain lyric')
                    s.click('Kapat / Esc / L')
                    assert 'Second plain lyric' not in s.text(), s.text()
                    s.send('/PLain')
                    s.wait_for('1 parca')
                    assert 'PLain' in s.screen.display[3] and 'Kapat / Esc / L' not in s.text(), s.text()
                    s.send('\x1b')
        finally:
            s.close()
    print('PASS: three lyric rows at 20/26/27/32 rows, timed/plain/absent lyrics, narrow mode, controls and seek.')


def main():
    three_line_layout(sys.argv[1])
    with tempfile.TemporaryDirectory(prefix='termwave-lyrics-') as tmp:
        root = pathlib.Path(tmp)
        music = root / 'music'
        music.mkdir()
        with wave.open(str(music / 'Timed.wav'), 'wb') as w:
            w.setparams((1, 2, 8000, 0, 'NONE', ''))
            w.writeframes(b'\0\0' * 8000 * 90)
        (music / 'Timed.lrc').write_text(''.join(
            f'[00:{2+i*2:02}.00]Line {i:02}\n' for i in range(25)))
        s = Session(sys.argv[1], music, root / 'settings', extra_args=('--null-device',))
        try:
            s.double_click('Timed', 36)
            s.send(' ')
            s.send('l')
            s.wait_for('zamanli')
            assert '> 0:' not in s.text(), 'Highlighted before first timestamp'
            s.send('\x1b'); s.send(' '); s.send('l')
            s.wait_for('> 0:02  Line 00')
            initial_row = next(i for i, row in enumerate(s.screen.display) if 'Line 00' in row)
            s.wait_for('> 0:04  Line 01')
            assert 'Line 00' in s.screen.display[initial_row], 'Playback scrolled the viewport'
            row = next(row for row in s.screen.buffer.values()
                       if 'Line 01' in ''.join(c.data for _, c in sorted(row.items())))
            assert any(c.data == '>' and c.bold for c in row.values()), 'Missing bold playback marker'
            # End is explicit manual navigation; playback must not pull it back.
            s.send('\x1b[F')
            s.wait_for('Line 24')
            bottom_row = next(i for i, row in enumerate(s.screen.display) if 'Line 24' in row)
            s.pump(2.3)
            assert 'Line 24' in s.screen.display[bottom_row], 'Playback displaced manual navigation'
            s.send('\x1b[H')
            s.wait_for('> 0:06  Line 02')
            s.send('l'); s.send(' '); s.send('l')
            frozen = [r for r in s.screen.display if '> 0:' in r]
            s.pump(2.3)
            assert frozen and frozen == [r for r in s.screen.display if '> 0:' in r], 'Paused marker advanced'
            # Seeking while paused updates the marker on reopening.
            s.send('\x1b'); s.send('\x1b[C'); s.send('l')
            assert frozen != [r for r in s.screen.display if '> 0:' in r], 'Seek left stale marker'
            s.send('\x1b')
        finally:
            s.close()
    print('PASS: timed modal marker, timestamp boundaries, fixed viewport, manual navigation, pause and seek.')


if __name__ == '__main__':
    main()
