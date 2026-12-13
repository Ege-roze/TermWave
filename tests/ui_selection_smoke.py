"""Selection uses track identity across searches, imports and rescans."""
from pathlib import Path
from tempfile import TemporaryDirectory
import sys
import wave
from ui_layout_smoke import Session


def make_song(folder, title):
    with wave.open(str(folder / (title + '.wav')), 'wb') as wav:
        wav.setparams((1, 2, 8000, 0, 'NONE', ''))
        wav.writeframes(b'\0\0' * 8000 * 30)


with TemporaryDirectory(prefix='termwave-selection-') as tmp:
    root = Path(tmp)
    folder = root / 'music'
    folder.mkdir()
    for track in ['Alpha', 'Bravo', 'Delta']:
        make_song(folder, track)
    s = Session(sys.argv[1], folder, root / 'settings', track_count=3, extra_args=('--null-device',))
    try:
        s.send('/Delta\r\r')
        s.wait_for('Caliyor: Delta')
        s.send('\x1b')
        assert 'Duraklat' in s.screen.display[-3], ('Filter lost current row', s.text())
        s.click('Duraklat')
        assert 'Caliyor: Delta' in s.text(), s.text()
        s.click('Oynat')
        make_song(folder, 'Aardvark')
        s.click('Klasoru ac')
        s.wait_for('4 parca hazir')
        assert 'Duraklat' in s.screen.display[-3], ('Rescan changed play button', s.text())
        s.click('Bravo', 36)
        make_song(folder, 'Alpine')
        s.click('Klasoru ac')
        s.wait_for('5 parca hazir')
        s.click('Oynat')
        s.wait_for('Caliyor: Bravo')
        s.send('/missing')
        s.wait_for('Parca bulunamadi.')
        s.send('\x1b')
        assert 'Duraklat' in s.screen.display[-3], ('Empty query lost playback target', s.text())
        s.send('M')
        s.wait_for('KAPAK VE SOZLER')
        s.send('\x1b')
        s.send('N')
        s.wait_for('Caliyor: Delta')
    finally:
        s.close()
print('PASS: preserve active or selected track on filter clear and folder refresh, uppercase shortcuts.')
