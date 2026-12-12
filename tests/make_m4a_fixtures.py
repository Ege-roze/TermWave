"""Developer-only fixture generation. Requires ffmpeg; app never runs ffmpeg.exe."""
from pathlib import Path
import subprocess
root = Path(__file__).resolve().parent / 'fixtures'
for name, codec, rate, channels, fmt in [
    ('alac16', 'alac', 44100, 2, 's16p'), ('alac24', 'alac', 96000, 2, 's32p'),
    ('aac', 'aac', 48000, 2, 'fltp'), ('mono', 'aac', 44100, 1, 'fltp')]:
    path = root / (name + '.m4a')
    source = "aevalsrc=0.25*sin(2*PI*(220+110*floor(t))*t)|0.2*sin(2*PI*660*t):s=" + str(rate) + ":d=3"
    subprocess.run(['ffmpeg','-v','error','-y','-f','lavfi','-i',source,
        '-i',str(root / 'pink.png'),'-map','0:a','-map','1:v','-c:a',codec,'-sample_fmt',fmt,
        '-ac',str(channels),'-c:v','copy','-disposition:v','attached_pic',
        '-metadata','title=M4A test '+name,'-metadata','artist=TermWave',
        '-metadata','album=Codec tests','-metadata','lyrics=[00:00.20]First line\n[00:01.20]Second line',
        str(path)],check=True)
    subprocess.run(['ffmpeg','-v','error','-y','-i',str(path),'-map','0:a','-f','f32le',str(root / (name+'.f32'))],check=True)

subprocess.run(['ffmpeg','-v','error','-y','-i',str(root/'aac.m4a'),'-map','0:a','-c','copy',
    '-encryption_scheme','cenc-aes-ctr','-encryption_key','00112233445566778899aabbccddeeff',
    '-encryption_kid','11223344556677889900aabbccddeeff',str(root/'encrypted.m4a')],check=True)
