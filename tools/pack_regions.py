"""Pack only locally available TPK2 files. Output goes in a separate directory."""
import argparse
from pathlib import Path
import struct
import zlib

from make_thumbs import read_pmd_idle_frame0, shrink
from regions import NATIONAL


def build(root, out):
    out.mkdir(parents=True, exist_ok=True)
    records = []
    part = 0
    block = bytearray()
    thumbs = []
    for i, n in enumerate(NATIONAL[1:], 1):
        base = root / ('mons' if i <= 395 else 'all')
        number = f'{i:03d}' if i <= 395 else f'{n:04d}'
        w, h, palette, pixels = shrink(*read_pmd_idle_frame0(base / f'p{number}.bin'))
        thumbs.append(struct.pack(f'<BBB{len(palette)}H', w, h, len(palette), *palette) + pixels)
        if i <= 395:
            continue
        for variant in ('p', 'ps'):
            src = base / f'{variant}{number}.bin'
            if not src.exists() and variant == 'ps':
                records.append(records[-1])
                continue
            raw = src.read_bytes()
            packed = zlib.compress(raw, 6)
            if len(block) + len(packed) > 3500000:
                (out / f'r984_{part:02}.bin').write_bytes(block)
                block = bytearray()
                part += 1
            records.append((part, len(block), len(packed), len(raw)))
            block.extend(packed)
    (out / f'r984_{part:02}.bin').write_bytes(block)
    (out / 'r984.idx').write_bytes(b''.join(struct.pack('<IIII', *row) for row in records))
    offsets = bytearray(struct.pack('<4sH', b'TPTH', len(thumbs)))
    pos = 6 + 4*len(thumbs)
    for blob in thumbs:
        offsets.extend(struct.pack('<I', pos))
        pos += len(blob)
    (out / 't984.bin').write_bytes(offsets + b''.join(thumbs))
    print(len(thumbs), 'thumbnails,', part+1, 'parts')


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('sdcard', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    build(args.sdcard, args.output)


def idle(raw):
    pos = 7 + 2*int.from_bytes(raw[5:7], 'little')
    header = raw[:4] + bytes([1]) + raw[5:pos]
    for _ in range(raw[4]):
        action, w, h, count = raw[pos:pos+4]
        end = pos+4+count*(2+w*h)
        if action == 0:
            return header + raw[pos:end]
        pos = end
    raise ValueError('missing idle')


def embed(root, out):
    """Include compact idle animations for play without an SD card."""
    blob = bytearray()
    entries = []
    unique = {}

    def add(data):
        if data not in unique:
            compressed = zlib.compress(data, 9)
            unique[data] = (len(blob), len(compressed), len(data))
            blob.extend(compressed)
        entries.append(unique[data])

    add((out/'t984.bin').read_bytes())
    for i, n in enumerate(NATIONAL[1:], 1):
        base = root / ('mons' if i <= 395 else 'all')
        number = f'{i:03d}' if i <= 395 else f'{n:04d}'
        normal = base / f'p{number}.bin'
        shiny = base / f'ps{number}.bin'
        add(idle(normal.read_bytes()))
        add(idle((shiny if shiny.exists() else normal).read_bytes()))
    print('embedded size', len(blob), len(entries))
    with (out/'region_assets.h').open('w') as f:
        f.write('#pragma once\nstatic const uint32_t regionParts[][3]={\n')
        for row in entries:
            f.write('{%d,%d,%d},\n' % row)
        f.write('};\nstatic const uint8_t regionData[]={\n')
        for i in range(0,len(blob),48):
            f.write(','.join(map(str,blob[i:i+48]))+',\n')
        f.write('};\n')


if __name__ == '__main__':
    embed(args.sdcard, args.output)
