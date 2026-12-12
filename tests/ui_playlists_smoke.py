"""Create, edit, switch, reload and play real playlists in an interactive terminal."""
import json
import pathlib
import sys
import tempfile
import wave
from ui_layout_smoke import Session


def make_audio(folder, name, seconds=45):
    with wave.open(str(folder / (name + '.wav')), 'wb') as wav:
        wav.setparams((1, 2, 8000, 0, 'NONE', ''))
        wav.writeframes(b'\x01\x00' * int(8000 * seconds))


def hidden(s):
    for control in ['Klasoru ac', 'Gozat', 'Sarki ekle']:
        assert control not in s.text(), s.text()


def main():
    with tempfile.TemporaryDirectory(prefix='tw-playlists-') as tmp:
        root = pathlib.Path(tmp)
        folder = root / 'Library'
        folder.mkdir()
        for name in ['Alpha', 'Bravo', 'Cedar', 'Delta', 'Echo']:
            make_audio(folder, name, 1.8 if name == 'Bravo' else 45)
        settings = root / 'settings'
        catalog = folder / 'TermWave' / 'Playlists' / 'playlists.json'
        s = Session(sys.argv[1], folder, settings, track_count=5, extra_args=('--null-device',))
        try:
            s.double_click('Alpha', 36)
            s.wait_for('Caliyor: Alpha')
            s.click('Playlist')
            s.wait_for('PLAYLISTLER')
            hidden(s)
            s.click('Playlist olustur')
            hidden(s)
            s.wait_for('□ Bravo')
            s.click('Kaydet')
            s.wait_for('Playlist adi yaz.')
            s.click('Playlist adi')
            s.send('Gece')
            s.click('Kaydet')
            s.wait_for('En az bir sarki sec.')
            s.click('Bravo')
            s.wait_for('■ Bravo')
            s.send(' ')
            s.wait_for('□ Bravo')
            s.send('\r')
            s.wait_for('1 secili')
            s.click('Sarki veya')
            s.send('Del')
            assert '□ Delta' in s.text() and 'Bravo' not in s.text(), s.text()
            s.click('Delta')
            s.wait_for('2 secili')
            s.send('\t\r')
            s.wait_for('Playlist · Gece')
            hidden(s)
            assert 'Caliyor: Alpha' in s.text() and 'Cedar' not in s.text(), s.text()
            s.send('aAob')
            s.wait_for('PLAYLISTLER')
            s.send('\x1b')
            s.send('n')
            s.wait_for('Caliyor: Bravo')
            s.wait_for('Caliyor: Delta')
            s.send('/Delta\r')
            s.send('p')
            s.wait_for('Caliyor: Bravo')
            s.send('n')
            s.wait_for('Caliyor: Delta')
            s.send('\x1b')
            s.send('V')
            s.resize(44, 22)
            s.wait_for('Playlist · Gece')
            s.send('bL')
            s.wait_for('Soz bulunamadi.')
            s.click('Liste')
            s.resize(78, 22)
            for word in ['Playlist · Gece', '▶ Delta', 'Bravo', 'LISTE']:
                assert word in s.text(), s.text()
            assert 'Cedar' not in s.text(), s.text()
            s.click('Liste')
            s.resize(28, 12)
            assert 'Playlist · Gece' in s.text() and '70%' in s.text(), s.text()
            s.send('V')
            s.resize(64, 20)
            s.wait_for('Playlist · Gece')
            hidden(s)
            s.click('Tum sarkilar')
            s.wait_for('5 parca')
            s.wait_for('Sarki ekle')
            s.click('Playlist')
            s.wait_for('Gece')
            s.click('Playlist olustur')
            s.send('Gündüz')
            s.click('Echo')
            s.click('Kaydet')
            s.wait_for('Playlist · Gündüz')
            s.click('Duzenle')
            s.click('Alpha')
            s.click('Kaydet')
            s.wait_for('Playlist · Gündüz')
            assert 'Echo  ·' in s.text() and 'Alpha  ·' in s.text(), s.text()
            assert s.text().find('Echo  ·') < s.text().find('Alpha  ·'), s.text()
            s.send('b')
            s.click('Gece')
            s.wait_for('Playlist · Gece')
            s.click('Duzenle')
            s.click('Playlisti sil')
            s.send('\x1b')
            s.wait_for('PLAYLIST DUZENLE')
            s.send('\x1b')
            s.wait_for('PLAYLISTLER')
            s.send('\x1b')
        finally:
            s.close()
        assert len(json.loads(catalog.read_text(encoding='utf-8'))['playlists']) == 2
        make_audio(folder, 'A new file')
        s = Session(sys.argv[1], folder, settings, track_count=6, extra_args=('--null-device',))
        try:
            s.send('B')
            s.wait_for('Gündüz')
            s.click('Gece')
            s.wait_for('Playlist · Gece')
            assert 'Bravo' in s.text() and 'Delta' in s.text() and 'Alpha' not in s.text(), s.text()
            s.click('Duzenle')
            s.wait_for('■ Delta')
            s.click('Playlisti sil')
            s.wait_for('Muzik dosyalari korunur.')
            s.click(' Sil ')
            s.wait_for('KUTUPHANE')
            s.send('b')
            assert 'Gündüz' in s.text() and 'Gece' not in s.text(), s.text()
            s.send('\r')
            s.wait_for('Playlist · Gündüz')
            s.send('\r')
            s.wait_for('Caliyor: Echo')
            s.send('n')
            s.wait_for('Caliyor: Alpha')
        finally:
            s.close()
        assert len(list(folder.rglob('*.wav'))) == 6
        assert len(json.loads(catalog.read_text(encoding='utf-8'))['playlists']) == 1
    print('PASS: playlist selection, filter, transport, mini, persistence and safe editing.')


if __name__ == '__main__':
    main()
