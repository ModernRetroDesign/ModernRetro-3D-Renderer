#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Regenerate original M22 test media; local FFmpeg encoder is never linked/shipped.
The verified encoder is FFmpeg 8.0 (Gyan full build), libvpx/Vorbis. Outputs are
original mathematical imagery, tones, portraits and source-owned subtitle text.
"""
import argparse
import hashlib
import json
from pathlib import Path
import math
import struct
import subprocess
import tempfile
import wave


def generate(output, ffmpeg):
    output.mkdir(parents=True, exist_ok=True)
    version = subprocess.check_output([ffmpeg, '-version'], text=True).splitlines()[0]
    if not version.startswith('ffmpeg version 8.0-'):
        raise ValueError('Use the verified local FFmpeg 8.0 encoder for byte-identical assets')
    with tempfile.TemporaryDirectory(prefix='mrr-cinematic-media-') as temp:
        tone = Path(temp) / 'tone.wav'
        with wave.open(str(tone), 'wb') as out:
            out.setparams((2, 2, 48000, 0, 'NONE', 'not compressed'))
            out.writeframes(b''.join(struct.pack('<hh', *([int(5000 * math.sin(2 * math.pi *
                            (440 if i < 48000 else 880) * i / 48000))] * 2)) for i in range(96000)))
        commands = [ffmpeg, '-hide_banner', '-loglevel', 'error', '-y', '-f', 'rawvideo', '-pix_fmt', 'rgb24',
                    '-s', '1280x720', '-r', '30', '-i', 'pipe:0', '-i', str(tone), '-c:v', 'libvpx',
                    '-b:v', '1M', '-deadline', 'good', '-cpu-used', '4', '-g', '30', '-pix_fmt', 'yuv420p',
                    '-vf', 'scale=out_color_matrix=bt709:out_range=tv',
                    '-color_primaries', 'bt709', '-color_trc', 'iec61966-2-1', '-colorspace', 'bt709',
                    '-color_range', 'tv', '-c:a', 'libvorbis', '-q:a', '4', '-fflags', '+bitexact',
                    '-flags:v', '+bitexact', '-flags:a', '+bitexact', str(output / 'opening.webm')]
        process = subprocess.Popen(commands, stdin=subprocess.PIPE)
        try:
            for frame in range(60):
                rows = []
                for y in range(720):
                    color = (24, 40, 80) if y < 180 else (40, 110, 150) if y < 540 else (225, 180, 50)
                    row = bytearray(bytes(color) * 1280)
                    if 240 <= y < 480:
                        x = 40 + frame * 18
                        row[x * 3:(x + 80) * 3] = bytes((220, 240, 255)) * 80
                    if 600 <= y < 640:
                        row[40 * 3:(40 + frame * 20) * 3] = bytes((40, 230, 120)) * (frame * 20)
                    rows.append(row)
                process.stdin.write(b''.join(rows))
        finally:
            process.stdin.close()
        if process.wait():
            raise RuntimeError('Owned video encoding failed')
        # Explicit container metadata survives encoders that omit codecpar color fields.
        staged=output/'opening-metadata.webm'
        subprocess.run([ffmpeg,'-hide_banner','-loglevel','error','-y','-i',str(output/'opening.webm'),
            '-map','0','-c','copy','-colorspace','bt709','-color_trc','iec61966-2-1',
            '-color_primaries','bt709','-color_range','tv','-fflags','+bitexact',str(staged)],check=True)
        staged.replace(output/'opening.webm')
        (output / 'signal-bed.wav').write_bytes(tone.read_bytes())
    for name, color in [('pilot', (52, 170, 235)), ('guide', (235, 166, 52))]:
        rgba = bytearray()
        for y in range(64):
            for x in range(64):
                c = (18, 24, 40, 255)
                if 8 <= x < 56 and 8 <= y < 56:
                    c = (*color, 255)
                if 18 <= x < 46 and 17 <= y < 49:
                    c = (224, 220, 194, 255)
                if (22 <= x < 26 and 27 <= y < 31) or (38 <= x < 42 and 27 <= y < 31):
                    c = (15, 25, 35, 255)
                if 25 <= x < 39 and y == 41:
                    c = (44, 54, 64, 255)
                rgba.extend(c)
        (output / (name + '.rgba')).write_bytes(rgba)
        (output / (name + '.json')).write_text(json.dumps({'version': 2, 'texture': name + '.rgba',
             'width': 64, 'height': 64, 'frames': [{'x': 0, 'y': 0, 'width': 64, 'height': 64}],
             'actors': {}}, indent=2) + '\n')
    (output / 'opening.srt').write_text('1\n00:00:00,000 --> 00:00:01,000\nTHE SIGNAL IS CLEAR.\n\n'
                                       '2\n00:00:01,000 --> 00:00:02,000\nRETURN TO THE DECK.\n', encoding='utf-8')
    identities = {p.name: hashlib.sha256(p.read_bytes()).hexdigest() for p in sorted(output.iterdir())
                  if p.suffix in {'.webm', '.rgba', '.json', '.srt', '.wav'} and p.name != 'identity.json'}
    (output / 'identity.json').write_text(json.dumps(identities, indent=2) + '\n')
    return identities


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--out', type=Path, required=True)
    p.add_argument('--ffmpeg', default='ffmpeg')
    args = p.parse_args()
    print(json.dumps(generate(args.out, args.ffmpeg), indent=2))
