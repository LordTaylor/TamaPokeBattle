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


BUILT_IN = (0, 1, 2, 3)  # idle, walk left, walk right, sleep


def compact(raw):
    """Keep only the clips that fit on the board without an SD card."""
    pos = 7 + 2*int.from_bytes(raw[5:7], 'little')
    palette = raw[5:pos]
    kept = {}
    for _ in range(raw[4]):
        action, w, h, count = raw[pos:pos+4]
        end = pos+4+count*(2+w*h)
        if action in BUILT_IN:
            kept[action] = raw[pos:end]
        pos = end
    if pos != len(raw) or 0 not in kept:
        raise ValueError('damaged sprite or missing idle')
    return raw[:4] + bytes([len(kept)]) + palette + b''.join(kept.values())


def embed(root, out):
    """Include standing, walking and sleeping for play without an SD card."""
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
        add(compact(normal.read_bytes()))
        add(compact((shiny if shiny.exists() else normal).read_bytes()))
    print('embedded size', len(blob), len(entries))
    table = b''.join(struct.pack('<III', *row) for row in entries)
    image = struct.pack('<4sIII', b'TWG1', len(entries), len(blob), zlib.crc32(table)) + table + blob
    if len(image) > 0x400000:  # asset_pack::MAX_BYTES
        raise SystemExit('graphics image is too big')
    (out/'graphics.bin').write_bytes(image)


if __name__ == '__main__':
    embed(args.sdcard, args.output)
