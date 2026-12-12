"""Only the current track may animate; selection and other rows remain still."""
import pathlib
import shutil
import sys
import tempfile
import wave
from ui_playback_art_smoke import GraphicsSession

def main():
    executable, fixtures=sys.argv[1:]
    with tempfile.TemporaryDirectory(prefix='termwave-marquee-') as tmp:
        root=pathlib.Path(tmp); music=root/'music'; music.mkdir()
        for name in ('Alpha ' + 'İstanbul界abcdef ' * 10, 'Bravo ' + 'uvwxyz ' * 24, 'Short'):
            with wave.open(str(music/(name+'.wav')),'wb') as f:
                f.setparams((1,2,8000,0,'NONE','')); f.writeframes(b'\0\0'*8000*60)
            shutil.copyfile(pathlib.Path(fixtures)/'pink.png',music/(name+'.png'))
        s=GraphicsSession(executable,music,root/'settings',track_count=3,extra_args=('--null-device',))
        try:
            idle=s.screen.display[6:9]
            s.pump(2.4)
            assert s.screen.display[6:9]==idle, 'Names moved before playback'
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
    print('PASS: only current overflowing normal/mini name scrolls; idle, selection, previous and fitting tracks stay still; marker/color/SIXEL persist.')

if __name__=='__main__': main()
