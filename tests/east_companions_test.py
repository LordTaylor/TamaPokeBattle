"""Every East Blue companion has the clips that home and battle ask for."""
from pathlib import Path
from struct import unpack_from
import re
import zlib

IDLE, WALK_L, WALK_R, SLEEP, EAT, HURT, ATTACK = range(7)
text = (Path(__file__).resolve().parents[1] / 'firmware/catalog/east_companions.h').read_text()
packed = re.findall(r'uint8_t sprite\d+\[\] = \{(.*?)\};', text, re.S)
lengths = [int(n) for n in re.findall(r'sizeof\(sprite\d+\),(\d+)\}', text)]
assert len(packed) == len(lengths) == 10

for body, length in zip(packed, lengths):
    blob = zlib.decompress(bytes(int(n) for n in body.split(',') if n.strip()))
    assert len(blob) == length and blob[:4] == b'TPK2'
    colors, = unpack_from('<H', blob, 5)
    assert colors < 255
    at = 7 + 2 * colors
    clips = {}
    for _ in range(blob[4]):
        action, w, h, frames = blob[at:at + 4]
        at += 4
        delays = unpack_from(f'<{frames}H', blob, at)
        at += 2 * frames
        assert 0 < frames <= 24 and all(delays)
        cells = [blob[at + i * w * h:at + (i + 1) * w * h] for i in range(frames)]
        at += w * h * frames
        assert all(i == 255 or i < colors for cell in cells for i in cell)
        # Feet on the ground: the bottom row of every frame is drawn.
        assert all(any(i != 255 for i in cell[-w:]) for cell in cells)
        clips[action] = cells
    assert at == length
    assert set(clips) == {IDLE, WALK_L, WALK_R, SLEEP, EAT, HURT, ATTACK}
    for action in (SLEEP, EAT):
        assert len(set(clips[action])) >= 2, 'a still picture'
print('East Blue companions: 10 with sleep, eat and hurt OK')
