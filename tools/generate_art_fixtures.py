"""Original MIT procedural M24 textures, masks, jobs and example profile policies."""
import json
from pathlib import Path
ROOT = Path(__file__).resolve().parents[1]
DEST = ROOT / "profiles/assets/art"


def main():
    DEST.mkdir(parents=True, exist_ok=True)
    entries = []
    for index, name in enumerate(("stone", "wood", "metal", "glass", "water", "vegetation")):
        pixels = bytearray()
        for y in range(16):
            for x in range(16):
                v = (x * 17 + y * 13 + (x // 4 + y // 4) * 23) % 128
                colors = ((90 + v, 80 + v // 2, 70 + v // 3), (60 + v, 30 + v // 2, 12 + v // 3),
                          (80 + v, 90 + v, 100 + v), (50, 100 + v, 130 + v),
                          (10, 60 + v, 120 + v), (20 + v // 3, 60 + v, 25 + v // 2))
                pixels.extend((*[min(255, c) for c in colors[index]], 0 if x == 0 or y == 0 else 255))
        (DEST / (name + ".rgba")).write_bytes(pixels)
        mask = bytearray()
        for y in range(16):
            for x in range(16):
                n = (x + y) * 8
                mask.extend((n, n, n, 255))
        (DEST / (name + "-height.rgba")).write_bytes(mask)
        entries.append({"id": name, "file": name + ".rgba", "width": 16, "height": 16,
                        "heightMap": name + "-height.rgba", "emissiveMap": name + "-height.rgba",
                        "texture": {"scale": 4, "resample": 0}, "maps": {"metallic": 1 if name == "metal" else 0},
                        "provenance": {"source": "tools/generate_art_fixtures.py", "author": "ModernRetro3dRenderer",
                                       "license": "MIT", "authored": True, "redistributionAllowed": True}})
    (DEST / "job.json").write_text(json.dumps({"type": "mrr-art-job", "version": 1, "assets": entries}, indent=2) + "\n")
    (DEST / "PROVENANCE.json").write_text(json.dumps({"author": "ModernRetro3dRenderer", "license": "MIT",
        "source": "tools/generate_art_fixtures.py", "redistributionAllowed": True,
        "description": "Original procedural color and authored grayscale masks; no game data or recovered material claims."}, indent=2) + "\n")
    styles = ROOT / "profiles/art"
    styles.mkdir(exist_ok=True)
    for name in ("classic-pixel", "enhanced-pixel", "hand-painted-2d", "stylized-3d", "modern-3d", "retro-3d"):
        (styles / (name + ".json")).write_text(json.dumps({"version": 1, "preset": name, "game": {}, "scenes": [], "assets": {}}, indent=2) + "\n")
    for source, name, preset, overrides in (
        ("interface-enhanced", "interface-art", "enhanced-pixel", {"oversized": {"excluded": True}, "portrait": {"processAuthored": True, "override": {"texture": {"scale": 2, "resample": 1}}}}),
        ("n64-hybrid", "n64-art", "stylized-3d", {}),
        ("ps1-hybrid", "ps1-art", "retro-3d", {}),
    ):
        path = ROOT / "profiles/visuals" / (source + ".json")
        visual = json.loads(path.read_text())
        visual.update({"version": 2, "id": name, "name": "Art Direction / " + name,
                       "artDirection": {"version": 1, "preset": preset, "assets": overrides}})
        (path.parent / (name + ".json")).write_text(json.dumps(visual, indent=2) + "\n")


if __name__ == "__main__":
    main()
