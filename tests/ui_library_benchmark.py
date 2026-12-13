"""Optional Linux PTY comparison. Run with one or more UI driver paths."""
import os
from pathlib import Path
import sys
import tempfile
import time
import wave

from ui_layout_smoke import Session


class Count(Session):
    amount = 0

    def feed(self, data):
        self.amount += len(data)
        super().feed(data)


def sample(executable, music, config):
    session = Count(executable, music, config, track_count=10000)

    def cpu_time():
        data = Path(f'/proc/{session.process.pid}/stat').read_text().split()
        return sum(map(int, data[13:15])) / os.sysconf('SC_CLK_TCK')

    try:
        session.pump(.6)
        for busy in [False, True]:
            if busy:
                session.send('\r')
                session.wait_for('Duraklat')
                session.pump(.35)
            session.amount = 0
            start_cpu = cpu_time()
            start = time.monotonic()
            session.pump(2)
            seconds = time.monotonic() - start
            cpu = (cpu_time() - start_cpu) * 100 / seconds
            print(executable, 'offline playback' if busy else 'idle', round(seconds, 3),
                  'seconds', round(cpu, 1), '% of one CPU', session.amount, 'bytes')
    finally:
        session.close()


if __name__ == '__main__':
    if len(sys.argv) < 2:
        raise SystemExit('Usage: python3 tests/ui_library_benchmark.py build/termwave_ui_test_driver')
    with tempfile.TemporaryDirectory(prefix='termwave-bench-') as temp:
        root = Path(temp)
        music = root / 'music'
        music.mkdir()
        track = music / '00000.wav'
        with wave.open(str(track), 'wb') as wav:
            wav.setparams((1, 2, 8000, 0, 'NONE', ''))
            wav.writeframes(b'\0\0' * 8000 * 40)
        for i in range(1, 10000):
            os.link(track, music / f'{i:05} Track with long artist name.wav')
        for exe in sys.argv[1:]:
            sample(exe, music, root / 'config')
