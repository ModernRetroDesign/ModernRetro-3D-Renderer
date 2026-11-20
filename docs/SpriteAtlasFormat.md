# Sprite atlas format

The demo loads `assets/demo/robots.json` beside the executable. Version 1 maps a texture to frame indices and named actor definitions. The packaged atlas uses PNG. User profiles load uncompressed RGBA8 atlas pixels. Image coordinates start at the top left. Grid cells are numbered row-major, followed by explicit rectangles. Frames can use either method or both.

```json
{
  "version": 1,
  "texture": "robots.png",
  "width": 512,
  "height": 442,
  "grid": {
    "columns": 16, "rows": 11,
    "frameWidth": 32, "frameHeight": 40
  },
  "frames": [{ "x": 0, "y": 440, "width": 1, "height": 1 }],
  "actors": {
    "example": {
      "size": [1.12, 1.40],
      "pivot": [0.5, 0.95],
      "billboard": "upright",
      "defaultClip": "idle",
      "hysteresisDegrees": 3,
      "clips": {
        "idle": {
          "loop": true,
          "speed": 1,
          "directions": [
            { "start": 0, "stride": 16, "durationsMs": [330, 200] },
            { "start": 4, "stride": 16, "durationsMs": [330, 200] },
            { "frames": [{ "index": 8, "ms": 300 }, { "index": 24, "ms": 200 }] },
            { "mirrorFrom": 1 }
          ]
        }
      }
    }
  }
}
```

The example shows a small atlas. The shipped atlas has additional rows. The platformer uses `player` and `patrol`, and the scripted courtyard uses `roamer`. The arena binds `arenaPlayer`, `arenaPatrol`, `arenaRanged`, and `arenaFlying` to the corresponding decoded actor kinds. `groundShadow` selects the soft alpha stamp for shadows and event flashes. Other callers can bind their own actor names. Missing or unknown decoded clip names use the actor's `defaultClip`.

| Field | Meaning |
| --- | --- |
| `texture`, `width`, `height` | Relative `.png` path inside the asset directory and exact texture dimensions. Each dimension must be between 1 and 4096 pixels. |
| `grid` | Optional `x` and `y` default to zero. `strideX` and `strideY` default to cell width and height. Strides can include gutters. |
| `frames` | Optional explicit rectangles appended to the grid, in pixel coordinates. |
| `size`, `pivot` | Full quad dimensions in world units and its normalized top-left-relative anchor. The default pivot is `[0.5, 1]`. |
| `billboard` | `upright` (default), `screenFacing`, or `fixed`. The instance provides any fixed orientation and in-plane rotation. |
| `hysteresisDegrees` | Added tolerance at a direction boundary. The selector clamps it below a half sector. |
| `loop`, `speed` | Defaults are `true` and `1`. A one-shot holds its last frame. Playback speed multiplies elapsed simulation time. |
| `directions` | An ordered array of 1, 4, 8, or 16 tracks. View zero faces the camera. Indices increase as the camera moves toward the actor's local +X from +Z. For four views the order is front, +X side, back, −X side. |
| Track | Use an explicit `frames` sequence with `index` and `ms`, or `start` and `durationsMs` with optional `stride` (default `1`). Durations are positive whole milliseconds. |
| `flipX`, `flipY`, `mirrorFrom` | Flip either UV axis on a track. A mirror indexes a concrete track in the same clip and inverts its horizontal flip. Mirror chains are rejected. |

The loader checks version, fields, dimensions, rectangle bounds, frame references, track lengths, and durations. SDL decodes the packaged PNG after signature and dimension checks. The profile loader validates the exact byte count for a user-provided `.rgba` atlas. [Profile asset format](ProfileFormat.md) · [Original atlas source](../tools/generate_demo_atlas.py)
