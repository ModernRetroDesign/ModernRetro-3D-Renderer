# SPDX-License-Identifier: MIT
"""Reproduce original M21 tones. FFmpeg is a local encoding tool, never bundled."""
from pathlib import Path
import argparse
import hashlib
import json
import math
import shutil
import struct
import subprocess
import wave


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--output', type=Path, default=Path('profiles/assets/audio'))
    args = parser.parse_args()
    root = args.output
    root.mkdir(parents=True, exist_ok=True)
    encoder = shutil.which('ffmpeg')
    if not encoder:
        raise SystemExit('FFmpeg is required only to regenerate FLAC/Vorbis source assets')
    for name, period, duration in [('title', 240, 2), ('level', 200, 2), ('boss', 160, 2),
                                   ('victory', 120, 2), ('attack', 100, .12), ('jump', 160, .16),
                                   ('damage', 300, .2), ('pickup', 80, .18), ('menu', 200, .08),
                                   ('forest', 480, 1), ('rain', 600, 1), ('wind', 800, 1),
                                   ('industrial', 120, 1), ('water', 400, 1), ('cavern', 960, 1),
                                   ('indoors', 1000, 1), ('underwater', 1200, 1)]:
        frames = round(duration * 48000)
        effect = duration < 1
        samples = bytearray()
        for i in range(frames):
            envelope = (1 - i / frames) ** 2 * min(1, i / 64) if effect else 1
            value = math.sin(2 * math.pi * (i % period) / period) * .12 * envelope
            if name == 'forest':
                # An authored ambient texture, not a recording or acoustic simulation.
                value += .03 * math.sin(2 * math.pi * (i % 300) / 300)
            sample = max(-32768, min(32767, round(value * 32767)))
            samples += struct.pack('<hh', sample, sample)
        with wave.open(str(root / (name + '.wav')), 'wb') as output:
            output.setparams((2, 2, 48000, 0, 'NONE', 'not compressed'))
            output.writeframes(samples)
    for name, extension in [('level', 'flac'), ('boss', 'ogg')]:
        cmd = [encoder, '-nostdin', '-hide_banner', '-loglevel', 'error', '-y', '-i', str(root / (name + '.wav'))]
        if extension == 'ogg':
            cmd += ['-c:a', 'libvorbis', '-q:a', '6']
        subprocess.run(cmd + [str(root / (name + '.' + extension))], check=True)
    identity = {p.name: hashlib.sha256(p.read_bytes()).hexdigest() for p in sorted(root.iterdir())
                if p.suffix in {'.wav', '.flac', '.ogg'}}
    (root / 'identity.json').write_text(json.dumps(identity, indent=2) + '\n')
    print('Generated', len(identity), 'original licensed audio assets')


if __name__ == '__main__':
    main()
