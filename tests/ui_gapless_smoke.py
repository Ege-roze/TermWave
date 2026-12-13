"""Real null-device playback: automatic transitions adopt media and respect controls."""
import pathlib
import shutil
import sys
import tempfile
import wave
from ui_layout_smoke import Session
from ui_click_smoke import colors

def main():
    executable, fixtures = sys.argv[1:]
    fixtures = pathlib.Path(fixtures)
    with tempfile.TemporaryDirectory(prefix='termwave-gap-ui-') as tmp:
        root=pathlib.Path(tmp); music=root/'music'; music.mkdir()
        for title,seconds,cover in [('Alpha',1.2,'pink.png'),('Bravo',2.0,'teal.png'),('Charlie',6,'detail.png')]:
            with wave.open(str(music/f'{title}.wav'),'wb') as w:
                w.setparams((2,2,44100,0,'NONE','')); w.writeframes(b'\x11\x01\x22\x02'*int(44100*seconds))
            shutil.copyfile(fixtures/cover,music/f'{title}.png')
            (music/f'{title}.txt').write_text(f'{title} lyrics')
        s=Session(executable,music,root/'settings',track_count=3,extra_args=('--null-device',))
        try:
            s.double_click('Alpha', 36); s.wait_for('Caliyor: Alpha')
            s.wait_for('Caliyor: Bravo'); s.wait_for('Bravo lyrics'); s.wait_for('0:02')
            assert '▶ Bravo' in s.text(), s.text()
            colors(s, 'Bravo')
            cells=[p for row in s.screen.buffer.values() for p in row.values() if p.data=='▀']
            assert cells and any(p.fg=='1ebea0' for p in cells), 'Successor cover not adopted'
            s.send(' '); s.pump(2.2)
            assert 'Caliyor: Bravo' in s.text() and 'Oynat' in s.text(), 'Paused queue advanced'
            s.send(' '); s.wait_for('Caliyor: Charlie'); s.wait_for('Charlie lyrics')
            # Manual selection replaces its prepared successor; switching repeat
            # while paused invalidates the old plan before resuming.
            s.double_click('Alpha', 36); s.send(' '); s.send('rr'); s.wait_for('Tek sarki')
            s.send(' '); s.pump(2.6)
            assert 'Caliyor: Alpha' in s.text(), 'Repeat-one used stale Bravo successor'
            s.send('r'); s.wait_for('Kapali'); s.wait_for('Caliyor: Bravo')
            s.send('n'); s.wait_for('Caliyor: Charlie')
            s.send('n'); s.wait_for('Caliyor: Alpha')
            s.send('L'); s.wait_for('Alpha lyrics')
            s.wait_for('Bravo lyrics')
            assert 'Kapat / Esc / L' in s.text() and 'Alpha lyrics' not in s.text(), s.text()
            s.send('L')
        finally: s.close()
    print('PASS: automatic title/marker/duration/cover/lyrics, queued pause, repeat invalidation and manual next.')
if __name__=='__main__': main()
