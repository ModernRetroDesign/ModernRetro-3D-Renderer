#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Encode owned mathematical codec/metadata fixtures; encoder is never shipped."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess


def build(directory, encoder, long=False):
    directory.mkdir(parents=True, exist_ok=True)
    version = subprocess.check_output([encoder, '-version'], text=True).splitlines()[0]
    if not version.startswith('ffmpeg version 8.0-'):
        raise ValueError('Fixture reproducibility requires the reviewed FFmpeg 8.0 encoder')
    base = [encoder, '-hide_banner', '-loglevel', 'error', '-y', '-f', 'lavfi', '-i',
            'color=c=0x28466e:size=96x64:rate=30:duration=1', '-f', 'lavfi', '-i',
            'sine=frequency=880:sample_rate=44100:duration=1']
    common = ['-threads', '1', '-fflags', '+bitexact', '-flags:v', '+bitexact', '-flags:a', '+bitexact']
    for name, options in [
        ('vp9-flac.mkv', ['-c:v', 'libvpx-vp9', '-deadline', 'realtime', '-cpu-used', '8', '-c:a', 'flac']),
        ('vp8-pcm.mkv', ['-c:v', 'libvpx', '-deadline', 'realtime', '-c:a', 'pcm_s16le']),
        ('hdr-rejected.mkv', ['-c:v', 'libvpx-vp9', '-deadline', 'realtime', '-cpu-used', '8', '-color_trc', 'smpte2084', '-color_primaries', 'bt2020', '-c:a', 'flac']),
        ('codec-rejected.mkv', ['-c:v', 'libx264', '-preset', 'ultrafast', '-c:a', 'flac']),
    ]:
        subprocess.run([*base, *options, *common, str(directory / name)], check=True)
    # libvpx does not retain all transfer/primaries options in encoder codecpar.
    # Remux explicit container color metadata, then verify the intended fixture.
    hdr=directory/'hdr-rejected.mkv'
    staged=directory/'hdr-metadata.mkv'
    subprocess.run([encoder,'-hide_banner','-loglevel','error','-y','-i',str(hdr),'-map','0','-c','copy',
        '-color_trc','smpte2084','-color_primaries','bt2020','-fflags','+bitexact',str(staged)],check=True)
    staged.replace(hdr)
    if long:
        subprocess.run([encoder, '-hide_banner', '-loglevel', 'error', '-y', '-f', 'lavfi', '-i',
            'testsrc2=size=1280x720:rate=30:duration=125', '-f', 'lavfi', '-i',
            'sine=frequency=440:sample_rate=48000:duration=125', '-c:v', 'libvpx', '-b:v', '1M',
            '-deadline', 'realtime', '-cpu-used', '8', '-g', '30', '-c:a', 'libvorbis',
            *common, str(directory / 'long.webm')], check=True)
    (directory / 'identity.json').write_text(json.dumps({p.name: hashlib.sha256(p.read_bytes()).hexdigest()
        for p in sorted(directory.iterdir()) if p.suffix in {'.mkv', '.webm'}}, indent=2) + '\n')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--out', type=Path, required=True)
    parser.add_argument('--ffmpeg', default='ffmpeg')
    parser.add_argument('--long', action='store_true')
    args = parser.parse_args()
    build(args.out, args.ffmpeg, args.long)
