"""Generate the project's original directional robot sprites using the Python standard library."""

import json
import math
import struct
import zlib
from pathlib import Path


CELL_W, CELL_H, COLUMNS = 32, 40, 16
PLAYER_POSES = ("run", "fall", "land", "attack", "hurt", "death")
ENEMY_POSES = ("attack", "hurt", "death")
POSES = ([('player', 'base', i) for i in range(8)] + [('patrol', 'base', i) for i in range(3)] +
         [('player', pose, i) for pose in PLAYER_POSES for i in range(2)] +
         [('patrol', pose, i) for pose in ENEMY_POSES for i in range(2)] +
         [(kind, pose, i) for kind in ('ranged', 'flying') for pose in ('base', *ENEMY_POSES)
          for i in range(3 if pose == 'base' else 2)])
ROWS = len(POSES)
WIDTH, HEIGHT = CELL_W * COLUMNS, CELL_H * ROWS + 32
OUTLINE = (13, 23, 35, 255)


def robot_boxes(kind, pose, row):
    if kind == 'flying':
        light = (255, 223, 130) if pose == 'attack' else (135, 243, 232)
        flap = (-0.06, 0.06, 0.12)[row]
        return [
            ((-0.47, 0.16, -0.31), (0.47, 0.72, 0.28), (74, 152, 198)),
            ((-0.34, 0.34, 0.26), (0.34, 0.57, 0.31), (28, 57, 89)),
            ((-0.18, 0.44, 0.30), (0.18, 0.53, 0.35), light),
            ((-0.70, 0.24 + flap, -0.22), (-0.39, 0.45 + flap, 0.19), (48, 82, 125)),
            ((0.39, 0.24 - flap, -0.22), (0.70, 0.45 - flap, 0.19), (48, 82, 125)),
            ((-0.65, 0.19 + flap, -0.13), (-0.54, 0.28 + flap, 0.16), light),
            ((0.54, 0.19 - flap, -0.13), (0.65, 0.28 - flap, 0.16), light),
        ]
    if kind != 'player':
        violet, dark, visor, lamp = ((166, 95, 199), (60, 48, 98), (41, 27, 57), (255, 111, 163))
        if kind == 'ranged':
            violet, dark, visor, lamp = ((159, 193, 85), (55, 79, 54), (36, 57, 49), (237, 249, 120))
        step = (-0.13, 0.0, 0.13)[row]
        barrel = 0.57 if pose == 'attack' and kind == 'ranged' else 0.36
        return [
            ((-0.48, 0.18, -0.29), (0.48, 0.84, 0.29), violet),
            ((-0.32, 0.43, 0.28), (0.32, 0.64, 0.34), visor),
            ((-0.19, 0.49, 0.33), (0.24, 0.58, barrel), lamp),
            ((-0.23, 0.43, -0.32), (0.23, 0.66, -0.28), dark),
            ((-0.42, 0, -0.24 + step), (-0.16, 0.24, 0.27 + step), dark),
            ((0.16, 0, -0.24 - step), (0.42, 0.24, 0.27 - step), dark),
            ((0.28, 0.81, -0.12), (0.4, 1.22 if kind == 'ranged' else 0.99, 0), lamp),
        ]

    orange, gold, slate, glass = (239, 129, 52), (255, 189, 82), (48, 67, 87), (32, 68, 87)
    aqua = (128, 241, 222)
    stride = (0, 0, -0.19, 0, 0.19, 0, 0.12, -0.1)[row] if pose == 'base' else 0
    bob = (0, 0.04, 0, 0.04, 0, 0.04, 0.09, 0.04)[row] if pose == 'base' else 0
    if pose == 'run':
        stride, bob = ((-0.29, 0.02), (0.29, 0.07))[row]
    elif pose == 'fall':
        stride, bob = ((0.1, 0.04), (-0.13, 0.0))[row]
    elif pose == 'land':
        bob = (-0.12, -0.04)[row]
    reach = (0.30, 0.43)[row] if pose == 'attack' else 0
    return [
        ((-0.31, 0.25, -0.24), (0.31, 0.88 + bob, 0.24), orange),
        ((-0.40, 0.81 + bob, -0.29), (0.40, 1.38 + bob, 0.31), gold),
        ((-0.35, 0.92 + bob, 0.30), (0.35, 1.18 + bob, 0.37), slate),
        ((-0.23, 0.99 + bob, 0.36), (-0.06, 1.115 + bob, 0.38), aqua),
        ((0.06, 0.99 + bob, 0.36), (0.23, 1.115 + bob, 0.38), aqua),
        ((-0.24, 0.99 + bob, -0.34), (0.24, 1.2 + bob, -0.28), glass),
        ((-0.12, 1.05 + bob, -0.35), (0.12, 1.11 + bob, -0.33), aqua),
        ((-0.22, 0, -0.18 + stride), (-0.04, 0.36, 0.29 + stride), slate),
        ((0.04, 0, -0.18 - stride), (0.22, 0.36, 0.29 - stride), slate),
        ((-0.49, 0.38, -0.15 - stride), (-0.31, 0.72, 0.20 - stride), orange),
        ((0.31, 0.38, -0.15 + stride + reach), (0.49, 0.72, 0.20 + stride + reach), orange),
        ((0.19, 1.38 + bob, -0.07), (0.25, 1.57 + bob, 0), slate),
        ((0.15, 1.55 + bob, -0.10), (0.29, 1.69 + bob, 0.04), aqua),
    ]


