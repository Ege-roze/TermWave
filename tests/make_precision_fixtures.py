"""Known integer PCM fixtures + lossless encodings. Requires FFmpeg only to regenerate."""
from pathlib import Path
import random
import struct
import subprocess
import wave

root = Path(__file__).parent / "fixtures"
for bits, rate, channels in [(16,44100,2),(24,96000,2),(32,48000,1)]:
    rng = random.Random(bits)
    values = [-(1 << (bits-1)), (1 << (bits-1))-1, -1, 0, 1, 7]
    values += [rng.randrange(-(1 << (bits-1)), 1 << (bits-1)) for _ in range(12000*channels-len(values))]
    name = f"precision{bits}_{rate}"
    path = root / (name+".wav")
    with wave.open(str(path),"wb") as wav:
        wav.setparams((channels,bits//8,rate,0,"NONE","not compressed"))
        wav.writeframes(b"".join(value.to_bytes(bits//8,"little",signed=True) for value in values))
    reference = b"".join(struct.pack("<i",value*(1 << (32-bits))) for value in values)
    (root/(name+".s32")).write_bytes(reference)
    if bits < 32:
        for codec, extension in [("flac","flac"),("alac","m4a")]:
            target = root/(name+"."+extension)
            subprocess.run(["ffmpeg","-v","error","-y","-i",str(path),"-c:a",codec,str(target)],check=True)
            # Independently verify that the generated compressed fixture is lossless.
            decoded=subprocess.run(["ffmpeg","-v","error","-i",str(target),"-f","s32le","-"],check=True,stdout=subprocess.PIPE).stdout
            assert decoded==reference, target
samples=b"".join(struct.pack("<f",.123456) for _ in range(1000))
fmt=struct.pack("<HHIIHH",3,1,44100,44100*4,4,32)
body=b"WAVEfmt "+struct.pack("<I",16)+fmt+b"data"+struct.pack("<I",len(samples))+samples
(root/"float.wav").write_bytes(b"RIFF"+struct.pack("<I",len(body))+body)
