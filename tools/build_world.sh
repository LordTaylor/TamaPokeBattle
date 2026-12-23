#!/bin/bash
# Build the World edition from the assets stored in this checkout.
set -euo pipefail
cd "$(dirname "$0")/.."
export EAST_BLUE_OUTPUT="${EAST_BLUE_OUTPUT:-$(mktemp -d)/east-blue}"
stage=$(mktemp -d)
trap 'rm -rf "$stage"' EXIT
mkdir -p "$stage/TamaPoke" "$stage/sdcard/all" "$stage/build"
ln -s "$PWD/tools/sdcard/mons" "$stage/sdcard/mons"
PYTHONPATH=tools python3 - "$stage/sdcard/all" <<'PY'
import struct,sys,zlib
from pathlib import Path
from regions import NATIONAL
root=Path("tools/assets/world")
index=(root/"r984.idx").read_bytes()
assert len(index)==(len(NATIONAL)-396)*32
parts={}
for i,(part,offset,size,length) in enumerate(struct.iter_unpack("<IIII",index)):
    if part not in parts:
        parts[part]=(root/f"r984_{part:02}.bin").read_bytes()
    raw=zlib.decompress(parts[part][offset:offset+size])
    assert len(raw)==length and raw.startswith(b'TPK2')
    name=('ps' if i%2 else 'p')+f'{NATIONAL[396+i//2]:04}.bin'
    (Path(sys.argv[1])/name).write_bytes(raw)
PY
python3 tools/pack_regions.py "$stage/sdcard" "$stage/assets"
bash tools/stage_sketch.sh "$stage/TamaPoke"
maps="-ffile-prefix-map=$HOME=/builder -ffile-prefix-map=/$HOME=/builder -ffile-prefix-map=$stage=/build"
arduino-cli compile --clean --fqbn esp32:esp32:esp32s3:CDCOnBoot=cdc,FlashSize=16M,PSRAM=opi,PartitionScheme=app3M_fat9M_16MB \
  --build-property "compiler.cpp.extra_flags=$maps -DTAMAPOKE_GEN3_RELEASE" \
  --build-property "compiler.c.extra_flags=$maps" \
  --build-path "$stage/build" "$stage/TamaPoke"
python3 tools/size_report.py "$stage/build/TamaPoke.ino.bin"
cp "$stage/assets/graphics.bin" "$stage/build/"
python3 - "$stage/build" <<'PY'
import sys,json,os
from pathlib import Path
root=Path(sys.argv[1])
files=['TamaPoke.ino.bootloader.bin','TamaPoke.ino.partitions.bin','boot_app0.bin','TamaPoke.ino.bin','graphics.bin']
manifest=json.loads(Path('web/manifest-world.json').read_text())
out=Path(os.environ['EAST_BLUE_OUTPUT']).resolve()
assert out != Path('web').resolve()
out.mkdir(parents=True,exist_ok=True)
version=manifest['version']
manifest['version']='1.43.0-east-blue'
manifest['name']='TamaPoke East Blue'
manifest.pop('released',None)
for part in manifest['builds'][0]['parts']:
    part['path']=part['path'].replace(version,manifest['version'])
app=(root/files[3]).read_bytes()
assert str(Path.home()).encode() not in app
assert manifest['version'].encode() in app and len(app)<=0x300000
assert not any(x in app for x in [b'TRADETEST',b'TRADECHECK',b'TESTMON',b'TESTEVO',b'FRAME REGION'])
parts=manifest['builds'][0]['parts']
assert [p['offset'] for p in parts]==[0,32768,57344,65536,0x710000]
for name,part in zip(files,parts):
    dest=out/part['path']
    dest.parent.mkdir(parents=True,exist_ok=True)
    dest.write_bytes((root/name).read_bytes())
    print(dest,dest.stat().st_size)
(out/'manifest-world.json').write_text(json.dumps(manifest,indent=2))
html=Path('web/world.html').read_text().replace('TamaPoke World','TamaPoke East Blue').replace('Install 1.42.0</title>','1.43.0</title>')
(out/'index.html').write_text(html.replace('10 regions · 984','East Blue · 7 fighters · 10 regions · 984').replace(version+'<',manifest['version']+'<'))
PY
