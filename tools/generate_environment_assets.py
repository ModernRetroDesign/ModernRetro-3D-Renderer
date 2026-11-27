# SPDX-License-Identifier: MIT
"""Reproducible original presentation-only storm sound; no game/captured media."""
import hashlib
import json
import math
from pathlib import Path
import random
import struct
import wave
import zlib

folder = Path(__file__).resolve().parents[1] / 'profiles/assets/environment'
folder.mkdir(parents=True, exist_ok=True)
rng = random.Random(23)
rate = 48000
frames = int(rate * 1.5)
filtered = 0.0
samples = bytearray()
for frame in range(frames):
    seconds = frame / rate
    filtered = filtered * .97 + rng.uniform(-1, 1) * .03
    envelope = min(1, seconds / .025) * math.exp(-seconds * 3.0)
    rumble = math.sin(seconds * 2 * math.pi * 43) * .13
    value = max(-.8, min(.8, (filtered * 2.5 + rumble) * envelope))
    samples.extend(struct.pack('<h', round(value * 32767)))
path = folder / 'thunder.wav'
with wave.open(str(path), 'wb') as output:
    output.setnchannels(1)
    output.setsampwidth(2)
    output.setframerate(rate)
    output.writeframes(samples)
face_colors = [(210, 90, 50), (40, 120, 180), (100, 170, 230),
               (55, 65, 50), (110, 155, 75), (145, 90, 165)]
def chunk(kind, data):
    return struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data))
face_names = []
for name, color in zip(['px', 'nx', 'py', 'ny', 'pz', 'nz'], face_colors):
    face_names.append('sky-' + name + '.png')
    rows = b''.join(b'\x00' + bytes((*color, 255)) * 16 for _ in range(16))
    png = b'\x89PNG\r\n\x1a\n'
    png += chunk(b'IHDR', struct.pack('>IIBBBBB', 16, 16, 8, 6, 0, 0, 0))
    png += chunk(b'IDAT', zlib.compress(rows)) + chunk(b'IEND', b'')
    (folder / face_names[-1]).write_bytes(png)
(folder / 'LICENSE.txt').write_text(
    'Original ModernRetro3dRenderer environment presentation assets\n'
    'Copyright (c) 2026 ModernRetro3dRenderer contributors\n'
    'SPDX-License-Identifier: MIT\n'
    'The project root LICENSE applies. thunder.wav is synthesized by\n'
    'tools/generate_environment_assets.py; the same script creates six original\n'
    'solid-color sky-*.png cubemap orientation fixtures. No recordings, ROMs, BIOS\n'
    'or game data. These diagnostic sky faces do not represent retail environments.\n', encoding='utf-8')
files = {name: hashlib.sha256((folder / name).read_bytes()).hexdigest()
         for name in ['thunder.wav', 'LICENSE.txt', *face_names]}
(folder / 'identity.json').write_text(json.dumps({'files': files}, indent=2) + '\n', encoding='utf-8')
print('Generated original storm sound and license identity')