def edge(a, b, p):
    return (b[0] - a[0]) * (p[1] - a[1]) - (b[1] - a[1]) * (p[0] - a[0])


def draw_robot(view: int, row: int):
    angle = math.tau * view / COLUMNS
    s, c = math.sin(angle), math.cos(angle)
    tilt_s, tilt_c = 0.19, math.sqrt(1 - 0.19**2)
    pixels = [(0, 0, 0, 0)] * (CELL_W * CELL_H)
    depth = [-math.inf] * len(pixels)

    def project(p):
        x, y, z = p
        toward = s * x + c * z
        return (16 + 20 * (c * x - s * z), 37 - 20 * (tilt_c * y - tilt_s * toward),
                tilt_c * toward + tilt_s * y)

    def triangle(a, b, c, color):
        divisor = edge(a, b, c)
        if abs(divisor) < 1e-7:
            return
        for y in range(max(0, int(min(a[1], b[1], c[1]))), min(CELL_H, math.ceil(max(a[1], b[1], c[1])))):
            for x in range(max(0, int(min(a[0], b[0], c[0]))), min(CELL_W, math.ceil(max(a[0], b[0], c[0])))):
                p = (x + 0.5, y + 0.5)
                u, v, w = edge(b, c, p) / divisor, edge(c, a, p) / divisor, edge(a, b, p) / divisor
                if min(u, v, w) >= 0:
                    distance = u * a[2] + v * b[2] + w * c[2]
                    index = y * CELL_W + x
                    if distance > depth[index]:
                        pixels[index], depth[index] = color, distance

    kind, pose, phase = POSES[row]
    for low, high, color in robot_boxes(kind, pose, phase):
        if pose == 'hurt':
            shift = (-0.065, 0.08)[phase]
            low, high = (low[0] + shift, *low[1:]), (high[0] + shift, *high[1:])
            color = tuple(round((channel + target) / 2) for channel, target in zip(color, (255, 103, 101)))
        elif pose == 'death':
            height = (0.48, 0.21)[phase]
            low, high = (low[0] * 1.18, low[1] * height, low[2]), (high[0] * 1.18, high[1] * height, high[2])
            color = tuple(round(channel * (0.8 if phase == 0 else 0.57)) for channel in color)
        for axis, light in enumerate((0.77, 1.10, 1.0)):
            for side in (0, 1):
                corners = []
                for u, v in ((0, 0), (1, 0), (1, 1), (0, 1)):
                    p = [0.0, 0.0, 0.0]
                    p[axis] = (low, high)[side][axis]
                    p[(axis + 1) % 3] = (low, high)[u][(axis + 1) % 3]
                    p[(axis + 2) % 3] = (low, high)[v][(axis + 2) % 3]
                    corners.append(project(p))
                shade = light if side else light * 0.80
                face = (*[min(255, round(channel * shade)) for channel in color], 255)
                triangle(corners[0], corners[1], corners[2], face)
                triangle(corners[0], corners[2], corners[3], face)

    outlined = pixels.copy()
    for y in range(1, CELL_H - 1):
        for x in range(1, CELL_W - 1):
            i = y * CELL_W + x
            if not pixels[i][3] and any(pixels[i + offset][3] for offset in (-1, 1, -CELL_W, CELL_W)):
                outlined[i] = OUTLINE
    return outlined


