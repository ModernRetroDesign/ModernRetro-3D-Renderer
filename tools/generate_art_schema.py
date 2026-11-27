"""Generate the M24 schema and embed the same definitions in visual profiles."""
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def number(low, high):
    return {"type": "number", "minimum": low, "maximum": high}


def integer(low, high):
    return {"type": "integer", "minimum": low, "maximum": high}


def array(item, low=0, high=256):
    return {"type": "array", "items": item, "minItems": low, "maxItems": high}


def obj(properties, required=()):
    return {"type": "object", "properties": properties, "required": list(required), "additionalProperties": False}


def ref(name):
    return {"$ref": "#/$defs/art" + name}


def generate():
    boolean = {"type": "boolean"}
    text = {"type": "string", "maxLength": 512}
    identifier = {"type": "string", "pattern": "^[A-Za-z0-9][A-Za-z0-9_.-]{0,95}$"}
    rgb = array(integer(0, 255), 3, 3)
    palette = array(rgb, 1, 256)
    vec = lambda low, high: array(number(low, high), 3, 3)
    texture = obj({
        "width": integer(0, 4096), "height": integer(0, 4096), "scale": integer(1, 8),
        "resample": integer(0, 4), "channels": integer(0, 2), "dither": integer(0, 2), "edge": integer(0, 1),
        "sharpen": number(0, 2), "denoise": number(0, 1), "exposure": number(-8, 8),
        "contrast": number(0, 3), "saturation": number(0, 3), "alphaThreshold": integer(0, 255),
        "paletteLimit": integer(0, 256), "premultiplied": boolean, "outline": boolean,
        "outlineColor": rgb, "mipmaps": boolean, "palette": array(rgb, 0, 256),
    })
    maps = obj({
        "normalStrength": number(0, 16), "heightAmplitude": number(0, 4), "heightBias": number(-1, 1),
        "heightBlur": number(0, 1), "roughness": number(0, 1), "metallic": number(0, 1),
        "aoStrength": number(0, 1), "emissiveIntensity": number(0, 8), "invertHeight": boolean,
        "emissivePulse": number(0,20),
        "flipNormalY": boolean, "estimateHeight": boolean, "estimateAo": boolean,
        "edge": integer(0, 1), "emissiveColor": rgb,
    })
    grade = obj({
        "exposure": number(.01, 20), "contrast": number(0, 3), "saturation": number(0, 3),
        "temperature": number(-1, 1), "tint": vec(0, 8), "lift": vec(-1, 1),
        "gamma": vec(.1, 4), "gain": vec(0, 4), "toneMap": integer(0, 2),
    })
    patch = obj({
        "grade": ref("Grade"), "videoGrade": ref("Grade"), "filter": {"enum": ["nearest", "linear"]},
        **{k: boolean for k in ("pixelGrid", "applyMaterials", "applyFilter", "styleUi", "outlines")},
        "pixelWidth": integer(16, 4096), "pixelHeight": integer(16, 4096),
        "paletteLimit": integer(0, 256), "roughness": number(0, 1), "metallic": number(0, 1),
        "normalStrength": number(0, 4), "emissionLimit": number(0, 64), "palette": palette,
        "texture": ref("Texture"), "maps": ref("Maps"),
    })
    confidence = {"enum": ["unknown", "inferred", "authored", "derived", "verified"]}
    classification = obj({
        "category": {"enum": ["character", "enemy", "weapon", "prop", "architecture", "ground", "water", "vegetation", "sky", "particle", "ui", "text", "cinematic", "unknown"]},
        "confidence": confidence, "source": text, "game": text, "rule": text, "verified": boolean,
    })
    asset = obj({
        "classification": ref("Classification"), "override": ref("AssetPatch"), "excluded": boolean,
        "processAuthored": boolean, "logicalPixels": number(.01, 256), "expectedTexelsPerUnit": number(0, 16384),
        "exceptions": array({"type": "string", "minLength": 1, "maxLength": 64}, 0, 64), "exceptionReason": text,
        "provenance": obj({**{k: {"type": "string", "maxLength": 8192} for k in ("source", "author", "license", "game", "history", "sourceHash", "outputHash", "generator")},
            "authored": boolean, "redistributionAllowed": boolean, "texture": ref("Texture"), "maps": ref("Maps"),
            **{k: {"type": "object", "properties": {}, "required": [], "additionalProperties": {"type": "string", "maxLength": 512}} for k in ("mapMethods", "maskHashes")}}),
    })
    scene = obj({
        "id": identifier, "scene": text, "environmentState": text, "evidence": {**text, "minLength": 1},
        "cinematicOnly": boolean, "priority": integer(-10000, 10000),
        "confirmationFrames": integer(1, 120), "transitionSeconds": number(0, 30),
        "conditions": array(obj({"field": identifier, "min": integer(0, 4294967295), "max": integer(0, 4294967295), "confidence": confidence}, ("field",)), 0, 32),
        "region": obj({"min": vec(-1e6, 1e6), "max": vec(-1e6, 1e6), "target": {"enum": ["player", "camera"]}}, ("min", "max")),
        "override": ref("Patch"),
    }, ("id", "evidence", "override"))
    profile = obj({
        "version": {"const": 1}, "preset": {"enum": ["original", "classic-pixel", "enhanced-pixel", "hand-painted-2d", "stylized-3d", "modern-3d", "retro-3d"]},
        "game": ref("Patch"), "scenes": array(ref("Scene"), 0, 128),
        "assets": {"type": "object", "properties": {}, "required": [], "maxProperties": 512, "propertyNames": identifier, "additionalProperties": ref("Asset")},
    }, ("version",))
    definitions = {"art" + name: value for name, value in {
        "Texture": texture, "Maps": maps, "Grade": grade, "Patch": patch,
        "AssetPatch": obj({key: value for key, value in patch["properties"].items()
                           if key not in ("grade", "videoGrade", "pixelGrid", "pixelWidth", "pixelHeight", "styleUi")}),
        "Classification": classification, "Asset": asset, "Scene": scene, "Direction": profile,
    }.items()}
    standalone = {"$schema": "https://json-schema.org/draft/2020-12/schema", "title": "MRR art direction v1", **profile, "$defs": definitions}
    (ROOT / "profiles/schemas/art-direction.schema.json").write_text(json.dumps(standalone, indent=2) + "\n", encoding="utf-8")
    path = ROOT / "profiles/schemas/visual-profile.schema.json"
    visual = json.loads(path.read_text(encoding="utf-8"))
    visual["properties"]["artDirection"] = ref("Direction")
    visual.setdefault("$defs", {}).update(definitions)
    for name, bounds in (("gradeLift", (-1, 1)), ("gradeGamma", (.1, 4)), ("gradeGain", (0, 4))):
        visual["properties"]["graphics"]["properties"][name] = vec(*bounds)
    visual["properties"]["graphics"]["properties"]["gradePalette"] = array(vec(0, 1), 0, 256)
    visual["properties"]["materials"]["items"]["properties"]["value"]["properties"]["emissionPulse"] = number(0,20)
    path.write_text(json.dumps(visual, indent=2) + "\n", encoding="utf-8")


if __name__ == "__main__":
    generate()
