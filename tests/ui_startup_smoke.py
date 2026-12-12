"""Run the production entry point: default folder creation, upgrade and restart."""
import os
import pathlib
import subprocess
import sys
import tempfile
import wave
from ui_layout_smoke import Session


def wav(path):
    with wave.open(str(path), 'wb') as f:
        f.setparams((1, 2, 8000, 0, 'NONE', ''))
        f.writeframes(b'\0\0' * 8000)


def main():
    executable = sys.argv[1]
    with tempfile.TemporaryDirectory(prefix='termwave-startup-') as tmp:
        root = pathlib.Path(tmp)
        music = root / 'Müzik'; music.mkdir()
        managed = music / 'TermWave'
        config = root / 'config'; settings = config / 'termwave' / 'settings.txt'
        settings.parent.mkdir(parents=True)
        settings.write_text(f'folder "{music}"\nvolume 37\nshuffle 1\n', encoding='utf-8')
        wav(music / 'External.wav')

        # A --list inspection must not create anything. Normal startup creates
        # the missing owned folder before scanning it and displays its real path.
        env = dict(os.environ, XDG_CONFIG_HOME=str(config))
        listing = subprocess.run([executable, '--list'], env=env, capture_output=True, text=True)
        assert listing.returncode == 1 and not managed.exists(), listing
        s = Session(executable, None, config, track_count=0)
        try:
            s.wait_for('Parca bulunamadi.')
            assert str(managed) in s.screen.display[2], s.text()
            assert (managed / 'Music').is_dir() and (managed / 'Media').is_dir()
            assert 'External' not in s.text(), s.text()
        finally:
            s.close()
        saved = settings.read_text()
        assert f'folder "{managed}"' in saved and 'volume 37' in saved and 'shuffle 1' in saved, saved
        wav(managed / 'Music' / 'Owned.wav')

        # Restart uses the same root, and explicit CLI/Gozat folder selection
        # remains available for external music. A later default launch returns home.
        for folder, count, expected in [(None, 1, managed), (music, 2, music), (None, 1, managed)]:
            s = Session(executable, folder, config, track_count=count)
            try:
                s.wait_for('Owned')
                assert str(expected) in s.screen.display[2], s.text()
                assert ('External' in s.text()) == (folder is not None), s.text()
                assert not (managed / 'TermWave').exists()
            finally:
                s.close()
        for args, count in [(['--list'], 1), ([str(music), '--list'], 2)]:
            listing = subprocess.run([executable, *args], env=env, capture_output=True, text=True, check=True)
            assert f'{count} parca' in listing.stdout and 'Owned.wav' in listing.stdout, listing
            assert ('External.wav' in listing.stdout) == (count == 2), listing
        assert (music / 'External.wav').is_file(), 'External music was moved'
    print('PASS: actual app opens/creates TermWave on startup, migrates old folder, preserves settings, restarts without nesting, honors explicit paths and keeps --list read-only.')


if __name__ == '__main__':
    main()