def chunk(kind, payload):
    return struct.pack(">I", len(payload)) + kind + payload + struct.pack(">I", zlib.crc32(kind + payload))


def clip(row, directions, durations, loop=True):
    return {"loop": loop, "directions": [
        {"start": row * COLUMNS + col * COLUMNS // directions, "stride": COLUMNS, "durationsMs": durations}
        for col in range(directions)
    ]}


def definition(directions):
    return {"size": [1.12, 1.40], "pivot": [0.5, 0.95], "hysteresisDegrees": 3, "defaultClip": "idle",
            "clips": {"idle": clip(0, directions, [330, 200]), "walk": clip(2, directions, [95, 105, 95, 105]),
                      "jump": clip(6, directions, [110, 160], False)}}


def pose_row(kind, pose):
    return POSES.index((kind, pose, 0))


def arena_enemy(kind, height):
    base = pose_row(kind, 'base')
    clips = {"idle": clip(base, 8, [250, 270]), "walk": clip(base, 8, [110, 120, 105]),
             "run": clip(base, 8, [75, 80, 75])}
    for pose in ENEMY_POSES:
        clips[pose] = clip(pose_row(kind, pose), 8, [95, 155], False)
    return {"size": [1.50 if kind == 'flying' else 1.18, height], "pivot": [0.5, 0.95],
            "hysteresisDegrees": 3, "defaultClip": "idle", "clips": clips}


def main():
    atlas = [[(0, 0, 0, 0)] * WIDTH for _ in range(HEIGHT)]
    for row in range(ROWS):
        for col in range(COLUMNS):
            sprite = draw_robot(col, row)
            x = col * CELL_W
            for y in range(CELL_H):
                atlas[row * CELL_H + y][x:x + CELL_W] = sprite[y * CELL_W:(y + 1) * CELL_W]
    for y in range(32):
        for x in range(32):
            radius = math.hypot((x + 0.5 - 16) / 15, (y + 0.5 - 16) / 15)
            atlas[ROWS * CELL_H + y][x] = (255, 255, 255, round(255 * max(0, 1 - radius**2)**1.8))
    atlas[-2][32] = (255, 255, 255, 255)
    rows = b"".join(b"\0" + bytes(channel for pixel in row for channel in pixel) for row in atlas)
    header = struct.pack(">2I5B", WIDTH, HEIGHT, 8, 6, 0, 0, 0)
    image = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) + chunk(b"IDAT", zlib.compress(rows, 9)) + chunk(b"IEND", b"")

    guard = clip(8, 4, [120, 130, 120])
    guard["directions"][3] = {"mirrorFrom": 1}
    arena = definition(16)
    for pose in PLAYER_POSES:
        arena['clips'][pose] = clip(pose_row('player', pose), 16, [85, 115], pose == 'run')
    metadata = {"version": 1, "texture": "robots.png", "width": WIDTH, "height": HEIGHT,
                "grid": {"columns": COLUMNS, "rows": ROWS, "frameWidth": CELL_W, "frameHeight": CELL_H},
                "frames": [{"x": 0, "y": ROWS * CELL_H, "width": 32, "height": 32},
                           {"x": 32, "y": HEIGHT - 2, "width": 1, "height": 1}],
                "actors": {"player": definition(8), "roamer": definition(16),
                           "patrol": {"size": [1.15, 1.30], "pivot": [0.5, 0.95], "hysteresisDegrees": 4,
                                      "defaultClip": "patrol", "clips": {"patrol": guard}},
                           "arenaPlayer": arena, "arenaPatrol": arena_enemy('patrol', 1.27),
                           "arenaRanged": arena_enemy('ranged', 1.38), "arenaFlying": arena_enemy('flying', 1.18),
                           "groundShadow": {"size": [1, 1], "pivot": [0.5, 0.5], "billboard": "fixed",
                                            "defaultClip": "shadow", "clips": {"shadow": {
                                                "directions": [{"start": ROWS * COLUMNS, "durationsMs": [1000]}]}}}}}
    destination = Path(__file__).resolve().parents[1] / "assets" / "demo"
    destination.mkdir(parents=True, exist_ok=True)
    (destination / "robots.png").write_bytes(image)
    (destination / "robots.json").write_text(json.dumps(metadata, indent=2) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
