#!/bin/sh
set -eu
cd "$(dirname "$0")"
./test.sh
./build.sh
python3 - <<'PY'
from hashlib import sha256
from pathlib import Path
from tempfile import TemporaryDirectory
from zipfile import ZipFile, ZipInfo, ZIP_DEFLATED

files = {}
for name in ('VitaShade.skprx','VitaShadeAudio.suprx'):
    files[name] = (Path('build') / name).read_bytes()
files['SHA256SUMS'] = ''.join(f'{sha256(data).hexdigest()}  {name}\n' for name,data in files.items()).encode()
for name in ('README.md','config-snippet.txt','tools/Lato-OFL.txt','preview.gif','preview.png','more.png'):
    files[name] = Path(name).read_bytes()
with TemporaryDirectory(dir='.') as tmp:
    path = Path(tmp) / 'VitaShade.zip'
    with ZipFile(path, 'w') as z:
        for name,data in files.items():
            info = ZipInfo(name)
            info.create_system = 0
            info.external_attr = 0x20
            z.writestr(info, data, compress_type=ZIP_DEFLATED, compresslevel=9)
    with ZipFile(path) as z:
        assert z.testzip() is None and z.namelist()==list(files)
        assert all(z.read(name)==data for name,data in files.items())
    path.replace('VitaShade.zip')
PY
