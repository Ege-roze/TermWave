"""Build 0.11.1 console resources from this checkout and the current MinGW player."""
from pathlib import Path
import hashlib
import io
import json
import zipfile
import zlib

def sha(data):
    return hashlib.sha256(data).hexdigest()

def files_in(folder):
    return sorted(p.as_posix() for p in Path(folder).rglob('*')
                  if p.is_file() and '__pycache__' not in p.parts and '.git' not in p.parts)

def archive(names):
    data = io.BytesIO()
    with zipfile.ZipFile(data, 'w', compression=zipfile.ZIP_DEFLATED) as bundle:
        for name in names:
            bundle.write(name)
    return data.getvalue()

def payloads():
    # Embed the same build as --paket. The third-party binaries must still
    # match the source-package checksums, even after rebuilding termwave.exe.
    sums = {}
    for line in Path('bin/SHA256SUMS.txt').read_text().splitlines():
        checksum, name = line.split('  ', 1)
        sums[name] = checksum
    tools = ['termwave_ffmpeg.dll', 'online/deno.exe', 'online/yt-dlp.exe',
             'online/ffmpeg.exe', 'online/ffprobe.exe']
    player = Path('build-mingw/termwave.exe').read_bytes()
    if not player.startswith(b'MZ') or b'TermWave 0.11.1' not in player:
        raise ValueError('Missing or stale Windows terminal player')
    yield 'TermWave.exe', player
    checks = [sha(player) + '  TermWave.exe']
    for name in tools:
        data = Path('bin', name).read_bytes()
        if sha(data) != sums[name]:
            raise ValueError('Wrong component checksum: ' + name)
        checks.append(sums[name] + '  ' + name)
        yield name, data
    for name in ['BASLA.txt', 'Profil/terminal-profile.ps1', 'ArkaPlan.cmd']:
        yield name, Path('scripts/terminal', name).read_bytes()
    for name in ['Deno', 'FFmpeg', 'LAME', 'yt-dlp']:
        filename = 'online/' + name + '-LICENSE.txt'
        yield filename, Path('bin', filename).read_bytes()
    notices = {
        'TermWave-MIT': 'LICENSE',
        'FTXUI-MIT': 'third_party/ftxui/LICENSE',
        'TagLib-MPL': 'third_party/taglib/COPYING.MPL',
        'TagLib-LGPL': 'third_party/taglib/COPYING.LGPL',
        'utfcpp': 'third_party/taglib/3rdparty/utfcpp/LICENSE',
        'JSON-MIT': 'third_party/nlohmann/LICENSE.MIT',
        'FFmpeg-LGPL-2.1': 'third_party/licenses/FFmpeg-LGPL-2.1.txt',
        'stb_image': 'scripts/terminal/Lisanslar/stb_image.txt',
        'miniaudio': 'scripts/terminal/Lisanslar/miniaudio.txt',
        'THIRD_PARTY_NOTICES': 'scripts/terminal/Lisanslar/THIRD_PARTY_NOTICES.txt',
    }
    for name, path in notices.items():
        yield 'Lisanslar/' + name + '.txt', Path(path).read_bytes()
    vendor = files_in('codec') + ['src/m4a_backend.cpp', 'include/termwave/m4a_backend.hpp',
             'scripts/build-codec.sh', 'scripts/build-online-codec.sh', 'docs/CODEC_BUILD.md',
             'docs/ONLINE.md', 'LICENSE'] + files_in('third_party')
    yield 'Lisanslar/Bilesenler.zip', archive(vendor)
    yield 'Lisanslar/SHA256SUMS.txt', ('\r\n'.join(checks) + '\r\n').encode()
    own = ['CMakeLists.txt', 'LICENSE', 'README_TR.md', 'BASLA.txt', 'ArkaPlan.cmd', 'TermWave.cmd',
           'build.cmd', 'THIRD_PARTY_NOTICES.txt', 'SHA256SUMS.txt', 'bin/SHA256SUMS.txt']
    for name in ['src', 'include', 'scripts', 'tests', 'docs']:
        own.extend(files_in(name))
    yield 'Lisanslar/TekEXE-Kaynak.zip', archive(own)

def compress(folder):
    folder.mkdir(exist_ok=True, parents=True)
    items = []
    for index, (name, data) in enumerate(payloads(), 101):
        packed = zlib.compress(data, 6)
        (folder / f'asset{index}.z').write_bytes(packed)
        items.append([name, index, len(data), sha(data), len(packed)])
    manifest = json.dumps(items, indent=1)
    (folder / 'assets.json').write_text(manifest)
    release = '0.11.1-terminal-' + sha(manifest.encode())[:12]
    inc = f'static constexpr auto release = L"{release}";\nstatic constexpr Asset assets[] = {{\n'
    rc='''1 VERSIONINFO
FILEVERSION 0,11,1,0
PRODUCTVERSION 0,11,1,0
FILEOS 0x40004
FILETYPE 1
BEGIN
 BLOCK "StringFileInfo"
 BEGIN
  BLOCK "040904b0"
  BEGIN
   VALUE "ProductName", "TermWave"
   VALUE "FileDescription", "TermWave - Terminal"
   VALUE "OriginalFilename", "TermWave-Terminal.exe"
   VALUE "ProductVersion", "0.11.1"
   VALUE "FileVersion", "0.11.1"
  END
 END
 BLOCK "VarFileInfo"
 BEGIN
  VALUE "Translation", 0x409, 1200
 END
END
'''
    for name, index, size, digest, _ in items:
        inc += f'{{"{name}",{index},{size},"{digest}"}},\n'
        rc += f'{index} RCDATA "asset{index}.z"\n'
    (folder / 'assets.inc').write_text(inc + '};\n')
    (folder / 'assets.rc').write_text(rc)

if __name__ == '__main__':
    compress(Path('build-terminal'))
