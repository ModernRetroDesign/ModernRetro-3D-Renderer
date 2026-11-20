# SPDX-License-Identifier: MIT
"""Reproduce the original material maps and scoped glTF sample using Python's standard library."""
import json
import math
from pathlib import Path
import struct


def main():
    root = Path(__file__).resolve().parents[1] / "profiles" / "assets"
    normal = bytearray()
    orm = bytearray()
    for y in range(16):
        for x in range(16):
            nx = math.sin(x * math.pi / 4) * .22
            ny = math.cos(y * math.pi / 4) * .22
            nz = math.sqrt(1 - nx * nx - ny * ny)
            normal.extend(round((v * .5 + .5) * 255) for v in (nx, ny, nz))
            normal.append(255)
            orm.extend((190 + ((x + y) % 3) * 20, 120 + ((x * 7 + y * 3) % 100), 255, 255))
    (root / "metal-normal.rgba").write_bytes(normal)
    (root / "metal-orm.rgba").write_bytes(orm)
    environment = bytearray()
    for y in range(8):
        for x in range(16):
            sky = 1 - y / 7
            lamp = .8 if x in (3, 4) and y < 4 else 0
            environment.extend(min(255, round(v * 255)) for v in (.06 + sky * .25 + lamp,
                .08 + sky * .4 + lamp * .7, .12 + sky * .6 + lamp * .3))
            environment.append(255)
    (root / "studio-environment.rgba").write_bytes(environment)

    source = json.loads((root / "barricade.mesh.json").read_text())
    vertices = b"".join(struct.pack("<8f", *vertex) for vertex in source["vertices"])
    indices = b"".join(struct.pack("<H", index) for index in source["indices"])
    binary = vertices + indices
    (root / "pbr-barricade.bin").write_bytes(binary)
    gltf = {
        "asset": {"version": "2.0", "generator": "ModernRetro3dRenderer original material fixture"},
        "buffers": [{"uri": "pbr-barricade.bin", "byteLength": len(binary)}],
        "bufferViews": [{"buffer": 0, "byteOffset": 0, "byteLength": len(vertices), "byteStride": 32},
            {"buffer": 0, "byteOffset": len(vertices), "byteLength": len(indices)}],
        "accessors": [
            {"bufferView": 0, "byteOffset": offset, "componentType": 5126, "count": len(source["vertices"]), "type": kind}
            for offset, kind in ((0, "VEC3"), (12, "VEC3"), (24, "VEC2"))
        ] + [{"bufferView": 1, "componentType": 5123, "count": len(source["indices"]), "type": "SCALAR"}],
        "materials": [{"pbrMetallicRoughness": {"baseColorFactor": [.45, .5, .55, 1],
            "metallicFactor": .8, "roughnessFactor": .3}, "doubleSided": True}],
        "meshes": [{"primitives": [{"attributes": {"POSITION": 0, "NORMAL": 1, "TEXCOORD_0": 2},
            "indices": 3, "material": 0}]}],
    }
    gltf["accessors"][0]["min"] = [min(vertex[axis] for vertex in source["vertices"]) for axis in range(3)]
    gltf["accessors"][0]["max"] = [max(vertex[axis] for vertex in source["vertices"]) for axis in range(3)]
    (root / "pbr-barricade.gltf").write_text(json.dumps(gltf, indent=2) + "\n")


if __name__ == "__main__":
    main()
