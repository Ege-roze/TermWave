"""Mini layout + drawer use the same live player and SIXEL cache."""
import pathlib
import re
import shutil
import sys
import tempfile
import wave
from ui_playback_art_smoke import GraphicsSession


def check_lyrics(executable, music, config):
    (music/'Track 00.lrc').write_text(
        '[00:00.00]İlk dize\n'
        '[00:02.00]İkinci dize\n'
        '[00:05.00]Bu uzun satır tek bir alanda okunur ve sonu da kaybolmaz\n'
        '[00:09.00]Son dize\n', encoding='utf-8')
    (music/'Track 01.txt').write_text('\nDüz metin\nSonraki satır\n', encoding='utf-8')
    s = GraphicsSession(executable, music, config, track_count=40, extra_args=('--null-device',))
    try:
        s.send('V'); s.resize(44,22)
        s.send('L'); s.wait_for('Parca calmiyor.')
        s.click(' > '); s.wait_for('İlk dize')
        s.click('||')
        assert 'Liste' in s.screen.display[-3] and '70%' in s.screen.display[-3], s.text()
        assert 'İlk dize' in s.screen.display[-2] and 'İkinci' not in s.text(), s.text()
        images, damage = s.sixel_count, s.screen.text_damage
        s.send('l')
        assert 'İlk dize' not in s.text() and '70%' in s.screen.display[-2], s.text()
        s.send('L'); s.wait_for('İlk dize')
        # Even transport, focus, seek and FTXUI's default Ctrl+C/Z are inert.
        s.send(' /omdaA?nsr-=\t\r\x1b[C\x03\x1a')
        s.send('\x1b')
        s.pump(2.1)
        assert s.process.poll() is None and 'Buyut V' in s.text(), s.text()
        assert ' > ' in s.text() and '70%' in s.text() and 'İlk dize' in s.screen.display[-2], s.text()
        s.click(' > '); s.wait_for('İkinci dize')
        assert 'İlk dize' not in s.text() and 'İkinci dize' in s.screen.display[-2], s.text()
        assert images == s.sixel_count and damage == s.screen.text_damage, 'Lyrics disturbed the cover'
        s.click('Liste'); s.resize(78,22); s.wait_for('LISTE')
        s.click('Track 01')
        s.send('\x1b[B\x1b[F\x1b[6~\r')
        assert '▶ Track 00' in s.text() and 'İkinci dize' in s.screen.display[-2][34:], s.text()
        s.wait_for('Bu uzun satır')
        assert 'kaybolmaz' not in s.text(), s.text()
        s.wait_for('kaybolmaz')
        assert 'kaybolmaz' in s.screen.display[-2][34:] and 'Bu uzun' not in s.text(), s.text()
        s.double_click('Track 01'); s.wait_for('Düz metin')
        assert 'Sonraki satır' not in s.text() and 'kaybolmaz' not in s.text(), s.text()
        s.double_click('Track 02'); s.wait_for('Soz bulunamadi.')
        assert 'Düz metin' not in s.text(), s.text()
        s.send('l')
        assert 'LISTE' in s.text() and 'Soz bulunamadi.' not in s.text(), s.text()
        s.send('l'); s.click('Liste'); s.resize(28,12)
        assert 'Soz bulunamadi.' in s.screen.display[-2] and 'Liste' in s.screen.display[-3], s.text()
        assert '||' in s.text() and 'Buyut V' in s.text(), s.text()
        s.send('V'); s.resize(124,32); s.wait_for('KUTUPHANE')
        s.double_click('Track 00',36); s.wait_for('İlk dize')
        s.send('l'); s.wait_for('zamanli'); s.send('\x1b')
        s.send('v'); s.resize(44,22)
        assert '70%' in s.screen.display[-2] and 'İlk dize' not in s.text(), s.text()
        s.send('L'); s.wait_for('Liste')
    finally:
        s.close()  # Q must work in mini, also when the lyric row is visible.


