# SPDX-License-Identifier: MIT
"""Encode original 8x8 Signal Relay art for each VDP. Zero is transparent in sprite tiles."""

import argparse
from pathlib import Path


def art():
    yield [0] * 64
    yield [1 if y in (0, 7) else 2 + ((x // 2 + y // 2) % 2) for y in range(8) for x in range(8)]
    yield [4 if y in (0, 7) or x in (0, 7) else 5 + ((x + y) % 2) for y in range(8) for x in range(8)]
    yield [7 if (x == 3 and 1 <= y <= 5) or (y == 3 and 1 <= x <= 5) else 0 for y in range(8) for x in range(8)]
    yield [8 if x in (1, 6) or (x in (2, 5) and y % 4 == 0) else 0 for y in range(8) for x in range(8)]
    for walk in (False, True):
        yield [6 if 2 <= x < 6 and 1 <= y <= 5 and y != 3 else
               7 if (y == 3 and 1 <= x <= 6) or (y == 6 and x in (2, 5 if walk else 4)) else
               4 if y == 7 and x in (2, 6 if walk else 5) else 0
               for y in range(8) for x in range(8)]
    for walk in (False, True):
        yield [9 if 1 <= x <= 6 and 2 <= y <= 5 else
               7 if (y == 1 and x in (1, 6)) or (y == 6 and x in (2, 6 if walk else 5)) else 0
               for y in range(8) for x in range(8)]
    yield [7 if abs(x - 3) + abs(y - 3) <= 2 else 4 if abs(x - 3) + abs(y - 3) == 3 else 0
           for y in range(8) for x in range(8)]


def row_bits(tile, row, plane):
    return sum(((tile[row * 8 + x] >> plane) & 1) << (7 - x) for x in range(8))


def encode(tile, layout):
    if layout == "sms":
        return bytes(row_bits(tile, row, plane) for row in range(8) for plane in range(4))
    if layout == "snes":
        return bytes(row_bits(tile, row, pair * 2 + plane) for pair in range(2) for row in range(8) for plane in range(2))
    if layout == "snes2":
        return bytes(row_bits(tile, row, plane) for row in range(8) for plane in range(2))
    if layout == "gba8":
        return bytes(tile)
    shift = 0 if layout == "gba" else 4
    return bytes((tile[i] << shift) | (tile[i + 1] << (4 - shift)) for i in range(0, 64, 2))


def tile_at(x, y, back):
    if back:
        return 3 if (x, y) in ((5, 7), (20, 5), (12, 3), (28, 8)) else 0
    if y >= 18:
        return 1
    if y == 14 and 10 <= x < 18:
        return 2
    if x == 25 and 9 <= y < 18:
        return 4
    return 3 if (x, y) == (6, 10) else 0


def map_data(layout, back):
    columns = 64 if layout == "md" else 32
    rows = 28 if layout == "sms" else 32
    order = "big" if layout == "md" else "little"
    result = bytearray()
    for y in range(rows):
        for x in range(columns):
            tile = tile_at(x % 32, y, back)
            if tile == 4 and y % 2:
                tile |= {"sms": 0x1200, "md": 0x8800, "snes": 0x6000, "gba": 0x400}[layout]
            result.extend(tile.to_bytes(2, order))
    return result


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("layout", choices=("sms", "md", "snes", "gba"))
    parser.add_argument("directory", type=Path)
    settings = parser.parse_args()
    directory = settings.directory
    directory.mkdir(parents=True, exist_ok=True)
    tiles = list(art())
    (directory / "patterns.bin").write_bytes(b"".join(encode(tile, settings.layout) for tile in tiles))
    (directory / "level.bin").write_bytes(map_data(settings.layout, False))
    if settings.layout in ("md", "snes"):
        (directory / "background.bin").write_bytes(map_data(settings.layout, True))
    if settings.layout == "gba":
        (directory / "affine.bin").write_bytes(b"".join(encode(tile, "gba8") for tile in tiles))
        (directory / "affine_map.bin").write_bytes(bytes(tile_at(x, y, True) for y in range(32) for x in range(32)))


if __name__ == "__main__":
    main()
