# SPDX-License-Identifier: MIT
"""Round-trip the original skeletal baker's PNG, native pixels and metadata."""
import argparse
import json
import pathlib
import struct
import subprocess
import tempfile
import zlib


def check_png(path, rgba):
    data = path.read_bytes()
    assert data[:8] == b'\x89PNG\r\n\x1a\n'
    pos, compressed, dims = 8, bytearray(), None
    while pos < len(data):
        n = struct.unpack_from('>I', data, pos)[0]
        kind = data[pos+4:pos+8]
        payload = data[pos+8:pos+8+n]
        crc = struct.unpack_from('>I', data, pos+8+n)[0]
        assert zlib.crc32(kind+payload) == crc
        if kind == b'IHDR':
            w, h, depth, color, compression, filtering, interlace = struct.unpack('>IIBBBBB', payload)
            assert (depth, color, compression, filtering, interlace) == (8, 6, 0, 0, 0)
            dims = w, h
        if kind == b'IDAT':
            compressed.extend(payload)
        pos += 12+n
    raw = zlib.decompress(compressed)
    w, h = dims
    assert len(raw) == h*(w*4+1)
    assert all(raw[y*(w*4+1)] == 0 for y in range(h))
    assert b''.join(raw[y*(w*4+1)+1:(y+1)*(w*4+1)] for y in range(h)) == rgba
    return dims


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--baker', required=True)
    parser.add_argument('--assets', required=True)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix='mrr-character-png-', dir=pathlib.Path.cwd()) as temp:
        out = pathlib.Path(temp)
        command = [args.baker, '--original-demo', args.assets, str(out)]
        subprocess.run(command, check=True)
        before = {p.name: p.read_bytes() for p in out.iterdir()}
        subprocess.run(command, check=True)
        assert before == {p.name: p.read_bytes() for p in out.iterdir()}
        for directions in (4, 8, 16):
            stem = out / f'robot-{directions}'
            pixels = stem.with_suffix('.rgba').read_bytes()
            dims = check_png(stem.with_suffix('.png'), pixels)
            atlas = json.loads(stem.with_suffix('.json').read_text())
            metadata = json.loads(stem.with_suffix('.metadata.json').read_text())
            assert (atlas['width'], atlas['height']) == dims
            assert len(atlas['frames']) == 4*4*directions
            assert metadata['directions'] == directions
            assert metadata['sourceCapability'].startswith('validated skeletal')
            assert metadata['cacheKey']
    print('Original skeletal PNG/RGBA/metadata round-trip and exact regeneration: 4/8/16 directions passed')


if __name__ == '__main__':
    main()