def main():
    executable, fixtures = sys.argv[1:]
    with tempfile.TemporaryDirectory(prefix='termwave-mini-') as tmp:
        root=pathlib.Path(tmp); music=root/'music'; music.mkdir()
        for index in range(40):
            name=f'Track {index:02d}'
            with wave.open(str(music/(name+'.wav')), 'wb') as f:
                f.setparams((1,2,8000,0,'NONE','')); f.writeframes(b'\0\0'*8000*120)
            shutil.copyfile(pathlib.Path(fixtures)/'pink.png',music/(name+'.png'))
        s=GraphicsSession(executable,music,root/'settings',track_count=40,extra_args=('--null-device',))
        try:
            s.double_click('Track 00',36); s.wait_for('Duraklat'); s.pump(.5)
            s.click('Mini V'); s.wait_for('Buyut V')
            # PTY emulates the OS size notification; native Win32 sizing is
            # separately cross-built and must be exercised on Windows Terminal.
            s.resize(44,22); s.wait_for('Liste'); s.wait_for('||'); s.pump(.5)
            assert 'KUTUPHANE' not in s.text() and 'Parca veya' not in s.text(), s.text()
            assert s.screen.image_cells, 'Mini cover missing'
            assert min(x for x,y in s.screen.image_cells)>=1
            assert max(y for x,y in s.screen.image_cells)<s.screen.lines-4, s.text()
            images=s.sixel_count; damage=s.screen.text_damage
            s.pump(.7)
            assert s.sixel_count==images and s.screen.text_damage==damage, 'Idle mini flickers'
            s.click('||'); assert 'Track 00' in s.text(), s.text()
            s.click(' > '); s.wait_for('||')
            s.click('>|'); s.wait_for('Track 01')
            s.click('|<'); s.wait_for('Track 00')
            s.click('Liste'); s.resize(78,22); s.wait_for('LISTE')
            assert '▶ Track 00' in s.text(), s.text()
            s.send('\x1b[<65;10;10M'*8)
            assert '||' in s.text(), 'Scrolling changed transport state'
            s.send('\x1b[<64;10;10M'*30)
            s.click('Track 02'); assert '▶ Track 00' in s.text(), s.text()
            s.double_click('Track 02'); s.wait_for('▶ Track 02'); s.pump(.3)
            assert s.screen.image_cells and min(x for x,y in s.screen.image_cells)>34, 'Cover moved into drawer'
            s.click('Liste'); s.resize(44,22)
            assert 'LISTE' not in s.text() and 'Track 02' in s.text(), s.text()
            # Mini keys are filtered even when a button or slider has focus.
            s.send('-'); assert '70%' in s.text(), s.text()
            s.send('\x1b[<0;23;21M\x1b[<0;23;21m')
            shared_volume=re.search(r'\d+%',s.screen.display[-2]).group()
            assert shared_volume!='70%', 'Mini volume slider did not respond'
            s.send('\x1b[C+')
            assert shared_volume in s.screen.display[-2], s.text()
            s.send('v'); s.resize(124,32); s.wait_for('KUTUPHANE')
            s.wait_for('Caliyor: Track 02'); s.wait_for(shared_volume); s.wait_for('Duraklat')
            s.send('-'); s.wait_for(str(int(shared_volume[:-1])-5)+'%')
            s.send('v'); s.resize(44,22); s.click('Liste'); s.resize(78,22)
            s.wait_for('▶ Track 02')
            s.send('\x1b'); assert 'LISTE' in s.text(), s.text()
            s.click('Buyut V'); s.resize(124,32); s.wait_for('KUTUPHANE')
        finally:
            s.close()
        check_lyrics(executable, music, root/'lyrics-settings')
    print('PASS: mini mouse controls, Q/L/V only, timed single lyric, plain/missing lyrics, drawer, normal restore, SIXEL.')


if __name__=='__main__':
    main()
