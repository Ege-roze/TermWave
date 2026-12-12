"""TermWave can draw a normal frame before the terminal reports its new size.

Run with -DFTXUI_MICROSOFT_TERMINAL_FALLBACK=ON to exercise the Windows
configuration even on a Unix PTY. No real desktop or sound device is needed.
"""
import os
import pathlib
import shutil
import sys
import tempfile
import wave

from ui_playback_art_smoke import GraphicsSession


def restore(s, *, drawer=False, lyrics=False, key=None, paused=False):
    s.click('Mini V')
    s.resize(34, 16)
    s.wait_for('Buyut V')
    if drawer:
        s.click('Liste')
        s.resize(65, 16)
        s.wait_for('LISTE')
    if lyrics:
        s.send('l')
        s.wait_for('Mini lyric')
    if paused:
        s.click('||')
        s.wait_for(' > ')

    # Let the normal layout render for multiple ticks at the OLD dimensions.
    # Without the cursor fix, Windows fallback dereferences a null focus node.
    if key:
        s.send(key)
    else:
        s.click('Buyut V')
    s.pump(.25)
    assert s.process.poll() is None, f'Exited before resize, status {s.process.returncode}'
    assert 'Pencereyi' in s.text() and 'Buyut V' not in s.text(), s.text()
    s.resize(124, 32)
    s.wait_for('KUTUPHANE')
    s.wait_for('▶ Restore track')
    s.wait_for('Oynat' if paused else 'Duraklat')
    s.wait_for('Mini lyric')
    assert 'Buyut V' not in s.text() and 'Mini V' in s.text(), s.text()
    assert s.screen.image_cells and max(x for x, _ in s.screen.image_cells) < 36, s.text()
    if paused:
        s.click('Oynat')
        s.wait_for('Duraklat')


def main():
    executable, fixtures = sys.argv[1:]
    with tempfile.TemporaryDirectory(prefix='termwave-restore-') as tmp:
        root = pathlib.Path(tmp)
        music = root / 'music'
        music.mkdir()
        with wave.open(str(music / 'Restore track.wav'), 'wb') as f:
            f.setparams((1, 2, 8000, 0, 'NONE', ''))
            f.writeframes(b'\0\0' * 8000 * 90)
        shutil.copyfile(pathlib.Path(fixtures) / 'pink.png', music / 'Restore track.png')
        (music / 'Restore track.lrc').write_text('[00:00.00]Mini lyric\n')
        s = GraphicsSession(executable, music, root / 'config', extra_args=('--null-device',))
        try:
            s.double_click('Restore track', 36)
            s.wait_for('Duraklat')
            s.wait_for('Mini lyric')
            restore(s)
            restore(s, key='v', lyrics=True)
            restore(s, drawer=True, lyrics=True, paused=True)
            restore(s, drawer=True, key='V')
            restore(s)
            # The ordinary size-warning frame has no focus target either.
            s.resize(63, 24)
            s.wait_for('Pencereyi')
            s.resize(124, 32)
            s.wait_for('Duraklat')
            s.send('l')
            s.wait_for('zamanli')
            s.send('\x1b')
            s.wait_for('KUTUPHANE')
        finally:
            if s.process.poll() is None:
                s.close()
            else:
                os.close(s.master)
                raise AssertionError(f'TermWave exited during restore, status {s.process.returncode}')
    print('PASS: five delayed restores via mouse/v/V, drawer, paused/playing, lyrics, SIXEL and normal resize.')


if __name__ == '__main__':
    main()
