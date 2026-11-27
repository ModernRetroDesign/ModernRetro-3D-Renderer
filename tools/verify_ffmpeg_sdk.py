#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Verify exact source, declared file hashes, and actual shared-library capabilities."""
import argparse
import ctypes
import hashlib
import json
import os
from pathlib import Path
import shlex
import sys

from build_ffmpeg_sdk import FLAGS, SOURCE_SHA, REVISION


def require(value, why):
    if not value:
        raise ValueError(why)


def verify(root):
    root = root.resolve(strict=True)
    record = json.loads((root / 'identity.json').read_text())
    require(record['version'] == '8.0.3' and record['revision'] == REVISION and
            record['sourceSha256'] == SOURCE_SHA, 'Unreviewed video SDK identity')
    require(record['runtimeLicense'] == 'LGPL-2.1-or-later' and not record['upstreamChanges'],
            'Unreviewed license or source modifications')
    require(shlex.split(record['configuration']) == FLAGS, 'Video SDK build flags differ from audited subset')
    for relative, expected in record['files'].items():
        path = root / relative
        require(path.resolve().is_relative_to(root) and path.is_file() and not path.is_symlink(), 'Unsafe SDK path')
        require(hashlib.sha256(path.read_bytes()).hexdigest() == expected, 'SDK file changed: ' + relative)
    require(hashlib.sha256((root / 'source/ffmpeg-8.0.3.tar.xz').read_bytes()).hexdigest() == SOURCE_SHA,
            'Missing/mismatched corresponding source archive')
    for name in ['COPYING.LGPLv2.1', 'LICENSE.md', 'source/build_ffmpeg_sdk.py',
                 'source/configuration.txt', 'source/CHANGES.txt']:
        require((root / name).is_file(), 'Missing license/source build material: ' + name)
    if os.name != 'nt':
        raise ValueError('The currently audited runtime verification is Windows-only')
    codecs = []
    with os.add_dll_directory(str(root / 'bin')):
        libraries = {}
        for name, version in [('avutil', 60), ('avcodec', 62), ('avformat', 62), ('swscale', 9), ('swresample', 6)]:
            lib = ctypes.CDLL(str(root / 'bin' / f'{name}-{version}.dll'))
            libraries[name] = lib
            for suffix, expected in [('license', 'LGPL version 2.1 or later'), ('configuration', record['configuration'])]:
                function = getattr(lib, name + '_' + suffix)
                function.restype = ctypes.c_char_p
                actual = function().decode()
                require(actual == expected, f'Actual {name} {suffix} differs from audited identity')
        libraries['avutil'].av_version_info.restype = ctypes.c_char_p
        require(libraries['avutil'].av_version_info().decode() == '8.0.3', 'Actual runtime version differs')

        class Codec(ctypes.Structure):
            _fields_ = [('name', ctypes.c_char_p), ('long_name', ctypes.c_char_p),
                        ('type', ctypes.c_int), ('id', ctypes.c_int)]
        avcodec = libraries['avcodec']
        avcodec.av_codec_iterate.argtypes = [ctypes.POINTER(ctypes.c_void_p)]
        avcodec.av_codec_iterate.restype = ctypes.POINTER(Codec)
        avcodec.av_codec_is_decoder.argtypes = [ctypes.POINTER(Codec)]
        avcodec.av_codec_is_encoder.argtypes = [ctypes.POINTER(Codec)]
        opaque = ctypes.c_void_p()
        while True:
            codec = avcodec.av_codec_iterate(ctypes.byref(opaque))
            if not codec:
                break
            require(not avcodec.av_codec_is_encoder(codec), 'Encoder unexpectedly enabled')
            require(avcodec.av_codec_is_decoder(codec), 'Unknown codec registration')
            codecs.append(codec.contents.name.decode())
        require(sorted(codecs) == sorted(['vp8', 'vp9', 'vorbis', 'flac', 'pcm_s16le']),
                'Actual decoder set differs: ' + str(codecs))

        class Format(ctypes.Structure):
            _fields_ = [('name', ctypes.c_char_p)]
        avformat = libraries['avformat']
        avformat.av_demuxer_iterate.argtypes = [ctypes.POINTER(ctypes.c_void_p)]
        avformat.av_demuxer_iterate.restype = ctypes.POINTER(Format)
        opaque = ctypes.c_void_p()
        formats = []
        while True:
            item = avformat.av_demuxer_iterate(ctypes.byref(opaque))
            if not item:
                break
            formats.append(item.contents.name.decode())
        require(formats == ['matroska,webm'], 'Unexpected demuxers: ' + str(formats))
        avformat.avio_enum_protocols.argtypes = [ctypes.POINTER(ctypes.c_void_p), ctypes.c_int]
        avformat.avio_enum_protocols.restype = ctypes.c_char_p
        protocols = []
        opaque = ctypes.c_void_p()
        while True:
            protocol = avformat.avio_enum_protocols(ctypes.byref(opaque), 0)
            if not protocol:
                break
            protocols.append(protocol.decode())
        require(protocols == ['file'], 'Unexpected input protocols: ' + str(protocols))
    return {'version': '8.0.3', 'revision': REVISION, 'license': 'LGPL-2.1-or-later',
            'decoders': codecs, 'demuxers': formats, 'protocols': protocols,
            'filesChecked': len(record['files']), 'correspondingSourceVerified': True,
            'externalCodecLibraries': [], 'shared': True}


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--sdk', type=Path, required=True)
    parser.add_argument('--report', type=Path)
    args = parser.parse_args()
    result = verify(args.sdk)
    if args.report:
        args.report.write_text(json.dumps(result, indent=2) + '\n')
    print(json.dumps(result))
