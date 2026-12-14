"""Check the distributed console executable without running Windows code. Requires pefile."""
import hashlib
import io
import json
from pathlib import Path
import zipfile
import zlib

import pefile

def sha(data):
    return hashlib.sha256(data).hexdigest()

def verify():
    folder = Path('build-terminal')
    exe = folder / 'TermWave-Terminal.exe'
    pe = pefile.PE(str(exe), fast_load=True)
    pe.parse_data_directories([1, 2])
    assert pe.FILE_HEADER.Machine == 0x8664 and pe.OPTIONAL_HEADER.Subsystem == 3
    info = pe.VS_FIXEDFILEINFO[0]
    assert info.FileVersionMS == 11 and info.FileVersionLS == 1 << 16
    systems = {dll.dll.decode().lower() for dll in pe.DIRECTORY_ENTRY_IMPORT}
    assert not any(name.startswith(('libgcc','libwinpthread','libstdc++','vcruntime','msvcp')) for name in systems)
    manifest = json.loads((folder/'assets.json').read_text())
    resources = next(t for t in pe.DIRECTORY_ENTRY_RESOURCE.entries if t.id == 10)
    blobs = {r.id: r.directory.entries[0].data.struct for r in resources.directory.entries}
    assert len(manifest) == len(blobs) == 26
    hashes = {}
    for name, index, size, digest, packed_size in manifest:
        entry = blobs[index]
        data = zlib.decompress(pe.get_data(entry.OffsetToData, entry.Size))
        assert entry.Size == packed_size and len(data) == size and sha(data) == digest, name
        hashes[name] = digest
        if name == 'TermWave.exe':
            assert data == Path('build-mingw/termwave.exe').read_bytes()
            assert b'TermWave 0.11.1' in data and b'LOCAL MUSIC / 0.11.1' in data
        if name.endswith('.zip'):
            with zipfile.ZipFile(io.BytesIO(data)) as archive:
                for filename in archive.namelist():
                    assert archive.read(filename) == Path(filename).read_bytes(), filename
        if name == 'Lisanslar/SHA256SUMS.txt':
            for line in data.decode().splitlines():
                expected, path = line.split('  ', 1)
                assert hashes[path] == expected, path
    assert b'LOCAL MUSIC / 0.11.1' in exe.read_bytes()
    assert 'CMakeFiles/termwave.dir/src/ui.cpp.obj' in (folder / 'console.map').read_text()
    print('PE x64 console 0.11.1, verified all 26 resources, source, vendor archives and portable player')
    print('Imports:', ', '.join(sorted(systems)))
    print(sha(exe.read_bytes()), exe)

if __name__ == '__main__':
    if not __debug__:
        raise RuntimeError('Run without -O to enable validation')
    verify()
