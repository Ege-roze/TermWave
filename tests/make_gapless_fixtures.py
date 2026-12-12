"""Deterministic signed PCM boundaries and independent concatenated WAV reference."""
import pathlib
import struct
import subprocess
import wave

root = pathlib.Path(__file__).parent / 'fixtures'
parts = []
for name, count, seed in [('gap-a',12001,17), ('gap-b',10007,131)]:
    data = b''.join(struct.pack('<hh', ((i*31+seed)%20000)-10000,
                               ((i*71+seed)%20000)-10000) for i in range(count))
    parts.append(data)
    with wave.open(str(root/(name+'.wav')), 'wb') as wav:
        wav.setparams((2,2,44100,0,'NONE',''))
        wav.writeframes(data)
with wave.open(str(root/'gap-joined.wav'), 'wb') as wav:
    wav.setparams((2,2,44100,0,'NONE',''))
    wav.writeframes(b''.join(parts))
subprocess.run(['ffmpeg','-v','error','-y','-i',str(root/'gap-b.wav'),str(root/'gap-b.flac')],check=True)
