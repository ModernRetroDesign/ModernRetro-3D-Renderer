#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Build the optional minimal shared LGPL video SDK from exact unmodified source.
Run from an x64 MSVC developer environment with Git's shell and GNU make available.
Uses a new output directory, never deletes or patches upstream source. No download.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import shlex
import shutil
import subprocess
import tarfile

REVISION = '8ae0b34901ba60a802f183ee75a250a9fc3e09a5'
SOURCE_SHA = '6136812ea6d4e68bdba27e33c2a94382711cdf4f8602ffef056ff792bd6f9818'
FLAGS = ['--toolchain=msvc', '--arch=x86_64', '--target-os=win64', '--prefix=../sdk',
         '--disable-everything', '--disable-autodetect', '--disable-gpl', '--disable-nonfree',
         '--disable-version3', '--enable-shared', '--disable-static', '--disable-programs',
         '--disable-doc', '--disable-avdevice', '--disable-avfilter', '--disable-network',
         '--disable-debug', '--disable-x86asm', '--disable-inline-asm',
         '--enable-decoder=vp8,vp9,vorbis,flac,pcm_s16le', '--enable-parser=vp8,vp9,vorbis,flac',
         '--enable-demuxer=matroska', '--enable-protocol=file', '--enable-swscale',
         '--enable-swresample', '--enable-w32threads', '--extra-cflags=-MD']
MAKE_FLAGS = ['SHELL=sh.exe', 'CCDEP=true', 'CXXDEP=true', 'ASDEP=true', 'HOSTCCDEP=true']


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def msys(path):
    value = str(path.resolve()).replace('\\', '/')
    return '/' + value[0].lower() + value[2:] if len(value) > 2 and value[1] == ':' else value


def record_sdk(sdk, source, archive):
    configuration = next(line.split('=', 1)[1] for line in
                         (source / 'ffbuild/config.mak').read_text().splitlines()
                         if line.startswith('FFMPEG_CONFIGURATION='))
    files = {p.relative_to(sdk).as_posix(): digest(p) for directory in ['bin', 'include']
             for p in sorted((sdk / directory).rglob('*')) if p.is_file()}
    record = {'version': '8.0.3', 'revision': REVISION, 'sourceSha256': SOURCE_SHA,
              'configuration': configuration, 'runtimeLicense': 'LGPL-2.1-or-later',
              'upstreamChanges': [], 'files': files,
              'buildNote': 'Clean source build. Native Windows make dependency-file quoting is bypassed '
                           'with CCDEP/CXXDEP/ASDEP/HOSTCCDEP=true; no upstream/runtime patch.'}
    (sdk / 'identity.json').write_text(json.dumps(record, indent=2) + '\n')
    for name in ['COPYING.LGPLv2.1', 'LICENSE.md']:
        shutil.copyfile(source / name, sdk / name)
    bundle = sdk / 'source'
    bundle.mkdir(exist_ok=True)
    shutil.copyfile(archive, bundle / 'ffmpeg-8.0.3.tar.xz')
    shutil.copyfile(Path(__file__), bundle / 'build_ffmpeg_sdk.py')
    (bundle / 'configuration.txt').write_text(configuration + '\n\n' + 'make ' + ' '.join(MAKE_FLAGS) +
                                            '\nFresh source required; do not reuse stale objects.\n')
    (bundle / 'CHANGES.txt').write_text('Upstream source is unmodified. Only generated build outputs are created.\n')
    return record


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--archive', type=Path, required=True)
    p.add_argument('--out', type=Path, required=True)
    p.add_argument('--bash', type=Path, required=True)
    p.add_argument('--make', type=Path, required=True)
    p.add_argument('--jobs', type=int, default=4)
    a = p.parse_args()
    if os.name != 'nt' or not 1 <= a.jobs <= 16 or not shutil.which('cl.exe'):
        p.error('Use an x64 MSVC developer environment; jobs must be 1..16')
    if digest(a.archive) != SOURCE_SHA:
        p.error('Source archive does not match the audited FFmpeg 8.0.3 identity')
    if a.out.exists() and any(a.out.iterdir()):
        p.error('Output must be new/empty; use a separate directory to preserve previous builds')
    a.out.mkdir(parents=True, exist_ok=True)
    with tarfile.open(a.archive) as tar:
        for member in tar.getmembers():
            rel = PurePosixPath(member.name)
            if rel.is_absolute() or '..' in rel.parts or rel.parts[0] != 'ffmpeg-8.0.3' or not (member.isfile() or member.isdir()):
                raise ValueError('Unexpected source archive entry')
            target = a.out.joinpath(*rel.parts)
            if member.isdir():
                target.mkdir(parents=True, exist_ok=True)
            else:
                target.parent.mkdir(parents=True, exist_ok=True)
                with tar.extractfile(member) as src, target.open('xb') as dst:
                    shutil.copyfileobj(src, dst)
                target.chmod(member.mode)
    source = (a.out / 'ffmpeg-8.0.3').resolve()
    commands = ['./configure ' + ' '.join(shlex.quote(f) for f in FLAGS)]
    make = shlex.quote(msys(a.make)) + ' ' + ' '.join(MAKE_FLAGS)
    commands.extend([make + ' -j' + str(a.jobs), make + ' install'])
    env = dict(os.environ)
    env['PATH'] += os.pathsep + str(a.bash.parent.parent / 'usr/bin')
    subprocess.run([str(a.bash.resolve()), '-c', 'set -eu\n' + '\n'.join(commands)], cwd=source, env=env, check=True)
    record = record_sdk(a.out / 'sdk', source, a.archive)
    print('Audited shared SDK ready:', a.out / 'sdk', len(record['files']), 'identified files')


if __name__ == '__main__':
    main()
