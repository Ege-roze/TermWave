"""Only the current track may animate; selection and other rows remain still."""
import pathlib
import shutil
import sys
import tempfile
import time
import wave
from ui_playback_art_smoke import GraphicsSession

def check_cover_title(s, title):
    # This title fits the library but overflows the 34 cells below the cover.
    s.double_click(title, 36)
    s.wait_for('Duraklat')
    s.pump(.4)
    y = next(i for i, line in enumerate(s.screen.display) if line.startswith('│愛して'))
    def panel_line(row):
        return ''.join(s.screen.buffer[row][x].data for x in range(36))

    initial = panel_line(y)
    artist = panel_line(y + 1)
    assert 'Test Artist' in artist and 'Love me, Love me' not in initial, s.text()
    images, damage = s.sixel_count, s.screen.text_damage
    deadline = time.monotonic() + 5
    while 'Love me, Love me' not in panel_line(y) and time.monotonic() < deadline:
        s.pump(.1)
    assert panel_line(y).endswith('Love me, Love me│'), ('Cover title did not reveal its end', s.text())
    assert panel_line(y + 1) == artist and '▶ ' + title in s.text(), s.text()
    assert s.screen.buffer[y][1].bold and s.screen.buffer[y][1].fg == s.screen.buffer[9][39].fg
    assert (s.sixel_count, s.screen.text_damage) == (images, damage), 'Title repainted cover'
    s.send(' ')
    s.wait_for('Oynat')
    assert panel_line(y) == initial, 'Paused title did not return to its start'
    s.double_click('Short', 36)
    s.wait_for('Duraklat')
    still = panel_line(y)
    s.pump(2.5)
    assert still.startswith('│Short ') and panel_line(y) == still, 'Short cover title moved'

def main():
    executable, fixtures=sys.argv[1:]
    with tempfile.TemporaryDirectory(prefix='termwave-marquee-') as tmp:
        root=pathlib.Path(tmp); music=root/'music'; music.mkdir()
        title = '愛して　愛して　愛して - Love me, Love me'
        for name in ('Alpha ' + 'İstanbul界abcdef ' * 10, 'Bravo ' + 'uvwxyz ' * 24, 'Short', 'Test Artist - ' + title):
            with wave.open(str(music/(name+'.wav')),'wb') as f:
                f.setparams((1,2,8000,0,'NONE','')); f.writeframes(b'\0\0'*8000*60)
            shutil.copyfile(pathlib.Path(fixtures)/'pink.png',music/(name+'.png'))
        s=GraphicsSession(executable,music,root/'settings',track_count=4,extra_args=('--null-device',))
        try:
            idle=s.screen.display[6:9]
            s.pump(2.4)
            assert s.screen.display[6:9]==idle, 'Names moved before playback'
            check_cover_title(s, title)
            s.double_click('Alpha',36);s.wait_for('Duraklat');s.pump(.4)
            s.click('Bravo',36)  # Selecting a different row must not animate it.
            first=s.screen.display[6][38:120];second=s.screen.display[7][38:120]
            short=s.screen.display[8][38:120];images=s.sixel_count;damage=s.screen.text_damage
            s.pump(2.5)
            assert s.screen.display[6][38:120]!=first, 'Current overflowing name did not move'
            assert s.screen.display[7][38:120]==second, 'Selected nonplaying name moved'
            assert s.screen.display[8][38:120]==short, 'Fitting title moved'
            assert s.screen.display[6][37:39]=='▶ ', s.text()
            assert s.screen.buffer[6][39].bold, 'Playing color lost during marquee'
            assert s.sixel_count==images and s.screen.text_damage==damage, 'Title animation damaged artwork'
            s.send('v');s.resize(44,22);s.click('Liste');s.resize(78,22);s.wait_for('LISTE');s.pump(.4)
            before=s.screen.display[1][3:32];second=s.screen.display[2][3:32]
            images=s.sixel_count;damage=s.screen.text_damage;s.pump(2.5)
            assert s.screen.display[1][3:32]!=before, 'Current mini name did not move'
            assert s.screen.display[2][3:32]==second, 'Selected nonplaying mini name moved'
            assert s.screen.display[1][1:3]=='▶ ', s.text()
            assert s.sixel_count==images and s.screen.text_damage==damage, 'Mini marquee damaged cover'
            s.double_click('Bravo');s.wait_for('▶ Bravo');s.pump(.4)
            previous=s.screen.display[1][3:32];playing=s.screen.display[2][3:32]
            s.pump(2.5)
            assert s.screen.display[1][3:32]==previous and 'Alpha' in previous, 'Previous track did not reset and stay still'
            assert s.screen.display[2][3:32]!=playing, 'New current track did not animate'
            assert s.screen.display[2][1:3]=='▶ ', s.text()
            s.double_click('Short');s.wait_for('▶ Short');s.pump(.4)
            still=s.screen.display[1:4];s.pump(2.5)
            assert s.screen.display[1:4]==still, 'Fitting current name or other tracks moved'
            s.send('v');s.resize(124,32)
        finally:
            s.close()
    print('PASS: overflowing cover title and current normal/mini row scroll independently; fitting names, artist, marker, color and SIXEL persist.')

if __name__=='__main__': main()
